//
// combocore.cpp
//
// ACRSynth: transistor combo organ core (generators, keying, voicing buses,
// vibrato, preamp, Leslie, reverb). Portable C++ without Circle.
//
// This file is part of ACRSynth (mt32-pi fork), GPLv3+.
//

#include "synth/combo/combocore.h"

#include <cmath>
#include <cstring>
#include <new>

using namespace Combo;

namespace
{
	constexpr float Pi = 3.14159265358979f;
	constexpr float TwoPi = 2.0f * Pi;
	constexpr float PhaseScale = 1.0f / 4294967296.0f;

	// Úrovně výstupního řetězce (změřeno: akord 4 kláves dává na sběrnicích 0,6-14)
	constexpr float MixLevel = 0.06f;
	constexpr float OutputLevel = 1.5f;

	// Padé aproximace tanh (|x| <= 3, jinak +-1)
	inline float PadeTanh(float x)
	{
		if (x > 3.0f)
			return 1.0f;
		if (x < -3.0f)
			return -1.0f;
		const float x2 = x * x;
		return x * (27.0f + x2) / (27.0f + 9.0f * x2);
	}

	// Pásmově omezená hrana obdélníku (PolyBLEP)
	inline float PolyBlep(float t, float dt)
	{
		if (t < dt)
		{
			const float x = t / dt;
			return x + x - x * x - 1.0f;
		}
		if (t > 1.0f - dt)
		{
			const float x = (t - 1.0f) / dt;
			return x * x + x + x + 1.0f;
		}
		return 0.0f;
	}

	inline float OnePoleCoef(float nHz, float nSampleRate)
	{
		return 1.0f - std::exp(-TwoPi * nHz / nSampleRate);
	}

	inline float TimeCoef(float nMs, float nSampleRate)
	{
		if (nMs <= 0.0f)
			return 1.0f;
		return 1.0f - std::exp(-1.0f / (nMs * 0.001f * nSampleRate));
	}

	// Délky hřebenových a všepropustných filtrů dozvuku (Freeverb, při 44,1 kHz)
	constexpr unsigned CombTuning[4] = {1116, 1188, 1277, 1356};
	constexpr unsigned AllpassTuning[2] = {556, 441};
	constexpr unsigned StereoSpread = 23;

	// Generátor: MIDI nota -> třída (0-11) a oktáva od C0 (MIDI 12)
	inline unsigned GenClass(int g) { return static_cast<unsigned>(g) % 12; }
	inline unsigned GenOctave(int g) { return static_cast<unsigned>(g) / 12 - 1; }

	// Leslie (vlastní zjednodušený model): rychlosti rotorů v Hz
	constexpr float HornSlow = 0.80f, HornFast = 6.8f, DrumSlow = 0.67f, DrumFast = 5.9f;
	constexpr float HornAccel = 0.6f, DrumAccel = 3.5f; // časové konstanty (s)
}

