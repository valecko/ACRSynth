//
// minisynthcore.cpp
//
// ACRSynth: polyphonic virtual analog engine built from MiniSynth Pi modules.
// See minisynthcore.h.
//
// This file is part of ACRSynth (mt32-pi fork), GPLv3+.
//

#include "synth/minisynth/minisynthcore.h"

#include <cmath>
#include <cstdio>

// MiniSynth Pi modules (external/minisynth/src)
#include "patch.h"
#include "reverbmodule.h"
#include "voice.h"

namespace
{
	constexpr uint8_t NoKey = 255;

	// Default MIDI CC mapping, as in MiniSynth's config/midi-cc.txt
	struct TCCMapping
	{
		uint8_t Controller;
		TSynthParameter Parameter;
	};

	const TCCMapping CCMap[] = {
		{7, SynthVolume},
		{71, VCFResonance},
		{74, VCFCutoffFrequency},
		{91, ReverbVolume},
		{94, VCODetune},
	};
}

CMiniSynthCore::CMiniSynthCore()
	: m_ppVoices(nullptr),
	  m_nVoices(0),
	  m_pVoiceAge(nullptr),
	  m_pVoiceKey(nullptr),
	  m_pVoiceSustained(nullptr),
	  m_nAgeCounter(0),
	  m_pPatch{nullptr},
	  m_nPatch(0),
	  m_pReverb(nullptr),
	  m_nPatchVolume(0.0f),
	  m_bSustain(false)
{
}

CMiniSynthCore::~CMiniSynthCore()
{
	for (unsigned i = 0; i < m_nVoices; ++i)
		delete m_ppVoices[i];
	delete[] m_ppVoices;
	delete[] m_pVoiceAge;
	delete[] m_pVoiceKey;
	delete[] m_pVoiceSustained;

	for (CPatch* pPatch : m_pPatch)
		delete pPatch;

	delete m_pReverb;
}

bool CMiniSynthCore::Initialize(unsigned nVoices, const char* pPatchDirectory, unsigned* pPatchesFound)
{
	m_nVoices = nVoices < 1 ? 1 : (nVoices > MaxVoices ? MaxVoices : nVoices);
	m_ppVoices = new CVoice*[m_nVoices];
	m_pVoiceAge = new uint32_t[m_nVoices];
	m_pVoiceKey = new uint8_t[m_nVoices];
	m_pVoiceSustained = new bool[m_nVoices];
	m_pReverb = new CReverbModule;
	if (!m_ppVoices || !m_pVoiceAge || !m_pVoiceKey || !m_pVoiceSustained || !m_pReverb)
		return false;

	for (unsigned i = 0; i < m_nVoices; ++i)
	{
		m_ppVoices[i] = new CVoice;
		if (!m_ppVoices[i])
			return false;
		m_pVoiceAge[i] = 0;
		m_pVoiceKey[i] = NoKey;
		m_pVoiceSustained[i] = false;
	}

	unsigned nFound = 0;
	for (unsigned i = 0; i < Patches; ++i)
	{
		char FileName[256];
		snprintf(FileName, sizeof(FileName), "%s/patch%u.txt", pPatchDirectory, i);

		// The FATFS pointer is not used by CPropertiesFatFsFile (it opens by path)
		m_pPatch[i] = new CPatch(FileName, nullptr);
		if (!m_pPatch[i])
			return false;
		if (m_pPatch[i]->Load())
			++nFound;
	}

	if (pPatchesFound)
		*pPatchesFound = nFound;

	m_nPatch = 0;
	ApplyPatch();
	return true;
}

void CMiniSynthCore::ApplyPatch()
{
	CPatch* pPatch = m_pPatch[m_nPatch];

	for (unsigned i = 0; i < m_nVoices; ++i)
		m_ppVoices[i]->SetPatch(pPatch);

	m_pReverb->SetDecay(pPatch->GetParameter(ReverbDecay) / 100.0f);
	m_pReverb->SetWetDryRatio(pPatch->GetParameter(ReverbVolume) / 100.0f);

	// Same volume curve as CMiniSynthesizer::SetPatch()
	m_nPatchVolume = powf(pPatch->GetParameter(SynthVolume) / 100.0f, 3.3f);
}

