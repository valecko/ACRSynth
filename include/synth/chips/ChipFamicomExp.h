// =============================================================================
//  ChipFamicomExp.h – rozšiřující zvukové čipy Famicomu (ACRSynth, vlastní kód)
// =============================================================================
//  Vlastní implementace podle NESdev Wiki (stránky „VRC6 audio“, „Namco 163
//  audio“, „FDS audio“, „MMC5 audio“, 2026-12-20). Takt = takt CPU (NTSC
//  1 789 772 Hz). Úroveň: pulz při hlasitosti 15 ≈ pulz APU (asi 2 100).
//
//  ChipVrc6 (Konami VRC6): 2 pulzy s 8 střídami (D+1)/16, pila s 6bitovou
//    rychlostí akumulátoru. reg = (adresa >> 12) − 9) · 4 + (adresa & 3):
//    0–2 = $9000–$9002, 3 = $9003 (bit 0 = zastavit vše), 4–6 = $A000–$A002,
//    8–10 = $B000–$B002. Násobiče frekvence $9003 (bity 1, 2) se neemulují.
//  ChipN163 (Namco 163): 128 B vnitřní RAM (vlny 4bit + registry kanálů
//    $40–$7F), až 8 kanálů, jeden kanál se počítá každých 15 taktů.
//    reg = adresa RAM 0x00–0x7F (port $F800/$4800 bez automatického zvýšení).
//    Výstup = součet kanálů (bez multiplexu: bez pískání, hlasitost kanálu
//    nezávisí na počtu kanálů – jako režim „mix“ emulátorů).
//  ChipFds (Famicom Disk System): vlna 64 × 6 bitů, modulátor (tabulka
//    32 přírůstků, frekvenční modulace výšky), dolní propust 2 kHz.
//    reg = adresa − $4000: 0x40–0x7F vlna (jen při $4089 bit 7), 0x80–0x8A.
//    Obálky čipu ($4080 / $4084 bit 7 = 0) se neemulují: zisk je přímý.
//  ChipMmc5 (Nintendo MMC5): 2 pulzy jako APU bez sweepu. reg = adresa − $5000:
//    0–3 pulz 1, 4–7 pulz 2, 0x15 povolení. Obálka, délkový čítač a PCM
//    se neemulují (hlasitost = bity 0–3 registru $5000 / $5004).
//  ChipFamicom: APU (ChipNesApu) + jeden rozšiřující čip; reg < 0x100 = APU,
//    reg ≥ 0x100 = rozšíření (reg − 0x100).
//
//  This file is part of ACRSynth (mt32-pi fork), GPLv3+.
// =============================================================================
#pragma once

#include "ChipNesApu.h"
#include "ChipUtil.h"
#include "SoundChip.h"

namespace acr {
namespace sound {

class ChipVrc6 : public SoundChip {
public:
  explicit ChipVrc6(uint32_t clock = 1789772);

  const char * name() const override { return "VRC6"; }
  const char * shortName() const override { return "VR6"; }
  void reset() override;
  void setClock(uint32_t hz) override;
  void setRate(uint32_t rate) override;
  void write(uint32_t reg, uint8_t value) override;
  void render(int32_t * out, int frames) override;
  int channelCount() const override { return 3; }
  int channelLevel(int ch) const override;

private:
  struct Channel {
    uint8_t  reg[3];
    uint32_t left;
    uint8_t  step;      // pulz: 15..0, pila: 0..13
    uint8_t  acc;       // pila: 8bitový akumulátor
  };
  uint32_t period(int ch) const { return (m_ch[ch].reg[1] | ((m_ch[ch].reg[2] & 0x0F) << 8)) + 1u; }
  bool enabled(int ch) const { return (m_ch[ch].reg[2] & 0x80) && !m_halt; }
  int output(int ch) const;

  Channel  m_ch[3];
  bool     m_halt = false;
  TickClock m_tc;
};

class ChipN163 : public SoundChip {
public:
  explicit ChipN163(uint32_t clock = 1789772);

