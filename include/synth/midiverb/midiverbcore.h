//
// midiverbcore.h
//
// ACRSynth: engine MIDIverb – vestavěný zdroj zvuku (jednoduchý polyfonní
// syntezátor hraný z MIDI not) prohnaný efektovou jednotkou Alesis MIDIverb
// (CMidiverbFx: DSP a analogová cesta z MAME).
//
//   - MIDIverb je efekt, ne syntezátor; enginy v ACRSynth neběží souběžně, a
//     proto má engine vlastní „suchý“ zdroj. Zdroje (CC 102):
//       0 Pluck  drnknutí (Karplus-Strong)
//       1 Pad    dvě rozladěné pily s pomalým náběhem
//       2 Bell   dvouoperátorové FM s dozníváním
//       3 Perc   šumový úder přes pásmovou propust na výšce noty
//   - Preset = program MIDIverbu 1–63 (Program Change 0–62 na kterémkoli kanálu,
//     vyšší čísla se ignorují; tichý program 64 „defeat“ se nevolí).
//     Při přepnutí programu se jako v originále na chvíli spustí tichý program
//     (DefeatSamples), aby nepraskaly zbytky staré zpožďovací linky.
//   - CC (na kterémkoli kanálu):
//       91  mix dry/wet (potenciometr MIX, 0 = jen suchý, 127 = jen efekt)
//       102 zdroj (0–31 Pluck, 32–63 Pad, 64–95 Bell, 96–127 Perc)
//       103 délka tónu (doznění / uvolnění)
//       104 barva (jas zdroje)
//       105 vstupní úroveň do MIDIverbu (0–127 = 0–2x, 64 = 1x)
//       106 program 1–63 knobem (hodnota * 63 / 128)
//       7 hlasitost, 11 expression, 64 sustain, 120 / 123 vypnutí not
//
// This file is part of ACRSynth (mt32-pi fork), GPLv3+.
//

#ifndef _midiverbcore_h
#define _midiverbcore_h

#include <cstddef>
#include <cstdint>

#include "synth/midiverb/midiverbdsp.h"

class CMidiverbCore
{
public:
	enum TSource
	{
		SourcePluck,
		SourcePad,
		SourceBell,
		SourcePerc,
		NumSources
	};

	static constexpr unsigned NumVoices = 8;
	static constexpr unsigned NumPrograms = 63;  // programy 1–63 (index 0–62)
	static constexpr unsigned DefeatProgram = 63;

	explicit CMidiverbCore(unsigned nSampleRate);

	CMidiverbFx& GetFx() { return m_Fx; }

	// Mikrokód (16 KB) zvolené sady ROM; nullptr = efekt mlčí
	void SetMicrocode(const uint8_t* pMicrocode);

	void ShortMessage(uint32_t nMessage);
	void AllSoundOff();
	// Výchozí stav potenciometrů a ovladačů (GM / GS reset)
	void ResetControllers();

	// Stereo prokládaný výstup (suchý zdroj + efekt)
	void Render(float* pOut, size_t nFrames);

	void SetProgram(unsigned nProgram);  // 0–62 = programy 1–63
	unsigned GetProgram() const { return m_nProgram; }
	void SetSource(unsigned nSource);
	unsigned GetSource() const { return m_nSource; }
	void SetMix(float nWet);
	float GetMix() const { return m_Fx.GetMix(); }
	void SetInputLevel(float nLevel);
	float GetInputLevel() const { return m_nInputLevel; }

	unsigned GetActiveVoices() const;
	static const char* GetSourceName(unsigned nSource);

private:
	struct TVoice
	{
		bool bActive;
		bool bReleased;  // note off přišlo
		bool bSustained; // drží pedál
		uint8_t nNote;
		uint32_t nAge;
		float nVelocity;
		float nFreq;
		// obálka
		float nEnv;
		int nStage;      // 0 náběh, 1 pokles / doznění, 2 uvolnění
		// oscilátory a filtry
		float nPhase1, nPhase2;
		float nFilter;
		float nBp1, nBp2;
		float nModIndex;
		// Karplus-Strong
		unsigned nDelayLength;
		unsigned nDelayPos;
		float nLast;
	};

	void NoteOn(uint8_t nNote, uint8_t nVelocity);
	void NoteOff(uint8_t nNote);
	void ControlChange(uint8_t nCC, uint8_t nValue);
	void StartVoice(TVoice& Voice, uint8_t nNote, uint8_t nVelocity);
	float RenderVoice(TVoice& Voice, unsigned nIndex);
	float Noise();

	static constexpr unsigned MaxDelay = 2048;  // Karplus-Strong do ~24 Hz při 48 kHz

	unsigned m_nSampleRate;
	float m_nInvRate;
	CMidiverbFx m_Fx;

	unsigned m_nProgram;
	unsigned m_nSource;
	float m_nInputLevel;
	float m_nLength;      // CC 103, 0–1
	float m_nTone;        // CC 104, 0–1
	float m_nVolume;      // CC 7
	float m_nExpression;  // CC 11
	bool m_bSustain;

	unsigned m_nDefeatSamples;  // zbývající snímky tichého programu po přepnutí
	uint32_t m_nAgeCounter;
	uint32_t m_nNoise;

	TVoice m_Voices[NumVoices];
	float m_Delay[NumVoices][MaxDelay];
};

#endif
