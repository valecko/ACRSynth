//
// chipscore.cpp
//
// ACRSynth: engine Chips – MIDI vrstva nad registry 8bitových zvukových čipů
// (popis v include/synth/chips/chipscore.h a README_ACRSynth.md).
//
// Postup: MIDI zprávy mění jen stav hlasů (TVoice). Render() ControlRate krát
// za sekundu spočítá pro každý kanál čipu výšku, hlasitost a barvu (TOut,
// softwarová obálka, vibrato, arpeggio, sweep, bicí) a ovladač čipu (Apply*)
// je zapíše do registrů – jen změněné hodnoty, jako přehrávač hudby na
// původním počítači. Mezi takty čip počítá sám (render čipu).
//
// This file is part of ACRSynth (mt32-pi fork), GPLv3+.
//

#include "synth/chips/chipscore.h"

#include <cmath>
#include <cstring>
#include <new>

#include "synth/chips/ChipArcade.h"
#include "synth/chips/ChipAy8910.h"
#include "synth/chips/ChipFamicomExp.h"
#include "synth/chips/ChipGbDmg.h"
#include "synth/chips/ChipHandheld.h"
#include "synth/chips/ChipHuC6280.h"
#include "synth/chips/ChipK051649.h"
#include "synth/chips/ChipMsm5232.h"
#include "synth/chips/ChipNesApu.h"
#include "synth/chips/ChipPokey.h"
#include "synth/chips/ChipSaa1099.h"
#include "synth/chips/ChipSn76489.h"

using namespace acr::sound;

namespace
{
	// Barva tónu presetu (ovladač čipu ji převede na střídu, vlnu, zkreslení …)
	enum TTimbre : uint8_t
	{
		TSquare,
		TPulse25,
		TPulse12,
		TTriangle,
		TSaw,
		TSine,
		TOrgan,
		TBuzzSaw, // AY: obálka jako pila (buzzer)
		TBuzzTri, // AY: obálka jako trojúhelník
		TPoly4,   // POKEY: 4bitový polynom (bzučivý bas)
		TPoly5,   // POKEY: 5bitový polynom (kovový)
		THwDecay, // hardwarová obálka čipu: jednou dolů (AY, SAA, NES)
		THwRepeat, // hardwarová obálka čipu: opakovaně dolů (AY, SAA, NES)
		THwSwell, // hardwarová obálka čipu: nahoru a držet (jen AY)
		TDrums,   // celá klávesnice = sada bicích
		TPulse6,  // střída 1/16 (VRC6)
		TPulse37, // střída 6/16 (VRC6)
		TFmBell,  // FDS: sinus s modulátorem čipu (FM 1:1, hloubka podle obálky)
		// MSM5232: registrace stop a obálka čipu (MsmVoices); skupina 4 hlasů má jednu
		TMsmOrgan,
		TMsmFlute,
		TMsmFull,
		TMsmStrings,
		TMsmBrass,
		TMsmHarpsi,
		TMsmBell,
		TMsmBass,
		TNoiseWave = 0xFE // SCC: náhodná vlna místo šumu
	};

	enum TArp : uint8_t
	{
		ArpNone,
		ArpChord, // držené noty kanálu jedna po druhé na jednom kanálu čipu
		ArpOctave,
		ArpMajor,
		ArpMinor
	};

	constexpr unsigned ArpTicks = 4; // 60 Hz při ControlRate 240 (jako přerušení snímku)
	constexpr float TickMs = 1000.0f / CChipsCore::ControlRate;

	struct TChipInfo
	{
		const char* pName;
		const char* pKey;
		uint32_t nClock;
		unsigned nChannels;
		unsigned nDrumChannel;
		float nGain; // srovnání hlasitosti čipů (host test tests/chips)
	};

	const TChipInfo Chips[CChipsCore::ChipCount] = {
		{"AY-3-8910", "ay8910", 1773400, 3, 2, 1.00f},
		{"YM2149", "ym2149", 2000000, 3, 2, 1.25f},
		{"SN76489", "sn76489", 3579545, 4, 3, 0.67f},
		{"SAA1099", "saa1099", 8000000, 6, 5, 2.00f},
		{"POKEY", "pokey", 1789772, 2, 1, 1.60f},
		{"NES APU", "nes", 1789772, 4, 3, 2.20f},
		{"Game Boy", "gameboy", 4194304, 4, 3, 1.30f},
		{"Konami SCC", "scc", 1789772, 5, 4, 0.80f},
		{"HuC6280", "huc6280", 3579545, 6, 5, 1.00f},
		{"NES+VRC6", "vrc6", 1789772, 7, 3, 1.80f},
		{"NES+N163", "n163", 1789772, 12, 3, 1.60f},
		{"NES+FDS", "fds", 1789772, 5, 3, 1.20f},
		{"NES+MMC5", "mmc5", 1789772, 6, 3, 1.80f},
		{"WonderSwan", "wonderswan", 3072000, 4, 3, 1.90f},
		{"Virtual Boy", "virtualboy", 5000000, 6, 5, 2.00f},
		{"Atari Lynx", "lynx", 1000000, 4, 3, 1.00f},
		{"MSM5232", "msm5232", 2119040, 8, 7, 0.55f},
		{"X1-010", "x1010", 16000000, 16, 15, 0.34f},
		{"ES5503 DOC", "es5503", 7159090, 16, 15, 0.47f},
		{"RF5C164", "rf5c164", 12500000, 8, 7, 0.25f},
		{"K005289", "k005289", 1789772, 2, 1, 0.33f},
	};

	// Sada bicích (GM noty kanálu 10): nejdřív tón (sweep f0 -> f1), pak šum
	struct TDrum
	{
		float nToneMs, nF0, nF1;
		bool bNoise;
		float nNoise, nDecayMs, nLevel;
		bool bKick;
	};

	enum TDrumIndex : uint8_t
	{
		DrumKick,
		DrumSnare,
		DrumClap,
		DrumStick,
		DrumClosedHat,
		DrumPedalHat,
		DrumOpenHat,
		DrumCrash,
		DrumRide,
		DrumPerc,
		DrumTom // + 0..5 podle noty
	};

	const TDrum Drums[] = {
		{200, 160, 45, false, 0.0f, 200, 1.0f, true},  // kopák
		{30, 240, 180, true, 0.6f, 200, 0.9f, false},  // malý buben: tón, pak šum
		{0, 0, 0, true, 0.7f, 140, 0.8f, false},       // tlesknutí
		{0, 0, 0, true, 0.9f, 30, 0.6f, false},        // úder na obruč
		{0, 0, 0, true, 0.95f, 50, 0.55f, false},      // zavřený hi-hat
		{0, 0, 0, true, 0.95f, 70, 0.45f, false},      // pedálový hi-hat
		{0, 0, 0, true, 0.95f, 350, 0.55f, false},     // otevřený hi-hat
		{0, 0, 0, true, 0.85f, 800, 0.65f, false},     // činel crash
		{0, 0, 0, true, 0.9f, 450, 0.5f, false},       // činel ride
		{0, 0, 0, true, 0.8f, 100, 0.55f, false},      // ostatní perkuse
	};

	TDrum DrumFor(uint8_t nIndex)
	{
		if (nIndex < DrumTom)
			return Drums[nIndex];
		// tomy: tón klesající o kvartu, výška podle noty
		const float nF0 = 90.0f * std::pow(2.0f, (nIndex - DrumTom) / 4.0f);
		return {220, nF0, nF0 * 0.7f, false, 0.0f, 220, 0.9f, false};
	}

	uint8_t DrumIndex(uint8_t nNote)
	{
		switch (nNote)
		{
			case 35: case 36: return DrumKick;
			case 38: case 40: return DrumSnare;
			case 39: return DrumClap;
			case 37: return DrumStick;
			case 42: return DrumClosedHat;
			case 44: return DrumPedalHat;
			case 46: return DrumOpenHat;
			case 49: case 52: case 55: case 57: return DrumCrash;
			case 51: case 53: case 59: return DrumRide;
			case 41: return DrumTom + 0;
			case 43: return DrumTom + 1;
			case 45: return DrumTom + 2;
			case 47: return DrumTom + 3;
			case 48: return DrumTom + 4;
			case 50: return DrumTom + 5;
			default: return DrumPerc;
		}
	}

	// Lineární úroveň 0..1 -> krok hlasitosti
	inline int LinSteps(float nLevel, int nMax)
	{
		const int n = static_cast<int>(nLevel * nMax + 0.5f);
		return n < 0 ? 0 : (n > nMax ? nMax : n);
	}

	// Logaritmická hlasitost (nDb na krok, nMax = plná)
	inline int LogSteps(float nLevel, float nDb, int nMax)
	{
		if (nLevel <= 0.0f)
			return 0;
		const int n = nMax + static_cast<int>(std::floor(20.0f * std::log10(nLevel) / nDb + 0.5f));
		return n < 0 ? 0 : (n > nMax ? nMax : n);
	}

	inline int ClampInt(int n, int nMin, int nMax) { return n < nMin ? nMin : (n > nMax ? nMax : n); }

	// Vlna nLength vzorků -1..1 (32: SCC, HuC6280, Game Boy, WonderSwan, VSU; 16: N163; 64: FDS)
	float WaveSample(uint8_t nTimbre, unsigned i, unsigned nLength = 32)
	{
		const float x = 6.2831853f * i / nLength;
		switch (nTimbre)
		{
			case TPulse25: return i * 4 < nLength ? 1.0f : -1.0f;
			case TPulse12: return i * 8 < nLength ? 1.0f : -1.0f;
			case TTriangle: return 4.0f * std::fabs((i + 0.5f) / nLength - 0.5f) - 1.0f;
			case TSaw: return 2.0f * (i + 0.5f) / nLength - 1.0f;
			case TSine:
			case TFmBell: return std::sin(x);
			case TOrgan: return (std::sin(x) + 0.5f * std::sin(2 * x) + 0.33f * std::sin(3 * x) + 0.25f * std::sin(4 * x)) / 1.6f;
			default: return i * 2 < nLength ? 1.0f : -1.0f;
		}
	}

	// Vlna 0..nMax (bez znaménka) pro RAM čipu
	int WaveLevel(uint8_t nTimbre, unsigned i, unsigned nLength, int nMax)
	{
		const int n = static_cast<int>((WaveSample(nTimbre, i, nLength) + 1.0f) * 0.5f * nMax + 0.5f);
		return n < 0 ? 0 : (n > nMax ? nMax : n);
	}

	// Pevné sady vln: N163 (8 × 16 vzorků od adresy 0), Virtual Boy (5 × 32 vzorků)
	const uint8_t N163Waves[] = {TSquare, TPulse25, TPulse12, TTriangle, TSaw, TSine, TOrgan};
	const uint8_t VsuWaves[] = {TSquare, TPulse25, TTriangle, TSaw, TSine};

	int WaveSlot(const uint8_t* pWaves, unsigned nCount, uint8_t nTimbre)
	{
		for (unsigned i = 0; i < nCount; ++i)
			if (pWaves[i] == nTimbre)
				return static_cast<int>(i);
		return -1;
	}

	// Pevná sada vln (X1-010, ES5503, RF5C164, K005289): sloty 0–6, slot 7 = šum
	const uint8_t ArcadeWaves[] = {TSquare, TPulse25, TPulse12, TTriangle, TSaw, TSine, TOrgan};
	constexpr unsigned ArcadeNoiseSlot = 7;

	// MSM5232: registrace (bity 0–3 = stopy 16′ 8′ 4′ 2′, bit 4 = ARM držení do
	// uvolnění), náběh 0–7 (2 ms × 1, 2, 4, 8, 16, 32), pokles 0–15 (40 / 250 ms ×
	// 1, 2, 4, 8 …); nejnižší zapnutá stopa hraje zahranou notu
	struct TMsmVoice
	{
		uint8_t nTimbre, nControl, nAttack, nDecay;
	};
	const TMsmVoice MsmVoices[] = {
		{TMsmOrgan, 0x17, 0, 0},   // 16′ 8′ 4′
		{TMsmFlute, 0x12, 2, 0},   // 8′
		{TMsmFull, 0x1F, 0, 1},    // všechny stopy
		{TMsmStrings, 0x13, 5, 8}, // 16′ 8′, pomalý náběh, dlouhý dozvuk
		{TMsmBrass, 0x1E, 3, 1},   // 8′ 4′ 2′
		{TMsmHarpsi, 0x0E, 0, 9},  // ARM 0: sám doznívá (500 ms)
		{TMsmBell, 0x0C, 0, 10},   // 4′ 2′, ARM 0 (1 s)
		{TMsmBass, 0x11, 0, 0},    // 16′
	};

	const TMsmVoice* MsmVoiceFor(uint8_t nTimbre)
	{
		for (const TMsmVoice& Voice : MsmVoices)
			if (Voice.nTimbre == nTimbre)
				return &Voice;
		return nullptr;
	}

	// Tóny pod rozsahem čipu o oktávu (oktávy) výš (jako SN76489)
	float RaiseIntoRange(float nFreq, float nMin)
	{
		while (nFreq > 0.0f && nFreq < nMin)
			nFreq *= 2.0f;
		return nFreq;
	}

	// Pan 0..1 -> úroveň levé / pravé strany 0..1
	inline float PanLeft(float nPan) { return nPan < 0.5f ? 1.0f : 2.0f * (1.0f - nPan); }
	inline float PanRight(float nPan) { return nPan > 0.5f ? 1.0f : 2.0f * nPan; }

	bool IsWaveTimbre(uint8_t nTimbre) { return nTimbre >= TTriangle && nTimbre <= TOrgan; }
	bool IsPulseTimbre(uint8_t nTimbre) { return nTimbre <= TPulse12; }
	bool IsHwTimbre(uint8_t nTimbre) { return nTimbre >= THwDecay && nTimbre <= THwSwell; }