CComboCore::CComboCore(unsigned nSampleRate)
	: m_bValid(false),
	  m_nSampleRate(static_cast<float>(nSampleRate)),
	  m_nModel(0),
	  m_nPreset(0),
	  m_pModel(&Combo::GetModel(0)),
	  m_nVibRate(64),
	  m_nVibDepth(64),
	  m_nBright(64),
	  m_nDrive(64),
	  m_nLeslieSpeed(0),
	  m_nLeslieMix(0),
	  m_nReverb(0),
	  m_nTune(64),
	  m_nPercussion(0),
	  m_nVolume(127),
	  m_nExpression(127),
	  m_bBass(false),
	  m_nBend(0),
	  m_nBendRange(2),
	  m_nVibPhase(0.0f),
	  m_pGenFilters(nullptr),
	  m_nActiveKeys(0),
	  m_nLastActiveGens(0),
	  m_nAttackCoef(1.0f),
	  m_nReleaseCoef(1.0f),
	  m_nPercCoef(0.0f),
	  m_nBounceSamples(0),
	  m_nToneLP(0.0f),
	  m_nGainSmooth(0.0f),
	  m_nDCState(0.0f),
	  m_nDCIn(0.0f),
	  m_pLeslieBuf(nullptr),
	  m_nLeslieLen(0),
	  m_nLesliePos(0),
	  m_nLeslieSplit(0.0f),
	  m_nLeslieLow(0.0f),
	  m_nHornPhase(0.0f),
	  m_nDrumPhase(0.0f),
	  m_nHornSpeed(HornSlow),
	  m_nDrumSpeed(DrumSlow),
	  m_pReverbBuf(nullptr),
	  m_nRandom(0x12345678u)
{
	memset(m_Stops, 0, sizeof(m_Stops));
	memset(m_StopLevel, 0, sizeof(m_StopLevel));
	memset(m_Phase, 0, sizeof(m_Phase));
	memset(m_GenState, 0, sizeof(m_GenState));
	memset(m_GenIdle, 0, sizeof(m_GenIdle));
	memset(m_GenFilter, -1, sizeof(m_GenFilter));
	memset(m_BusState, 0, sizeof(m_BusState));
	memset(m_SectState, 0, sizeof(m_SectState));
	memset(m_Keys, 0, sizeof(m_Keys));
	memset(m_GenBuf, 0, sizeof(m_GenBuf));
	memset(m_TapGain, 0, sizeof(m_TapGain));

	// Fáze generátorů: hlavní oscilátory Voxu / Farfisy jsou samostatné LC obvody,
	// fáze mezi třídami not je náhodná
	for (unsigned c = 0; c < 12; ++c)
	{
		m_Phase[c] = static_cast<uint32_t>(Random() * 4294967295.0f);
		const double f = NoteFrequency(12 + static_cast<int>(c));
		m_BaseInc[c] = f / m_nSampleRate * 4294967296.0;
	}

	// Filtry karet generátorů (navrhují se při výběru modelu)
	m_pGenFilters = new (std::nothrow) CVoicingFilter[MaxGenGroups * MaxGenDividers];
	if (!m_pGenFilters)
		return;

	// Leslie: zpoždění výškového rotoru do ~4 ms
	m_nLeslieLen = 1;
	while (m_nLeslieLen < static_cast<unsigned>(0.004f * m_nSampleRate))
		m_nLeslieLen <<= 1;
	m_pLeslieBuf = new (std::nothrow) float[m_nLeslieLen];
	if (!m_pLeslieBuf)
		return;
	memset(m_pLeslieBuf, 0, m_nLeslieLen * sizeof(float));
	m_nLeslieSplit = OnePoleCoef(800.0f, m_nSampleRate);

	// Dozvuk
	const float nScale = m_nSampleRate / 44100.0f;
	unsigned nTotal = 0;
	for (unsigned i = 0; i < 8; ++i)
	{
		m_CombLen[i] = static_cast<unsigned>((CombTuning[i % 4] + (i >= 4 ? StereoSpread : 0)) * nScale);
		m_CombOff[i] = nTotal;
		m_CombPos[i] = 0;
		m_CombLP[i] = 0.0f;
		nTotal += m_CombLen[i];
	}
	for (unsigned i = 0; i < 4; ++i)
	{
		m_APLen[i] = static_cast<unsigned>((AllpassTuning[i % 2] + (i >= 2 ? StereoSpread : 0)) * nScale);
		m_APOff[i] = nTotal;
		m_APPos[i] = 0;
		nTotal += m_APLen[i];
	}
	m_pReverbBuf = new (std::nothrow) float[nTotal];
	if (!m_pReverbBuf)
		return;
	memset(m_pReverbBuf, 0, nTotal * sizeof(float));

	SetModel(0);
	m_bValid = true;
}

CComboCore::~CComboCore()
{
	delete[] m_pGenFilters;
	delete[] m_pLeslieBuf;
	delete[] m_pReverbBuf;
}

double CComboCore::NoteFrequency(int nNote)
{
	return 440.0 * std::pow(2.0, (nNote - 69) / 12.0);
}

const char* CComboCore::GetModelName(unsigned nModel)
{
	return Combo::GetModel(nModel).pName;
}

unsigned CComboCore::GetPresetCount() const
{
	return m_pModel->nPresets;
}

const char* CComboCore::GetPresetName(unsigned nPreset) const
{
	return nPreset < m_pModel->nPresets ? m_pModel->pPresets[nPreset].pName : "";
}

float CComboCore::GetVibratoHz() const
{
	const TModel& M = *m_pModel;
	const float nBase = M.nVibR > 0.0f ? PhaseShiftOscillatorHz(M.nVibR, M.nVibC) : M.nVibratoHz;
	return nBase * std::pow(2.0f, (m_nVibRate - 64) / 64.0f);
}

