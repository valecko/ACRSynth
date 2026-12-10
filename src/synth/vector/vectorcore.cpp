//
// vectorcore.cpp
//
// ACRSynth: jádro enginu Vector (viz vectorcore.h). Vlastní kód.
//
// This file is part of ACRSynth (mt32-pi fork), GPLv3+.
//

#include <algorithm>
#include <cmath>
#include <cstring>
#include <new>

#include "synth/vector/vectorcore.h"
#include "synth/vector/vectorwaves.h"

namespace
{
	constexpr float Pi = 3.14159265358979f;
	constexpr float MaxHarmonicRatio = 0.45f; // nejvyšší harmonická < 0,45 × fs
	constexpr float VoiceGain = 0.35f;
	constexpr float EnvFloor = 1e-4f;
	constexpr float Drive = 0.3f;             // saturace vstupu filtru (sinus 0 dB: H3 ~ -40 dB)

	enum TStage : uint8_t
	{
		Off,
		Attack,
		Decay,
		Sustain,
		Release,
	};

	inline float Clamp(float n, float nMin, float nMax) { return n < nMin ? nMin : n > nMax ? nMax : n; }

	// Rychlá náhrada tanh (Padé), |x| <= 3
	inline float SoftClip(float x)
	{
		x = Clamp(x, -3.0f, 3.0f);
		const float x2 = x * x;
		return x * (27.0f + x2) / (27.0f + 9.0f * x2);
	}

	// Časy z knobů: 0..127 -> 2 ms .. 10 s exponenciálně
	inline float KnobTime(uint8_t nValue) { return 0.002f * exp2f(nValue * (12.3f / 127.0f)); }
}

// Koeficienty obálky pro krok nStep vzorků
void CVectorCore::TEnvCoefs::Set(const TEnvelope& Env, unsigned nStep, float nRate)
{
	nAttackInc = nStep / std::max(Env.nAttack * nRate, 1.0f);
	nDecayCoef = std::exp(-4.6f * nStep / std::max(Env.nDecay * nRate, 1.0f));
	nReleaseCoef = std::exp(-4.6f * nStep / std::max(Env.nRelease * nRate, 1.0f));
	nSustain = Clamp(Env.nSustain, 0.0f, 1.0f);
}

struct TVectorEnv
{
	uint8_t nStage;
	float nLevel;

	void Start() { nStage = Attack; }
	void ReleaseStage()
	{
		if (nStage != Off)
			nStage = Release;
	}
	inline void Step(const CVectorCore::TEnvCoefs& c)
	{
		switch (nStage)
		{
		case Attack:
			nLevel += c.nAttackInc;
			if (nLevel >= 1.0f)
			{
				nLevel = 1.0f;
				nStage = Decay;
			}
			break;
		case Decay:
			nLevel = c.nSustain + (nLevel - c.nSustain) * c.nDecayCoef;
			if (nLevel - c.nSustain < EnvFloor)
			{
				nLevel = c.nSustain;
				nStage = Sustain;
			}
			break;
		case Sustain:
			nLevel = c.nSustain;
			break;
		case Release:
			nLevel *= c.nReleaseCoef;
			if (nLevel < EnvFloor)
			{
				nLevel = 0.0f;
				nStage = Off;
			}
			break;
		default:
			break;
		}
	}
};

struct TVectorOsc
{
	uint32_t nPhase[2];   // 0 = aktuální vlna, 1 = následující krok řady (crossfade)
	float nStepTime;      // vzorků od začátku kroku řady
	uint8_t nStep, nNextStep;
	bool bFading;
};

struct TVectorVoice
{
	bool bActive;
	bool bGate;           // klávesa drží (nebo pedál)
	bool bSustained;      // klávesa puštěna, drží pedál
	uint8_t nNote;
	float nVelocity;      // 0..1
	unsigned nAge;

	TVectorOsc Osc[4];

	// Obálka vektoru: úsek z (nStartX, nStartY) do bodu nTarget
	int nTarget;
	int nDirection;
	float nSegmentPos, nSegmentTime;
	float nStartX, nStartY, nEnvX, nEnvY;
	bool bHolding;
	float nX, nY;
	float Weights[4];

	TVectorEnv Amp, Filter;
	float State[4];       // stavy filtru (ladder)
};

