//
// vectorcore.h
//
// ACRSynth: jádro enginu Vector – vektorová syntéza ve stylu Sequential Prophet VS
// a Korg Wavestation (vlastní kód, bez ROM a bez převzatých knihoven).
//
// Hlas = 4 oscilátory A–D s jednocyklovými tabulkami vln (vlastní sada, generovaná
// aditivně při startu, mipmapy po oktávách = bez aliasingu), smíchané podle polohy
// X/Y v „diamantu“ VS (A vlevo, B nahoře, C vpravo, D dole). Poloha = obálka vektoru
// (body 0–4 v čase, smyčka) + joystick (knoby X/Y) + mod wheel (X), aftertouch (Y)
// a LFO (kruh). Oscilátor může místo vlny hrát řadu vln (wave sequence ve stylu
// Wavestation: kroky s vlnou, transpozicí, délkou a crossfade, smyčka).
// Dál 4pólová rezonanční dolní propust (ZDF ladder) s obálkou, VCA s ADSR,
// globální LFO a levný stereo chorus. Max. 8 hlasů.
//
// Bez Circle (host test tests/vector).
//
// This file is part of ACRSynth (mt32-pi fork), GPLv3+.
//

#ifndef _vectorcore_h
#define _vectorcore_h

#include <cstddef>
#include <cstdint>

struct TVectorVoice;

class CVectorCore
{
public:
	static constexpr unsigned MaxVoices = 8;
	static constexpr unsigned WaveCount = 32;
	static constexpr unsigned SequenceCount = 8;
	static constexpr unsigned MaxSteps = 8;

	// Režim = varianta enginu (sada presetů)
	enum class TMode
	{
		VS,           // vektorová syntéza Prophet VS
		WaveSequence, // řady vln ve stylu Wavestation
	};
	static constexpr unsigned ModeCount = 2;
	static const char* GetModeName(TMode Mode);

	// MIDI CC enginu (knoby a táhla přes CControllerMap, README_ACRSynth.md)
	static constexpr uint8_t CCVectorX = 16;     // joystick X (64 = střed)
	static constexpr uint8_t CCVectorY = 17;     // joystick Y (64 = střed)
	static constexpr uint8_t CCVectorRate = 18;  // rychlost obálky vektoru / řad vln (64 = jak v presetu)
	static constexpr uint8_t CCLFOVector = 19;   // hloubka LFO na vektor (kruh)
	static constexpr uint8_t CCResonance = 71;
	static constexpr uint8_t CCRelease = 72;
	static constexpr uint8_t CCAttack = 73;
	static constexpr uint8_t CCCutoff = 74;
	static constexpr uint8_t CCDecay = 75;
	static constexpr uint8_t CCLFORate = 76;
	static constexpr uint8_t CCVibrato = 77;
	static constexpr uint8_t CCFilterEnv = 79;
	static constexpr uint8_t CCChorus = 93;

	// Oscilátor: vlna (nWave) nebo řada vln (nSequence >= 0)
	struct TOscillator
	{
		uint8_t nWave;
		int8_t nSequence;
		int8_t nCoarse;   // půltóny
		int8_t nFine;     // centy
	};

	struct TVectorPoint
	{
		float nX, nY;     // -1..1 (A = X -1, C = X +1, B = Y +1, D = Y -1)
	};

	struct TEnvelope
	{
		float nAttack, nDecay, nSustain, nRelease; // s, s, 0..1, s
	};

	struct TPreset
	{
		const char* pName;
		TOscillator Osc[4];          // A, B, C, D
		TVectorPoint Points[5];      // obálka vektoru: body 0–4 (4 = po uvolnění)
		float Times[4];              // s: přechod do bodu 1, 2, 3, 4
		int8_t nLoopStart;           // smyčka bodů nLoopStart..3 při držení, -1 = bez smyčky
		bool bLoopBackForth;         // smyčka tam a zpět (jinak skok na začátek)
		float nCutoff;               // 0..1 (20 Hz .. 20 kHz exponenciálně)
		float nResonance;            // 0..1
		float nFilterEnv;            // oktávy obálky filtru (může být záporná)
		float nKeyTrack;             // 0..1 sledování klávesnice filtrem
		TEnvelope FilterEnv;
		TEnvelope AmpEnv;
		float nVelocity;             // 0..1 citlivost hlasitosti a filtru na velocity
		float nLFORate;              // Hz
		float nLFOVector;            // hloubka LFO na vektor (kruh), 0..1
		float nLFOPitch;             // vibrato v centech
		float nLFOCutoff;            // oktávy
		float nChorus;               // 0..1
	};

