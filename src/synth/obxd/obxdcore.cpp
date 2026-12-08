//
// obxdcore.cpp
//
// mt32-pi - A baremetal MIDI synthesizer for Raspberry Pi
// Copyright (C) 2020-2023 Dale Whinham <daleyo@gmail.com>
//
// ACRSynth: Oberheim OB-X / OB-Xa polysynth engine on the OB-Xd 2.10 DSP
// (Filatov Vadim "2DaT", discoDSP, GPLv3). The OB-Xd engine headers
// (Source/Engine) are used unchanged; this file replaces the JUCE plug-in
// (ObxdAudioProcessor): parameter dispatch, MIDI handling and the sample loop.
//
// This file is part of mt32-pi.
//
// mt32-pi is free software: you can redistribute it and/or modify it under the
// terms of the GNU General Public License as published by the Free Software
// Foundation, either version 3 of the License, or (at your option) any later
// version.
//
// mt32-pi is distributed in the hope that it will be useful, but WITHOUT ANY
// WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS
// FOR A PARTICULAR PURPOSE. See the GNU General Public License for more
// details.
//
// You should have received a copy of the GNU General Public License along with
// mt32-pi. If not, see <http://www.gnu.org/licenses/>.
//

#include <cstring>

#if defined(__SSE__) || defined(__x86_64__)
#include <xmmintrin.h>
#endif

// JUCE stand-in first, then the OB-Xd engine (-isystem <OB-Xd>/Source/Engine,
// only for this file: generic header names and global enum / macro names), with
// fast tan / exp / atan for its per-sample code (see obxd_fastmath.h)
#include "obxdcompat/obxd_juce.h"
#include "obxdcompat/obxd_fastmath.h"
#include <SynthEngine.h>
#include <ParamsEnum.h>
#include "obxdcompat/obxd_fastmath_end.h"

#include "synth/obxd/obxdcore.h"

// MTS-ESP microtuning client (Engine/Tuning.h): no master, 12-TET
extern "C"
{
	struct MTSClient
	{
		int nDummy;
	};

	MTSClient* MTS_RegisterClient()
	{
		static MTSClient Client;
		return &Client;
	}
	void MTS_DeregisterClient(MTSClient*) {}
	bool MTS_HasMaster(MTSClient*) { return false; }
	double MTS_RetuningInSemitones(MTSClient*, char, char) { return 0.0; }
	const char* MTS_GetScaleName(MTSClient*) { return "12-TET"; }
}

namespace
{
	// Overall output level; the programs bring their own level (TProgram::nLevel)
	// so that a 6-note chord peaks at about 0.65
	constexpr float OutputGain = 1.0f;

	// Per-sample smoothing of CC 7 / CC 11 (about 5 ms at 48 kHz)
	constexpr float VolumeSmoothing = 0.005f;

	// Denormals from the decaying filters and envelopes are slow (on x86 up to 20 times;
	// Circle leaves FPCR.FZ off): flush them to zero on the rendering core
	inline void EnableFlushToZero()
	{
#if defined(__aarch64__)
		uint64_t nFPCR;
		asm volatile("mrs %0, fpcr" : "=r"(nFPCR));
		if (!(nFPCR & (1u << 24)))
			asm volatile("msr fpcr, %0" : : "r"(nFPCR | (1u << 24)));
#elif defined(__SSE__) || defined(__x86_64__)
		const unsigned nCSR = _mm_getcsr();
		if ((nCSR & 0x8040) != 0x8040)
			_mm_setcsr(nCSR | 0x8040); // FTZ | DAZ
#endif
	}

	inline float CCValue(uint8_t nValue) { return nValue / 127.0f; }
}

CObxdCore::CObxdCore(unsigned nSampleRate)
	: m_pEngine(new SynthEngine()),
	  m_nProgram(0),
	  m_nPolyphony(6),
	  m_nVoices(6),
	  m_Values{},
	  m_nPitchBendRange(2),
	  m_nPitchBendValue(8192),
	  m_nOutVolume(1.0f),
	  m_nExpression(1.0f),
	  m_nGain(OutputGain),
	  m_bSustain(false),
	  m_KeyDown{},
	  m_KeySustained{}
{
	m_pEngine->setSampleRate(static_cast<float>(nSampleRate));
	SetProgram(0);
}

