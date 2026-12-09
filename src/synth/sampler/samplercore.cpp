//
// samplercore.cpp
//
// ACRSynth: engine Sampler – přehrávač programu (viz samplercore.h).
//
// Interpolace: tabulka koeficientů 8bodové okénkové sinc interpolace se počítá
// stejně jako v MAME (l7a1045_l6028_dsp_a.cpp, BSD-3-Clause, R. Belmont,
// O. Galibert): 4096 fází, odbočky k = -3..4, sinc(f-k) * (1 + cos(pi(f-k)/4)) / 2,
// normalizace na fázi v Q30. Odbočky za koncem smyčky pokračují od začátku smyčky
// a historie po přeskoku smyčky jsou vzorky před koncem smyčky (jako v MAME).
// Filtr S3000: Chamberlinův stavový filtr s rezonancí jako v L7A1045.
//
// This file is part of ACRSynth (mt32-pi fork), GPLv3+.
//

#include "synth/sampler/samplercore.h"

#include <cmath>
#include <cstring>

namespace
{
	constexpr unsigned ControlBlock = 16;
	constexpr unsigned Phases = 0x1000;
	constexpr float Pi = 3.14159265358979f;

	// Koeficienty interpolace [fáze][odbočka], odbočka t = vzorek idx + t - 3
	float Coefficients[Phases][8];
	bool bCoefficientsReady = false;

	void BuildCoefficients()
	{
		if (bCoefficientsReady)
			return;

		// Celočíselná tabulka přesně podle MAME (Q30), pak převod na float
		static int32_t Table[Phases][8];
		memset(Table, 0, sizeof(Table));
		Table[0][3] = 1 << 30;
		for (int nPhase = 1; nPhase <= 0x800; ++nPhase)
		{
			double Weights[8];
			double nTotal = 0;
			for (int nTap = 0; nTap < 8; ++nTap)
			{
				const double x = 3.14159265358979323846 * (static_cast<double>(nPhase) / 0x1000 - (nTap - 3));
				Weights[nTap] = (std::sin(x) / x) * (1.0 + std::cos(x / 4.0)) / 2.0;
				nTotal += Weights[nTap];
			}

			int32_t nResidual = 1 << 30;
			for (int nTap = 0; nTap < 8; ++nTap)
			{
				Table[nPhase][nTap] = (nPhase == 0x800 && nTap >= 4)
				                          ? Table[nPhase][7 - nTap]
				                          : static_cast<int32_t>(std::lround(Weights[nTap] * (1 << 30) / nTotal));
				nResidual -= Table[nPhase][nTap];
			}

			if (nPhase == 0x800)
			{
				Table[nPhase][3] += nResidual / 2;
				Table[nPhase][4] += nResidual / 2;
			}
			else
			{
				Table[nPhase][3] += nResidual;
				for (int nTap = 0; nTap < 8; ++nTap)
					Table[0x1000 - nPhase][7 - nTap] = Table[nPhase][nTap];
			}
		}

		// Koeficienty pro vzorky int16 -> float (-1..1)
		const float nScale = 1.0f / (1073741824.0f * 32768.0f);
		for (unsigned p = 0; p < Phases; ++p)
			for (unsigned t = 0; t < 8; ++t)
				Coefficients[p][t] = Table[p][t] * nScale;
		bCoefficientsReady = true;
	}

	inline float DBToGain(float nDB) { return std::pow(10.0f, nDB * 0.05f); }

	inline float Clamp(float x, float nMin, float nMax) { return x < nMin ? nMin : x > nMax ? nMax : x; }
}

CSamplerCore::CSamplerCore(unsigned nSampleRate)
	: m_nSampleRate(nSampleRate),
	  m_pProgram(nullptr),
	  m_nChannel(0),
	  m_nAgeCounter(0),
	  m_nRandom(0x12345678u)
{
	BuildCoefficients();
	memset(m_Voices, 0, sizeof(m_Voices));
	m_LfoPhase[0] = m_LfoPhase[1] = 0.0f;
	ResetControllers();
	m_nVolume = 1.0f;
	m_nPanOffset = 0.0f;
}