	struct TStep
	{
		uint8_t nWave;
		int8_t nSemitones;
		uint16_t nDuration;  // ms
		uint16_t nCrossfade; // ms (<= nDuration)
	};

	struct TSequence
	{
		const char* pName;
		uint8_t nSteps;
		uint8_t nLoopStart;
		TStep Steps[MaxSteps];
	};

	static const char* GetWaveName(unsigned nWave);
	static const TSequence Sequences[SequenceCount];
	static unsigned GetPresetCount(TMode Mode);
	static const TPreset& GetPreset(TMode Mode, unsigned nIndex);

	explicit CVectorCore(unsigned nSampleRate);
	~CVectorCore();

	// Vygeneruje tabulky vln, alokuje hlasy (false = nedostatek paměti)
	bool Initialize(unsigned nVoices);

	void SetMode(TMode Mode);    // načte preset 0 režimu
	TMode GetMode() const { return m_Mode; }
	void SetPreset(unsigned nIndex);
	unsigned GetPresetIndex() const { return m_nPreset; }
	void LoadPreset(const TPreset& Preset); // vlastní preset (host test)

	void SetPitchBendRange(unsigned nSemitones) { m_nPitchBendRange = nSemitones; }

	void ShortMessage(uint32_t nMessage);
	void AllNotesOff();

	// Prokládané stereo float, libovolný počet vzorků
	void Render(float* pOut, size_t nFrames);

	unsigned GetActiveVoices() const;
	// Poloha vektoru naposledy zahraného hlasu (pro LCD a test), -1..1
	void GetVectorPosition(float& nX, float& nY) const { nX = m_nLastX; nY = m_nLastY; }

private:
	static constexpr size_t BlockSize = 16;
	static constexpr unsigned TableBits = 10;
	static constexpr unsigned TableSize = 1u << TableBits;
	static constexpr unsigned MipLevels = 10;    // 512, 256, … 1 harmonická
	static constexpr unsigned ChorusSize = 2048; // vzorků zpožďovací linky chorusu

public:
	// Koeficienty obálky pro krok nStep vzorků (sdílené hlasy)
	struct TEnvCoefs
	{
		float nAttackInc, nDecayCoef, nSustain, nReleaseCoef;
		void Set(const TEnvelope& Env, unsigned nStep, float nRate);
	};

private:

	void GenerateWaves();
	const float* GetTable(unsigned nWave, float nIncrement) const;
	void RenderBlock(float* pOut, size_t nFrames);
	void RenderVoice(TVectorVoice& Voice, float* pMono, size_t nFrames, float nLFO, float nLFOCos);
	void UpdateVector(TVectorVoice& Voice, float nSeconds);
	void UpdateSequences(TVectorVoice& Voice, unsigned nSamples);
	void StartVoice(TVectorVoice& Voice, uint8_t nNote, uint8_t nVelocity);
	void ReleaseVoice(TVectorVoice& Voice);
	void NoteOn(uint8_t nNote, uint8_t nVelocity);
	void NoteOff(uint8_t nNote);
	void ControlChange(uint8_t nCC, uint8_t nValue);
	void ResetControllers();

	unsigned m_nSampleRate;
	float m_nInvRate;
	float* m_pTables;            // [WaveCount][MipLevels][TableSize + 1]
	TVectorVoice* m_pVoices;
	unsigned m_nVoices;
	float* m_pChorus;            // zpožďovací linka chorusu (mono)
	unsigned m_nChorusPos;
	float m_nChorusPhase;

	TMode m_Mode;
	unsigned m_nPreset;
	TPreset m_Params;            // aktuální parametry (preset + knoby)
	TEnvCoefs m_AmpCoefs;        // VCA po vzorcích
	TEnvCoefs m_FilterCoefs;     // filtr po blocích BlockSize

	// Řízení (knoby, kolečka)
	float m_nJoyX, m_nJoyY;      // joystick -1..1
	float m_nModWheel;           // 0..1 -> X
	float m_nAftertouch;         // 0..1 -> Y
	float m_nRateScale;          // násobek rychlosti obálky vektoru a řad vln
	float m_nPitchBend;          // půltóny
	unsigned m_nPitchBendRange;
	float m_nVolume;             // CC 7 × CC 11
	uint8_t m_nCC7, m_nCC11;
	bool m_bSustain;
	float m_nLFOPhase;           // 0..1
	unsigned m_nAge;
	float m_nLastX, m_nLastY;
};

#endif
