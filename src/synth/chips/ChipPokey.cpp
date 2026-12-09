// ChipPokey.cpp – Atari POKEY, popis v ChipPokey.h.

#include "synth/chips/ChipPokey.h"

#include <string.h>

namespace acr {
namespace sound {

namespace {

const int32_t kScale = 200;   // 4 kanály × 15 × 200 = 12 000

// polynom (LFSR) délky 2^bits - 1 jako pole bitů (bit i v bajtu i/8)
std::vector<uint8_t> makePoly(int bits, int tap)
{
  const uint32_t len = (1u << bits) - 1;
  std::vector<uint8_t> v((len + 7) / 8, 0);
  uint32_t x = len;   // samé jedničky
  for (uint32_t i = 0; i < len; ++i) {
    if (x & 1)
      v[i >> 3] |= (uint8_t) (1 << (i & 7));
    const uint32_t fb = ((x >> 0) ^ (x >> tap)) & 1;
    x = (x >> 1) | (fb << (bits - 1));
  }
  return v;
}

}  // namespace

ChipPokey::ChipPokey(uint32_t clock)
{
  m_clock = clock;
  m_poly4 = makePoly(4, 1);
  m_poly5 = makePoly(5, 2);
  m_poly9 = makePoly(9, 4);
  m_poly17 = makePoly(17, 5);
  reset();
  m_tc.setup(m_clock, m_rate);
}

void ChipPokey::setClock(uint32_t hz)
{
  m_clock = hz;
  m_tc.setup(m_clock, m_rate);
}

void ChipPokey::setRate(uint32_t rate)
{
  m_rate = rate ? rate : 44100;
  m_tc.setup(m_clock, m_rate);
}

void ChipPokey::reset()
{
  memset(m_regs, 0, sizeof(m_regs));
  memset(m_out, 0, sizeof(m_out));
  m_filter[0] = m_filter[1] = 0;
  m_time = 0;
  restartCounters();
}

void ChipPokey::restartCounters()
{
  for (int ch = 0; ch < 4; ++ch) {
    const uint32_t p = period(ch);
    m_left[ch] = p ? p : 0x10000000;
  }
}

uint32_t ChipPokey::period(int ch) const
{
  const uint8_t ctl = m_regs[8];
  const uint32_t base = (ctl & 0x01) ? 114 : 28;
  switch (ch) {
    case 0:
      if (ctl & 0x10) return 0;   // spojeno s kanálem 2
      return (ctl & 0x40) ? m_regs[0] + 4u : (m_regs[0] + 1u) * base;
    case 1:
      if (ctl & 0x10) {
        const uint32_t f = ((uint32_t) m_regs[2] << 8) | m_regs[0];
        return (ctl & 0x40) ? f + 7 : (f + 1) * base;
      }
      return (m_regs[2] + 1u) * base;
    case 2:
      if (ctl & 0x08) return 0;   // spojeno s kanálem 4
      return (ctl & 0x20) ? m_regs[4] + 4u : (m_regs[4] + 1u) * base;
    default:
      if (ctl & 0x08) {
        const uint32_t f = ((uint32_t) m_regs[6] << 8) | m_regs[4];
        return (ctl & 0x20) ? f + 7 : (f + 1) * base;
      }
      return (m_regs[6] + 1u) * base;
  }
}

bool ChipPokey::polyBit(const std::vector<uint8_t> & bits, uint32_t len) const
{
  const uint32_t i = (uint32_t) (m_time % len);
  return (bits[i >> 3] >> (i & 7)) & 1;
}

void ChipPokey::expire(int ch)
{
  const uint8_t c = m_regs[1 + 2 * ch];
  // horní propusti: kanál 3 vzorkuje kanál 1, kanál 4 kanál 2
  if (ch == 2 && (m_regs[8] & 0x04)) m_filter[0] = m_out[0];
  if (ch == 3 && (m_regs[8] & 0x02)) m_filter[1] = m_out[1];
  if (!(c & 0x80) && !polyBit(m_poly5, 31))
    return;
  if (c & 0x20)
    m_out[ch] ^= 1;
  else if (c & 0x40)
    m_out[ch] = polyBit(m_poly4, 15);
  else
    m_out[ch] = (m_regs[8] & 0x80) ? polyBit(m_poly9, 511) : polyBit(m_poly17, 131071);
}

void ChipPokey::write(uint32_t reg, uint8_t value)
{
  if (reg >= 16)
    return;
  m_regs[reg] = value;
  if (reg == 9) {             // STIMER
    restartCounters();
    return;
  }
  if (reg <= 8 && !(reg & 1 && reg < 8)) {   // AUDF a AUDCTL mění periody
    for (int ch = 0; ch < 4; ++ch) {
      const uint32_t p = period(ch);
      if (!p)
        m_left[ch] = 0x10000000;
      else if (m_left[ch] > p)
        m_left[ch] = p;
    }
  }
}

int32_t ChipPokey::level() const
{
  int32_t sum = 0;
  for (int ch = 0; ch < 4; ++ch) {
    const uint8_t c = m_regs[1 + 2 * ch];
    const int vol = c & 0x0F;
    if (!vol)
      continue;
    if (c & 0x10) {          // jen hlasitost (DAC)
      sum += vol;
      continue;
    }
    if (!period(ch))
      continue;
    uint8_t o = m_out[ch];
    if (ch == 0 && (m_regs[8] & 0x04)) o ^= m_filter[0];
    if (ch == 1 && (m_regs[8] & 0x02)) o ^= m_filter[1];
    if (o)
      sum += vol;
  }
  return sum;
}

void ChipPokey::render(int32_t * out, int frames)
{
  for (int f = 0; f < frames; ++f) {
    const uint32_t ticks = m_tc.next();
    if (!ticks)
      continue;
    int64_t acc = 0;
    uint32_t t = ticks;
    while (t) {
      uint32_t d = t;
      for (int ch = 0; ch < 4; ++ch)
        if (m_left[ch] < d)
          d = m_left[ch];
      acc += (int64_t) level() * d;
      m_time += d;
      t -= d;
      for (int ch = 0; ch < 4; ++ch) {
        m_left[ch] -= d;
        if (m_left[ch] == 0) {
          const uint32_t p = period(ch);
          m_left[ch] = p ? p : 0x10000000;
          expire(ch);
        }
      }
    }
    const int32_t v = (int32_t) (acc / ticks) * kScale;
    out[2 * f]     += (v * m_volL) >> 8;
    out[2 * f + 1] += (v * m_volR) >> 8;
  }
}

const char * ChipPokey::channelName(int ch) const
{
  static const char * const kNames[4] = { "1", "2", "3", "4" };
  return (ch >= 0 && ch < 4) ? kNames[ch] : "";
}

int ChipPokey::channelLevel(int ch) const
{
  if (ch < 0 || ch >= 4)
    return 0;
  const uint8_t c = m_regs[1 + 2 * ch];
  return ((c & 0x10) || period(ch)) ? (c & 0x0F) : 0;
}

double ChipPokey::channelFrequency(int ch) const
{
  if (ch < 0 || ch >= 4)
    return 0.0;
  const uint8_t c = m_regs[1 + 2 * ch];
  const uint32_t p = period(ch);
  if (!p || (c & 0xB0) != 0xA0)   // jen čistý tón (bity 7 a 5, ne „jen hlasitost“)
    return 0.0;
  return m_clock / (2.0 * p);
}

}  // namespace sound
}  // namespace acr
