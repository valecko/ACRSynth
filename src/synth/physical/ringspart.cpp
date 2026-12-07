//
// ringspart.cpp
//
// ACRSynth: thin wrapper around rings::Part for CPhysicalCore. See ringspart.h.
//
// This file is part of ACRSynth (mt32-pi fork), GPLv3+.
//

#include "synth/physical/ringspart.h"

#include <algorithm>
#include <cstring>
#include <new>

#include "rings/dsp/dsp.h"
#include "rings/dsp/part.h"
#include "rings/dsp/patch.h"
#include "rings/dsp/performance_state.h"

namespace
{
	constexpr size_t ReverbBufferWords = 32768;

	static_assert(rings::kMaxBlockSize == CRingsPart::BlockFrames, "CRingsPart::BlockFrames must match rings::kMaxBlockSize");
	static_assert(rings::kMaxPolyphony == CRingsPart::MaxPolyphony, "CRingsPart::MaxPolyphony must match rings::kMaxPolyphony");
	static_assert(static_cast<int>(rings::RESONATOR_MODEL_STRING_AND_REVERB) == CRingsPart::StringAndReverb,
	              "CRingsPart::TModel must follow rings::ResonatorModel");
}

CRingsPart::CRingsPart()
	: m_pPart(nullptr),
	  m_pReverbBuffer(nullptr)
{
}

CRingsPart::~CRingsPart()
{
	delete m_pPart;
	delete[] m_pReverbBuffer;
}

bool CRingsPart::Initialize(unsigned nPolyphony)
{
	m_pPart = new (std::nothrow) rings::Part;
	m_pReverbBuffer = new (std::nothrow) uint16_t[ReverbBufferWords];
	if (!m_pPart || !m_pReverbBuffer)
		return false;

	memset(m_pReverbBuffer, 0, ReverbBufferWords * sizeof(uint16_t));
	m_pPart->Init(m_pReverbBuffer);
	m_pPart->set_polyphony(static_cast<int32_t>(std::max(1u, std::min(nPolyphony, MaxPolyphony))));
	return true;
}

void CRingsPart::SetModel(TModel Model)
{
	m_pPart->set_model(static_cast<rings::ResonatorModel>(Model));
}

unsigned CRingsPart::GetPolyphony() const
{
	return static_cast<unsigned>(m_pPart->polyphony());
}

void CRingsPart::Process(bool bStrum, float nNote, float nFM, int nChord, float nStructure, float nBrightness, float nDamping,
                         float nPosition, float* pOut, float* pAux)
{
	rings::PerformanceState State;
	State.strum = bStrum;
	State.internal_exciter = true; // no audio input: the built-in plucker excites the strings
	State.internal_strum = false;
	State.internal_note = false;
	State.tonic = 0.0f;
	State.note = nNote;
	State.fm = nFM;
	State.chord = nChord;

	rings::Patch Patch;
	Patch.structure = nStructure;
	Patch.brightness = nBrightness;
	Patch.damping = nDamping;
	Patch.position = nPosition;

	static const float Silence[BlockFrames] = {0};
	m_pPart->Process(State, Patch, Silence, pOut, pAux, BlockFrames);
}
