//
// midiverbcore.cpp
//
// ACRSynth: engine MIDIverb – vestavěný zdroj a MIDI vrstva, viz
// include/synth/midiverb/midiverbcore.h.
//
// This file is part of ACRSynth (mt32-pi fork), GPLv3+.
//

#include <cmath>
#include <cstring>

#include "synth/midiverb/midiverbcore.h"

namespace
{
	constexpr float TwoPi = 6.28318530717958647692f;

	// Úroveň jednoho hlasu: akord 4 not ~ 0,5 (MIDIverb dostane ~2,6 V, ADC má ±4,8 V)
	constexpr float VoiceGain = 0.2f;

	// Doba tichého programu po přepnutí (originál ho spouští také, 50 ms)
	constexpr float DefeatSeconds = 0.05f;

	// Blok pro přepínání programů a míchání
	constexpr size_t ChunkFrames = 64;

	inline float Clamp01(float n) { return n < 0.0f ? 0.0f : (n > 1.0f ? 1.0f : n); }

	// PolyBLEP: vyhlazení skoku pily (t = fáze 0–1, dt = přírůstek fáze)
	inline float PolyBlep(float t, float dt)
	{
		if (t < dt)
		{
			t /= dt;
			return t + t - t * t - 1.0f;
		}
		if (t > 1.0f - dt)
		{
			t = (t - 1.0f) / dt;
			return t * t + t + t + 1.0f;
		}
		return 0.0f;
	}

	const char* const SourceNames[CMidiverbCore::NumSources] = {"Pluck", "Pad", "Bell", "Perc"};
}

CMidiverbCore::CMidiverbCore(unsigned nSampleRate)
	: m_nSampleRate(nSampleRate),
	  m_nInvRate(1.0f / nSampleRate),
	  m_Fx(nSampleRate),
	  m_nProgram(0),
	  m_nSource(SourcePluck),
	  m_nInputLevel(1.0f),
	  m_nLength(0.5f),
	  m_nTone(0.5f),
	  m_nVolume(1.0f),
	  m_nExpression(1.0f),
	  m_bSustain(false),
	  m_nDefeatSamples(0),
	  m_nAgeCounter(0),
	  m_nNoise(0x12345678)
{
	memset(m_Voices, 0, sizeof(m_Voices));
	memset(m_Delay, 0, sizeof(m_Delay));
	m_Fx.GetDSP().SetProgram(m_nProgram);
}

void CMidiverbCore::SetMicrocode(const uint8_t* pMicrocode)
{
	m_Fx.GetDSP().SetMicrocode(pMicrocode);
	m_Fx.Reset();
	m_Fx.GetDSP().SetProgram(m_nProgram);
}

const char* CMidiverbCore::GetSourceName(unsigned nSource)
{
	return nSource < NumSources ? SourceNames[nSource] : "";
}

void CMidiverbCore::SetProgram(unsigned nProgram)
{
	if (nProgram >= NumPrograms || nProgram == m_nProgram)
		return;
	m_nProgram = nProgram;
	m_nDefeatSamples = static_cast<unsigned>(DefeatSeconds * m_nSampleRate);
	m_Fx.GetDSP().SetProgram(DefeatProgram);
}

void CMidiverbCore::SetSource(unsigned nSource)
{
	if (nSource >= NumSources || nSource == m_nSource)
		return;
	// Jiný zdroj = jiný stav hlasů: hrající noty se utnou
	for (TVoice& Voice : m_Voices)
		Voice.bActive = false;
	m_nSource = nSource;
}

void CMidiverbCore::SetMix(float nWet)
{
	m_Fx.SetMix(nWet);
}

void CMidiverbCore::SetInputLevel(float nLevel)
{
	m_nInputLevel = nLevel < 0.0f ? 0.0f : (nLevel > 2.0f ? 2.0f : nLevel);
	m_Fx.SetInputGain(m_nInputLevel);
}

void CMidiverbCore::ResetControllers()
{
	AllSoundOff();
	m_nLength = 0.5f;
	m_nTone = 0.5f;
	m_nVolume = 1.0f;
	m_nExpression = 1.0f;
	m_bSustain = false;
}