void CMiniSynthCore::NoteOn(uint8_t nKey, uint8_t nVelocity)
{
	if (nVelocity == 0)
	{
		NoteOff(nKey);
		return;
	}

	// 1. voice already playing this key (retrigger), 2. idle voice,
	// 3. oldest voice in release, 4. oldest playing voice
	int nVoice = -1;
	for (unsigned i = 0; i < m_nVoices && nVoice < 0; ++i)
		if (m_ppVoices[i]->GetKeyNumber() == nKey)
			nVoice = i;

	for (unsigned i = 0; i < m_nVoices && nVoice < 0; ++i)
		if (m_ppVoices[i]->GetState() == VoiceStateIdle)
			nVoice = i;

	for (int nPass = 0; nPass < 2 && nVoice < 0; ++nPass)
	{
		uint32_t nOldest = UINT32_MAX;
		for (unsigned i = 0; i < m_nVoices; ++i)
		{
			const bool bReleasing = m_ppVoices[i]->GetState() == VoiceStateRelease;
			if ((nPass == 1 || bReleasing) && m_pVoiceAge[i] < nOldest)
			{
				nOldest = m_pVoiceAge[i];
				nVoice = i;
			}
		}
	}

	m_ppVoices[nVoice]->NoteOn(nKey, nVelocity);
	m_pVoiceKey[nVoice] = nKey;
	m_pVoiceSustained[nVoice] = false;
	m_pVoiceAge[nVoice] = m_nAgeCounter++;
}

void CMiniSynthCore::NoteOff(uint8_t nKey)
{
	for (unsigned i = 0; i < m_nVoices; ++i)
	{
		if (m_pVoiceKey[i] != nKey)
			continue;

		if (m_bSustain)
			m_pVoiceSustained[i] = true;
		else
		{
			m_ppVoices[i]->NoteOff();
			m_pVoiceKey[i] = NoKey;
		}
	}
}

void CMiniSynthCore::AllNotesOff()
{
	m_bSustain = false;
	for (unsigned i = 0; i < m_nVoices; ++i)
	{
		if (m_pVoiceKey[i] != NoKey)
			m_ppVoices[i]->NoteOff();
		m_pVoiceKey[i] = NoKey;
		m_pVoiceSustained[i] = false;
	}
}

void CMiniSynthCore::ControlChange(uint8_t nController, uint8_t nValue)
{
	switch (nController)
	{
		case 64: // Sustain
			m_bSustain = nValue >= 64;
			if (!m_bSustain)
			{
				for (unsigned i = 0; i < m_nVoices; ++i)
				{
					if (m_pVoiceSustained[i])
					{
						m_ppVoices[i]->NoteOff();
						m_pVoiceKey[i] = NoKey;
						m_pVoiceSustained[i] = false;
					}
				}
			}
			return;

		case 120: // All sound off
		case 123: // All notes off
			AllNotesOff();
			return;

		default:
			break;
	}

	for (const TCCMapping& Mapping : CCMap)
	{
		if (Mapping.Controller == nController)
		{
			// Like MiniSynth: CC changes the active patch (in RAM only)
			m_pPatch[m_nPatch]->SetMIDIParameter(Mapping.Parameter, nValue);
			ApplyPatch();
			return;
		}
	}
}

void CMiniSynthCore::ProgramChange(uint8_t nProgram)
{
	if (nProgram >= Patches)
		return;

	m_nPatch = nProgram;
	ApplyPatch();
}

void CMiniSynthCore::Render(float* pOutBuffer, size_t nFrames)
{
	for (size_t n = 0; n < nFrames; ++n)
	{
		float nLevel = 0.0f;
		for (unsigned i = 0; i < m_nVoices; ++i)
		{
			CVoice* pVoice = m_ppVoices[i];
			if (pVoice->GetState() != VoiceStateIdle)
			{
				pVoice->NextSample();
				nLevel += pVoice->GetOutputLevel();
			}
		}

		m_pReverb->NextSample(nLevel);
		pOutBuffer[n * 2] = m_pReverb->GetOutputLevelLeft() * m_nPatchVolume;
		pOutBuffer[n * 2 + 1] = m_pReverb->GetOutputLevelRight() * m_nPatchVolume;
	}
}

unsigned CMiniSynthCore::GetActiveVoices() const
{
	unsigned nCount = 0;
	for (unsigned i = 0; i < m_nVoices; ++i)
		if (m_ppVoices[i]->GetState() != VoiceStateIdle)
			++nCount;
	return nCount;
}

const char* CMiniSynthCore::GetPatchName() const
{
	return m_pPatch[m_nPatch]->GetProperty(PatchPropertyName);
}
