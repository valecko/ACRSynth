// =============================================================================
//  ChipSp0256.h – řečový procesor General Instrument SP0256 (-AL2 Narrator)
// =============================================================================
//  Port z MAME (src/devices/sound/sp0256.cpp, licence BSD-3-Clause, autoři
//  Joseph Zbiciak – emulátor jzIntv – a Tim Lindner). Původní soubory:
//  archive/src/SOUND/mame_speech_chips-2026-12-05.zip (ACRComp).
//  ACRSynth: převzato z ACRComp (src/sound/ChipSp0256), změny viz níže.
//
//  Co čip dělá: mikrosekvencer čte z interní ROM (2 KB) program allofonu
//  a plní 12pólový filtr (6 stupňů 2. řádu), buzený pulzy (znělé) nebo
//  šumem. Výstup 10 kHz při taktu 3,12 MHz (takt / 312).
//  -AL2 má 64 allofonů angličtiny (5 pauz PA1..PA5 a 59 hlásek, tabulka
//  názvů sp0256Al2Name()). Použití: Currah µSpeech (ZX Spectrum),
//  dk'tronics Speech Synthesiser, Amstrad SSA-1, Intellivoice (-012),
//  RadioShack TRS-80 Voice Synthesizer.
//
//  ROM: SP0256-AL2 (2 KB) nahraje volající přes writeMemory() na adresu
//  0x1000 (ACRSynth: soubor speech/sp0256-al2.bin na SD kartě – ROM není
//  volně šiřitelná, proto není v programu jako v ACRComp). Bez ROM čip mlčí.
//
//  ACRSynth – zpěv: setPitch() nastaví vlastní periodu pulzů (vzorky 10 kHz).
//  Časová základna allofonu (opakování, interpolace) dál běží s periodou
//  z ROM, takže délka hlásek na výšce nezávisí; filtr se při pulzu
//  nenuluje (jinak by vysoké tóny useknuly dozvuk formantů).
//
//  Rozhraní SoundChip:
//    write(0, a)  – ALD: číslo allofonu (adresa = a × 16 bitů + 0x1000);
//                   zápis při LRQ = 0 (zaneprázdněn) se zahodí
//    read(0)      – bit 7 LRQ (1 = přijme další allofon),
//                   bit 6 SBY (1 = stojí, nic nemluví)
//  Vynecháno: SPB640 FIFO (Intellivoice), počítá se jen s maskou ROM.
// =============================================================================
#pragma once

#include "synth/speech/speechchip.h"

#include <vector>

namespace acr {
namespace sound {

class ChipSp0256 : public SpeechChip {
public:
  explicit ChipSp0256(uint32_t clock = 3120000);

  const char * name() const override { return "SP0256-AL2"; }
  const char * shortName() const override { return "SP"; }

  void reset() override;
  void setClock(uint32_t hz) override;
  void write(uint32_t reg, uint8_t value) override;
  uint8_t read(uint32_t reg) override;
  void writeMemory(uint32_t space, uint32_t addr, const uint8_t * data, size_t size) override;

  int channelLevel(int ch) const override;
  double channelFrequency(int ch) const override;

  uint32_t nativeRate() const override { return m_clock / 312; }
  int16_t nextSample() override;
  bool busy() const override;
  void stopSpeech() override;
  float setPitch(float hz) override;
  // ACRSynth: allofon zapsaný do ALD, který čip ještě nezačal, nahradit
  // jiným (rychlejší reakce na note off); false = ALD je prázdný
  bool replaceLatched(uint8_t code);

  // Řada allofonů (kódy 0..63, kopie); posílají se samy, když čip
  // nastaví LRQ. Za poslední se nic nepřidává (PA1..PA5 dává volající).
  void speakAllophones(const uint8_t * codes, size_t count);

  // Název allofonu -AL2 ("PA1", "HH1"…); nullptr pro kód > 63.
  static const char * allophoneName(int code);

  struct Lpc12 {
    int rpt, cnt;          // opakování, odpočet periody
    uint32_t per, rng;     // perioda, generátor náhodných čísel
    int amp;
    int16_t fCoef[6];      // F0..F5
    int16_t bCoef[6];      // B0..B5
    int16_t z[6][2];       // zpoždění stupňů filtru
    uint8_t r[16];         // zakódované registry
    int interp;
    int perOverride;       // ACRSynth: perioda pulzů pro zpěv (0 = z ROM)
    int pcnt;              // ACRSynth: odpočet periody perOverride

    int update(int16_t * out);   // 1 vzorek; 0 = vypršelo opakování
    void regdec();
  };

private:
  uint32_t getb(int len);
  void micro();
  uint8_t romByte(int idx) const;
  void feed();

  Lpc12 m_filt;
  int m_silent;
  int m_lrq;        // 1 = přijme ALD
  int m_ald;
  int m_pc;         // PC mikrosekvenceru (v bitech)
  int m_stack;
  int m_halted;
  uint32_t m_mode;
  uint32_t m_page;
  int16_t m_last;
  int m_pitchPer;   // ACRSynth: perioda zpěvu (0 = z ROM)

  std::vector<uint8_t> m_rom;   // jiná maska (writeMemory), jinak vložená AL2
  std::vector<uint8_t> m_queue;
  size_t m_queuePos;
};

}  // namespace sound
}  // namespace acr
