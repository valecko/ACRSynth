// license:GPL-2.0+
// copyright-holders:Jarek Burczynski, Hiromitsu Shioya
// =============================================================================
//  ChipMsm5232.cpp – OKI MSM5232, port MAME msm5232.cpp (viz ChipMsm5232.h)
// =============================================================================
//  Changes against MAME: no device / stream interface, voices rendered at
//  clock / 16 and box-averaged to the output rate, the eight foot outputs of
//  both groups are summed to mono, the GATE output and the solo outputs are
//  left out, capacitors fixed at 1 uF.
// =============================================================================
#include "synth/chips/ChipMsm5232.h"

#include <string.h>

namespace acr {
namespace sound {

namespace {

// ROM table to convert from pitch data into data for programmable counter and binary counter
#define ROM(counter, bindiv) (counter | (bindiv << 9))
const uint16_t MSM5232_ROM[88] = {
  ROM(506, 7),
  ROM(478, 7), ROM(451, 7), ROM(426, 7), ROM(402, 7), ROM(379, 7), ROM(358, 7),
  ROM(338, 7), ROM(319, 7), ROM(301, 7), ROM(284, 7), ROM(268, 7), ROM(253, 7),
  ROM(478, 6), ROM(451, 6), ROM(426, 6), ROM(402, 6), ROM(379, 6), ROM(358, 6),
  ROM(338, 6), ROM(319, 6), ROM(301, 6), ROM(284, 6), ROM(268, 6), ROM(253, 6),
  ROM(478, 5), ROM(451, 5), ROM(426, 5), ROM(402, 5), ROM(379, 5), ROM(358, 5),
  ROM(338, 5), ROM(319, 5), ROM(301, 5), ROM(284, 5), ROM(268, 5), ROM(253, 5),
  ROM(478, 4), ROM(451, 4), ROM(426, 4), ROM(402, 4), ROM(379, 4), ROM(358, 4),
  ROM(338, 4), ROM(319, 4), ROM(301, 4), ROM(284, 4), ROM(268, 4), ROM(253, 4),
  ROM(478, 3), ROM(451, 3), ROM(426, 3), ROM(402, 3), ROM(379, 3), ROM(358, 3),
  ROM(338, 3), ROM(319, 3), ROM(301, 3), ROM(284, 3), ROM(268, 3), ROM(253, 3),
  ROM(478, 2), ROM(451, 2), ROM(426, 2), ROM(402, 2), ROM(379, 2), ROM(358, 2),
  ROM(338, 2), ROM(319, 2), ROM(301, 2), ROM(284, 2), ROM(268, 2), ROM(253, 2),
  ROM(478, 1), ROM(451, 1), ROM(426, 1), ROM(402, 1), ROM(379, 1), ROM(358, 1),
  ROM(338, 1), ROM(319, 1), ROM(301, 1), ROM(284, 1), ROM(268, 1), ROM(253, 1),
  ROM(253, 1), ROM(253, 1),
  ROM(13, 7)
};
#undef ROM

constexpr int STEP_SH = 16;
constexpr int VMIN = 0;
constexpr int VMAX = 32768;

// attack / decay 1 / decay 2 resistance (MAME: guesswork matching the datasheet timings)
constexpr double R51 = 870;
constexpr double R52 = 17400;
constexpr double R53 = 101000;
// external capacitor (most boards use 1 uF)
constexpr double CAP = 1.0e-6;

}  // namespace

ChipMsm5232::ChipMsm5232(uint32_t clock)
{
  m_clock = clock;
  reset();
}

void ChipMsm5232::initTables()
{
  m_chipRate = (int) (m_clock / 16);
  if (m_chipRate <= 0)
    m_chipRate = 1;
  m_updateStep = (unsigned) (double(1 << STEP_SH) * double(m_chipRate) / double(m_clock));
  const double scale = double(m_clock) / double(m_chipRate);
  m_noiseStep = (int) (((1 << STEP_SH) / 128.0) * scale);
  const double clockscale = double(m_clock) / 2119040.0;
  for (int i = 0; i < 8; i++) {
    const int rcp_duty_cycle = 1 << ((i & 4) ? (i & ~2) : i);  // bit 1 is ignored if bit 2 is set
    m_arTbl[i] = (rcp_duty_cycle / clockscale) * R51;
    m_drTbl[i] = (rcp_duty_cycle / clockscale) * R52;
    m_drTbl[i + 8] = (rcp_duty_cycle / clockscale) * R53;
  }
  m_tc.setup((uint32_t) m_chipRate, m_rate);
}

void ChipMsm5232::setClock(uint32_t hz)
{
  m_clock = hz;
  initTables();
}

void ChipMsm5232::setRate(uint32_t rate)
{
  m_rate = rate ? rate : 44100;
  m_tc.setup((uint32_t) m_chipRate, m_rate);
}

void ChipMsm5232::reset()
{
  initTables();
  memset(m_voi, 0, sizeof(m_voi));
  for (Voice & v : m_voi) {
    v.ar_rate = m_arTbl[0] * CAP;
    v.dr_rate = m_drTbl[0] * CAP;
    v.rr_rate = m_drTbl[0] * CAP;  // this is constant value
    v.eg_sect = -1;
    v.pitch = -1;
  }
  for (int g = 0; g < 2; ++g)
    m_en16[g] = m_en8[g] = m_en4[g] = m_en2[g] = 0;
  m_noiseCnt = 0;
  m_noiseRng = 1;
  m_noiseClocks = 0;
  m_last = 0;
}

void ChipMsm5232::write(uint32_t reg, uint8_t data)
{
  if (reg > 0x0d)
    return;

  if (reg < 0x08) {  // pitch
    Voice & v = m_voi[reg];
    if (data & 0x80) {
      if (data >= 0xd8) {
        v.mode = 1;     // noise mode
        v.eg_sect = 0;  // Key On
      } else {
        if (v.pitch != (data & 0x7f)) {
          v.pitch = data & 0x7f;
          const uint32_t pg = MSM5232_ROM[data & 0x7f];
          v.TG_count_period = (int) ((pg & 0x1ff) * m_updateStep / 2);
          int n = (pg >> 9) & 7;  // n = bit number for 16' output
          v.TG_out16 = (uint8_t) (1 << n);
          n = (n > 0) ? (n - 1) : 0;  // 8' = bit n-1
          v.TG_out8 = (uint8_t) (1 << n);
          n = (n > 0) ? (n - 1) : 0;  // 4' = bit n-2
          v.TG_out4 = (uint8_t) (1 << n);
          n = (n > 0) ? (n - 1) : 0;  // 2' = bit n-3
          v.TG_out2 = (uint8_t) (1 << n);
        }
        v.mode = 0;     // tone mode
        v.eg_sect = 0;  // Key On
      }
    } else
      v.eg_sect = v.eg_arm ? 1 : 2;  // Key Off -> decay (arm = 1) or release
    return;
  }

  const int g = reg & 1;  // 0 = group 1 (voices 0-3), 1 = group 2 (voices 4-7)
  switch (reg & ~1u) {
    case 0x08:  // attack
      for (int i = 0; i < 4; i++)
        m_voi[g * 4 + i].ar_rate = m_arTbl[data & 0x7] * CAP;
      break;
    case 0x0a:  // decay
      for (int i = 0; i < 4; i++)
        m_voi[g * 4 + i].dr_rate = m_drTbl[data & 0xf] * CAP;
      break;
    case 0x0c:  // control
      for (int i = 0; i < 4; i++) {
        Voice & v = m_voi[g * 4 + i];
        if ((data & 0x10) && v.eg_sect == 1)
          v.eg_sect = 0;
        v.eg_arm = data & 0x10;
      }
      m_en16[g] = (data & 1) ? ~0u : 0;
      m_en8[g] = (data & 2) ? ~0u : 0;
      m_en4[g] = (data & 4) ? ~0u : 0;
      m_en2[g] = (data & 8) ? ~0u : 0;
      break;
  }
}

void ChipMsm5232::egAdvance()
{
  const int samplerate = m_chipRate;
  for (Voice & v : m_voi) {
    switch (v.eg_sect) {
      case 0:  // attack: capacitor charge
        if (v.eg < VMAX) {
          v.counter -= (int) ((VMAX - v.eg) / v.ar_rate);
          if (v.counter <= 0) {
            const int n = -v.counter / samplerate + 1;
            v.counter += n * samplerate;
            if ((v.eg += n) > VMAX)
              v.eg = VMAX;
          }
        }
        // ARM=0: decay as soon as the cap reaches VT (about 80 % of MAX); ARM=1: hold until key off
        if (!v.eg_arm && v.eg >= VMAX * 80 / 100)
          v.eg_sect = 1;
        v.egvol = v.eg / 16;
        break;
      case 1:  // decay
      case 2:  // release
        if (v.eg > VMIN) {
          v.counter -= (int) ((v.eg - VMIN) / (v.eg_sect == 1 ? v.dr_rate : v.rr_rate));
          if (v.counter <= 0) {
            const int n = -v.counter / samplerate + 1;
            v.counter += n * samplerate;
            if ((v.eg -= n) < VMIN)
              v.eg = VMIN;
          }
        } else
          v.eg_sect = -1;
        v.egvol = v.eg / 16;
        break;
      default:
        break;
    }
  }
}

int ChipMsm5232::tgGroup(int group)
{
  int o2 = 0, o4 = 0, o8 = 0, o16 = 0;
  for (int i = 0; i < 4; ++i) {
    Voice & v = m_voi[group * 4 + i];
    if (!v.egvol && v.eg_sect < 0)
      continue;  // silent voice: counters keep their phase (inaudible difference)
    int out2 = 0, out4 = 0, out8 = 0, out16 = 0;
    if (v.mode == 0 && v.TG_count_period > 0) {  // square tone
      int left = 1 << STEP_SH;
      do {
        const int nextevent = left;
        if (v.TG_cnt & v.TG_out16) out16 += v.TG_count;
        if (v.TG_cnt & v.TG_out8)  out8 += v.TG_count;
        if (v.TG_cnt & v.TG_out4)  out4 += v.TG_count;
        if (v.TG_cnt & v.TG_out2)  out2 += v.TG_count;
        v.TG_count -= nextevent;
        while (v.TG_count <= 0) {
          v.TG_count += v.TG_count_period;
          v.TG_cnt++;
          if (v.TG_cnt & v.TG_out16) out16 += v.TG_count_period;
          if (v.TG_cnt & v.TG_out8)  out8 += v.TG_count_period;
          if (v.TG_cnt & v.TG_out4)  out4 += v.TG_count_period;
          if (v.TG_cnt & v.TG_out2)  out2 += v.TG_count_period;
          if (v.TG_count > 0)
            break;
          v.TG_count += v.TG_count_period;
          v.TG_cnt++;
          if (v.TG_cnt & v.TG_out16) out16 += v.TG_count_period;
          if (v.TG_cnt & v.TG_out8)  out8 += v.TG_count_period;
          if (v.TG_cnt & v.TG_out4)  out4 += v.TG_count_period;
          if (v.TG_cnt & v.TG_out2)  out2 += v.TG_count_period;
        }
        if (v.TG_cnt & v.TG_out16) out16 -= v.TG_count;
        if (v.TG_cnt & v.TG_out8)  out8 -= v.TG_count;
        if (v.TG_cnt & v.TG_out4)  out4 -= v.TG_count;
        if (v.TG_cnt & v.TG_out2)  out2 -= v.TG_count;
        left -= nextevent;
      } while (left > 0);
    } else if (v.mode == 1) {  // noise
      if (m_noiseClocks & 8) out16 += (1 << STEP_SH);
      if (m_noiseClocks & 4) out8 += (1 << STEP_SH);
      if (m_noiseClocks & 2) out4 += (1 << STEP_SH);
      if (m_noiseClocks & 1) out2 += (1 << STEP_SH);
    }
    // signed output
    o16 += ((out16 - (1 << (STEP_SH - 1))) * v.egvol) >> STEP_SH;
    o8 += ((out8 - (1 << (STEP_SH - 1))) * v.egvol) >> STEP_SH;
    o4 += ((out4 - (1 << (STEP_SH - 1))) * v.egvol) >> STEP_SH;
    o2 += ((out2 - (1 << (STEP_SH - 1))) * v.egvol) >> STEP_SH;
  }
  // cut off disabled output lines
  return (int) ((uint32_t) o16 & m_en16[group]) + (int) ((uint32_t) o8 & m_en8[group]) +
         (int) ((uint32_t) o4 & m_en4[group]) + (int) ((uint32_t) o2 & m_en2[group]);
}

void ChipMsm5232::step()
{
  // noise generator
  int cnt = (m_noiseCnt += m_noiseStep) >> STEP_SH;
  m_noiseCnt &= ((1 << STEP_SH) - 1);
  while (cnt > 0) {
    const int tmp = m_noiseRng & (1 << 16);
    if (m_noiseRng & 1)
      m_noiseRng ^= 0x24000;
    m_noiseRng >>= 1;
    if ((m_noiseRng & (1 << 16)) != tmp)
      m_noiseClocks++;
    cnt--;
  }
}

void ChipMsm5232::render(int32_t * out, int frames)
{
  for (int f = 0; f < frames; ++f) {
    const uint32_t ticks = m_tc.next();
    if (ticks) {
      int64_t acc = 0;
      for (uint32_t t = 0; t < ticks; ++t) {
        egAdvance();
        acc += tgGroup(0) + tgGroup(1);
        step();
      }
      // jedna stopa jedné skupiny naplno ±4 096 (4 hlasy × 1 024)
      m_last = (int32_t) (acc / (int64_t) ticks) * 3 / 4;
    }
    out[2 * f] += (m_last * m_volL) >> 8;
    out[2 * f + 1] += (m_last * m_volR) >> 8;
  }
}

int ChipMsm5232::channelLevel(int ch) const
{
  return (ch >= 0 && ch < 8) ? m_voi[ch].egvol * 15 / 2048 : 0;
}

}  // namespace sound
}  // namespace acr
