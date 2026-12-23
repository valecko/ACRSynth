//
// geonkickcore.h
//
// ACRSynth: jádro enginu Geonkick (bez Circle) – perkusní syntéza z DSP
// Geonkicku (Iurie Nistor, GPLv3+, src/synth/geonkick/dsp). Každý nástroj kitu
// (percussion) se jednou vyrenderuje do tabulky (jako v Geonkicku: 9 oscilátorů
// ve 3 vrstvách, obálky, filtry, distortion) a v audio vlákně se jen přehrává.
//
// Render kitu (RenderKit) je pomalý a alokuje paměť: volá se mimo audio vlákno
// a mimo zámek audia, hotová banka se pak vymění pod zámkem (InstallKit).
// Knoby mění jen přehrávání (ladění = rychlost, decay, tón, drive, úroveň,
// panoráma), tabulky se znovu nerenderují.
//
// This file is part of ACRSynth (mt32-pi fork), GPLv3+.
//

#ifndef _geonkickcore_h
#define _geonkickcore_h

#include <cstddef>
#include <cstdint>

// Popis nástroje Geonkicku (převedený z presetu nástrojem tools/geonkick_kits.py)
struct TGeonkickPoint
{
	float x, y;
	bool bControl;
};

struct TGeonkickEnv
{
	const TGeonkickPoint* pPoints;	// nullptr = výchozí obálka DSP (dva body)
	uint8_t nPoints;
};

struct TGeonkickDist
{
	bool bEnabled;
	uint8_t nType;			// enum gkick_distortion_type
	float nInLimiter, nOutLimiter, nDrive;
	TGeonkickEnv Drive, Volume;
};

struct TGeonkickOsc
{
	bool bEnabled, bFM;
	uint8_t nFunction;		// enum geonkick_osc_func_type
	float nFmK, nPhase;
	uint32_t nSeed;
	float nAmplitude, nFrequency, nPitchShift, nNoiseDensity;
	bool bFilter;
	uint8_t nFilterType;
	float nCutoff, nFactor;
	uint8_t nFreqApply, nCutoffApply;	// enum gkick_envelope_apply_type
	TGeonkickEnv Ampl, Freq, Pitch, Noise, Cutoff, Q;
	TGeonkickDist Dist;
	const int16_t* pSample;		// vzorek oscilátoru (funkce 7), s16 * nSampleScale
	uint32_t nSampleLength;
	float nSampleScale;
};

struct TGeonkickPercussion
{
	const char* pName;
	float nLength;			// s
	float nAmplitude;
	bool bLayer[3];
	float nLayerAmp[3];
	float nLimiter;			// výstupní zesílení nástroje (limiter Geonkicku)
	bool bFilter;
	uint8_t nFilterType;
	float nCutoff, nFactor;
	uint8_t nCutoffApply;
	TGeonkickEnv Ampl, Cutoff, Q;
	TGeonkickDist Dist;
	TGeonkickOsc Osc[9];
};

// Slot kitu = nástroj na notě (GM rozložení), skupina táhla, transpozice, dušení
struct TGeonkickSlot
{
	uint16_t nPercussion;
	uint8_t nNote;
	uint8_t nGroup;			// 0 kick, 1 snare, 2 clap/rim, 3 hi-hat, 4 toms, 5 cymbals, 6 perc, 7 other
	int8_t nPitch;			// půltóny (rychlost přehrávání)
	uint8_t nChoke;			// 0 = bez dušení, jinak skupina (1 = hi-hat)
	const char* pName;
};

struct TGeonkickKit
{
	const char* pName;
	const TGeonkickSlot* pSlots;
	uint8_t nSlots;
};

class CGeonkickRenderer;

class CGeonkickCore
{
public:
	static constexpr unsigned MaxSlots = 32;
	static constexpr unsigned MaxVoices = 32;
	static constexpr unsigned MaxVoicesPerSlot = 4;
	static constexpr unsigned NumGroups = 8;

