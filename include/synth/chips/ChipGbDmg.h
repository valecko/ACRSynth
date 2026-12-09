// =============================================================================
//  ChipGbDmg.h – Nintendo Game Boy (DMG) APU
// =============================================================================
//  Vlastní implementace podle Pan Docs („Audio“) / gbdev wiki:
//    - kanál 1 obdélník se sweepem (NR10–NR14), kanál 2 obdélník (NR21–NR24):
//      krok střídy každých 4·(2048 − x) taktů, f = 131072 / (2048 − x),
//    - kanál 3 vlna (NR30–NR34, paměť vlny $FF30–$FF3F, 32 vzorků × 4 bity):
//      krok 2·(2048 − x) taktů, hlasitost 100 / 50 / 25 %,
//    - kanál 4 šum (NR41–NR44): perioda dělitel << s, 15 / 7bitový LFSR,
//    - sekvencer 512 Hz: délka 256 Hz, sweep 128 Hz, obálka 64 Hz,
//    - NR50 hlavní hlasitost L/R, NR51 panorama (stereo), NR52 zapnutí.
//  write(reg, value): reg = adresa − $FF10 (0x00–0x2F, příkaz VGM 0xB3).
//  Takt 4 194 304 Hz. Kanál s vypnutým DAC (NRx2 & 0xF8 == 0) mlčí.
// =============================================================================
#pragma once

#include "ChipUtil.h"
#include "SoundChip.h"

namespace acr {
namespace sound {

class ChipGbDmg : public SoundChip {
public:
  explicit ChipGbDmg(uint32_t clock = 4194304);

  const char * name() const override { return "GB DMG"; }
  const char * shortName() const override { return "GB"; }
  void reset() override;
  void setClock(uint32_t hz) override;
  void setRate(uint32_t rate) override;
  void write(uint32_t reg, uint8_t value) override;
  uint8_t read(uint32_t reg) override { return reg < 0x30 ? m_regs[reg] : 0xFF; }
  void render(int32_t * out, int frames) override;
  int channelCount() const override { return 4; }
  const char * channelName(int ch) const override;
  int channelLevel(int ch) const override;
  double channelFrequency(int ch) const override;

private:
  struct Chan {
    uint8_t  on = 0;          // kanál běží (spuštěn, délka nedošla)
    uint32_t left = 1;        // takty do kroku generátoru
    uint8_t  pos = 0;         // krok střídy / vzorek vlny
    uint16_t length = 0;
    uint8_t  volume = 0;      // obálka 0..15
    uint8_t  envTimer = 0;
    uint16_t freq = 0;        // 11 bitů
  };

  uint32_t period(int ch) const;
  bool dacOn(int ch) const;
  int output(int ch) const;   // 0..15
  void trigger(int ch);
  void frameStep();
  uint16_t sweepCalc();

  uint8_t  m_regs[0x30];
  Chan     m_ch[4];
  uint16_t m_lfsr = 0x7FFF;
  uint16_t m_sweepShadow = 0;
  uint8_t  m_sweepTimer = 0, m_sweepOn = 0;
  uint32_t m_frameLeft = 8192;   // 4 194 304 / 512
  uint8_t  m_frameStep = 0;
  TickClock m_tc;
};

}  // namespace sound
}  // namespace acr
