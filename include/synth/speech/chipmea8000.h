// =============================================================================
//  ChipMea8000.h – řečový syntezátor Philips / Signetics MEA 8000
// =============================================================================
//  Port z MAME (src/devices/sound/mea8000.cpp, licence BSD-3-Clause, autor
//  Antoine Miné), varianta s plovoucí čárkou (bez tabulek 75 KB). Původní
//  soubory: archive/src/SOUND/mame_speech_chips2-2026-12-06.zip (ACRComp).
//  ACRSynth: převzato z ACRComp (src/sound/ChipMea8000); zpěv: setPitch()
//  nahradí výšku z dat (Hz, plynule – fáze pily ve float, bez zaokrouhlení
//  na celé Hz), appendData() doplňuje data za běhu.
//
//  Co čip dělá: 4 formanty – pilový signál (výška tónu) nebo šum projde
//  kaskádou 4 rezonátorů 2. řádu (F1..F3 volitelné, F4 pevně 3500 Hz,
//  šířka pásma ze 4 hodnot). Parametry se plynule interpolují přes rámec
//  8, 16, 32 nebo 64 ms. Výstup 8 kHz při taktu 3,84 MHz (takt / 480).
//  Použití: řečové rozšíření TMPI pro Thomson MO5/TO7, Amstrad CPC, Oric
//  (ve Francii oblíbené, protože umí vyslovit „u“).
//
//  Formát dat: 1 bajt výšky tónu (Hz / 2), pak rámce po 4 bajtech:
//    bajt 0: šířky pásma BW1..BW4 (2 bity každá: 726, 309, 125, 50 Hz)
//    bajt 1: F3 (3 bity, horní) a F2 (5 bitů)
//    bajt 2: F1 (5 bitů, horní) a AMPL bity 3..1
//    bajt 3: AMPL bit 0 (bit 7), délka rámce FD (bity 6–5: 8/16/32/64 ms),
//            změna výšky PI (bity 4–0: -15..15 Hz za 8 ms, 16 = šum)
//
//  Rozhraní SoundChip: write(0, b) = datový registr, write(1, b) = příkazový
//  registr (bit 4 STOP, bit 3+2 opakování rámce, bit 1+0 ROE); read(0) bit 7
//  = REQ (čip přijme další bajt).
// =============================================================================
#pragma once

#include "synth/speech/speechchip.h"

#include <vector>

namespace acr {
namespace sound {

class ChipMea8000 : public SpeechChip {
public:
  explicit ChipMea8000(uint32_t clock = 3840000);

  const char * name() const override { return "MEA8000"; }
  const char * shortName() const override { return "MEA"; }

  void reset() override;
  void setClock(uint32_t hz) override;
  void write(uint32_t reg, uint8_t value) override;
  uint8_t read(uint32_t reg) override;

  int channelLevel(int ch) const override;
  double channelFrequency(int ch) const override;

  uint32_t nativeRate() const override { return m_clock / 480; }
  int16_t nextSample() override;
  bool busy() const override;
  void stopSpeech() override;
  float setPitch(float hz) override;

  // ACRSynth: další data za běžící speakData() (kopie); bajty, které čip
  // ještě nepřečetl (čekající data + rozpracovaný rámec)
  void appendData(const uint8_t * data, size_t size);
  size_t pendingData() const { return m_data.size() - m_dataPos; }

  // ACRSynth: tabulky kvantování (kódování rámců v CSpeechCore)
  struct Tables {
    const int16_t * fm1;    // 32 hodnot F1 (Hz)
    const int16_t * fm2;    // 32 hodnot F2
    const int16_t * fm3;    // 8 hodnot F3
    int16_t fm4;            // pevný F4
    const int16_t * bw;     // 4 šířky pásma (Hz)
    const int16_t * ampl;   // 16 amplitud (× 1000)
  };
  static Tables tables();

  // Data (výška tónu + rámce po 4 bajtech, kopie); dosypávají se samy,
  // když čip žádá další bajt (REQ).
  void speakData(const uint8_t * data, size_t size);

private:
  enum State { STOPPED, WAIT_FIRST, STARTED, SLOWING };

  struct Filter {
    float fm, lastFm;       // frekvence (Hz)
    float bw, lastBw;       // šířka pásma (Hz)
    float out, lastOut;     // stav filtru
  };

  bool acceptByte() const;
  void dataWrite(uint8_t data);
  void shiftFrame();
  void decodeFrame();
  void startFrame();
  void stopFrame();
  float interp(float org, float dst) const;
  float filterStep(int i, float input);
  float computeSample();
  void feed();

  State m_state;
  uint8_t m_buf[4];
  int m_bufPos;
  bool m_cont, m_roe;
  int m_frameLength, m_framePos, m_frameLog;   // v jednotkách 1/64 ms
  Filter m_f[4];
  float m_lastAmpl, m_ampl;
  int m_lastPitch, m_pitch;
  bool m_noise;
  uint32_t m_phi;
  uint32_t m_rng;
  float m_out;

  std::vector<uint8_t> m_data;
  size_t m_dataPos;

  float m_pitchOverride = 0.0f;   // ACRSynth: výška zpěvu (Hz, 0 = z dat)
  float m_phase = 0.0f;           // ACRSynth: fáze pily 0..1
};

}  // namespace sound
}  // namespace acr