void CSamplerCore::SetProgram(const TSamplerProgram* pProgram)
{
	AllSoundOff();
	m_pProgram = pProgram;
}

void CSamplerCore::ResetControllers()
{
	// CC 7 a CC 10 se podle GM při reset all controllers nemění
	m_nBend = 0.0f;
	m_nWheel = 0.0f;
	m_nExpression = 1.0f;
	m_bSustain = false;
	m_nCutoffOffset = 0.0f;
	m_nResonanceOffset = 0.0f;
	m_nFilterEnvScale = 1.0f;
	m_nAttackScale = m_nDecayScale = m_nReleaseScale = 1.0f;
	m_nLfoRateScale = 1.0f;
	m_nLfoDepthScale = 1.0f;
}

void CSamplerCore::AllSoundOff()
{
	for (TVoice& Voice : m_Voices)
		Voice.bActive = false;
}

unsigned CSamplerCore::GetActiveVoices() const
{
	unsigned nCount = 0;
	for (const TVoice& Voice : m_Voices)
		nCount += Voice.bActive;
	return nCount;
}

void CSamplerCore::ShortMessage(uint32_t nMessage)
{
	const uint8_t nStatus = nMessage & 0xFF;
	const uint8_t nData1 = (nMessage >> 8) & 0x7F;
	const uint8_t nData2 = (nMessage >> 16) & 0x7F;
	const uint8_t nChannel = nStatus & 0x0F;

	if (nStatus == 0xFF)
	{
		AllSoundOff();
		ResetControllers();
		m_nVolume = 1.0f;
		m_nPanOffset = 0.0f;
		return;
	}
	if (nStatus < 0x80 || nStatus >= 0xF0)
		return;
	if (m_nChannel && nChannel != m_nChannel - 1)
		return;

	switch (nStatus & 0xF0)
	{
		case 0x80:
			NoteOff(nChannel, nData1);
			break;
		case 0x90:
			if (nData2)
				NoteOn(nChannel, nData1, nData2);
			else
				NoteOff(nChannel, nData1);
			break;
		case 0xB0:
			ControlChange(nChannel, nData1, nData2);
			break;
		case 0xE0:
			m_nBend = ((nData2 << 7 | nData1) - 8192) / 8192.0f;
			break;
		default:
			break;
	}
}

void CSamplerCore::ControlChange(uint8_t nChannel, uint8_t nCC, uint8_t nValue)
{
	// Zvukové ovladače (knoby) jsou relativní: 64 = hodnota z programu
	const float nRelative = (nValue - 64) / 64.0f;
	switch (nCC)
	{
		case 1: m_nWheel = nValue / 127.0f; break;
		case 7: m_nVolume = nValue / 127.0f; break;
		case 10: m_nPanOffset = nRelative; break;
		case 11: m_nExpression = nValue / 127.0f; break;
		case 64:
			m_bSustain = nValue >= 64;
			if (!m_bSustain)
				for (TVoice& Voice : m_Voices)
					if (Voice.bActive && Voice.bSustained && Voice.nChannel == nChannel)
					{
						Voice.bSustained = false;
						ReleaseVoice(Voice);
					}
			break;
		case 71: m_nResonanceOffset = nRelative * 0.5f; break;
		case 72: m_nReleaseScale = std::exp2(nRelative * 3.0f); break;
		case 73: m_nAttackScale = std::exp2(nRelative * 3.0f); break;
		case 74: m_nCutoffOffset = nRelative * 4.0f; break;
		case 75: m_nDecayScale = std::exp2(nRelative * 3.0f); break;
		case 76: m_nLfoRateScale = std::exp2(nRelative * 2.0f); break;
		case 77: m_nLfoDepthScale = nValue / 64.0f; break;
		case 79: m_nFilterEnvScale = nValue / 64.0f; break;
		case 120: AllSoundOff(); break;
		case 121: ResetControllers(); break;
		case 123:
			for (TVoice& Voice : m_Voices)
				if (Voice.bActive && Voice.nChannel == nChannel && !Voice.bReleased)
					ReleaseVoice(Voice);
			break;
		default:
			break;
	}
}

