// =============================================================================
//  ChipNesApu.h – Ricoh 2A03 APU (Nintendo NES / Famicom)
// =============================================================================
//  Vlastní implementace podle NESdev Wiki („APU“):
//    - 2 pulzní kanály ($4000–$4007): střída, obálka, sweep, délka,
//      krok sekvenceru každých 2·(t+1) taktů CPU, f = clock / (16·(t+1)),
//      ztlumení při t < 8 nebo cíli sweepu > $7FF,
//    - trojúhelník ($4008–$400B): lineární čítač, 32 kroků, f = clock / (32·(t+1)),
//    - šum ($400C–$400F): 15bitový LFSR (režim 1 = krátká perioda 93),
//    - DMC ($4010–$4013): 1bitová delta, vzorky z paměti $8000–$FFFF
//      (VGM datový blok typu 0xC2 → writeMemory), $4011 přímý zápis úrovně,
//    - $4015 povolení kanálů, $4017 sekvencer snímků (4 / 5 kroků,
//      čtvrtsnímek = obálky a lineární čítač, půlsnímek = délky a sweep).
//  Mix nelineární (vzorce NESdev): pulse = 95,52 / (8128/n + 100),
//  tnd = 163,67 / (24329/(3t + 2n + d) + 100), předpočítané tabulky.
//  write(reg, value): reg = 0x00–0x17 = adresa $4000–$4017 (příkaz VGM 0xB4).
//  FDS (bit 31 taktu ve VGM) se nepodporuje. Takt výchozí NTSC 1 789 772 Hz.
// =============================================================================
#pragma once

#include "ChipUtil.h"
#include "SoundChip.h"

#include <vector>

namespace acr {
namespace sound {

class ChipNesApu : public SoundChip {
public:
  explicit ChipNesApu(uint32_t clock = 1789772);

  const char * name() const override { return "NES APU"; }
  const char * shortName() const override { return "NES"; }
  void reset() override;
  void setClock(uint32_t hz) override;
  void setRate(uint32_t rate) override;
  void write(uint32_t reg, uint8_t value) override;
  void render(int32_t * out, int frames) override;
  int channelCount() const override { return 5; }
  const char * channelName(int ch) const override;
  int channelLevel(int ch) const override;
  double channelFrequency(int ch) const override;

  // Paměť pro DMC ($8000–$FFFF), z datového bloku VGM.
  void writeMemory(uint32_t space, uint32_t addr, const uint8_t * data, size_t size) override;

private:
  struct Envelope {
    uint8_t start = 0, divider = 0, decay = 0;
    void clock(uint8_t reg);
    int volume(uint8_t reg) const { return (reg & 0x10) ? (reg & 0x0F) : decay; }
  };
  struct Pulse {
    uint8_t  reg[4] = { 0, 0, 0, 0 };
    uint32_t timer = 0;        // 11 bitů
    uint32_t left = 2;
    uint8_t  seq = 0;
    uint8_t  length = 0;
    uint8_t  sweepDiv = 0, sweepReload = 0;
    Envelope env;
  };

  void clockQuarter();
  void clockHalf();
  uint32_t sweepTarget(int i) const;
  bool pulseMuted(int i) const;
  int pulseOut(int i) const;
  void dmcFetch();
  void dmcStep();
  void noiseStep();
  int32_t mix() const;
  uint32_t pulsePeriod(int i) const { return 2 * (m_pulse[i].timer + 1); }

  Pulse    m_pulse[2];
  // trojúhelník
  uint8_t  m_triReg = 0;
  uint32_t m_triTimer = 0, m_triLeft = 1;
  uint8_t  m_triSeq = 0, m_triLength = 0, m_triLinear = 0, m_triReloadFlag = 0;
  // šum
  uint8_t  m_noiseReg = 0, m_noiseMode = 0, m_noiseLength = 0;
  uint32_t m_noisePeriod = 4, m_noiseLeft = 4;
  uint16_t m_lfsr = 1;
  Envelope m_noiseEnv;
  // DMC
  uint8_t  m_dmcReg = 0, m_dmcLevel = 0, m_dmcShift = 0, m_dmcBits = 8;
  uint8_t  m_dmcBuffer = 0, m_dmcBufferFull = 0, m_dmcSilence = 1;
  uint16_t m_dmcAddr = 0xC000, m_dmcCur = 0xC000;
  uint16_t m_dmcLength = 1, m_dmcRemaining = 0;
  uint32_t m_dmcPeriod = 428, m_dmcLeft = 428;
  std::vector<uint8_t> m_memory;   // $8000–$FFFF (prázdné = bez dat)
  // sekvencer snímků
  uint8_t  m_frameMode = 0, m_frameStep = 0;
  uint32_t m_frameLeft = 7457;
  uint8_t  m_status = 0;

  int32_t  m_pulseTable[31];
  int32_t  m_tndTable[203];
  TickClock m_tc;
};

}  // namespace sound
}  // namespace acr
