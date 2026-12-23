// license:BSD-3-Clause
// copyright-holders:Luca Elia, R. Belmont, Olivier Galibert, Aaron Giles, Bryan McPhail
// =============================================================================
//  ChipArcade.h – vlnové a PCM čipy arkád a počítačů (ACRSynth)
// =============================================================================
//  Napsáno podle MAME src/devices/sound (commit 148ff819, BSD-3-Clause):
//  x1_010.cpp, es5503.cpp, rf5c68.cpp, k005289.cpp. Bez rozhraní MAME, bez ROM;
//  paměť vln plní MIDI vrstva (CChipsCore) vlastními vlnami.
//
//  ChipX1010 (Seta X1-010, takt 16 MHz, výstup takt / 512 = 31 250 Hz):
//    16 kanálů, reg = adresa čipu jako v MAME: kanál · 8 + 0 stav (bit 0 klíč,
//    bit 1 vlna / PCM, bit 2 obálka jednou, bit 7 dělič 2), 1 číslo vlny,
//    2 / 3 výška 6.10, 4 krok obálky (.10), 5 číslo obálky; 0x0080–0x0FFF
//    obálky (128 B, horní nibble L, dolní P), 0x1000–0x1FFF vlny (128 B se
//    znaménkem). Jen režim vlnové tabulky – PCM z ROM mlčí.
//  ChipEs5503 (Ensoniq ES5503 DOC, takt 7,16 MHz Apple IIGS): 32 oscilátorů,
//    výstup takt / 8 / (počet oscilátorů + 2). reg = registr čipu (0x00–0xE1
//    jako v MAME), RAM vln 64 KB od reg 0x10000. Zjednodušeno proti MAME 3.1:
//    oscilátory se počítají po celých kolech (bez slotů, přerušení a driftu
//    registrů), hlasitost lineárně (bez měřené křivky IIGS), režim sync / AM
//    jako volný běh, bez chyby „nejvyšší oscilátor třikrát“; mono.
//  ChipRf5c164 (Ricoh RF5C164 / RF5C68, takt 12,5 MHz Mega-CD, výstup
//    takt / 384): 8 kanálů 8bit PCM (znaménko + velikost, 0xFF = konec →
//    smyčka) z 64 KB RAM. reg = kanál · 8 + 0 ENV, 1 PAN (dolní nibble L),
//    2 / 3 FD (krok 5.11), 4 / 5 LS (smyčka), 6 ST (začátek, stránka 256 B);
//    0x40 řízení (bit 7 = zvuk zapnut), 0x41 vypnutí kanálů (bit = 1 vypnuto);
//    RAM od reg 0x10000 (bez okna banky jako na sběrnici čipu). Výstup 16 bitů.
//  ChipK005289 (Konami 005289, takt 1,79 MHz Bubble System): 2 kanály s vlnou
//    32 × 4 bity z PROM, krok vlny každých F + 1 taktů. reg 0 / 1 = řízení
//    kanálu A / B (bity 0–3 hlasitost, 5–7 vlna), 2 / 3 = výška A (12 bitů,
//    zápis horní části ji platí – „TG“), 4 / 5 = výška B; PROM 512 B od
//    reg 0x1000 (kanál B od 0x1100).
//
//  This file is part of ACRSynth (mt32-pi fork), GPLv3+; the emulation logic
//  follows the MAME sources named above (BSD-3-Clause, copyright holders above).
// =============================================================================
#pragma once

#include "ChipUtil.h"
#include "SoundChip.h"

namespace acr {
namespace sound {

class ChipX1010 : public SoundChip {
public:
  explicit ChipX1010(uint32_t clock = 16000000);

  const char * name() const override { return "X1-010"; }
  const char * shortName() const override { return "X1"; }
  void reset() override;
  void setClock(uint32_t hz) override;
  void setRate(uint32_t rate) override;
  void write(uint32_t reg, uint8_t value) override;
  void render(int32_t * out, int frames) override;
  int channelCount() const override { return 16; }

private:
  void step(int32_t & l, int32_t & r);

  uint8_t  m_reg[0x2000];
  uint32_t m_smp[16];
  uint32_t m_env[16];
  int32_t  m_lastL = 0, m_lastR = 0;
  TickClock m_tc;
};

class ChipEs5503 : public SoundChip {
public:
  explicit ChipEs5503(uint32_t clock = 7159090);
  ~ChipEs5503() override;

  const char * name() const override { return "ES5503"; }
  const char * shortName() const override { return "DOC"; }
  void reset() override;
  void setClock(uint32_t hz) override;
  void setRate(uint32_t rate) override;
  void write(uint32_t reg, uint8_t value) override;
  void render(int32_t * out, int frames) override;
  int channelCount() const override { return 32; }

private:
  struct Osc {
    uint16_t freq;
    uint8_t  vol, control, ptr, size, res;
    uint32_t acc;
  };
  int32_t round();
  void updateRate();

  Osc      m_osc[32];
  uint8_t * m_ram = nullptr;  // 64 KB
  int      m_enabled = 1;
  int32_t  m_last = 0;
  TickClock m_tc;
};

class ChipRf5c164 : public SoundChip {
public:
  explicit ChipRf5c164(uint32_t clock = 12500000);
  ~ChipRf5c164() override;

  const char * name() const override { return "RF5C164"; }
  const char * shortName() const override { return "RF"; }
  void reset() override;
  void setClock(uint32_t hz) override;
  void setRate(uint32_t rate) override;
  void write(uint32_t reg, uint8_t value) override;
  void render(int32_t * out, int frames) override;
  int channelCount() const override { return 8; }

private:
  struct Chan {
    bool     enable;
    uint8_t  env, pan, start;
    uint16_t step, loopst;
    uint32_t addr;
  };
  void step(int32_t & l, int32_t & r);

  Chan     m_ch[8];
  uint8_t * m_ram = nullptr;  // 64 KB
  bool     m_enable = false;
  int32_t  m_lastL = 0, m_lastR = 0;
  TickClock m_tc;
};

class ChipK005289 : public SoundChip {
public:
  explicit ChipK005289(uint32_t clock = 1789772);

  const char * name() const override { return "K005289"; }
  const char * shortName() const override { return "K89"; }
  void reset() override;
  void setClock(uint32_t hz) override;
  void setRate(uint32_t rate) override;
  void write(uint32_t reg, uint8_t value) override;
  void render(int32_t * out, int frames) override;
  int channelCount() const override { return 2; }

private:
  uint8_t  m_prom[512];
  uint16_t m_latch[2], m_freq[2];
  uint8_t  m_volume[2], m_wave[2], m_pos[2];
  uint32_t m_left[2];
  TickClock m_tc;
};

}  // namespace sound
}  // namespace acr
