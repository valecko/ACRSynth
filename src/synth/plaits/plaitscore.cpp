//
// plaitscore.cpp
//
// ACRSynth: polyphonic MIDI wrapper around Plaits. See plaitscore.h.
//
// This file is part of ACRSynth (mt32-pi fork), GPLv3+.
//

#include "synth/plaits/plaitscore.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <new>

#include "plaits/dsp/dsp.h"
#include "plaits/dsp/voice.h"
#include "stmlib/utils/buffer_allocator.h"

namespace
{
	constexpr uint8_t NoNote = 255;

	// RAM shared by the engines of one voice (as on the module: 16 KB)
	constexpr size_t VoiceBufferSize = 16384;

	// A released voice is free again after this many silent blocks (~25 ms)
	constexpr unsigned SilentBlocksToFree = 100;
	constexpr float SilenceThreshold = 1.0f / 32768.0f;

	// Plaits tunes for its hardware rate (kCorrectedSampleRate = 47872.34 Hz);
	// running at exactly 48 kHz would be 4.6 cents sharp
	const float TuningCorrection = -12.0f * logf(48000.0f / plaits::kCorrectedSampleRate) / logf(2.0f);

	static_assert(plaits::kBlockSize == 12, "CPlaitsCore::BlockFrames must match plaits::kBlockSize");

	// One Plaits voice uses the full Eurorack output range; scale so that a few
	// voices together stay below full scale (the engine adds a soft limiter)
	constexpr float VoiceGain = 0.3f;

	// The chiptune model treats TRIG as the clock of its arpeggiator and then has
	// no envelope; it is played untriggered (LEVEL only) instead
	constexpr unsigned ChiptuneEngine = 7;

	// Expensive models (host test: 3-10x the CPU time of the others) get fewer voices
	unsigned MaxVoicesForEngine(unsigned nEngine)
	{
		switch (nEngine)
		{
			case 18: // Particle
			case 19: // String
			case 20: // Modal
			case 21: // Bass drum
			case 22: // Snare drum
				return 2;

			default:
				return CPlaitsCore::MaxVoices;
		}
	}

	const char* const EngineNames[CPlaitsCore::Engines] = {
		"VA + VCF",      "Phase Dist",   "Six-op FM 1",  "Six-op FM 2",  "Six-op FM 3",  "Wave Terrain",
		"String Mach",   "Chiptune",     "Virtual Anlg", "Waveshaping",  "Two-op FM",    "Granular",
		"Additive",      "Wavetable",    "Chords",       "Speech",       "Swarm",        "Filt. Noise",
		"Particle",      "String",       "Modal",        "Bass Drum",    "Snare Drum",   "Hi-Hat",
	};
}

CPlaitsCore::CPlaitsCore()
	: m_Voices{},
	  m_nVoices(0),
	  m_nAgeCounter(0),
	  m_nEngine(8),
	  m_nHarmonics(0.5f),
	  m_nTimbre(0.5f),
	  m_nMorph(0.5f),
	  m_nDecay(0.5f),
	  m_nLPGColour(0.5f),
	  m_nPitchBend(0.0f),
	  m_nPitchBendRange(2),
	  m_nVolume(1.0f),
	  m_nExpression(1.0f),
	  m_bSustain(false),
	  m_Block{0},
	  m_nBlockOffset(BlockFrames)
{
}

CPlaitsCore::~CPlaitsCore()
{
	for (TVoiceState& Voice : m_Voices)
	{
		delete Voice.pVoice;
		delete[] Voice.pBuffer;
	}
}

bool CPlaitsCore::Initialize(unsigned nVoices)
{
	m_nVoices = nVoices < 1 ? 1 : (nVoices > MaxVoices ? MaxVoices : nVoices);

	for (unsigned i = 0; i < m_nVoices; ++i)
	{
		TVoiceState& Voice = m_Voices[i];
		Voice.pVoice = new (std::nothrow) plaits::Voice;
		Voice.pBuffer = new (std::nothrow) char[VoiceBufferSize];
		if (!Voice.pVoice || !Voice.pBuffer)
			return false;

		stmlib::BufferAllocator Allocator(Voice.pBuffer, VoiceBufferSize);
		Voice.pVoice->Init(&Allocator);
		Voice.Note = NoNote;
	}

	return true;
}

