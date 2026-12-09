// =============================================================================
//  ChipK051649.h – Konami SCC (K051649, MSX) a SCC+ (K052539)
// =============================================================================
//  Vlastní implementace podle MSX wiki / chování MAME:
//    - 5 kanálů s vlnou 32 × 8 bitů se znaménkem; u K051649 sdílí kanály
//      4 a 5 jednu vlnu (zápis 0x60–0x7F), SCC+ má 5 vln,
//    - frekvence 12 bitů: f = clock / (16 · (F + 1)), F < 9 = ticho; takt
//      ve VGM (1 789 772) je polovina taktu MSX, tj. f = 3,58 MHz / (32 · (F + 1))
//      (jako MAME; krok vlny každých (F + 1) taktů dvojnásobku clock),
//    - hlasitost 4 bity na kanál, zapnutí kanálů bity 0–4.
//  write(reg, value): reg = port << 8 | adresa (příkaz VGM 0xD2 pp aa dd):
//    port 0 vlna (0x00–0x7F), 1 frekvence (0–9), 2 hlasitost (0–4),
//    3 zapnutí, 4 vlna SCC+ (0x00–0x9F), 5 testovací registr (ignoruje se).
// =============================================================================
#pragma once

#include "ChipUtil.h"
#include "SoundChip.h"

namespace acr {
namespace sound {

class ChipK051649 : public SoundChip {
public:
  explicit ChipK051649(uint32_t clock = 1789772);

  const char * name() const override { return "K051649"; }
  const char * shortName() const override { return "SCC"; }
  void reset() override;
  void setClock(uint32_t hz) override;
  void setRate(uint32_t rate) override;
  void write(uint32_t reg, uint8_t value) override;
  void render(int32_t * out, int frames) override;
  int channelCount() const override { return 5; }
  const char * channelName(int ch) const override;
  int channelLevel(int ch) const override;
  double channelFrequency(int ch) const override;

private:
  bool active(int ch) const { return ((m_keyOn >> ch) & 1) && m_freq[ch] > 8 && m_volume[ch]; }

  int8_t   m_wave[5][32];
  uint16_t m_freq[5];
  uint8_t  m_volume[5];
  uint8_t  m_keyOn = 0;
  uint32_t m_left[5];
  uint8_t  m_pos[5];
  TickClock m_tc;
};

}  // namespace sound
}  // namespace acr