CSamplerCore::TVoice* CSamplerCore::AllocateVoice()
{
	const unsigned nLimit = m_pProgram->nPolyphony ? m_pProgram->nPolyphony : MaxVoices;
	unsigned nActive = 0;
	TVoice* pFree = nullptr;
	TVoice* pOldestReleased = nullptr;
	TVoice* pOldest = nullptr;
	for (TVoice& Voice : m_Voices)
	{
		if (!Voice.bActive)
		{
			if (!pFree)
				pFree = &Voice;
			continue;
		}
		++nActive;
		if (!pOldest || Voice.nAge < pOldest->nAge)
			pOldest = &Voice;
		if (Voice.bReleased && (!pOldestReleased || Voice.nAge < pOldestReleased->nAge))
			pOldestReleased = &Voice;
	}

	// Kradení: nejdřív nejstarší uvolněný hlas, pak nejstarší vůbec
	if (pFree && nActive < nLimit)
		return pFree;
	return pOldestReleased ? pOldestReleased : pOldest ? pOldest : pFree;
}

void CSamplerCore::StartEnvelope(TEnvState& State, const TSamplerEnvelope& Envelope)
{
	State.nStage = 0;
	State.nLevel = 0.0f;
	State.nStart = 0.0f;
	State.nElapsed = 0.0f;
	State.bDone = false;
	if (Envelope.nStages == 0)
		State.nLevel = 1.0f; // bez obálky: plná úroveň, dokud hlas hraje
}

