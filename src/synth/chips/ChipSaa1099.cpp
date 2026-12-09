// ChipSaa1099.cpp – Philips SAA1099, popis v ChipSaa1099.h.

#include "synth/chips/ChipSaa1099.h"

#include <string.h>

namespace acr {
namespace sound {

namespace {

const int32_t kScale = 133;   // 6 kanálů × 15 × 133 ≈ 12 000

// tvar obálky: úroveň 0..15 pro krok 0..63 (opakované tvary se točí po 32 / 16)
int envLevel(int mode, int pos)
{
  switch (mode & 7) {
    case 0: return 0;                                    // nula
    case 1: return 15;                                   // maximum
    case 2: return pos < 16 ? 15 - pos : 0;              // jednou dolů
    case 3: return 15 - (pos & 15);                      // opakovaně dolů
    case 4: return pos < 16 ? pos : (pos < 32 ? 31 - pos : 0);   // jednou trojúhelník
    case 5: { const int p = pos & 31; return p < 16 ? p : 31 - p; } // opakovaně trojúhelník
    case 6: return pos < 16 ? pos : 0;                   // jednou nahoru
    default: return pos & 15;                            // opakovaně nahoru
  }
}

bool envRepeats(int mode)
{
  return (mode & 7) == 3 || (mode & 7) == 5 || (mode & 7) == 7;
}

}  // namespace

ChipSaa1099::ChipSaa1099(uint32_t clock)
{
  m_clock = clock;
  reset();
  m_tc.setup(m_clock, m_rate);
}

void ChipSaa1099::setClock(uint32_t hz)
{
  m_clock = hz;
  m_tc.setup(m_clock, m_rate);
}

void ChipSaa1099::setRate(uint32_t rate)
{
  m_rate = rate ? rate : 44100;
  m_tc.setup(m_clock, m_rate);
}

void ChipSaa1099::reset()
{
  memset(m_regs, 0, sizeof(m_regs));
  for (int ch = 0; ch < 6; ++ch) {
    m_toneLeft[ch] = toneHalf(ch);
    m_tone[ch] = 0;
  }
  for (int n = 0; n < 2; ++n) {
    m_noiseLeft[n] = noisePeriod(n);
    m_noiseLfsr[n] = 1;
    m_envPos[n] = 0;
    m_envMode[n] = 0;
  }
}

// půlperioda tónu v taktech: clock / (2f) = 256 * (511 - n) / 2^oktáva
uint32_t ChipSaa1099::toneHalf(int ch) const
{
  const uint32_t n = m_regs[0x08 + ch];
  const uint32_t oct = (m_regs[0x10 + ch / 2] >> ((ch & 1) * 4)) & 7;
  const uint32_t p = (256u * (511u - n)) >> oct;
  return p ? p : 1;
}

uint32_t ChipSaa1099::noisePeriod(int n) const
{
  const uint32_t sel = (m_regs[0x16] >> (n * 4)) & 3;
  return sel == 3 ? 0 : (256u << sel);   // 0 = podle kanálu 0 / 3
}

void ChipSaa1099::envReset(int e)
{
  m_envPos[e] = 0;
  m_envMode[e] = m_regs[0x18 + e];
}

void ChipSaa1099::envStep(int e)
{
  const uint8_t r = m_envMode[e];
  if (!(r & 0x80))
    return;
  const int mode = (r >> 1) & 7;
  if (m_envPos[e] < 63)
    ++m_envPos[e];
  if (envRepeats(mode) && m_envPos[e] >= 32)
    m_envPos[e] = 0;
}

void ChipSaa1099::write(uint32_t reg, uint8_t value)
{
  if (reg >= 32)
    return;
  // externí takt obálky: zápis adresy registru obálky
  if ((reg == 0x18 || reg == 0x19) && (m_regs[reg] & 0xA0) == 0xA0)
    envStep((int) reg - 0x18);
  m_regs[reg] = value;
  if (reg >= 0x08 && reg <= 0x12) {
    for (int ch = 0; ch < 6; ++ch) {
      const uint32_t p = toneHalf(ch);
      if (m_toneLeft[ch] > p)
        m_toneLeft[ch] = p;
    }
  } else if (reg == 0x16) {
    for (int n = 0; n < 2; ++n) {
      const uint32_t p = noisePeriod(n);
      if (p && m_noiseLeft[n] > p)
        m_noiseLeft[n] = p;
    }
  } else if (reg == 0x18 || reg == 0x19) {
    envReset((int) reg - 0x18);
  } else if (reg == 0x1C && (value & 2)) {   // synchronizace: generátory od začátku
    for (int ch = 0; ch < 6; ++ch) {
      m_toneLeft[ch] = toneHalf(ch);
      m_tone[ch] = 0;
    }
  }
}

uint32_t ChipSaa1099::ticksToEvent() const
{
  uint32_t t = 0x10000000;
  for (int ch = 0; ch < 6; ++ch)
    if (m_toneLeft[ch] < t)
      t = m_toneLeft[ch];
  for (int n = 0; n < 2; ++n)
    if (noisePeriod(n) && m_noiseLeft[n] < t)
      t = m_noiseLeft[n];
  return t;
}

void ChipSaa1099::advance(uint32_t ticks)
{
  if (m_regs[0x1C] & 2)   // synchronizace drží generátory
    return;
  uint32_t toggles[6];
  for (int ch = 0; ch < 6; ++ch) {
    toggles[ch] = countDown(&m_toneLeft[ch], toneHalf(ch), ticks);
    if (toggles[ch] & 1)
      m_tone[ch] ^= 1;
  }
  // obálky: takt z přetečení kanálu 1 / 4 (interní)
  for (int e = 0; e < 2; ++e)
    if ((m_envMode[e] & 0xA0) == 0x80)
      for (uint32_t k = 0; k < toggles[1 + 3 * e] && k < 64; ++k)
        envStep(e);
  for (int n = 0; n < 2; ++n) {
    const uint32_t per = noisePeriod(n);
    uint32_t shifts = per ? countDown(&m_noiseLeft[n], per, ticks) : toggles[3 * n];
    if (shifts > 18)
      shifts = 18;
    while (shifts--) {
      const uint32_t x = m_noiseLfsr[n];
      const uint32_t bit = ((x >> 17) ^ (x >> 10)) & 1;   // 18 bitů
      m_noiseLfsr[n] = ((x << 1) | (bit ^ 1)) & 0x3FFFF;
    }
  }
}

void ChipSaa1099::levels(int32_t & l, int32_t & r) const
{
  l = r = 0;
  if (!(m_regs[0x1C] & 1))
    return;
  for (int ch = 0; ch < 6; ++ch) {
    const bool fe = (m_regs[0x14] >> ch) & 1;
    const bool ne = (m_regs[0x15] >> ch) & 1;
    if (!fe && !ne)
      continue;
    // 0..2: tón / šum (průměr, když hrají oba)
    int on2;
    if (fe && ne)
      on2 = m_tone[ch] + (int) (m_noiseLfsr[ch / 3] & 1);
    else if (fe)
      on2 = m_tone[ch] * 2;
    else
      on2 = (int) (m_noiseLfsr[ch / 3] & 1) * 2;
    int al = m_regs[ch] & 0x0F, ar = m_regs[ch] >> 4;
    if (ch == 2 || ch == 5) {
      const int e = ch / 3;
      const uint8_t er = m_envMode[e];
      if (er & 0x80) {
        int lev = envLevel((er >> 1) & 7, m_envPos[e]);
        if (er & 0x10)
          lev &= 0x0E;   // rozlišení 3 bity
        const int levR = (er & 1) ? 15 - lev : lev;
        al = al * lev / 15;
        ar = ar * levR / 15;
      }
    }
    l += al * on2;
    r += ar * on2;
  }
}

void ChipSaa1099::render(int32_t * out, int frames)
{
  for (int f = 0; f < frames; ++f) {
    const uint32_t ticks = m_tc.next();
    if (!ticks)
      continue;
    int64_t accL = 0, accR = 0;
    uint32_t t = ticks;
    while (t) {
      const uint32_t e = ticksToEvent();
      const uint32_t d = e < t ? e : t;
      int32_t l, r;
      levels(l, r);
      accL += (int64_t) l * d;
      accR += (int64_t) r * d;
      advance(d);
      t -= d;
    }
    out[2 * f]     += (int32_t) ((accL / ticks) * kScale / 2 * m_volL >> 8);
    out[2 * f + 1] += (int32_t) ((accR / ticks) * kScale / 2 * m_volR >> 8);
  }
}

const char * ChipSaa1099::channelName(int ch) const
{
  static const char * const kNames[6] = { "1", "2", "3", "4", "5", "6" };
  return (ch >= 0 && ch < 6) ? kNames[ch] : "";
}

int ChipSaa1099::channelLevel(int ch) const
{
  if (ch < 0 || ch >= 6 || !(m_regs[0x1C] & 1))
    return 0;
  if (!(((m_regs[0x14] | m_regs[0x15]) >> ch) & 1))
    return 0;
  const int l = m_regs[ch] & 0x0F, r = m_regs[ch] >> 4;
  return l > r ? l : r;
}

double ChipSaa1099::channelFrequency(int ch) const
{
  if (ch < 0 || ch >= 6 || !((m_regs[0x14] >> ch) & 1))
    return 0.0;
  return m_clock / (2.0 * toneHalf(ch));
}

}  // namespace sound
}  // namespace acr
