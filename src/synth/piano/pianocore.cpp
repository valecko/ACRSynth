//
// pianocore.cpp
//
// ACRSynth: acoustic piano after mda Piano (Paul Kellett), port of the DSP in
// mdaPiano.cpp from mda-lv2 (David Robillard), GPLv3+. See pianocore.h.
//
//   Copyright 1999-2000 Paul Kellett (Maxim Digital Audio)
//   Copyright 2008-2026 David Robillard <d@drobilla.net>
//
// This file is part of ACRSynth (mt32-pi fork), GPLv3+.
//

#include "synth/piano/pianocore.h"

#include <cmath>
#include <cstring>

#if defined(__SSE__) || defined(__x86_64__)
#include <xmmintrin.h>
#endif

// Unchanged sample data from mda-lv2: "static const short pianoData[]"
#include "mdaPianoData.h"

namespace
{
	constexpr float Silence = 0.0001f; // voice choking (mdaPiano SILENCE)
	constexpr int32_t NoDamperNote = 94; // keys from here up have no damper

	// mdaPiano's level puts a loud 8-note chord (velocity 120) up to 4.4
	// (tests/piano): scale it down, and level the programs (TProgram::Level) so
	// that such a chord peaks at ~0.75; the wrapper's soft limiter is on top
	constexpr float OutputGain = 0.18f;

	// A key struck again fades its previous voice with this time constant
	constexpr float RestrikeFadeSeconds = 0.012f;

	struct TProgram
	{
		const char* Name;
		float Parameters[CPianoCore::Parameters];
		float Level;
	};

	// clang-format off
	// Programs 0-7 as in mdaPiano; 8-9 added for ACRSynth
	const TProgram Programs[CPianoCore::Programs] = {
		//                    Decay   Rel     Hard    VelHrd Muffle  VelMuf  VelCrv  Width   Poly    Fine    Random  Stretch   Level
		{"MDA Piano",        {0.500f, 0.500f, 0.500f, 0.5f, 0.803f, 0.251f, 0.376f, 0.500f, 0.330f, 0.500f, 0.246f, 0.500f}, 1.15f},
		{"Plain Piano",      {0.500f, 0.500f, 0.500f, 0.5f, 0.751f, 0.000f, 0.452f, 0.000f, 0.000f, 0.500f, 0.000f, 0.500f}, 1.35f},
		{"Compressed Piano", {0.902f, 0.399f, 0.623f, 0.5f, 1.000f, 0.331f, 0.299f, 0.499f, 0.330f, 0.500f, 0.000f, 0.500f}, 1.20f},
		{"Dance Piano",      {0.399f, 0.251f, 1.000f, 0.5f, 0.672f, 0.124f, 0.127f, 0.249f, 0.330f, 0.500f, 0.283f, 0.667f}, 2.00f},
		{"Concert Piano",    {0.648f, 0.500f, 0.500f, 0.5f, 0.298f, 0.602f, 0.550f, 0.850f, 0.356f, 0.500f, 0.339f, 0.660f}, 0.95f},
		{"Dark Piano",       {0.500f, 0.602f, 0.000f, 0.5f, 0.304f, 0.200f, 0.336f, 0.651f, 0.330f, 0.500f, 0.317f, 0.500f}, 1.30f},
		{"School Piano",     {0.450f, 0.598f, 0.626f, 0.5f, 0.603f, 0.500f, 0.174f, 0.331f, 0.330f, 0.500f, 0.421f, 0.801f}, 1.60f},
		{"Broken Piano",     {0.050f, 0.957f, 0.500f, 0.5f, 0.299f, 1.000f, 0.000f, 0.500f, 0.330f, 0.450f, 0.718f, 0.000f}, 2.00f},
		{"Bright Piano",     {0.550f, 0.500f, 0.800f, 0.6f, 1.000f, 0.150f, 0.400f, 0.600f, 0.330f, 0.500f, 0.150f, 0.600f}, 1.40f},
		{"Wide Grand",       {0.700f, 0.450f, 0.450f, 0.5f, 0.600f, 0.400f, 0.450f, 1.000f, 0.330f, 0.500f, 0.250f, 0.650f}, 1.00f},
	};
	// clang-format on