void CSamplerCore::NoteOn(uint8_t nChannel, uint8_t nNote, uint8_t nVelocity)
{
	if (!m_pProgram)
		return;

	const TSamplerProgram& Program = *m_pProgram;
	const int nKey = nNote + Program.nTranspose;
	if (nKey < 0 || nKey > 127)
		return;

	for (const TSamplerZone& Zone : Program.Zones)
	{
		if (nKey < Zone.nLowKey || nKey > Zone.nHighKey || nVelocity < Zone.nLowVel || nVelocity > Zone.nHighVel)
			continue;
		if (Zone.nSample >= Program.Samples.size() || Zone.nParams >= Program.Params.size())
			continue;
		const TSamplerSample& Sample = Program.Samples[Zone.nSample];
		if (!Sample.pData || Sample.nFrames == 0)
			continue;

		// Exkluzivní skupina (E-mu): nová nota ukončí hlasy stejné skupiny
		if (Zone.nExclusive)
			for (TVoice& Other : m_Voices)
				if (Other.bActive && Other.pZone && Other.pZone->nExclusive == Zone.nExclusive)
					Other.bActive = false;

		TVoice* pVoice = AllocateVoice();
		if (!pVoice)
			return;
		TVoice& Voice = *pVoice;
		const TSamplerVoiceParams& Params = Program.Params[Zone.nParams];

		memset(&Voice, 0, sizeof(Voice));
		Voice.bActive = true;
		Voice.nNote = nNote;
		Voice.nVelocity = nVelocity;
		Voice.nChannel = nChannel;
		Voice.nAge = ++m_nAgeCounter;
		Voice.pZone = &Zone;
		Voice.pSample = &Sample;
		Voice.pParams = &Params;

		// Smyčka: délka i se zlomkem (Akai FINE), začátek = konec - délka
		const bool bValidLoop = Sample.bLoop && Sample.nLoopEnd > Sample.nLoopStart && Sample.nLoopEnd <= Sample.nFrames;
		if (bValidLoop)
		{
			const uint64_t nLength = (static_cast<uint64_t>(Sample.nLoopEnd - Sample.nLoopStart) << 32) + Sample.nLoopFraction;
			Voice.nLoopEnd = static_cast<uint64_t>(Sample.nLoopEnd) << 32;
			Voice.nLoopStart = Voice.nLoopEnd - nLength;
			Voice.nLoopLength = Sample.nLoopEnd - Sample.nLoopStart;
		}
		Voice.bLooping = bValidLoop && (Zone.LoopMode == TSamplerLoopMode::Sustain || Zone.LoopMode == TSamplerLoopMode::Forever);

		const float nKeyOffset = Zone.bKeyTrack ? nKey - Zone.nRootKey : 60.0f - Zone.nRootKey;
		Voice.nBaseSemis = nKeyOffset + Zone.nTune;
		Voice.nRateRatio = static_cast<float>(Sample.nRate) / m_nSampleRate;

		const float nOctaves = (nKey - 60) / 12.0f;
		Voice.nBaseGainDB = Program.nGain + Zone.nGain + Params.nVelToGain * (1.0f - nVelocity / 127.0f) + Params.nKeyToGain * nOctaves;
		Voice.nBasePan = Clamp(Program.nPan + Zone.nPan, -1.0f, 1.0f);
		Voice.nBaseCutoffOct = std::log2(Params.nCutoff) + Zone.nFilterOffset + Params.nFilterVel * (nVelocity / 127.0f) +
		                       Params.nFilterKey * nOctaves;

		// Časy obálek: citlivost na rychlost / klávesu a knoby CC 73 / 75 / 72
		const float nVel = (nVelocity - 64) / 63.0f;
		Voice.nTimeScale[0] = std::exp2(Params.AmpEnv.nVelToAttack * nVel) * m_nAttackScale;
		Voice.nTimeScale[1] = std::exp2(Params.AmpEnv.nKeyToDecay * (nKey - 60) / 12.0f) * m_nDecayScale;
		Voice.nTimeScale[2] = std::exp2(Params.AmpEnv.nVelToRelease * nVel) * m_nReleaseScale;

		StartEnvelope(Voice.Amp, Params.AmpEnv);
		StartEnvelope(Voice.Mod, Params.ModEnv);
		StartEnvelope(Voice.Aux, Params.AuxEnv);

		for (unsigned i = 0; i < 2; ++i)
		{
			Voice.LfoPhase[i] = Program.Lfo[i].bKeySync ? 0.0f : m_LfoPhase[i];
			m_nRandom = m_nRandom * 1664525u + 1013904223u;
			Voice.LfoRandom[i] = static_cast<int32_t>(m_nRandom) / 2147483648.0f;
		}

		// Počáteční zisk = cílový zisk prvního bloku (bez lupnutí od nuly u pomalých náběhů
		// to nevadí, náběh obálky začíná na 0)
		Voice.nGainL = Voice.nGainR = 0.0f;
	}
}

void CSamplerCore::ReleaseVoice(TVoice& Voice)
{
	if (Voice.bReleased)
		return;
	Voice.bReleased = true;
	if (Voice.pZone->LoopMode == TSamplerLoopMode::Sustain)
		Voice.bLooping = false;
	Voice.nTimeScale[2] = std::exp2(Voice.pParams->AmpEnv.nVelToRelease * (Voice.nVelocity - 64) / 63.0f) * m_nReleaseScale;

	for (int i = 0; i < 3; ++i)
	{
		TEnvState& State = i == 0 ? Voice.Amp : i == 1 ? Voice.Mod : Voice.Aux;
		const TSamplerEnvelope& Envelope = i == 0 ? Voice.pParams->AmpEnv : i == 1 ? Voice.pParams->ModEnv : Voice.pParams->AuxEnv;
		if (Envelope.nStages == 0)
		{
			// Bez obálky: hlas zní do konce vzorku (amp) / modulace zůstane
			continue;
		}
		State.nStage = Envelope.nHoldStage;
		State.nStart = State.nLevel;
		State.nElapsed = 0.0f;
		if (State.nStage >= Envelope.nStages)
			State.bDone = true;
	}
}