	// DMC vzorek kopáku pro NES (1bitová delta, 33 kHz, od $C000)
	constexpr uint8_t DmcLength = 41; // $4013: 41 * 16 + 1 bajtů
	constexpr size_t DmcBytes = DmcLength * 16 + 1;
}

struct CChipsCore::TPreset
{
	const char* pName;
	uint8_t nTimbre;
	uint16_t nAttackMs, nDecayMs;
	float nSustain;
	uint16_t nReleaseMs;
	float nVibDepth, nVibRate; // půltóny, Hz
	uint16_t nVibDelayMs;
	uint8_t nArp;
	uint16_t nEchoMs;
	float nEchoLevel;
	float nSweepSemis; // pitch sweep na začátku tónu (k nule)
	uint16_t nSweepMs;
};

namespace
{
	using TPreset = CChipsCore::TPreset;

	// Nástroje; čip ukáže jen ty, jejichž barvu umí (CChipsCore::Supports)
	const TPreset Presets[] = {
		// název                barva      A    D    S     R    vib   Hz  zpož. arp        echo    sweep
		{"Square Lead",       TSquare,   5, 400, 0.7f, 150, 0.15f, 5.5f, 300, ArpNone,   0, 0.0f, 0, 0},
		{"Square Pluck",      TSquare,   0, 250, 0.0f, 80, 0.0f, 0.0f, 0, ArpNone,       0, 0.0f, 0, 0},
		{"Pulse 25% Lead",    TPulse25,  5, 400, 0.7f, 150, 0.15f, 5.5f, 300, ArpNone,   0, 0.0f, 0, 0},
		{"Pulse 12.5% Lead",  TPulse12,  5, 400, 0.7f, 150, 0.15f, 5.5f, 300, ArpNone,   0, 0.0f, 0, 0},
		{"Pulse 6% Lead",     TPulse6,   5, 400, 0.7f, 150, 0.15f, 5.5f, 300, ArpNone,   0, 0.0f, 0, 0},
		{"Pulse 37% Lead",    TPulse37,  5, 400, 0.7f, 150, 0.15f, 5.5f, 300, ArpNone,   0, 0.0f, 0, 0},
		{"Square Bass",       TSquare,   0, 300, 0.6f, 60, 0.0f, 0.0f, 0, ArpNone,       0, 0.0f, 0, 0},
		{"Echo Lead",         TSquare,   5, 300, 0.75f, 200, 0.12f, 5.5f, 300, ArpNone, 180, 0.4f, 0, 0},
		{"Chord Arp",         TSquare,   0, 0, 1.0f, 100, 0.0f, 0.0f, 0, ArpChord,       0, 0.0f, 0, 0},
		{"Octave Arp",        TSquare,   0, 0, 1.0f, 100, 0.0f, 0.0f, 0, ArpOctave,      0, 0.0f, 0, 0},
		{"Major Arp",         TSquare,   0, 0, 1.0f, 100, 0.0f, 0.0f, 0, ArpMajor,       0, 0.0f, 0, 0},
		{"Minor Arp",         TSquare,   0, 0, 1.0f, 100, 0.0f, 0.0f, 0, ArpMinor,       0, 0.0f, 0, 0},
		{"Laser Zap",         TSquare,   0, 250, 0.0f, 50, 0.0f, 0.0f, 0, ArpNone,       0, 0.0f, 24, 150},
		{"Triangle Bass",     TTriangle, 0, 0, 1.0f, 60, 0.0f, 0.0f, 0, ArpNone,         0, 0.0f, 0, 0},
		{"Saw Lead",          TSaw,      5, 400, 0.7f, 150, 0.15f, 5.5f, 300, ArpNone,   0, 0.0f, 0, 0},
		{"Sine Flute",        TSine,     40, 300, 0.8f, 200, 0.2f, 5.0f, 200, ArpNone,   0, 0.0f, 0, 0},
		{"Organ",             TOrgan,    5, 0, 1.0f, 80, 0.0f, 0.0f, 0, ArpNone,         0, 0.0f, 0, 0},
		{"FM Bell",           TFmBell,   0, 1200, 0.0f, 300, 0.0f, 0.0f, 0, ArpNone,     0, 0.0f, 0, 0},
		// MSM5232: hlasitost dělá obálka čipu; R = doznění čipu po puštění klávesy
		{"MSM Organ",         TMsmOrgan, 0, 0, 1.0f, 200, 0.0f, 0.0f, 0, ArpNone,        0, 0.0f, 0, 0},
		{"MSM Flute",         TMsmFlute, 0, 0, 1.0f, 200, 0.0f, 0.0f, 0, ArpNone,        0, 0.0f, 0, 0},
		{"MSM Full Organ",    TMsmFull,  0, 0, 1.0f, 350, 0.0f, 0.0f, 0, ArpNone,        0, 0.0f, 0, 0},
		{"MSM Strings",       TMsmStrings, 0, 0, 1.0f, 1000, 0.0f, 0.0f, 0, ArpNone,     0, 0.0f, 0, 0},
		{"MSM Brass",         TMsmBrass, 0, 0, 1.0f, 350, 0.0f, 0.0f, 0, ArpNone,        0, 0.0f, 0, 0},
		{"MSM Harpsichord",   TMsmHarpsi, 0, 2000, 0.0f, 200, 0.0f, 0.0f, 0, ArpNone,    0, 0.0f, 0, 0},
		{"MSM Bell",          TMsmBell,  0, 3500, 0.0f, 200, 0.0f, 0.0f, 0, ArpNone,     0, 0.0f, 0, 0},
		{"MSM Bass",          TMsmBass,  0, 0, 1.0f, 200, 0.0f, 0.0f, 0, ArpNone,        0, 0.0f, 0, 0},
		{"Buzzer Bass",       TBuzzSaw,  0, 0, 1.0f, 50, 0.0f, 0.0f, 0, ArpNone,         0, 0.0f, 0, 0},
		{"Buzzer Tri",        TBuzzTri,  0, 0, 1.0f, 50, 0.0f, 0.0f, 0, ArpNone,         0, 0.0f, 0, 0},
		{"Poly4 Buzz Bass",   TPoly4,    0, 300, 0.7f, 60, 0.0f, 0.0f, 0, ArpNone,       0, 0.0f, 0, 0},
		{"Poly5 Metal",       TPoly5,    0, 600, 0.3f, 120, 0.0f, 0.0f, 0, ArpNone,      0, 0.0f, 0, 0},
		// hardwarová obálka: doba = náběh (Swell) nebo pokles; hlasitost dělá čip,
		// softwarová obálka jen ukončí tón a po puštění klávesy dělá release
		{"HW Pluck",          THwDecay,  0, 250, 0.0f, 50, 0.0f, 0.0f, 0, ArpNone,       0, 0.0f, 0, 0},
		{"HW Stutter",        THwRepeat, 0, 125, 1.0f, 80, 0.0f, 0.0f, 0, ArpNone,       0, 0.0f, 0, 0},
		{"HW Swell",          THwSwell,  500, 0, 1.0f, 200, 0.0f, 0.0f, 0, ArpNone,      0, 0.0f, 0, 0},
		{"Noise Drums",       TDrums,    0, 0, 1.0f, 0, 0.0f, 0.0f, 0, ArpNone,          0, 0.0f, 0, 0},
	};
	static_assert(sizeof(Presets) / sizeof(Presets[0]) <= CChipsCore::MaxPresets, "MaxPresets too small");
}

CChipsCore::CChipsCore(unsigned nSampleRate)
	: m_nSampleRate(nSampleRate ? nSampleRate : 44100),
	  m_nChip(AY8910),
	  m_pChip(nullptr),
	  m_nClock(0),
	  m_nPresetCount(0),
	  m_nAge(0),
	  m_nMixer(0),
	  m_nNoiseMask(0),
	  m_nNoiseLfsr(1),
	  m_nTickStep(m_nSampleRate * 256 / ControlRate),
	  m_nTickLeft(0),
	  m_nDcR(1.0f - 6.2831853f * 20.0f / m_nSampleRate),
	  m_nScale(0.0f)
{
	std::memset(m_Program, 0, sizeof(m_Program));
	std::memset(m_Voices, 0, sizeof(m_Voices));
	m_nDcX[0] = m_nDcX[1] = m_nDcY[0] = m_nDcY[1] = 0.0f;
	ResetChannels();
}

CChipsCore::~CChipsCore()
{
	delete m_pChip;
}

const char* CChipsCore::GetChipName(unsigned nChip)
{
	return nChip < ChipCount ? Chips[nChip].pName : "";
}

int CChipsCore::FindChip(const char* pKey)
{
	for (unsigned i = 0; i < ChipCount; ++i)
		if (pKey && std::strcmp(pKey, Chips[i].pKey) == 0)
			return static_cast<int>(i);
	return -1;
}

bool CChipsCore::SetChip(unsigned nChip)
{
	if (nChip >= ChipCount)
		return false;

	SoundChip* pChip = nullptr;
	const uint32_t nClock = Chips[nChip].nClock;
	switch (nChip)
	{
		case AY8910: pChip = new (std::nothrow) ChipAy8910(false, nClock); break;
		case YM2149: pChip = new (std::nothrow) ChipAy8910(true, nClock); break;
		case SN76489: pChip = new (std::nothrow) ChipSn76489(nClock); break;
		case SAA1099: pChip = new (std::nothrow) ChipSaa1099(nClock); break;
		case Pokey: pChip = new (std::nothrow) ChipPokey(nClock); break;
		case NesApu: pChip = new (std::nothrow) ChipNesApu(nClock); break;
		case GameBoy: pChip = new (std::nothrow) ChipGbDmg(nClock); break;
		case SCC: pChip = new (std::nothrow) ChipK051649(nClock); break;
		case HuC6280: pChip = new (std::nothrow) ChipHuC6280(nClock); break;
		case NesVrc6: pChip = new (std::nothrow) ChipVrc6(nClock); break;
		case NesN163: pChip = new (std::nothrow) ChipN163(nClock); break;
		case NesFds: pChip = new (std::nothrow) ChipFds(nClock); break;
		case NesMmc5: pChip = new (std::nothrow) ChipMmc5(nClock); break;
		case WonderSwan: pChip = new (std::nothrow) ChipWonderSwan(nClock); break;
		case VirtualBoy: pChip = new (std::nothrow) ChipVsu(nClock); break;
		case Lynx: pChip = new (std::nothrow) ChipLynx(nClock); break;
		case Msm5232: pChip = new (std::nothrow) ChipMsm5232(nClock); break;
		case X1010: pChip = new (std::nothrow) ChipX1010(nClock); break;
		case Es5503: pChip = new (std::nothrow) ChipEs5503(nClock); break;
		case Rf5c164: pChip = new (std::nothrow) ChipRf5c164(nClock); break;
		default: pChip = new (std::nothrow) ChipK005289(nClock); break;
	}
	if (pChip && nChip >= NesVrc6 && nChip <= NesMmc5)
	{
		// rozšiřující čip Famicomu hraje spolu s APU
		SoundChip* pExpansion = pChip;
		pChip = new (std::nothrow) ChipFamicom(pExpansion, nClock);
		if (!pChip)
			delete pExpansion;
	}
	if (!pChip)
		return false;

	delete m_pChip;
	m_pChip = pChip;
	m_nChip = nChip;
	m_nClock = nClock;
	m_nScale = Chips[nChip].nGain / 16384.0f;

	// presety, jejichž barvu čip umí
	m_nPresetCount = 0;
	for (const TPreset& Preset : Presets)
		for (unsigned nChannel = 0; nChannel < Chips[nChip].nChannels; ++nChannel)
			if (Supports(nChannel, Preset.nTimbre))
			{
				m_Presets[m_nPresetCount++] = &Preset;
				break;
			}
	for (unsigned& nProgram : m_Program)
		if (nProgram >= m_nPresetCount)
			nProgram = 0;

	std::memset(m_Voices, 0, sizeof(m_Voices));
	ChipInit();

	// DC filtr na klidovou úroveň čipu (NES: DMC, Game Boy: DAC) – bez kliknutí
	std::memset(m_Buffer, 0, sizeof(m_Buffer));
	m_pChip->render(m_Buffer, 64);
	for (unsigned c = 0; c < 2; ++c)
	{
		m_nDcX[c] = m_Buffer[2 * 63 + c] * m_nScale;
		m_nDcY[c] = 0.0f;
	}
	return true;
}

const char* CChipsCore::GetPresetName(unsigned nIndex) const
{
	return nIndex < m_nPresetCount ? m_Presets[nIndex]->pName : "";
}

void CChipsCore::SetProgram(unsigned nChannel, unsigned nIndex)
{
	if (nIndex < m_nPresetCount)
		m_Program[nChannel & 15] = nIndex;
}

const CChipsCore::TPreset* CChipsCore::PresetFor(uint8_t nChannel) const
{
	return m_Presets[m_Program[nChannel & 15]];
}

unsigned CChipsCore::GetChannelCount() const
{
	return Chips[m_nChip].nChannels;
}

unsigned CChipsCore::GetActiveChannels() const
{
	unsigned nCount = 0;
	for (unsigned i = 0; i < GetChannelCount(); ++i)
		nCount += m_Voices[i].Stage != Idle;
	return nCount;
}

unsigned CChipsCore::DrumChannel() const
{
	return Chips[m_nChip].nDrumChannel;
}

