//
// demoscenecore.h
//
// ACRSynth: jádro enginu Demoscene bez Circle – syntezátory z demoscény (64k
// intra): WaveSabre (logicoma, MIT) Falcon (2op FM) a Slaughter (subtraktivní)
// s řetězcem efektů WaveSabre a Tunefish 4 (Brain Control, GPL-3, aditivní
// generátor přes IFFT, filtry, mod matrix, efekty).
//
// Varianta = syntezátor, preset = patch (WaveSabre: stopa testovacích projektů
// WaveSabre včetně efektů za syntezátorem; Tunefish: tovární patche).
//
// This file is part of ACRSynth (mt32-pi fork), GPLv3+.
//

#ifndef _demoscenecore_h
#define _demoscenecore_h

#include <cstddef>
#include <cstdint>

// Efekty WaveSabre v řetězci presetu (pořadí jako v tools/demoscene_presets.py)
enum class TDemosceneFxType
{
	Scissor,
	Leveller,
	Crusher,
	Echo,
	Smasher,
	Chamber,
	Twister,
	Cathedral,
};

struct TDemosceneFx
{
	TDemosceneFxType Type;
	const float* pParams;
	unsigned nParams;
};

// Patch WaveSabre: parametry syntezátoru (0..1, pořadí ParamIndices) a efekty
struct TDemoscenePatch
{
	const char* pName;
	const char* pSong;
	unsigned nTempo;
	const float* pParams;
	unsigned nParams;
	const TDemosceneFx* pFx;
	unsigned nFx;
};

class CDemosceneEngine;

class CDemosceneCore
{
public:
	enum TVariant : unsigned
	{
		Falcon,
		Slaughter,
		Tunefish,
		VariantCount
	};

	// Nativní CC knobů (význam podle varianty, viz README_DEMOSCENE.md)
	static constexpr unsigned FirstKnobCC = 102;
	static constexpr unsigned KnobCount = 8;
	// Táhlo „Vibrato / LFO rate“
	static constexpr unsigned RateCC = 76;
	// Táhlo „Glide“
	static constexpr unsigned GlideCC = 5;

	explicit CDemosceneCore(unsigned nSampleRate);
	~CDemosceneCore();

	bool IsReady() const { return m_pEngine != nullptr; }

	static const char* GetVariantName(unsigned nVariant);
	static unsigned GetPresetCount(unsigned nVariant);
	static const char* GetPresetName(unsigned nVariant, unsigned nPreset);
	// Název parametru knobu 0-7 dané varianty (pro dokumentaci a test)
	static const char* GetKnobName(unsigned nVariant, unsigned nKnob);

	// Výběr syntezátoru a patche: Prepare() staví nový stroj (alokace) mimo audio
	// zámek, Install() ho pak pod zámkem vymění
	CDemosceneEngine* Prepare(unsigned nVariant, unsigned nPreset) const;
	// Vymění stroj (rychlé, pod audio zámkem); vrací starý stroj ke smazání mimo zámek
	CDemosceneEngine* Install(CDemosceneEngine* pEngine);
	static void Free(CDemosceneEngine* pEngine);
	// Pohodlná varianta pro testy (bez zámků)
	bool Select(unsigned nVariant, unsigned nPreset);

	unsigned GetVariant() const;
	unsigned GetPreset() const;

	// MIDI kanál 1-16, 0 = všechny
	void SetChannel(unsigned nChannel) { m_nChannel = nChannel; }
	unsigned GetChannel() const { return m_nChannel; }

	// Note on/off, CC, pitch bend. Program change a bank select vyřizuje obal
	// (alokace): ShortMessage je vrací přes TRequest.
	struct TRequest
	{
		bool bSelect = false;
		unsigned nVariant = 0;
		unsigned nPreset = 0;
	};
	TRequest ShortMessage(uint32_t nMessage);

	void AllSoundOff();
	void ResetControllers();

	// Prokládaný stereo výstup (float, přepisuje buffer)
	void Render(float* pOut, size_t nFrames);

	unsigned GetActiveVoices() const;

	// Zisk presetu (vyrovnání hlasitosti, tabulka demoscenegain.inc z kalibrace
	// host testu); false = surová úroveň (jen pro kalibraci)
	static void EnablePresetGain(bool bEnable);
	static float GetPresetGain(unsigned nVariant, unsigned nPreset);
	static unsigned GetPresetGainCount(unsigned nVariant);

	// Strop hlasů (zátěž Pi); 0 = výchozí podle varianty
	void SetVoiceLimit(unsigned nVoices) { m_nVoiceLimit = nVoices; }
	unsigned GetVoiceLimit(unsigned nVariant) const;

private:
	void NoteOn(unsigned nNote, unsigned nVelocity);
	void NoteOff(unsigned nNote);
	void ApplyKnob(unsigned nKnob, unsigned nValue);
	void ApplyPitchBend();
	void ApplyModWheel();

	unsigned m_nSampleRate;
	unsigned m_nChannel;
	unsigned m_nVoiceLimit;
	CDemosceneEngine* m_pEngine;

	// Stav MIDI
	unsigned m_nBank;
	float m_nVolume;     // CC 7
	float m_nExpression; // CC 11
	float m_nModWheel;   // CC 1 (0..1)
	int m_nPitchBend;    // -8192..8191
	unsigned m_nBendRange;
	bool m_bSustain;
	bool m_Held[128];    // klávesa držená (sustain)
	bool m_Sustained[128];

	float m_nGainSmooth;
	bool m_bSnapGain;
};

#endif