CObxdCore::~CObxdCore()
{
	delete m_pEngine;
}

const char* CObxdCore::GetProgramName(unsigned nProgram)
{
	return nProgram < Programs ? ProgramTable[nProgram].pName : "";
}

void CObxdCore::SetPolyphony(unsigned nVoices)
{
	m_nPolyphony = nVoices < 1 ? 1 : (nVoices > MaxVoices ? MaxVoices : nVoices);
	ApplyVoiceCount();
}

void CObxdCore::SetPitchBendRange(uint8_t nSemitones)
{
	m_nPitchBendRange = nSemitones > 24 ? 24 : nSemitones;
	// OB-Xd only knows 2 or 12 semitones (BENDRANGE): the wheel value is scaled
	SetParameter(BENDRANGE, m_nPitchBendRange > 2 ? 1.0f : 0.0f);
	SetPitchBend(m_nPitchBendValue);
}

void CObxdCore::SetPitchBend(int nValue)
{
	m_nPitchBendValue = nValue;
	const float nAmount = m_nPitchBendRange > 2 ? 12.0f : 2.0f;
	m_pEngine->procPitchWheel((nValue - 8192) / 8192.0f * m_nPitchBendRange / nAmount);
}

void CObxdCore::ApplyVoiceCount()
{
	const unsigned nProgramVoices = ProgramTable[m_nProgram].nVoices;
	m_nVoices = nProgramVoices < m_nPolyphony ? nProgramVoices : m_nPolyphony;
	// OB-Xd: voices = roundToInt(param * (MAX_VOICES - 1)) + 1
	SetParameter(VOICE_COUNT, static_cast<float>(m_nVoices - 1) / (Motherboard::MAX_VOICES - 1));
}

void CObxdCore::SetProgram(unsigned nProgram)
{
	m_nProgram = nProgram % Programs;
	const TProgram& Program = ProgramTable[m_nProgram];

	// As ObxdAudioProcessor::initAllParams(): every parameter in index order
	for (unsigned i = 0; i < Parameters; ++i)
	{
		if (i == VOICE_COUNT || i == BENDRANGE)
			continue;
		SetParameter(i, Program.Values[i]);
	}

	ApplyVoiceCount();
	SetPitchBendRange(m_nPitchBendRange);
}

