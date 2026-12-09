// =============================================================================
//  ChipUtil.h – společné pomůcky emulací čipů (src/sound)
// =============================================================================
//  TickClock: takty čipu na vzorek výstupu v pevné řádové čárce 16.16
//  (zlomek se přenáší, průměrně přesně clock/rate). Většina čipů se počítá
//  po událostech: mezi nimi je výstup konstantní a render() ho průměruje
//  přes takty vzorku (obdélníkový filtr proti aliasingu).
// =============================================================================
#pragma once

#include <stdint.h>

namespace acr {
namespace sound {

struct TickClock {
  uint32_t step = 0;   // takty na vzorek, 16.16
  uint32_t frac = 0;

  void setup(uint32_t clock, uint32_t rate)
  {
    step = rate ? (uint32_t) (((uint64_t) clock << 16) / rate) : 0;
    frac = 0;
  }
  // takty dalšího vzorku (celé číslo)
  uint32_t next()
  {
    frac += step;
    const uint32_t t = frac >> 16;
    frac &= 0xFFFF;
    return t;
  }
};

// Odpočet: zbývá *left taktů do události s periodou per; posun o ticks,
// vrací počet událostí (per >= 1).
inline uint32_t countDown(uint32_t * left, uint32_t per, uint32_t ticks)
{
  if (ticks < *left) {
    *left -= ticks;
    return 0;
  }
  ticks -= *left;
  *left = per - ticks % per;
  return 1 + ticks / per;
}

inline int32_t clampI(int32_t v, int32_t lo, int32_t hi)
{
  return v < lo ? lo : (v > hi ? hi : v);
}

}  // namespace sound
}  // namespace acr
