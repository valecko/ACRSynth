//
// warpsvoice.cpp
//
// ACRSynth: playable voice around warps::Modulator. See warpsvoice.h.
//
// This file is part of ACRSynth (mt32-pi fork), GPLv3+.
//

#include "synth/physical/warpsvoice.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <new>

#include "stmlib/dsp/dsp.h"
#include "stmlib/dsp/polyblep.h"
#include "stmlib/dsp/units.h"
#include "stmlib/utils/random.h"
#include "warps/dsp/modulator.h"
#include "warps/resources.h"

namespace
{
	static_assert(CWarpsVoice::BlockFrames <= warps::kMaxBlockSize, "CWarpsVoice::BlockFrames too large");
	static_assert(CWarpsVoice::BlockFrames % 12 == 0, "Warps' vocoder needs a block size divisible by 12");

	// The Warps lookup tables (lut_midi_to_f_*, vocoder filter bank) are computed for
	// the module's 96 kHz. At 48 kHz the internal oscillator would sound an octave
	// lower: compensated here (+12 semitones). The vocoder bands stay an octave lower (accepted).
	constexpr float ModuleSampleRate = 96000.0f;

	// Own oscillators at about half of full scale: Warps' input amplifier saturates
	// with the level knob, as with a 5 Vpp signal on the module
	constexpr float InputLevel = 0.5f;

	// Below this the released voice is free
	constexpr float EnvelopeOff = 1.0e-4f;

	inline float TimeToCoefficient(float nSeconds, float nRate)
	{
		// One-pole coefficient reaching ~99 % after nSeconds
		const float nSamples = std::max(nSeconds * nRate, 1.0f);
		return 1.0f - expf(-4.6f / nSamples);
	}
}

CWarpsVoice::CWarpsVoice()
	: m_pModulator(nullptr),
	  m_pModulatorMemory(nullptr),
	  m_nSampleRate(48000.0f),
	  m_nNoteOffset(12.0f),
	  m_nCarrierShape(1),
	  m_nCarrierPhase(0.0f),
	  m_nCarrierNext(0.0f),
	  m_nModulatorPhase(0.0f),
	  m_nModulatorNext(0.0f),
	  m_nNoiseLP(0.0f),
	  m_Stage(TStage::Idle),
	  m_nEnvelope(0.0f),
	  m_nVelocity(0.0f),
	  m_bGate(false),
	  m_bBusy(false)
{
}

CWarpsVoice::~CWarpsVoice()
{
	if (m_pModulator)
		m_pModulator->~Modulator();
	::operator delete(m_pModulatorMemory, std::nothrow);
}

bool CWarpsVoice::Initialize(float nSampleRate)
{
	// warps::Modulator::Init() leaves some state of the input amplifiers
	// uninitialized (zero RAM on the module): start from zeroed memory
	m_pModulatorMemory = ::operator new(sizeof(warps::Modulator), std::nothrow);
	if (!m_pModulatorMemory)
		return false;
	m_nSampleRate = nSampleRate;
	m_nNoteOffset = 12.0f * logf(ModuleSampleRate / nSampleRate) / logf(2.0f);
	ResetModulator(1);
	return true;
}

void CWarpsVoice::ResetModulator(int nCarrierShape)
{
	if (m_pModulator)
		m_pModulator->~Modulator();
	memset(m_pModulatorMemory, 0, sizeof(warps::Modulator));
	m_pModulator = new (m_pModulatorMemory) warps::Modulator;
	m_pModulator->Init(m_nSampleRate);

	warps::Parameters* pParameters = m_pModulator->mutable_parameters();
	memset(pParameters, 0, sizeof(*pParameters));
	pParameters->carrier_shape = nCarrierShape;
	pParameters->note = 48.0f;
	m_nCarrierShape = nCarrierShape;
}

void CWarpsVoice::NoteOn(float nVelocity)
{
	m_nVelocity = nVelocity;
	m_bGate = true;
	m_bBusy = true;
	m_Stage = TStage::Attack;
}

void CWarpsVoice::NoteOff()
{
	m_bGate = false;
	if (m_Stage != TStage::Idle)
		m_Stage = TStage::Release;
}

void CWarpsVoice::Kill()
{
	m_bGate = false;
	m_bBusy = false;
	m_Stage = TStage::Idle;
	m_nEnvelope = 0.0f;
}

float CWarpsVoice::RenderWave(int nWave, float nIncrement, float& nPhase, float& nNext)
{
	float nThis = nNext;
	nNext = 0.0f;
	nPhase += nIncrement;

	switch (nWave)
	{
		case WaveSine:
		{
			if (nPhase >= 1.0f)
				nPhase -= 1.0f;
			return stmlib::Interpolate(warps::lut_sin, nPhase, 1024.0f);
		}

		case WaveTriangle:
		{
			if (nPhase >= 1.0f)
				nPhase -= 1.0f;
			return nPhase < 0.5f ? 4.0f * nPhase - 1.0f : 3.0f - 4.0f * nPhase;
		}

		case WaveSaw:
		{
			if (nPhase >= 1.0f)
			{
				nPhase -= 1.0f;
				const float t = nPhase / nIncrement;
				nThis -= stmlib::ThisBlepSample(t);
				nNext -= stmlib::NextBlepSample(t);
			}
			nNext += nPhase;
			return 2.0f * nThis - 1.0f;
		}

		case WaveSquare:
		{
			// Rising edge at phase 0, falling edge at 0.5
			if (nPhase >= 1.0f)
			{
				nPhase -= 1.0f;
				const float t = nPhase / nIncrement;
				nThis += stmlib::ThisBlepSample(t);
				nNext += stmlib::NextBlepSample(t);
			}
			else if (nPhase >= 0.5f && nPhase - nIncrement < 0.5f)
			{
				const float t = (nPhase - 0.5f) / nIncrement;
				nThis -= stmlib::ThisBlepSample(t);
				nNext -= stmlib::NextBlepSample(t);
			}
			nNext += nPhase < 0.5f ? 1.0f : 0.0f;
			return 2.0f * nThis - 1.0f;
		}

		default:
		{
			// Noise, slightly low-passed (as Warps' OSCILLATOR_SHAPE_NOISE_LP)
			if (nPhase >= 1.0f)
				nPhase -= 1.0f;
			const float nWhite = stmlib::Random::GetFloat() * 2.0f - 1.0f;
			m_nNoiseLP += 0.5f * (nWhite - m_nNoiseLP);
			return m_nNoiseLP * 1.5f;
		}
	}
}

