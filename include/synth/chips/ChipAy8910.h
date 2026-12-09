// =============================================================================
//  ChipAy8910.h – AY-3-8910 / YM2149 (docs/ZVUKOVE_CIPY_NAVRH.md)
// =============================================================================
//  Převzato z emulace AY v jádru IOS (third_party/IOS/.../DS_EmuChip_AY38910,
//  ZX 128K) a přepsáno na třídu bez globálního kontextu. Stav se posouvá po
//  událostech (překlopení tónu, krok šumu, krok obálky), mezi nimi je výstup
//  kanálů konstantní – render() ho průměruje přes interval vzorku.
//
//  Registry podle datasheetu AY-3-8910:
//    - tón: půlperioda 8*P taktů (P = 12 bitů, 0 = 1), f = clock / (16*P),
//    - šum: 17bitový LFSR, krok každých 16*N taktů (N = 5 bitů, 0 = 1),
//    - obálka: AY 16 kroků po 16*E taktech, YM2149 32 kroků po 8*E taktech
//      (stejná perioda cyklu), tvar R13 (CONT, ATT, ALT, HOLD); zápis R13
//      obálku restartuje,
//    - mixer R7: bit kanálu = tón / šum vypnutý (pak na výstupu 1),
//    - hlasitost R8..R10 (bit 4 = obálka).
//  Tabulky hlasitosti: naměřené DAC AY a YM (podle emulátoru ayumi, MIT).
//
//  Stereo: Mono, ABC (A vlevo, B střed, C vpravo), ACB.
// =============================================================================
#pragma once

#include "SoundChip.h"

namespace acr {
namespace sound {

class ChipAy8910 : public SoundChip {
public:
  enum Stereo { STEREO_MONO, STEREO_ABC, STEREO_ACB };

  explicit ChipAy8910(bool ym2149 = false, uint32_t clock = 1773400);

  const char * name() const override { return m_ym ? "YM2149" : "AY-3-8910"; }
  const char * shortName() const override { return m_ym ? "YM" : "AY"; }
  void reset() override;
  void setClock(uint32_t hz) override;
  void setRate(uint32_t rate) override;
  void write(uint32_t reg, uint8_t value) override;
  uint8_t read(uint32_t reg) override;
  void render(int32_t * out, int frames) override;
  int channelCount() const override { return 3; }
  const char * channelName(int ch) const override;
  int channelLevel(int ch) const override;
  double channelFrequency(int ch) const override;

  void setStereo(Stereo mode);
  bool isYm() const { return m_ym; }

  // Registr podle adresy jako na sběrnici (BDIR/BC1): adresa, pak data.
  void writeAddr(uint8_t reg) { m_addr = reg; }
  void writeData(uint8_t value) { write(m_addr, value); }

private:
  uint32_t toneHalf(int ch) const;
  uint32_t noisePeriod() const;
  uint32_t envPeriod() const;
  void envUpdateVol();
  void envRestart();
  void envStep();
  void updateLive();
  void updateOutput();
  uint32_t ticksToEvent() const;
  void advance(uint32_t ticks);
  void updateStep();

  bool m_ym;
  uint8_t m_regs[16];
  uint8_t m_addr = 0;

  uint32_t m_toneLeft[3];
  uint8_t m_toneOut[3];
  uint32_t m_noiseLeft;
  uint32_t m_noiseLfsr;
  uint8_t m_noiseOut;
  uint32_t m_envLeft;
  uint8_t m_envPos;     // krok v cyklu 0..(m_envSteps-1)
  uint8_t m_envSteps;   // 16 (AY) / 32 (YM)
  uint8_t m_envUp;
  uint8_t m_envHold;
  uint8_t m_envVol;     // index do tabulky (AY 0..15, YM 0..31)

  int32_t m_level[3];   // aktuální výstup kanálů (0..4000)
  uint8_t m_toneLive, m_noiseLive, m_envLive;

  // takty čipu na vzorek výstupu: 16.16
  uint32_t m_step = 0;
  uint32_t m_frac = 0;
  int m_panL[3], m_panR[3];   // 0..256
};

}  // namespace sound
}  // namespace acr
