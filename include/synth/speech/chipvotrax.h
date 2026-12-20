// =============================================================================
//  ChipVotrax.h – fonémový syntezátor Votrax SC-01-A
// =============================================================================
//  Port z MAME (src/devices/sound/votrax.cpp, licence BSD-3-Clause, autor
//  Olivier Galibert). Původní soubory:
//  archive/src/SOUND/mame_speech_chips-2026-12-05.zip (ACRComp).
//  ACRSynth: převzato z ACRComp (src/sound/ChipVotrax), změny viz níže.
//
//  Co čip dělá: 64 fonémů angličtiny z interní ROM (512 B: formanty F1..F3,
//  hlasitost hlasu a šumu, délka, uzávěr). Analogová část (spínané
//  kondenzátory) je simulovaná číslicovými filtry (bilineární transformace).
//  Výstup takt / 18 = 40 kHz při taktu 720 kHz. Výška tónu jen ze 2 bitů
//  intonace (inflection) a F1.
//  Použití: Votrax Type 'N Talk, Alien Group Voice Box, Apple II Mockingboard
//  (Speech), arkády Gottlieb (Q*bert), Bally/Midway (Gorf, Wizard of Wor).
//
//  ROM: sc01a.bin (512 B) předá volající přes setRom() (ACRSynth: soubor
//  speech/sc01a.bin na SD kartě – ROM není volně šiřitelná, proto není
//  v programu jako v ACRComp). Bez ROM čip mlčí.
//
//  ACRSynth – zpěv: setPitch() nahradí periodu z intonace a F1 vlastní
//  periodou (takty 20 kHz, 16..255 = 78..1250 Hz). Glotální pulz se pro
//  periodu kratší než 72 taktů zkrátí ve stejném poměru a hradlování šumu
//  (bit 6 čítače výšky) běží dál s přirozenou periodou čipu.
//
//  Rozhraní SoundChip:
//    write(0, p)  – foném (bity 0–5, tabulka phonemeName())
//    write(1, i)  – intonace (bity 0–1)
//    read(0)      – bit 7 A/R (1 = foném dohrál, čip přijme další)
//
//  Přesnost: na ESP32 (ACR_SMALL_RAM / ESP_PLATFORM) se počítá ve float
//  místo double (ESP32 nemá FPU pro double).
// =============================================================================
#pragma once

#include "synth/speech/speechchip.h"

#include <vector>

namespace acr {
namespace sound {

// (ACR_SMALL_RAM testovat hodnotou – MMBasic ho definuje i jako 0, viz SpeechStream.h)
#if defined(ESP_PLATFORM) || (defined(ACR_SMALL_RAM) && ACR_SMALL_RAM)
typedef float VotraxReal;
#else
typedef double VotraxReal;
#endif

class ChipVotrax : public SpeechChip {
public:
  explicit ChipVotrax(uint32_t clock = 720000);

  const char * name() const override { return "SC-01-A"; }
  const char * shortName() const override { return "VTX"; }

  void reset() override;
  void setClock(uint32_t hz) override;
  void write(uint32_t reg, uint8_t value) override;
  uint8_t read(uint32_t reg) override;

  int channelLevel(int ch) const override;

  uint32_t nativeRate() const override { return m_clock / 18; }
  int16_t nextSample() override;
  bool busy() const override;
  void stopSpeech() override;
  float setPitch(float hz) override;

  // ACRSynth: obsah ROM sc01a.bin (512 B, musí žít s čipem)
  void setRom(const uint8_t * rom) { m_rom = rom; }

  // Řada fonémů (bity 0–5 foném, bity 6–7 intonace; kopie); posílají se
  // samy podle A/R. Na konec se přidá STOP (0x3F).
  void speakPhonemes(const uint8_t * codes, size_t count);

  // Název fonému ("EH3", "PA0"…); nullptr pro kód > 63.
  static const char * phonemeName(int code);

private:
  void phoneCommit();
  void chipUpdate();
  void filtersCommit(bool force);
  VotraxReal analogCalc();
  void phoneTick();
  void feed();

  void buildStandardFilter(VotraxReal * a, VotraxReal * b, double c1t, double c1b,
                           double c2t, double c2b, double c3, double c4);
  void buildLowpassFilter(VotraxReal * a, VotraxReal * b, double c1t, double c1b);
  void buildNoiseShaperFilter(VotraxReal * a, VotraxReal * b, double c1, double c2t,
                              double c2b, double c3, double c4);
  void buildInjectionFilter(VotraxReal * a, VotraxReal * b, double c1b, double c2t,
                            double c2b, double c3, double c4);

  // časovač fonému (v taktech hlavních hodin)
  enum { T_NONE, T_COMMIT_PHONE, T_END_OF_PHONE };
  int m_timerParam;
  int64_t m_timerLeft;

  double m_sclock, m_cclock;
  uint32_t m_sampleCount;

  uint8_t m_inflection, m_phone;
  bool m_ar;

  uint8_t m_romDuration, m_romVd, m_romCld;
  uint8_t m_romFa, m_romFc, m_romVa;
  uint8_t m_romF1, m_romF2, m_romF2q, m_romF3;
  bool m_romClosure, m_romPause;

  uint8_t m_curFa, m_curFc, m_curVa;
  uint8_t m_curF1, m_curF2, m_curF2q, m_curF3;
  uint8_t m_filtFa, m_filtFc, m_filtVa;
  uint8_t m_filtF1, m_filtF2, m_filtF2q, m_filtF3;

  uint16_t m_phonetick;
  uint8_t m_ticks, m_pitch, m_closure, m_updateCounter;
  bool m_curClosure;
  uint16_t m_noise;
  bool m_curNoise;

  VotraxReal m_voice1[4], m_voice2[4], m_voice3[4];
  VotraxReal m_noise1[3], m_noise2[3], m_noise3[2], m_noise4[2];
  VotraxReal m_vn1[4], m_vn2[4], m_vn3[4], m_vn4[4], m_vn5[2], m_vn6[2];
  VotraxReal m_f1a[4], m_f1b[4], m_f2va[4], m_f2vb[4], m_f2na[2], m_f2nb[2];
  VotraxReal m_f3a[4], m_f3b[4], m_f4a[4], m_f4b[4], m_fxa[1], m_fxb[2];
  VotraxReal m_fna[3], m_fnb[3];

  std::vector<uint8_t> m_queue;
  size_t m_queuePos;
  int m_tail;        // vzorky dozvuku po STOP, než busy() = false

  const uint8_t * m_rom = nullptr;   // ACRSynth: sc01a.bin
  int m_pitchPeriod = 0;             // ACRSynth: perioda zpěvu (0 = z čipu)
  uint8_t m_gate = 0;                // ACRSynth: přirozený čítač výšky (šum)
};

}  // namespace sound
}  // namespace acr
