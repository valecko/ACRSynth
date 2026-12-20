// =============================================================================
//  ChipHandheld.h – zvukové čipy kapesních konzolí (ACRSynth, vlastní kód)
// =============================================================================
//  ChipWonderSwan (Bandai WonderSwan, takt 3 072 000 Hz), podle WSdev Wiki
//    („Sound“, 2026-12-20): 4 kanály s vlnou 32 × 4 bity (RAM $00–$3F,
//    16 B na kanál, nižší nibble první), krok vlny každých 2048 − d taktů
//    (f = 96 000 / (2048 − d)), hlasitost 4 bity L (horní nibble) / P,
//    kanál 4 jako šum: 15bitový LFSR, nový bit = NOT(bit 7 XOR odbočka),
//    odbočky 14, 10, 13, 4, 8, 6, 9, 11 ($8E bity 0–2, bit 3 nuluje, bit 4
//    zapíná). reg = port: 0x00–0x3F vlny, 0x80–0x87 frekvence, 0x88–0x8B
//    hlasitost, 0x8E šum, 0x90 zapnutí kanálů (bit 7 = kanál 4 šum).
//    Sweep kanálu 3 ($8C/$8D), hlas kanálu 2 a $8F (adresa vln) se neemulují.
//  ChipVsu (Nintendo Virtual Boy VSU, takt 5 MHz), podle znalosti chování
//    emulátorů (Mednafen; dokumentace „Sacred Tech Scroll“ nebyla dostupná):
//    5 kanálů s vlnou 32 × 6 bitů (5 vln v RAM), f = 5 MHz / (32 · (2048 − F)),
//    kanál 6 šum: krok LFSR každých 10 · (2048 − F) taktů, 15 bitů, nový bit =
//    bit 7 XOR odbočka (stejná tabulka jako WonderSwan), výstup = NOT bit 0.
//    Amplituda = (obálka · hlasitost L/P) >> 3 (+1, není-li 0) × vzorek.
//    reg = kanál · 8 + pole: 0 INT (bit 7 = start), 1 LRV, 2 FQL, 3 FQH,
//    4 EV0 (bity 7–4 = obálka, zápis platí hned), 5 EV1 (kanál 6: bity 6–4
//    odbočka), 6 RAM (číslo vlny 0–4); vlny 0x100 + vlna · 32 + vzorek.
//    Krokování obálky, sweep a modulace kanálu 5 se neemulují.
//  ChipLynx (Atari Lynx, Mikey), podle znalosti chování emulátoru Handy
//    (dokumentace Epyx nebyla dostupná): 4 kanály, každý 12bitový posuvný
//    registr se zpětnou vazbou z vybraných bitů (FEEDBACK bity 0–5 → bity 0–5,
//    bit 6 → 10, bit 7 → 11, CONTROL bit 7 → bit 7), nový bit = NOT parita,
//    výstup = ±hlasitost podle bitu 0. Časovač: 1 MHz >> (CONTROL bity 0–2),
//    posun každých BACKUP + 1 period. Takt čipu = 1 MHz (základ časovačů).
//    reg = kanál · 8 + 0 VOLCNTRL, 1 FEEDBACK, 3 SHIFT (bity 0–7), 4 BACKUP,
//    5 CONTROL (bit 3 = počítat), 7 OTHER (bity 7–4 = SHIFT 11–8);
//    0x20–0x23 ATTEN (horní nibble L), 0x24 MPAN, 0x30 MSTEREO (1 = vypnuto).
//    Režim integrace (CONTROL bit 5) se neemuluje.
//
//  This file is part of ACRSynth (mt32-pi fork), GPLv3+.
// =============================================================================
#pragma once

#include "ChipUtil.h"
#include "SoundChip.h"

namespace acr {
namespace sound {

class ChipWonderSwan : public SoundChip {
public:
  explicit ChipWonderSwan(uint32_t clock = 3072000);

  const char * name() const override { return "WonderSwan"; }
  const char * shortName() const override { return "WS"; }
  void reset() override;
  void setClock(uint32_t hz) override;
  void setRate(uint32_t rate) override;
  void write(uint32_t reg, uint8_t value) override;
  void render(int32_t * out, int frames) override;
  int channelCount() const override { return 4; }
  int channelLevel(int ch) const override;

private:
  int sample(int ch) const;
  void step(int ch);

  uint8_t  m_reg[0x92];
  uint32_t m_left[4];
  uint8_t  m_pos[4];
  uint16_t m_lfsr = 0;
  uint8_t  m_noiseOut = 0;
  TickClock m_tc;
};

class ChipVsu : public SoundChip {
public:
  explicit ChipVsu(uint32_t clock = 5000000);

  const char * name() const override { return "VSU"; }
  const char * shortName() const override { return "VSU"; }
  void reset() override;
  void setClock(uint32_t hz) override;
  void setRate(uint32_t rate) override;
  void write(uint32_t reg, uint8_t value) override;
  void render(int32_t * out, int frames) override;
  int channelCount() const override { return 6; }
  int channelLevel(int ch) const override;

private:
  uint32_t period(int ch) const;
  int sample(int ch) const;

  uint8_t  m_reg[6][8];
  uint8_t  m_wave[5][32];
  uint8_t  m_env[6];
  bool     m_on[6];
  uint32_t m_left[6];
  uint8_t  m_pos[6];
  uint16_t m_lfsr = 1;
  TickClock m_tc;
};

class ChipLynx : public SoundChip {
public:
  explicit ChipLynx(uint32_t clock = 1000000);

  const char * name() const override { return "Mikey"; }
  const char * shortName() const override { return "LYX"; }
  void reset() override;
  void setClock(uint32_t hz) override;
  void setRate(uint32_t rate) override;
  void write(uint32_t reg, uint8_t value) override;
  void render(int32_t * out, int frames) override;
  int channelCount() const override { return 4; }
  int channelLevel(int ch) const override;

private:
  uint32_t period(int ch) const { return (m_reg[ch][4] + 1u) << (m_reg[ch][5] & 7); }
  int output(int ch) const;

  uint8_t  m_reg[4][8];
  uint16_t m_shift[4];
  uint32_t m_left[4];
  uint8_t  m_atten[4];
  uint8_t  m_pan = 0;
  uint8_t  m_stereo = 0;
  TickClock m_tc;
};

}  // namespace sound
}  // namespace acr
