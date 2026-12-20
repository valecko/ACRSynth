// =============================================================================
//  ChipTms5220.h – řečové syntezátory Texas Instruments TMS5220 / 5200 / 5100 / 5110 (LPC)
// =============================================================================
//  Port jádra z MAME (src/devices/sound/tms5220.cpp, tms5110.cpp, tms5110r.hxx),
//  licence BSD-3-Clause, autoři: Frank Palazzolo, Aaron Giles, Jonathan
//  Gevaryahu, Raphael Nabet, Couriersud, Michael Zapf. Původní soubory:
//  archive/src/SOUND/mame_speech_chips-2026-12-05.zip (ACRComp).
//  ACRSynth: převzato z ACRComp (src/sound/ChipTms5220), změny viz níže.
//
//  Co čip dělá: LPC-10 syntéza – každých 25 ms rámec (energie, výška tónu,
//  10 odrazových koeficientů K1..K10), mezi rámci interpolace, buzení
//  „chirp“ (znělé) nebo šum (neznělé), mřížkový filtr 10. řádu. Výstup
//  8 kHz při taktu 640 kHz (takt / 80), analogový výstup 8 bitů.
//
//  Varianty:
//    TMS5220  – Atari arkády, BBC Micro Speech, Apple Echo II…
//    TMS5220C – navíc řízení délky rámce (příkaz Set Rate)
//    TMS5200  – TMC0285 / CD2501E: TI-99/4A Speech Synthesizer (jiné tabulky
//               výšky tónu a koeficientů K)
//    TMS5100  – TMC0281 / TMS5100 (rev. A, B): Speak & Spell 1978–1981
//    TMS5100A – TMC0281D: pozdější Speak & Spell (jiná tabulka energie)
//    CD2801   – TMC0280: Speak & Math, Speak & Read, Language Translator
//    TMS5110A – TMS5110A / TMS5111 (tabulky K jako TMS5220)
//  Řada 51xx má výšku tónu jen 5 bitů, starší chirp a čte data jen z řečové
//  ROM (žádné FIFO, řízení 4 piny CTL); zbytek jádra je stejný jako 5220.
//
//  Rozhraní SoundChip:
//    write(0, b)   – zápis na datovou sběrnici (/WS): příkaz, nebo v režimu
//                    Speak External bajt do FIFO (16 bajtů)
//    read(0)       – stav (/RS): bit 7 TS (mluví), 6 BL (FIFO z poloviny
//                    prázdné), 5 BE (FIFO prázdné); po Read Byte bajt z VSM
//    writeMemory() – obsah řečové ROM (VSM, TMS6100) pro příkaz Speak (0x50)
//  Příkazy (horní nibble): 0x10 Read Byte, 0x30 Read and Branch (nepodporuje
//  se), 0x4n Load Address, 0x50 Speak, 0x60 Speak External, 0x70 Reset,
//  0x00/0x20 Set Rate (jen TMS5220C).
//  Řada 51xx: write(0, n) = příkaz na pinech CTL (s pulzem PDC): 0 Reset,
//  2 Load Address (další zápis = nibble adresy), 6 Speak Slow, 8 Read Bit,
//  10 Speak, 14 Test Talk; read(0) bit 7 = mluví, bity 0–3 = buffer Read Bit.
//
//  Pomůcka pro přehrávání dat LPC (MMBasic PLAY LPC, demo): speakExternal()
//  si data zkopíruje a během renderu je sama dosypává do FIFO, jako by to
//  dělal procesor na přerušení „buffer low“ (51xx je čte jako řečovou ROM).
//
//  Bity se z bajtů čtou od nejnižšího (stejně z FIFO i z VSM) – formát dat
//  je stejný jako u knihovny Talkie a nástroje BlueWizard / python_wizard.
//
//  ACRSynth – zpěv: setPitch() nahradí výšku znělých rámců vlastní periodou
//  (vzorky 8 kHz, 10..400 = 20..800 Hz); appendExternal() doplňuje data
//  za běhu (rámce generuje CSpeechCore), coeffs() dává tabulky varianty
//  pro kvantování rámců. Řečová ROM (TMS6100) se nepoužívá.
// =============================================================================
#pragma once

#include "synth/speech/speechchip.h"

#include <vector>

namespace acr {
namespace sound {

class ChipTms5220 : public SpeechChip {
public:
  enum Variant { TMS5220 = 0, TMS5220C, TMS5200, TMS5100, TMS5100A, CD2801, TMS5110A };

  explicit ChipTms5220(Variant variant = TMS5220, uint32_t clock = 640000);

  const char * name() const override;
  const char * shortName() const override { return "LPC"; }

  void reset() override;
  void setClock(uint32_t hz) override;
  void write(uint32_t reg, uint8_t value) override;
  uint8_t read(uint32_t reg) override;
  void writeMemory(uint32_t space, uint32_t addr, const uint8_t * data, size_t size) override;

