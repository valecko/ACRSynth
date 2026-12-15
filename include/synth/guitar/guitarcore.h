//
// guitarcore.h
//
// ACRSynth: physical model of acoustic and electric guitars - own DSP:
// six strings as single-delay-loop waveguides (extended Karplus-Strong: loss
// filter + allpass fine tuning, after J. O. Smith, "Physical Audio Signal
// Processing"), pluck excitation with velocity and pluck position (comb),
// guitar body as a bank of resonators, magnetic pickups at their position on
// the string (comb) with the coil / cable resonance, piezo, optional amp
// (asymmetric saturation, tonestack, cabinet filters) and reverb.
// Guitars, bodies, pickups and amps are data tables (guitarmodels.cpp).
// Portable C++ without Circle (host test tests/guitar).
//
// This file is part of ACRSynth (mt32-pi fork), GPLv3+.
//

#ifndef _guitarcore_h
#define _guitarcore_h

#include <cstdint>

namespace Guitar
{
	constexpr unsigned MaxStrings = 6;
	constexpr unsigned MaxCourse = 2;       // 12strunná kytara: dvě struny v chóru
	constexpr unsigned MaxBodyModes = 16;
	constexpr unsigned MaxMounts = 3;       // snímače na kytaře
	constexpr unsigned MaxSelector = 5;     // polohy přepínače snímačů
	constexpr unsigned MaxTaps = MaxMounts * 2; // humbucker = dvě cívky
	constexpr unsigned MaxPending = 12;     // noty čekající na strum

	// Typ nástroje = varianta enginu
	enum class TType : uint8_t
	{
		Acoustic,
		Archtop,
		Electric,
		Bass,
	};
	constexpr unsigned Types = 4;

	// Rezonance těla: frekvence, činitel jakosti, zisk na rezonanci (dB)
	struct TBodyMode
	{
		float nFreq;
		float nQ;
		float nGainDb;
	};

	struct TBody
	{
		const char* pName;
		const TBodyMode* pModes;
		unsigned nModes;
		float nDirect;   // přímá (nerezonanční) složka vyzařování
		float nLowCut;   // Hz, horní propust přímé složky
		float nHighCut;  // Hz, dolní propust přímé složky
	};

	// Magnetický snímač: rezonance cívky s kapacitou kabelu (dolní propust 2. řádu),
	// vzdálenost dvou cívek (humbucker) jako zlomek menzury, úroveň
	struct TPickupModel
	{
		const char* pName;
		const char* pShort;
		float nResFreq;
		float nResQ;
		float nCoilSpan;
		float nLevel;
	};

	// Snímač na kytaře: model a poloha od kobylky (zlomek menzury)
	struct TMount
	{
		uint8_t nModel;
		float nPosition;
	};

	// Poloha přepínače: maska magnetických snímačů, váha mikrofonu (tělo) a piezo
	struct TSelectorPos
	{
		const char* pName;
		uint8_t nMask;
		float nMic;
		float nPiezo;
	};

	struct TPickupSet
	{
		const char* pName;
		TMount Mounts[MaxMounts];
		unsigned nMounts;
		TSelectorPos Selector[MaxSelector];
		unsigned nSelector;
	};

	// Sada strun: ladění prázdných strun (MIDI), chór (12strunná), doznívání
	struct TStringSet
	{
		const char* pName;
		uint8_t Open[MaxStrings];
		unsigned nStrings;
		uint8_t nFrets;
		int8_t CourseOffset[MaxStrings]; // půltóny druhé struny chóru, CourseNone = bez
		float nCourseDetune;             // centy rozladění druhé struny
		float nCourseLevel;
		float nT60Low;                   // s, doznění nejhlubší prázdné struny
		float nT60High;                  // s, doznění nejvyšší prázdné struny
		float nLoss;                     // 0-0,9: ztrátový filtr smyčky (víc = tmavší)
	};
	constexpr int8_t CourseNone = 127;

