//
// faustcore.h
//
// ACRSynth: jádro enginu Faust – správa hlasů, MIDI a presetů nad nástroji
// generovanými kompilátorem Faust (src/synth/faust/gen, tests/faust/generate.sh).
// Bez Circle (host test tests/faust/faust_test.cpp).
//
// - varianta = nástroj (Strings, Flute, Clarinet, Brass, Bells, Music box & mallets,
//   Guitar & harp), preset = sada parametrů modelu s názvem
// - preset s polyfonií 1 hraje mono/legato (smyčce, dechy), jinak až MaxVoices hlasů
// - obecné parametry 0..1 (EParam) nastavují CC kontroleru, každý model je vykládá
//   po svém (src/synth/faust/dsp/common.lib)
//
// This file is part of ACRSynth (mt32-pi fork), GPLv3+.
//

#ifndef _faustcore_h
#define _faustcore_h

#include <cstddef>
#include <cstdint>

class CFaustDsp;

class CFaustCore
{
public:
	static constexpr unsigned MaxVoices = 8;
	static constexpr unsigned MaxExtras = 12;
	static constexpr unsigned ChunkFrames = 128;

	// Generované modely (pořadí = tabulka továren v faustcore.cpp)
	enum class TModel : uint8_t
	{
		Strings,
		Flute,
		Clarinet,
		Brass,
		Bells,
		Modal,
		Guitar,
		NylonGuitar,
		Harp,
		Count
	};

	// Obecné parametry modelu (názvy prvků UI v .dsp)
	enum EParam : unsigned
	{
		Pressure,
		Position,
		Bright,
		Character,
		Attack,
		Release,
		Decay,
		VibDepth,
		VibRate,
		ParamCount
	};

	// Další pevné parametry modelu z presetu (např. poměry módů r2..r6)
	struct TExtra
	{
		const char* pLabel;
		float nValue;
	};

	struct TPreset
	{
		const char* pName;
		TModel Model;
		uint8_t nPolyphony;	  // 1 = mono/legato
		float nTranspose;	  // půltóny (i neceločíselné)
		float nVelocityMin;	  // gain při velocity 1 (velocity 127 = 1)
		float nLevel;		  // výstupní úroveň
		float nReverb;		  // podíl dozvuku 0..1
		float nReverbSize;	  // délka dozvuku 0..1
		float Params[ParamCount];
		TExtra Extras[MaxExtras]; // ukončeno pLabel == nullptr
	};

	struct TVariant
	{
		const char* pName;
		const char* pKey; // hodnota [faust] instrument
		const TPreset* pPresets;
		unsigned nPresets;
	};

	CFaustCore(unsigned nSampleRate);
	~CFaustCore();

	// Vytvoří nVoices instancí každého modelu a dozvuk; false = nedostatek paměti
	bool Initialize(unsigned nVoices);

	static unsigned GetVariantCount();
	static const TVariant& GetVariant(unsigned nIndex);
	static const char* GetParamName(EParam Param);

	unsigned GetVariantIndex() const { return m_nVariant; }
	unsigned GetPresetIndex() const { return m_nPreset; }
	const TPreset& GetPreset() const;
	void SetVariant(unsigned nIndex); // první preset varianty
	void SetPreset(unsigned nIndex);
	// Testy: libovolný preset (data musí žít po celou dobu použití)
	void SetCustomPreset(const TPreset& Preset);

	void SetPitchBendRange(unsigned nSemitones) { m_nBendRange = static_cast<float>(nSemitones); }

	// MIDI zpráva (status | data1 << 8 | data2 << 16), bez filtrování kanálu
	void ShortMessage(uint32_t nMessage);
	void AllNotesOff(); // okamžité ticho

	// Prokládané stereo, nFrames libovolné
	void Render(float* pOutBuffer, size_t nFrames);

	unsigned GetActiveVoices() const;
	float GetParam(EParam Param) const { return m_Params[Param]; }

private:
	struct TZones
	{
		float* pFreq;
		float* pGate;
		float* pGain;
		float* pParams[ParamCount];
		float* pExtras[MaxExtras];
	};

	struct TVoice
	{
		CFaustDsp* pDsp[static_cast<unsigned>(TModel::Count)];
		TZones Zones[static_cast<unsigned>(TModel::Count)];
		int nNote;		 // -1 = volný
		float nGain;
		bool bKeyDown;
		bool bSustained;	 // klávesa uvolněna, drží pedál
		bool bGate;		 // hodnota gate v modelu
		bool bRetrigger;	 // před dalším blokem jeden vzorek gate = 0
		unsigned nAge;
		unsigned nSilentFrames;
		float nPan;
	};

	void ApplyPreset();
	void NoteOn(uint8_t nNote, uint8_t nVelocity);
	void NoteOff(uint8_t nNote);
	void ControlChange(uint8_t nController, uint8_t nValue);
	void SetSustain(bool bOn);
	void ReleaseVoice(TVoice& Voice);
	void StartVoice(TVoice& Voice, int nNote, uint8_t nVelocity, bool bLegato);
	void WriteZones(TVoice& Voice, bool bGate);
	float NoteFreq(int nNote) const;
	void RenderChunk(float* pOut, unsigned nFrames);

	unsigned m_nSampleRate;
	unsigned m_nVoices;
	TVoice m_Voices[MaxVoices];
	CFaustDsp* m_pReverb;
	float* m_pReverbSize;
	float* m_pReverbDamp;
	unsigned m_nReverbTail;	 // vzorky od posledního aktivního hlasu
	bool m_bReverbClear;

	unsigned m_nVariant;
	unsigned m_nPreset;
	const TPreset* m_pPreset;

	float m_Params[ParamCount];
	float m_nBend;		 // půltóny
	float m_nBendRange;
	float m_nAftertouch; // 0..1
	float m_nVolume;	 // CC 7
	float m_nExpression; // CC 11
	float m_nReverbSend; // CC 91 / preset
	bool m_bSustain;
	unsigned m_nAgeCounter;

	// Mono/legato: zásobník držených not
	static constexpr unsigned MaxHeld = 16;
	uint8_t m_HeldNotes[MaxHeld];
	uint8_t m_HeldVelocity[MaxHeld];
	unsigned m_nHeld;

	float m_VoiceBuffer[ChunkFrames];
	float m_MixBuffer[ChunkFrames];
	float m_DryBuffer[ChunkFrames * 2];
	float m_ReverbOut[2][ChunkFrames];
};

#endif
