// ChipHandheld.cpp – WonderSwan, Virtual Boy VSU a Atari Lynx, popis v ChipHandheld.h.
//
// This file is part of ACRSynth (mt32-pi fork), GPLv3+.

#include "synth/chips/ChipHandheld.h"

#include <string.h>

namespace acr {
namespace sound {

namespace {
  // odbočky 15bitového LFSR šumu (WonderSwan, VSU)
  const uint8_t kNoiseTap[8] = { 14, 10, 13, 4, 8, 6, 9, 11 };
}

// ---------------------------------------------------------------------------
// WonderSwan
// ---------------------------------------------------------------------------

ChipWonderSwan::ChipWonderSwan(uint32_t clock)
{
  m_clock = clock;
  reset();
  m_tc.setup(m_clock, m_rate);
}

void ChipWonderSwan::setClock(uint32_t hz)
{
  m_clock = hz;
  m_tc.setup(m_clock, m_rate);
}

void ChipWonderSwan::setRate(uint32_t rate)
{
  m_rate = rate ? rate : 44100;
  m_tc.setup(m_clock, m_rate);
}

void ChipWonderSwan::reset()
{
  memset(m_reg, 0, sizeof(m_reg));
  memset(m_pos, 0, sizeof(m_pos));
  for (int ch = 0; ch < 4; ++ch)
    m_left[ch] = 2048;
  m_lfsr = 0;
  m_noiseOut = 0;
}

void ChipWonderSwan::write(uint32_t reg, uint8_t v)
{
  if (reg >= sizeof(m_reg))
    return;
  m_reg[reg] = v;
  if (reg == 0x8E && (v & 0x08))
    m_lfsr = 0;
}

int ChipWonderSwan::sample(int ch) const
{
  if (ch == 3 && (m_reg[0x90] & 0x80))
    return m_noiseOut;
  return (m_reg[ch * 16 + (m_pos[ch] >> 1)] >> ((m_pos[ch] & 1) * 4)) & 0x0F;
}

void ChipWonderSwan::step(int ch)
{
  if (ch == 3 && (m_reg[0x90] & 0x80)) {
    if (m_reg[0x8E] & 0x10) {
      const unsigned bit = ~((m_lfsr >> 7) ^ (m_lfsr >> kNoiseTap[m_reg[0x8E] & 7])) & 1;
      m_lfsr = (uint16_t) (((m_lfsr << 1) | bit) & 0x7FFF);
      m_noiseOut = bit ? 15 : 0;
    }
    return;
  }
  m_pos[ch] = (uint8_t) ((m_pos[ch] + 1) & 31);
}

void ChipWonderSwan::render(int32_t * out, int frames)
{
  for (int f = 0; f < frames; ++f) {
    const uint32_t ticks = m_tc.next();
    if (!ticks)
      continue;
    int64_t accL = 0, accR = 0;
    for (int ch = 0; ch < 4; ++ch) {
      if (!((m_reg[0x90] >> ch) & 1))
        continue;
      const int volL = m_reg[0x88 + ch] >> 4, volR = m_reg[0x88 + ch] & 0x0F;
      const uint32_t per = 2048u - ((m_reg[0x80 + 2 * ch] | (m_reg[0x81 + 2 * ch] << 8)) & 0x7FF);
      uint32_t t = ticks;
      while (t) {
        const uint32_t d = m_left[ch] < t ? m_left[ch] : t;
        const int s = sample(ch);
        accL += (int64_t) s * volL * d;
        accR += (int64_t) s * volR * d;
        m_left[ch] -= d;
        t -= d;
        if (!m_left[ch]) {
          m_left[ch] = per;
          step(ch);
        }
      }
    }
    // kanál naplno 15 × 15 = 225 → asi 2 000
    const int32_t l = (int32_t) (accL / ticks) * 9, r = (int32_t) (accR / ticks) * 9;
    out[2 * f]     += (l * m_volL) >> 8;
    out[2 * f + 1] += (r * m_volR) >> 8;
  }
}

int ChipWonderSwan::channelLevel(int ch) const
{
  if (ch < 0 || ch > 3 || !((m_reg[0x90] >> ch) & 1))
    return 0;
  const int l = m_reg[0x88 + ch] >> 4, r = m_reg[0x88 + ch] & 0x0F;
  return l > r ? l : r;
}

// ---------------------------------------------------------------------------
// Virtual Boy VSU
// ---------------------------------------------------------------------------

ChipVsu::ChipVsu(uint32_t clock)
{
  m_clock = clock;
  reset();
  m_tc.setup(m_clock, m_rate);
}

void ChipVsu::setClock(uint32_t hz)
{
  m_clock = hz;
  m_tc.setup(m_clock, m_rate);
}

void ChipVsu::setRate(uint32_t rate)
{
  m_rate = rate ? rate : 44100;
  m_tc.setup(m_clock, m_rate);
}

void ChipVsu::reset()
{
  memset(m_reg, 0, sizeof(m_reg));
  memset(m_wave, 0, sizeof(m_wave));
  memset(m_env, 0, sizeof(m_env));
  memset(m_on, 0, sizeof(m_on));
  memset(m_pos, 0, sizeof(m_pos));
  for (int ch = 0; ch < 6; ++ch)
    m_left[ch] = 2048;
  m_lfsr = 1;
}

uint32_t ChipVsu::period(int ch) const
{
  const uint32_t n = 2048u - ((m_reg[ch][2] | (m_reg[ch][3] << 8)) & 0x7FF);
  return ch == 5 ? 10 * n : n;
}

void ChipVsu::write(uint32_t reg, uint8_t v)
{
  if (reg >= 0x100) {
    reg -= 0x100;
    if (reg < 5 * 32)
      m_wave[reg >> 5][reg & 31] = v & 0x3F;
    return;
  }
  const uint32_t ch = reg >> 3, field = reg & 7;
  if (ch > 5 || field > 6)
    return;
  m_reg[ch][field] = v;
  if (field == 0) {                          // INT: start kanálu od začátku vlny
    m_on[ch] = v & 0x80;
    if (m_on[ch]) {
      m_pos[ch] = 0;
      m_left[ch] = period(ch);
      if (ch == 5)
        m_lfsr = 1;
    }
  } else if (field == 4)
    m_env[ch] = v >> 4;
}

int ChipVsu::sample(int ch) const
{
  if (ch == 5)
    return (~m_lfsr & 1) ? 63 : 0;
  const uint8_t w = m_reg[ch][6] & 7;
  return w < 5 ? m_wave[w][m_pos[ch]] : 0;
}

void ChipVsu::render(int32_t * out, int frames)
{
  for (int f = 0; f < frames; ++f) {
    const uint32_t ticks = m_tc.next();
    if (!ticks)
      continue;
    int64_t accL = 0, accR = 0;
    for (int ch = 0; ch < 6; ++ch) {
      if (!m_on[ch])
        continue;
      int ampL = m_env[ch] * (m_reg[ch][1] >> 4), ampR = m_env[ch] * (m_reg[ch][1] & 0x0F);
      if (ampL)
        ampL = (ampL >> 3) + 1;
      if (ampR)
        ampR = (ampR >> 3) + 1;
      const uint32_t per = period(ch);
      uint32_t t = ticks;
      while (t) {
        const uint32_t d = m_left[ch] < t ? m_left[ch] : t;
        const int s = sample(ch);
        accL += (int64_t) s * ampL * d;
        accR += (int64_t) s * ampR * d;
        m_left[ch] -= d;
        t -= d;
        if (!m_left[ch]) {
          m_left[ch] = per;
          if (ch == 5) {
            const unsigned bit = ((m_lfsr >> 7) ^ (m_lfsr >> kNoiseTap[(m_reg[5][5] >> 4) & 7])) & 1;
            m_lfsr = (uint16_t) (((m_lfsr << 1) & 0x7FFF) | bit);
          } else
            m_pos[ch] = (uint8_t) ((m_pos[ch] + 1) & 31);
        }
      }
    }
    // kanál naplno 63 × 29 = 1 827
    const int32_t l = (int32_t) (accL / ticks), r = (int32_t) (accR / ticks);
    out[2 * f]     += (l * m_volL) >> 8;
    out[2 * f + 1] += (r * m_volR) >> 8;
  }
}

int ChipVsu::channelLevel(int ch) const
{
  return (ch >= 0 && ch < 6 && m_on[ch]) ? m_env[ch] : 0;
}

// ---------------------------------------------------------------------------
// Atari Lynx (Mikey)
// ---------------------------------------------------------------------------

ChipLynx::ChipLynx(uint32_t clock)
{
  m_clock = clock;
  reset();
  m_tc.setup(m_clock, m_rate);
}

void ChipLynx::setClock(uint32_t hz)
{
  m_clock = hz;
  m_tc.setup(m_clock, m_rate);
}

void ChipLynx::setRate(uint32_t rate)
{
  m_rate = rate ? rate : 44100;
  m_tc.setup(m_clock, m_rate);
}

void ChipLynx::reset()
{
  memset(m_reg, 0, sizeof(m_reg));
  memset(m_shift, 0, sizeof(m_shift));
  memset(m_atten, 0xFF, sizeof(m_atten));
  for (int ch = 0; ch < 4; ++ch)
    m_left[ch] = 1;
  m_pan = 0;
  m_stereo = 0;
}

void ChipLynx::write(uint32_t reg, uint8_t v)
{
  if (reg < 0x20) {
    const uint32_t ch = reg >> 3, a = reg & 7;
    m_reg[ch][a] = v;
    if (a == 3)
      m_shift[ch] = (uint16_t) ((m_shift[ch] & 0xF00) | v);
    else if (a == 7)
      m_shift[ch] = (uint16_t) ((m_shift[ch] & 0x0FF) | ((v & 0xF0) << 4));
    else if ((a == 4 || a == 5) && m_left[ch] > period(ch))
      m_left[ch] = period(ch);
  } else if (reg < 0x24)
    m_atten[reg - 0x20] = v;
  else if (reg == 0x24)
    m_pan = v;
  else if (reg == 0x30)
    m_stereo = v;
}

int ChipLynx::output(int ch) const
{
  const int vol = (int8_t) m_reg[ch][0];
  return (m_shift[ch] & 1) ? vol : -vol;
}

void ChipLynx::render(int32_t * out, int frames)
{
  for (int f = 0; f < frames; ++f) {
    const uint32_t ticks = m_tc.next();
    if (!ticks)
      continue;
    int64_t accL = 0, accR = 0;
    for (int ch = 0; ch < 4; ++ch) {
      // váha strany ×15: ATTEN při MPAN, jinak plná; MSTEREO vypíná stranu
      const int wL = ((m_stereo >> (ch + 4)) & 1) ? 0 : (((m_pan >> (ch + 4)) & 1) ? m_atten[ch] >> 4 : 15);
      const int wR = ((m_stereo >> ch) & 1) ? 0 : (((m_pan >> ch) & 1) ? m_atten[ch] & 0x0F : 15);
      if (!(m_reg[ch][5] & 0x08)) {          // časovač stojí: výstup se drží
        accL += (int64_t) output(ch) * wL * ticks;
        accR += (int64_t) output(ch) * wR * ticks;
        continue;
      }
      const uint32_t taps = (m_reg[ch][1] & 0x3F) | ((m_reg[ch][1] & 0xC0) << 4) | (m_reg[ch][5] & 0x80);
      const uint32_t per = period(ch);
      uint32_t t = ticks;
      while (t) {
        const uint32_t d = m_left[ch] < t ? m_left[ch] : t;
        const int o = output(ch);
        accL += (int64_t) o * wL * d;
        accR += (int64_t) o * wR * d;
        m_left[ch] -= d;
        t -= d;
        if (!m_left[ch]) {
          m_left[ch] = per;
          const unsigned bit = ~__builtin_parity(m_shift[ch] & taps) & 1;
          m_shift[ch] = (uint16_t) (((m_shift[ch] << 1) | bit) & 0xFFF);
        }
      }
    }
    // kanál naplno 127 × 15 → asi 2 000
    const int32_t l = (int32_t) (accL / ticks), r = (int32_t) (accR / ticks);
    out[2 * f]     += (l * m_volL) >> 8;
    out[2 * f + 1] += (r * m_volR) >> 8;
  }
}

int ChipLynx::channelLevel(int ch) const
{
  if (ch < 0 || ch > 3 || !(m_reg[ch][5] & 0x08))
    return 0;
  const int vol = (int8_t) m_reg[ch][0];
  return (vol < 0 ? -vol : vol) >> 3;
}

}  // namespace sound
}  // namespace acr
