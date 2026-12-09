// =============================================================================
//  ChipSaa1099.h – Philips SAA1099 (SAM Coupé, Creative Game Blaster / CMS)
// =============================================================================
//  Vlastní implementace podle datasheetu SAA1099 a chování emulace MAME:
//    - 6 tónových kanálů: f = clock * 2^oktáva / (512 * (511 - n)),
//      registry 0x00–0x05 hlasitost (dolní nibble vlevo, horní vpravo),
//      0x08–0x0D frekvence, 0x10–0x12 oktávy (2 kanály na registr),
//      0x14 povolení tónu, 0x15 povolení šumu,
//    - 2 šumy (0x16): clock/256, /512, /1024 nebo takt kanálu 0 / 3,
//      18bitový posuvný registr,
//    - 2 obálky (0x18, 0x19) pro kanály 2 a 5: 8 tvarů, rozlišení 4/3 bity,
//      pravá strana může být obrácená; takt = přetečení kanálu 1 / 4
//      (nebo zápis adresy obálky, bit 5),
//    - 0x1C: bit 0 = výstup zapnutý, bit 1 = synchronizace (reset generátorů).
//  write(reg, value): reg = číslo registru 0x00–0x1F (jako příkaz VGM 0xBD).
//  Když kanál hraje tón i šum, výstup je jejich průměr.
// =============================================================================
#pragma once

#include "ChipUtil.h"
#include "SoundChip.h"

namespace acr {
namespace sound {

class ChipSaa1099 : public SoundChip {
public:
  explicit ChipSaa1099(uint32_t clock = 8000000);

  const char * name() const override { return "SAA1099"; }
  const char * shortName() const override { return "SAA"; }
  void reset() override;
  void setClock(uint32_t hz) override;
  void setRate(uint32_t rate) override;
  void write(uint32_t reg, uint8_t value) override;
  uint8_t read(uint32_t reg) override { return reg < 32 ? m_regs[reg] : 0xFF; }
  void render(int32_t * out, int frames) override;
  int channelCount() const override { return 6; }
  const char * channelName(int ch) const override;
  int channelLevel(int ch) const override;
  double channelFrequency(int ch) const override;

private:
  uint32_t toneHalf(int ch) const;
  uint32_t noisePeriod(int n) const;
  void envStep(int e);
  void envReset(int e);
  void advance(uint32_t ticks);
  uint32_t ticksToEvent() const;
  void levels(int32_t & l, int32_t & r) const;

  uint8_t  m_regs[32];
  uint32_t m_toneLeft[6];
  uint8_t  m_tone[6];
  uint32_t m_noiseLeft[2];
  uint32_t m_noiseLfsr[2];
  uint8_t  m_envPos[2];       // krok 0..63
  uint8_t  m_envMode[2];      // registr obálky při posledním resetu
  TickClock m_tc;
};

}  // namespace sound
}  // namespace acr