// Umí kanál čipu hrát danou barvu?
bool CChipsCore::Supports(unsigned nChannel, uint8_t nTimbre) const
{
	if (nTimbre == TDrums)
		return true;
	// NES APU (i v kombinaci s rozšiřujícím čipem Famicomu: kanály 0–3)
	auto SupportsNes = [](unsigned nChannel, uint8_t nTimbre)
	{
		if (nTimbre == TTriangle)
			return nChannel == 2;
		if (nTimbre == THwDecay || nTimbre == THwRepeat)
			return nChannel < 2;
		return IsPulseTimbre(nTimbre) && nChannel < 2;
	};
	if (IsNes() && nChannel < 4)
		return SupportsNes(nChannel, nTimbre);
	switch (m_nChip)
	{
		case AY8910:
		case YM2149:
			if (nTimbre == TBuzzSaw || nTimbre == TBuzzTri || IsHwTimbre(nTimbre))
				return nChannel == 0; // jedna obálka na čip
			return nTimbre == TSquare && nChannel < 3;
		case SN76489: return nTimbre == TSquare && nChannel < 3;
		case SAA1099:
			// obálky jen na kanálech 2 a 5, takt obálky dává kanál 1 / 4
			if (IsHwTimbre(nTimbre))
				return nTimbre != THwSwell && (nChannel == 2 || nChannel == 5);
			if (nChannel == 1 || nChannel == 4)
			{
				const TVoice& Next = m_Voices[nChannel + 1];
				if (Next.Stage != Idle && !Next.bDrum && Next.pPreset && IsHwTimbre(Next.pPreset->nTimbre))
					return false; // kanál je teď taktem obálky
			}
			return nTimbre == TSquare && nChannel < 6;
		case Pokey: return (nTimbre == TSquare || nTimbre == TPoly4 || nTimbre == TPoly5) && nChannel < 2;
		case NesApu: return false;
		case NesVrc6:
			if (nChannel < 6)
				return IsPulseTimbre(nTimbre) || nTimbre == TPulse6 || nTimbre == TPulse37;
			return nChannel == 6 && nTimbre == TSaw;
		case NesN163: return (IsPulseTimbre(nTimbre) || IsWaveTimbre(nTimbre)) && nChannel < 12;
		case NesFds: return (IsPulseTimbre(nTimbre) || IsWaveTimbre(nTimbre) || nTimbre == TFmBell) && nChannel == 4;
		case NesMmc5: return IsPulseTimbre(nTimbre) && nChannel < 6;
		case WonderSwan: return (IsPulseTimbre(nTimbre) || IsWaveTimbre(nTimbre)) && nChannel < 4;
		case VirtualBoy: return WaveSlot(VsuWaves, sizeof(VsuWaves), nTimbre) >= 0 && nChannel < 5;
		case Lynx: return (nTimbre == TSquare || nTimbre == TPoly4 || nTimbre == TPoly5) && nChannel < 4;
		case Msm5232:
		{
			if (!MsmVoiceFor(nTimbre) || nChannel >= 8)
				return false;
			// registrace a obálka jsou společné skupině 4 hlasů: jiná barva jen do prázdné skupiny
			const unsigned nGroup = nChannel & ~3u;
			for (unsigned i = nGroup; i < nGroup + 4; ++i)
			{
				const TVoice& Other = m_Voices[i];
				if (i != nChannel && Other.Stage != Idle && !Other.bDrum && Other.pPreset && Other.pPreset->nTimbre != nTimbre)
					return false;
			}
			return true;
		}
		case X1010:
		case Es5503: return (IsPulseTimbre(nTimbre) || IsWaveTimbre(nTimbre)) && nChannel < 16;
		case Rf5c164: return (IsPulseTimbre(nTimbre) || IsWaveTimbre(nTimbre)) && nChannel < 8;
		case K005289: return (IsPulseTimbre(nTimbre) || IsWaveTimbre(nTimbre)) && nChannel < 2;
		case GameBoy:
			if (IsWaveTimbre(nTimbre))
				return nChannel == 2;
			return IsPulseTimbre(nTimbre) && nChannel < 2;
		case SCC: return (IsPulseTimbre(nTimbre) || IsWaveTimbre(nTimbre)) && nChannel < 5;
		case HuC6280: return (IsPulseTimbre(nTimbre) || IsWaveTimbre(nTimbre)) && nChannel < 6;
		default: return false;
	}
}

void CChipsCore::ResetChannels()
{
	for (TMidiChannel& Channel : m_Channels)
	{
		Channel.nVolume = 100;
		Channel.nExpression = 127;
		Channel.nPan = 64;
		Channel.nModulation = 0;
		Channel.bSustain = false;
		Channel.nBend = 0;
		Channel.nHeld = 0;
	}
}

void CChipsCore::AllSoundOff()
{
	for (TVoice& Voice : m_Voices)
		Voice.Stage = Idle;
	for (TMidiChannel& Channel : m_Channels)
	{
		Channel.nHeld = 0;
		Channel.bSustain = false;
	}
	// MSM5232 neumí hlas utlumit (jen pokles obálky kondenzátoru): ticho = reset čipu
	if (m_nChip == Msm5232)
		ChipInit();
}

// ---------------------------------------------------------------------------
// MIDI
// ---------------------------------------------------------------------------

void CChipsCore::ShortMessage(uint32_t nMessage)
{
	const uint8_t nStatus = nMessage & 0xFF;
	const uint8_t nData1 = (nMessage >> 8) & 0x7F;
	const uint8_t nData2 = (nMessage >> 16) & 0x7F;
	const uint8_t nChannel = nStatus & 0x0F;

	if (nStatus == 0xFF) // system reset
	{
		AllSoundOff();
		ResetChannels();
		return;
	}

	switch (nStatus & 0xF0)
	{
		case 0x80: NoteOff(nChannel, nData1); break;
		case 0x90:
			if (nData2)
				NoteOn(nChannel, nData1, nData2);
			else
				NoteOff(nChannel, nData1);
			break;
		case 0xB0: ControlChange(nChannel, nData1, nData2); break;
		case 0xC0: SetProgram(nChannel, nData1); break;
		case 0xE0: m_Channels[nChannel].nBend = ((nData2 << 7) | nData1) - 8192; break;
		default: break;
	}
}

void CChipsCore::ControlChange(uint8_t nChannel, uint8_t nCC, uint8_t nValue)
{
	TMidiChannel& Channel = m_Channels[nChannel];
	switch (nCC)
	{
		case 1: Channel.nModulation = nValue; break;
		case 7: Channel.nVolume = nValue; break;
		case 10: Channel.nPan = nValue; break;
		case 11: Channel.nExpression = nValue; break;
		case 64:
			Channel.bSustain = nValue >= 64;
			if (!Channel.bSustain)
				for (TVoice& Voice : m_Voices)
					if (Voice.Stage != Idle && Voice.bSustained && Voice.nMidiChannel == nChannel)
					{
						Voice.bSustained = false;
						ReleaseVoice(Voice);
					}
			break;
		case 120: // all sound off
			for (TVoice& Voice : m_Voices)
				if (Voice.nMidiChannel == nChannel)
					Voice.Stage = Idle;
			Channel.nHeld = 0;
			break;
		case 121: // reset all controllers
			Channel.nModulation = 0;
			Channel.nExpression = 127;
			Channel.nBend = 0;
			Channel.bSustain = false;
			break;
		case 123: // all notes off
			Channel.nHeld = 0;
			for (TVoice& Voice : m_Voices)
				if (Voice.Stage != Idle && !Voice.bDrum && Voice.nMidiChannel == nChannel)
					ReleaseVoice(Voice);
			break;
		default: break;
	}
}

void CChipsCore::NoteOn(uint8_t nChannel, uint8_t nNote, uint8_t nVelocity)
{
	TMidiChannel& Channel = m_Channels[nChannel];
	bool bHeld = false;
	for (unsigned i = 0; i < Channel.nHeld; ++i)
		bHeld |= Channel.Held[i] == nNote;
	if (!bHeld && Channel.nHeld < sizeof(Channel.Held))
		Channel.Held[Channel.nHeld++] = nNote;

	const TPreset* pPreset = PresetFor(nChannel);
	if (nChannel == 9 || pPreset->nTimbre == TDrums)
	{
		DrumOn(nChannel, nNote, nVelocity);
		return;
	}

	int nVoice = -1;
	if (pPreset->nArp == ArpChord)
	{
		// arpeggio akordu: další nota se jen přidá k drženým
		for (TVoice& Voice : m_Voices)
			if (Voice.bChordArp && Voice.nMidiChannel == nChannel && Voice.Stage >= Attack && Voice.Stage < Release)
				return;
	}
	else
	{
		// stejná nota znovu: stejný kanál čipu
		for (unsigned i = 0; i < GetChannelCount(); ++i)
			if (m_Voices[i].Stage != Idle && !m_Voices[i].bDrum && !m_Voices[i].bEcho && !m_Voices[i].bChordArp &&
			    m_Voices[i].nMidiChannel == nChannel && m_Voices[i].nNote == nNote)
				nVoice = static_cast<int>(i);
	}

	if (nVoice < 0)
		nVoice = AllocateVoice(pPreset->nTimbre, false);
	if (nVoice < 0)
		return;
	StartVoice(nVoice, nChannel, nNote, nVelocity, pPreset);
	m_Voices[nVoice].bChordArp = pPreset->nArp == ArpChord;
	if (m_nChip == SAA1099 && IsHwTimbre(pPreset->nTimbre))
		m_Voices[nVoice - 1].Stage = Idle; // kanál 1 / 4 bude taktem obálky

	// echo: zpožděná tišší kopie na volném kanálu (nekrade)
	if (pPreset->nEchoMs)
	{
		const int nEcho = AllocateVoice(pPreset->nTimbre, true);
		if (nEcho >= 0)
		{
			StartVoice(nEcho, nChannel, nNote, nVelocity, pPreset);
			TVoice& Echo = m_Voices[nEcho];
			Echo.bEcho = true;
			Echo.Stage = Delay;
			Echo.bTrigger = false;
			Echo.nDelayTicks = pPreset->nEchoMs * ControlRate / 1000;
		}
	}
}

void CChipsCore::NoteOff(uint8_t nChannel, uint8_t nNote)
{
	TMidiChannel& Channel = m_Channels[nChannel];
	for (unsigned i = 0; i < Channel.nHeld; ++i)
		if (Channel.Held[i] == nNote)
		{
			std::memmove(&Channel.Held[i], &Channel.Held[i + 1], Channel.nHeld - i - 1);
			--Channel.nHeld;
			break;
		}

	for (unsigned i = 0; i < GetChannelCount(); ++i)
	{
		TVoice& Voice = m_Voices[i];
		if (Voice.Stage == Idle || Voice.bDrum || Voice.nMidiChannel != nChannel)
			continue;
		if (Voice.bChordArp ? Channel.nHeld != 0 : Voice.nNote != nNote)
			continue;

		if (Channel.bSustain)
			Voice.bSustained = true;
		else
			ReleaseVoice(Voice);
	}
}

void CChipsCore::ReleaseVoice(TVoice& Voice)
{
	if (Voice.bEcho)
	{
		// echo skončí o zpoždění později (stejně dlouhé jako originál)
		const unsigned nDelay = Voice.pPreset->nEchoMs * ControlRate / 1000;
		if (Voice.Stage == Delay)
			Voice.nReleaseAt = nDelay > Voice.nDelayTicks ? nDelay - Voice.nDelayTicks : 1;
		else if (!Voice.nReleaseAt)
			Voice.nReleaseAt = Voice.nTicks + nDelay;
		return;
	}

	if (Voice.Stage == Delay)
		Voice.Stage = Idle;
	else if (Voice.Stage >= Attack && Voice.Stage < Release)
	{
		Voice.Stage = Release;
		Voice.nReleaseFrom = Voice.nEnv;
		Voice.bReleaseStart = true;
	}
}

void CChipsCore::DrumOn(uint8_t nChannel, uint8_t nNote, uint8_t nVelocity)
{
	const unsigned nIndex = DrumChannel();
	StartVoice(nIndex, nChannel, nNote, nVelocity, nullptr);
	m_Voices[nIndex].bDrum = true;
	m_Voices[nIndex].nDrum = DrumIndex(nNote);
}

// Kanál pro novou notu: volný (bicí kanál až nakonec), uvolňovaný, nejstarší
int CChipsCore::AllocateVoice(uint8_t nTimbre, bool bForEcho)
{
	const unsigned nChannels = GetChannelCount();
	int nBest = -1;

	for (int nPass = 0; nPass < 2 && nBest < 0; ++nPass)
		for (unsigned i = 0; i < nChannels && nBest < 0; ++i)
			if (Supports(i, nTimbre) && m_Voices[i].Stage == Idle && (nPass == 1 || i != DrumChannel()))
				nBest = static_cast<int>(i);
	if (nBest >= 0 || bForEcho)
		return nBest;

	for (int nPass = 0; nPass < 2 && nBest < 0; ++nPass)
	{
		unsigned nOldest = ~0u;
		for (unsigned i = 0; i < nChannels; ++i)
		{
			const TVoice& Voice = m_Voices[i];
			if (!Supports(i, nTimbre) || (nPass == 0 && Voice.Stage != Release) || Voice.bDrum)
				continue;
			if (Voice.nAge < nOldest)
			{
				nOldest = Voice.nAge;
				nBest = static_cast<int>(i);
			}
		}
	}

	// zbývá jen kanál, kde hrají bicí
	for (unsigned i = 0; i < nChannels && nBest < 0; ++i)
		if (Supports(i, nTimbre))
			nBest = static_cast<int>(i);
	return nBest;
}

void CChipsCore::StartVoice(unsigned nIndex, uint8_t nChannel, uint8_t nNote, uint8_t nVelocity, const TPreset* pPreset)
{
	TVoice& Voice = m_Voices[nIndex];
	std::memset(&Voice, 0, sizeof(Voice));
	Voice.Stage = Attack;
	Voice.bTrigger = true;
	Voice.nMidiChannel = nChannel;
	Voice.nNote = nNote;
	Voice.nVelocity = nVelocity;
	Voice.pPreset = pPreset;
	Voice.nAge = ++m_nAge;
}

// ---------------------------------------------------------------------------
// Takt MIDI vrstvy: obálka, výška, výstup na čip
// ---------------------------------------------------------------------------

