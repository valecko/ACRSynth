// ChipSn76489.cpp – SN76489 / Sega PSG, popis v ChipSn76489.h.

#include "synth/chips/ChipSn76489.h"

namespace acr {
namespace sound {

namespace {

// útlum 2 dB na krok, 15 = ticho (úroveň jednoho kanálu, bipolárně ±)
const int16_t kSnLevel[16] = {
  3000, 2383, 1893, 1504, 1194, 949, 754, 599, 475, 378, 300, 238, 189, 150, 119, 0
};

inline uint32_t parity(uint32_t v)
{
  v ^= v >> 16;
  v ^= v >> 8;
  v ^= v >> 4;
  v ^= v >> 2;
  v ^= v >> 1;
  return v & 1;
}

}  // namespace

ChipSn76489::ChipSn76489(uint32_t clock)
{
  m_clock = clock;
  reset();
  updateStep();
}

void ChipSn76489::setVariant(uint16_t feedback, uint8_t width, uint8_t flags)
{
  if (feedback)
    m_feedback = feedback;
  if (width)
    m_width = width;
  m_flags = flags;
  m_lfsr = 1u << (m_width - 1);
}

void ChipSn76489::reset()
{
  for (int i = 0; i < 4; ++i) {
    m_period[i] = 0;
    m_volume[i] = 0x0F;
    m_counter[i] = 0;
    m_out[i] = 1;
  }
  m_noiseToggle = 0;
  m_lfsr = 1u << (m_width - 1);
  m_latch = 0;
  m_stereo = 0xFF;
}

void ChipSn76489::setClock(uint32_t hz)
{
  m_clock = hz;
  updateStep();
}

void ChipSn76489::setRate(uint32_t rate)
{
  m_rate = rate ? rate : 44100;
  updateStep();
}

void ChipSn76489::updateStep()
{
  m_step = (uint32_t) (((uint64_t) (m_clock / 16) << 16) / m_rate);
  m_frac = 0;
}

void ChipSn76489::write(uint32_t reg, uint8_t v)
{
  if (reg == 1) {                       // Game Gear stereo
    if (!(m_flags & FLAG_NO_STEREO))
      m_stereo = v;
    return;
  }
  uint8_t data;
  if (v & 0x80) {
    m_latch = (uint8_t) ((v >> 4) & 7);
    data = (uint8_t) (v & 0x0F);
  } else {
    data = v;
  }
  const int ch = m_latch >> 1;
  if (m_latch & 1) {                    // hlasitost
    m_volume[ch] = (uint8_t) (data & 0x0F);
  } else if (ch < 3) {                  // perioda tónu
    if (v & 0x80)
      m_period[ch] = (uint16_t) ((m_period[ch] & 0x3F0) | (data & 0x0F));
    else
      m_period[ch] = (uint16_t) ((m_period[ch] & 0x00F) | ((data & 0x3F) << 4));
  } else {                              // šum: zápis vynuluje LFSR
    m_period[3] = (uint16_t) (data & 7);
    m_lfsr = 1u << (m_width - 1);
  }
}

// tónové kanály: clock / (32*P); perioda 0/1 = konstanta (PCM), šum 0
double ChipSn76489::channelFrequency(int ch) const
{
  if (ch < 0 || ch >= 3)
    return 0.0;
  uint32_t p = m_period[ch];
  if (p == 0)
    p = (m_flags & FLAG_FREQ0_IS_0x400) ? 0x400 : 1;
  return p <= 1 ? 0.0 : m_clock / (32.0 * p);
}

const char * ChipSn76489::channelName(int ch) const
{
  static const char * const kNames[4] = { "A", "B", "C", "N" };
  return (ch >= 0 && ch < 4) ? kNames[ch] : "";
}

// hlasitost 0..15 (útlum 15 = ticho)
int ChipSn76489::channelLevel(int ch) const
{
  return (ch >= 0 && ch < 4) ? 15 - m_volume[ch] : 0;
}

// jeden tik (clock/16)
void ChipSn76489::tick()
{
  for (int ch = 0; ch < 3; ++ch) {
    if (--m_counter[ch] <= 0) {
      uint32_t p = m_period[ch];
      if (p == 0)
        p = (m_flags & FLAG_FREQ0_IS_0x400) ? 0x400 : 1;
      m_counter[ch] = (int32_t) p;
      if (p <= 1)
        m_out[ch] = 1;                  // perioda 0/1: konstantní výstup (PCM přes hlasitost)
      else
        m_out[ch] ^= 1;
    }
  }
  if (--m_counter[3] <= 0) {
    const uint32_t rate = m_period[3] & 3;
    uint32_t p;
    if (rate == 3) {
      p = m_period[2];
      if (p == 0)
        p = (m_flags & FLAG_FREQ0_IS_0x400) ? 0x400 : 1;
    } else {
      p = 0x10u << rate;
    }
    m_counter[3] = (int32_t) p;
    m_noiseToggle ^= 1;
    if (m_noiseToggle) {                // náběžná hrana: posun LFSR
      uint32_t fb;
      if (m_period[3] & 4)
        fb = parity(m_lfsr & m_feedback);   // bílý šum
      else
        fb = m_lfsr & 1;                    // periodický
      m_lfsr = (m_lfsr >> 1) | (fb << (m_width - 1));
      m_out[3] = (uint8_t) (m_lfsr & 1);
    }
  }
}

void ChipSn76489::render(int32_t * out, int frames)
{
  for (int f = 0; f < frames; ++f) {
    m_frac += m_step;
    const uint32_t ticks = m_frac >> 16;
    m_frac &= 0xFFFF;
    if (ticks == 0)
      continue;
    int32_t accL = 0, accR = 0;
    for (uint32_t t = 0; t < ticks; ++t) {
      tick();
      for (int ch = 0; ch < 4; ++ch) {
        const int32_t level = kSnLevel[m_volume[ch]];
        const int32_t v = m_out[ch] ? level : -level;
        if (m_stereo & (0x10 << ch)) accL += v;
        if (m_stereo & (0x01 << ch)) accR += v;
      }
    }
    out[2 * f]     += ((accL / (int32_t) ticks) * m_volL) >> 8;
    out[2 * f + 1] += ((accR / (int32_t) ticks) * m_volR) >> 8;
  }
}

}  // namespace sound
}  // namespace acr