	// Waveform data and key mapping (hard-wired in mdaPiano)
	const int32_t KeyGroups[15][5] = {
		// Root High  Pos      End      Loop
		{36, 37, 0, 36275, 14774},
		{40, 41, 36278, 83135, 16268},
		{43, 45, 83137, 146756, 33541},
		{48, 49, 146758, 204997, 21156},
		{52, 53, 204999, 244908, 17191},
		{55, 57, 244910, 290978, 23286},
		{60, 61, 290980, 342948, 18002},
		{64, 65, 342950, 391750, 19746},
		{67, 69, 391752, 436915, 22253},
		{72, 73, 436917, 468807, 8852},
		{76, 77, 468809, 492772, 9693},
		{79, 81, 492774, 532293, 10596},
		{84, 85, 532295, 560192, 6011},
		{88, 89, 560194, 574121, 3414},
		{93, 999, 574123, 586343, 2399},
	};

	// The keygroup samples play 2.6-8.7 cents sharp (tests/piano, Plain Piano):
	// correction in semitones, so that the keyboard is in 12-TET before the
	// program's fine / stretch / random tuning
	const float KeyGroupTuning[15] = {-0.062f, -0.057f, -0.087f, -0.050f, -0.054f, -0.055f, -0.029f, -0.050f,
	                                  -0.026f, -0.070f, -0.068f, -0.058f, -0.049f, -0.068f, -0.048f};

	// Denormal numbers are very slow on x86 (and Circle leaves FPCR.FZ off):
	// flush them to zero on the rendering core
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
}

CPianoCore::CPianoCore(unsigned nSampleRate)
	: m_nSampleRate(static_cast<float>(nSampleRate)),
	  m_nInvSampleRate(1.0f / nSampleRate),
	  m_nProgram(0),
	  m_Parameters{},
	  m_KeyGroups{},
	  m_Voices{},
	  m_nActiveVoices(0),
	  m_nPoly(DefaultVoices),
	  m_bSustain(false),
	  m_bSostenuto(false),
	  m_Comb{},
	  m_nCombPos(0),
	  m_nCombMask(nSampleRate > 64000 ? 0xFF : 0x7F),
	  m_nSize(0),
	  m_nSizeVel(0.0f),
	  m_nMuffVel(0.0f),
	  m_nVelSens(1.0f),
	  m_nFine(0.0f),
	  m_nRandom(0.0f),
	  m_nStretch(0.0f),
	  m_nCombDepth(0.0f),
	  m_nTrim(1.0f),
	  m_nWidth(0.0f),
	  m_nMuff(160.0f),
	  m_nVolume(0.2f),
	  m_nExpression(1.0f),
	  m_nPitchBend(0.0f),
	  m_nMasterTune(0.0f),
	  m_nPitchBendRange(2)
{
	for (int i = 0; i < 15; ++i)
	{
		m_KeyGroups[i].Root = KeyGroups[i][0];
		m_KeyGroups[i].High = KeyGroups[i][1];
		m_KeyGroups[i].Pos = KeyGroups[i][2];
		m_KeyGroups[i].End = KeyGroups[i][3];
		m_KeyGroups[i].Loop = KeyGroups[i][4];
	}

	SetProgram(0);
}

const char* CPianoCore::GetProgramName(unsigned nProgram)
{
	return nProgram < Programs ? ::Programs[nProgram].Name : "?";
}

void CPianoCore::SetPolyphony(unsigned nVoices)
{
	m_nPoly = static_cast<int32_t>(nVoices < 1 ? 1 : (nVoices > MaxVoices ? MaxVoices : nVoices));
	while (m_nActiveVoices > m_nPoly)
		m_Voices[--m_nActiveVoices].Env = 0.0f;
}

void CPianoCore::SetProgram(unsigned nProgram)
{
	m_nProgram = nProgram % Programs;
	memcpy(m_Parameters, ::Programs[m_nProgram].Parameters, sizeof(m_Parameters));
	Update();
}

void CPianoCore::SetParameter(TParameter Parameter, float nValue)
{
	m_Parameters[Parameter] = nValue;
	Update();
}

