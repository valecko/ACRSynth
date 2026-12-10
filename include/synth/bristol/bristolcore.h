//
// bristolcore.h
//
// ACRSynth: engine Bristol – jádro nezávislé na Circle (host test tests/bristol).
// Emulace klasických analogových syntezátorů z projektu Bristol (Nick Copeland,
// GPLv3+): převzatý engine (operátory a algoritmy nástrojů) a originální GUI
// soubory brighton bez oken, které převádějí panel a paměti na parametry enginu
// (src/synth/bristol/bristolhost.c, bristolgui.c).
//
// Varianta = emulovaný nástroj, preset = paměť z distribuce Bristolu.
// Engine má globální stav: smí existovat jen jedna instance.
//
// This file is part of ACRSynth (mt32-pi fork), GPLv3+.
//

#ifndef _bristolcore_h
#define _bristolcore_h

#include <cstddef>
#include <cstdint>

class CBristolCore
{
public:
	// Bristol zpracovává bloky po 64 vzorcích (násobek 8 kvůli rozvinutým smyčkám)
	static constexpr unsigned BlockFrames = 64;
	static constexpr unsigned MaxVoices = 16;
	static constexpr unsigned VariantCount = 6;

	CBristolCore(unsigned nSampleRate);
	~CBristolCore();

	// nPolyVoices: hlasy polyfonních variant (Prophet-5, OB-X, Juno-60), mono 1
	bool Initialize(unsigned nPolyVoices);

	void SetPitchBendRange(unsigned nSemitones);
	// Analogový drift oscilátorů Bristolu (-detune): nota náhodně ±nDetune/16383,
	// Bristol 100 (±10,5 centu), 0 = přesné ladění
	static constexpr unsigned DefaultDetune = 25;
	void SetDetune(unsigned nDetune);

	// MIDI zpráva bez kanálu (kanál filtruje wrapper)
	void ShortMessage(uint32_t nMessage);
	void AllNotesOff();

	// Prokládané stereo, rozsah ±1 (bez limiteru)
	void Render(float* pOutBuffer, size_t nFrames);

	unsigned GetVariantCount() const { return VariantCount; }
	unsigned GetVariant() const { return m_nVariant; }
	static const char* GetVariantName(unsigned nVariant);
	bool SetVariant(unsigned nVariant);

	unsigned GetPresetCount() const;
	unsigned GetPresetIndex() const { return m_nPreset[m_nVariant]; }
	void GetPresetName(char* pBuffer, size_t nSize) const;
	bool SetPreset(unsigned nPreset);

	unsigned GetVoices(unsigned nVariant) const;
	unsigned GetActiveVoices() const;
	// Bajty alokované enginem Bristol (po Initialize se nesmí měnit)
	unsigned long GetAllocatedBytes() const;

private:
	void ApplyKnob(unsigned nTarget, uint8_t nValue);

	unsigned m_nSampleRate;
	bool m_bInitialized;
	unsigned m_nVariant;
	unsigned m_nPreset[VariantCount];
	unsigned m_nPitchBendRange;
	unsigned m_nDetune;

	// Výstup: hlasitost (CC 7) × expression (CC 11), s rampou po blocích
	float m_nVolume;
	float m_nExpression;
	float m_nGain;

	float m_Block[BlockFrames * 2];
	unsigned m_nBlockPos;
};

#endif