  int channelLevel(int ch) const override;
  double channelFrequency(int ch) const override;

  // --- pomůcky -------------------------------------------------------------
  // Frekvence vlastních vzorků čipu (takt / 80 = 8000 Hz při 640 kHz).
  uint32_t nativeRate() const override { return m_clock / 80; }
  int16_t nextSample() override;   // analogový výstup, -32768..32767
  // Příkaz Speak External a data LPC (kopie); dosypávají se do FIFO samy.
  // Data kratší než 16 bajtů se doplní nulami (čip začne až od 9 bajtů).
  // Řada 51xx data čte místo řečové ROM od začátku (příkaz Speak).
  void speakExternal(const uint8_t * data, size_t size);
  // Příkaz Speak z adresy addr v řečové ROM (writeMemory).
  void speakRom(uint32_t addr);
  // Mluví (nebo ještě čekají data pro speakExternal).
  bool busy() const override;
  void stopSpeech() override;   // příkaz Reset
  float setPitch(float hz) override;

  // ACRSynth: další data za běžící speakExternal() (kopie; přečtené bajty
  // se zahodí). Bajty, které čip ještě nepřečetl (FIFO + čekající data).
  void appendExternal(const uint8_t * data, size_t size);
  size_t pendingExternal() const;
  // Řada TMS51xx (výška tónu 5 bitů, bez FIFO).
  bool is51xx() const { return m_variant >= TMS5100; }

  struct Coeffs {   // tabulky (MAME tms5110r.hxx)
    uint16_t energy[16];
    uint16_t pitch[64];
    int16_t k[10][32];
    int8_t kbits[10];
    uint8_t pitchBits;      // 6 (52xx), 5 (51xx)
    const int8_t * chirp;   // 52 vzorků buzení znělých rámců
  };
  // ACRSynth: tabulky zvolené varianty (kvantování rámců)
  const Coeffs & coeffs() const { return *m_coeff; }

private:

  void processCommand(uint8_t cmd);
  void ctlCommand(uint8_t ctl);   // řada 51xx
  void startSpeak(bool slow);
  void dataWrite(uint8_t data);
  void updateFifoStatus();
  int readBits(int count);
  uint8_t statusRead();
  void parseFrame();
  int16_t clipAnalog(int32_t v) const;
  int32_t lattice();
  int16_t step();          // jeden vzorek čipu
  void clearNewFrame();
  void feedExternal();
  void vsmLoadNibble(uint8_t nibble);
  void vsmDummyRead();
  int vsmReadBit();
  int extReadBit();   // 51xx: data speakExternal místo ROM

  bool talkStatus() const { return m_SPEN || m_TALKD; }
  bool newStop() const { return m_newEnergyIdx == 0x0F; }
  bool newSilence() const { return m_newEnergyIdx == 0; }
  bool newUnvoiced() const { return m_newPitchIdx == 0; }

  Variant m_variant;
  const Coeffs * m_coeff;

  // FIFO
  uint8_t m_fifo[16];
  uint8_t m_fifoHead, m_fifoTail, m_fifoCount, m_fifoBitsTaken;

  // stav řízení
  bool m_SPEN, m_DDIS, m_TALK, m_TALKD, m_prevTalk;
  bool m_bufferEmpty, m_bufferLow;
  bool m_RDB, m_scheduleDummyRead;
  uint8_t m_readByte;
  uint8_t m_rateMode;    // TMS5220C Set Rate

  // rámce
  uint8_t m_newEnergyIdx, m_newPitchIdx, m_newKIdx[10];
  int32_t m_curEnergy, m_curPitch, m_curK[10], m_prevEnergy;
  bool m_zpar, m_uvZpar, m_OLDE, m_OLDP, m_inhibit, m_pitchZero;

  // generátor
  uint8_t m_IP, m_PC, m_subcycle, m_subcReload;
  int32_t m_pitchCount;
  int32_t m_u[11], m_x[10];
  uint16_t m_RNG;
  int32_t m_excitation;

  // řečová ROM (TMS6100)
  std::vector<uint8_t> m_vsm;
  uint32_t m_vsmAddr;
  uint8_t m_vsmNibbles;
  uint8_t m_vsmBit;

  // speakExternal
  std::vector<uint8_t> m_ext;
  size_t m_extPos;
  uint8_t m_extBit;     // 51xx: bit v bajtu m_ext[m_extPos]
  bool m_extActive;     // 51xx: čte se z m_ext místo ROM

  // řada 51xx: piny CTL
  bool m_nextIsAddress;
  uint8_t m_ctlBuffer;

  int32_t m_pitchOverride = 0;   // ACRSynth: perioda zpěvu (0 = z dat)
};

}  // namespace sound
}  // namespace acr