void CChipsCore::TickVoice(unsigned nIndex, TOut& Out)
{
	std::memset(&Out, 0, sizeof(Out));
	Out.nPan = 0.5f;

	TVoice& Voice = m_Voices[nIndex];
	if (Voice.Stage == Idle)
		return;
	if (Voice.Stage == Delay)
	{
		if (Voice.nDelayTicks > 1)
		{
			--Voice.nDelayTicks;
			return;
		}
		Voice.Stage = Attack;
		Voice.bTrigger = true;
	}

	const TMidiChannel& Channel = m_Channels[Voice.nMidiChannel];
	const float nVolume = (Channel.nVolume / 127.0f) * (Channel.nVolume / 127.0f) * (Channel.nExpression / 127.0f) *
	                      (Channel.nExpression / 127.0f);
	const float nVelocity = Voice.nVelocity / 127.0f;
	const float nMs = Voice.nTicks * TickMs;

	Out.bTrigger = Voice.bTrigger;
	Out.bRelease = Voice.bReleaseStart;
	Out.nPan = Channel.nPan / 127.0f;
	Voice.bTrigger = false;
	Voice.bReleaseStart = false;
	++Voice.nTicks;

	if (Voice.bDrum)
	{
		const TDrum Drum = DrumFor(Voice.nDrum);
		if (nMs >= Drum.nDecayMs)
		{
			Voice.Stage = Idle;
			return;
		}
		const float nDecay = 1.0f - nMs / Drum.nDecayMs;
		Out.bOn = true;
		Out.bKick = Drum.bKick;
		Out.nTimbre = TTriangle;
		Out.nDecayMs = Drum.nDecayMs;
		Out.nLevel = nDecay * nDecay * Drum.nLevel * nVelocity * nVolume;
		Out.nSustain = Drum.nLevel * nVelocity * nVolume; // počáteční úroveň (hardwarová obálka)
		if (nMs < Drum.nToneMs)
			Out.nFreq = Drum.nF0 * std::pow(Drum.nF1 / Drum.nF0, nMs / Drum.nToneMs);
		else if (Drum.bNoise)
		{
			Out.bNoise = true;
			Out.nNoise = Drum.nNoise;
		}
		else
			Out.nFreq = Drum.nF1;
		return;
	}

	const TPreset& Preset = *Voice.pPreset;

	// echo: konec o zpoždění po originálu
	if (Voice.nReleaseAt && Voice.nTicks >= Voice.nReleaseAt && Voice.Stage < Release)
	{
		Voice.Stage = Release;
		Voice.nReleaseFrom = Voice.nEnv;
		Out.bRelease = true;
	}

	switch (Voice.Stage)
	{
		case Attack:
			Voice.nEnv = Preset.nAttackMs ? Voice.nEnv + TickMs / Preset.nAttackMs : 1.0f;
			if (Voice.nEnv >= 1.0f)
			{
				Voice.nEnv = 1.0f;
				Voice.Stage = Decay;
			}
			break;
		case Decay:
			Voice.nEnv = Preset.nDecayMs ? Voice.nEnv - (1.0f - Preset.nSustain) * TickMs / Preset.nDecayMs : Preset.nSustain;
			if (Voice.nEnv <= Preset.nSustain)
			{
				Voice.nEnv = Preset.nSustain;
				Voice.Stage = Sustain;
			}
			break;
		case Sustain:
			if (Preset.nSustain <= 0.0f)
			{
				Voice.Stage = Idle;
				return;
			}
			break;
		default: // Release
			Voice.nEnv -= Voice.nReleaseFrom * TickMs / (Preset.nReleaseMs ? Preset.nReleaseMs : 1);
			if (Voice.nEnv <= 0.0f)
			{
				Voice.Stage = Idle;
				return;
			}
			break;
	}

	// výška: nota (arpeggio), pitch bend +-2, vibrato (+ modulační kolo), sweep
	float nNote = Voice.nNote;
	const unsigned nStep = Voice.nTicks / ArpTicks;
	switch (Preset.nArp)
	{
		case ArpChord:
			if (Channel.nHeld)
				Voice.nNote = Channel.Held[nStep % Channel.nHeld];
			nNote = Voice.nNote;
			break;
		case ArpOctave: nNote += (nStep % 2) * 12; break;
		case ArpMajor: nNote += "\0\4\7"[nStep % 3]; break;
		case ArpMinor: nNote += "\0\3\7"[nStep % 3]; break;
		default: break;
	}
	nNote += Channel.nBend * (2.0f / 8192.0f);
	const float nVibDepth = (nMs >= Preset.nVibDelayMs ? Preset.nVibDepth : 0.0f) + Channel.nModulation * (0.5f / 127.0f);
	if (nVibDepth > 0.0f)
		nNote += nVibDepth * std::sin(6.2831853f * (Preset.nVibRate > 0.0f ? Preset.nVibRate : 5.5f) * nMs / 1000.0f);
	if (Preset.nSweepMs && nMs < Preset.nSweepMs)
		nNote += Preset.nSweepSemis * (1.0f - nMs / Preset.nSweepMs);

	const float nPeak = nVelocity * nVolume * (Voice.bEcho ? Preset.nEchoLevel : 1.0f);
	Out.bOn = true;
	Out.nTimbre = Preset.nTimbre;
	Out.nFreq = 440.0f * std::pow(2.0f, (nNote - 69.0f) / 12.0f);
	Out.nLevel = Voice.nEnv * nPeak;
	Out.nDecayMs = Preset.nDecayMs;
	Out.nSustain = nPeak; // počáteční úroveň pro hardwarovou obálku (Game Boy)
	Out.nReleaseMs = Preset.nReleaseMs;
	Out.bReleased = Voice.Stage == Release;
	Out.nHwEnvMs = Preset.nAttackMs ? Preset.nAttackMs : Preset.nDecayMs;
	if (Preset.nSustain >= 0.5f || !Preset.nDecayMs)
		Out.nDecayMs = 0.0f; // Game Boy: obálka čipu stojí
}

void CChipsCore::ControlTick()
{
	for (unsigned i = 0; i < GetChannelCount(); ++i)
	{
		TOut Out;
		TickVoice(i, Out);
		Apply(i, Out);
		m_bWasOn[i] = Out.bOn;
	}
}

void CChipsCore::Render(float* pOut, size_t nFrames)
{
	while (nFrames)
	{
		if (m_nTickLeft < 256)
		{
			ControlTick();
			m_nTickLeft += m_nTickStep;
		}

		size_t nCount = m_nTickLeft >> 8;
		if (nCount > nFrames)
			nCount = nFrames;
		if (nCount > sizeof(m_Buffer) / sizeof(m_Buffer[0]) / 2)
			nCount = sizeof(m_Buffer) / sizeof(m_Buffer[0]) / 2;

		std::memset(m_Buffer, 0, nCount * 2 * sizeof(m_Buffer[0]));
		m_pChip->render(m_Buffer, static_cast<int>(nCount));

		for (size_t i = 0; i < nCount * 2; ++i)
		{
			// odstranění stejnosměrné složky (horní propust 20 Hz)
			const unsigned c = i & 1;
			const float x = m_Buffer[i] * m_nScale;
			const float y = x - m_nDcX[c] + m_nDcR * m_nDcY[c];
			m_nDcX[c] = x;
			m_nDcY[c] = y;
			pOut[i] = y;
		}

		pOut += nCount * 2;
		nFrames -= nCount;
		m_nTickLeft -= static_cast<uint32_t>(nCount) << 8;
	}
}

// ---------------------------------------------------------------------------
// Ovladače čipů
// ---------------------------------------------------------------------------

void CChipsCore::Write(uint32_t nReg, uint8_t nValue)
{
	m_pChip->write(nReg, nValue);
	if (nReg < ShadowSize)
		m_Shadow[nReg] = nValue;
}

void CChipsCore::WriteIfChanged(uint32_t nReg, uint8_t nValue)
{
	if (nReg >= ShadowSize || m_Shadow[nReg] != nValue)
		Write(nReg, nValue);
}

void CChipsCore::ChipInit()
{
	m_pChip->reset();
	m_pChip->setRate(m_nSampleRate);
	for (uint16_t& nValue : m_Shadow)
		nValue = 0xFFFF;
	std::memset(m_WaveTimbre, 0xFF, sizeof(m_WaveTimbre));
	std::memset(m_bWasOn, 0, sizeof(m_bWasOn));
	m_nMixer = 0;
	m_nNoiseMask = 0;
	m_nTickLeft = 0;

	switch (m_nChip)
	{
		case AY8910:
		case YM2149:
			static_cast<ChipAy8910*>(m_pChip)->setStereo(ChipAy8910::STEREO_MONO);
			m_nMixer = 0x3F; // tón i šum vypnuté
			Write(7, m_nMixer);
			for (unsigned i = 0; i < 3; ++i)
				Write(8 + i, 0);
			break;

		case SN76489:
			// původní TI SN76489: šum 15 bitů, odbočky 0 a 1
			static_cast<ChipSn76489*>(m_pChip)->setVariant(0x0003, 15, 0);
			for (unsigned i = 0; i < 4; ++i)
				Write(0, 0x90 | (i << 5) | 0x0F);
			break;

		case SAA1099:
			Write(0x1C, 0x02); // reset generátorů
			Write(0x1C, 0x01); // výstup zapnutý
			Write(0x14, 0);
			Write(0x15, 0);
			Write(0x16, 0);
			Write(0x18, 0);
			Write(0x19, 0);
			for (unsigned i = 0; i < 6; ++i)
				Write(i, 0);
			break;

		case Pokey:
			// kanály 1+2 a 3+4 spojené do 16 bitů s taktem 1,79 MHz
			Write(8, 0x78);
			for (unsigned i = 0; i < 8; ++i)
				Write(i, 0);
			break;

		case NesApu:
		case NesVrc6:
		case NesN163:
		case NesFds:
		case NesMmc5:
		{
			Write(0x15, 0x0F);
			Write(0x17, 0x40);
			Write(0x00, 0x30);
			Write(0x04, 0x30);
			Write(0x01, 0x08); // sweep vypnutý (negace: cíl nikdy > $7FF)
			Write(0x05, 0x08);
			Write(0x08, 0x80);
			Write(0x0C, 0x30);
			Write(0x11, 0x40); // výchozí úroveň DMC

			// vzorek kopáku: klesající sinus 110 -> 45 Hz, kódovaný jako 1bitová delta
			uint8_t Sample[DmcBytes];
			const float nRate = 1789772.0f / 54.0f; // DMC rychlost 15
			int nLevel = 64;
			float nPhase = 0.0f;
			for (size_t i = 0; i < DmcBytes * 8; ++i)
			{
				const float t = i / nRate;
				nPhase += 6.2831853f * (45.0f + 65.0f * std::exp(-t / 0.03f)) / nRate;
				const float nTarget = 64.0f + 60.0f * std::exp(-t / 0.06f) * std::sin(nPhase);
				const bool bUp = nTarget > nLevel;
				if (bUp)
					nLevel = nLevel <= 125 ? nLevel + 2 : nLevel;
				else
					nLevel = nLevel >= 2 ? nLevel - 2 : nLevel;
				if (i % 8 == 0)
					Sample[i / 8] = 0;
				Sample[i / 8] |= static_cast<uint8_t>(bUp) << (i % 8);
			}
			m_pChip->writeMemory(0, 0xC000, Sample, DmcBytes);

			if (m_nChip == NesN163)
			{
				// sada vln v RAM od adresy 0: 16 vzorků po 4 bitech (8 B) na vlnu, nižší nibble první
				for (unsigned w = 0; w < sizeof(N163Waves); ++w)
					for (unsigned i = 0; i < 8; ++i)
						Write(0x100 + w * 8 + i, static_cast<uint8_t>(WaveLevel(N163Waves[w], 2 * i, 16, 15) |
						                                              WaveLevel(N163Waves[w], 2 * i + 1, 16, 15) << 4));
				Write(0x17F, 0x70); // 8 kanálů
			}
			else if (m_nChip == NesFds)
			{
				Write(0x189, 0x00); // hlavní hlasitost ×1, zápis vlny zakázán
				Write(0x180, 0x80); // přímý zisk 0
				Write(0x184, 0x80);
				Write(0x183, 0x80); // vlna stojí
				Write(0x187, 0x80); // modulátor stojí (zápis tabulky)
				// tabulka modulátoru: čítač jako trojúhelník ±32 (každá položka platí dvakrát):
				// 0 = nulování (kód 4, střed modulace nezávisí na fázi tabulky), 1–8 +2,
				// 9–24 −2, 25–30 +2, 31 +4 (cyklus končí zase na nule)
				for (unsigned i = 0; i < 32; ++i)
					Write(0x188, i == 0 ? 4 : (i <= 8 ? 2 : (i <= 24 ? 6 : (i <= 30 ? 2 : 3))));
				Write(0x185, 0);
			}
			else if (m_nChip == NesMmc5)
			{
				Write(0x115, 0x03);
				Write(0x100, 0x30);
				Write(0x104, 0x30);
			}
			break;
		}

		case GameBoy:
			Write(0x16, 0x80); // NR52 zapnuto
			Write(0x14, 0x77); // NR50 hlavní hlasitost
			Write(0x15, 0xFF); // NR51 všechny kanály do obou stran
			Write(0x00, 0x00); // NR10 sweep vypnutý
			break;

		case SCC:
			Write(0x300, 0);
			break;

		case HuC6280:
			Write(1, 0xFF);
			for (unsigned i = 0; i < 6; ++i)
			{
				Write(0, i);
				Write(4, 0);
				Write(5, 0xFF);
				Write(7, 0);
			}
			break;

		case WonderSwan:
			Write(0x90, 0);
			Write(0x8E, 0x10); // šum: LFSR zapnutý, odbočka 14 (nejdelší)
			break;

		case VirtualBoy:
			// 5 pevných vln po 32 vzorcích 6 bitů (vlny se smí psát jen při stojících kanálech)
			for (unsigned w = 0; w < sizeof(VsuWaves); ++w)
				for (unsigned i = 0; i < 32; ++i)
					Write(0x100 + w * 32 + i, static_cast<uint8_t>(WaveLevel(VsuWaves[w], i, 32, 63)));
			for (unsigned i = 0; i < 6; ++i)
				Write(i * 8, 0);
			break;

		case Lynx:
			Write(0x24, 0xFF); // útlum ATTEN pro všechny kanály a strany
			Write(0x30, 0x00);
			for (unsigned i = 0; i < 4; ++i)
			{
				Write(i * 8, 0);
				Write(i * 8 + 5, 0x18); // reload + počítání, 1 MHz
			}
			break;

		case Msm5232:
			// obě skupiny jako MSM Organ (bicí na kanálu 7 hrají přes registraci skupiny 2)
			for (unsigned g = 0; g < 2; ++g)
			{
				Write(0x08 + g, MsmVoices[0].nAttack);
				Write(0x0A + g, MsmVoices[0].nDecay);
				Write(0x0C + g, MsmVoices[0].nControl);
			}
			for (unsigned i = 0; i < 8; ++i)
				Write(i, 0x00);
			break;

		case X1010:
			// vlny 128 B se znaménkem (0x1000 + slot · 128); obálka kanálu = tabulka ch + 1,
			// krok obálky 0 → platí jen její první bajt (hlasitost L / P z MIDI vrstvy)
			for (unsigned w = 0; w <= ArcadeNoiseSlot; ++w)
				for (unsigned i = 0; i < 128; ++i)
				{
					float x;
					if (w == ArcadeNoiseSlot)
					{
						m_nNoiseLfsr = m_nNoiseLfsr * 1103515245u + 12345u;
						x = static_cast<int>((m_nNoiseLfsr >> 16) & 0xFF) / 128.0f - 1.0f;
					}
					else
						x = WaveSample(ArcadeWaves[w], i, 128);
					Write(0x1000 + w * 128 + i, static_cast<uint8_t>(static_cast<int8_t>(ClampInt(static_cast<int>(x * 127.0f), -128, 127))));
				}
			for (unsigned i = 0; i < 16; ++i)
			{
				Write(i * 8, 0);
				Write(i * 8 + 4, 0);
				Write(i * 8 + 5, static_cast<uint8_t>(i + 1));
				Write((i + 1) * 128, 0);
			}
			break;

		case Es5503:
			// vlny 256 B (stránky 0–6), šum 8 KB od 0x2000; nula v datech oscilátor zastaví
			for (unsigned w = 0; w < ArcadeNoiseSlot; ++w)
				for (unsigned i = 0; i < 256; ++i)
					Write(0x10000 + w * 256 + i, static_cast<uint8_t>(1 + WaveLevel(ArcadeWaves[w], i, 256, 254)));
			for (unsigned i = 0; i < 8192; ++i)
			{
				m_nNoiseLfsr = m_nNoiseLfsr * 1103515245u + 12345u;
				Write(0x12000 + i, static_cast<uint8_t>(1 + ((m_nNoiseLfsr >> 16) % 255)));
			}
			for (unsigned i = 0; i < 32; ++i)
			{
				Write(0xA0 + i, 0x01);
				Write(0x40 + i, 0);
			}
			Write(0xE1, 62); // 32 oscilátorů jako Apple IIGS (26,3 kHz)
			break;

		case Rf5c164:
		{
			// vlny 256 vzorků od 0x200 · slot, za každou 0xFF (konec → smyčka); šum 8 KB od 0x8000
			auto Sample = [](float x) {
				const int n = ClampInt(static_cast<int>(x * 126.0f + (x < 0 ? -0.5f : 0.5f)), -126, 126);
				return static_cast<uint8_t>(n >= 0 ? 0x80 | n : -n);
			};
			for (unsigned w = 0; w < ArcadeNoiseSlot; ++w)
			{
				for (unsigned i = 0; i < 256; ++i)
					Write(0x10000 + w * 0x200 + i, Sample(WaveSample(ArcadeWaves[w], i, 256)));
				Write(0x10000 + w * 0x200 + 256, 0xFF);
			}
			for (unsigned i = 0; i < 8192; ++i)
			{
				m_nNoiseLfsr = m_nNoiseLfsr * 1103515245u + 12345u;
				Write(0x18000 + i, Sample(static_cast<int>((m_nNoiseLfsr >> 16) & 0xFF) / 128.0f - 1.0f));
			}
			Write(0x18000 + 8192, 0xFF);
			m_nMixer = 0xFF;
			Write(0x41, m_nMixer); // všechny kanály vypnuté
			Write(0x40, 0x80);
			break;
		}

		default: // K005289: PROM 2 × 8 vln po 32 vzorcích 4 bity, vlna 7 = šum
			for (unsigned c = 0; c < 2; ++c)
				for (unsigned w = 0; w <= ArcadeNoiseSlot; ++w)
					for (unsigned i = 0; i < 32; ++i)
					{
						int n;
						if (w == ArcadeNoiseSlot)
						{
							m_nNoiseLfsr = m_nNoiseLfsr * 1103515245u + 12345u;
							n = static_cast<int>((m_nNoiseLfsr >> 16) & 15);
						}
						else
							n = WaveLevel(ArcadeWaves[w], i, 32, 15);
						Write(0x1000 + c * 256 + w * 32 + i, static_cast<uint8_t>(n));
					}
			Write(0, 0);
			Write(1, 0);
			break;
	}
}