  const char * name() const override { return "Namco 163"; }
  const char * shortName() const override { return "163"; }
  void reset() override;
  void setClock(uint32_t hz) override;
  void setRate(uint32_t rate) override;
  void write(uint32_t reg, uint8_t value) override;
  void render(int32_t * out, int frames) override;
  int channelCount() const override { return 8; }
  int channelLevel(int ch) const override;

private:
  int activeChannels() const { return ((m_ram[0x7F] >> 4) & 7) + 1; }
  void update(int ch);

  uint8_t  m_ram[128];
  int16_t  m_out[8];     // poslední výstup kanálu (s − 8) · hlasitost
  int      m_next = 7;   // kanál další aktualizace (7 = $78–$7F)
  uint32_t m_left = 15;
  TickClock m_tc;
};

class ChipFds : public SoundChip {
public:
  explicit ChipFds(uint32_t clock = 1789772);

  const char * name() const override { return "FDS"; }
  const char * shortName() const override { return "FDS"; }
  void reset() override;
  void setClock(uint32_t hz) override;
  void setRate(uint32_t rate) override;
  void write(uint32_t reg, uint8_t value) override;
  void render(int32_t * out, int frames) override;
  int channelCount() const override { return 1; }
  int channelLevel(int ch) const override;

private:
  void tick();   // 16 taktů CPU: modulátor a vlna

  uint8_t  m_wave[64];
  uint8_t  m_modTable[32];
  uint8_t  m_reg[0x0B];  // $4080–$408A
  uint32_t m_waveAcc = 0;   // 24 bitů, index vlny = bity 23–18
  uint32_t m_modAcc = 0;    // 18 bitů, index tabulky = bity 17–13
  int      m_counter = 0;   // čítač modulátoru −64..63
  uint8_t  m_volGain = 0;   // zisk platný od začátku vlny
  uint8_t  m_out = 0;       // vzorek vlny (drží se při zápisu vlny)
  uint32_t m_left16 = 16;
  int32_t  m_lp = 0;        // dolní propust (16.16)
  int32_t  m_lpCoef = 0;
  TickClock m_tc;
};

class ChipMmc5 : public SoundChip {
public:
  explicit ChipMmc5(uint32_t clock = 1789772);

  const char * name() const override { return "MMC5"; }
  const char * shortName() const override { return "MM5"; }
  void reset() override;
  void setClock(uint32_t hz) override;
  void setRate(uint32_t rate) override;
  void write(uint32_t reg, uint8_t value) override;
  void render(int32_t * out, int frames) override;
  int channelCount() const override { return 2; }
  int channelLevel(int ch) const override;

private:
  int output(int ch) const;

  uint8_t  m_reg[2][4];
  uint32_t m_left[2];
  uint8_t  m_seq[2];
  uint8_t  m_enable = 0;
  TickClock m_tc;
};

// APU + rozšiřující čip (vlastní ho, smaže ho destruktor)
class ChipFamicom : public SoundChip {
public:
  ChipFamicom(SoundChip * expansion, uint32_t clock = 1789772);
  ~ChipFamicom() override { delete m_exp; }

  const char * name() const override { return m_exp ? m_exp->name() : "NES APU"; }
  const char * shortName() const override { return "NES"; }
  void reset() override;
  void setClock(uint32_t hz) override;
  void setRate(uint32_t rate) override;
  void write(uint32_t reg, uint8_t value) override;
  void render(int32_t * out, int frames) override;
  int channelLevel(int ch) const override { return m_apu.channelLevel(ch); }
  void writeMemory(uint32_t space, uint32_t addr, const uint8_t * data, size_t size) override
  {
    m_apu.writeMemory(space, addr, data, size);
  }

private:
  ChipNesApu  m_apu;
  SoundChip * m_exp;
};

}  // namespace sound
}  // namespace acr