	// Vyrenderované nástroje jednoho kitu
	struct TBank
	{
		unsigned nKit;
		unsigned nBuffers;
		float* pBuffer[MaxSlots];	// jedinečné nástroje kitu
		uint32_t nLength[MaxSlots];
		float* pSlotData[MaxSlots];	// slot -> tabulka
		uint32_t nSlotLength[MaxSlots];
		float nSlotLimiter[MaxSlots];
	};

	CGeonkickCore(unsigned nSampleRate);
	~CGeonkickCore();

	bool IsReady() const { return m_pRenderer != nullptr; }

	// Kity a nástroje (tabulky z presetů)
	static unsigned GetKitCount();
	static const char* GetKitName(unsigned nKit);
	static const TGeonkickKit& GetKit(unsigned nKit);
	static unsigned GetPercussionCount();
	static const TGeonkickPercussion& GetPercussion(unsigned nIndex);

	// Render jednoho nástroje do pOut (max. nMaxFrames), vrací počet vzorků.
	// Pomalé, mimo audio vlákno; jen jeden render najednou.
	size_t RenderPercussion(const TGeonkickPercussion& Perc, float* pOut, size_t nMaxFrames);

	// Render celého kitu do nové banky (nullptr = málo paměti) / výměna banky
	// pod zámkem audia (vrací starou banku k uvolnění mimo zámek). Banky vlastní
	// volající, jádro je neuvolňuje ani v destruktoru.
	TBank* RenderKit(unsigned nKit);
	TBank* InstallKit(TBank* pBank);
	static void FreeBank(TBank* pBank);

	unsigned GetKitIndex() const { return m_pBank ? m_pBank->nKit : 0; }
	bool HasKit() const { return m_pBank != nullptr; }
	unsigned GetSlotCount() const;
	const char* GetSlotName(unsigned nSlot) const;
	const TGeonkickSlot* GetSlot(unsigned nSlot) const;

	// Vybraný nástroj (preset) – na něj působí knoby CC 102-107
	unsigned GetSelectedSlot() const { return m_nSelected; }
	void SelectSlot(unsigned nSlot);

	// MIDI kanál bicích: 0 = všechny, 1-16
	void SetChannel(unsigned nChannel) { m_nChannel = nChannel; }
	unsigned GetChannel() const { return m_nChannel; }

	// Audio vlákno (pod zámkem): MIDI a přehrávání, výstup stereo prokládaně
	void ShortMessage(uint32_t nMessage);
	void Render(float* pOut, size_t nFrames);
	void AllSoundOff();
	void ResetControllers();
	unsigned GetActiveVoices() const;

private:
	struct TSlotParams
	{
		float nTune;		// půltóny
		float nDecay;		// 1 = celá délka, méně = rychlejší doznění
		float nTone;		// -1..1: < 0 dolní propust, > 0 horní propust
		float nDrive;		// 0..1
		float nLevel;
		float nPan;		// -1..1
	};

	struct TVoice
	{
		bool bActive;
		uint8_t nSlot;
		uint8_t nChoke;
		uint32_t nAge;
		const float* pData;
		uint32_t nLength;
		double nPos;
		float nRate;
		float nGain;		// velocity * limiter
		float nFade;		// dušení: 1 -> 0
		float nFadeStep;
		float nDecayEnv;
		float nLow, nBand;	// stav SVF tónu
	};

	void NoteOn(uint8_t nNote, uint8_t nVelocity);
	void ControlChange(uint8_t nCC, uint8_t nValue);
	void ResetSlotParams();
	static float GainFromCC(uint8_t nValue, uint8_t nUnity);

	unsigned m_nSampleRate;
	CGeonkickRenderer* m_pRenderer;
	TBank* m_pBank;
	unsigned m_nChannel;
	unsigned m_nSelected;
	uint32_t m_nAgeCounter;

	TSlotParams m_Params[MaxSlots];
	float m_nGroupGain[NumGroups];
	float m_nMasterGain;
	float m_nVolume;		// CC 7
	float m_nExpression;		// CC 11
	float m_nKitTune;		// půltóny (CC 108)
	TVoice m_Voices[MaxVoices];
};

#endif