void CChipsCore::Apply(unsigned nChannel, const TOut& Out)
{
	switch (m_nChip)
	{
		case AY8910:
		case YM2149: ApplyAY(nChannel, Out); break;
		case SN76489: ApplySN(nChannel, Out); break;
		case SAA1099: ApplySAA(nChannel, Out); break;
		case Pokey: ApplyPokey(nChannel, Out); break;
		case NesApu: ApplyNes(nChannel, Out); break;
		case GameBoy: ApplyGB(nChannel, Out); break;
		case SCC: ApplySCC(nChannel, Out); break;
		case HuC6280: ApplyHuC(nChannel, Out); break;
		case NesVrc6:
		case NesN163:
		case NesFds:
		case NesMmc5:
			if (nChannel < 4)
				ApplyNes(nChannel, Out);
			else if (m_nChip == NesVrc6)
				ApplyVrc6(nChannel - 4, Out);
			else if (m_nChip == NesN163)
				ApplyN163(nChannel - 4, Out);
			else if (m_nChip == NesFds)
				ApplyFds(Out);
			else
				ApplyMmc5(nChannel - 4, Out);
			break;
		case WonderSwan: ApplyWS(nChannel, Out); break;
		case VirtualBoy: ApplyVsu(nChannel, Out); break;
		case Lynx: ApplyLynx(nChannel, Out); break;
		case Msm5232: ApplyMsm(nChannel, Out); break;
		case X1010: ApplyX1010(nChannel, Out); break;
		case Es5503: ApplyEs5503(nChannel, Out); break;
		case Rf5c164: ApplyRf5c(nChannel, Out); break;
		default: ApplyK005289(nChannel, Out); break;
	}
}

// Vlna 32 vzorků do kanálu čipu (SCC, HuC6280, Game Boy)
void CChipsCore::LoadWave(unsigned nChannel, uint8_t nTimbre)
{
	m_WaveTimbre[nChannel] = nTimbre;
	if (m_nChip == SCC)
	{
		for (unsigned i = 0; i < 32; ++i)
		{
			float x;
			if (nTimbre == TNoiseWave)
			{
				m_nNoiseLfsr = m_nNoiseLfsr * 1103515245u + 12345u;
				x = static_cast<int>((m_nNoiseLfsr >> 16) & 0xFF) / 128.0f - 1.0f;
			}
			else
				x = WaveSample(nTimbre, i);
			// port 4 = vlny SCC+ (každý kanál vlastní, viz README)
			Write(0x400 + nChannel * 32 + i, static_cast<uint8_t>(static_cast<int8_t>(ClampInt(static_cast<int>(x * 127.0f), -128, 127))));
		}
	}
	else if (m_nChip == HuC6280)
	{
		// zápis vlny jen do vypnutého kanálu; DDA bez zapnutí vynuluje index
		Write(0, nChannel);
		Write(4, 0x40);
		Write(4, 0x00);
		for (unsigned i = 0; i < 32; ++i)
			Write(6, static_cast<uint8_t>(ClampInt(static_cast<int>((WaveSample(nTimbre, i) + 1.0f) * 15.5f), 0, 31)));
		m_Shadow[0x10 + nChannel] = 0xFFFF; // řízení kanálu znovu zapsat
	}
	else if (m_nChip == GameBoy)
	{
		Write(0x0A, 0x00); // NR30: DAC vypnutý při zápisu vlny
		for (unsigned i = 0; i < 16; ++i)
		{
			const int a = ClampInt(static_cast<int>((WaveSample(nTimbre, 2 * i) + 1.0f) * 7.5f + 0.5f), 0, 15);
			const int b = ClampInt(static_cast<int>((WaveSample(nTimbre, 2 * i + 1) + 1.0f) * 7.5f + 0.5f), 0, 15);
			Write(0x20 + i, static_cast<uint8_t>((a << 4) | b));
		}
		Write(0x0A, 0x80);
	}
	else if (m_nChip == NesFds)
	{
		// 64 vzorků po 6 bitech; při zápisu čip drží výstup
		Write(0x189, 0x80);
		for (unsigned i = 0; i < 64; ++i)
			Write(0x140 + i, static_cast<uint8_t>(WaveLevel(nTimbre, i, 64, 63)));
		Write(0x189, 0x00);
	}
	else if (m_nChip == WonderSwan)
	{
		// 32 vzorků po 4 bitech (16 B na kanál), nižší nibble = dřívější vzorek
		for (unsigned i = 0; i < 16; ++i)
			Write(nChannel * 16 + i, static_cast<uint8_t>(WaveLevel(nTimbre, 2 * i, 32, 15) | WaveLevel(nTimbre, 2 * i + 1, 32, 15) << 4));
	}
}

// AY-3-8910 / YM2149: 3 kanály, šum a obálka sdílené
void CChipsCore::ApplyAY(unsigned nChannel, const TOut& Out)
{
	const bool bBuzz = Out.nTimbre == TBuzzSaw || Out.nTimbre == TBuzzTri;
	const bool bTone = Out.bOn && Out.nFreq > 0.0f && !bBuzz;
	const bool bNoise = Out.bOn && Out.bNoise;

	m_nMixer = static_cast<uint8_t>((m_nMixer & ~(9u << nChannel)) | (bTone ? 0 : 1u << nChannel) | (bNoise ? 0 : 8u << nChannel));
	WriteIfChanged(7, m_nMixer);

	if (Out.nFreq > 0.0f)
	{
		const int nPeriod = ClampInt(static_cast<int>(m_nClock / (16.0f * Out.nFreq) + 0.5f), 1, 4095);
		WriteIfChanged(2 * nChannel, nPeriod & 0xFF);
		WriteIfChanged(2 * nChannel + 1, nPeriod >> 8);
	}
	if (bNoise)
		WriteIfChanged(6, static_cast<uint8_t>(ClampInt(static_cast<int>(31.0f - Out.nNoise * 30.0f), 1, 31)));

	if (Out.bOn && bBuzz)
	{
		// obálka jako vlna: pila 16 kroků po 16*E taktech, trojúhelník dvojnásobek
		const float nSteps = Out.nTimbre == TBuzzSaw ? 256.0f : 512.0f;
		const int nPeriod = ClampInt(static_cast<int>(m_nClock / (nSteps * Out.nFreq) + 0.5f), 1, 0xFFFF);
		WriteIfChanged(11, nPeriod & 0xFF);
		WriteIfChanged(12, nPeriod >> 8);
		if (Out.bTrigger)
			Write(13, Out.nTimbre == TBuzzSaw ? 0x08 : 0x0A);
		WriteIfChanged(8 + nChannel, Out.nLevel > 0.05f ? 0x10 : 0);
	}
	else if (Out.bOn && IsHwTimbre(Out.nTimbre) && !Out.bReleased)
	{
		// obálka čipu řídí hlasitost (plná, bez velocity): 16 kroků za 256*E taktů
		const int nPeriod = ClampInt(static_cast<int>(Out.nHwEnvMs / 1000.0f * m_nClock / 256.0f + 0.5f), 1, 0xFFFF);
		WriteIfChanged(11, nPeriod & 0xFF);
		WriteIfChanged(12, nPeriod >> 8);
		if (Out.bTrigger)
			Write(13, Out.nTimbre == THwDecay ? 0x09 : (Out.nTimbre == THwRepeat ? 0x08 : 0x0D));
		WriteIfChanged(8 + nChannel, 0x10);
	}
	else // softwarová obálka (i uvolnění presetů s obálkou čipu)
		WriteIfChanged(8 + nChannel, Out.bOn ? LogSteps(Out.nLevel, 3.0f, 15) : 0);
}