void CPianoCore::Update()
{
	const float* p = m_Parameters;
	m_nSize = static_cast<int32_t>(12.0f * p[Hardness] - 6.0f);
	m_nSizeVel = 0.12f * p[VelocityToHardness];
	m_nMuffVel = p[VelocityToMuffle] * p[VelocityToMuffle] * 5.0f;

	m_nVelSens = 1.0f + p[VelocityCurve] + p[VelocityCurve];
	if (p[VelocityCurve] < 0.25f)
		m_nVelSens -= 0.75f - 3.0f * p[VelocityCurve];

	m_nFine = p[FineTuning] - 0.5f;
	m_nRandom = 0.077f * p[RandomTuning] * p[RandomTuning];
	m_nStretch = 0.000434f * (p[StretchTuning] - 0.5f);

	m_nCombDepth = p[StereoWidth] * p[StereoWidth];
	m_nTrim = 1.50f - 0.79f * m_nCombDepth;
	m_nWidth = 0.04f * p[StereoWidth];
	if (m_nWidth > 0.03f)
		m_nWidth = 0.03f;
}

void CPianoCore::NoteOn(int32_t nNote, int32_t nVelocity)
{
	// A key struck again: fade what its previous strike still plays (also when
	// held by a pedal), so repeated notes under the pedal don't pile up voices
	const float nFadeDec = expf(-m_nInvSampleRate / RestrikeFadeSeconds);
	for (int32_t v = 0; v < m_nActiveVoices; ++v)
	{
		TVoice& Voice = m_Voices[v];
		if (Voice.Note == nNote)
		{
			Voice.Note = -1;
			Voice.bKeyDown = Voice.bSostenuto = false;
			Voice.bReleased = true;
			if (Voice.Dec > nFadeDec)
				Voice.Dec = nFadeDec;
		}
	}

	int32_t vl = 0;
	if (m_nActiveVoices < m_nPoly) // add a note
		vl = m_nActiveVoices++;
	else // steal the quietest voice
	{
		float l = 99.0f;
		for (int32_t v = 0; v < m_nPoly; ++v)
		{
			if (m_Voices[v].Env < l)
			{
				l = m_Voices[v].Env;
				vl = v;
			}
		}
	}
	TVoice& Voice = m_Voices[vl];
	const float* p = m_Parameters;

	int32_t k = (nNote - 60) * (nNote - 60);
	float l = m_nFine + m_nRandom * (static_cast<float>(k % 13) - 6.5f); // random & fine tune
	if (nNote > 60)
		l += m_nStretch * static_cast<float>(k); // stretch

	int32_t s = m_nSize;
	if (nVelocity > 40)
		s += static_cast<int32_t>(m_nSizeVel * static_cast<float>(nVelocity - 40));

	k = 0;
	while (nNote > (m_KeyGroups[k].High + s))
		++k; // find keygroup

	l += static_cast<float>(nNote - m_KeyGroups[k].Root) + KeyGroupTuning[k]; // pitch
	l = 22050.0f * m_nInvSampleRate * expf(0.05776226505f * l);
	Voice.Delta = 65536.0f * l;
	Voice.Frac = 0;
	Voice.Pos = m_KeyGroups[k].Pos;
	Voice.End = m_KeyGroups[k].End;
	Voice.Loop = m_KeyGroups[k].Loop;

	Voice.Env = (0.5f + m_nVelSens) * powf(0.0078f * nVelocity, m_nVelSens); // velocity

	l = 50.0f + p[Muffle] * p[Muffle] * m_nMuff + m_nMuffVel * static_cast<float>(nVelocity - 64); // muffle
	if (l < (55.0f + 0.25f * static_cast<float>(nNote)))
		l = 55.0f + 0.25f * static_cast<float>(nNote);
	if (l > 210.0f)
		l = 210.0f;
	Voice.FF = l * l * m_nInvSampleRate;
	Voice.F0 = Voice.F1 = 0.0f;

	Voice.Note = nNote;
	Voice.bKeyDown = true;
	Voice.bSostenuto = false;
	Voice.bReleased = false;

	int32_t nPanNote = nNote < 12 ? 12 : (nNote > 108 ? 108 : nNote); // note -> pan
	l = m_nTrim;
	Voice.OutR = l + l * m_nWidth * static_cast<float>(nPanNote - 60);
	Voice.OutL = l + l - Voice.OutR;

	if (nPanNote < 44)
		nPanNote = 44; // limit max decay length
	l = 2.0f * p[EnvelopeDecay];
	if (l < 1.0f)
		l += 0.25f - 0.5f * p[EnvelopeDecay];
	Voice.Dec = static_cast<float>(exp(-m_nInvSampleRate * exp(-0.6 + 0.033 * nPanNote - l)));
}

