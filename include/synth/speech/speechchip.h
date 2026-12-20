//
// speechchip.h
//
// ACRSynth: engine Speech – společný základ řečových čipů (SP0256, Votrax,
// TMS5220 / 5100, MEA 8000).
//
// Převzato z ACRComp (src/sound/SpeechChip.h a SoundChip.h) a zjednodušeno:
// čip jen počítá vlastní vzorky (nextSample() na frekvenci nativeRate());
// převzorkování na frekvenci výstupu a hlasitost dělá CSpeechCore. Zbytek
// rozhraní SoundChip (setRate, writeMemory, channelLevel…) zůstává, aby se
// porty čipů daly porovnávat s ACRComp s co nejmenšími změnami.
//
// Změna proti ACRComp (zpěv): setPitch() přepíše periodu buzení z dat čipu
// (výška tónu jde nezávisle na formantech), viz jednotlivé čipy.
//
// This file is part of ACRSynth (mt32-pi fork), GPLv3+.
//

#ifndef _speechchip_h
#define _speechchip_h

#include <cstddef>
#include <cstdint>

namespace acr {
namespace sound {

class SpeechChip {
public:
  virtual ~SpeechChip() {}

  virtual const char * name() const = 0;
  virtual const char * shortName() const = 0;

  virtual void reset() = 0;
  virtual void setClock(uint32_t hz) = 0;
  uint32_t clock() const { return m_clock; }
  virtual void write(uint32_t reg, uint8_t value) = 0;
  virtual uint8_t read(uint32_t reg) { (void) reg; return 0xFF; }
  virtual void writeMemory(uint32_t space, uint32_t addr, const uint8_t * data, size_t size)
  {
    (void) space; (void) addr; (void) data; (void) size;
  }

  virtual int channelLevel(int ch) const { (void) ch; return 0; }
  virtual double channelFrequency(int ch) const { (void) ch; return 0.0; }

  // Frekvence vlastních vzorků čipu (podle taktu).
  virtual uint32_t nativeRate() const = 0;
  // Jeden vzorek čipu (-32768..32767).
  virtual int16_t nextSample() = 0;
  // Mluví (nebo ještě čekají data k přehrání).
  virtual bool busy() const = 0;
  // Okamžitě umlčet a zahodit data.
  virtual void stopSpeech() = 0;

  // ACRSynth: výška hlasu v Hz (při jmenovitém taktu); 0 = podle dat čipu.
  // Čip zaokrouhlí periodu buzení na celé vzorky (a omezí ji na svůj
  // rozsah) a vrátí skutečnou výšku – zbytek doladí CSpeechCore
  // převzorkováním.
  virtual float setPitch(float hz) { (void) hz; return 0.0f; }

  // count vzorků čipu bez převzorkování.
  void renderNative(int16_t * out, int count)
  {
    for (int i = 0; i < count; ++i)
      out[i] = nextSample();
  }

protected:
  // V ACRComp převzorkování – tady ho dělá CSpeechCore.
  void setRate(uint32_t rate) { m_rate = rate; }
  void resetResampler() {}

  uint32_t m_clock = 0;
  uint32_t m_rate = 48000;
};

}  // namespace sound
}  // namespace acr

#endif