// As ObxdAudioProcessor::setEngineParameterValue()
void CObxdCore::SetParameter(unsigned nIndex, float nValue)
{
	if (nIndex >= Parameters)
		return;

	m_Values[nIndex] = nValue;
	SynthEngine& Synth = *m_pEngine;

	switch (nIndex)
	{
		case SELF_OSC_PUSH: Synth.processSelfOscPush(nValue); break;
		case PW_ENV_BOTH: Synth.processPwEnvBoth(nValue); break;
		case PW_OSC2_OFS: Synth.processPwOfs(nValue); break;
		case ENV_PITCH_BOTH: Synth.processPitchModBoth(nValue); break;
		case FENV_INVERT: Synth.processInvertFenv(nValue); break;
		case LEVEL_DIF: Synth.processLoudnessDetune(nValue); break;
		case PW_ENV: Synth.processPwEnv(nValue); break;
		case LFO_SYNC: Synth.procLfoSync(nValue); break;
		case ECONOMY_MODE: Synth.procEconomyMode(nValue); break;
		case VAMPENV: Synth.procAmpVelocityAmount(nValue); break;
		case VFLTENV: Synth.procFltVelocityAmount(nValue); break;
		case ASPLAYEDALLOCATION: Synth.procAsPlayedAlloc(nValue); break;
		case BENDLFORATE: Synth.procModWheelFrequency(nValue); break;
		case FOURPOLE: Synth.processFourPole(nValue); break;
		case LEGATOMODE: Synth.processLegatoMode(nValue); break;
		case ENVPITCH: Synth.processEnvelopeToPitch(nValue); break;
		case OSCQuantize: Synth.processPitchQuantization(nValue); break;
		case VOICE_COUNT: Synth.setVoiceCount(nValue); break;
		case BANDPASS: Synth.processBandpassSw(nValue); break;
		case FILTER_WARM: Synth.processOversampling(nValue); break;
		case BENDOSC2: Synth.procPitchWheelOsc2Only(nValue); break;
		case BENDRANGE: Synth.procPitchWheelAmount(nValue); break;
		case NOISEMIX: Synth.processNoiseMix(nValue); break;
		case OCTAVE: Synth.processOctave(nValue); break;
		case TUNE: Synth.processTune(nValue); break;
		case BRIGHTNESS: Synth.processBrightness(nValue); break;
		case MULTIMODE: Synth.processMultimode(nValue); break;
		case LFOFREQ: Synth.processLfoFrequency(nValue); break;
		case LFO1AMT: Synth.processLfoAmt1(nValue); break;
		case LFO2AMT: Synth.processLfoAmt2(nValue); break;
		case LFOSINWAVE: Synth.processLfoSine(nValue); break;
		case LFOSQUAREWAVE: Synth.processLfoSquare(nValue); break;
		case LFOSHWAVE: Synth.processLfoSH(nValue); break;
		case LFOFILTER: Synth.processLfoFilter(nValue); break;
		case LFOOSC1: Synth.processLfoOsc1(nValue); break;
		case LFOOSC2: Synth.processLfoOsc2(nValue); break;
		case LFOPW1: Synth.processLfoPw1(nValue); break;
		case LFOPW2: Synth.processLfoPw2(nValue); break;
		case PORTADER: Synth.processPortamentoDetune(nValue); break;
		case FILTERDER: Synth.processFilterDetune(nValue); break;
		case ENVDER: Synth.processEnvelopeDetune(nValue); break;
		case XMOD: Synth.processOsc2Xmod(nValue); break;
		case OSC2HS: Synth.processOsc2HardSync(nValue); break;
		case OSC2P: Synth.processOsc2Pitch(nValue); break;
		case OSC1P: Synth.processOsc1Pitch(nValue); break;
		case PORTAMENTO: Synth.processPortamento(nValue); break;
		case UNISON: Synth.processUnison(nValue); break;
		case FLT_KF: Synth.processFilterKeyFollow(nValue); break;
		case OSC1MIX: Synth.processOsc1Mix(nValue); break;
		case OSC2MIX: Synth.processOsc2Mix(nValue); break;
		case PW: Synth.processPulseWidth(nValue); break;
		case OSC1Saw: Synth.processOsc1Saw(nValue); break;
		case OSC2Saw: Synth.processOsc2Saw(nValue); break;
		case OSC1Pul: Synth.processOsc1Pulse(nValue); break;
		case OSC2Pul: Synth.processOsc2Pulse(nValue); break;
		case VOLUME: Synth.processVolume(nValue); break;
		case UDET: Synth.processDetune(nValue); break;
		case OSC2_DET: Synth.processOsc2Det(nValue); break;
		case CUTOFF: Synth.processCutoff(nValue); break;
		case RESONANCE: Synth.processResonance(nValue); break;
		case ENVELOPE_AMT: Synth.processFilterEnvelopeAmt(nValue); break;
		case LATK: Synth.processLoudnessEnvelopeAttack(nValue); break;
		case LDEC: Synth.processLoudnessEnvelopeDecay(nValue); break;
		case LSUS: Synth.processLoudnessEnvelopeSustain(nValue); break;
		case LREL: Synth.processLoudnessEnvelopeRelease(nValue); break;
		case FATK: Synth.processFilterEnvelopeAttack(nValue); break;
		case FDEC: Synth.processFilterEnvelopeDecay(nValue); break;
		case FSUS: Synth.processFilterEnvelopeSustain(nValue); break;
		case FREL: Synth.processFilterEnvelopeRelease(nValue); break;
		case PAN1: Synth.processPan(nValue, 1); break;
		case PAN2: Synth.processPan(nValue, 2); break;
		case PAN3: Synth.processPan(nValue, 3); break;
		case PAN4: Synth.processPan(nValue, 4); break;
		case PAN5: Synth.processPan(nValue, 5); break;
		case PAN6: Synth.processPan(nValue, 6); break;
		case PAN7: Synth.processPan(nValue, 7); break;
		case PAN8: Synth.processPan(nValue, 8); break;
		default: break; // MIDILEARN, UNLEARN, UNDEFINED
	}
}

