// ChipFamicomExp.cpp – rozšiřující čipy Famicomu, popis v ChipFamicomExp.h.
//
// This file is part of ACRSynth (mt32-pi fork), GPLv3+.

#include "synth/chips/ChipFamicomExp.h"

#include <math.h>
#include <string.h>

namespace acr {
namespace sound {

namespace {
  // pulz při hlasitosti 15 ≈ pulz APU (tabulka mixu APU: 15 → asi 2 090)
  const int32_t kPulseUnit = 139;
}

// ---------------------------------------------------------------------------
// VRC6
// ---------------------------------------------------------------------------

ChipVrc6::ChipVrc6(uint32_t clock)
{
  m_clock = clock;
  reset();
  m_tc.setup(m_clock, m_rate);
}

void ChipVrc6::setClock(uint32_t hz)
{
  m_clock = hz;
  m_tc.setup(m_clock, m_rate);
}

void ChipVrc6::setRate(uint32_t rate)
{
  m_rate = rate ? rate : 44100;
  m_tc.setup(m_clock, m_rate);
}

void ChipVrc6::reset()
{
  memset(m_ch, 0, sizeof(m_ch));
  for (int ch = 0; ch < 3; ++ch) {
    m_ch[ch].left = 1;
    m_ch[ch].step = ch < 2 ? 15 : 0;
  }
  m_halt = false;
}

void ChipVrc6::write(uint32_t reg, uint8_t v)
{
  const uint32_t ch = reg >> 2, a = reg & 3;
  if (ch > 2)
    return;
  if (a == 3) {
    if (ch == 0)
      m_halt = v & 1;
    return;
  }
  Channel & c = m_ch[ch];
  c.reg[a] = v;
  if (a == 2 && !(v & 0x80)) {   // vypnutí: výstup 0, sekvencer od začátku
    c.step = ch < 2 ? 15 : 0;
    c.acc = 0;
  }
}

int ChipVrc6::output(int ch) const
{
  const Channel & c = m_ch[ch];
  if (!(c.reg[2] & 0x80))
    return 0;
  if (ch < 2)
    return ((c.reg[0] & 0x80) || c.step <= ((c.reg[0] >> 4) & 7)) ? (c.reg[0] & 0x0F) : 0;
  return c.acc >> 3;
}

void ChipVrc6::render(int32_t * out, int frames)
{
  for (int f = 0; f < frames; ++f) {
    const uint32_t ticks = m_tc.next();
    if (!ticks)
      continue;
    int64_t acc = 0;
    for (int ch = 0; ch < 3; ++ch) {
      Channel & c = m_ch[ch];
      if (!enabled(ch)) {
        acc += (int64_t) output(ch) * ticks;
        continue;
      }
      const uint32_t per = period(ch);
      uint32_t t = ticks;
      while (t) {
        const uint32_t d = c.left < t ? c.left : t;
        acc += (int64_t) output(ch) * d;
        c.left -= d;
        t -= d;
        if (!c.left) {
          c.left = per;
          if (ch < 2)
            c.step = (uint8_t) ((c.step - 1) & 15);
          else if (++c.step == 14) {   // 7. krok akumulátoru: nula místo přičtení
            c.step = 0;
            c.acc = 0;
          } else if (!(c.step & 1))
            c.acc = (uint8_t) (c.acc + (c.reg[0] & 0x3F));
        }
      }
    }
    const int32_t v = (int32_t) (acc / ticks) * kPulseUnit;
    out[2 * f]     += (v * m_volL) >> 8;
    out[2 * f + 1] += (v * m_volR) >> 8;
  }
}

int ChipVrc6::channelLevel(int ch) const
{
  if (ch < 0 || ch > 2 || !(m_ch[ch].reg[2] & 0x80))
    return 0;
  return ch < 2 ? (m_ch[ch].reg[0] & 0x0F) : (m_ch[ch].reg[0] & 0x3F) * 15 / 42;
}

// ---------------------------------------------------------------------------
// Namco 163
// ---------------------------------------------------------------------------

ChipN163::ChipN163(uint32_t clock)
{
  m_clock = clock;
  reset();
  m_tc.setup(m_clock, m_rate);
}

void ChipN163::setClock(uint32_t hz)
{
  m_clock = hz;
  m_tc.setup(m_clock, m_rate);
}

void ChipN163::setRate(uint32_t rate)
{
  m_rate = rate ? rate : 44100;
  m_tc.setup(m_clock, m_rate);
}

void ChipN163::reset()
{
  memset(m_ram, 0, sizeof(m_ram));
  memset(m_out, 0, sizeof(m_out));
  m_next = 7;
  m_left = 15;
}

void ChipN163::write(uint32_t reg, uint8_t v)
{
  if (reg < 128)
    m_ram[reg] = v;
}

// Krok kanálu: fáze += frekvence (modulo délka vlny), vzorek z RAM (nižší nibble první)
void ChipN163::update(int ch)
{
  uint8_t * r = &m_ram[0x40 + 8 * ch];
  const uint32_t freq = r[0] | (r[2] << 8) | ((r[4] & 3) << 16);
  uint32_t phase = r[1] | (r[3] << 8) | (r[5] << 16);
  const uint32_t length = 256u - (r[4] & 0xFC);
  phase = (phase + freq) % (length << 16);
  r[1] = (uint8_t) phase;
  r[3] = (uint8_t) (phase >> 8);
  r[5] = (uint8_t) (phase >> 16);
  const uint32_t index = ((phase >> 16) + r[6]) & 0xFF;
  const int s = (m_ram[index >> 1] >> ((index & 1) * 4)) & 0x0F;
  m_out[ch] = (int16_t) ((s - 8) * (r[7] & 0x0F));
}

void ChipN163::render(int32_t * out, int frames)
{
  for (int f = 0; f < frames; ++f) {
    const uint32_t ticks = m_tc.next();
    if (!ticks)
      continue;
    const int first = 8 - activeChannels();
    int64_t acc = 0;
    uint32_t t = ticks;
    while (t) {
      const uint32_t d = m_left < t ? m_left : t;
      int32_t mix = 0;
      for (int ch = first; ch < 8; ++ch)
        mix += m_out[ch];
      acc += (int64_t) mix * d;
      m_left -= d;
      t -= d;
      if (!m_left) {   // jeden kanál každých 15 taktů, od 8. dolů
        m_left = 15;
        if (m_next < first)
          m_next = 7;
        update(m_next);
        if (--m_next < first)
          m_next = 7;
      }
    }
    const int32_t v = (int32_t) (acc / ticks) * 13;   // kanál naplno ±1 560
    out[2 * f]     += (v * m_volL) >> 8;
    out[2 * f + 1] += (v * m_volR) >> 8;
  }
}

int ChipN163::channelLevel(int ch) const
{
  if (ch < 0 || ch > 7 || ch < 8 - activeChannels())
    return 0;
  return m_ram[0x47 + 8 * ch] & 0x0F;
}

// ---------------------------------------------------------------------------
// FDS
// ---------------------------------------------------------------------------

ChipFds::ChipFds(uint32_t clock)
{
  m_clock = clock;
  reset();
  setRate(m_rate);
}

void ChipFds::setClock(uint32_t hz)
{
  m_clock = hz;
  m_tc.setup(m_clock, m_rate);
}

void ChipFds::setRate(uint32_t rate)
{
  m_rate = rate ? rate : 44100;
  m_tc.setup(m_clock, m_rate);
  // výstupní RC filtr čipu: první řád, asi 2 kHz
  m_lpCoef = (int32_t) ((1.0 - exp(-6.2831853 * 2000.0 / m_rate)) * 65536.0);
}

void ChipFds::reset()
{
  memset(m_wave, 0, sizeof(m_wave));
  memset(m_modTable, 0, sizeof(m_modTable));
  memset(m_reg, 0, sizeof(m_reg));
  m_reg[3] = 0x80;   // vlna stojí
  m_reg[7] = 0x80;   // modulátor stojí
  m_waveAcc = m_modAcc = 0;
  m_counter = 0;
  m_volGain = 0;
  m_out = 0;
  m_left16 = 16;
  m_lp = 0;
}

void ChipFds::write(uint32_t reg, uint8_t v)
{
  if (reg >= 0x40 && reg < 0x80) {
    if (m_reg[9] & 0x80)
      m_wave[reg - 0x40] = v & 0x3F;
    return;
  }
  if (reg < 0x80 || reg > 0x8A)
    return;
  const uint32_t r = reg - 0x80;
  m_reg[r] = v;
  switch (r) {
    case 0:                                   // zisk platí od začátku vlny, 0 hned
      if (!(v & 0x3F) || !m_waveAcc)
        m_volGain = v & 0x3F;
      break;
    case 3:
      if (v & 0x80)
        m_waveAcc = 0;
      break;
    case 5:
      m_counter = ((v & 0x7F) ^ 0x40) - 0x40;   // 7 bitů se znaménkem
      break;
    case 7:
      if (v & 0x80)
        m_modAcc &= ~0x1FFFu;
      break;
    case 8:                                   // tabulka jen při zastaveném modulátoru
      if (m_reg[7] & 0x80) {
        m_modTable[(m_modAcc >> 13) & 31] = v & 7;
        m_modAcc = (m_modAcc + 0x2000) & 0x3FFFF;
      }
      break;
  }
}

void ChipFds::tick()
{
  static const int8_t kModStep[8] = { 0, 1, 2, 4, 0, -4, -2, -1 };

  const uint32_t modPitch = m_reg[6] | ((m_reg[7] & 0x0F) << 8);
  if (!(m_reg[7] & 0x80) && modPitch) {
    const bool carry = (m_modAcc & 0xFFF) + modPitch > 0xFFF;
    m_modAcc = (m_modAcc + modPitch) & 0x3FFFF;
    if (carry) {
      const uint8_t e = m_modTable[(m_modAcc >> 13) & 31];
      m_counter = e == 4 ? 0 : ((m_counter + kModStep[e] + 64) & 127) - 64;
    }
  }

  // výška s modulací (vzorec NESdev Wiki: čítač × zisk, zaokrouhlení, × výška)
  const uint32_t pitch = m_reg[2] | ((m_reg[3] & 0x0F) << 8);
  uint32_t t = (uint32_t) (m_counter * (m_reg[4] & 0x3F)) & 0xFFF;
  if ((t & 0x0F) && !(t & 0x800))
    t += 0x20;
  t = ((t + 0x400) >> 4) & 0xFF;
  const uint32_t wavePitch = (pitch * t) & 0xFFFFF;

  if (!(m_reg[3] & 0x80) && !(m_reg[9] & 0x80)) {
    const uint32_t old = m_waveAcc >> 18;
    m_waveAcc = (m_waveAcc + wavePitch) & 0xFFFFFF;
    const uint32_t index = m_waveAcc >> 18;
    if (index < old)
      m_volGain = m_reg[0] & 0x3F;
    m_out = m_wave[index];
  }
}

void ChipFds::render(int32_t * out, int frames)
{
  static const int32_t kMaster[4] = { 30, 20, 15, 12 };   // ×1, 2/3, 2/4, 2/5 (÷30)

  for (int f = 0; f < frames; ++f) {
    const uint32_t ticks = m_tc.next();
    if (!ticks)
      continue;
    int64_t acc = 0;
    uint32_t t = ticks;
    while (t) {
      const uint32_t d = m_left16 < t ? m_left16 : t;
      const int32_t gain = m_volGain > 32 ? 32 : m_volGain;
      acc += (int64_t) m_out * gain * d;
      m_left16 -= d;
      t -= d;
      if (!m_left16) {
        m_left16 = 16;
        tick();
      }
    }
    // naplno 63 × 32 = 2 016 → asi 5 000 (2,4× pulz APU)
    const int32_t x = (int32_t) (acc / ticks) * kMaster[m_reg[9] & 3] / 12;
    m_lp += (int32_t) (((int64_t) (x * 65536 - m_lp) * m_lpCoef) >> 16);
    const int32_t v = m_lp >> 16;
    out[2 * f]     += (v * m_volL) >> 8;
    out[2 * f + 1] += (v * m_volR) >> 8;
  }
}

int ChipFds::channelLevel(int ch) const
{
  if (ch != 0 || (m_reg[3] & 0x80))
    return 0;
  return (m_volGain > 32 ? 32 : m_volGain) * 15 / 32;
}

// ---------------------------------------------------------------------------
// MMC5
// ---------------------------------------------------------------------------

ChipMmc5::ChipMmc5(uint32_t clock)
{
  m_clock = clock;
  reset();
  m_tc.setup(m_clock, m_rate);
}

void ChipMmc5::setClock(uint32_t hz)
{
  m_clock = hz;
  m_tc.setup(m_clock, m_rate);
}

void ChipMmc5::setRate(uint32_t rate)
{
  m_rate = rate ? rate : 44100;
  m_tc.setup(m_clock, m_rate);
}

void ChipMmc5::reset()
{
  memset(m_reg, 0, sizeof(m_reg));
  memset(m_seq, 0, sizeof(m_seq));
  m_left[0] = m_left[1] = 2;
  m_enable = 0;
}

void ChipMmc5::write(uint32_t reg, uint8_t v)
{
  if (reg == 0x15) {
    m_enable = v & 3;
    return;
  }
  if (reg > 7)
    return;
  m_reg[reg >> 2][reg & 3] = v;
  if ((reg & 3) == 3)
    m_seq[reg >> 2] = 0;   // zápis horních bitů restartuje sekvencer (jako APU)
}

int ChipMmc5::output(int ch) const
{
  static const uint8_t kDuty[4] = { 0x02, 0x06, 0x1E, 0xF9 };   // sekvence APU, bit = krok
  if (!((m_enable >> ch) & 1))
    return 0;
  return ((kDuty[m_reg[ch][0] >> 6] >> m_seq[ch]) & 1) ? (m_reg[ch][0] & 0x0F) : 0;
}

void ChipMmc5::render(int32_t * out, int frames)
{
  for (int f = 0; f < frames; ++f) {
    const uint32_t ticks = m_tc.next();
    if (!ticks)
      continue;
    int64_t acc = 0;
    for (int ch = 0; ch < 2; ++ch) {
      const uint32_t per = 2 * ((m_reg[ch][2] | ((m_reg[ch][3] & 7) << 8)) + 1u);
      uint32_t t = ticks;
      while (t) {
        const uint32_t d = m_left[ch] < t ? m_left[ch] : t;
        acc += (int64_t) output(ch) * d;
        m_left[ch] -= d;
        t -= d;
        if (!m_left[ch]) {
          m_left[ch] = per;
          m_seq[ch] = (uint8_t) ((m_seq[ch] + 1) & 7);
        }
      }
    }
    const int32_t v = (int32_t) (acc / ticks) * kPulseUnit;
    out[2 * f]     += (v * m_volL) >> 8;
    out[2 * f + 1] += (v * m_volR) >> 8;
  }
}

int ChipMmc5::channelLevel(int ch) const
{
  return (ch >= 0 && ch < 2 && ((m_enable >> ch) & 1)) ? (m_reg[ch][0] & 0x0F) : 0;
}

// ---------------------------------------------------------------------------
// APU + rozšíření
// ---------------------------------------------------------------------------

ChipFamicom::ChipFamicom(SoundChip * expansion, uint32_t clock)
  : m_apu(clock), m_exp(expansion)
{
  m_clock = clock;
}

void ChipFamicom::reset()
{
  m_apu.reset();
  if (m_exp)
    m_exp->reset();
}

void ChipFamicom::setClock(uint32_t hz)
{
  m_clock = hz;
  m_apu.setClock(hz);
  if (m_exp)
    m_exp->setClock(hz);
}

void ChipFamicom::setRate(uint32_t rate)
{
  m_rate = rate ? rate : 44100;
  m_apu.setRate(m_rate);
  if (m_exp)
    m_exp->setRate(m_rate);
}

void ChipFamicom::write(uint32_t reg, uint8_t value)
{
  if (reg < 0x100)
    m_apu.write(reg, value);
  else if (m_exp)
    m_exp->write(reg - 0x100, value);
}

void ChipFamicom::render(int32_t * out, int frames)
{
  m_apu.render(out, frames);
  if (m_exp)
    m_exp->render(out, frames);
}

}  // namespace sound
}  // namespace acr