void CMidiverbCore::AllSoundOff()
{
	for (TVoice& Voice : m_Voices)
		Voice.bActive = false;
}

unsigned CMidiverbCore::GetActiveVoices() const
{
	unsigned n = 0;
	for (const TVoice& Voice : m_Voices)
		n += Voice.bActive;
	return n;
}

void CMidiverbCore::ShortMessage(uint32_t nMessage)
{
	const uint8_t nStatus = nMessage & 0xFF;
	const uint8_t nData1 = (nMessage >> 8) & 0x7F;
	const uint8_t nData2 = (nMessage >> 16) & 0x7F;

	// 0xFF (reset z obalu enginu): výchozí ovladače
	if (nStatus == 0xFF)
	{
		ResetControllers();
		return;
	}

	switch (nStatus & 0xF0)
	{
		case 0x80:
			NoteOff(nData1);
			break;

		case 0x90:
			if (nData2)
				NoteOn(nData1, nData2);
			else
				NoteOff(nData1);
			break;

		case 0xB0:
			ControlChange(nData1, nData2);
			break;

		case 0xC0:
			// Program change 0–62 = programy 1–63 (na kterémkoli kanálu)
			SetProgram(nData1);
			break;

		default:
			break;
	}
}

void CMidiverbCore::ControlChange(uint8_t nCC, uint8_t nValue)
{
	const float n = nValue / 127.0f;
	switch (nCC)
	{
		case 7:   m_nVolume = n; break;
		case 11:  m_nExpression = n; break;
		case 91:  SetMix(n); break;
		case 102: SetSource(nValue * NumSources / 128); break;
		case 103: m_nLength = n; break;
		case 104: m_nTone = n; break;
		case 105: SetInputLevel(nValue / 64.0f); break;
		case 106: SetProgram(nValue * NumPrograms / 128); break;

		case 64:
			m_bSustain = nValue >= 64;
			if (!m_bSustain)
				for (TVoice& Voice : m_Voices)
					if (Voice.bActive && Voice.bSustained)
					{
						Voice.bSustained = false;
						Voice.bReleased = true;
						Voice.nStage = 2;
					}
			break;

		case 120: // All sound off
			AllSoundOff();
			break;

		case 121: // Reset all controllers
			m_nExpression = 1.0f;
			m_bSustain = false;
			break;

		case 123: // All notes off
			for (TVoice& Voice : m_Voices)
				if (Voice.bActive && !Voice.bReleased)
				{
					Voice.bReleased = true;
					Voice.bSustained = false;
					Voice.nStage = 2;
				}
			break;

		default:
			break;
	}
}

void CMidiverbCore::NoteOn(uint8_t nNote, uint8_t nVelocity)
{
	// Stejná nota znovu použije svůj hlas, jinak volný, jinak nejstarší
	TVoice* pVoice = nullptr;
	for (TVoice& Voice : m_Voices)
		if (Voice.bActive && Voice.nNote == nNote)
			pVoice = &Voice;
	if (!pVoice)
		for (TVoice& Voice : m_Voices)
			if (!Voice.bActive)
			{
				pVoice = &Voice;
				break;
			}
	if (!pVoice)
	{
		pVoice = &m_Voices[0];
		for (TVoice& Voice : m_Voices)
			if (Voice.nAge < pVoice->nAge)
				pVoice = &Voice;
	}

	StartVoice(*pVoice, nNote, nVelocity);
}

void CMidiverbCore::NoteOff(uint8_t nNote)
{
	for (TVoice& Voice : m_Voices)
		if (Voice.bActive && Voice.nNote == nNote && !Voice.bReleased && !Voice.bSustained)
		{
			if (m_bSustain)
				Voice.bSustained = true;
			else
			{
				Voice.bReleased = true;
				Voice.nStage = 2;
			}
		}
}

