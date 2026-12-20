//
// solinacore.h
//
// ACRSynth: ARP / Eminent Solina String Ensemble engine. DSP from PicoFaceSM
// (PicoVintageSynthCollection, Michi71, GPL-3.0-or-later), whose filter and
// ensemble models are adapted from string-machine (Jean Pierre Cimalando,
// BSL-1.0). Jádro bez závislosti na Circle (host test tests/solina).
//
// This file is part of ACRSynth (mt32-pi fork), GPLv3+.
//

#ifndef _solinacore_h
#define _solinacore_h

#include <cstddef>
#include <cstdint>

class Solina;

class CSolinaCore
{
public:
	// Varianta = charakter ensemble (kalibrace), preset = registrace + obálka
	static constexpr unsigned Variants = 4;
	static constexpr unsigned Presets = 10;
	// Blok DSP PicoFaceSM (SAMPLES_PER_BUFFER při překladu) a nejvyšší
	// vzorkovací kmitočet (zpožďovací linky ensemble jsou na 48 kHz)
	static constexpr unsigned MaxSampleRate = 48000;

	CSolinaCore(unsigned nSampleRate);
	~CSolinaCore();

	// false = nedostatek paměti
	bool IsValid() const { return m_pSolina != nullptr; }

	void SetVariant(unsigned nVariant);
	unsigned GetVariant() const { return m_nVariant; }
	static const char* GetVariantName(unsigned nVariant);

	void SetPreset(unsigned nPreset);
	unsigned GetPreset() const { return m_nPreset; }
	static const char* GetPresetName(unsigned nPreset);

	// MIDI zpráva kanálu (status v nejnižším bajtu, jako mt32-pi)
	void ShortMessage(uint32_t nMessage);
	void AllSoundOff();

	// Prokládané stereo float, nFrames rámců
	void Render(float* pOutBuffer, size_t nFrames);

	// Počet kláves, které ještě znějí (držené nebo doznívající)
	unsigned GetActiveKeys() const;

private:
	void ControlChange(uint8_t nCC, uint8_t nValue);
	void ApplyVariant();
	void ApplyTone();

	Solina* m_pSolina;
	unsigned m_nVariant;
	unsigned m_nPreset;
	float m_nExpression;
	float m_nToneOffset; // posun knobu Tone (CC 74) v jednotkách parametru

	static constexpr size_t ChunkFrames = 64;
	float m_Left[ChunkFrames];
	float m_Right[ChunkFrames];
};

#endif