	// Zesilovač: předzesílení (dB při drive 0 a 1), asymetrie, tónový korektor,
	// filtry reprobedny (0 Hz = bez reprobedny)
	struct TAmp
	{
		const char* pName;
		float nPreGainMin, nPreGainMax;
		float nBias;
		float nBass, nMid, nMidFreq, nTreble;
		float nCabHighPass, nCabResFreq, nCabResGain, nCabPresFreq, nCabPresGain, nCabLowPass;
		float nLevel;
	};
	constexpr uint8_t NoAmp = 0xFF;

	enum class TPluck : uint8_t
	{
		Finger,
		Pick,
	};

	// Kytara = preset
	struct TGuitar
	{
		const char* pName;
		TType Type;
		uint8_t nBody;
		uint8_t nStrings;
		uint8_t nPickups;
		uint8_t nSelector;  // výchozí poloha přepínače
		uint8_t nAmp;       // NoAmp = bez zesilovače
		TPluck Pluck;
		float nPluckPos;    // místo úderu od kobylky (zlomek menzury)
		float nBright;      // Hz, jas budiče při plné síle úderu
		float nBodyMix;     // 0-1
		float nTone;        // 0-1
		float nDrive;       // 0-1
		float nLevel;
	};

	// Tabulky (guitarmodels.cpp)
	extern const TBody Bodies[];
	extern const unsigned BodyCount;
	extern const TPickupModel PickupModels[];
	extern const unsigned PickupModelCount;
	extern const TPickupSet PickupSets[];
	extern const unsigned PickupSetCount;
	extern const TStringSet StringSets[];
	extern const unsigned StringSetCount;
	extern const TAmp Amps[];
	extern const unsigned AmpCount;
	extern const TGuitar Guitars[];
	extern const unsigned GuitarCount;

	const char* TypeName(TType Type);

	// Biquad (transponovaná přímá forma II)
	struct TBiquad
	{
		float b0 = 1.0f, b1 = 0.0f, b2 = 0.0f, a1 = 0.0f, a2 = 0.0f;
		float z1 = 0.0f, z2 = 0.0f;

		float Process(float x)
		{
			const float y = b0 * x + z1;
			z1 = b1 * x - a1 * y + z2;
			z2 = b2 * x - a2 * y;
			return y;
		}
		void Reset() { z1 = z2 = 0.0f; }

		// Návrhy podle RBJ Audio EQ Cookbook
		void SetLowPass(float nFreq, float nQ, float nRate);
		void SetHighPass(float nFreq, float nQ, float nRate);
		void SetBandPass(float nFreq, float nQ, float nRate); // špička 0 dB
		void SetPeak(float nFreq, float nQ, float nGainDb, float nRate);
		void SetLowShelf(float nFreq, float nGainDb, float nRate);
		void SetHighShelf(float nFreq, float nGainDb, float nRate);

		// Modul přenosu na frekvenci (analytická kontrola v testu)
		float Magnitude(float nFreq, float nRate) const;
	};
}

class CGuitarCore
{
public:
	CGuitarCore(unsigned nSampleRate);
	~CGuitarCore();

	bool IsValid() const { return m_pBuffer != nullptr; }

	void ShortMessage(uint32_t nMessage);
	void AllSoundOff();
	void Render(float* pOut, unsigned nFrames); // prokládané stereo
	bool IsSounding() const;

	// Typ (varianta) a kytara (preset v rámci typu)
	void SetType(unsigned nType);
	unsigned GetType() const { return m_nType; }
	unsigned GetPresetCount() const { return m_nTypePresets[m_nType]; }
	void SetPreset(unsigned nIndex);
	unsigned GetPreset() const { return m_nPreset; }
	const char* GetPresetName(unsigned nIndex) const;
	const Guitar::TGuitar& GetGuitar() const { return Guitar::Guitars[m_nGuitar]; }