void CSamplerCore::NoteOff(uint8_t nChannel, uint8_t nNote)
{
	for (TVoice& Voice : m_Voices)
	{
		if (!Voice.bActive || Voice.bReleased || Voice.nNote != nNote || Voice.nChannel != nChannel)
			continue;
		if (Voice.pZone->LoopMode == TSamplerLoopMode::OneShot)
			continue;
		if (m_bSustain)
			Voice.bSustained = true;
		else
			ReleaseVoice(Voice);
	}
}

void CSamplerCore::AdvanceEnvelope(TEnvState& State, const TSamplerEnvelope& Envelope, const TVoice& Voice, float nSeconds) const
{
	if (Envelope.nStages == 0 || State.bDone)
		return;

	while (nSeconds > 0.0f)
	{
		if (State.nStage >= Envelope.nStages)
		{
			State.bDone = true;
			return;
		}
		// Držení (sustain), dokud hlas není uvolněn
		if (!Voice.bReleased && State.nStage >= Envelope.nHoldStage)
			return;

		const unsigned nKind = State.nStage == 0 ? 0 : State.nStage < Envelope.nHoldStage ? 1 : 2;
		const float nTime = Envelope.Time[State.nStage] * Voice.nTimeScale[nKind];
		const float nTarget = Envelope.Level[State.nStage];
		if (Envelope.bDuration)
		{
			// Úsek trvá nTime bez ohledu na rozdíl úrovní (stejná úroveň = výdrž)
			const float nRemaining = nTime - State.nElapsed;
			if (nRemaining > nSeconds)
			{
				State.nElapsed += nSeconds;
				State.nLevel = State.nStart + (nTarget - State.nStart) * (State.nElapsed / nTime);
				return;
			}
			nSeconds -= nRemaining > 0.0f ? nRemaining : 0.0f;
			State.nLevel = nTarget;
			State.nStart = nTarget;
			State.nElapsed = 0.0f;
			if (++State.nStage >= Envelope.nStages)
			{
				State.bDone = true;
				return;
			}
			continue;
		}
		const float nDistance = std::fabs(nTarget - State.nLevel);
		const float nRate = nTime > 1e-5f ? 1.0f / nTime : 1e5f; // rozsah za sekundu
		const float nNeeded = nDistance / nRate;
		if (nNeeded > nSeconds)
		{
			const float nStep = nRate * nSeconds;
			State.nLevel += nTarget > State.nLevel ? nStep : -nStep;
			return;
		}
		State.nLevel = nTarget;
		nSeconds -= nNeeded;
		State.nStart = nTarget;
		++State.nStage;
		// Po uvolnění: poslední úsek dosažen = konec
		if (State.nStage >= Envelope.nStages)
		{
			State.bDone = true;
			return;
		}
	}
}

float CSamplerCore::EnvelopeGain(const TEnvState& State, const TSamplerEnvelope& Envelope)
{
	if (Envelope.nStages == 0)
		return 1.0f;
	if (!Envelope.bLogDomain)
		return State.nLevel;
	if (State.nLevel <= 0.0f)
		return 0.0f;
	return DBToGain((State.nLevel - 1.0f) * Envelope.nRangeDB);
}

