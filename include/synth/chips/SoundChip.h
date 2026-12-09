// =============================================================================
//  SoundChip.h – rozhraní emulovaného zvukového čipu (docs/ZVUKOVE_CIPY_NAVRH.md)
// =============================================================================
//  Čip se počítá po vzorcích výstupu: render() přičte do bufferu 'frames'
//  stereo vzorků (L, R prokládaně, int32) při frekvenci nastavené setRate().
//  Uvnitř vzorku čip průměruje svůj výstup přes všechny takty (obdélníkový
//  filtr proti aliasingu).
//
//  Úroveň: jeden čip naplno dá na každé straně nejvýš asi ±12 000, takže se
//  sečte několik čipů a mixer (SoundMixer) až pak ořízne na int16. Čipy smí
//  mít stejnosměrnou složku (AY je unipolární), odstraní ji mixer.
//
//  Čip nemá globální data – instancí může být víc (2× AY, 2× SN…).
//  Zápis a render volá jedno vlákno (synchronizace je věc volajícího).
// =============================================================================
#pragma once

#include <stddef.h>
#include <stdint.h>

namespace acr {
namespace sound {

class SoundChip {
public:
  virtual ~SoundChip() {}

  virtual const char * name() const = 0;   // např. "AY-3-8910"
  // Zkratka do 3 znaků pro řádky kanálů v přehrávači ("AY", "NES").
  virtual const char * shortName() const = 0;

  virtual void reset() = 0;
  virtual void setClock(uint32_t hz) = 0;   // takt čipu (vstup hodin)
  uint32_t clock() const { return m_clock; }
  virtual void setRate(uint32_t rate) = 0;  // frekvence výstupu (vzorky/s)
  uint32_t rate() const { return m_rate; }

  // Zápis registru. Význam 'reg' podle čipu (AY: číslo registru 0..15,
  // SN76489: 0 = datový port, 1 = stereo Game Gear).
  virtual void write(uint32_t reg, uint8_t value) = 0;
  virtual uint8_t read(uint32_t reg) { (void) reg; return 0xFF; }

  // Přičte frames stereo vzorků do out (out[2*i] = L, out[2*i+1] = R).
  virtual void render(int32_t * out, int frames) = 0;

  // Hlasitost čipu 0..256 (256 = 1,0) pro levou a pravou stranu.
  void setVolume(int left, int right) { m_volL = left; m_volR = right; }

  // Kanály pro zobrazení (ukazatele v přehrávači): počet, krátký název
  // ("A", "N"…) a hlasitost 0..15 podle registrů (0 = kanál mlčí).
  virtual int channelCount() const { return 0; }
  virtual const char * channelName(int ch) const { (void) ch; return ""; }
  virtual int channelLevel(int ch) const { (void) ch; return 0; }
  // Frekvence tónu kanálu v Hz (0 = kanál netónuje / šum) – pro zobrazení not.
  virtual double channelFrequency(int ch) const { (void) ch; return 0.0; }

  // Paměť čipu z datových bloků VGM (ROM/RAM vzorků). space = MemSpace.
  virtual void writeMemory(uint32_t space, uint32_t addr, const uint8_t * data, size_t size)
  {
    (void) space; (void) addr; (void) data; (void) size;
  }

protected:
  uint32_t m_clock = 0;
  uint32_t m_rate = 44100;
  int m_volL = 256;
  int m_volR = 256;
};

// Typ čipu pro tovární funkci createChip().
enum ChipType {
  CHIP_NONE = 0,
  CHIP_AY8910,     // AY-3-8910 / 8912 / 8913
  CHIP_YM2149,     // YM2149F (32krokové obálky, jiná tabulka hlasitosti)
  CHIP_SN76489,    // SN76489 / SN76496 / Sega PSG
  CHIP_SAA1099,    // Philips SAA1099 (SAM Coupé, Game Blaster)
  CHIP_POKEY,      // Atari POKEY (C012294)
  CHIP_NES_APU,    // Ricoh 2A03 APU (NES)
  CHIP_GB_DMG,     // Game Boy (DMG) APU
  CHIP_K051649,    // Konami SCC (MSX)
  CHIP_HUC6280,    // Hudson HuC6280 PSG (PC Engine)
  CHIP_SID6581,    // MOS 6581 SID (C64)
  CHIP_SID8580,    // MOS 8580 SID (C64C)
  // FM čipy Yamaha přes ymfm (ChipFm, ACR_FM)
  CHIP_YM2413,     // OPLL (MSX-MUSIC, SMS FM)
  CHIP_YM2612,     // OPN2 (Mega Drive)
  CHIP_YM3438,     // OPN2C (Mega Drive 2, bez zkreslení DAC)
  CHIP_YM2151,     // OPM (arkády, X68000)
  CHIP_YM2203,     // OPN (+ SSG = AY)
  CHIP_YM2608,     // OPNA (PC-98)
  CHIP_YM2610,     // OPNB (Neo Geo)
  CHIP_YM2610B,    // OPNB-B
  CHIP_YM3812,     // OPL2 (AdLib)
  CHIP_YM3526,     // OPL
  CHIP_Y8950,      // MSX-AUDIO
  CHIP_YMF262,     // OPL3 (Sound Blaster 16)
  // řečové syntezátory (SpeechChip; VGM je nemá)
  CHIP_TMS5220,    // TI TMS5220 (LPC, Atari, BBC Micro Speech)
  CHIP_TMS5220C,   // TMS5220C (řízení délky rámce)
  CHIP_TMS5200,    // TMS5200 / CD2501E (TI-99/4A Speech Synthesizer)
  CHIP_TMS5100,    // TMS5100 / TMC0281 (Speak & Spell 1978)
  CHIP_TMS5100A,   // TMS5100A / TMC0281D (pozdější Speak & Spell)
  CHIP_CD2801,     // CD2801 / TMC0280 (Speak & Math)
  CHIP_TMS5110A,   // TMS5110A
  CHIP_SP0256,     // GI SP0256-AL2 (Currah uSpeech, ChipSp0256)
  CHIP_VOTRAX,     // Votrax SC-01-A (ChipVotrax)
  CHIP_MEA8000,    // Philips MEA 8000 (ChipMea8000)
  CHIP_TYPE_COUNT
};

// Paměťové prostory pro writeMemory (shodné s ymfm::access_class).
enum MemSpace {
  MEM_DEFAULT = 0,   // NES DMC ($8000–$FFFF)
  MEM_ADPCM_A = 1,   // YM2610 ADPCM-A
  MEM_ADPCM_B = 2,   // YM2608/YM2610/Y8950 ADPCM-B (DELTA-T)
  MEM_PCM     = 3,
};

// Nový čip daného typu s taktem clock (0 = výchozí takt typu). nullptr =
// neznámý typ. Uvolnit přes delete.
SoundChip * createChip(ChipType type, uint32_t clock = 0);

// Výchozí takt typu (AY 1 773 400 = ZX Spectrum, SN 3 579 545 = NTSC).
uint32_t defaultClock(ChipType type);

}  // namespace sound
}  // namespace acr
