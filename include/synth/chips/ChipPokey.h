// =============================================================================
//  ChipPokey.h – Atari POKEY (C012294), zvuková část
// =============================================================================
//  Vlastní implementace podle Atari Hardware Manual / chování MAME:
//    - 4 kanály: AUDF1–4 (0, 2, 4, 6) dělič, AUDC1–4 (1, 3, 5, 7):
//      bity 7–5 zkreslení, bit 4 „jen hlasitost“, bity 3–0 hlasitost,
//    - AUDCTL (8): bit 0 základ 15 kHz (clock/114) místo 64 kHz (clock/28),
//      bit 1 / 2 horní propust kanálu 2 / 1 taktem kanálu 4 / 3,
//      bit 3 / 4 spojení 3+4 / 1+2 do 16 bitů, bit 5 / 6 kanál 3 / 1
//      taktem 1,79 MHz, bit 7 9bitový polynom místo 17bitového,
//    - STIMER (9) restartuje čítače.
//  Perioda: základ (AUDF+1)·28/114, 1,79 MHz AUDF+4, 16 bitů AUDF16+7.
//  Při přetečení čítače: bez bitu 7 AUDC jen když je bit 5bitového
//  polynomu 1; pak bit 5 = překlopení (čistý tón), bit 6 = 4bitový polynom,
//  jinak 17 / 9bitový. Polynomy běží taktem čipu, hodnota se bere podle
//  absolutního času (tabulky bitů, 17bitová 16 KB).
//  write(reg, value): reg = 0x00–0x0F (jako příkaz VGM 0xBB).
// =============================================================================
#pragma once

#include "ChipUtil.h"
#include "SoundChip.h"

#include <vector>

namespace acr {
namespace sound {

class ChipPokey : public SoundChip {
public:
  explicit ChipPokey(uint32_t clock = 1789772);

  const char * name() const override { return "POKEY"; }
  const char * shortName() const override { return "PKY"; }
  void reset() override;
  void setClock(uint32_t hz) override;
  void setRate(uint32_t rate) override;
  void write(uint32_t reg, uint8_t value) override;
  uint8_t read(uint32_t reg) override { return reg < 16 ? m_regs[reg] : 0xFF; }
  void render(int32_t * out, int frames) override;
  int channelCount() const override { return 4; }
  const char * channelName(int ch) const override;
  int channelLevel(int ch) const override;
  double channelFrequency(int ch) const override;

private:
  uint32_t period(int ch) const;   // 0 = kanál nepočítá (spojený nižší kanál)
  void expire(int ch);
  void restartCounters();
  int32_t level() const;
  bool polyBit(const std::vector<uint8_t> & bits, uint32_t len) const;

  uint8_t  m_regs[16];
  uint32_t m_left[4];
  uint8_t  m_out[4];
  uint8_t  m_filter[2];     // klopné obvody horní propusti kanálů 1, 2
  uint64_t m_time = 0;      // takty od startu (poloha polynomů)
  std::vector<uint8_t> m_poly4, m_poly5, m_poly9, m_poly17;   // bity po bajtech
  TickClock m_tc;
};

}  // namespace sound
}  // namespace acr
