// license:GPL-2.0+
// copyright-holders:Jarek Burczynski, Hiromitsu Shioya
// =============================================================================
//  ChipMsm5232.h – OKI MSM5232 (8 hlasů tónového generátoru, arkády Taito)
// =============================================================================
//  Port MAME src/devices/sound/msm5232.cpp (commit 148ff819, GPL-2.0+) bez
//  rozhraní MAME (device_t, sound_stream): stejné tabulky výšek (ROM 88 × 12
//  bitů), obálky z nabíjení kondenzátoru (odpory R51–R53, kondenzátor 1 µF)
//  a šum (17bitový LFSR). Vnitřní frekvence čipu = takt / 16, render() ji
//  průměruje na frekvenci výstupu. Výstupy stop 2′/4′/8′/16′ obou skupin se
//  sčítají do mono (na deskách je míchají odpory); výstup GATE a „solo“
//  výstupy se nepoužívají.
//  reg = adresa čipu: 0x00–0x07 výška a klíč hlasu (bit 7 = klíč, 0xD8+ = šum),
//  0x08 / 0x09 náběh skupiny 1 / 2, 0x0A / 0x0B pokles, 0x0C / 0x0D řízení
//  (bity 0–3 = stopy 16′ 8′ 4′ 2′, bit 4 = ARM: držet do uvolnění klávesy).
//
//  This file is part of ACRSynth (mt32-pi fork). The port keeps the licence of
//  the MAME original (GPL-2.0-or-later), which is compatible with ACRSynth (GPLv3+).
// =============================================================================
#pragma once

#include "ChipUtil.h"
#include "SoundChip.h"

namespace acr {
namespace sound {

class ChipMsm5232 : public SoundChip {
public:
  explicit ChipMsm5232(uint32_t clock = 2119040);

  const char * name() const override { return "MSM5232"; }
  const char * shortName() const override { return "MSM"; }
  void reset() override;
  void setClock(uint32_t hz) override;
  void setRate(uint32_t rate) override;
  void write(uint32_t reg, uint8_t value) override;
  void render(int32_t * out, int frames) override;
  int channelCount() const override { return 8; }
  int channelLevel(int ch) const override;

private:
  struct Voice {
    uint8_t mode;
    int     TG_count_period;
    int     TG_count;
    uint8_t TG_cnt;
    uint8_t TG_out16, TG_out8, TG_out4, TG_out2;
    int     egvol;
    int     eg_sect;
    int     counter;
    int     eg;
    uint8_t eg_arm;
    double  ar_rate, dr_rate, rr_rate;
    int     pitch;
  };

  void initTables();
  void egAdvance();
  int  tgGroup(int group);
  void step();

  Voice    m_voi[8];
  uint32_t m_en16[2], m_en8[2], m_en4[2], m_en2[2];
  int      m_noiseCnt = 0, m_noiseStep = 0, m_noiseRng = 1, m_noiseClocks = 0;
  unsigned m_updateStep = 0;
  double   m_arTbl[8], m_drTbl[16];
  int      m_chipRate = 0;   // takt / 16
  int32_t  m_last = 0;
  TickClock m_tc;
};

}  // namespace sound
}  // namespace acr
