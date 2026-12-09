// ChipK051649.cpp – Konami SCC, popis v ChipK051649.h.

#include "synth/chips/ChipK051649.h"

#include <string.h>

namespace acr {
namespace sound {

ChipK051649::ChipK051649(uint32_t clock)
{
  m_clock = clock;
  reset();
  m_tc.setup(m_clock * 2, m_rate);   // krok vlny po (F+1) taktech 2·clock
}

void ChipK051649::setClock(uint32_t hz)
{
  m_clock = hz;
  m_tc.setup(m_clock * 2, m_rate);   // krok vlny po (F+1) taktech 2·clock
}

void ChipK051649::setRate(uint32_t rate)
{
  m_rate = rate ? rate : 44100;
  m_tc.setup(m_clock * 2, m_rate);   // krok vlny po (F+1) taktech 2·clock
}

void ChipK051649::reset()
{
  memset(m_wave, 0, sizeof(m_wave));
  memset(m_freq, 0, sizeof(m_freq));
  memset(m_volume, 0, sizeof(m_volume));
  memset(m_pos, 0, sizeof(m_pos));
  m_keyOn = 0;
  for (int ch = 0; ch < 5; ++ch)
    m_left[ch] = 1;
}

void ChipK051649::write(uint32_t reg, uint8_t v)
{
  const uint32_t port = reg >> 8, a = reg & 0xFF;
  switch (port) {
    case 0:                                   // vlna K051649 (kanály 4 a 5 sdílí)
      if (a < 0x80) {
        m_wave[a >> 5][a & 31] = (int8_t) v;
        if (a >= 0x60)
          m_wave[4][a & 31] = (int8_t) v;
      }
      break;
    case 1:
      if (a < 10) {
        const int ch = (int) (a >> 1);
        if (a & 1)
          m_freq[ch] = (uint16_t) ((m_freq[ch] & 0xFF) | ((v & 0x0F) << 8));
        else
          m_freq[ch] = (uint16_t) ((m_freq[ch] & 0xF00) | v);
        m_left[ch] = m_freq[ch] + 1u;       // zápis frekvence restartuje čítač
      }
      break;
    case 2:
      if (a < 5)
        m_volume[a] = v & 0x0F;
      break;
    case 3:
      m_keyOn = v & 0x1F;
      break;
    case 4:                                   // vlna SCC+ (5 samostatných)
      if (a < 0xA0)
        m_wave[a >> 5][a & 31] = (int8_t) v;
      break;
  }
}

void ChipK051649::render(int32_t * out, int frames)
{
  for (int f = 0; f < frames; ++f) {
    const uint32_t ticks = m_tc.next();
    if (!ticks)
      continue;
    int64_t acc = 0;
    for (int ch = 0; ch < 5; ++ch) {
      if (!active(ch))
        continue;
      const uint32_t per = m_freq[ch] + 1u;
      const int vol = m_volume[ch];
      uint32_t t = ticks;
      while (t) {
        const uint32_t d = m_left[ch] < t ? m_left[ch] : t;
        acc += (int64_t) m_wave[ch][m_pos[ch]] * vol * d;
        m_left[ch] -= d;
        t -= d;
        if (!m_left[ch]) {
          m_left[ch] = per;
          m_pos[ch] = (uint8_t) ((m_pos[ch] + 1) & 31);
        }
      }
    }
    const int32_t v = (int32_t) (acc / ticks) * 5 / 4;   // 5 × 128 × 15 × 5/4 = 12 000
    out[2 * f]     += (v * m_volL) >> 8;
    out[2 * f + 1] += (v * m_volR) >> 8;
  }
}

const char * ChipK051649::channelName(int ch) const
{
  static const char * const kNames[5] = { "1", "2", "3", "4", "5" };
  return (ch >= 0 && ch < 5) ? kNames[ch] : "";
}

int ChipK051649::channelLevel(int ch) const
{
  return (ch >= 0 && ch < 5 && active(ch)) ? m_volume[ch] : 0;
}

double ChipK051649::channelFrequency(int ch) const
{
  return (ch >= 0 && ch < 5 && active(ch)) ? m_clock / (16.0 * (m_freq[ch] + 1)) : 0.0;
}

}  // namespace sound
}  // namespace acr