// SN76489: 3 tóny (10bitová perioda) + šum, útlum po 2 dB
void CChipsCore::ApplySN(unsigned nChannel, const TOut& Out)
{
	const int nAtten = Out.bOn ? 15 - LogSteps(Out.nLevel, 2.0f, 15) : 15;
	if (nChannel < 3)
	{
		if (Out.bOn && Out.nFreq > 0.0f)
		{
			int nPeriod = static_cast<int>(m_nClock / (32.0f * Out.nFreq) + 0.5f);
			while (nPeriod > 1023) // pod rozsahem čipu (A2): o oktávu výš
				nPeriod >>= 1;
			nPeriod = ClampInt(nPeriod, 1, 1023);
			if (m_Shadow[0x100 + nChannel] != nPeriod)
			{
				m_pChip->write(0, static_cast<uint8_t>(0x80 | (nChannel << 5) | (nPeriod & 0x0F)));
				m_pChip->write(0, static_cast<uint8_t>((nPeriod >> 4) & 0x3F));
				m_Shadow[0x100 + nChannel] = static_cast<uint16_t>(nPeriod);
			}
		}
	}
	else if (Out.bOn)
	{
		// šum: bílý (bit 2) s rychlostí podle výšky; tónová část bicích = periodický šum
		uint8_t nControl;
		if (Out.bNoise)
			nControl = 4 | (Out.nNoise > 0.66f ? 0 : (Out.nNoise > 0.33f ? 1 : 2));
		else
			nControl = Out.nFreq > 120.0f ? 1 : 2;
		if (Out.bTrigger || m_Shadow[0x108] != nControl)
		{
			m_pChip->write(0, static_cast<uint8_t>(0xE0 | nControl)); // zápis vynuluje LFSR
			m_Shadow[0x108] = nControl;
		}
	}

	if (m_Shadow[0x110 + nChannel] != nAtten)
	{
		m_pChip->write(0, static_cast<uint8_t>(0x90 | (nChannel << 5) | nAtten));
		m_Shadow[0x110 + nChannel] = static_cast<uint16_t>(nAtten);
	}
}

// SAA1099: 6 kanálů, oktáva + 8bitová frekvence, hlasitost L/P, 2 šumy
void CChipsCore::ApplySAA(unsigned nChannel, const TOut& Out)
{
	const bool bTone = Out.bOn && Out.nFreq > 0.0f;
	const bool bNoise = Out.bOn && Out.bNoise;
	const bool bHwEnv = Out.bOn && IsHwTimbre(Out.nTimbre) && !Out.bReleased;

	// f = clock * 2^okt / (512 * (511 - n)): oktáva, kde 256 <= clock * 2^okt / (512 f) <= 511
	auto SetFreq = [this](unsigned nCh, float nFreq)
	{
		int nOctave = 0;
		float x = m_nClock / (512.0f * nFreq);
		while (x < 256.0f && nOctave < 7)
		{
			x *= 2.0f;
			++nOctave;
		}
		const int n = ClampInt(511 - static_cast<int>(x + 0.5f), 0, 255);
		WriteIfChanged(0x08 + nCh, static_cast<uint8_t>(n));
		const uint32_t nReg = 0x10 + nCh / 2;
		const uint8_t nOld = m_Shadow[nReg] == 0xFFFF ? 0 : static_cast<uint8_t>(m_Shadow[nReg]);
		const uint8_t nNew = (nCh & 1) ? (nOld & 0x0F) | (nOctave << 4) : (nOld & 0xF0) | nOctave;
		WriteIfChanged(nReg, nNew);
	};
	if (bTone)
		SetFreq(nChannel, Out.nFreq);

	if (nChannel == 2 || nChannel == 5)
	{
		// obálka kanálu 2 / 5: krok při každém překlopení kanálu 1 / 4 (ten mlčí),
		// 16 kroků = 8 period -> f = 8 / doba (nejpomaleji asi 0,26 s)
		uint8_t nEnv = 0;
		if (bHwEnv)
		{
			nEnv = Out.nTimbre == THwRepeat ? 0x86 : 0x84;
			SetFreq(nChannel - 1, 8000.0f / Out.nHwEnvMs);
		}
		const uint32_t nReg = 0x18 + nChannel / 3;
		if (Out.bTrigger && nEnv)
			Write(nReg, nEnv); // zápis spustí obálku od začátku
		else
			WriteIfChanged(nReg, nEnv);
	}
	if (bNoise)
	{
		const unsigned nShift = nChannel / 3 * 4;
		const uint8_t nRate = Out.nNoise > 0.66f ? 0 : (Out.nNoise > 0.33f ? 1 : 2);
		const uint8_t nOld = m_Shadow[0x16] == 0xFFFF ? 0 : static_cast<uint8_t>(m_Shadow[0x16]);
		WriteIfChanged(0x16, static_cast<uint8_t>((nOld & ~(3u << nShift)) | (nRate << nShift)));
	}

	m_nMixer = static_cast<uint8_t>((m_nMixer & ~(1u << nChannel)) | (bTone ? 1u << nChannel : 0));
	m_nNoiseMask = static_cast<uint8_t>((m_nNoiseMask & ~(1u << nChannel)) | (bNoise ? 1u << nChannel : 0));
	WriteIfChanged(0x14, m_nMixer);
	WriteIfChanged(0x15, m_nNoiseMask);

	const float nLeft = Out.nPan < 0.5f ? 1.0f : 2.0f * (1.0f - Out.nPan);
	const float nRight = Out.nPan > 0.5f ? 1.0f : 2.0f * Out.nPan;
	const float nLevel = bHwEnv ? Out.nSustain : Out.nLevel; // s obálkou čipu bez softwarové obálky
	const int nL = Out.bOn ? LinSteps(nLevel * nLeft, 15) : 0;
	const int nR = Out.bOn ? LinSteps(nLevel * nRight, 15) : 0;
	WriteIfChanged(nChannel, static_cast<uint8_t>((nR << 4) | nL));
}

// POKEY: 2 hlasy = dvojice kanálů spojené do 16 bitů (1,79 MHz), zkreslení AUDC
void CChipsCore::ApplyPokey(unsigned nChannel, const TOut& Out)
{
	const uint32_t nF = nChannel * 4; // AUDF1 / AUDF3 (dolní bajt), +2 horní, +3 AUDC výstupu
	WriteIfChanged(nF + 1, 0);        // nižší kanál dvojice mlčí
	if (!Out.bOn)
	{
		WriteIfChanged(nF + 3, 0);
		return;
	}

	uint8_t nDistortion = 0xA0; // čistý tón
	int nDivider;               // takty na přetečení čítače (AUDF16 + 7)
	if (Out.bNoise)
	{
		nDistortion = 0x80; // 17bitový polynom = bílý šum
		nDivider = static_cast<int>(8.0f * std::pow(2.0f, (1.0f - Out.nNoise) * 7.0f));
	}
	else if (Out.nTimbre == TPoly4)
	{
		// výstup = 4bitový polynom (perioda 15 přetečení), dělič nesoudělný s 15
		nDistortion = 0xC0;
		nDivider = static_cast<int>(m_nClock / (15.0f * Out.nFreq) + 0.5f);
		while (nDivider % 3 == 0 || nDivider % 5 == 0)
			++nDivider;
	}
	else if (Out.nTimbre == TPoly5)
	{
		// překlápění hradlované 5bitovým polynomem (perioda 31 přetečení)
		nDistortion = 0x20;
		nDivider = static_cast<int>(m_nClock / (31.0f * Out.nFreq) + 0.5f);
		if (nDivider % 31 == 0)
			++nDivider;
	}
	else
		nDivider = static_cast<int>(m_nClock / (2.0f * Out.nFreq) + 0.5f);

	const int nValue = ClampInt(nDivider - 7, 0, 0xFFFF);
	WriteIfChanged(nF, nValue & 0xFF);
	WriteIfChanged(nF + 2, nValue >> 8);
	WriteIfChanged(nF + 3, static_cast<uint8_t>(nDistortion | LinSteps(Out.nLevel, 15)));
}

// NES APU: 2 pulzy, trojúhelník, šum (+ DMC kopák)
void CChipsCore::ApplyNes(unsigned nChannel, const TOut& Out)
{
	if (nChannel < 2)
	{
		const uint32_t nBase = nChannel * 4;
		if (!Out.bOn)
		{
			WriteIfChanged(nBase, 0x30);
			return;
		}
		const uint8_t nDuty = Out.nTimbre == TPulse12 ? 0 : (Out.nTimbre == TPulse25 ? 1 : 2);
		uint8_t nLength = 0xF8; // délkový čítač stojí (bit 5 v $4000)
		if (IsHwTimbre(Out.nTimbre) && !Out.bReleased)
		{
			// obálka APU (plná hlasitost, bez velocity): 16 kroků po (V+1)/240 s,
			// bit 5 = opakování; bez opakování běží délkový čítač -> nejdelší (254)
			const int nV = ClampInt(static_cast<int>(Out.nHwEnvMs * 240.0f / 16000.0f - 0.5f), 0, 15);
			const bool bRepeat = Out.nTimbre == THwRepeat;
			WriteIfChanged(nBase, static_cast<uint8_t>((nDuty << 6) | (bRepeat ? 0x20 : 0) | nV));
			nLength = bRepeat ? 0xF8 : 0x08;
		}
		else
			WriteIfChanged(nBase, static_cast<uint8_t>((nDuty << 6) | 0x30 | LinSteps(Out.nLevel, 15)));
		const int nTimer = ClampInt(static_cast<int>(m_nClock / (16.0f * Out.nFreq) - 0.5f), 8, 2047);
		WriteIfChanged(nBase + 2, nTimer & 0xFF);
		// $4003 restartuje fázi (a obálku): jen při novém tónu nebo změně horních bitů
		if (Out.bTrigger || !m_bWasOn[nChannel] || m_Shadow[nBase + 3] != (nLength | (nTimer >> 8)))
			Write(nBase + 3, static_cast<uint8_t>(nLength | (nTimer >> 8)));
	}
	else if (nChannel == 2)
	{
		// trojúhelník nemá hlasitost: jen zapnuto / vypnuto lineárním čítačem
		if (!Out.bOn || Out.nLevel < 0.02f)
		{
			WriteIfChanged(0x08, 0x80);
			return;
		}
		WriteIfChanged(0x08, 0xFF);
		const int nTimer = ClampInt(static_cast<int>(m_nClock / (32.0f * Out.nFreq) - 0.5f), 2, 2047);
		WriteIfChanged(0x0A, nTimer & 0xFF);
		if (Out.bTrigger || !m_bWasOn[nChannel] || m_Shadow[0x0B] != (0xF8 | (nTimer >> 8)))
			Write(0x0B, static_cast<uint8_t>(0xF8 | (nTimer >> 8)));
	}
	else
	{
		if (Out.bOn && Out.bKick && Out.bTrigger)
		{
			// kopák: vzorek DMC od $C000 (rychlost 15, bez smyčky)
			Write(0x15, 0x0F);
			Write(0x10, 0x0F);
			Write(0x12, 0x00);
			Write(0x13, DmcLength);
			Write(0x15, 0x1F);
		}
		if (!Out.bOn)
		{
			WriteIfChanged(0x0C, 0x30);
			return;
		}
		// tónová část bicích: hluboký šum poloviční hlasitosti
		const int nIndex = Out.bNoise ? ClampInt(static_cast<int>((1.0f - Out.nNoise) * 15.0f + 0.5f), 0, 15) : 13;
		const float nLevel = Out.bNoise ? Out.nLevel : Out.nLevel * 0.5f;
		WriteIfChanged(0x0C, static_cast<uint8_t>(0x30 | LinSteps(nLevel, 15)));
		WriteIfChanged(0x0E, static_cast<uint8_t>(nIndex));
		if (Out.bTrigger)
			Write(0x0F, 0xF8);
	}
}

// Game Boy: 2 pulzy a šum s hardwarovou obálkou (hlasitost jen při spuštění), vlna
void CChipsCore::ApplyGB(unsigned nChannel, const TOut& Out)
{
	// perioda obálky (1..7, krok n/64 s) pro dobu od úrovně nVolume k nule
	auto EnvPeriod = [](float nMs, int nVolume) { return ClampInt(static_cast<int>(nMs * 64.0f / 1000.0f / (nVolume ? nVolume : 1) + 0.5f), 1, 7); };

	if (nChannel < 2)
	{
		const uint32_t nBase = nChannel == 0 ? 0x01 : 0x06; // NRx1
		if (!Out.bOn)
		{
			if (m_bWasOn[nChannel])
				Write(nBase + 1, 0); // DAC vypnutý = kanál stojí
			return;
		}
		const int nX = ClampInt(static_cast<int>(2048.0f - 131072.0f / Out.nFreq + 0.5f), 0, 2047);
		if (Out.bTrigger)
		{
			const uint8_t nDuty = Out.nTimbre == TPulse12 ? 0 : (Out.nTimbre == TPulse25 ? 1 : 2);
			const int nVolume = ClampInt(LinSteps(Out.nSustain, 15), 1, 15);
			Write(nBase, static_cast<uint8_t>(nDuty << 6));
			Write(nBase + 1, static_cast<uint8_t>((nVolume << 4) | (Out.nDecayMs > 0.0f ? EnvPeriod(Out.nDecayMs, nVolume) : 0)));
			Write(nBase + 2, nX & 0xFF);
			Write(nBase + 3, static_cast<uint8_t>(0x80 | (nX >> 8)));
		}
		else if (Out.bRelease)
		{
			// uvolnění: znovu spustit s aktuální hlasitostí a obálkou dolů
			const int nVolume = m_pChip->channelLevel(nChannel);
			if (!nVolume || Out.nReleaseMs < 5.0f)
				Write(nBase + 1, 0);
			else
			{
				Write(nBase + 1, static_cast<uint8_t>((nVolume << 4) | EnvPeriod(Out.nReleaseMs, nVolume)));
				Write(nBase + 2, nX & 0xFF);
				Write(nBase + 3, static_cast<uint8_t>(0x80 | (nX >> 8)));
			}
		}
		else
		{
			// změna výšky bez restartu
			WriteIfChanged(nBase + 2, nX & 0xFF);
			WriteIfChanged(nBase + 3, static_cast<uint8_t>(nX >> 8));
		}
	}
	else if (nChannel == 2)
	{
		if (!Out.bOn)
		{
			WriteIfChanged(0x0C, 0); // NR32 ticho
			return;
		}
		const int nX = ClampInt(static_cast<int>(2048.0f - 65536.0f / Out.nFreq + 0.5f), 0, 2047);
		const uint8_t nCode = Out.nLevel > 0.75f ? 1 : (Out.nLevel > 0.37f ? 2 : (Out.nLevel > 0.1f ? 3 : 0));
		WriteIfChanged(0x0C, static_cast<uint8_t>(nCode << 5));
		if (Out.bTrigger)
		{
			if (m_WaveTimbre[2] != Out.nTimbre)
				LoadWave(2, Out.nTimbre);
			Write(0x0D, nX & 0xFF);
			Write(0x0E, static_cast<uint8_t>(0x80 | (nX >> 8)));
		}
		else
		{
			WriteIfChanged(0x0D, nX & 0xFF);
			WriteIfChanged(0x0E, static_cast<uint8_t>(nX >> 8));
		}
	}
	else
	{
		if (!Out.bOn)
		{
			if (m_bWasOn[nChannel])
				Write(0x11, 0);
			return;
		}
		// NR43: f = 524288 / r / 2^(s+1); tónová část bicích = 7bitový LFSR (perioda 127)
		uint8_t nPoly;
		if (Out.bNoise)
			nPoly = static_cast<uint8_t>(ClampInt(static_cast<int>((1.0f - Out.nNoise) * 9.0f + 0.5f), 0, 13) << 4 | 1);
		else
		{
			const int nShift = static_cast<int>(log2(524288.0f / (Out.nFreq * 127.0f)) - 1.0f + 0.5f);
			nPoly = static_cast<uint8_t>(ClampInt(nShift, 0, 13) << 4 | 0x08 | 1);
		}
		WriteIfChanged(0x12, nPoly);
		if (Out.bTrigger)
		{
			const int nVolume = ClampInt(LinSteps(Out.nSustain, 15), 1, 15);
			Write(0x11, static_cast<uint8_t>((nVolume << 4) | EnvPeriod(Out.nDecayMs, nVolume)));
			Write(0x13, 0x80);
		}
	}
}

