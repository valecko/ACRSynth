// ChipNesApu.cpp – NES APU (2A03), popis v ChipNesApu.h.

#include "synth/chips/ChipNesApu.h"

#include <string.h>

namespace acr {
namespace sound {

namespace {

const int32_t kFullScale = 14000;   // pulse + tnd = 1,0 → 14 000
const uint32_t kQuarterFrame = 7457; // taktů CPU mezi kroky sekvenceru snímků

const uint8_t kLengthTable[32] = {
  10, 254, 20, 2, 40, 4, 80, 6, 160, 8, 60, 10, 14, 12, 26, 14,
  12, 16, 24, 18, 48, 20, 96, 22, 192, 24, 72, 26, 16, 28, 32, 30
};
const uint8_t kDuty[4][8] = {
  { 0, 1, 0, 0, 0, 0, 0, 0 }, { 0, 1, 1, 0, 0, 0, 0, 0 },
  { 0, 1, 1, 1, 1, 0, 0, 0 }, { 1, 0, 0, 1, 1, 1, 1, 1 },
};
const uint8_t kTriangle[32] = {
  15, 14, 13, 12, 11, 10, 9, 8, 7, 6, 5, 4, 3, 2, 1, 0,
  0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15
};
const uint16_t kNoisePeriod[16] = {
  4, 8, 16, 32, 64, 96, 128, 160, 202, 254, 380, 508, 762, 1016, 2034, 4068
};
const uint16_t kDmcPeriod[16] = {
  428, 380, 340, 320, 286, 254, 226, 214, 190, 160, 142, 128, 106, 84, 72, 54
};

}  // namespace

void ChipNesApu::Envelope::clock(uint8_t reg)
{
  if (start) {
    start = 0;
    decay = 15;
    divider = reg & 0x0F;
  } else if (divider == 0) {
    divider = reg & 0x0F;
    if (decay)
      --decay;
    else if (reg & 0x20)   // smyčka (= halt délky)
      decay = 15;
  } else {
    --divider;
  }
}

ChipNesApu::ChipNesApu(uint32_t clock)
{
  m_clock = clock;
  m_pulseTable[0] = 0;
  for (int n = 1; n < 31; ++n)
    m_pulseTable[n] = (int32_t) (95.52 / (8128.0 / n + 100.0) * kFullScale);
  m_tndTable[0] = 0;
  for (int n = 1; n < 203; ++n)
    m_tndTable[n] = (int32_t) (163.67 / (24329.0 / n + 100.0) * kFullScale);
  reset();
  m_tc.setup(m_clock, m_rate);
}

void ChipNesApu::setClock(uint32_t hz)
{
  m_clock = hz;
  m_tc.setup(m_clock, m_rate);
}

void ChipNesApu::setRate(uint32_t rate)
{
  m_rate = rate ? rate : 44100;
  m_tc.setup(m_clock, m_rate);
}

void ChipNesApu::reset()
{
  for (int i = 0; i < 2; ++i)
    m_pulse[i] = Pulse();
  m_triReg = 0; m_triTimer = 0; m_triLeft = 1; m_triSeq = 0;
  m_triLength = 0; m_triLinear = 0; m_triReloadFlag = 0;
  m_noiseReg = 0; m_noiseMode = 0; m_noiseLength = 0;
  m_noisePeriod = m_noiseLeft = 4; m_lfsr = 1; m_noiseEnv = Envelope();
  m_dmcReg = 0; m_dmcLevel = 0; m_dmcShift = 0; m_dmcBits = 8;
  m_dmcBuffer = 0; m_dmcBufferFull = 0; m_dmcSilence = 1;
  m_dmcAddr = m_dmcCur = 0xC000; m_dmcLength = 1; m_dmcRemaining = 0;
  m_dmcPeriod = m_dmcLeft = kDmcPeriod[0];
  m_frameMode = 0; m_frameStep = 0; m_frameLeft = kQuarterFrame;
  m_status = 0;
}

void ChipNesApu::writeMemory(uint32_t space, uint32_t addr, const uint8_t * data, size_t size)
{
  if (space != MEM_DEFAULT)
    return;
  if (m_memory.empty())
    m_memory.assign(0x8000, 0);
  for (size_t i = 0; i < size; ++i) {
    const uint32_t a = addr + (uint32_t) i;
    if (a >= 0x8000 && a <= 0xFFFF)
      m_memory[a - 0x8000] = data[i];
  }
}

uint32_t ChipNesApu::sweepTarget(int i) const
{
  const Pulse & p = m_pulse[i];
  const uint32_t change = p.timer >> (p.reg[1] & 7);
  if (p.reg[1] & 0x08)
    return change + (i == 0 ? 1u : 0u) > p.timer ? 0 : p.timer - change - (i == 0 ? 1u : 0u);
  return p.timer + change;
}

bool ChipNesApu::pulseMuted(int i) const
{
  return m_pulse[i].timer < 8 || (!(m_pulse[i].reg[1] & 0x08) && sweepTarget(i) > 0x7FF);
}

int ChipNesApu::pulseOut(int i) const
{
  const Pulse & p = m_pulse[i];
  if (!p.length || pulseMuted(i) || !kDuty[p.reg[0] >> 6][p.seq])
    return 0;
  return p.env.volume(p.reg[0]);
}

void ChipNesApu::clockQuarter()
{
  for (int i = 0; i < 2; ++i)
    m_pulse[i].env.clock(m_pulse[i].reg[0]);
  m_noiseEnv.clock(m_noiseReg);
  if (m_triReloadFlag)
    m_triLinear = m_triReg & 0x7F;
  else if (m_triLinear)
    --m_triLinear;
  if (!(m_triReg & 0x80))
    m_triReloadFlag = 0;
}

void ChipNesApu::clockHalf()
{
  for (int i = 0; i < 2; ++i) {
    Pulse & p = m_pulse[i];
    if (!(p.reg[0] & 0x20) && p.length)
      --p.length;
    const uint8_t sw = p.reg[1];
    if (p.sweepDiv == 0 && (sw & 0x80) && (sw & 7) && !pulseMuted(i))
      p.timer = sweepTarget(i);
    if (p.sweepDiv == 0 || p.sweepReload) {
      p.sweepDiv = (sw >> 4) & 7;
      p.sweepReload = 0;
    } else {
      --p.sweepDiv;
    }
  }
  if (!(m_triReg & 0x80) && m_triLength)
    --m_triLength;
  if (!(m_noiseReg & 0x20) && m_noiseLength)
    --m_noiseLength;
}

void ChipNesApu::noiseStep()
{
  const uint16_t bit = (uint16_t) ((m_lfsr ^ (m_lfsr >> (m_noiseMode ? 6 : 1))) & 1);
  m_lfsr = (uint16_t) ((m_lfsr >> 1) | (bit << 14));
}

void ChipNesApu::dmcFetch()
{
  if (m_dmcBufferFull || !m_dmcRemaining)
    return;
  m_dmcBuffer = m_memory.empty() ? 0 : m_memory[m_dmcCur - 0x8000];
  m_dmcBufferFull = 1;
  m_dmcCur = (uint16_t) (m_dmcCur == 0xFFFF ? 0x8000 : m_dmcCur + 1);
  if (--m_dmcRemaining == 0 && (m_dmcReg & 0x40)) {   // smyčka
    m_dmcCur = m_dmcAddr;
    m_dmcRemaining = m_dmcLength;
  }
}

void ChipNesApu::dmcStep()
{
  if (!m_dmcSilence) {
    if (m_dmcShift & 1) {
      if (m_dmcLevel <= 125) m_dmcLevel += 2;
    } else if (m_dmcLevel >= 2) {
      m_dmcLevel -= 2;
    }
    m_dmcShift >>= 1;
  }
  if (--m_dmcBits == 0) {
    m_dmcBits = 8;
    if (m_dmcBufferFull) {
      m_dmcShift = m_dmcBuffer;
      m_dmcBufferFull = 0;
      m_dmcSilence = 0;
      dmcFetch();
    } else {
      m_dmcSilence = 1;
    }
  }
}

void ChipNesApu::write(uint32_t reg, uint8_t v)
{
  if (reg < 8) {                                     // pulzy
    Pulse & p = m_pulse[reg >> 2];
    const uint32_t r = reg & 3;
    p.reg[r] = v;
    if (r == 1) {
      p.sweepReload = 1;
    } else if (r == 2) {
      p.timer = (p.timer & 0x700) | v;
    } else if (r == 3) {
      p.timer = (p.timer & 0xFF) | ((uint32_t) (v & 7) << 8);
      if (m_status & (1 << (reg >> 2)))
        p.length = kLengthTable[v >> 3];
      p.seq = 0;
      p.env.start = 1;
    }
    return;
  }
  switch (reg) {
    case 0x08: m_triReg = v; break;
    case 0x0A: m_triTimer = (m_triTimer & 0x700) | v; break;
    case 0x0B:
      m_triTimer = (m_triTimer & 0xFF) | ((uint32_t) (v & 7) << 8);
      if (m_status & 4) m_triLength = kLengthTable[v >> 3];
      m_triReloadFlag = 1;
      break;
    case 0x0C: m_noiseReg = v; break;
    case 0x0E:
      m_noiseMode = (v >> 7) & 1;
      m_noisePeriod = kNoisePeriod[v & 0x0F];
      if (m_noiseLeft > m_noisePeriod) m_noiseLeft = m_noisePeriod;
      break;
    case 0x0F:
      if (m_status & 8) m_noiseLength = kLengthTable[v >> 3];
      m_noiseEnv.start = 1;
      break;
    case 0x10:
      m_dmcReg = v;
      m_dmcPeriod = kDmcPeriod[v & 0x0F];
      break;
    case 0x11: m_dmcLevel = v & 0x7F; break;
    case 0x12: m_dmcAddr = (uint16_t) (0xC000 + v * 64); break;
    case 0x13: m_dmcLength = (uint16_t) (v * 16 + 1); break;
    case 0x15:
      m_status = v & 0x1F;
      if (!(v & 1)) m_pulse[0].length = 0;
      if (!(v & 2)) m_pulse[1].length = 0;
      if (!(v & 4)) m_triLength = 0;
      if (!(v & 8)) m_noiseLength = 0;
      if (!(v & 0x10)) {
        m_dmcRemaining = 0;
      } else if (!m_dmcRemaining) {
        m_dmcCur = m_dmcAddr;
        m_dmcRemaining = m_dmcLength;
        dmcFetch();
      }
      break;
    case 0x17:
      m_frameMode = (v >> 7) & 1;
      m_frameStep = 0;
      m_frameLeft = kQuarterFrame;
      if (m_frameMode) {
        clockQuarter();
        clockHalf();
      }
      break;
  }
}

int32_t ChipNesApu::mix() const
{
  const int p = pulseOut(0) + pulseOut(1);
  const int t = kTriangle[m_triSeq];
  const int n = ((m_lfsr & 1) || !m_noiseLength) ? 0 : m_noiseEnv.volume(m_noiseReg);
  return m_pulseTable[p] + m_tndTable[3 * t + 2 * n + m_dmcLevel];
}

void ChipNesApu::render(int32_t * out, int frames)
{
  for (int f = 0; f < frames; ++f) {
    const uint32_t ticks = m_tc.next();
    if (!ticks)
      continue;
    int64_t acc = 0;
    uint32_t t = ticks;
    while (t) {
      uint32_t d = t;
      if (m_pulse[0].left < d) d = m_pulse[0].left;
      if (m_pulse[1].left < d) d = m_pulse[1].left;
      if (m_triLeft < d) d = m_triLeft;
      if (m_noiseLeft < d) d = m_noiseLeft;
      if (m_dmcLeft < d) d = m_dmcLeft;
      if (m_frameLeft < d) d = m_frameLeft;
      acc += (int64_t) mix() * d;
      t -= d;
      for (int i = 0; i < 2; ++i) {
        Pulse & p = m_pulse[i];
        p.left -= d;
        if (!p.left) {
          p.left = pulsePeriod(i);
          p.seq = (uint8_t) ((p.seq + 1) & 7);
        }
      }
      m_triLeft -= d;
      if (!m_triLeft) {
        m_triLeft = m_triTimer + 1;
        // ultrazvukové periody (t < 2) se nekrokují – jen by pískaly
        if (m_triLength && m_triLinear && m_triTimer >= 2)
          m_triSeq = (uint8_t) ((m_triSeq + 1) & 31);
      }
      m_noiseLeft -= d;
      if (!m_noiseLeft) {
        m_noiseLeft = m_noisePeriod;
        noiseStep();
      }
      m_dmcLeft -= d;
      if (!m_dmcLeft) {
        m_dmcLeft = m_dmcPeriod;
        dmcStep();
      }
      m_frameLeft -= d;
      if (!m_frameLeft) {
        m_frameLeft = kQuarterFrame;
        const uint8_t s = m_frameStep;
        if (m_frameMode == 0) {
          clockQuarter();
          if (s == 1 || s == 3) clockHalf();
          m_frameStep = (uint8_t) ((s + 1) & 3);
        } else {
          if (s != 3) clockQuarter();
          if (s == 1 || s == 4) clockHalf();
          m_frameStep = (uint8_t) (s == 4 ? 0 : s + 1);
        }
      }
    }
    const int32_t v = (int32_t) (acc / ticks);
    out[2 * f]     += (v * m_volL) >> 8;
    out[2 * f + 1] += (v * m_volR) >> 8;
  }
}

const char * ChipNesApu::channelName(int ch) const
{
  static const char * const kNames[5] = { "P1", "P2", "T", "N", "D" };
  return (ch >= 0 && ch < 5) ? kNames[ch] : "";
}

int ChipNesApu::channelLevel(int ch) const
{
  switch (ch) {
    case 0: case 1:
      return (m_pulse[ch].length && !pulseMuted(ch)) ? m_pulse[ch].env.volume(m_pulse[ch].reg[0]) : 0;
    case 2: return (m_triLength && m_triLinear && m_triTimer >= 2) ? 12 : 0;
    case 3: return m_noiseLength ? m_noiseEnv.volume(m_noiseReg) : 0;
    case 4: return (m_dmcRemaining || !m_dmcSilence) ? 12 : 0;
    default: return 0;
  }
}

double ChipNesApu::channelFrequency(int ch) const
{
  switch (ch) {
    case 0: case 1: return m_clock / (16.0 * (m_pulse[ch].timer + 1));
    case 2: return m_clock / (32.0 * (m_triTimer + 1));
    default: return 0.0;
  }
}

}  // namespace sound
}  // namespace acr