float CComboCore::Random()
{
	m_nRandom = m_nRandom * 1664525u + 1013904223u;
	return (m_nRandom >> 8) * (1.0f / 16777216.0f);
}

void CComboCore::SetModel(unsigned nModel)
{
	if (nModel >= Models)
		nModel = 0;
	AllSoundOff();
	m_nModel = nModel;
	m_pModel = &Combo::GetModel(nModel);
	UpdateModel();
	SetPreset(m_nPreset % m_pModel->nPresets);
}

void CComboCore::UpdateModel()
{
	const TModel& M = *m_pModel;

	for (unsigned v = 0; v < M.nVoices && v < MaxBuses; ++v)
	{
		const TVoice& V = M.pVoices[v];
		if (V.pFilter)
			m_BusFilter[v].Design(*V.pFilter, m_nSampleRate, true);
	}
	for (unsigned s = 0; s < M.nSectFilters && s < MaxSectFilters; ++s)
		m_SectFilter[s].Design(*M.pSectFilters[s], m_nSampleRate, true);
	memset(m_BusState, 0, sizeof(m_BusState));
	memset(m_SectState, 0, sizeof(m_SectState));

	// Tvarování na kartách generátorů: skupina not a dělič podle tabulky modelu
	const TGenShaping* pShaping = M.pGenShaping;
	if (pShaping && (pShaping->nGroups > MaxGenGroups || pShaping->nDividers > MaxGenDividers))
		pShaping = nullptr;
	if (pShaping)
		for (unsigned i = 0; i < pShaping->nGroups * pShaping->nDividers; ++i)
			m_pGenFilters[i].Design(pShaping->pNetworks[i], m_nSampleRate, false);
	for (unsigned g = 0; g < Generators; ++g)
	{
		m_GenFilter[g] = -1;
		if (!pShaping)
			continue;
		const int nMidi = static_cast<int>(g) + 12;
		const unsigned nGroup = pShaping->GroupOfClass[GenClass(nMidi)] % pShaping->nGroups;
		int nDivider = pShaping->nTopOctave - static_cast<int>(GenOctave(nMidi));
		const int nLast = pShaping->nDividers - 1;
		nDivider = nDivider < 0 ? 0 : nDivider > nLast ? nLast : nDivider;
		m_GenFilter[g] = static_cast<int8_t>(nGroup * pShaping->nDividers + nDivider);
	}
	memset(m_GenState, 0, sizeof(m_GenState));

	m_nAttackCoef = TimeCoef(M.nAttackMs, m_nSampleRate);
	m_nReleaseCoef = TimeCoef(M.nReleaseMs, m_nSampleRate);
	m_nPercCoef = M.nPercDecayS > 0.0f ? std::exp(-1.0f / (M.nPercDecayS * m_nSampleRate)) : 0.0f;
	m_nBounceSamples = static_cast<uint32_t>(M.nBounceMs * 0.001f * m_nSampleRate);
}

void CComboCore::SetPreset(unsigned nPreset)
{
	if (nPreset >= m_pModel->nPresets)
		nPreset = 0;
	m_nPreset = nPreset;
	const TPreset& P = m_pModel->pPresets[nPreset];
	memcpy(m_Stops, P.Levels, sizeof(m_Stops));
	m_nVibDepth = P.nVibrato;
	m_nPercussion = P.nPercussion;
	m_bBass = P.bBass;
	UpdateStopLevels();
}

void CComboCore::UpdateStopLevels()
{
	for (unsigned s = 0; s < Stops; ++s)
	{
		const unsigned v = m_Stops[s];
		switch (m_pModel->StopCurves[s])
		{
			case TStopCurve::LadderCurrent:
				if (m_pModel->pLadder)
				{
					m_StopLevel[s] = LadderCurrentLevel(*m_pModel->pLadder, (v * LadderSteps + 63) / 127);
					break;
				}
				// fall through
			case TStopCurve::LadderVoltage:
				if (m_pModel->pLadder)
				{
					m_StopLevel[s] = LadderVoltageLevel(*m_pModel->pLadder, (v * LadderSteps + 63) / 127);
					break;
				}
				// fall through
			default:
			{
				const float x = v / 127.0f;
				m_StopLevel[s] = x * x;
				break;
			}
		}
	}
}