	void SetPitchBendRange(int nSemitones) { m_nBendRange = static_cast<float>(nSemitones); }
	void SetStrumMs(float nMs);
	void SetAmpEnabled(bool bEnabled)
	{
		m_bAmpEnabled = bEnabled;
		m_bAmp = m_bAmpEnabled && m_nAmpMix > 0.0f;
	}
	void Controller(uint8_t nCC, uint8_t nValue);

	// Úder na zvolenou strunu bez přidělování (host test ladění strun)
	void PluckString(unsigned nString, int nNote, uint8_t nVelocity);

	// Stav pro displej a testy
	unsigned GetActiveStrings() const;
	void GetPickupLabel(char* pBuffer, unsigned nSize) const;
	const char* GetBodyName() const { return Guitar::Bodies[m_nBody].pName; }
	int GetStringNote(unsigned nString) const { return m_Strings[nString].nNote; }
	uint32_t GetPluckCount(unsigned nString) const { return m_Strings[nString].nPluckCount; }
	float GetStringFreq(unsigned nString) const; // znějící frekvence (Hz), 0 = bez noty
	float GetStrumMs() const { return m_nStrumMs; }

private:
	// Jedna struna smyčky (u 12strunné dvě na chór)
	struct TLoop
	{
		float* pBuf;
		unsigned nWrite;
		unsigned nDelay;    // celočíselná část zpoždění
		float nPeriod;      // celková perioda ve vzorcích (odbočky snímačů)
		float nLossA;       // ztrátový filtr y = (1 - a) x + a y1
		float nGain;
		float nAllpass;     // koeficient allpassu jemného ladění
		float nLp, nApX, nApY;
		unsigned TapDelay[Guitar::MaxTaps];
		float TapWeight[Guitar::MaxTaps];
		unsigned nTaps;
		float nTapSum;      // součet vah odboček (přímá složka hřebenu)
		float nRatio;       // poměr frekvence (chór), 1 = hlavní struna
		float nLevel;
	};

	// Budič: impuls (půlsinus + šum trsátka) přes dolní propust 2. řádu a hřeben
	// místa úderu x[n] - x[n - M]; zpožděná kopie se počítá druhým generátorem
	struct TExciter
	{
		int nPos;
		int nPulseLen;
		int nNoiseLen;
		int nComb;
		int nEnd;
		float nAmp;
		float nNoise;
		float nCoef;
		float S[2][2];
		uint32_t Rng[2];
	};

	enum class TState : uint8_t
	{
		Idle,
		Ringing,
		Released,
	};

	struct TString
	{
		TLoop Loops[Guitar::MaxCourse];
		unsigned nLoops;
		TExciter Exc;
		bool bExciting;
		TState State;
		int nNote;         // znějící nota (-1 = žádná)
		int nKeyNote;      // klávesa, která strunu drží (note off)
		bool bKeyDown;
		bool bSustained;
		uint32_t nAge;     // pořadí note on (krádež nejstarší)
		int nPendingNote;  // nota čekající na úder (-1 = žádná)
		uint8_t nPendingVel;
		uint8_t nVel;      // síla posledního úderu (přesun noty na jinou strunu)
		uint32_t nPluckTime;
		uint32_t nPluckCount; // počet úderů (test strumu)
		int nPendingIn;    // vzorky do úderu
		int nMuteLeft;     // vzorky tlumení před novou notou
		float nEnv;        // obálka špiček (detekce ticha)
		bool bRetune;
	};

	void ApplyGuitar();
	void SetupStrings();
	void SetupPickups();
	void SetupBody();
	void SetupTone();
	void SetupAmp();
	void UpdateLoop(TString& String, TLoop& Loop, float nFreq);
	float StringFreq(const TString& String, int nNote) const;
	float StringT60(const TString& String) const;