CVectorCore::CVectorCore(unsigned nSampleRate)
	: m_nSampleRate(nSampleRate),
	  m_nInvRate(1.0f / nSampleRate),
	  m_pTables(nullptr),
	  m_pVoices(nullptr),
	  m_nVoices(0),
	  m_pChorus(nullptr),
	  m_nChorusPos(0),
	  m_nChorusPhase(0.0f),
	  m_Mode(TMode::VS),
	  m_nPreset(0),
	  m_Params(GetPreset(TMode::VS, 0)),
	  m_nPitchBend(0.0f),
	  m_nPitchBendRange(2),
	  m_nAge(0),
	  m_nLastX(0.0f),
	  m_nLastY(0.0f)
{
	ResetControllers();
	m_nCC7 = 100;
	m_nVolume = m_nCC7 / 127.0f;
	m_nLFOPhase = 0.0f;
}

CVectorCore::~CVectorCore()
{
	delete[] m_pTables;
	delete[] m_pVoices;
	delete[] m_pChorus;
}

bool CVectorCore::Initialize(unsigned nVoices)
{
	m_nVoices = std::min(std::max(nVoices, 1u), MaxVoices);
	m_pTables = new (std::nothrow) float[WaveCount * MipLevels * (TableSize + 1)];
	m_pVoices = new (std::nothrow) TVectorVoice[m_nVoices];
	m_pChorus = new (std::nothrow) float[ChorusSize];
	if (!m_pTables || !m_pVoices || !m_pChorus)
		return false;

	std::memset(m_pVoices, 0, sizeof(TVectorVoice) * m_nVoices);
	std::memset(m_pChorus, 0, sizeof(float) * ChorusSize);
	GenerateWaves();
	LoadPreset(GetPreset(m_Mode, 0));
	return true;
}

// Aditivní syntéza tabulek: úroveň L má harmonické 1..(512 >> L), normalizace podle
// úrovně 0 (stejná hlasitost ve všech oktávách). Sinus z celočíselné tabulky.
void CVectorCore::GenerateWaves()
{
	constexpr unsigned MaxHarmonics = TableSize / 2;
	static float Sin[TableSize];
	for (unsigned j = 0; j < TableSize; ++j)
		Sin[j] = std::sin(2.0f * Pi * j / TableSize);

	float Amplitude[MaxHarmonics], Phase[MaxHarmonics];
	unsigned PhaseIndex[MaxHarmonics];

	for (unsigned nWave = 0; nWave < WaveCount; ++nWave)
	{
		VectorWaveSpectrum(nWave, Amplitude, Phase, MaxHarmonics);
		for (unsigned n = 0; n < MaxHarmonics; ++n)
			PhaseIndex[n] = static_cast<unsigned>(Phase[n] * TableSize) & (TableSize - 1);

		float nNorm = 1.0f;
		for (unsigned nLevel = 0; nLevel < MipLevels; ++nLevel)
		{
			float* pTable = m_pTables + (nWave * MipLevels + nLevel) * (TableSize + 1);
			std::memset(pTable, 0, sizeof(float) * TableSize);
			const unsigned nHarmonics = MaxHarmonics >> nLevel;
			for (unsigned n = 0; n < nHarmonics; ++n)
			{
				const float a = Amplitude[n];
				if (a == 0.0f)
					continue;
				const unsigned nHarmonic = n + 1;
				for (unsigned j = 0; j < TableSize; ++j)
					pTable[j] += a * Sin[(nHarmonic * j + PhaseIndex[n]) & (TableSize - 1)];
			}

			if (nLevel == 0)
			{
				float nPeak = 0.0f;
				for (unsigned j = 0; j < TableSize; ++j)
					nPeak = std::max(nPeak, std::fabs(pTable[j]));
				nNorm = nPeak > 0.0f ? 1.0f / nPeak : 0.0f;
			}
			for (unsigned j = 0; j < TableSize; ++j)
				pTable[j] *= nNorm;
			pTable[TableSize] = pTable[0];
		}
	}
}

// Tabulka s nejvíce harmonickými, které při daném kroku fáze (periody/vzorek)
// zůstanou pod 0,45 × fs
const float* CVectorCore::GetTable(unsigned nWave, float nIncrement) const
{
	unsigned nLevel = 0;
	unsigned nHarmonics = TableSize / 2;
	while (nLevel < MipLevels - 1 && nHarmonics * nIncrement > MaxHarmonicRatio)
	{
		nHarmonics >>= 1;
		++nLevel;
	}
	return m_pTables + (nWave % WaveCount * MipLevels + nLevel) * (TableSize + 1);
}

