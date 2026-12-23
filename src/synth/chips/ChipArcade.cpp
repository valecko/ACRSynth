// license:BSD-3-Clause
// copyright-holders:Luca Elia, R. Belmont, Olivier Galibert, Aaron Giles, Bryan McPhail
// =============================================================================
//  ChipArcade.cpp – X1-010, ES5503 DOC, RF5C164, K005289 (viz ChipArcade.h)
// =============================================================================
#include "synth/chips/ChipArcade.h"

#include <new>
#include <string.h>

namespace acr {
namespace sound {

// ---------------------------------------------------------------------------
// Seta X1-010 (MAME x1_010.cpp, Luca Elia / Manbow-J): waveform mode
// ---------------------------------------------------------------------------

ChipX1010::ChipX1010(uint32_t clock)
{
  m_clock = clock;
  reset();
  m_tc.setup(m_clock / 512, m_rate);
}

void ChipX1010::setClock(uint32_t hz)
{
  m_clock = hz;
  m_tc.setup(m_clock / 512, m_rate);
}

void ChipX1010::setRate(uint32_t rate)
{
  m_rate = rate ? rate : 44100;
  m_tc.setup(m_clock / 512, m_rate);
}

void ChipX1010::reset()
{
  memset(m_reg, 0, sizeof(m_reg));
  memset(m_smp, 0, sizeof(m_smp));
  memset(m_env, 0, sizeof(m_env));
  m_lastL = m_lastR = 0;
}

void ChipX1010::write(uint32_t reg, uint8_t v)
{
  if (reg >= sizeof(m_reg))
    return;
  const uint32_t ch = reg / 8;
  // key on: sample and envelope from the start
  if (ch < 16 && (reg & 7) == 0 && !(m_reg[reg] & 1) && (v & 1)) {
    m_smp[ch] = 0;
    m_env[ch] = 0;
  }
  m_reg[reg] = v;
}

void ChipX1010::step(int32_t & l, int32_t & r)
{
  for (int ch = 0; ch < 16; ++ch) {
    uint8_t * reg = &m_reg[ch * 8];
    if (!(reg[0] & 1) || !(reg[0] & 2))
      continue;  // key off, or PCM mode (needs sample ROM)
    const int div = (reg[0] & 0x80) ? 1 : 0;
    const uint32_t env_delta = m_env[ch] >> 10;
    if ((reg[0] & 4) && env_delta >= 0x80) {  // envelope one shot mode
      reg[0] &= 0xfe;
      continue;
    }
    const uint8_t vol = m_reg[(reg[5] << 7) + (env_delta & 0x7f)];
    const int8_t data = (int8_t) m_reg[(reg[1] << 7) + 0x1000 + ((m_smp[ch] >> 10) & 0x7f)];
    l += data * (vol >> 4);
    r += data * (vol & 0x0f);
    m_smp[ch] += (uint32_t) (((reg[3] << 8) | reg[2]) >> div);
    m_env[ch] += reg[4];
  }
}

void ChipX1010::render(int32_t * out, int frames)
{
  for (int f = 0; f < frames; ++f) {
    const uint32_t ticks = m_tc.next();
    if (ticks) {
      int32_t l = 0, r = 0;
      for (uint32_t t = 0; t < ticks; ++t)
        step(l, r);
      // kanál naplno 128 × 15 = 1 920
      m_lastL = l / (int32_t) ticks * 3;
      m_lastR = r / (int32_t) ticks * 3;
    }
    out[2 * f] += (m_lastL * m_volL) >> 8;
    out[2 * f + 1] += (m_lastR * m_volR) >> 8;
  }
}

// ---------------------------------------------------------------------------
// Ensoniq ES5503 DOC (MAME es5503.cpp, R. Belmont), simplified scan
// ---------------------------------------------------------------------------

namespace {
const uint32_t kWaveMasks[8] = {0x1ff00, 0x1fe00, 0x1fc00, 0x1f800, 0x1f000, 0x1e000, 0x1c000, 0x18000};
const uint32_t kAccMasks[8] = {0xff, 0x1ff, 0x3ff, 0x7ff, 0xfff, 0x1fff, 0x3fff, 0x7fff};
enum { MODE_FREE = 0, MODE_ONESHOT = 1, MODE_SYNCAM = 2, MODE_SWAP = 3 };
}  // namespace

ChipEs5503::ChipEs5503(uint32_t clock)
{
  m_clock = clock;
  m_ram = new (std::nothrow) uint8_t[0x10000];
  reset();
}

ChipEs5503::~ChipEs5503()
{
  delete[] m_ram;
}

void ChipEs5503::updateRate()
{
  m_tc.setup(m_clock / 8 / (uint32_t) (m_enabled + 2), m_rate);
}

void ChipEs5503::setClock(uint32_t hz)
{
  m_clock = hz;
  updateRate();
}

void ChipEs5503::setRate(uint32_t rate)
{
  m_rate = rate ? rate : 44100;
  updateRate();
}

void ChipEs5503::reset()
{
  memset(m_osc, 0, sizeof(m_osc));
  for (Osc & o : m_osc)
    o.control = 1;  // halted
  if (m_ram)
    memset(m_ram, 0x80, 0x10000);
  m_enabled = 1;
  m_last = 0;
  updateRate();
}

void ChipEs5503::write(uint32_t reg, uint8_t v)
{
  if (reg >= 0x10000) {
    if (m_ram && reg < 0x20000)
      m_ram[reg - 0x10000] = v;
    return;
  }
  if (reg < 0xe0) {
    Osc & o = m_osc[reg & 0x1f];
    switch (reg & 0xe0) {
      case 0x00: o.freq = (uint16_t) ((o.freq & 0xff00) | v); break;
      case 0x20: o.freq = (uint16_t) ((o.freq & 0x00ff) | (v << 8)); break;
      case 0x40: o.vol = v; break;
      case 0x80: o.ptr = v; break;
      case 0xa0:
        // an oscillator started in one-shot or swap mode begins at the top of its table
        if ((o.control & 1) && !(v & 1) && (((v >> 1) & 3) & 1))
          o.acc = 0;
        o.control = v;
        break;
      case 0xc0:
        o.size = (uint8_t) ((v >> 3) & 7);
        o.res = (uint8_t) (v & 7);
        break;
      default: break;  // 0x60 data: read only
    }
    return;
  }
  if (reg == 0xe1) {
    // number of oscillators to enable -1 times 2
    m_enabled = ((v >> 1) & 0x1f) + 1;
    updateRate();
  }
}

int32_t ChipEs5503::round()
{
  int32_t mix = 0;
  if (!m_ram)
    return 0;
  for (int n = 0; n < m_enabled; ++n) {
    Osc & o = m_osc[n];
    if (o.control & 1)
      continue;
    const int mode = (o.control >> 1) & 3;
    const int resshift = 9 + o.res - o.size;
    const uint32_t top = 1u << (17 + o.res);
    const uint32_t wtptr = ((uint32_t) o.ptr << 8) & kWaveMasks[o.size];
    const uint8_t data = m_ram[(wtptr + ((o.acc >> resshift) & kAccMasks[o.size])) & 0xffff];
    if (data == 0) {  // a zero in the wave data halts the oscillator
      o.control |= 1;
      continue;
    }
    mix += ((int32_t) data - 0x80) * o.vol;
    o.acc = (o.acc & (top - 1)) + o.freq;
    if (o.acc >= top) {
      o.acc &= top - 1;
      if (mode == MODE_ONESHOT)
        o.control |= 1;
      else if (mode == MODE_SWAP) {
        o.control |= 1;
        if (!(n & 1) && n + 1 < 32) {  // an even oscillator starts its partner
          m_osc[n + 1].control &= (uint8_t) ~1;
          m_osc[n + 1].acc = 0;
        }
      }
    }
  }
  return mix;
}

void ChipEs5503::render(int32_t * out, int frames)
{
  for (int f = 0; f < frames; ++f) {
    const uint32_t ticks = m_tc.next();
    if (ticks) {
      int64_t acc = 0;
      for (uint32_t t = 0; t < ticks; ++t)
        acc += round();
      // oscilátor naplno 127 × 255 = 32 385 → asi 4 000
      m_last = (int32_t) (acc / (int64_t) ticks) >> 3;
    }
    out[2 * f] += (m_last * m_volL) >> 8;
    out[2 * f + 1] += (m_last * m_volR) >> 8;
  }
}

// ---------------------------------------------------------------------------
// Ricoh RF5C164 / RF5C68 (MAME rf5c68.cpp, Olivier Galibert, Aaron Giles)
// ---------------------------------------------------------------------------

ChipRf5c164::ChipRf5c164(uint32_t clock)
{
  m_clock = clock;
  m_ram = new (std::nothrow) uint8_t[0x10000];
  reset();
  m_tc.setup(m_clock / 384, m_rate);
}

ChipRf5c164::~ChipRf5c164()
{
  delete[] m_ram;
}

void ChipRf5c164::setClock(uint32_t hz)
{
  m_clock = hz;
  m_tc.setup(m_clock / 384, m_rate);
}

void ChipRf5c164::setRate(uint32_t rate)
{
  m_rate = rate ? rate : 44100;
  m_tc.setup(m_clock / 384, m_rate);
}

void ChipRf5c164::reset()
{
  memset(m_ch, 0, sizeof(m_ch));
  if (m_ram)
    memset(m_ram, 0xff, 0x10000);
  m_enable = false;
  m_lastL = m_lastR = 0;
}

void ChipRf5c164::write(uint32_t reg, uint8_t v)
{
  if (reg >= 0x10000) {
    if (m_ram && reg < 0x20000)
      m_ram[reg - 0x10000] = v;
    return;
  }
  if (reg < 0x40) {
    Chan & c = m_ch[reg >> 3];
    switch (reg & 7) {
      case 0: c.env = v; break;
      case 1: c.pan = v; break;
      case 2: c.step = (uint16_t) ((c.step & 0xff00) | v); break;
      case 3: c.step = (uint16_t) ((c.step & 0x00ff) | (v << 8)); break;
      case 4: c.loopst = (uint16_t) ((c.loopst & 0xff00) | v); break;
      case 5: c.loopst = (uint16_t) ((c.loopst & 0x00ff) | (v << 8)); break;
      case 6:
        c.start = v;
        if (!c.enable)
          c.addr = (uint32_t) c.start << (8 + 11);
        break;
      default: break;
    }
  } else if (reg == 0x40)
    m_enable = (v & 0x80) != 0;
  else if (reg == 0x41) {
    for (int i = 0; i < 8; i++) {
      m_ch[i].enable = ((~v >> i) & 1) != 0;
      if (!m_ch[i].enable)
        m_ch[i].addr = (uint32_t) m_ch[i].start << (8 + 11);
    }
  }
}

void ChipRf5c164::step(int32_t & l, int32_t & r)
{
  int32_t ml = 0, mr = 0;
  for (Chan & c : m_ch) {
    if (!c.enable)
      continue;
    const int lv = (c.pan & 0x0f) * c.env;
    const int rv = ((c.pan >> 4) & 0x0f) * c.env;
    int sample = m_ram[(c.addr >> 11) & 0xffff];
    if (sample == 0xff) {  // end marker: jump to the loop start
      c.addr = (uint32_t) c.loopst << 11;
      sample = m_ram[(c.addr >> 11) & 0xffff];
      if (sample == 0xff)  // looping to a loop point: the channel is dead
        continue;
    }
    c.addr += c.step;
    if (sample & 0x80) {
      sample &= 0x7f;
      ml += (sample * lv) >> 5;
      mr += (sample * rv) >> 5;
    } else {
      ml -= (sample * lv) >> 5;
      mr -= (sample * rv) >> 5;
    }
  }
  // RF5C164: 16bitový výstup s ořezem
  l += clampI(ml, -32768, 32767);
  r += clampI(mr, -32768, 32767);
}

void ChipRf5c164::render(int32_t * out, int frames)
{
  for (int f = 0; f < frames; ++f) {
    const uint32_t ticks = m_tc.next();
    if (ticks && m_ram) {
      int32_t l = 0, r = 0;
      if (m_enable)
        for (uint32_t t = 0; t < ticks; ++t)
          step(l, r);
      // kanál naplno 127 × 15 × 255 / 32 = 15 180 → asi 7 600
      m_lastL = l / (int32_t) ticks / 2;
      m_lastR = r / (int32_t) ticks / 2;
    }
    out[2 * f] += (m_lastL * m_volL) >> 8;
    out[2 * f + 1] += (m_lastR * m_volR) >> 8;
  }
}

// ---------------------------------------------------------------------------
// Konami 005289 (MAME k005289.cpp, Bryan McPhail)
// ---------------------------------------------------------------------------

ChipK005289::ChipK005289(uint32_t clock)
{
  m_clock = clock;
  memset(m_prom, 8, sizeof(m_prom));
  reset();
  m_tc.setup(m_clock, m_rate);
}

void ChipK005289::setClock(uint32_t hz)
{
  m_clock = hz;
  m_tc.setup(m_clock, m_rate);
}

void ChipK005289::setRate(uint32_t rate)
{
  m_rate = rate ? rate : 44100;
  m_tc.setup(m_clock, m_rate);
}

void ChipK005289::reset()
{
  for (int i = 0; i < 2; ++i) {
    m_latch[i] = m_freq[i] = 0xfff;
    m_volume[i] = m_wave[i] = m_pos[i] = 0;
    m_left[i] = 0x1000;
  }
}

void ChipK005289::write(uint32_t reg, uint8_t v)
{
  if (reg >= 0x1000) {
    if (reg < 0x1000 + sizeof(m_prom))
      m_prom[reg - 0x1000] = v & 0x0f;
    return;
  }
  switch (reg) {
    case 0:
    case 1:
      m_volume[reg] = v & 0x0f;
      m_wave[reg] = (uint8_t) (v >> 5);
      break;
    case 2:
    case 4: {
      const int c = (reg - 2) / 2;
      m_latch[c] = (uint16_t) ((m_latch[c] & 0xf00) | v);
      break;
    }
    case 3:
    case 5: {  // TG: the latched value becomes the frequency
      const int c = (reg - 3) / 2;
      m_latch[c] = (uint16_t) ((m_latch[c] & 0x0ff) | ((v & 0x0f) << 8));
      m_freq[c] = m_latch[c];
      break;
    }
    default: break;
  }
}

void ChipK005289::render(int32_t * out, int frames)
{
  for (int f = 0; f < frames; ++f) {
    const uint32_t ticks = m_tc.next();
    if (!ticks)
      continue;
    int64_t acc = 0;
    for (int c = 0; c < 2; ++c) {
      const uint32_t per = (uint32_t) m_freq[c] + 1;
      uint32_t t = ticks;
      while (t) {
        const uint32_t d = m_left[c] < t ? m_left[c] : t;
        const int s = (int) m_prom[(c << 8) | (m_wave[c] << 5) | m_pos[c]] - 8;
        acc += (int64_t) s * m_volume[c] * d;
        m_left[c] -= d;
        t -= d;
        if (!m_left[c]) {
          m_left[c] = per;
          m_pos[c] = (uint8_t) ((m_pos[c] + 1) & 31);
        }
      }
    }
    // kanál naplno 8 × 15 = 120 → asi 7 700
    const int32_t s = (int32_t) (acc / (int64_t) ticks) * 64;
    out[2 * f] += (s * m_volL) >> 8;
    out[2 * f + 1] += (s * m_volR) >> 8;
  }
}

}  // namespace sound
}  // namespace acr