float CSamplerCore::LfoValue(TVoice& Voice, unsigned nLfo) const
{
	const TSamplerLfo& Lfo = m_pProgram->Lfo[nLfo];
	const float nPhase = Voice.LfoPhase[nLfo];
	float nValue;
	switch (Lfo.Shape)
	{
		case TSamplerLfoShape::Sine: nValue = std::sin(2.0f * Pi * nPhase); break;
		case TSamplerLfoShape::SawUp: nValue = 2.0f * nPhase - 1.0f; break;
		case TSamplerLfoShape::SawDown: nValue = 1.0f - 2.0f * nPhase; break;
		case TSamplerLfoShape::Square: nValue = nPhase < 0.5f ? 1.0f : -1.0f; break;
		case TSamplerLfoShape::Random: nValue = Voice.LfoRandom[nLfo]; break;
		default: nValue = nPhase < 0.25f ? 4.0f * nPhase : nPhase < 0.75f ? 2.0f - 4.0f * nPhase : 4.0f * nPhase - 4.0f; break;
	}

	float nDepth = Clamp((Lfo.nDepth + m_nWheel * Lfo.nWheelDepth) * m_nLfoDepthScale, 0.0f, 1.0f);
	if (Lfo.nDelay > 0.0f && Voice.nLfoTime < Lfo.nDelay)
		nDepth *= Voice.nLfoTime / Lfo.nDelay;
	return nValue * nDepth;
}

inline float CSamplerCore::Interpolate(const TVoice& Voice) const
{
	const TSamplerSample& Sample = *Voice.pSample;
	const int64_t nIndex = static_cast<int64_t>(Voice.nPos >> 32);
	const float* pCoef = Coefficients[(Voice.nPos >> 20) & 0xFFF];
	const int64_t nLimit = Voice.bLooping ? static_cast<int64_t>(Voice.nLoopEnd >> 32) : Sample.nFrames;
	const int64_t nLoopStart = static_cast<int64_t>(Voice.nLoopStart >> 32);

	// Rychlá cesta: všech 8 odboček uvnitř dat bez přeskoku smyčky
	if (nIndex >= 3 && nIndex + 4 < nLimit && !(Voice.bWrapped && Voice.bLooping && nIndex - 3 < nLoopStart))
	{
		const int16_t* p = Sample.pData + nIndex - 3;
		return p[0] * pCoef[0] + p[1] * pCoef[1] + p[2] * pCoef[2] + p[3] * pCoef[3] + p[4] * pCoef[4] + p[5] * pCoef[5] +
		       p[6] * pCoef[6] + p[7] * pCoef[7];
	}

	float nSum = 0.0f;
	for (int t = 0; t < 8; ++t)
	{
		int64_t j = nIndex + t - 3;
		if (Voice.bLooping && Voice.nLoopLength)
		{
			while (j >= nLimit)
				j -= Voice.nLoopLength;
			if (Voice.bWrapped && j < nLoopStart)
				j += Voice.nLoopLength;
		}
		if (j >= 0 && j < static_cast<int64_t>(Sample.nFrames))
			nSum += Sample.pData[j] * pCoef[t];
	}
	return nSum;
}