void CPianoCore::Release(TVoice& Voice)
{
	Voice.bReleased = true;
	if (Voice.Note < NoDamperNote) // no release on the highest notes
		Voice.Dec = static_cast<float>(
			exp(-m_nInvSampleRate * exp(2.0 + 0.017 * Voice.Note - 2.0 * m_Parameters[EnvelopeRelease])));
}

void CPianoCore::NoteOff(int32_t nNote)
{
	for (int32_t v = 0; v < m_nActiveVoices; ++v)
	{
		TVoice& Voice = m_Voices[v];
		if (Voice.Note != nNote || !Voice.bKeyDown)
			continue;
		Voice.bKeyDown = false;
		if (!m_bSustain && !Voice.bSostenuto)
			Release(Voice);
	}
}

void CPianoCore::ReleaseUnheld()
{
	for (int32_t v = 0; v < m_nActiveVoices; ++v)
	{
		TVoice& Voice = m_Voices[v];
		if (!Voice.bReleased && !Voice.bKeyDown && !Voice.bSostenuto && !m_bSustain)
			Release(Voice);
	}
}

void CPianoCore::AllSoundOff()
{
	for (int32_t v = 0; v < m_nActiveVoices; ++v)
	{
		TVoice& Voice = m_Voices[v];
		Voice.Dec = 0.99f; // all notes off (mdaPiano)
		Voice.Note = -1;
		Voice.bKeyDown = Voice.bSostenuto = false;
		Voice.bReleased = true;
	}
	m_bSustain = m_bSostenuto = false;
	m_nMuff = 160.0f;
}

void CPianoCore::ControlChange(uint8_t nController, uint8_t nValue)
{
	const float nNorm = nValue / 127.0f;

	switch (nController)
	{
		case 7: // Volume (mdaPiano curve; 100 = 0.2 like its default)
			m_nVolume = 0.00002f * nValue * nValue;
			break;

		case 11:
			m_nExpression = nNorm;
			break;

		case 64: // Damper (sustain) pedal
			m_bSustain = nValue >= 64;
			if (!m_bSustain)
				ReleaseUnheld();
			break;

		case 66: // Sostenuto: holds the keys that are down when it is pressed
			if (nValue >= 64 && !m_bSostenuto)
			{
				for (int32_t v = 0; v < m_nActiveVoices; ++v)
					if (m_Voices[v].bKeyDown)
						m_Voices[v].bSostenuto = true;
			}
			else if (nValue < 64 && m_bSostenuto)
			{
				for (int32_t v = 0; v < m_nActiveVoices; ++v)
					m_Voices[v].bSostenuto = false;
				ReleaseUnheld();
			}
			m_bSostenuto = nValue >= 64;
			break;

		case 67: // Soft pedal (mdaPiano: muffles new notes)
			m_nMuff = 0.01f * static_cast<float>((127 - nValue) * (127 - nValue));
			break;

		case 71:
			SetParameter(Hardness, nNorm);
			break;

		case 72:
			SetParameter(EnvelopeRelease, nNorm);
			break;

		case 73:
			SetParameter(EnvelopeDecay, nNorm);
			break;

		case 74: // Brightness: muffling filter (127 = open)
			SetParameter(Muffle, nNorm);
			break;

		case 76:
			SetParameter(StereoWidth, nNorm);
			break;

		case 77: // Master tuning +-50 cents, all sounding notes (64 = 0)
			m_nMasterTune = (static_cast<int>(nValue) - 64) / 128.0f;
			break;

		case 78:
			SetParameter(StretchTuning, nNorm);
			break;

		case 94: // Random detuning
			SetParameter(RandomTuning, nNorm);
			break;

		case 120: // All sound off
			AllSoundOff();
			break;

		case 121: // Reset all controllers
			m_nExpression = 1.0f;
			m_nPitchBend = 0.0f;
			m_nMuff = 160.0f;
			m_bSustain = false;
			for (int32_t v = 0; v < m_nActiveVoices; ++v)
				m_Voices[v].bSostenuto = false;
			m_bSostenuto = false;
			ReleaseUnheld();
			break;

		case 123: // All notes off: as if every key went up (pedals still hold)
			for (int32_t v = 0; v < m_nActiveVoices; ++v)
				if (m_Voices[v].bKeyDown)
					NoteOff(m_Voices[v].Note);
			break;

		default:
			break;
	}
}