const char* CPlaitsCore::GetEngineName(unsigned nEngine)
{
	return nEngine < Engines ? EngineNames[nEngine] : "?";
}

void CPlaitsCore::SetEngine(unsigned nEngine)
{
	m_nEngine = nEngine % Engines;
}

void CPlaitsCore::NoteOn(uint8_t nNote, uint8_t nVelocity)
{
	if (nVelocity == 0)
	{
		NoteOff(nNote);
		return;
	}

	// 1. voice playing this note, 2. free voice, 3. oldest released voice, 4. oldest voice
	const unsigned nVoices = std::min(m_nVoices, MaxVoicesForEngine(m_nEngine));
	int nIndex = -1;
	for (unsigned i = 0; i < nVoices && nIndex < 0; ++i)
		if (m_Voices[i].Note == nNote)
			nIndex = i;
	for (unsigned i = 0; i < nVoices && nIndex < 0; ++i)
		if (!m_Voices[i].Busy)
			nIndex = i;
	for (int nPass = 0; nPass < 2 && nIndex < 0; ++nPass)
	{
		uint32_t nOldest = UINT32_MAX;
		for (unsigned i = 0; i < nVoices; ++i)
		{
			if ((nPass == 1 || !m_Voices[i].Gate) && m_Voices[i].Age < nOldest)
			{
				nOldest = m_Voices[i].Age;
				nIndex = i;
			}
		}
	}

	TVoiceState& Voice = m_Voices[nIndex];
	Voice.Retrigger = Voice.Busy; // the gate must go low before Plaits sees a new edge
	Voice.Note = nNote;
	Voice.Pitch = nNote;
	Voice.Level = nVelocity / 127.0f;
	Voice.Gate = true;
	Voice.Sustained = false;
	Voice.Busy = true;
	Voice.SilentBlocks = 0;
	Voice.Age = m_nAgeCounter++;
}

void CPlaitsCore::NoteOff(uint8_t nNote)
{
	for (unsigned i = 0; i < m_nVoices; ++i)
	{
		TVoiceState& Voice = m_Voices[i];
		if (Voice.Note != nNote || !Voice.Gate)
			continue;

		if (m_bSustain)
			Voice.Sustained = true;
		else
		{
			Voice.Gate = false;
			Voice.Note = NoNote;
			Voice.Age = m_nAgeCounter++;
		}
	}
}

void CPlaitsCore::AllNotesOff()
{
	m_bSustain = false;
	for (unsigned i = 0; i < m_nVoices; ++i)
	{
		m_Voices[i].Gate = false;
		m_Voices[i].Sustained = false;
		m_Voices[i].Note = NoNote;
	}
}

void CPlaitsCore::ControlChange(uint8_t nController, uint8_t nValue)
{
	const float nNorm = nValue / 127.0f;

	switch (nController)
	{
		case 1: // Mod wheel: morph
		case 71:
			m_nMorph = nNorm;
			break;

		case 7:
			m_nVolume = nNorm;
			break;

		case 11:
			m_nExpression = nNorm;
			break;

		case 64:
			m_bSustain = nValue >= 64;
			if (!m_bSustain)
			{
				for (unsigned i = 0; i < m_nVoices; ++i)
				{
					TVoiceState& Voice = m_Voices[i];
					if (Voice.Sustained)
					{
						Voice.Sustained = false;
						Voice.Gate = false;
						Voice.Note = NoNote;
						Voice.Age = m_nAgeCounter++;
					}
				}
			}
			break;

		case 70: // Harmonics
			m_nHarmonics = nNorm;
			break;

		case 72: // Release / decay
			m_nDecay = nNorm;
			break;

		case 73: // Low-pass gate colour (VCA ... VCF)
			m_nLPGColour = nNorm;
			break;

		case 74: // Timbre
			m_nTimbre = nNorm;
			break;

		case 120:
		case 123:
			AllNotesOff();
			break;

		case 121:
			m_nExpression = 1.0f;
			m_nPitchBend = 0.0f;
			break;

		default:
			break;
	}
}

