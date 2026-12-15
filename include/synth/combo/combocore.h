//
// combocore.h
//
// ACRSynth: transistor combo organ (Vox Continental, Farfisa Compact, Ace Tone,
// Yamaha YC) - own DSP modelled after the published schematics:
// 12 top-octave generators with flip-flop dividers (band-limited squares with
// the exact phase relation of the octaves), voicing filters computed from the
// component values (combofilter.h), contact keying, master-oscillator vibrato,
// preamp with mild saturation, simple Leslie and reverb.
// Portable C++ without Circle (host test tests/combo).
//
// This file is part of ACRSynth (mt32-pi fork), GPLv3+.
//

#ifndef _combocore_h
#define _combocore_h

#include <cstdint>

#include "synth/combo/combofilter.h"

namespace Combo
{
	constexpr unsigned Stops = 8;      // táhla F1-F8
	constexpr unsigned MaxRanks = 16;  // řady (stopa + sběrnice) modelu
	constexpr unsigned MaxBuses = 8;   // sběrnice s vlastním filtrem (hlasy)
	constexpr unsigned MaxSectFilters = 8; // sekce flétnové sběrnice podle oktáv
	constexpr unsigned MaxPresets = 12;
	constexpr unsigned MaxGenOctaves = 10; // C0 .. B9
	constexpr unsigned Generators = 12 * MaxGenOctaves;
	constexpr unsigned MaxGenGroups = 4;   // skupiny not s vlastními součástkami karty
	constexpr unsigned MaxGenDividers = 8; // hlavní oscilátor + děliče
	constexpr unsigned LadderSteps = 8;    // odporový žebřík táhla: 8 rezistorů, 9 poloh

	// Křivka táhla: lineární (posuvník, úroveň x^2) nebo 9 poloh odporového
	// žebříku modelu (TModel::pLadder): vstřik proudu ze sběrnice do virtuální
	// země (táhla stop Vox) nebo odbočka napětí (tónová táhla Vox)
	enum class TStopCurve : uint8_t
	{
		Linear,
		LadderCurrent,
		LadderVoltage,
	};

	// Odporový žebřík táhla: rezistory od horního uzlu (poloha 8) k zemi a odpor
	// zdroje, který do žebříku vstřikuje (LadderCurrent)
	struct TLadder
	{
		float R[LadderSteps];
		float nSourceR;
	};

	// Tvarování na kartě generátoru (Vox): RC filtr za každým děličem. Součástky
	// se liší podle skupiny not (GroupOfClass, C = 0 ... H = 11) a podle děliče
	// (0 = hlavní oscilátor v oktávě nTopOctave, 1 = 1. dělič o oktávu níž ...).
	// pNetworks[nGroup * nDividers + nDivider]
	struct TGenShaping
	{
		const TNetwork* pNetworks;
		uint8_t nGroups;
		uint8_t nDividers;
		uint8_t nTopOctave;
		uint8_t GroupOfClass[12];
	};

	struct TRank
	{
		int8_t nOffset;  // půltóny od klávesy (8' = 0, 16' = -12, 2 2/3' = +19 ...)
		uint8_t nBus;    // sběrnice
		uint8_t nStop;   // táhlo 0-7
		float nGain;
	};

	// Výstup sběrnice: filtr (nebo nullptr = bez filtru), úroveň a volitelně táhlo
	struct TVoice
	{
		const TNetwork* pFilter;
		float nGain;
		int8_t nStop;    // -1 = bez táhla (úroveň je už v řadách)
		bool bSectioned; // flétnová sběrnice dělená podle oktávy generátoru
		uint8_t nInput;  // vstupní sběrnice (Vox: flétna i jazýček ze sběrnice 0)
	};

	struct TPreset
	{
		const char* pName;
		uint8_t Levels[Stops]; // táhla 0-127
		uint8_t nVibrato;     // CC 77: 0 = vypnuto, 64 = jmenovitě
		uint8_t nPercussion;  // CC 80
		bool bBass;           // basový manuál
	};

	struct TModel
	{
		const char* pName;
		const char* StopNames[Stops];
		TStopCurve StopCurves[Stops];

		const TRank* pRanks;
		unsigned nRanks;
		const TVoice* pVoices;
		unsigned nVoices;

