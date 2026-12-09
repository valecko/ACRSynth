// ChipGbDmg.cpp – Game Boy APU, popis v ChipGbDmg.h.

#include "synth/chips/ChipGbDmg.h"

#include <string.h>

namespace acr {
namespace sound {

namespace {

// registry (offset od $FF10)
enum {
  NR10 = 0x00, NR11, NR12, NR13, NR14,
  NR21 = 0x06, NR22, NR23, NR24,
  NR30 = 0x0A, NR31, NR32, NR33, NR34,
  NR41 = 0x10, NR42, NR43, NR44,
  NR50 = 0x14, NR51, NR52,
  WAVE = 0x20,
};

const uint8_t kDuty[4] = { 0x01, 0x81, 0x87, 0x7E };   // bit (7 - pos) = výstup
const uint8_t kNoiseDiv[8] = { 8, 16, 32, 48, 64, 80, 96, 112 };
const int32_t kScale = 25;   // 4 kanály × 15 × hlavní 8 × 25 = 12 000

}  // namespace

ChipGbDmg::ChipGbDmg(uint32_t clock)
{
  m_clock = clock;
  reset();
  m_tc.setup(m_clock, m_rate);
}

void ChipGbDmg::setClock(uint32_t hz)
{
  m_clock = hz;
  m_tc.setup(m_clock, m_rate);
}

void ChipGbDmg::setRate(uint32_t rate)
{
  m_rate = rate ? rate : 44100;
  m_tc.setup(m_clock, m_rate);
}

void ChipGbDmg::reset()
{
  memset(m_regs, 0, sizeof(m_regs));
  for (int i = 0; i < 4; ++i)
    m_ch[i] = Chan();
  m_regs[NR50] = 0x77;
  m_regs[NR51] = 0xF3;
  m_regs[NR52] = 0x80;
  m_lfsr = 0x7FFF;
  m_sweepShadow = 0; m_sweepTimer = 0; m_sweepOn = 0;
  m_frameLeft = 8192; m_frameStep = 0;
}

uint32_t ChipGbDmg::period(int ch) const
{
  if (ch == 3) {
    const uint8_t r = m_regs[NR43];
    return (uint32_t) kNoiseDiv[r & 7] << (r >> 4);
  }
  const uint32_t n = 2048u - m_ch[ch].freq;
  return ch == 2 ? 2 * n : 4 * n;
}

bool ChipGbDmg::dacOn(int ch) const
{
  if (ch == 2)
    return (m_regs[NR30] & 0x80) != 0;
  static const uint8_t envReg[4] = { NR12, NR22, 0, NR42 };
  return (m_regs[envReg[ch]] & 0xF8) != 0;
}

int ChipGbDmg::output(int ch) const
{
  const Chan & c = m_ch[ch];
  if (!c.on || !dacOn(ch))
    return 0;
  switch (ch) {
    case 0: case 1: {
      const uint8_t duty = kDuty[m_regs[ch == 0 ? NR11 : NR21] >> 6];
      return ((duty >> (7 - c.pos)) & 1) ? c.volume : 0;
    }
    case 2: {
      const uint8_t b = m_regs[WAVE + (c.pos >> 1)];
      const int s = (c.pos & 1) ? (b & 0x0F) : (b >> 4);
      const int code = (m_regs[NR32] >> 5) & 3;
      return code ? s >> (code - 1) : 0;
    }
    default:
      return (m_lfsr & 1) ? 0 : c.volume;
  }
}

uint16_t ChipGbDmg::sweepCalc()
{
  const uint8_t r = m_regs[NR10];
  const uint16_t delta = (uint16_t) (m_sweepShadow >> (r & 7));
  const int v = (r & 0x08) ? m_sweepShadow - delta : m_sweepShadow + delta;
  if (v > 2047)
    m_ch[0].on = 0;
  return (uint16_t) (v < 0 ? 0 : v);
}

void ChipGbDmg::trigger(int ch)
{
  Chan & c = m_ch[ch];
  c.on = 1;
  if (c.length == 0)
    c.length = ch == 2 ? 256 : 64;
  c.left = period(ch);
  if (ch == 2)
    c.pos = 0;
  if (ch != 2) {
    static const uint8_t envReg[4] = { NR12, NR22, 0, NR42 };
    const uint8_t e = m_regs[envReg[ch]];
    c.volume = e >> 4;
    c.envTimer = e & 7;
  }
  if (ch == 3)
    m_lfsr = 0x7FFF;
  if (ch == 0) {
    m_sweepShadow = c.freq;
    const uint8_t r = m_regs[NR10];
    m_sweepTimer = (r >> 4) & 7;
    if (!m_sweepTimer) m_sweepTimer = 8;
    m_sweepOn = ((r >> 4) & 7) || (r & 7);
    if (r & 7)
      sweepCalc();
  }
  if (!dacOn(ch))
    c.on = 0;
}

void ChipGbDmg::write(uint32_t reg, uint8_t v)
{
  if (reg >= 0x30)
    return;
  if (reg == NR52) {
    m_regs[NR52] = (uint8_t) ((m_regs[NR52] & 0x7F) | (v & 0x80));
    if (!(v & 0x80)) {             // vypnutí: všechny registry na nulu
      for (int r = 0; r < NR52; ++r)
        m_regs[r] = 0;
      for (int i = 0; i < 4; ++i)
        m_ch[i].on = 0;
    }
    return;
  }
  if (!(m_regs[NR52] & 0x80) && reg < WAVE)
    return;                        // vypnuté APU bere jen paměť vlny
  m_regs[reg] = v;
  switch (reg) {
    case NR11: m_ch[0].length = (uint16_t) (64 - (v & 0x3F)); break;
    case NR21: m_ch[1].length = (uint16_t) (64 - (v & 0x3F)); break;
    case NR31: m_ch[2].length = (uint16_t) (256 - v); break;
    case NR41: m_ch[3].length = (uint16_t) (64 - (v & 0x3F)); break;
    case NR12: case NR22: case NR42: case NR30: {
      const int ch = reg == NR12 ? 0 : reg == NR22 ? 1 : reg == NR30 ? 2 : 3;
      if (!dacOn(ch)) m_ch[ch].on = 0;
      break;
    }
    case NR13: case NR23: case NR33: {
      const int ch = reg == NR13 ? 0 : reg == NR23 ? 1 : 2;
      m_ch[ch].freq = (uint16_t) ((m_ch[ch].freq & 0x700) | v);
      break;
    }
    case NR14: case NR24: case NR34: case NR44: {
      const int ch = reg == NR14 ? 0 : reg == NR24 ? 1 : reg == NR34 ? 2 : 3;
      if (ch != 3)
        m_ch[ch].freq = (uint16_t) ((m_ch[ch].freq & 0xFF) | ((v & 7) << 8));
      if (v & 0x80)
        trigger(ch);
      break;
    }
  }
}

void ChipGbDmg::frameStep()
{
  const uint8_t s = m_frameStep;
  m_frameStep = (uint8_t) ((s + 1) & 7);
  if ((s & 1) == 0) {                          // délka 256 Hz
    static const uint8_t lenReg[4] = { NR14, NR24, NR34, NR44 };
    for (int ch = 0; ch < 4; ++ch)
      if ((m_regs[lenReg[ch]] & 0x40) && m_ch[ch].length && --m_ch[ch].length == 0)
        m_ch[ch].on = 0;
  }
  if ((s == 2 || s == 6) && m_sweepOn && m_sweepTimer && --m_sweepTimer == 0) {   // sweep 128 Hz
    const uint8_t r = m_regs[NR10];
    m_sweepTimer = (r >> 4) & 7;
    if (!m_sweepTimer) m_sweepTimer = 8;
    if ((r >> 4) & 7) {
      const uint16_t nf = sweepCalc();
      if (m_ch[0].on && (r & 7)) {
        m_sweepShadow = nf;
        m_ch[0].freq = nf;
        sweepCalc();
      }
    }
  }
  if (s == 7) {                                // obálka 64 Hz
    static const uint8_t envReg[4] = { NR12, NR22, 0, NR42 };
    for (int ch = 0; ch < 4; ++ch) {
      if (ch == 2) continue;
      const uint8_t e = m_regs[envReg[ch]];
      Chan & c = m_ch[ch];
      if (!(e & 7) || !c.envTimer) continue;
      if (--c.envTimer == 0) {
        c.envTimer = e & 7;
        if ((e & 0x08) && c.volume < 15) ++c.volume;
        else if (!(e & 0x08) && c.volume > 0) --c.volume;
      }
    }
  }
}

void ChipGbDmg::render(int32_t * out, int frames)
{
  const uint32_t frameTicks = m_clock / 512;
  for (int f = 0; f < frames; ++f) {
    const uint32_t ticks = m_tc.next();
    if (!ticks)
      continue;
    int64_t accL = 0, accR = 0;
    uint32_t t = ticks;
    while (t) {
      uint32_t d = t;
      for (int ch = 0; ch < 4; ++ch)
        if (m_ch[ch].on && m_ch[ch].left < d)
          d = m_ch[ch].left;
      if (m_frameLeft < d)
        d = m_frameLeft;
      if (m_regs[NR52] & 0x80) {
        const uint8_t pan = m_regs[NR51];
        int l = 0, r = 0;
        for (int ch = 0; ch < 4; ++ch) {
          const int o = output(ch);
          if (pan & (0x10 << ch)) l += o;
          if (pan & (0x01 << ch)) r += o;
        }
        accL += (int64_t) l * (((m_regs[NR50] >> 4) & 7) + 1) * d;
        accR += (int64_t) r * ((m_regs[NR50] & 7) + 1) * d;
      }
      t -= d;
      for (int ch = 0; ch < 4; ++ch) {
        Chan & c = m_ch[ch];
        if (!c.on)
          continue;
        c.left -= d;
        if (!c.left) {
          c.left = period(ch);
          if (ch == 3) {
            const uint16_t bit = (uint16_t) ((m_lfsr ^ (m_lfsr >> 1)) & 1);
            m_lfsr = (uint16_t) ((m_lfsr >> 1) | (bit << 14));
            if (m_regs[NR43] & 0x08)
              m_lfsr = (uint16_t) ((m_lfsr & ~0x40) | (bit << 6));
          } else {
            c.pos = (uint8_t) ((c.pos + 1) & (ch == 2 ? 31 : 7));
          }
        }
      }
      m_frameLeft -= d;
      if (!m_frameLeft) {
        m_frameLeft = frameTicks ? frameTicks : 8192;
        frameStep();
      }
    }
    out[2 * f]     += (int32_t) ((accL / ticks) * kScale * m_volL >> 8);
    out[2 * f + 1] += (int32_t) ((accR / ticks) * kScale * m_volR >> 8);
  }
}

const char * ChipGbDmg::channelName(int ch) const
{
  static const char * const kNames[4] = { "1", "2", "W", "N" };
  return (ch >= 0 && ch < 4) ? kNames[ch] : "";
}

int ChipGbDmg::channelLevel(int ch) const
{
  if (ch < 0 || ch >= 4 || !m_ch[ch].on || !dacOn(ch))
    return 0;
  if (ch == 2) {
    static const int kWave[4] = { 0, 15, 8, 4 };
    return kWave[(m_regs[NR32] >> 5) & 3];
  }
  return m_ch[ch].volume;
}

double ChipGbDmg::channelFrequency(int ch) const
{
  if (ch < 0 || ch >= 3 || !m_ch[ch].on)
    return 0.0;
  // obdélník 8 kroků, vlna 32 kroků
  return m_clock / (double) (period(ch) * (ch == 2 ? 32 : 8));
}

}  // namespace sound
}  // namespace acr