	void NoteOn(uint8_t nNote, uint8_t nVelocity);
	void NoteOff(uint8_t nNote);
	void FlushChord();
	int AssignString(int& nNote);
	void SchedulePluck(unsigned nString, int nNote, uint8_t nVelocity, int nDelay);
	void StartPluck(unsigned nString);
	void ReleaseString(unsigned nString);

	void RenderBlock(float* pOut, unsigned nFrames);
	float AmpProcess(float x);

	unsigned m_nSampleRate;
	float m_nRate;
	float* m_pBuffer;
	unsigned m_nBufSize, m_nBufMask;

	unsigned m_nType;
	unsigned m_nPreset;
	unsigned m_nGuitar;
	unsigned m_nTypePresets[Guitar::Types];
	uint8_t m_TypeGuitars[Guitar::Types][24];

	// Aktuální nastavení (preset + CC)
	unsigned m_nBody;
	unsigned m_nSelector;
	unsigned m_nPickupOverride; // 0 = podle kytary, 1-3 = model, 4 = piezo
	float m_nPluckPos;
	float m_nBrightK;
	float m_nPalmMute;
	float m_nBodyMix;
	float m_nTone;
	float m_nDrive;
	float m_nAmpMix;
	float m_nAmpGain;
	float m_nSustainK;
	float m_nReleaseT60;
	float m_nVolume, m_nExpression;
	float m_nReverb;
	float m_nModWheel;
	float m_nStrumMs;
	float m_nBend;
	float m_nBendRange;
	float m_nPitchOffset; // půltóny: ohyb + vibrato
	bool m_bSustain;
	bool m_bAmpEnabled;

	TString m_Strings[Guitar::MaxStrings];
	unsigned m_nStrings;
	uint32_t m_nAgeCounter;

	// Strum: noty sebrané v okně akordu
	uint8_t m_PendingNotes[Guitar::MaxPending];
	uint8_t m_PendingVel[Guitar::MaxPending];
	unsigned m_nPending;
	int m_nChordWindow;      // vzorky do rozehrání akordu, -1 = okno zavřené
	uint32_t m_nSampleClock;
	uint32_t m_nLastStrum;
	bool m_bLastDown;

	// Vibrato (modulační kolo)
	float m_nVibPhase;

	// Snímače: odbočky (poloha od kobylky, váha) a rezonance
	float m_TapPos[Guitar::MaxTaps];
	float m_TapW[Guitar::MaxTaps];
	unsigned m_nTapCount;
	float m_nResFreq, m_nResQ;

	// Výstupní řetězec
	float m_nMicW, m_nPiezoW, m_nMagLevel;
	Guitar::TBiquad m_Body[Guitar::MaxBodyModes];
	float m_BodyGain[Guitar::MaxBodyModes];
	unsigned m_nBodyModes;
	float m_nDirect;
	float m_nDirHpA, m_nDirHpX, m_nDirHpY, m_nDirLpA, m_nDirLp;
	Guitar::TBiquad m_PiezoHp;
	Guitar::TBiquad m_PickupRes;
	float m_nToneLpA, m_nToneLp;
	float m_nOutLevel;

	// Zesilovač a reprobedna
	bool m_bAmp;
	const Guitar::TAmp* m_pAmp;
	float m_nAmpInA, m_nAmpInX, m_nAmpInY, m_nAmpPreLpA, m_nAmpPreLp;
	float m_nAmpGainLin, m_nAmpBias, m_nAmpBiasOut, m_nAmpComp;
	Guitar::TBiquad m_ToneStack[3];
	Guitar::TBiquad m_Cab[5];
	unsigned m_nCabStages;
	float m_nDcX, m_nDcY;

	// Dozvuk: 4 hřebenové filtry s tlumením + 2 allpassy na kanál
	float* m_pReverbBuf;
	unsigned m_CombLen[4], m_CombPos[4], m_CombOff[4];
	float m_CombLp[4];
	unsigned m_ApLen[4], m_ApPos[4], m_ApOff[4];
};

#endif
