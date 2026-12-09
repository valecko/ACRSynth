// ChipAy8910.cpp – AY-3-8910 / YM2149 po událostech, popis v ChipAy8910.h.

#include "synth/chips/ChipAy8910.h"

#include <string.h>

namespace acr {
namespace sound {

namespace {

// Hlasitost → úroveň 0..4000 (DAC změřený u ayumi, normováno).
const int16_t kAyLevel[16] = {
  0, 40, 58, 84, 123, 182, 258, 429, 506, 820, 1169, 1491, 1970, 2541, 3222, 4000
};
const int16_t kYmLevel[32] = {
  0, 0, 19, 31, 44, 56, 68, 80, 97, 119, 140, 162, 194, 233, 272, 311,
  370, 444, 519, 594, 707, 846, 986, 1124, 1335, 1602, 1870, 2138, 2541, 3032, 3520, 4000
};

// masky platných bitů registrů R0..R15
const uint8_t kRegMask[16] = {
  0xff, 0x0f, 0xff, 0x0f, 0xff, 0x0f, 0x1f, 0xff,
  0x1f, 0x1f, 0x1f, 0xff, 0xff, 0x0f, 0xff, 0xff
};

// čítač s periodou per a zbytkem *left posunout o ticks; vrací počet přetečení
inline uint32_t countDown(uint32_t * left, uint32_t per, uint32_t ticks)
{
  if (ticks < *left) {
    *left -= ticks;
    return 0;
  }
  ticks -= *left;              // první přetečení
  *left = per - ticks % per;
  return 1 + ticks / per;
}

}  // namespace

ChipAy8910::ChipAy8910(bool ym2149, uint32_t clock)
  : m_ym(ym2149)
{
  m_clock = clock;
  setStereo(STEREO_ABC);
  reset();
  updateStep();
}

void ChipAy8910::setStereo(Stereo mode)
{
  // podíl kanálu na levé/pravé straně (256 = celý)
  static const int kSide = 256, kOther = 85, kMid = 181;
  int l[3], r[3];
  switch (mode) {
    case STEREO_MONO:
      for (int c = 0; c < 3; ++c) l[c] = r[c] = kMid;
      break;
    case STEREO_ACB:   // A vlevo, C střed, B vpravo
      l[0] = kSide; r[0] = kOther;
      l[1] = kOther; r[1] = kSide;
      l[2] = kMid; r[2] = kMid;
      break;
    default:           // ABC: A vlevo, B střed, C vpravo
      l[0] = kSide; r[0] = kOther;
      l[1] = kMid; r[1] = kMid;
      l[2] = kOther; r[2] = kSide;
      break;
  }
  for (int c = 0; c < 3; ++c) {
    m_panL[c] = l[c];
    m_panR[c] = r[c];
  }
}

void ChipAy8910::setClock(uint32_t hz)
{
  m_clock = hz;
  updateStep();
}

void ChipAy8910::setRate(uint32_t rate)
{
  m_rate = rate ? rate : 44100;
  updateStep();
}

void ChipAy8910::updateStep()
{
  m_step = (uint32_t) (((uint64_t) m_clock << 16) / m_rate);
  m_frac = 0;
}

uint32_t ChipAy8910::toneHalf(int ch) const
{
  const uint32_t p = ((uint32_t) (m_regs[2 * ch + 1] & 0x0f) << 8) | m_regs[2 * ch];
  return (p ? p : 1) * 8;
}

uint32_t ChipAy8910::noisePeriod() const
{
  const uint32_t n = m_regs[6] & 0x1f;
  return (n ? n : 1) * 16;
}

uint32_t ChipAy8910::envPeriod() const
{
  const uint32_t e = ((uint32_t) m_regs[12] << 8) | m_regs[11];
  // AY: 16 kroků po 16*E, YM: 32 kroků po 8*E (stejná délka cyklu)
  return (e ? e : 1) * (m_ym ? 8 : 16);
}

void ChipAy8910::envUpdateVol()
{
  if (!m_envHold)
    m_envVol = m_envUp ? m_envPos : (uint8_t) (m_envSteps - 1 - m_envPos);
}

void ChipAy8910::envRestart()
{
  m_envPos = 0;
  m_envUp = (m_regs[13] & 0x04) ? 1 : 0;   // ATT
  m_envHold = 0;
  m_envLeft = envPeriod();
  envUpdateVol();
}

void ChipAy8910::envStep()
{
  const uint8_t shape = m_regs[13];
  const uint8_t top = (uint8_t) (m_envSteps - 1);

  if (m_envHold)
    return;
  if (m_envPos < top) {
    m_envPos++;
    envUpdateVol();
    return;
  }
  // konec cyklu
  if (!(shape & 0x08)) {          // CONT = 0: držet 0
    m_envHold = 1;
    m_envVol = 0;
  } else if (shape & 0x01) {      // HOLD: držet konec (ALT = opačný)
    m_envHold = 1;
    m_envVol = (uint8_t) ((m_envUp ? top : 0) ^ ((shape & 0x02) ? top : 0));
  } else {
    if (shape & 0x02)             // ALT: změnit směr
      m_envUp ^= 1;
    m_envPos = 0;
    envUpdateVol();
  }
}

// které generátory mění výstup – události jen pro ně, ostatní čítače se
// posunou najednou
void ChipAy8910::updateLive()
{
  const uint8_t mixer = m_regs[7];
  m_toneLive = 0;
  m_noiseLive = 0;
  m_envLive = 0;
  for (int ch = 0; ch < 3; ++ch) {
    const uint8_t amp = m_regs[8 + ch];
    if (!(amp & 0x10) && !(amp & 0x0f))
      continue;                   // kanál mlčí
    if (amp & 0x10)
      m_envLive = 1;
    if (!(mixer & (1 << ch)))
      m_toneLive |= (uint8_t) (1 << ch);
    if (!(mixer & (8 << ch)))
      m_noiseLive = 1;
  }
}

void ChipAy8910::updateOutput()
{
  const uint8_t mixer = m_regs[7];
  for (int ch = 0; ch < 3; ++ch) {
    const uint8_t toneOn = (uint8_t) (m_toneOut[ch] | ((mixer >> ch) & 1));
    const uint8_t noiseOn = (uint8_t) (m_noiseOut | ((mixer >> (ch + 3)) & 1));
    int32_t level = 0;
    if (toneOn & noiseOn) {
      const uint8_t amp = m_regs[8 + ch];
      if (m_ym)
        level = kYmLevel[(amp & 0x10) ? m_envVol : ((amp & 0x0f) * 2 + 1)];
      else
        level = kAyLevel[(amp & 0x10) ? m_envVol : (amp & 0x0f)];
    }
    m_level[ch] = level;
  }
}

void ChipAy8910::reset()
{
  memset(m_regs, 0, sizeof(m_regs));
  m_regs[7] = 0xff;               // vše vypnuté
  m_addr = 0;
  m_envSteps = m_ym ? 32 : 16;
  for (int ch = 0; ch < 3; ++ch) {
    m_toneLeft[ch] = toneHalf(ch);
    m_toneOut[ch] = 0;
  }
  m_noiseLfsr = 1;
  m_noiseOut = 1;
  m_noiseLeft = noisePeriod();
  envRestart();
  updateLive();
  updateOutput();
}

void ChipAy8910::write(uint32_t reg, uint8_t value)
{
  if (reg >= 16)
    return;
  value &= kRegMask[reg];
  m_regs[reg] = value;
  uint32_t per;
  switch (reg) {
    case 0: case 1: case 2: case 3: case 4: case 5:
      per = toneHalf((int) (reg >> 1));   // probíhající půlperioda nejvýš nová perioda
      if (m_toneLeft[reg >> 1] > per)
        m_toneLeft[reg >> 1] = per;
      break;
    case 6:
      per = noisePeriod();
      if (m_noiseLeft > per)
        m_noiseLeft = per;
      break;
    case 11: case 12:
      per = envPeriod();
      if (m_envLeft > per)
        m_envLeft = per;
      break;
    case 13:
      envRestart();
      break;
  }
  if (reg >= 7 && reg <= 10)
    updateLive();
  updateOutput();
}

uint8_t ChipAy8910::read(uint32_t reg)
{
  return reg < 16 ? m_regs[reg] : 0xff;
}

// tón zapnutý (R7) → clock / (16*P)
double ChipAy8910::channelFrequency(int ch) const
{
  if (ch < 0 || ch >= 3 || (m_regs[7] & (1 << ch)))
    return 0.0;
  const uint32_t p = ((uint32_t) (m_regs[2 * ch + 1] & 0x0f) << 8) | m_regs[2 * ch];
  return m_clock / (16.0 * (p ? p : 1));
}

const char * ChipAy8910::channelName(int ch) const
{
  static const char * const kNames[3] = { "A", "B", "C" };
  return (ch >= 0 && ch < 3) ? kNames[ch] : "";
}

// hlasitost kanálu 0..15; kanál bez tónu i šumu je konstanta (neslyšet)
int ChipAy8910::channelLevel(int ch) const
{
  if (ch < 0 || ch >= 3)
    return 0;
  if ((m_regs[7] & (9 << ch)) == (9 << ch))
    return 0;
  const uint8_t amp = m_regs[8 + ch];
  if (amp & 0x10)
    return m_ym ? m_envVol >> 1 : m_envVol;
  return amp & 0x0f;
}

// takty do příští události (>= 1); obálka, která stojí, se nepočítá
uint32_t ChipAy8910::ticksToEvent() const
{
  uint32_t t = 0x10000000;
  if ((m_toneLive & 1) && m_toneLeft[0] < t) t = m_toneLeft[0];
  if ((m_toneLive & 2) && m_toneLeft[1] < t) t = m_toneLeft[1];
  if ((m_toneLive & 4) && m_toneLeft[2] < t) t = m_toneLeft[2];
  if (m_noiseLive && m_noiseLeft < t) t = m_noiseLeft;
  if (m_envLive && !m_envHold && m_envLeft < t) t = m_envLeft;
  return t;
}

// posune čip o ticks taktů; generátory, které výstup nemění, mohou přetéct
// i vícekrát (posunou se najednou)
void ChipAy8910::advance(uint32_t ticks)
{
  if (ticks == 0)
    return;
  bool changed = false;
  for (int ch = 0; ch < 3; ++ch) {
    const uint32_t n = countDown(&m_toneLeft[ch], toneHalf(ch), ticks);
    if (n & 1) {
      m_toneOut[ch] ^= 1;
      changed = true;
    }
  }
  uint32_t n = countDown(&m_noiseLeft, noisePeriod(), ticks);
  if (n) {
    if (n > 17)
      n = 17;                     // šum nebyl slyšet: na stavu LFSR nezáleží
    while (n--) {
      const uint32_t bit = (m_noiseLfsr ^ (m_noiseLfsr >> 3)) & 1;
      m_noiseLfsr = (m_noiseLfsr >> 1) | (bit << 16);
    }
    m_noiseOut = (uint8_t) (m_noiseLfsr & 1);
    changed = true;
  }
  if (!m_envHold) {
    n = countDown(&m_envLeft, envPeriod(), ticks);
    const uint32_t cycle = 2u * m_envSteps;   // ALT se opakuje po dvou cyklech
    if (n > cycle)
      n = cycle + n % cycle;
    while (n-- && !m_envHold) {
      envStep();
      changed = true;
    }
  }
  if (changed)
    updateOutput();
}

void ChipAy8910::render(int32_t * out, int frames)
{
  for (int f = 0; f < frames; ++f) {
    m_frac += m_step;
    const uint32_t ticks = m_frac >> 16;
    m_frac &= 0xFFFF;
    if (ticks == 0)
      continue;
    int32_t acc[3] = { 0, 0, 0 };
    uint32_t t = ticks;
    while (t) {
      const uint32_t e = ticksToEvent();
      const uint32_t d = e < t ? e : t;
      acc[0] += m_level[0] * (int32_t) d;
      acc[1] += m_level[1] * (int32_t) d;
      acc[2] += m_level[2] * (int32_t) d;
      advance(d);
      t -= d;
    }
    int32_t l = 0, r = 0;
    for (int c = 0; c < 3; ++c) {
      const int32_t v = acc[c] / (int32_t) ticks;
      l += v * m_panL[c];
      r += v * m_panR[c];
    }
    out[2 * f]     += ((l >> 8) * m_volL) >> 8;
    out[2 * f + 1] += ((r >> 8) * m_volR) >> 8;
  }
}

}  // namespace sound
}  // namespace acr
