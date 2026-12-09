// ChipHuC6280.cpp – HuC6280 PSG, popis v ChipHuC6280.h.

#include "synth/chips/ChipHuC6280.h"

#include <math.h>
#include <string.h>

namespace acr {
namespace sound {

ChipHuC6280::ChipHuC6280(uint32_t clock)
{
  m_clock = clock;
  // útlum po 1,5 dB: index 0 = plná (125), 31 = ticho
  for (int i = 0; i < 31; ++i)
    m_volTable[i] = (int32_t) (125.0 * pow(10.0, -1.5 * i / 20.0) + 0.5);
  m_volTable[31] = 0;
  reset();
  m_tc.setup(m_clock, m_rate);
}

void ChipHuC6280::setClock(uint32_t hz)
{
  m_clock = hz;
  m_tc.setup(m_clock, m_rate);
}

void ChipHuC6280::setRate(uint32_t rate)
{
  m_rate = rate ? rate : 44100;
  m_tc.setup(m_clock, m_rate);
}

void ChipHuC6280::reset()
{
  for (int i = 0; i < 6; ++i) {
    m_ch[i] = Chan();
    memset(m_ch[i].wave, 0, sizeof(m_ch[i].wave));
  }
  m_select = 0;
  m_main = 0;
}

uint32_t ChipHuC6280::period(int ch) const
{
  const uint32_t f = m_ch[ch].freq;
  return f ? f : 4096;
}

void ChipHuC6280::write(uint32_t reg, uint8_t v)
{
  Chan & c = m_ch[m_select];
  switch (reg) {
    case 0: if ((v & 7) < 6) m_select = v & 7; break;
    case 1: m_main = v; break;
    case 2: c.freq = (uint16_t) ((c.freq & 0xF00) | v); break;
    case 3: c.freq = (uint16_t) ((c.freq & 0x0FF) | ((v & 0x0F) << 8)); break;
    case 4:
      if ((v & 0x40) && !(v & 0x80))   // DDA bez zapnutí: index vlny na začátek
        c.index = 0;
      if ((c.control & 0x80) && !(v & 0x80))
        c.pos = 0;
      c.control = v;
      break;
    case 5: c.balance = v; break;
    case 6:
      if (c.control & 0x40) {
        c.dda = v & 0x1F;
      } else if (!(c.control & 0x80)) {
        c.wave[c.index] = v & 0x1F;
        c.index = (uint8_t) ((c.index + 1) & 31);
      }
      break;
    case 7: if (m_select >= 4) c.noise = v; break;
    default: break;   // 8, 9: LFO
  }
}

int ChipHuC6280::sample(int ch) const
{
  const Chan & c = m_ch[ch];
  if (c.control & 0x40)
    return c.dda - 16;
  if (noiseOn(ch))
    return (c.lfsr & 1) ? 15 : -16;
  return c.wave[c.pos] - 16;
}

int ChipHuC6280::gain(int ch, bool right) const
{
  const Chan & c = m_ch[ch];
  if (!(c.control & 0x80))
    return 0;
  const int main = right ? (m_main & 0x0F) : (m_main >> 4);
  const int bal = right ? (c.balance & 0x0F) : (c.balance >> 4);
  const int att = (0x1F - (c.control & 0x1F)) + 2 * (0x0F - main) + 2 * (0x0F - bal);
  return att >= 31 ? 0 : m_volTable[att];
}

void ChipHuC6280::render(int32_t * out, int frames)
{
  for (int f = 0; f < frames; ++f) {
    const uint32_t ticks = m_tc.next();
    if (!ticks)
      continue;
    int64_t accL = 0, accR = 0;
    for (int ch = 0; ch < 6; ++ch) {
      Chan & c = m_ch[ch];
      const int gl = gain(ch, false), gr = gain(ch, true);
      if (!gl && !gr)
        continue;
      int64_t acc = 0;
      if (c.control & 0x40) {                 // DDA: přímá hodnota
        acc = (int64_t) sample(ch) * ticks;
      } else if (noiseOn(ch)) {
        const uint32_t per = (uint32_t) (((c.noise & 0x1F) ^ 0x1F) + 1) * 64;
        uint32_t t = ticks;
        while (t) {
          const uint32_t d = c.noiseLeft < t ? c.noiseLeft : t;
          acc += (int64_t) sample(ch) * d;
          c.noiseLeft -= d;
          t -= d;
          if (!c.noiseLeft) {
            c.noiseLeft = per;
            const uint32_t bit = ((c.lfsr >> 0) ^ (c.lfsr >> 1) ^ (c.lfsr >> 11) ^ (c.lfsr >> 12) ^ (c.lfsr >> 17)) & 1;
            c.lfsr = (c.lfsr >> 1) | (bit << 17);
          }
        }
      } else {
        const uint32_t per = period(ch);
        if (per < 8) {                        // ultrazvuk: průměr vlny
          int sum = 0;
          for (int i = 0; i < 32; ++i)
            sum += c.wave[i] - 16;
          acc = (int64_t) sum * ticks / 32;
        } else {
          uint32_t t = ticks;
          while (t) {
            const uint32_t d = c.left < t ? c.left : t;
            acc += (int64_t) (c.wave[c.pos] - 16) * d;
            c.left -= d;
            t -= d;
            if (!c.left) {
              c.left = per;
              c.pos = (uint8_t) ((c.pos + 1) & 31);
            }
          }
        }
      }
      accL += acc * gl;
      accR += acc * gr;
    }
    // 6 kanálů × 16 × 125 = 12 000
    out[2 * f]     += (int32_t) ((accL / ticks) * m_volL >> 8);
    out[2 * f + 1] += (int32_t) ((accR / ticks) * m_volR >> 8);
  }
}

const char * ChipHuC6280::channelName(int ch) const
{
  static const char * const kNames[6] = { "1", "2", "3", "4", "5", "6" };
  return (ch >= 0 && ch < 6) ? kNames[ch] : "";
}

int ChipHuC6280::channelLevel(int ch) const
{
  if (ch < 0 || ch >= 6)
    return 0;
  const int g = gain(ch, false) > gain(ch, true) ? gain(ch, false) : gain(ch, true);
  return g * 15 / 125;
}

double ChipHuC6280::channelFrequency(int ch) const
{
  if (ch < 0 || ch >= 6 || !(m_ch[ch].control & 0x80) || (m_ch[ch].control & 0x40) || noiseOn(ch))
    return 0.0;
  return m_clock / (32.0 * period(ch));
}

}  // namespace sound
}  // namespace acr