void CSamplerCore::RenderVoice(TVoice& Voice, float* pOut, size_t nFrames)
{
	const TSamplerProgram& Program = *m_pProgram;
	const TSamplerVoiceParams& Params = *Voice.pParams;
	const TSamplerSample& Sample = *Voice.pSample;
	const float nNyquistLimit = 0.45f * m_nSampleRate;

	size_t nDone = 0;
	while (nDone < nFrames && Voice.bActive)
	{
		const size_t nCount = nFrames - nDone < ControlBlock ? nFrames - nDone : ControlBlock;
		const float nSeconds = static_cast<float>(nCount) / m_nSampleRate;

		// Řídicí hodnoty na konci bloku
		AdvanceEnvelope(Voice.Amp, Params.AmpEnv, Voice, nSeconds);
		AdvanceEnvelope(Voice.Mod, Params.ModEnv, Voice, nSeconds);
		AdvanceEnvelope(Voice.Aux, Params.AuxEnv, Voice, nSeconds);
		Voice.nLfoTime += nSeconds;
		float nLfo[2];
		for (unsigned i = 0; i < 2; ++i)
		{
			const TSamplerLfo& Lfo = Program.Lfo[i];
			if (Lfo.bKeySync)
			{
				const float nPhase = Voice.LfoPhase[i] + Lfo.nRate * m_nLfoRateScale * nSeconds;
				if (nPhase >= 1.0f)
				{
					m_nRandom = m_nRandom * 1664525u + 1013904223u;
					Voice.LfoRandom[i] = static_cast<int32_t>(m_nRandom) / 2147483648.0f;
				}
				Voice.LfoPhase[i] = nPhase - std::floor(nPhase);
			}
			else
				Voice.LfoPhase[i] = m_LfoPhase[i];
			nLfo[i] = LfoValue(Voice, i);
		}

		const float nModEnv = Params.ModEnv.nStages ? Voice.Mod.nLevel : 0.0f;
		const float nPitchEnv = Params.AuxEnv.nStages ? Voice.Aux.nLevel : nModEnv;
		const float nSemis = Voice.nBaseSemis + m_nBend * Program.nBendRange + nPitchEnv * Params.nPitchEnv +
		                     nLfo[0] * Params.nLfoPitch[0] + nLfo[1] * Params.nLfoPitch[1];
		const float nStep = Voice.nRateRatio * std::exp2(nSemis / 12.0f);
		const uint64_t nStepFixed = static_cast<uint64_t>(static_cast<double>(nStep) * 4294967296.0);

		const float nGainDB = Voice.nBaseGainDB + nLfo[0] * Params.nLfoGain[0] + nLfo[1] * Params.nLfoGain[1];
		const float nGain = DBToGain(nGainDB) * EnvelopeGain(Voice.Amp, Params.AmpEnv) * m_nVolume * m_nVolume * m_nExpression;
		const float nPan = Clamp(Voice.nBasePan + m_nPanOffset + nLfo[0] * Params.nLfoPan[0] + nLfo[1] * Params.nLfoPan[1], -1.0f, 1.0f);
		const float nTargetL = nGain * (nPan > 0.0f ? 1.0f - nPan : 1.0f);
		const float nTargetR = nGain * (nPan < 0.0f ? 1.0f + nPan : 1.0f);
		const float nStepL = (nTargetL - Voice.nGainL) / nCount;
		const float nStepR = (nTargetR - Voice.nGainR) / nCount;

		// Filtr
		float nK = 0.0f, nQ = 1.0f, nA = 1.0f;
		TSamplerFilter Filter = Params.Filter;
		if (Filter != TSamplerFilter::None)
		{
			const float nOct = Voice.nBaseCutoffOct + m_nCutoffOffset + nModEnv * Params.nFilterEnv * m_nFilterEnvScale +
			                   nLfo[0] * Params.nLfoFilter[0] + nLfo[1] * Params.nLfoFilter[1];
			const float nCutoff = Clamp(std::exp2(nOct), 10.0f, nNyquistLimit);
			if (Params.Filter == TSamplerFilter::OnePole3)
			{
				// -3 dB tří stupňů v sérii na nCutoff: každý stupeň výš o 1/sqrt(2^(1/3) - 1)
				nA = 1.0f - std::exp(-2.0f * Pi * Clamp(nCutoff * 1.9615f, 10.0f, nNyquistLimit) / m_nSampleRate);
			}
			else if ((Filter == TSamplerFilter::Svf2 || Filter == TSamplerFilter::Lp4) && nCutoff >= nNyquistLimit &&
			         Params.nResonance + m_nResonanceOffset <= 0.0f)
			{
				// Dolní propust otevřená nad pásmo: bez filtru (Chamberlin tam není stabilní)
				Filter = TSamplerFilter::None;
			}
			else
			{
				// Filtr běží 2x převzorkovaný (k pro 2 fs): Chamberlinův filtr je stabilní
				// jen pro k^2 + 2qk < 4, tj. při q = 1 do ~fs/5
				nQ = Clamp(1.0f - Clamp(Params.nResonance + m_nResonanceOffset, 0.0f, 1.0f), 1.0f / 16.0f, 1.0f);
				const float nMaxK = 0.95f * (std::sqrt(nQ * nQ + 4.0f) - nQ);
				nK = Clamp(2.0f * std::sin(Pi * nCutoff / (2.0f * m_nSampleRate)), 0.0f, nMaxK);
			}
		}

		float* pFrame = pOut + nDone * 2;
		float* s = Voice.nFilter;
		for (size_t i = 0; i < nCount; ++i)
		{
			float x = Interpolate(Voice);

			switch (Filter)
			{
				case TSamplerFilter::OnePole3:
					s[0] += nA * (x - s[0]);
					s[1] += nA * (s[0] - s[1]);
					s[2] += nA * (s[1] - s[2]);
					x = s[2];
					break;
				case TSamplerFilter::Svf2:
				case TSamplerFilter::Hp2:
				case TSamplerFilter::Bp2:
				case TSamplerFilter::Lp4:
				{
					// Chamberlin (L7A1045): H = x - L - q B, B += k H, L += k B (2x za vzorek)
					float h = 0.0f;
					for (int r = 0; r < 2; ++r)
					{
						h = x - s[0] - nQ * s[1];
						s[1] += nK * h;
						s[0] += nK * s[1];
					}
					x = Filter == TSamplerFilter::Hp2 ? h : Filter == TSamplerFilter::Bp2 ? s[1] : s[0];
					if (Filter == TSamplerFilter::Lp4)
					{
						for (int r = 0; r < 2; ++r)
						{
							const float h2 = x - s[2] - s[3];
							s[3] += nK * h2;
							s[2] += nK * s[3];
						}
						x = s[2];
					}
					break;
				}
				default:
					break;
			}

			Voice.nGainL += nStepL;
			Voice.nGainR += nStepR;
			pFrame[0] += x * Voice.nGainL;
			pFrame[1] += x * Voice.nGainR;
			pFrame += 2;

			// Posun a smyčka
			Voice.nPos += nStepFixed;
			if (Voice.bLooping)
			{
				while (Voice.nPos >= Voice.nLoopEnd)
				{
					Voice.nPos -= Voice.nLoopEnd - Voice.nLoopStart;
					Voice.bWrapped = true;
				}
			}
			else if ((Voice.nPos >> 32) >= Sample.nFrames)
			{
				Voice.bActive = false;
				break;
			}
		}

		Voice.nGainL = nTargetL;
		Voice.nGainR = nTargetR;
		nDone += nCount;

		// Konec obálky hlasitosti po uvolnění
		if (Voice.bReleased && Params.AmpEnv.nStages && Voice.Amp.bDone)
			Voice.bActive = false;
		// Ochrana proti nekonečnému tichu (zisk ~0 dlouho po uvolnění)
		if (!std::isfinite(s[0]) || !std::isfinite(s[1]))
			Voice.bActive = false;
	}
}

void CSamplerCore::Render(float* pOutBuffer, size_t nFrames)
{
	memset(pOutBuffer, 0, nFrames * 2 * sizeof(float));
	if (!m_pProgram)
		return;

	for (TVoice& Voice : m_Voices)
		if (Voice.bActive)
			RenderVoice(Voice, pOutBuffer, nFrames);

	// Společná fáze LFO (hlasy bez key sync ji čtou na začátku bloku)
	const float nSeconds = static_cast<float>(nFrames) / m_nSampleRate;
	for (unsigned i = 0; i < 2; ++i)
	{
		const float nPhase = m_LfoPhase[i] + m_pProgram->Lfo[i].nRate * m_nLfoRateScale * nSeconds;
		m_LfoPhase[i] = nPhase - std::floor(nPhase);
	}
}