int CComboCore::Generator(int nNote) const
{
	const TModel& M = *m_pModel;
	if (nNote > M.nGenHigh)
	{
		// Vox: řady nad posledním generátorem nejsou zapojené (NC)
		if (M.bBreakTop)
			return -1;
		while (nNote > M.nGenHigh)
			nNote -= 12;
	}
	while (nNote < M.nGenLow)
		nNote += 12;
	if (nNote < 12 || nNote >= 12 + static_cast<int>(Generators))
		return -1;
	return nNote - 12;
}

void CComboCore::ShortMessage(uint32_t nMessage)
{
	const uint8_t nStatus = nMessage & 0xF0;
	const uint8_t nData1 = (nMessage >> 8) & 0x7F;
	const uint8_t nData2 = (nMessage >> 16) & 0x7F;

	switch (nStatus)
	{
		case 0x80: NoteOff(nData1); break;
		case 0x90:
			if (nData2)
				NoteOn(nData1, nData2);
			else
				NoteOff(nData1);
			break;
		case 0xB0: Controller(nData1, nData2); break;
		case 0xC0: SetPreset(nData1 % m_pModel->nPresets); break;
		case 0xE0: m_nBend = static_cast<int>((nData2 << 7) | nData1) - 8192; break;
		default: break;
	}
}

void CComboCore::Controller(uint8_t nCC, uint8_t nValue)
{
	if (nCC >= 102 && nCC < 102 + Stops)
	{
		m_Stops[nCC - 102] = nValue;
		UpdateStopLevels();
		return;
	}

	switch (nCC)
	{
		case 1: m_nLeslieSpeed = nValue; break;
		case 7: m_nVolume = nValue; break;
		case 11: m_nExpression = nValue; break;
		case 19: m_nDrive = nValue; break;
		case 74: m_nBright = nValue; break;
		case 76: m_nVibRate = nValue; break;
		case 77: m_nVibDepth = nValue; break;
		case 80: m_nPercussion = nValue; break;
		case 81: m_bBass = nValue >= 64; break;
		case 91: m_nReverb = nValue; break;
		case 92: m_nLeslieMix = nValue; break;
		case 94: m_nTune = nValue; break;
		case 120: AllSoundOff(); break;
		case 121:
			m_nExpression = 127;
			m_nBend = 0;
			break;
		case 123:
			for (unsigned i = 0; i < m_nActiveKeys; ++i)
				NoteOff(m_ActiveList[i]);
			break;
		default: break;
	}
}

void CComboCore::NoteOn(uint8_t nNote, uint8_t nVelocity)
{
	(void)nVelocity; // varhany nemají dynamiku
	TKey& K = m_Keys[nNote];
	K.bDown = true;
	K.nTarget = 1.0f;
	K.nPerc = 1.0f;
	K.nBounce = m_nBounceSamples;
	K.nBounceNext = 1 + static_cast<uint32_t>(Random() * 0.0004f * m_nSampleRate);
	if (!K.bActive)
	{
		K.bActive = true;
		K.nLevel = 0.0f;
		m_ActiveList[m_nActiveKeys++] = nNote;
	}
}

void CComboCore::NoteOff(uint8_t nNote)
{
	TKey& K = m_Keys[nNote];
	K.bDown = false;
	K.nTarget = 0.0f;
	K.nBounce = 0;
}

void CComboCore::AllSoundOff()
{
	memset(m_Keys, 0, sizeof(m_Keys));
	m_nActiveKeys = 0;
	memset(m_GenState, 0, sizeof(m_GenState));
	memset(m_BusState, 0, sizeof(m_BusState));
	memset(m_SectState, 0, sizeof(m_SectState));
	if (m_pLeslieBuf)
		memset(m_pLeslieBuf, 0, m_nLeslieLen * sizeof(float));
	if (m_pReverbBuf)
		memset(m_pReverbBuf, 0, (m_APOff[3] + m_APLen[3]) * sizeof(float));
	memset(m_CombLP, 0, sizeof(m_CombLP));
	m_nToneLP = m_nDCState = m_nDCIn = m_nLeslieLow = 0.0f;
}

void CComboCore::Render(float* pOut, unsigned nFrames)
{
	while (nFrames)
	{
		const unsigned n = nFrames < Block ? nFrames : Block;
		RenderBlock(pOut, n);
		pOut += 2 * n;
		nFrames -= n;
	}
}

