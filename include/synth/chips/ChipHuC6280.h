// =============================================================================
//  ChipHuC6280.h – Hudson HuC6280 PSG (PC Engine / TurboGrafx-16)
// =============================================================================
//  Vlastní implementace podle dokumentace PC Engine (Charles MacDonald,
//  „pcetech“) a chování MAME:
//    - 6 kanálů s vlnou 32 × 5 bitů, f = clock / (32 · F), F 12 bitů (0 = 4096),
//    - registry: 0 výběr kanálu, 1 hlavní hlasitost (L horní, P dolní nibble),
//      2/3 frekvence, 4 řízení (bit 7 zapnuto, bit 6 DDA, bity 4–0 hlasitost),
//      5 balance L/P, 6 data vlny (zápis s posunem indexu; v režimu DDA
//      přímá hodnota), 7 šum (kanály 5 a 6: bit 7 zapnuto, bity 4–0 frekvence),
//      8/9 LFO (zatím se ignoruje),
//    - hlasitost logaritmicky po 1,5 dB: kanál 5 bitů, hlavní a balance
//      4 bity po 3 dB.
//  write(reg, value): reg = 0–9 (příkaz VGM 0xB9).
// =============================================================================
#pragma once

#include "ChipUtil.h"
#include "SoundChip.h"

namespace acr {
namespace sound {

class ChipHuC6280 : public SoundChip {
public:
  explicit ChipHuC6280(uint32_t clock = 3579545);

  const char * name() const override { return "HuC6280"; }
  const char * shortName() const override { return "PCE"; }
  void reset() override;
  void setClock(uint32_t hz) override;
  void setRate(uint32_t rate) override;
  void write(uint32_t reg, uint8_t value) override;
  void render(int32_t * out, int frames) override;
  int channelCount() const override { return 6; }
  const char * channelName(int ch) const override;
  int channelLevel(int ch) const override;
  double channelFrequency(int ch) const override;

private:
  struct Chan {
    uint16_t freq = 0;
    uint8_t  control = 0, balance = 0, noise = 0;
    uint8_t  wave[32];
    uint8_t  index = 0;     // index zápisu vlny
    uint8_t  pos = 0;       // přehrávaný vzorek
    uint8_t  dda = 0;
    uint32_t left = 1;
    uint32_t noiseLeft = 1;
    uint32_t lfsr = 1;
  };

  bool noiseOn(int ch) const { return ch >= 4 && (m_ch[ch].noise & 0x80); }
  uint32_t period(int ch) const;
  int sample(int ch) const;            // −16..15
  int gain(int ch, bool right) const;  // 0..125

  Chan    m_ch[6];
  uint8_t m_select = 0, m_main = 0;
  int32_t m_volTable[32];
  TickClock m_tc;
};

}  // namespace sound
}  // namespace acr