void CVectorCore::SetMode(TMode Mode)
{
	m_Mode = Mode;
	SetPreset(0);
}

void CVectorCore::SetPreset(unsigned nIndex)
{
	if (nIndex >= GetPresetCount(m_Mode))
		return;
	m_nPreset = nIndex;
	LoadPreset(GetPreset(m_Mode, nIndex));
}

void CVectorCore::LoadPreset(const TPreset& Preset)
{
	m_Params = Preset;
	m_AmpCoefs.Set(m_Params.AmpEnv, 1, static_cast<float>(m_nSampleRate));
	m_FilterCoefs.Set(m_Params.FilterEnv, BlockSize, static_cast<float>(m_nSampleRate));
}

void CVectorCore::ResetControllers()
{
	m_nJoyX = m_nJoyY = 0.0f;
	m_nModWheel = 0.0f;
	m_nAftertouch = 0.0f;
	m_nRateScale = 1.0f;
	m_nPitchBend = 0.0f;
	m_nCC11 = 127;
	m_bSustain = false;
	m_nVolume = m_nCC7 / 127.0f;
}

// ---- MIDI ----

void CVectorCore::ShortMessage(uint32_t nMessage)
{
	const uint8_t nStatus = nMessage & 0xF0;
	const uint8_t nData1 = (nMessage >> 8) & 0x7F;
	const uint8_t nData2 = (nMessage >> 16) & 0x7F;

	switch (nStatus)
	{
	case 0x90:
		if (nData2)
			NoteOn(nData1, nData2);
		else
			NoteOff(nData1);
		break;
	case 0x80:
		NoteOff(nData1);
		break;
	case 0xB0:
		ControlChange(nData1, nData2);
		break;
	case 0xD0:
		m_nAftertouch = nData1 / 127.0f;
		break;
	case 0xE0:
		m_nPitchBend = (((nData2 << 7) | nData1) - 8192) / 8192.0f * m_nPitchBendRange;
		break;
	default:
		break;
	}
}

void CVectorCore::ControlChange(uint8_t nCC, uint8_t nValue)
{
	const float nNorm = nValue / 127.0f;
	bool bAmpChanged = false, bFilterChanged = false;

	switch (nCC)
	{
	case 1: m_nModWheel = nNorm; break;
	case 7: m_nCC7 = nValue; m_nVolume = m_nCC7 / 127.0f * m_nCC11 / 127.0f; break;
	case 11: m_nCC11 = nValue; m_nVolume = m_nCC7 / 127.0f * m_nCC11 / 127.0f; break;
	case 64:
		m_bSustain = nValue >= 64;
		if (!m_bSustain)
			for (unsigned i = 0; i < m_nVoices; ++i)
				if (m_pVoices[i].bActive && m_pVoices[i].bSustained)
					ReleaseVoice(m_pVoices[i]);
		break;
	case 120: AllNotesOff(); break;
	case 121: ResetControllers(); break;
	case 123:
		for (unsigned i = 0; i < m_nVoices; ++i)
			if (m_pVoices[i].bActive && m_pVoices[i].bGate)
				ReleaseVoice(m_pVoices[i]);
		break;

	case CCVectorX: m_nJoyX = Clamp((nValue - 64) / 63.0f, -1.0f, 1.0f); break;
	case CCVectorY: m_nJoyY = Clamp((nValue - 64) / 63.0f, -1.0f, 1.0f); break;
	case CCVectorRate: m_nRateScale = exp2f((nValue - 64) / 32.0f); break;
	case CCLFOVector: m_Params.nLFOVector = nNorm; break;
	case CCCutoff: m_Params.nCutoff = nNorm; break;
	case CCResonance: m_Params.nResonance = nNorm; break;
	case CCAttack: m_Params.AmpEnv.nAttack = KnobTime(nValue); bAmpChanged = true; break;
	case CCDecay:
		m_Params.AmpEnv.nDecay = m_Params.FilterEnv.nDecay = KnobTime(nValue);
		bAmpChanged = bFilterChanged = true;
		break;
	case CCRelease:
		m_Params.AmpEnv.nRelease = m_Params.FilterEnv.nRelease = KnobTime(nValue);
		bAmpChanged = bFilterChanged = true;
		break;
	case CCLFORate: m_Params.nLFORate = 0.05f * exp2f(nValue * (8.6f / 127.0f)); break;
	case CCVibrato: m_Params.nLFOPitch = nNorm * 50.0f; break;
	case CCFilterEnv: m_Params.nFilterEnv = nNorm * 8.0f; break;
	case CCChorus: m_Params.nChorus = nNorm; break;
	default: break;
	}

	if (bAmpChanged)
		m_AmpCoefs.Set(m_Params.AmpEnv, 1, static_cast<float>(m_nSampleRate));
	if (bFilterChanged)
		m_FilterCoefs.Set(m_Params.FilterEnv, BlockSize, static_cast<float>(m_nSampleRate));
}

