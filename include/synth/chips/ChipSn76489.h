// =============================================================================
//  ChipSn76489.h – SN76489 / SN76496 / Sega PSG (docs/ZVUKOVE_CIPY_NAVRH.md)
// =============================================================================
//  Vlastní implementace podle popisu SMS Power („SN76489“) a VGM specifikace:
//    - 3 tónové kanály: 10bitový čítač, krok každých 16 taktů, při nule
//      znovu nabít periodou a překlopit výstup → f = clock / (32*P),
//    - šum: perioda 0x10/0x20/0x40 nebo perioda kanálu 2, při každé náběžné
//      hraně posun LFSR (šířka a odbočky podle varianty), výstup = bit 0,
//      zápis registru šumu LFSR vynuluje,
//    - hlasitost 4 bity, útlum 2 dB na krok, 15 = ticho,
//    - zápis: bajt s bitem 7 = latch (kanál, typ, dolní 4 bity), bajt bez
//      bitu 7 = data (tón: horních 6 bitů periody, ostatní: 4 bity),
//    - Game Gear stereo (port 0x06): bit kanálu+4 = vlevo, bit kanálu = vpravo.
//  Varianty (feedback, šířka LFSR, příznaky) jako v hlavičce VGM:
//    Sega (SMS/MD): feedback 0x0009, šířka 16; TI SN76489: 0x0003, 15.
// =============================================================================
#pragma once

#include "SoundChip.h"

namespace acr {
namespace sound {

class ChipSn76489 : public SoundChip {
public:
  // Příznaky jako bajt 0x2B hlavičky VGM.
  enum {
    FLAG_FREQ0_IS_0x400 = 0x01,   // perioda 0 = 0x400 (jinak 1 = konstanta)
    FLAG_NEGATE         = 0x02,   // obrácený výstup (na zvuk vliv nemá)
    FLAG_NO_STEREO      = 0x04,   // bez stereo registru Game Gear
  };

  explicit ChipSn76489(uint32_t clock = 3579545);

  const char * name() const override { return "SN76489"; }
  const char * shortName() const override { return "SN"; }
  void reset() override;
  void setClock(uint32_t hz) override;
  void setRate(uint32_t rate) override;
  // reg 0 = datový port, reg 1 = stereo Game Gear
  void write(uint32_t reg, uint8_t value) override;
  void render(int32_t * out, int frames) override;
  int channelCount() const override { return 4; }
  const char * channelName(int ch) const override;
  int channelLevel(int ch) const override;
  double channelFrequency(int ch) const override;

  // Varianta čipu (0 = ponechat výchozí Sega 0x0009 / 16 / 0).
  void setVariant(uint16_t feedback, uint8_t width, uint8_t flags);

private:
  void tick();
  void updateStep();

  uint16_t m_period[4];   // 0..2 tóny, 3 = řízení šumu (3 bity)
  uint8_t  m_volume[4];
  int32_t  m_counter[4];
  uint8_t  m_out[4];      // výstup generátoru (0/1)
  uint8_t  m_noiseToggle;
  uint32_t m_lfsr;
  uint8_t  m_latch;       // naposledy vybraný registr 0..7 (kanál*2 + typ)
  uint8_t  m_stereo;      // Game Gear: bit ch+4 vlevo, bit ch vpravo

  uint16_t m_feedback = 0x0009;
  uint8_t  m_width = 16;
  uint8_t  m_flags = 0;

  uint32_t m_step = 0;    // tiky (clock/16) na vzorek, 16.16
  uint32_t m_frac = 0;
};

}  // namespace sound
}  // namespace acr