void CMidiverbCore::StartVoice(TVoice& Voice, uint8_t nNote, uint8_t nVelocity)
{
	const unsigned nIndex = static_cast<unsigned>(&Voice - m_Voices);

	Voice.bActive = true;
	Voice.bReleased = false;
	Voice.bSustained = false;
	Voice.nNote = nNote;
	Voice.nAge = ++m_nAgeCounter;
	Voice.nVelocity = nVelocity / 127.0f;
	Voice.nFreq = 440.0f * powf(2.0f, (static_cast<int>(nNote) - 69) / 12.0f);
	Voice.nEnv = 0.0f;
	Voice.nStage = 0;
	Voice.nPhase1 = Voice.nPhase2 = 0.0f;
	Voice.nFilter = 0.0f;
	Voice.nBp1 = Voice.nBp2 = 0.0f;
	Voice.nModIndex = 0.0f;
	Voice.nLast = 0.0f;

	if (m_nSource == SourcePluck)
	{
		// Zpožďovací linka = perioda tónu, naplněná šumem (jas = dolní propust šumu)
		unsigned nLength = static_cast<unsigned>(m_nSampleRate / Voice.nFreq + 0.5f);
		if (nLength < 2)
			nLength = 2;
		if (nLength > MaxDelay)
			nLength = MaxDelay;
		Voice.nDelayLength = nLength;
		Voice.nDelayPos = 0;
		const float nCoef = 0.1f + 0.9f * m_nTone;
		float nLp = 0.0f;
		for (unsigned i = 0; i < nLength; ++i)
		{
			nLp += (Noise() - nLp) * nCoef;
			m_Delay[nIndex][i] = nLp;
		}
		Voice.nEnv = 1.0f;
		Voice.nStage = 1;
	}
}

float CMidiverbCore::Noise()
{
	// xorshift32 -> -1..1
	m_nNoise ^= m_nNoise << 13;
	m_nNoise ^= m_nNoise >> 17;
	m_nNoise ^= m_nNoise << 5;
	return static_cast<int32_t>(m_nNoise) * (1.0f / 2147483648.0f);
}