void CVectorCore::NoteOn(uint8_t nNote, uint8_t nVelocity)
{
	// Stejná nota znovu = týž hlas, jinak volný, nejstarší uvolněný, nejstarší
	TVectorVoice* pSame = nullptr;
	TVectorVoice* pFree = nullptr;
	TVectorVoice* pReleased = nullptr;
	TVectorVoice* pOldest = nullptr;
	for (unsigned i = 0; i < m_nVoices; ++i)
	{
		TVectorVoice& V = m_pVoices[i];
		if (V.bActive && V.nNote == nNote)
			pSame = &V;
		else if (!V.bActive)
		{
			if (!pFree)
				pFree = &V;
		}
		else if (!V.bGate && (!pReleased || V.nAge < pReleased->nAge))
			pReleased = &V;
		if (!pOldest || V.nAge < pOldest->nAge)
			pOldest = &V;
	}

	TVectorVoice* pVoice = pSame ? pSame : pFree ? pFree : pReleased ? pReleased : pOldest;
	StartVoice(*pVoice, nNote, nVelocity);
}

void CVectorCore::StartVoice(TVectorVoice& Voice, uint8_t nNote, uint8_t nVelocity)
{
	const bool bRetrigger = Voice.bActive;
	Voice.bActive = true;
	Voice.bGate = true;
	Voice.bSustained = false;
	Voice.nNote = nNote;
	Voice.nVelocity = nVelocity / 127.0f;
	Voice.nAge = ++m_nAge;

	for (unsigned i = 0; i < 4; ++i)
	{
		TVectorOsc& Osc = Voice.Osc[i];
		Osc.nPhase[0] = Osc.nPhase[1] = 0;
		Osc.nStepTime = 0.0f;
		Osc.nStep = Osc.nNextStep = 0;
		Osc.bFading = false;
	}

	// Obálka vektoru od bodu 0 k bodu 1
	Voice.nEnvX = Voice.nStartX = m_Params.Points[0].nX;
	Voice.nEnvY = Voice.nStartY = m_Params.Points[0].nY;
	Voice.nTarget = 1;
	Voice.nDirection = 1;
	Voice.nSegmentPos = 0.0f;
	Voice.nSegmentTime = m_Params.Times[0];
	Voice.bHolding = false;
	Voice.nX = Voice.nEnvX;
	Voice.nY = Voice.nEnvY;
	Voice.Weights[0] = -1.0f; // spočítat v prvním bloku

	// Nový hlas od nuly, přehraný hlas plynule z aktuální úrovně
	if (!bRetrigger)
	{
		Voice.Amp.nLevel = 0.0f;
		Voice.Filter.nLevel = 0.0f;
		std::memset(Voice.State, 0, sizeof(Voice.State));
	}
	Voice.Amp.Start();
	Voice.Filter.Start();
}

void CVectorCore::NoteOff(uint8_t nNote)
{
	for (unsigned i = 0; i < m_nVoices; ++i)
	{
		TVectorVoice& V = m_pVoices[i];
		if (!V.bActive || !V.bGate || V.bSustained || V.nNote != nNote)
			continue;
		if (m_bSustain)
			V.bSustained = true;
		else
			ReleaseVoice(V);
	}
}

void CVectorCore::ReleaseVoice(TVectorVoice& Voice)
{
	Voice.bGate = false;
	Voice.bSustained = false;
	Voice.Amp.ReleaseStage();
	Voice.Filter.ReleaseStage();

	// Obálka vektoru jde z aktuální polohy do bodu 4
	Voice.nStartX = Voice.nEnvX;
	Voice.nStartY = Voice.nEnvY;
	Voice.nTarget = 4;
	Voice.nDirection = 1;
	Voice.nSegmentPos = 0.0f;
	Voice.nSegmentTime = m_Params.Times[3];
	Voice.bHolding = false;
}

