//
// tidesvoice.cpp
//
// ACRSynth: playable voice from two Tides 2 slope generators. See tidesvoice.h.
//
// This file is part of ACRSynth (mt32-pi fork), GPLv3+.
//

#include "synth/physical/tidesvoice.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <new>

#include "stmlib/dsp/dsp.h"
#include "stmlib/utils/gate_flags.h"
#include "tides2/poly_slope_generator.h"

namespace
{
	using tides::PolySlopeGenerator;

	constexpr size_t N = CTidesVoice::BlockFrames;
	constexpr size_t EnvelopeFrames = CTidesVoice::BlockFrames / CTidesVoice::EnvelopeDecimation;
	static_assert(CTidesVoice::BlockFrames % CTidesVoice::EnvelopeDecimation == 0, "envelope decimation");
	static_assert(CTidesVoice::OutputModes == tides::OUTPUT_MODE_LAST, "CTidesVoice::OutputModes must match tides::OutputMode");

	// Looping outputs are +-5 V, AD / AR outputs 0..8 V, end-of-attack / release gates 0..8 V
	constexpr float LoopingScale = 1.0f / 5.0f;
	constexpr float UnipolarScale = 1.0f / 8.0f;

	// Mix of the 4 outputs per output mode (gates: shaped, raw, EOA, EOR)
	constexpr float OutputGain[CTidesVoice::OutputModes][PolySlopeGenerator::num_channels] = {
		{1.0f, 0.5f, 0.25f, 0.25f},
		{1.0f, 1.0f, 1.0f, 1.0f},
		{0.5f, 0.5f, 0.5f, 0.5f},
		{0.45f, 0.45f, 0.45f, 0.45f},
	};
	// Stereo position of outputs 1-4 at full width (0 = left, 1 = right)
	constexpr float OutputPan[PolySlopeGenerator::num_channels] = {0.0f, 0.67f, 0.33f, 1.0f};

	constexpr float EnvelopeOff = 1.0e-4f;
	constexpr float PeakLevel = 0.01f;
	// AR: the gate is released once the attack has (almost) reached the top
	constexpr float AttackDone = 0.98f;
	// Envelope smoothing (re-trigger / AR jumps): ~1.5 ms at the envelope rate
	constexpr float EnvelopeSmoothing = 0.105f;
	// Fade after note-off in loop mode: ~80 ms
	constexpr float LoopReleaseSeconds = 0.08f;
}

CTidesVoice::CTidesVoice()
	: m_pOscillator(nullptr),
	  m_pEnvelope(nullptr),
	  m_pMemory(nullptr),
	  m_nSampleRate(48000.0f),
	  m_nVelocity(0.0f),
	  m_nEnvelopeLevel(0.0f),
	  m_nReleaseGain(1.0f),
	  m_bGate(false),
	  m_bEnvelopeGate(false),
	  m_bTrigger(false),
	  m_bPeakReached(false),
	  m_bBusy(false),
	  m_nLastOutputMode(-1),
	  m_nBlocks(0)
{
}

CTidesVoice::~CTidesVoice()
{
	if (m_pOscillator)
		m_pOscillator->~PolySlopeGenerator();
	if (m_pEnvelope)
		m_pEnvelope->~PolySlopeGenerator();
	::operator delete(m_pMemory, std::nothrow);
}

bool CTidesVoice::Initialize(float nSampleRate)
{
	// Zeroed memory like the module's RAM (not every member is set by Init())
	const size_t nSize = 2 * sizeof(PolySlopeGenerator);
	m_pMemory = ::operator new(nSize, std::nothrow);
	if (!m_pMemory)
		return false;
	memset(m_pMemory, 0, nSize);

	m_pOscillator = new (m_pMemory) PolySlopeGenerator;
	m_pEnvelope = new (static_cast<PolySlopeGenerator*>(m_pMemory) + 1) PolySlopeGenerator;
	m_pOscillator->Init();
	m_pEnvelope->Init();
	m_nSampleRate = nSampleRate;
	return true;
}