		// Sekce flétnové sběrnice: filtr pro oktávu generátoru (nSectBase = MIDI nota
		// prvního C)
		const TNetwork* const* pSectFilters;
		unsigned nSectFilters;
		uint8_t nSectBase;

		// Tvarování na kartě generátoru (nullptr = bez) a žebřík táhel (nullptr =
		// jen lineární táhla)
		const TGenShaping* pGenShaping;
		const TLadder* pLadder;

		// Rozsah generátorů (MIDI noty); mimo rozsah zpět o oktávu, Vox nad horní
		// hranicí ticho (NC v tabulce kontaktů)
		uint8_t nGenLow, nGenHigh;
		bool bBreakTop;

		// Klíčování
		float nAttackMs, nReleaseMs;
		float nBounceMs; // zákmity kontaktu po stisku (0 = bez)

		// Vibrato (FM hlavních oscilátorů): kmitočet RC fázového oscilátoru z R a C
		// (nVibR > 0), jinak nVibratoHz
		float nVibR, nVibC;
		float nVibratoHz;
		float nVibratoCents;
		float nVibratoClip; // 0 = sinus, víc = ořezanější

		// Perkuse (vícenásobně spouštěná, každá klávesa vlastní obálka)
		int8_t nPercOffset;
		uint8_t nPercBus;
		float nPercDecayS;

		// Basový manuál: klávesy pod nBassSplit hrají jen basové řady
		uint8_t nBassSplit; // 0 = bez basového manuálu
		uint8_t nBassBus;
		float nBassGain;

		float nDrive;  // výchozí saturace předzesilovače (0-1)
		float nOutGain; // vyrovnání hlasitosti modelů (vstup předzesilovače)

		const TPreset* pPresets;
		unsigned nPresets;
	};

	const TModel& GetModel(unsigned nModel);
	constexpr unsigned Models = 4;

	// Filtry pro test (ngspice): seznam všech obvodů použitých v modelech
	unsigned GetNetworkCount();
	const TNetwork& GetNetwork(unsigned nIndex);
	// Zesílení 9 poloh táhla spočítané z odporového žebříku (poloha 8 = 1)
	float LadderCurrentLevel(const TLadder& L, unsigned nPosition);
	float LadderVoltageLevel(const TLadder& L, unsigned nPosition);
	// Kmitočet RC fázového oscilátoru vibrata 1 / (2 pi R C sqrt(6))
	float PhaseShiftOscillatorHz(float nR, float nC);
}

class CComboCore
{
public:
	CComboCore(unsigned nSampleRate);
	~CComboCore();

	bool IsValid() const { return m_bValid; }

	// MIDI (stavová zpráva v nejnižším bajtu jako v mt32-pi)
	void ShortMessage(uint32_t nMessage);
	void AllSoundOff();

	void SetModel(unsigned nModel);
	unsigned GetModel() const { return m_nModel; }
	void SetPreset(unsigned nPreset); // registrace aktuálního modelu
	unsigned GetPreset() const { return m_nPreset; }
	unsigned GetPresetCount() const;
	const char* GetPresetName(unsigned nPreset) const;
	static const char* GetModelName(unsigned nModel);

	void SetPitchBendRange(int nSemitones) { m_nBendRange = nSemitones; }
	void SetLeslieMix(uint8_t nValue) { Controller(92, nValue); }
	void SetReverb(uint8_t nValue) { Controller(91, nValue); }

	// Stereo prokládaný výstup
	void Render(float* pOut, unsigned nFrames);

	bool IsSounding() const { return m_nActiveKeys > 0; }
	unsigned GetActiveKeys() const { return m_nActiveKeys; }
	unsigned GetActiveGenerators() const { return m_nLastActiveGens; }

	// Pro testy
	float GetVibratoHz() const;
	static double NoteFrequency(int nNote) ; // A4 = 440 Hz, temperované
	uint8_t GetStop(unsigned nStop) const { return m_Stops[nStop]; }

private:
	static constexpr unsigned Block = 32;
	static constexpr unsigned MaxKeys = 128;
	static constexpr unsigned MaxTaps = Combo::MaxRanks + 3;