void CPianoCore::ShortMessage(uint32_t nMessage)
{
	const uint8_t nStatus = nMessage & 0xFF;
	const uint8_t nData1 = (nMessage >> 8) & 0x7F;
	const uint8_t nData2 = (nMessage >> 16) & 0x7F;

	switch (nStatus & 0xF0)
	{
		case 0x80:
			NoteOff(nData1);
			break;

		case 0x90:
			if (nData2 > 0)
				NoteOn(nData1, nData2);
			else
				NoteOff(nData1);
			break;

		case 0xB0:
			ControlChange(nData1, nData2);
			break;

		case 0xC0:
			SetProgram(nData1);
			break;

		case 0xE0:
			m_nPitchBend = (((nData2 << 7) | nData1) - 8192) * m_nPitchBendRange / 8192.0f;
			break;

		default:
			break;
	}
}

void CPianoCore::Render(float* pOutBuffer, size_t nFrames)
{
	EnableFlushToZero();

	const float nGain = OutputGain * ::Programs[m_nProgram].Level * m_nVolume * m_nExpression;
	const float nCombDepth = m_nCombDepth;

	// Pitch bend and master tuning apply to all sounding voices; the increment is
	// fixed per call
	const float nShift = m_nPitchBend + m_nMasterTune;
	const float nBend = nShift != 0.0f ? exp2f(nShift / 12.0f) : 1.0f;
	int32_t Deltas[MaxVoices];
	for (int32_t v = 0; v < m_nActiveVoices; ++v)
		Deltas[v] = static_cast<int32_t>(m_Voices[v].Delta * nBend);

	for (size_t n = 0; n < nFrames; ++n)
	{
		float l = 0.0f, r = 0.0f;

		for (int32_t v = 0; v < m_nActiveVoices; ++v)
		{
			TVoice& V = m_Voices[v];
			V.Frac += Deltas[v]; // integer-based linear interpolation
			V.Pos += V.Frac >> 16;
			V.Frac &= 0xFFFF;
			if (V.Pos > V.End)
				V.Pos -= V.Loop;

			const int32_t s0 = pianoData[V.Pos];
			const int32_t i = s0 + (((V.Frac >> 1) * (pianoData[V.Pos + 1] - s0)) >> 15);
			const float x = V.Env * static_cast<float>(i) * (1.0f / 32768.0f);

			V.Env = V.Env * V.Dec;               // envelope
			V.F0 += V.FF * (x + V.F1 - V.F0); // muffle filter
			V.F1 = x;

			l += V.OutL * V.F0;
			r += V.OutR * V.F0;
		}

		m_Comb[m_nCombPos] = l + r;
		m_nCombPos = (m_nCombPos + 1) & m_nCombMask;
		const float x = nCombDepth * m_Comb[m_nCombPos]; // stereo simulator

		pOutBuffer[n * 2] = (l + x) * nGain;
		pOutBuffer[n * 2 + 1] = (r - x) * nGain;
	}

	for (int32_t v = 0; v < m_nActiveVoices;)
	{
		if (m_Voices[v].Env < Silence)
			m_Voices[v] = m_Voices[--m_nActiveVoices];
		else
			++v;
	}
}