void CVectorCore::AllNotesOff()
{
	for (unsigned i = 0; i < m_nVoices; ++i)
	{
		m_pVoices[i].bActive = false;
		m_pVoices[i].bGate = false;
		m_pVoices[i].Amp.nStage = Off;
		m_pVoices[i].Amp.nLevel = 0.0f;
	}
	if (m_pChorus)
		std::memset(m_pChorus, 0, sizeof(float) * ChorusSize);
	m_bSustain = false;
}

unsigned CVectorCore::GetActiveVoices() const
{
	unsigned nCount = 0;
	for (unsigned i = 0; i < m_nVoices; ++i)
		nCount += m_pVoices[i].bActive;
	return nCount;
}

// ---- Obálka vektoru ----

void CVectorCore::UpdateVector(TVectorVoice& Voice, float nSeconds)
{
	const TPreset& P = m_Params;

	// Několik úseků za blok jen u nulových časů (omezeno kvůli smyčce z nulových časů)
	for (int nGuard = 0; nGuard < 4 && !Voice.bHolding; ++nGuard)
	{
		if (Voice.nSegmentTime > 0.0f)
			Voice.nSegmentPos += nSeconds / Voice.nSegmentTime;
		else
			Voice.nSegmentPos = 1.0f;
		nSeconds = 0.0f;

		const TVectorPoint& Target = P.Points[Voice.nTarget];
		if (Voice.nSegmentPos < 1.0f)
		{
			Voice.nEnvX = Voice.nStartX + (Target.nX - Voice.nStartX) * Voice.nSegmentPos;
			Voice.nEnvY = Voice.nStartY + (Target.nY - Voice.nStartY) * Voice.nSegmentPos;
			break;
		}

		// Bod dosažen: další úsek
		Voice.nEnvX = Voice.nStartX = Target.nX;
		Voice.nEnvY = Voice.nStartY = Target.nY;
		Voice.nSegmentPos = 0.0f;

		const int nCurrent = Voice.nTarget;
		int nNext = -1;
		float nTime = 0.0f;
		if (nCurrent == 4 || !Voice.bGate)
			nNext = -1;
		else if (P.nLoopStart < 0 || nCurrent < P.nLoopStart)
		{
			if (nCurrent < 3)
			{
				nNext = nCurrent + 1;
				nTime = P.Times[nCurrent];
			}
		}
		else if (P.bLoopBackForth)
		{
			if (Voice.nDirection > 0 && nCurrent >= 3)
				Voice.nDirection = -1;
			else if (Voice.nDirection < 0 && nCurrent <= P.nLoopStart)
				Voice.nDirection = 1;
			nNext = nCurrent + Voice.nDirection;
			if (nNext < P.nLoopStart || nNext > 3 || nNext == nCurrent)
				nNext = -1;
			else
				nTime = Voice.nDirection > 0 ? P.Times[nNext - 1] : P.Times[nCurrent - 1];
		}
		else if (nCurrent < 3)
		{
			nNext = nCurrent + 1;
			nTime = P.Times[nCurrent];
		}
		else
		{
			// skok na začátek smyčky (u smyčky od bodu 0 uzavře kruh)
			nNext = P.nLoopStart;
			nTime = P.Times[P.nLoopStart];
		}

		if (nNext < 0)
		{
			Voice.bHolding = true;
			break;
		}
		Voice.nTarget = nNext;
		Voice.nSegmentTime = nTime;
	}
}

// ---- Řady vln ----

namespace
{
	inline unsigned StepSamples(unsigned nMs, float nRate) { return std::max(1u, static_cast<unsigned>(nMs * nRate * 0.001f)); }
}

void CVectorCore::UpdateSequences(TVectorVoice& Voice, unsigned nSamples)
{
	const float nAdvance = nSamples * m_nRateScale;
	for (unsigned i = 0; i < 4; ++i)
	{
		const int nSeq = m_Params.Osc[i].nSequence;
		if (nSeq < 0 || nSeq >= static_cast<int>(SequenceCount))
			continue;
		const TSequence& Seq = Sequences[nSeq];
		TVectorOsc& Osc = Voice.Osc[i];
		Osc.nStep %= Seq.nSteps;
		Osc.nStepTime += nAdvance;
		const unsigned nDuration = StepSamples(Seq.Steps[Osc.nStep].nDuration, static_cast<float>(m_nSampleRate));
		if (Osc.nStepTime >= nDuration)
		{
			if (!Osc.bFading)
				Osc.nPhase[1] = Osc.nPhase[0];
			Osc.nPhase[0] = Osc.nPhase[1];
			Osc.nStep = Osc.bFading ? Osc.nNextStep : static_cast<uint8_t>(Osc.nStep + 1 < Seq.nSteps ? Osc.nStep + 1 : Seq.nLoopStart);
			Osc.nStepTime = std::min(Osc.nStepTime - nDuration, static_cast<float>(nDuration));
			Osc.bFading = false;
		}
	}
}