	// Odbočka klávesy: generátor, cíl (0-7 sběrnice, 8+ sekce flétnové sběrnice)
	struct TTap
	{
		int16_t nGen;
		uint8_t nTarget;
		bool bPerc;
		float nGain;
	};

	struct TKey
	{
		float nLevel;      // obálka kontaktu
		float nTarget;
		float nPerc;       // obálka perkuse
		uint32_t nBounce;  // vzorky zákmitů
		uint32_t nBounceNext;
		bool bDown;
		bool bActive;
	};

	void Controller(uint8_t nCC, uint8_t nValue);
	void NoteOn(uint8_t nNote, uint8_t nVelocity);
	void NoteOff(uint8_t nNote);
	void UpdateModel();
	void UpdateStopLevels();
	int Generator(int nNote) const; // -1 = nehraje
	void RenderBlock(float* pOut, unsigned nFrames);
	float Random();

	bool m_bValid;
	float m_nSampleRate;

	unsigned m_nModel;
	unsigned m_nPreset;
	const Combo::TModel* m_pModel;

	// Ovladače
	uint8_t m_Stops[Combo::Stops];
	float m_StopLevel[Combo::Stops];
	uint8_t m_nVibRate, m_nVibDepth, m_nBright, m_nDrive, m_nLeslieSpeed, m_nLeslieMix, m_nReverb, m_nTune;
	uint8_t m_nPercussion, m_nVolume, m_nExpression;
	bool m_bBass;
	int m_nBend; // -8192..8191
	int m_nBendRange;

	// Generátory: 12 fázových akumulátorů nejnižší oktávy (C0), oktáva j = fáze << j
	uint32_t m_Phase[12];
	double m_BaseInc[12]; // přírůstek bez vibrata
	float m_nVibPhase;

	// Tvarování Vox na kartách generátorů (21 návrhů: 3 skupiny x 7 děličů)
	Combo::CVoicingFilter* m_pGenFilters;
	int8_t m_GenFilter[Combo::Generators];
	Combo::TBiquadState m_GenState[Combo::Generators][Combo::CVoicingFilter::MaxSections];
	float m_GenBuf[Combo::Generators][Block]; // výstupy generátorů v bloku
	float m_TapGain[Combo::Generators * 16]; // ustálené klávesy: zesílení generátor x cíl
	uint16_t m_Touched[Combo::Generators * 16];
	uint16_t m_GenIdle[Combo::Generators]; // bloky bez použití (stav filtru se nuluje)

	// Sběrnice a jejich filtry
	Combo::CVoicingFilter m_BusFilter[Combo::MaxBuses];
	Combo::TBiquadState m_BusState[Combo::MaxBuses][Combo::CVoicingFilter::MaxSections];
	Combo::CVoicingFilter m_SectFilter[Combo::MaxSectFilters];
	Combo::TBiquadState m_SectState[Combo::MaxSectFilters][Combo::CVoicingFilter::MaxSections];

	TKey m_Keys[MaxKeys];
	TTap m_KeyTaps[MaxKeys][MaxTaps]; // odbočky spočítané jednou za blok
	uint8_t m_nKeyTaps[MaxKeys];
	uint8_t m_ActiveList[MaxKeys];
	unsigned m_nActiveKeys;
	unsigned m_nLastActiveGens;
	float m_nAttackCoef, m_nReleaseCoef, m_nPercCoef;
	uint32_t m_nBounceSamples;

	// Výstupní řetězec
	float m_nToneLP;     // jas: dělení pásma 1 pólem
	float m_nGainSmooth;
	float m_nDCState, m_nDCIn;

	// Leslie: dělicí filtr, rotor výškového reproduktoru (zpoždění + AM) a basový rotor
	float* m_pLeslieBuf;
	unsigned m_nLeslieLen, m_nLesliePos;
	float m_nLeslieSplit, m_nLeslieLow;
	float m_nHornPhase, m_nDrumPhase, m_nHornSpeed, m_nDrumSpeed;

	// Dozvuk (Schroeder: 4 hřebenové + 2 všepropustné filtry na kanál)
	float* m_pReverbBuf;
	unsigned m_CombLen[8], m_CombPos[8], m_CombOff[8];
	float m_CombLP[8];
	unsigned m_APLen[4], m_APPos[4], m_APOff[4];

	uint32_t m_nRandom;
};

#endif