void CPlaitsCore::ShortMessage(uint32_t nMessage)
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
			NoteOn(nData1, nData2);
			break;

		case 0xB0:
			ControlChange(nData1, nData2);
			break;

		case 0xC0:
			SetEngine(nData1);
			break;

		case 0xE0:
			m_nPitchBend = (((nData2 << 7) | nData1) - 8192) * m_nPitchBendRange / 8192.0f;
			break;

		default:
			break;
	}
}

void CPlaitsCore::RenderBlock()
{
	plaits::Patch Patch;
	Patch.harmonics = m_nHarmonics;
	Patch.timbre = m_nTimbre;
	Patch.morph = m_nMorph;
	Patch.frequency_modulation_amount = 0.0f;
	Patch.timbre_modulation_amount = 0.0f;
	Patch.morph_modulation_amount = 0.0f;
	Patch.engine = static_cast<int>(m_nEngine);
	Patch.decay = m_nDecay;
	Patch.lpg_colour = m_nLPGColour;

	plaits::Modulations Modulations;
	memset(&Modulations, 0, sizeof(Modulations));
	Modulations.trigger_patched = m_nEngine != ChiptuneEngine;
	Modulations.level_patched = true;

	plaits::Voice::Frame Frames[BlockFrames];
	float Mix[BlockFrames] = {0};

	for (unsigned i = 0; i < m_nVoices; ++i)
	{
		TVoiceState& Voice = m_Voices[i];
		if (!Voice.Busy)
			continue;

		Patch.note = Voice.Pitch + m_nPitchBend + TuningCorrection;

		const bool bGate = Voice.Gate && !Voice.Retrigger;
		Modulations.trigger = bGate ? 1.0f : 0.0f;
		Modulations.level = bGate ? Voice.Level : 0.0f;
		Voice.Retrigger = false;

		Voice.pVoice->Render(Patch, Modulations, Frames, BlockFrames);

		// Plaits outputs inverted 16-bit samples (post gain -32767)
		float nPeak = 0.0f;
		for (size_t n = 0; n < BlockFrames; ++n)
		{
			const float nSample = Frames[n].out * (VoiceGain / -32768.0f);
			Mix[n] += nSample;
			nPeak = std::max(nPeak, fabsf(nSample));
		}

		if (Voice.Gate || nPeak > SilenceThreshold)
			Voice.SilentBlocks = 0;
		else if (++Voice.SilentBlocks >= SilentBlocksToFree)
			Voice.Busy = false;
	}

	const float nGain = m_nVolume * m_nExpression;
	for (size_t n = 0; n < BlockFrames; ++n)
	{
		m_Block[n * 2] = Mix[n] * nGain;
		m_Block[n * 2 + 1] = Mix[n] * nGain;
	}
}

void CPlaitsCore::Render(float* pOutBuffer, size_t nFrames)
{
	size_t nWritten = 0;
	while (nWritten < nFrames)
	{
		if (m_nBlockOffset >= BlockFrames)
		{
			RenderBlock();
			m_nBlockOffset = 0;
		}

		const size_t nCount = std::min(nFrames - nWritten, BlockFrames - m_nBlockOffset);
		memcpy(pOutBuffer + nWritten * 2, m_Block + m_nBlockOffset * 2, nCount * 2 * sizeof(float));
		nWritten += nCount;
		m_nBlockOffset += nCount;
	}
}

unsigned CPlaitsCore::GetActiveVoices() const
{
	unsigned nCount = 0;
	for (unsigned i = 0; i < m_nVoices; ++i)
		if (m_Voices[i].Busy)
			++nCount;
	return nCount;
}