// Konami SCC: 5 kanálů s vlnou 32 bajtů; šum = náhodná vlna (každý takt nová)
void CChipsCore::ApplySCC(unsigned nChannel, const TOut& Out)
{
	if (Out.bOn)
	{
		float nFreq = Out.nFreq;
		if (Out.bNoise)
		{
			LoadWave(nChannel, TNoiseWave);
			nFreq = 500.0f + Out.nNoise * 3500.0f;
		}
		else if (m_WaveTimbre[nChannel] != Out.nTimbre)
			LoadWave(nChannel, Out.nTimbre);

		const int nF = ClampInt(static_cast<int>(m_nClock / (16.0f * nFreq) - 0.5f), 9, 4095);
		WriteIfChanged(0x100 + nChannel * 2, nF & 0xFF);
		WriteIfChanged(0x101 + nChannel * 2, nF >> 8);
		WriteIfChanged(0x200 + nChannel, LinSteps(Out.nLevel, 15));
	}
	m_nMixer = static_cast<uint8_t>((m_nMixer & ~(1u << nChannel)) | (Out.bOn ? 1u << nChannel : 0));
	WriteIfChanged(0x300, m_nMixer);
}

// HuC6280: 6 kanálů s vlnou 32 × 5 bitů, šum na kanálech 5 a 6, balance L/P
void CChipsCore::ApplyHuC(unsigned nChannel, const TOut& Out)
{
	// registry kanálu jsou za výběrem (reg 0): stín podle kanálu na 0x10 + 16 * typ
	auto Set = [this, nChannel](uint32_t nReg, uint32_t nKey, uint8_t nValue) {
		if (m_Shadow[nKey] == nValue)
			return;
		WriteIfChanged(0, static_cast<uint8_t>(nChannel));
		m_pChip->write(nReg, nValue);
		m_Shadow[nKey] = nValue;
	};

	if (!Out.bOn)
	{
		Set(4, 0x10 + nChannel, 0);
		return;
	}

	const bool bNoise = Out.bNoise && nChannel >= 4;
	if (!bNoise && m_WaveTimbre[nChannel] != Out.nTimbre)
		LoadWave(nChannel, Out.nTimbre);

	const float nFreq = Out.nFreq > 0.0f ? Out.nFreq : 440.0f;
	const int nF = ClampInt(static_cast<int>(m_nClock / (32.0f * nFreq) + 0.5f), 1, 4095);
	Set(2, 0x30 + nChannel, nF & 0xFF);
	Set(3, 0x40 + nChannel, static_cast<uint8_t>(nF >> 8));
	if (nChannel >= 4)
		Set(7, 0x50 + nChannel, bNoise ? static_cast<uint8_t>(0x80 | ClampInt(static_cast<int>(Out.nNoise * 31.0f + 0.5f), 0, 31)) : 0);

	const float nLeft = Out.nPan < 0.5f ? 1.0f : 2.0f * (1.0f - Out.nPan);
	const float nRight = Out.nPan > 0.5f ? 1.0f : 2.0f * Out.nPan;
	Set(5, 0x20 + nChannel, static_cast<uint8_t>((LinSteps(nLeft, 15) << 4) | LinSteps(nRight, 15)));
	const int nVolume = LogSteps(Out.nLevel, 1.5f, 31);
	Set(4, 0x10 + nChannel, static_cast<uint8_t>(nVolume ? 0x80 | nVolume : 0));
}

// Konami VRC6 (kanály 4–6 za APU): 2 pulzy s 8 střídami (D+1)/16, pila (hlasitost = rychlost akumulátoru)
void CChipsCore::ApplyVrc6(unsigned nChannel, const TOut& Out)
{
	const uint32_t nBase = 0x100 + nChannel * 4;
	if (nChannel < 2)
	{
		if (!Out.bOn)
		{
			WriteIfChanged(nBase, 0);
			return;
		}
		uint8_t nDuty;
		switch (Out.nTimbre)
		{
			case TPulse6: nDuty = 0; break;
			case TPulse12: nDuty = 1; break;
			case TPulse25: nDuty = 3; break;
			case TPulse37: nDuty = 5; break;
			default: nDuty = 7; break;
		}
		const int nT = ClampInt(static_cast<int>(m_nClock / (16.0f * Out.nFreq) - 0.5f), 0, 4095);
		WriteIfChanged(nBase, static_cast<uint8_t>(nDuty << 4 | LinSteps(Out.nLevel, 15)));
		WriteIfChanged(nBase + 1, nT & 0xFF);
		WriteIfChanged(nBase + 2, static_cast<uint8_t>(0x80 | (nT >> 8)));
		return;
	}

	// pila: 7 kroků akumulátoru po 2 periodách, výstup = horních 5 bitů; rychlost 42 = plná, bez přetečení
	WriteIfChanged(nBase, static_cast<uint8_t>(Out.bOn ? LinSteps(Out.nLevel, 42) : 0));
	if (!Out.bOn)
		return;
	const int nT = ClampInt(static_cast<int>(m_nClock / (14.0f * Out.nFreq) - 0.5f), 0, 4095);
	WriteIfChanged(nBase + 1, nT & 0xFF);
	WriteIfChanged(nBase + 2, static_cast<uint8_t>(0x80 | (nT >> 8)));
}

// Namco 163 (kanály 4–11 za APU): 8 vlnových kanálů, vlny 16 × 4 bity ze sady v RAM (N163Waves)
void CChipsCore::ApplyN163(unsigned nChannel, const TOut& Out)
{
	const uint32_t nBase = 0x140 + nChannel * 8; // $40 + 8 · kanál
	const uint8_t nTop = nChannel == 7 ? 0x70 : 0; // $7F: bity 6–4 = počet kanálů − 1
	if (!Out.bOn)
	{
		WriteIfChanged(nBase + 7, nTop);
		return;
	}
	if (Out.bTrigger)
	{
		// fáze od začátku vlny
		Write(nBase + 1, 0);
		Write(nBase + 3, 0);
		Write(nBase + 5, 0);
	}
	// f = clock · F / (15 · 65536 · délka · kanály)
	const int nF = ClampInt(static_cast<int>(Out.nFreq * (15.0f * 65536.0f * 16.0f * 8.0f) / m_nClock + 0.5f), 0, 0x3FFFF);
	const int nWave = WaveSlot(N163Waves, sizeof(N163Waves), Out.nTimbre);
	WriteIfChanged(nBase, nF & 0xFF);
	WriteIfChanged(nBase + 2, (nF >> 8) & 0xFF);
	WriteIfChanged(nBase + 4, static_cast<uint8_t>(0xF0 | (nF >> 16))); // délka 256 − 0xF0 = 16 vzorků
	WriteIfChanged(nBase + 6, static_cast<uint8_t>((nWave < 0 ? 0 : nWave) * 16));
	WriteIfChanged(nBase + 7, static_cast<uint8_t>(nTop | LinSteps(Out.nLevel, 15)));
}

// Famicom Disk System (kanál 4 za APU): vlna 64 × 6 bitů, přímý zisk, FM Bell = modulátor čipu
void CChipsCore::ApplyFds(const TOut& Out)
{
	if (!Out.bOn)
	{
		WriteIfChanged(0x180, 0x80); // zisk 0 ztiší hned
		return;
	}
	if (m_WaveTimbre[4] != Out.nTimbre)
		LoadWave(4, Out.nTimbre);

	// f = clock · výška / 2^22 (12 bitů: nejvýš asi 1 750 Hz)
	const int nPitch = ClampInt(static_cast<int>(Out.nFreq * 4194304.0f / m_nClock + 0.5f), 1, 4095);
	WriteIfChanged(0x182, nPitch & 0xFF);
	WriteIfChanged(0x183, static_cast<uint8_t>(nPitch >> 8));
	WriteIfChanged(0x180, static_cast<uint8_t>(0x80 | LinSteps(Out.nLevel, 32)));

	if (Out.nTimbre == TFmBell)
	{
		// modulátor se stejnou frekvencí jako vlna (poměr 1:1), hloubka klesá s obálkou;
		// čítač ±32 × zisk 30 = ±960 (nad ±1024 vzorec výšky přetéká)
		const float nEnv = Out.nSustain > 0.0f ? Out.nLevel / Out.nSustain : 0.0f;
		if (Out.bTrigger)
			Write(0x185, 0);
		WriteIfChanged(0x184, static_cast<uint8_t>(0x80 | LinSteps(nEnv, 30)));
		WriteIfChanged(0x186, nPitch & 0xFF);
		WriteIfChanged(0x187, static_cast<uint8_t>(nPitch >> 8));
	}
	else
	{
		WriteIfChanged(0x184, 0x80);
		WriteIfChanged(0x187, 0x80);
	}
}

// MMC5 (kanály 4–5 za APU): 2 pulzy jako APU bez sweepu
void CChipsCore::ApplyMmc5(unsigned nChannel, const TOut& Out)
{
	const uint32_t nBase = 0x100 + nChannel * 4;
	if (!Out.bOn)
	{
		WriteIfChanged(nBase, 0x30);
		return;
	}
	const uint8_t nDuty = Out.nTimbre == TPulse12 ? 0 : (Out.nTimbre == TPulse25 ? 1 : 2);
	WriteIfChanged(nBase, static_cast<uint8_t>((nDuty << 6) | 0x30 | LinSteps(Out.nLevel, 15)));
	const int nTimer = ClampInt(static_cast<int>(m_nClock / (16.0f * Out.nFreq) - 0.5f), 0, 2047);
	WriteIfChanged(nBase + 2, nTimer & 0xFF);
	// horní bity restartují sekvencer: jen při novém tónu nebo jejich změně
	if (Out.bTrigger || !m_bWasOn[nChannel + 4] || m_Shadow[nBase + 3] != (nTimer >> 8))
		Write(nBase + 3, static_cast<uint8_t>(nTimer >> 8));
}

// WonderSwan: 4 kanály s vlastní vlnou 32 × 4 bity, kanál 4 i jako šum, hlasitost L/P
void CChipsCore::ApplyWS(unsigned nChannel, const TOut& Out)
{
	const bool bNoise = Out.bOn && Out.bNoise && nChannel == 3;
	m_nMixer = static_cast<uint8_t>((m_nMixer & ~(1u << nChannel)) | (Out.bOn ? 1u << nChannel : 0));
	if (nChannel == 3)
		m_nNoiseMask = bNoise ? 0x80 : 0;
	if (Out.bOn)
	{
		if (!bNoise && m_WaveTimbre[nChannel] != Out.nTimbre)
			LoadWave(nChannel, Out.nTimbre);
		// vlna: f = 96 000 / (2048 − d); šum: krok LFSR = 3 072 000 / (2048 − d)
		const float nSteps = bNoise ? 4000.0f * std::pow(2.0f, Out.nNoise * 6.5f) : 32.0f * RaiseIntoRange(Out.nFreq, 47.0f);
		const int nD = ClampInt(static_cast<int>(2048.0f - m_nClock / nSteps + 0.5f), 0, 2047);
		WriteIfChanged(0x80 + 2 * nChannel, nD & 0xFF);
		WriteIfChanged(0x81 + 2 * nChannel, static_cast<uint8_t>(nD >> 8));
		WriteIfChanged(0x88 + nChannel, static_cast<uint8_t>(LinSteps(Out.nLevel * PanLeft(Out.nPan), 15) << 4 |
		                                                     LinSteps(Out.nLevel * PanRight(Out.nPan), 15)));
	}
	WriteIfChanged(0x90, static_cast<uint8_t>(m_nMixer | m_nNoiseMask));
}