float CMidiverbCore::RenderVoice(TVoice& Voice, unsigned nIndex)
{
	// Časy obálky (s) podle zdroje a délky tónu (CC 103); pokles a uvolnění
	// exponenciálně (časová konstanta)
	const float L = m_nLength;
	float nAttack, nDecay, nRelease;
	switch (m_nSource)
	{
		case SourcePluck: nAttack = 0.001f; nDecay = 0.8f + 6.0f * L;  nRelease = 0.08f + 0.6f * L; break;
		case SourcePad:   nAttack = 0.25f;  nDecay = 0.0f;              nRelease = 0.15f + 3.0f * L; break;
		case SourceBell:  nAttack = 0.002f; nDecay = 0.4f + 5.0f * L;  nRelease = 0.3f + 1.5f * L;  break;
		default:          nAttack = 0.001f; nDecay = 0.03f + 0.6f * L; nRelease = nDecay;           break;
	}

	// Obálka
	switch (Voice.nStage)
	{
		case 0:
			Voice.nEnv += m_nInvRate / nAttack;
			if (Voice.nEnv >= 1.0f)
			{
				Voice.nEnv = 1.0f;
				Voice.nStage = 1;
			}
			break;
		case 1:
			if (nDecay > 0.0f)
				Voice.nEnv -= Voice.nEnv * m_nInvRate / nDecay;
			break;
		default:
			Voice.nEnv -= Voice.nEnv * m_nInvRate / nRelease;
			break;
	}
	if (Voice.nStage > 0 && Voice.nEnv < 0.0001f)
	{
		Voice.bActive = false;
		return 0.0f;
	}

	const float dt = Voice.nFreq * m_nInvRate;
	float nOut;
	switch (m_nSource)
	{
		case SourcePluck:
		{
			// Karplus-Strong: průměr dvou sousedních vzorků se ztrátou
			float* const pLine = m_Delay[nIndex];
			const float s = pLine[Voice.nDelayPos];
			const float nFiltered = 0.5f * (s + Voice.nLast) * 0.998f;
			Voice.nLast = s;
			pLine[Voice.nDelayPos] = nFiltered;
			if (++Voice.nDelayPos >= Voice.nDelayLength)
				Voice.nDelayPos = 0;
			nOut = s;
			break;
		}

		case SourcePad:
		{
			// Dvě pily ±7 centů, jednopólová dolní propust 300 Hz – 8 kHz
			const float dt1 = dt * 1.004f, dt2 = dt * 0.996f;
			float nSaw = (2.0f * Voice.nPhase1 - 1.0f) - PolyBlep(Voice.nPhase1, dt1);
			nSaw += (2.0f * Voice.nPhase2 - 1.0f) - PolyBlep(Voice.nPhase2, dt2);
			Voice.nPhase1 += dt1;
			if (Voice.nPhase1 >= 1.0f)
				Voice.nPhase1 -= 1.0f;
			Voice.nPhase2 += dt2;
			if (Voice.nPhase2 >= 1.0f)
				Voice.nPhase2 -= 1.0f;
			const float nCutoff = 300.0f + 7700.0f * m_nTone * m_nTone;
			float nCoef = TwoPi * nCutoff * m_nInvRate;
			if (nCoef > 1.0f)
				nCoef = 1.0f;
			Voice.nFilter += (0.5f * nSaw - Voice.nFilter) * nCoef;
			nOut = Voice.nFilter;
			break;
		}

		case SourceBell:
		{
			// Nosná + modulátor 3,5x, index klesá s obálkou (barva = maximální index)
			const float nIndexMax = 0.5f + 6.0f * m_nTone;
			const float nMod = sinf(TwoPi * Voice.nPhase2) * nIndexMax * Voice.nEnv;
			nOut = sinf(TwoPi * Voice.nPhase1 + nMod);
			Voice.nPhase1 += dt;
			if (Voice.nPhase1 >= 1.0f)
				Voice.nPhase1 -= 1.0f;
			Voice.nPhase2 += dt * 3.5f;
			if (Voice.nPhase2 >= 1.0f)
				Voice.nPhase2 -= 1.0f;
			break;
		}

		default:
		{
			// Šum přes pásmovou propust (stavový filtr) na výšce noty, Q 2–30
			float f = 2.0f * sinf(3.14159265f * (dt < 0.2f ? dt : 0.2f));
			const float q = 1.0f / (2.0f + 28.0f * m_nTone);
			const float nIn = Noise();
			Voice.nBp2 += f * Voice.nBp1;              // dolní propust
			const float nHigh = nIn - Voice.nBp2 - q * Voice.nBp1;
			Voice.nBp1 += f * nHigh;                   // pásmová propust
			nOut = Voice.nBp1 * (0.5f + 2.0f * m_nTone);
			break;
		}
	}

	return nOut * Voice.nEnv * Voice.nVelocity * VoiceGain;
}

void CMidiverbCore::Render(float* pOut, size_t nFrames)
{
	size_t nDone = 0;
	while (nDone < nFrames)
	{
		size_t nCount = nFrames - nDone;
		if (nCount > ChunkFrames)
			nCount = ChunkFrames;
		// Tichý program po přepnutí: blok končí, když vyprší
		if (m_nDefeatSamples && nCount > m_nDefeatSamples)
			nCount = m_nDefeatSamples;

		float* const pChunk = pOut + nDone * 2;
		for (size_t i = 0; i < nCount; ++i)
		{
			float nSum = 0.0f;
			for (unsigned v = 0; v < NumVoices; ++v)
				if (m_Voices[v].bActive)
					nSum += RenderVoice(m_Voices[v], v);
			nSum *= m_nExpression;
			pChunk[i * 2] = nSum;
			pChunk[i * 2 + 1] = nSum;
		}

		m_Fx.Process(pChunk, nCount);

		for (size_t i = 0; i < nCount * 2; ++i)
			pChunk[i] *= m_nVolume;

		if (m_nDefeatSamples)
		{
			m_nDefeatSamples -= static_cast<unsigned>(nCount);
			if (!m_nDefeatSamples)
				m_Fx.GetDSP().SetProgram(m_nProgram);
		}
		nDone += nCount;
	}
}