void CComboCore::RenderBlock(float* pOut, unsigned nFrames)
{
	const TModel& M = *m_pModel;
	const float fs = m_nSampleRate;

	// --- Vibrato, ladění a ohyb (po blocích): FM všech hlavních oscilátorů
	m_nVibPhase += GetVibratoHz() * nFrames / fs;
	if (m_nVibPhase >= 1.0f)
		m_nVibPhase -= 1.0f;
	float nLfo = std::sin(TwoPi * m_nVibPhase);
	if (M.nVibratoClip > 0.0f)
		nLfo = PadeTanh(M.nVibratoClip * nLfo) / PadeTanh(M.nVibratoClip);
	const float nCents = M.nVibratoCents * (m_nVibDepth / 64.0f) * nLfo + (m_nTune - 64) * (50.0f / 64.0f) +
	                     m_nBend * (m_nBendRange * 100.0f / 8192.0f);
	const double nRatio = std::pow(2.0, nCents / 1200.0);

	uint32_t Inc[12], Phase0[12];
	for (unsigned c = 0; c < 12; ++c)
	{
		Inc[c] = static_cast<uint32_t>(m_BaseInc[c] * nRatio);
		Phase0[c] = m_Phase[c];
		m_Phase[c] += Inc[c] * nFrames;
	}

	// --- Odbočky klávesy: (generátor, cíl, zesílení); cíl 0-7 sběrnice, 8+ sekce
	static_assert(MaxBuses <= 8, "targets 8+ are sections");

	bool Sectioned[MaxBuses] = {};
	for (unsigned v = 0; v < M.nVoices && v < MaxBuses; ++v)
		if (M.pVoices[v].bSectioned && M.pVoices[v].nInput < MaxBuses)
			Sectioned[M.pVoices[v].nInput] = true;

	const float nMaxInc = 0.45f * 4294967296.0f; // vyšší oktávy by překročily Nyquista
	auto CollectTaps = [&](uint8_t nKey, TTap* pTaps) -> unsigned {
		unsigned nTaps = 0;
		auto AddTap = [&](int nOffset, unsigned nBus, float nGain, bool bPerc) {
			if (nGain <= 0.0f || nTaps >= MaxTaps || nBus >= MaxBuses)
				return;
			const int g = Generator(nKey + nOffset);
			if (g < 0)
				return;
			if (static_cast<float>(Inc[GenClass(g + 12)]) * static_cast<float>(1u << GenOctave(g + 12)) >= nMaxInc)
				return;
			uint8_t nTarget = static_cast<uint8_t>(nBus);
			if (Sectioned[nBus] && M.nSectFilters)
			{
				int s = (g + 12 - M.nSectBase) / 12;
				if (g + 12 < M.nSectBase)
					s = 0;
				s = s >= static_cast<int>(M.nSectFilters) ? static_cast<int>(M.nSectFilters) - 1 : s;
				nTarget = static_cast<uint8_t>(8 + s);
			}
			pTaps[nTaps++] = {static_cast<int16_t>(g), nTarget, bPerc, nGain};
		};

		if (m_bBass && M.nBassSplit && nKey < M.nBassSplit)
		{
			// Basový manuál: basové flétny 16' + 8'
			AddTap(-12, M.nBassBus, M.nBassGain, false);
			AddTap(0, M.nBassBus, 0.7f * M.nBassGain, false);
		}
		else
		{
			for (unsigned r = 0; r < M.nRanks; ++r)
			{
				const TRank& R = M.pRanks[r];
				AddTap(R.nOffset, R.nBus, R.nGain * m_StopLevel[R.nStop], false);
			}
			if (M.nPercDecayS > 0.0f && m_nPercussion)
				AddTap(M.nPercOffset, M.nPercBus, m_nPercussion / 127.0f, true);
		}
		return nTaps;
	};

	// --- 1. průchod: které generátory zní
	bool GenUsed[Generators] = {};
	unsigned nGenCount = 0;
	for (unsigned a = 0; a < m_nActiveKeys; ++a)
	{
		const uint8_t nKey = m_ActiveList[a];
		const TTap* Taps = m_KeyTaps[nKey];
		const unsigned nTaps = m_nKeyTaps[nKey] = static_cast<uint8_t>(CollectTaps(nKey, m_KeyTaps[nKey]));
		for (unsigned t = 0; t < nTaps; ++t)
			if (!GenUsed[Taps[t].nGen])
			{
				GenUsed[Taps[t].nGen] = true;
				++nGenCount;
			}
	}
	m_nLastActiveGens = nGenCount;

	// --- 2. průchod: generátory (obdélník PolyBLEP, oktáva j = fáze C0 << j)
	for (unsigned g = 0; g < Generators; ++g)
	{
		if (!GenUsed[g])
		{
			if (m_GenIdle[g] < 0xFFFF)
				++m_GenIdle[g];
			continue;
		}
		const unsigned c = GenClass(static_cast<int>(g) + 12);
		const unsigned j = GenOctave(static_cast<int>(g) + 12);
		const uint32_t nInc = Inc[c] << j;
		const float dt = nInc * PhaseScale;
		uint32_t nPhase = Phase0[c] << j;
		float* pBuf = m_GenBuf[g];
		// Korekce PolyBLEP jen u vzorků blízko hrany: h = poloha v půlperiodě,
		// hrana je blíž než 1 vzorek, když h < 2 * inc nebo h > -2 * inc
		const uint32_t nInc2 = nInc < 0x40000000u ? nInc << 1 : 0xFFFFFFFFu;
		for (unsigned i = 0; i < nFrames; ++i)
		{
			nPhase += nInc;
			const uint32_t h = nPhase << 1;
			if (h >= nInc2 && h <= 0u - nInc2)
			{
				pBuf[i] = (nPhase & 0x80000000u) ? -1.0f : 1.0f;
				continue;
			}
			const float t = nPhase * PhaseScale;
			float t2 = t + 0.5f;
			if (t2 >= 1.0f)
				t2 -= 1.0f;
			pBuf[i] = (t < 0.5f ? 1.0f : -1.0f) + PolyBlep(t, dt) - PolyBlep(t2, dt);
		}
		if (m_GenFilter[g] >= 0)
		{
			// Vox: RC člen karty generátoru (po delší nečinnosti od nuly)
			if (m_GenIdle[g] > 2)
				memset(m_GenState[g], 0, sizeof(m_GenState[g]));
			const CVoicingFilter& F = m_pGenFilters[m_GenFilter[g]];
			for (unsigned i = 0; i < nFrames; ++i)
				pBuf[i] = F.Process(m_GenState[g], pBuf[i]);
		}
		m_GenIdle[g] = 0;
	}

	// --- 3. průchod: kontakty kláves (obálka + zákmity, perkuse) a míchání do sběrnic
	float Bus[MaxBuses][Block];
	float Sect[MaxSectFilters][Block];
	memset(Bus, 0, sizeof(Bus));
	memset(Sect, 0, sizeof(Sect));

	// Ustálené klávesy (kontakt sepnutý, bez zákmitů) mají obálku 1: jejich odbočky
	// se jen sečtou do matice zesílení (generátor x cíl) a každý generátor se pak
	// přimíchá jednou. Po vzorcích se počítají jen klávesy v náběhu a doznění.
	unsigned nTouched = 0;
	for (unsigned a = 0; a < m_nActiveKeys;)
	{
		const uint8_t nKey = m_ActiveList[a];
		TKey& K = m_Keys[nKey];

		float Gate[Block], Perc[Block];
		const bool bSteady = K.bDown && !K.nBounce && K.nLevel >= 0.9999f;
		if (bSteady)
		{
			K.nLevel = 1.0f;
			for (unsigned i = 0; i < nFrames; ++i)
			{
				K.nPerc *= m_nPercCoef;
				Perc[i] = K.nPerc;
			}
		}
		else for (unsigned i = 0; i < nFrames; ++i)
		{
			if (K.nBounce)
			{
				--K.nBounce;
				if (--K.nBounceNext == 0)
				{
					K.nTarget = K.nTarget > 0.5f ? 0.0f : 1.0f;
					K.nBounceNext = 1 + static_cast<uint32_t>(Random() * 0.0005f * fs);
				}
				if (!K.nBounce)
					K.nTarget = K.bDown ? 1.0f : 0.0f;
			}
			K.nLevel += (K.nTarget - K.nLevel) * (K.nTarget > K.nLevel ? m_nAttackCoef : m_nReleaseCoef);
			K.nPerc *= m_nPercCoef;
			Gate[i] = K.nLevel;
			Perc[i] = K.nLevel * K.nPerc;
		}

		const TTap* Taps = m_KeyTaps[nKey];
		const unsigned nTaps = m_nKeyTaps[nKey];
		for (unsigned t = 0; t < nTaps; ++t)
		{
			const TTap& T = Taps[t];
			if (bSteady && !T.bPerc)
			{
				const unsigned nIndex = T.nGen * 16u + T.nTarget;
				if (m_TapGain[nIndex] == 0.0f)
					m_Touched[nTouched++] = static_cast<uint16_t>(nIndex);
				m_TapGain[nIndex] += T.nGain;
				continue;
			}
			float* pDest = T.nTarget >= 8 ? Sect[T.nTarget - 8] : Bus[T.nTarget];
			const float* pEnv = T.bPerc ? Perc : Gate;
			const float* pGen = m_GenBuf[T.nGen];
			for (unsigned i = 0; i < nFrames; ++i)
				pDest[i] += T.nGain * pEnv[i] * pGen[i];
		}

		// Uvolněná klávesa po doznění ze seznamu
		if (!K.bDown && !K.nBounce && K.nLevel < 1e-4f)
		{
			K.bActive = false;
			m_ActiveList[a] = m_ActiveList[--m_nActiveKeys];
			continue;
		}
		++a;
	}
	for (unsigned t = 0; t < nTouched; ++t)
	{
		const unsigned nIndex = m_Touched[t];
		const unsigned nTarget = nIndex % 16u;
		float* pDest = nTarget >= 8 ? Sect[nTarget - 8] : Bus[nTarget];
		const float* pGen = m_GenBuf[nIndex / 16u];
		const float nGain = m_TapGain[nIndex];
		m_TapGain[nIndex] = 0.0f;
		for (unsigned i = 0; i < nFrames; ++i)
			pDest[i] += nGain * pGen[i];
	}

	// --- Hlasy: filtr sběrnice (u flétny Farfisa součet filtrů oktávových sekcí)
	float Organ[Block] = {};
	for (unsigned v = 0; v < M.nVoices && v < MaxBuses; ++v)
	{
		const TVoice& V = M.pVoices[v];
		float nGain = V.nGain;
		if (V.nStop >= 0)
			nGain *= m_StopLevel[V.nStop];
		if (nGain <= 0.0f)
			continue;
		if (V.bSectioned)
		{
			for (unsigned s = 0; s < M.nSectFilters && s < MaxSectFilters; ++s)
				for (unsigned i = 0; i < nFrames; ++i)
					Organ[i] += nGain * m_SectFilter[s].Process(m_SectState[s], Sect[s][i]);
		}
		else if (V.pFilter)
		{
			for (unsigned i = 0; i < nFrames; ++i)
				Organ[i] += nGain * m_BusFilter[v].Process(m_BusState[v], Bus[V.nInput][i]);
		}
		else
		{
			for (unsigned i = 0; i < nFrames; ++i)
				Organ[i] += nGain * Bus[V.nInput][i];
		}
	}

	// --- Výstupní řetězec: jas, předzesilovač se saturací, hlasitost, DC blok
	const float nToneCoef = OnePoleCoef(1500.0f, fs);
	const float nBright = std::pow(2.0f, (m_nBright - 64) / 32.0f);
	const float nDrive = M.nDrive * (m_nDrive / 64.0f);
	// Vstup předzesilovače: akord 4 kláves běžné registrace ~0,3 (sběrnice sčítají
	// obdélníky s úrovní 1, nOutGain vyrovnává modely); saturace tanh je pro malé
	// signály s jednotkovým zesílením, plné registrace stlačuje
	const float nInGain = MixLevel * M.nOutGain;
	const float nPreGain = 1.0f + 6.0f * nDrive;
	const float nPostGain = OutputLevel / nPreGain;
	const float nExpr = m_nExpression / 127.0f, nVol = m_nVolume / 127.0f;
	const float nTargetGain = nExpr * nExpr * nVol * nVol;
	const float nGainStep = (nTargetGain - m_nGainSmooth) / nFrames;
	const float nDCCoef = 1.0f - TwoPi * 10.0f / fs;

	// Leslie: rychlost rotorů se blíží k cíli (zrychlení výškového rychlejší)
	const bool bFast = m_nLeslieSpeed >= 64;
	const float nBlockS = nFrames / fs;
	m_nHornSpeed += ((bFast ? HornFast : HornSlow) - m_nHornSpeed) * (1.0f - std::exp(-nBlockS / HornAccel));
	m_nDrumSpeed += ((bFast ? DrumFast : DrumSlow) - m_nDrumSpeed) * (1.0f - std::exp(-nBlockS / DrumAccel));
	const float nLeslieMix = m_nLeslieMix / 127.0f;
	const float nReverb = m_nReverb / 127.0f;
	const unsigned nMask = m_nLeslieLen - 1;

	for (unsigned i = 0; i < nFrames; ++i)
	{
		float x = Organ[i];
		m_nToneLP += (x - m_nToneLP) * nToneCoef;
		x = m_nToneLP + (x - m_nToneLP) * nBright;
		x = PadeTanh(nPreGain * nInGain * x) * nPostGain;
		m_nGainSmooth += nGainStep;
		x *= m_nGainSmooth;
		const float y = x - m_nDCIn + nDCCoef * m_nDCState;
		m_nDCIn = x;
		m_nDCState = y;

		float l = y, r = y;
		if (nLeslieMix > 0.0f)
		{
			// Výškový rotor: Dopplerův posun zpožděním + AM, basový rotor jen AM
			m_nHornPhase += m_nHornSpeed / fs;
			if (m_nHornPhase >= 1.0f)
				m_nHornPhase -= 1.0f;
			m_nDrumPhase += m_nDrumSpeed / fs;
			if (m_nDrumPhase >= 1.0f)
				m_nDrumPhase -= 1.0f;
			const float sh = std::sin(TwoPi * m_nHornPhase), ch = std::cos(TwoPi * m_nHornPhase);
			const float sd = std::sin(TwoPi * m_nDrumPhase);

			m_nLeslieLow += (y - m_nLeslieLow) * m_nLeslieSplit;
			const float nHigh = y - m_nLeslieLow;
			m_pLeslieBuf[m_nLesliePos] = nHigh;

			auto Tap = [&](float nDelay) {
				const float p = static_cast<float>(m_nLesliePos) - nDelay * fs;
				const float pf = std::floor(p);
				const float f = p - pf;
				const unsigned i0 = static_cast<unsigned>(static_cast<int>(pf)) & nMask;
				const unsigned i1 = (i0 + 1) & nMask;
				return m_pLeslieBuf[i0] + f * (m_pLeslieBuf[i1] - m_pLeslieBuf[i0]);
			};
			const float hl = Tap(0.0012f + 0.00030f * sh) * (1.0f + 0.35f * ch);
			const float hr = Tap(0.0012f - 0.00030f * sh) * (1.0f - 0.35f * ch);
			const float dl = m_nLeslieLow * (1.0f + 0.20f * sd);
			const float dr = m_nLeslieLow * (1.0f - 0.20f * sd);
			m_nLesliePos = (m_nLesliePos + 1) & nMask;

			l = y + (hl + dl - y) * nLeslieMix;
			r = y + (hr + dr - y) * nLeslieMix;
		}

		if (nReverb > 0.0f)
		{
			// Schroeder/Freeverb: 4 hřebenové filtry s tlumením + 2 všepropustné na kanál
			const float nIn = (l + r) * 0.5f * 0.03f;
			float Wet[2] = {0.0f, 0.0f};
			for (unsigned k = 0; k < 8; ++k)
			{
				float* pBuf = m_pReverbBuf + m_CombOff[k];
				const float o = pBuf[m_CombPos[k]];
				m_CombLP[k] = o * 0.75f + m_CombLP[k] * 0.25f;
				pBuf[m_CombPos[k]] = nIn + m_CombLP[k] * 0.82f;
				if (++m_CombPos[k] >= m_CombLen[k])
					m_CombPos[k] = 0;
				Wet[k / 4] += o;
			}
			for (unsigned k = 0; k < 4; ++k)
			{
				float* pBuf = m_pReverbBuf + m_APOff[k];
				const float b = pBuf[m_APPos[k]];
				float& w = Wet[k / 2];
				pBuf[m_APPos[k]] = w + b * 0.5f;
				w = b - w;
				if (++m_APPos[k] >= m_APLen[k])
					m_APPos[k] = 0;
			}
			l += Wet[0] * nReverb;
			r += Wet[1] * nReverb;
		}

		pOut[2 * i] = l;
		pOut[2 * i + 1] = r;
	}
}