// Virtual Boy VSU: 5 kanálů s pevnými vlnami (VsuWaves), kanál 6 šum; obálka = hlasitost, LRV = panorama
void CChipsCore::ApplyVsu(unsigned nChannel, const TOut& Out)
{
	const uint32_t nBase = nChannel * 8;
	if (!Out.bOn)
	{
		WriteIfChanged(nBase, 0);
		return;
	}

	int nF;
	if (nChannel == 5)
	{
		// šum: krok LFSR = 500 kHz / (2048 − F); tónová část bicích = hluboký šum
		const float nSteps = Out.bNoise ? 4000.0f * std::pow(2.0f, Out.nNoise * 6.5f) : 16.0f * Out.nFreq;
		nF = ClampInt(static_cast<int>(2048.0f - 500000.0f / nSteps + 0.5f), 0, 2047);
	}
	else // f = 5 MHz / (32 · (2048 − F))
		nF = ClampInt(static_cast<int>(2048.0f - m_nClock / (32.0f * RaiseIntoRange(Out.nFreq, 77.0f)) + 0.5f), 0, 2047);

	const uint8_t nLrv = static_cast<uint8_t>(LinSteps(PanLeft(Out.nPan), 15) << 4 | LinSteps(PanRight(Out.nPan), 15));
	const uint8_t nEnv = static_cast<uint8_t>(LinSteps(Out.nLevel, 15) << 4);
	if (Out.bTrigger || !m_bWasOn[nChannel])
	{
		const int nWave = WaveSlot(VsuWaves, sizeof(VsuWaves), Out.nTimbre);
		Write(nBase + 6, static_cast<uint8_t>(nWave < 0 ? 0 : nWave));
		Write(nBase + 5, 0); // šum: odbočka 14 (nejdelší)
		Write(nBase + 2, nF & 0xFF);
		Write(nBase + 3, static_cast<uint8_t>(nF >> 8));
		Write(nBase + 4, nEnv);
		Write(nBase + 1, nLrv);
		Write(nBase, 0x80); // start od začátku vlny
		return;
	}
	WriteIfChanged(nBase + 2, nF & 0xFF);
	WriteIfChanged(nBase + 3, static_cast<uint8_t>(nF >> 8));
	WriteIfChanged(nBase + 4, nEnv);
	WriteIfChanged(nBase + 1, nLrv);
}

// Atari Lynx (Mikey): 4 kanály s posuvným registrem; barva = odbočky zpětné vazby
void CChipsCore::ApplyLynx(unsigned nChannel, const TOut& Out)
{
	const uint32_t nBase = nChannel * 8;
	if (!Out.bOn)
	{
		WriteIfChanged(nBase, 0);
		return;
	}

	// odbočky a délka cyklu od nulového stavu (tests/chips/lynx_taps.py): bit 0 = obdélník
	// (2 posuny), bity 0+3 = 15 posunů, 1+4 = 31, 0+2+11 = 4092 (šum)
	uint8_t nFeedback = 0x01;
	float nRate;
	if (Out.bNoise)
	{
		nFeedback = 0x85;
		nRate = 4000.0f * std::pow(2.0f, Out.nNoise * 7.5f);
	}
	else if (Out.nTimbre == TPoly4)
	{
		nFeedback = 0x09;
		nRate = Out.nFreq * 15.0f;
	}
	else if (Out.nTimbre == TPoly5)
	{
		nFeedback = 0x12;
		nRate = Out.nFreq * 31.0f;
	}
	else
		nRate = Out.nFreq * 2.0f;

	// časovač 1 MHz >> n, posun každých BACKUP + 1 period: nejmenší n, kde BACKUP <= 255
	unsigned n = 0;
	while (n < 6 && 1000000.0f / (1u << n) / nRate > 256.0f)
		++n;
	const int nBackup = ClampInt(static_cast<int>(1000000.0f / (1u << n) / nRate + 0.5f) - 1, 0, 255);

	WriteIfChanged(nBase + 1, nFeedback);
	WriteIfChanged(nBase + 4, static_cast<uint8_t>(nBackup));
	WriteIfChanged(nBase + 5, static_cast<uint8_t>(0x18 | n));
	if (Out.bTrigger)
	{
		Write(nBase + 3, 0); // posuvný registr od nuly (známá délka cyklu)
		Write(nBase + 7, 0);
	}
	WriteIfChanged(nBase, static_cast<uint8_t>(LinSteps(Out.nLevel, 127)));
	WriteIfChanged(0x20 + nChannel, static_cast<uint8_t>(LinSteps(PanLeft(Out.nPan), 15) << 4 | LinSteps(PanRight(Out.nPan), 15)));
}

// OKI MSM5232: 8 hlasů ve 2 skupinách; výška jen po půltónech (ROM čipu), hlasitost
// jen obálkou čipu (bez dynamiky), šum = kód 0xD8+
void CChipsCore::ApplyMsm(unsigned nChannel, const TOut& Out)
{
	const uint16_t nCurrent = m_Shadow[nChannel];
	const bool bKeyed = nCurrent != 0xFFFF && (nCurrent & 0x80);
	if (!Out.bOn || (Out.bReleased && !Out.bTrigger))
	{
		if (bKeyed)
			Write(nChannel, static_cast<uint8_t>(nCurrent & 0x7F)); // klíč uvolněn: pokles / uvolnění čipu
		return;
	}

	const unsigned nGroup = nChannel >> 2;
	uint8_t nControl = static_cast<uint8_t>(m_Shadow[0x0C + nGroup]);
	if (!Out.bNoise && Out.nFreq > 0.0f && Out.nTimbre != TTriangle)
	{
		const TMsmVoice* pVoice = MsmVoiceFor(Out.nTimbre);
		if (pVoice)
		{
			WriteIfChanged(0x08 + nGroup, pVoice->nAttack);
			WriteIfChanged(0x0A + nGroup, pVoice->nDecay);
			WriteIfChanged(0x0C + nGroup, pVoice->nControl);
			nControl = pVoice->nControl;
		}
	}

	uint8_t nValue;
	if (Out.bNoise)
		nValue = 0xD8;
	else
	{
		// kód 0x21 = A4 na stopě 8′; nejnižší zapnutá stopa hraje zahranou notu
		const int nFoot = (nControl & 1) ? -1 : (nControl & 2) ? 0 : (nControl & 4) ? 1 : 2;
		int nCode = static_cast<int>(std::floor(17.312340f * std::log(Out.nFreq / 440.0f) + 0.5f)) + 0x21 - 12 * nFoot;
		while (nCode < 0)
			nCode += 12;
		while (nCode > 0x54)
			nCode -= 12;
		nValue = static_cast<uint8_t>(0x80 | nCode);
	}
	if (Out.bTrigger)
		Write(nChannel, nValue); // klíč znovu: obálka od náběhu
	else
		WriteIfChanged(nChannel, nValue);
}

// Seta X1-010: 16 kanálů, vlny 128 B (ArcadeWaves), hlasitost a panorama = první bajt
// obálky kanálu (krok obálky 0)
void CChipsCore::ApplyX1010(unsigned nChannel, const TOut& Out)
{
	const uint32_t nBase = nChannel * 8;
	if (!Out.bOn)
	{
		WriteIfChanged(nBase, 0x02);
		return;
	}
	int nSlot = WaveSlot(ArcadeWaves, sizeof(ArcadeWaves), Out.nTimbre);
	float nFreq = Out.nFreq;
	if (Out.bNoise)
	{
		nSlot = ArcadeNoiseSlot;
		nFreq = 500.0f + Out.nNoise * 3500.0f;
	}
	// krok 6.10 na vzorek čipu (takt / 512): f = krok · rate / (1024 · 128)
	const float nRate = m_nClock / 512.0f;
	const int nPitch = ClampInt(static_cast<int>(nFreq * 131072.0f / nRate + 0.5f), 1, 65535);
	WriteIfChanged(nBase + 1, static_cast<uint8_t>(nSlot < 0 ? 0 : nSlot));
	WriteIfChanged(nBase + 2, nPitch & 0xFF);
	WriteIfChanged(nBase + 3, static_cast<uint8_t>(nPitch >> 8));
	WriteIfChanged((nChannel + 1) * 128, static_cast<uint8_t>(LinSteps(Out.nLevel * PanLeft(Out.nPan), 15) << 4 |
	                                                         LinSteps(Out.nLevel * PanRight(Out.nPan), 15)));
	if (Out.bTrigger)
		Write(nBase, 0x02); // klíč dolů a znovu nahoru: vlna od začátku
	WriteIfChanged(nBase, 0x03);
}

// Ensoniq ES5503 DOC: hlas = oscilátor 0–15 ve volném běhu, vlny 256 B, šum 8 KB
void CChipsCore::ApplyEs5503(unsigned nChannel, const TOut& Out)
{
	if (!Out.bOn)
	{
		WriteIfChanged(0xA0 + nChannel, 0x01);
		return;
	}
	const float nRate = m_nClock / 8.0f / 34.0f;
	unsigned nSize = 0, nPage, nRes = 0;
	float nFreq;
	if (Out.bNoise)
	{
		// šum: 8 KB tabulka, krok indexu = freq / 2^(4 + res)
		nSize = 5;
		nPage = 0x20;
		nFreq = 4000.0f * std::pow(2.0f, Out.nNoise * 4.5f) * 16.0f / nRate;
	}
	else
	{
		const int nSlot = WaveSlot(ArcadeWaves, sizeof(ArcadeWaves), Out.nTimbre);
		nPage = static_cast<unsigned>(nSlot < 0 ? 0 : nSlot);
		// f = rate · freq / 2^(17 + res): co největší rozlišení, freq <= 65535
		nFreq = Out.nFreq * 131072.0f / nRate;
		while (nRes < 7 && nFreq * 2.0f <= 65535.0f)
		{
			nFreq *= 2.0f;
			++nRes;
		}
	}
	const int nF = ClampInt(static_cast<int>(nFreq + 0.5f), 1, 65535);
	WriteIfChanged(0x00 + nChannel, nF & 0xFF);
	WriteIfChanged(0x20 + nChannel, static_cast<uint8_t>(nF >> 8));
	WriteIfChanged(0x40 + nChannel, static_cast<uint8_t>(LinSteps(Out.nLevel, 255)));
	WriteIfChanged(0x80 + nChannel, static_cast<uint8_t>(nPage));
	WriteIfChanged(0xC0 + nChannel, static_cast<uint8_t>(nSize << 3 | nRes));
	WriteIfChanged(0xA0 + nChannel, 0x00);
}

// Ricoh RF5C164: 8 kanálů PCM ze smyčky vlny (256 vzorků) nebo šumu (8 KB)
void CChipsCore::ApplyRf5c(unsigned nChannel, const TOut& Out)
{
	const uint32_t nBase = nChannel * 8;
	const uint8_t nBit = static_cast<uint8_t>(1u << nChannel);
	if (!Out.bOn)
	{
		m_nMixer |= nBit;
		WriteIfChanged(0x41, m_nMixer);
		return;
	}
	const float nRate = m_nClock / 384.0f;
	unsigned nStart;
	float nStep;
	if (Out.bNoise)
	{
		nStart = 0x8000;
		nStep = 4000.0f * std::pow(2.0f, Out.nNoise * 4.0f) * 2048.0f / nRate;
	}
	else
	{
		const int nSlot = WaveSlot(ArcadeWaves, sizeof(ArcadeWaves), Out.nTimbre);
		nStart = static_cast<unsigned>(nSlot < 0 ? 0 : nSlot) * 0x200;
		nStep = Out.nFreq * 256.0f * 2048.0f / nRate; // krok 5.11 vzorku na takt výstupu
	}
	const int nFd = ClampInt(static_cast<int>(nStep + 0.5f), 1, 65535);
	WriteIfChanged(nBase + 0, static_cast<uint8_t>(LinSteps(Out.nLevel, 255)));
	WriteIfChanged(nBase + 1, static_cast<uint8_t>(LinSteps(PanRight(Out.nPan), 15) << 4 | LinSteps(PanLeft(Out.nPan), 15)));
	WriteIfChanged(nBase + 2, nFd & 0xFF);
	WriteIfChanged(nBase + 3, static_cast<uint8_t>(nFd >> 8));
	WriteIfChanged(nBase + 4, nStart & 0xFF);
	WriteIfChanged(nBase + 5, static_cast<uint8_t>(nStart >> 8));
	if (Out.bTrigger || m_Shadow[nBase + 6] != (nStart >> 8))
	{
		// vypnutí kanálu vrátí adresu na začátek (ST), pak znovu zapnout
		Write(nBase + 6, static_cast<uint8_t>(nStart >> 8));
		m_nMixer |= nBit;
		Write(0x41, m_nMixer);
	}
	m_nMixer &= static_cast<uint8_t>(~nBit);
	WriteIfChanged(0x41, m_nMixer);
}

// Konami 005289: 2 kanály s vlnou z PROM (ArcadeWaves + šum), hlasitost 4 bity
void CChipsCore::ApplyK005289(unsigned nChannel, const TOut& Out)
{
	if (!Out.bOn)
	{
		WriteIfChanged(nChannel, 0);
		return;
	}
	int nSlot = WaveSlot(ArcadeWaves, sizeof(ArcadeWaves), Out.nTimbre);
	float nFreq = Out.nFreq;
	if (Out.bNoise)
	{
		nSlot = ArcadeNoiseSlot;
		nFreq = 500.0f + Out.nNoise * 3500.0f;
	}
	// krok vlny každých F + 1 taktů: f = takt / (32 · (F + 1))
	const int nF = ClampInt(static_cast<int>(m_nClock / (32.0f * nFreq) - 0.5f), 0, 4095);
	// výška platí až zápisem horní části (TG): při změně zapsat obě
	if (m_Shadow[2 + nChannel * 2] != (nF & 0xFF) || m_Shadow[3 + nChannel * 2] != (nF >> 8))
	{
		Write(2 + nChannel * 2, nF & 0xFF);
		Write(3 + nChannel * 2, static_cast<uint8_t>(nF >> 8));
	}
	WriteIfChanged(nChannel, static_cast<uint8_t>((nSlot < 0 ? 0 : nSlot) << 5 | LinSteps(Out.nLevel, 15)));
}