void CObxdCore::ShortMessage(uint32_t nMessage)
{
	const uint8_t nStatus = nMessage & 0xFF;
	const uint8_t nData1 = (nMessage >> 8) & 0x7F;
	const uint8_t nData2 = (nMessage >> 16) & 0x7F;

	switch (nStatus & 0xF0)
	{
		case 0x80:
		case 0x90:
			if ((nStatus & 0xF0) == 0x90 && nData2 > 0)
			{
				m_KeyDown[nData1] = true;
				m_KeySustained[nData1] = false;
				m_pEngine->procNoteOn(nData1, nData2 / 127.0f);
			}
			else
			{
				if (m_KeyDown[nData1] && m_bSustain)
					m_KeySustained[nData1] = true;
				m_KeyDown[nData1] = false;
				m_pEngine->procNoteOff(nData1);
			}
			break;

		case 0xB0:
			ControlChange(nData1, nData2);
			break;

		case 0xC0:
			if (nData1 < Programs)
				SetProgram(nData1);
			break;

		case 0xE0:
			SetPitchBend((nData2 << 7) | nData1);
			break;

		default:
			break;
	}
}

void CObxdCore::ControlChange(uint8_t nController, uint8_t nValue)
{
	switch (nController)
	{
		case 1: // Mod wheel: vibrato depth (rate is a program parameter)
			m_pEngine->procModWheel(CCValue(nValue));
			break;
		case 5: SetParameter(PORTAMENTO, CCValue(nValue)); break;
		case 7: m_nOutVolume = CCValue(nValue); break;
		case 11: m_nExpression = CCValue(nValue); break;
		case 71: SetParameter(RESONANCE, CCValue(nValue)); break;
		case 72: SetParameter(LREL, CCValue(nValue)); break;
		case 73: SetParameter(LATK, CCValue(nValue)); break;
		case 74: SetParameter(CUTOFF, CCValue(nValue)); break;
		case 75: SetParameter(LDEC, CCValue(nValue)); break;
		case 76: SetParameter(LFOFREQ, CCValue(nValue)); break;
		case 78: SetParameter(LFO1AMT, CCValue(nValue)); break;
		case 79: SetParameter(ENVELOPE_AMT, CCValue(nValue)); break;
		case 94: SetParameter(OSC2_DET, CCValue(nValue)); break;

		case 64:
			if (nValue >= 64 && !m_bSustain)
			{
				m_bSustain = true;
				m_pEngine->sustainOn();
			}
			else if (nValue < 64 && m_bSustain)
			{
				m_bSustain = false;
				memset(m_KeySustained, 0, sizeof(m_KeySustained));
				m_pEngine->sustainOff();
			}
			break;

		case 120: // All sound off
			AllSoundOff();
			break;

		case 121: // Reset all controllers
			m_pEngine->procModWheel(0.0f);
			SetPitchBend(8192);
			m_nExpression = 1.0f;
			ControlChange(64, 0);
			break;

		case 123: // All notes off
			AllNotesOff();
			break;

		default:
			break;
	}
}

void CObxdCore::AllNotesOff()
{
	m_bSustain = false;
	memset(m_KeyDown, 0, sizeof(m_KeyDown));
	memset(m_KeySustained, 0, sizeof(m_KeySustained));
	m_pEngine->sustainOff();
	m_pEngine->allNotesOff();
}

void CObxdCore::AllSoundOff()
{
	AllNotesOff();
	m_pEngine->allSoundOff();
}

unsigned CObxdCore::GetActiveVoices() const
{
	unsigned nKeys = 0;
	for (unsigned i = 0; i < 128; ++i)
		if (m_KeyDown[i] || m_KeySustained[i])
			++nKeys;

	// Unison stacks all voices on the last key
	if (m_Values[UNISON] > 0.5f)
		return nKeys ? m_nVoices : 0;
	return nKeys < m_nVoices ? nKeys : m_nVoices;
}

void CObxdCore::Render(float* pOutBuffer, size_t nFrames)
{
	EnableFlushToZero();

	const float nTarget = OutputGain * ProgramTable[m_nProgram].nLevel * m_nOutVolume * m_nExpression;
	float nGain = m_nGain;

	for (size_t i = 0; i < nFrames; ++i)
	{
		nGain += (nTarget - nGain) * VolumeSmoothing;

		float nLeft, nRight;
		m_pEngine->processSample(&nLeft, &nRight);
		pOutBuffer[i * 2] = nLeft * nGain;
		pOutBuffer[i * 2 + 1] = nRight * nGain;
	}

	m_nGain = nGain;
}