// ---- Render ----

void CVectorCore::Render(float* pOut, size_t nFrames)
{
	while (nFrames)
	{
		const size_t nCount = std::min(nFrames, BlockSize);
		RenderBlock(pOut, nCount);
		pOut += nCount * 2;
		nFrames -= nCount;
	}
}

void CVectorCore::RenderBlock(float* pOut, size_t nFrames)
{
	float Mono[BlockSize] = {};

	// Globální LFO (sinus a kosinus = kruh vektoru)
	const float nLFO = std::sin(2.0f * Pi * m_nLFOPhase);
	const float nLFOCos = std::cos(2.0f * Pi * m_nLFOPhase);
	m_nLFOPhase += m_Params.nLFORate * nFrames * m_nInvRate;
	m_nLFOPhase -= std::floor(m_nLFOPhase);

	unsigned nNewest = 0;
	for (unsigned i = 0; i < m_nVoices; ++i)
	{
		TVectorVoice& V = m_pVoices[i];
		if (!V.bActive)
			continue;
		RenderVoice(V, Mono, nFrames, nLFO, nLFOCos);
		if (V.nAge > nNewest)
		{
			nNewest = V.nAge;
			m_nLastX = V.nX;
			m_nLastY = V.nY;
		}
	}

	// Stereo chorus: dvě odbočky zpožďovací linky s LFO posunutým o 90°
	const float nMix = Clamp(m_Params.nChorus, 0.0f, 1.0f);
	const float nVolume = m_nVolume;
	if (nMix < 0.001f)
	{
		for (size_t i = 0; i < nFrames; ++i)
			pOut[2 * i] = pOut[2 * i + 1] = Mono[i] * nVolume;
		return;
	}

	const float nRate = static_cast<float>(m_nSampleRate);
	const float nDelayL = (0.007f + 0.002f * std::sin(2.0f * Pi * m_nChorusPhase)) * nRate;
	const float nDelayR = (0.007f + 0.002f * std::cos(2.0f * Pi * m_nChorusPhase)) * nRate;
	m_nChorusPhase += 0.45f * nFrames * m_nInvRate;
	m_nChorusPhase -= std::floor(m_nChorusPhase);
	const float nDry = 1.0f - 0.35f * nMix, nWet = 0.6f * nMix;

	for (size_t i = 0; i < nFrames; ++i)
	{
		m_pChorus[m_nChorusPos] = Mono[i];
		float Taps[2];
		const float Delays[2] = {nDelayL, nDelayR};
		for (unsigned c = 0; c < 2; ++c)
		{
			const float nPos = m_nChorusPos + ChorusSize - Delays[c];
			const unsigned nIndex = static_cast<unsigned>(nPos);
			const float nFrac = nPos - nIndex;
			const float a = m_pChorus[nIndex & (ChorusSize - 1)];
			const float b = m_pChorus[(nIndex + 1) & (ChorusSize - 1)];
			Taps[c] = a + (b - a) * nFrac;
		}
		m_nChorusPos = (m_nChorusPos + 1) & (ChorusSize - 1);
		pOut[2 * i] = (Mono[i] * nDry + Taps[0] * nWet) * nVolume;
		pOut[2 * i + 1] = (Mono[i] * nDry + Taps[1] * nWet) * nVolume;
	}
}