void CWarpsVoice::Process(const TParameters& Parameters, float nNote, float nGain, float* pOut)
{
	constexpr size_t N = BlockFrames;

	// Envelope (ADSR) at block rate, applied with linear interpolation
	const float nBlockRate = m_nSampleRate / N;
	const float nStart = m_nEnvelope;
	switch (m_Stage)
	{
		case TStage::Attack:
			m_nEnvelope += 1.0f / std::max(Parameters.Attack * nBlockRate, 1.0f);
			if (m_nEnvelope >= 1.0f)
			{
				m_nEnvelope = 1.0f;
				m_Stage = TStage::Decay;
			}
			break;

		case TStage::Decay:
			m_nEnvelope += (Parameters.Sustain - m_nEnvelope) * TimeToCoefficient(Parameters.Decay, nBlockRate);
			if (fabsf(m_nEnvelope - Parameters.Sustain) < 1.0e-3f)
				m_Stage = TStage::Sustain;
			break;

		case TStage::Sustain:
			m_nEnvelope = Parameters.Sustain;
			if (m_nEnvelope < EnvelopeOff)
				m_Stage = TStage::Release;
			break;

		case TStage::Release:
			m_nEnvelope -= m_nEnvelope * TimeToCoefficient(Parameters.Release, nBlockRate);
			if (m_nEnvelope < EnvelopeOff)
			{
				m_nEnvelope = 0.0f;
				m_Stage = TStage::Idle;
			}
			break;

		case TStage::Idle:
			break;
	}

	// Warps parameters (the module interpolates them over the block)
	warps::Parameters* p = m_pModulator->mutable_parameters();
	const bool bInternal = Parameters.CarrierShape > 0;
	p->modulation_algorithm = std::max(0.0f, std::min(Parameters.Algorithm, 1.0f));
	p->modulation_parameter = std::max(0.0f, std::min(Parameters.Timbre, 1.0f));
	// The module's level pots are squared (cv_scaler.cc, normalized inputs)
	p->channel_drive[0] = Parameters.Level1 * Parameters.Level1;
	p->channel_drive[1] = Parameters.Level2 * Parameters.Level2;
	// Warps has one oscillator object per role for all shapes: the leaky
	// integrator of the triangle starts from the state of the saw / sine and runs
	// away (up to hundreds), the wavefolder then reads far outside its table.
	// A new carrier shape therefore starts from a fresh modulator.
	const int nCarrierShape = std::max(0, std::min(Parameters.CarrierShape, CarrierShapes - 1));
	if (nCarrierShape != m_nCarrierShape)
	{
		ResetModulator(nCarrierShape);
		p = m_pModulator->mutable_parameters();
		p->modulation_algorithm = std::max(0.0f, std::min(Parameters.Algorithm, 1.0f));
		p->modulation_parameter = std::max(0.0f, std::min(Parameters.Timbre, 1.0f));
	}
	p->carrier_shape = nCarrierShape;
	p->note = nNote + m_nNoteOffset;

	// Own oscillators
	const float nCarrierHz = 440.0f * stmlib::SemitonesToRatio(nNote - 69.0f);
	const float nModulatorHz = nCarrierHz * stmlib::SemitonesToRatio(Parameters.ModulatorTranspose);
	const float nCarrierIncrement = std::min(nCarrierHz / m_nSampleRate, 0.45f);
	const float nModulatorIncrement = std::min(nModulatorHz / m_nSampleRate, 0.45f);
	// Internal carrier: input 1 is the phase / frequency modulation of the
	// internal oscillator, driven by the modulator oscillator (level 1 = depth)
	const float nFMDepth = Parameters.Level1 * Parameters.Level1 * 0.5f;

	warps::ShortFrame Input[N], Output[N];
	for (size_t i = 0; i < N; ++i)
	{
		const float nModulator = RenderWave(Parameters.ModulatorWave, nModulatorIncrement, m_nModulatorPhase, m_nModulatorNext);
		float nIn1;
		if (bInternal)
			nIn1 = nModulator * nFMDepth;
		else
			nIn1 = RenderWave(WaveSaw, nCarrierIncrement, m_nCarrierPhase, m_nCarrierNext) * InputLevel;
		Input[i].l = static_cast<short>(stmlib::Clip16(static_cast<int32_t>(nIn1 * 32767.0f)));
		Input[i].r = static_cast<short>(stmlib::Clip16(static_cast<int32_t>(nModulator * InputLevel * 32767.0f)));
	}

	m_pModulator->Process(Input, Output, N);

	const float nLevel = nGain * m_nVelocity;
	const float nStep = (m_nEnvelope - nStart) / N;
	float nEnvelope = nStart;
	for (size_t i = 0; i < N; ++i)
	{
		nEnvelope += nStep;
		pOut[i] += Output[i].l * (1.0f / 32768.0f) * nEnvelope * nLevel;
	}

	if (m_Stage == TStage::Idle)
		Kill();
}