void CTidesVoice::NoteOn(float nVelocity)
{
	// A free voice restarts the oscillator phase (clean attack); a playing voice keeps it
	if (!m_bBusy)
		m_nLastOutputMode = -1;
	m_nVelocity = nVelocity;
	m_bGate = true;
	m_bEnvelopeGate = true;
	m_bTrigger = true;
	m_bPeakReached = false;
	m_bBusy = true;
	m_nReleaseGain = 1.0f;
	m_nBlocks = 0;
}

void CTidesVoice::NoteOff()
{
	m_bGate = false;
}

void CTidesVoice::Kill()
{
	m_bGate = false;
	m_bEnvelopeGate = false;
	m_bTrigger = false;
	m_bBusy = false;
	m_nEnvelopeLevel = 0.0f;
}

void CTidesVoice::Process(const TParameters& Parameters, float nFrequency, float nGain, float* pLeft, float* pRight)
{
	const int nMode = std::max(0, std::min(Parameters.EnvelopeMode, static_cast<int>(EnvelopeModes) - 1));
	const float nEnvelopeRate = m_nSampleRate / EnvelopeDecimation;
	const bool bTrigger = m_bTrigger;
	m_bTrigger = false;

	// AR: hold the gate until the attack is complete (Tides jumps to the top of
	// the envelope when the gate falls during the attack)
	if (!m_bGate && m_bEnvelopeGate)
	{
		const float nAttackSeconds = Parameters.EnvelopeTime * std::max(Parameters.EnvelopeSlope, 0.01f);
		const bool bTimeout = m_nBlocks * N > (1.5f * nAttackSeconds + 0.05f) * m_nSampleRate;
		if (nMode != EnvelopeAR || m_nEnvelopeLevel >= AttackDone || bTimeout)
			m_bEnvelopeGate = false;
	}

	// Envelope generator (second Tides): control range, 1/8 of the sample rate
	static const tides::RampMode EnvelopeRampModes[EnvelopeModes] = {tides::RAMP_MODE_AD, tides::RAMP_MODE_AR, tides::RAMP_MODE_LOOPING};
	stmlib::GateFlags EnvelopeGates[EnvelopeFrames];
	for (size_t i = 0; i < EnvelopeFrames; ++i)
		EnvelopeGates[i] = m_bEnvelopeGate ? stmlib::GATE_FLAG_HIGH : stmlib::GATE_FLAG_LOW;
	if (bTrigger)
		EnvelopeGates[0] = stmlib::GATE_FLAG_RISING | stmlib::GATE_FLAG_HIGH;

	const float nEnvelopeFrequency = 1.0f / (std::max(Parameters.EnvelopeTime, 0.001f) * nEnvelopeRate);
	PolySlopeGenerator::OutputSample EnvelopeOut[EnvelopeFrames];
	m_pEnvelope->Render(EnvelopeRampModes[nMode], tides::OUTPUT_MODE_GATES, tides::RANGE_CONTROL, nEnvelopeFrequency,
	                    Parameters.EnvelopeSlope, Parameters.EnvelopeShape, 0.5f, 1.0f, EnvelopeGates, nullptr, EnvelopeOut,
	                    EnvelopeFrames);

	float Envelope[EnvelopeFrames + 1];
	Envelope[0] = m_nEnvelopeLevel;
	float nLevel = m_nEnvelopeLevel;
	for (size_t i = 0; i < EnvelopeFrames; ++i)
	{
		const float nRaw = EnvelopeOut[i].channel[0];
		float nTarget = nMode == EnvelopeLoop ? (nRaw * LoopingScale + 1.0f) * 0.5f : nRaw * UnipolarScale;
		nTarget = std::max(0.0f, std::min(nTarget, 1.0f));
		nLevel += (nTarget - nLevel) * EnvelopeSmoothing;
		Envelope[i + 1] = nLevel;
	}
	m_nEnvelopeLevel = nLevel;
	if (nLevel > PeakLevel)
		m_bPeakReached = true;

	// Loop mode: fade out after note-off
	const float nReleaseStart = m_nReleaseGain;
	if (nMode == EnvelopeLoop && !m_bGate)
		m_nReleaseGain *= expf(-4.6f * N / (LoopReleaseSeconds * m_nSampleRate));

	// Oscillator (first Tides): looping ramp in the audio range
	const int nOutputMode = std::max(0, std::min(Parameters.OutputMode, OutputModes - 1));
	bool bResetPhase = false;
	if (nOutputMode != m_nLastOutputMode)
	{
		m_pOscillator->Reset();
		bResetPhase = m_nLastOutputMode < 0;
		m_nLastOutputMode = nOutputMode;
	}
	stmlib::GateFlags OscillatorGates[N];
	std::fill(OscillatorGates, OscillatorGates + N, static_cast<stmlib::GateFlags>(stmlib::GATE_FLAG_LOW));
	if (bResetPhase)
		OscillatorGates[0] = stmlib::GATE_FLAG_RISING | stmlib::GATE_FLAG_HIGH;

	PolySlopeGenerator::OutputSample Out[N];
	m_pOscillator->Render(tides::RAMP_MODE_LOOPING, static_cast<tides::OutputMode>(nOutputMode), tides::RANGE_AUDIO,
	                      nFrequency / m_nSampleRate, Parameters.Slope, Parameters.Shape, Parameters.Smoothness,
	                      Parameters.Shift, OscillatorGates, nullptr, Out, N);

	// Mix of the 4 outputs to stereo
	const float nWidth = std::max(0.0f, std::min(Parameters.Width, 1.0f));
	float GainLeft[PolySlopeGenerator::num_channels], GainRight[PolySlopeGenerator::num_channels];
	for (size_t c = 0; c < PolySlopeGenerator::num_channels; ++c)
	{
		const float nPan = 0.5f + nWidth * (OutputPan[c] - 0.5f);
		const bool bGateOutput = nOutputMode == tides::OUTPUT_MODE_GATES && c >= 2;
		const float nChannelGain = OutputGain[nOutputMode][c] * (bGateOutput ? UnipolarScale : LoopingScale);
		GainLeft[c] = nChannelGain * (1.0f - nPan);
		GainRight[c] = nChannelGain * nPan;
	}

	const float nVoiceGain = nGain * m_nVelocity;
	const float nReleaseStep = (m_nReleaseGain - nReleaseStart) / N;
	float nRelease = nReleaseStart;
	for (size_t i = 0; i < N; ++i)
	{
		const size_t k = i / EnvelopeDecimation;
		const float t = static_cast<float>(i % EnvelopeDecimation + 1) / EnvelopeDecimation;
		const float nEnvelope = Envelope[k] + (Envelope[k + 1] - Envelope[k]) * t;
		nRelease += nReleaseStep;
		const float nAmp = nEnvelope * nRelease * nVoiceGain;

		float nLeft = 0.0f, nRight = 0.0f;
		for (size_t c = 0; c < PolySlopeGenerator::num_channels; ++c)
		{
			nLeft += Out[i].channel[c] * GainLeft[c];
			nRight += Out[i].channel[c] * GainRight[c];
		}
		pLeft[i] += nLeft * nAmp;
		pRight[i] += nRight * nAmp;
	}

	++m_nBlocks;

	// Free the voice once it is silent
	const float nElapsed = static_cast<float>(m_nBlocks * N) / m_nSampleRate;
	switch (nMode)
	{
		case EnvelopeAD:
			if (nLevel < EnvelopeOff && (m_bPeakReached || nElapsed > 1.5f * Parameters.EnvelopeTime + 0.5f))
				Kill();
			break;

		case EnvelopeAR:
			if (!m_bEnvelopeGate && nLevel < EnvelopeOff && (m_bPeakReached || nElapsed > 0.5f))
				Kill();
			break;

		default:
			if (!m_bGate && m_nReleaseGain < EnvelopeOff)
				Kill();
			break;
	}
}