void CVectorCore::RenderVoice(TVectorVoice& V, float* pMono, size_t nFrames, float nLFO, float nLFOCos)
{
	const TPreset& P = m_Params;
	const float nRate = static_cast<float>(m_nSampleRate);

	// Poloha vektoru: obálka + joystick + mod wheel (X) + aftertouch (Y) + LFO (kruh)
	UpdateVector(V, nFrames * m_nInvRate * m_nRateScale);
	V.nX = Clamp(V.nEnvX + m_nJoyX + m_nModWheel + P.nLFOVector * nLFO, -1.0f, 1.0f);
	V.nY = Clamp(V.nEnvY + m_nJoyY + m_nAftertouch + P.nLFOVector * nLFOCos, -1.0f, 1.0f);

	// Diamant VS: otočením o 45° na čtverec (A 0,0  B 1,0  C 1,1  D 0,1), bilineárně
	const float u = Clamp((V.nX + V.nY + 1.0f) * 0.5f, 0.0f, 1.0f);
	const float v = Clamp((V.nX - V.nY + 1.0f) * 0.5f, 0.0f, 1.0f);
	const float Target[4] = {(1.0f - u) * (1.0f - v), u * (1.0f - v), u * v, (1.0f - u) * v};
	if (V.Weights[0] < 0.0f)
		std::memcpy(V.Weights, Target, sizeof(Target));

	// Oscilátory: tabulky, kroky fáze, plynulé váhy a crossfade kroků řady
	struct
	{
		const float* pTable[2];
		uint32_t nInc[2];
		float nWeight, nWeightStep, nFade, nFadeStep;
		bool bFading;
	} Osc[4];
	unsigned nOscs = 0;
	unsigned OscIndex[4];

	const float nInvBlock = 1.0f / nFrames;
	const float nBase = V.nNote - 69 + m_nPitchBend + P.nLFOPitch * 0.01f * nLFO;
	for (unsigned i = 0; i < 4; ++i)
	{
		const float w0 = V.Weights[i], w1 = Target[i];
		V.Weights[i] = w1;
		if (w0 < 1e-4f && w1 < 1e-4f)
			continue;

		const TOscillator& Spec = P.Osc[i];
		TVectorOsc& State = V.Osc[i];
		auto& O = Osc[nOscs];
		const float nSemitones = nBase + Spec.nCoarse + Spec.nFine * 0.01f;

		unsigned Waves[2] = {Spec.nWave, Spec.nWave};
		float Transpose[2] = {0.0f, 0.0f};
		O.bFading = false;
		O.nFade = O.nFadeStep = 0.0f;
		if (Spec.nSequence >= 0 && Spec.nSequence < static_cast<int>(SequenceCount))
		{
			const TSequence& Seq = Sequences[Spec.nSequence];
			State.nStep %= Seq.nSteps;
			const TStep& Step = Seq.Steps[State.nStep];
			const float nDuration = static_cast<float>(StepSamples(Step.nDuration, nRate));
			const float nCrossfade = std::min(static_cast<float>(StepSamples(Step.nCrossfade, nRate)), nDuration);
			const float nFadeStart = nDuration - nCrossfade;
			const float nEnd = State.nStepTime + nFrames * m_nRateScale;
			if (!State.bFading && nEnd >= nFadeStart)
			{
				State.bFading = true;
				State.nNextStep = static_cast<uint8_t>(State.nStep + 1 < Seq.nSteps ? State.nStep + 1 : Seq.nLoopStart);
				State.nPhase[1] = State.nPhase[0];
			}
			Waves[0] = Step.nWave;
			Transpose[0] = Step.nSemitones;
			if (State.bFading)
			{
				State.nNextStep %= Seq.nSteps;
				const TStep& Next = Seq.Steps[State.nNextStep];
				Waves[1] = Next.nWave;
				Transpose[1] = Next.nSemitones;
				const float f0 = Clamp((State.nStepTime - nFadeStart) / nCrossfade, 0.0f, 1.0f);
				const float f1 = Clamp((nEnd - nFadeStart) / nCrossfade, 0.0f, 1.0f);
				O.bFading = true;
				O.nFade = f0;
				O.nFadeStep = (f1 - f0) * nInvBlock;
			}
		}

		for (unsigned s = 0; s < (O.bFading ? 2u : 1u); ++s)
		{
			const float nIncrement = std::min(440.0f * exp2f((nSemitones + Transpose[s]) * (1.0f / 12.0f)) * m_nInvRate, 0.49f);
			O.pTable[s] = GetTable(Waves[s], nIncrement);
			O.nInc[s] = static_cast<uint32_t>(nIncrement * 4294967296.0f);
		}
		O.nWeight = w0;
		O.nWeightStep = (w1 - w0) * nInvBlock;
		OscIndex[nOscs++] = i;
	}

	// Filtr: obálka po blocích, cutoff v oktávách
	V.Filter.Step(m_FilterCoefs);
	const float nVelocity = 1.0f - P.nVelocity + P.nVelocity * V.nVelocity;
	const float nOctaves = P.nFilterEnv * V.Filter.nLevel * nVelocity + P.nKeyTrack * (V.nNote - 60) * (1.0f / 12.0f) +
	                       P.nLFOCutoff * nLFO;
	const float nCutoff = Clamp(20.0f * exp2f(10.0f * P.nCutoff + nOctaves), 20.0f, 0.45f * nRate);
	const float g = std::tan(Pi * nCutoff * m_nInvRate);
	const float G = g / (1.0f + g);
	const float nBeta = 1.0f / (1.0f + g);
	const float k = Clamp(P.nResonance, 0.0f, 1.0f) * 3.9f;
	const float G2 = G * G, G3 = G2 * G, G4 = G3 * G;
	const float nInGain = 1.0f + 0.5f * k;
	const float nVoiceGain = VoiceGain * nVelocity;
	const TEnvCoefs& Amp = m_AmpCoefs;
	float* s = V.State;

	// Lokální kopie fází a vah (bez aliasingu přes ukazatele ve smyčce vzorků)
	uint32_t Phase0[4], Phase1[4];
	for (unsigned j = 0; j < nOscs; ++j)
	{
		Phase0[j] = V.Osc[OscIndex[j]].nPhase[0];
		Phase1[j] = V.Osc[OscIndex[j]].nPhase[1];
	}
	float s0 = s[0], s1 = s[1], s2 = s[2], s3 = s[3];
	constexpr unsigned FracBits = 32 - TableBits;
	constexpr float FracScale = 1.0f / (1u << FracBits);

	for (size_t n = 0; n < nFrames; ++n)
	{
		float x = 0.0f;
		for (unsigned j = 0; j < nOscs; ++j)
		{
			auto& O = Osc[j];
			const uint32_t p0 = Phase0[j];
			const float* t0 = O.pTable[0] + (p0 >> FracBits);
			float y = t0[0] + (t0[1] - t0[0]) * ((p0 & ((1u << FracBits) - 1)) * FracScale);
			Phase0[j] = p0 + O.nInc[0];
			if (O.bFading)
			{
				const uint32_t p1 = Phase1[j];
				const float* t1 = O.pTable[1] + (p1 >> FracBits);
				const float y1 = t1[0] + (t1[1] - t1[0]) * ((p1 & ((1u << FracBits) - 1)) * FracScale);
				Phase1[j] = p1 + O.nInc[1];
				y += (y1 - y) * O.nFade;
				O.nFade += O.nFadeStep;
			}
			x += y * O.nWeight;
			O.nWeight += O.nWeightStep;
		}

		// 4pólová dolní propust (ZDF ladder, Zavalishin), mírná saturace vstupu
		const float S = nBeta * (G3 * s0 + G2 * s1 + G * s2 + s3);
		const float uIn = SoftClip((x * nInGain - k * S) * (1.0f / (1.0f + k * G4)) * Drive) * (1.0f / Drive);
		float vv = (uIn - s0) * G;
		float lp = vv + s0;
		s0 = lp + vv;
		vv = (lp - s1) * G;
		lp = vv + s1;
		s1 = lp + vv;
		vv = (lp - s2) * G;
		lp = vv + s2;
		s2 = lp + vv;
		vv = (lp - s3) * G;
		lp = vv + s3;
		s3 = lp + vv;

		V.Amp.Step(Amp);
		pMono[n] += lp * V.Amp.nLevel * nVoiceGain;
	}

	for (unsigned j = 0; j < nOscs; ++j)
	{
		V.Osc[OscIndex[j]].nPhase[0] = Phase0[j];
		V.Osc[OscIndex[j]].nPhase[1] = Phase1[j];
	}
	s[0] = s0;
	s[1] = s1;
	s[2] = s2;
	s[3] = s3;

	// Ochrana proti denormálům a NaN ve stavu filtru
	for (unsigned st = 0; st < 4; ++st)
		if (!(std::fabs(s[st]) < 1e6f) || std::fabs(s[st]) < 1e-20f)
			s[st] = 0.0f;

	UpdateSequences(V, static_cast<unsigned>(nFrames));

	if (V.Amp.nStage == Off)
	{
		V.bActive = false;
		V.bGate = false;
	}
}
