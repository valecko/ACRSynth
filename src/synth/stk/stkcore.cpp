//
// stkcore.cpp
//
// ACRSynth: STK engine core, see stkcore.h.
//
// This file is part of ACRSynth (mt32-pi fork), GPLv3+.
//

#include <cmath>
#include <new>

#if defined(__SSE__) || defined(__x86_64__)
#include <xmmintrin.h>
#endif

#include "synth/stk/stkcore.h"

// STK headers (unchanged, from external/stk/include)
#include "BandedWG.h"
#include "BeeThree.h"
#include "BlowBotl.h"
#include "Bowed.h"
#include "Clarinet.h"
#include "FMVoices.h"
#include "Flute.h"
#include "HevyMetl.h"
#include "Mandolin.h"
#include "ModalBar.h"
#include "Moog.h"
#include "PercFlut.h"
#include "Rhodey.h"
#include "Saxofony.h"
#include "Shakers.h"
#include "Sitar.h"
#include "StifKarp.h"
#include "TubeBell.h"
#include "Wurley.h"

namespace stk
{
	// Counted by Stk::handleError (src/synth/stk/stkbase.cpp)
	extern unsigned nACRSynthErrorCount;
}

namespace
{
	enum class TKind
	{
		Clarinet,
		Saxofony,
		Flute,
		BlowBotl,
		Bowed,
		StifKarp,
		Sitar,
		Mandolin,
		ModalBar,
		Rhodey,
		Wurley,
		TubeBell,
		BeeThree,
		FMVoices,
		PercFlut,
		HevyMetl,
		BandedWG,
		Moog,
		Shakers,
	};

	struct TProgram
	{
		const char* Name;
		TKind Kind;
		int Preset;         // ModalBar / BandedWG preset, -1 = none
		float Gain;         // output level balance (8-note chord peak about 0.6, tests/stk)
		int ExtraCC;        // STK controller number for MIDI CC 73, 0 = none
		// Tuning correction (tests/stk/fit_tuning.py): the instrument sounds with
		// period PeriodScale * p + PeriodOffset samples when given period p
		float PeriodScale;
		float PeriodOffset;
		// Fade-out after the release in seconds (to -60 dB) for instruments that
		// keep ringing after noteOff, 0 = only the instrument's own release
		float ReleaseTime;
		bool Harmonic;      // stable pitch (tuning checked by tests/stk)
	};

	// Programs in program change / button 2 order. STK Brass is left out: at 48 kHz
	// it does not speak below A4 (tests/stk/stk_explore.cpp).
	const TProgram Programs[] = {
		{"Clarinet",     TKind::Clarinet, -1, 0.25f, 0,  1.0f,     0.0f, 0.0f, true},
		{"Saxophone",    TKind::Saxofony, -1, 0.19f, 26, 1.00445f, 0.569f, 0.0f, true},
		{"Flute",        TKind::Flute,    -1, 0.38f, 0,  0.97454f, 1.047f, 0.0f, true},
		{"Blow Bottle",  TKind::BlowBotl, -1, 0.37f, 0,  1.0f,     0.0f, 0.0f, true},
		{"Bowed String", TKind::Bowed,    -1, 0.9f, 0,  1.00189f, -0.598f, 0.0f, true},
		{"Stiff String", TKind::StifKarp, -1, 0.53f, 0,  1.00069f, 0.967f, 0.0f, true},
		{"Sitar",        TKind::Sitar,    -1, 1.0f, 0,  1.00034f, 1.046f, 0.0f, true},
		{"Mandolin",     TKind::Mandolin, -1, 1.0f, 0,  1.00183f, 1.416f, 0.0f, true},
		{"Marimba",      TKind::ModalBar, 0,  0.4f, 8,  1.0f,     0.0f, 0.0f, true},
		{"Vibraphone",   TKind::ModalBar, 1,  0.5f, 8,  1.0f,     0.0f, 0.0f, true},
		{"Rhodes",       TKind::Rhodey,   -1, 0.5f, 0,  1.0f,     0.0f, 0.0f, true},
		{"Wurlitzer",    TKind::Wurley,   -1, 0.65f, 0,  1.0f,     0.0f, 0.0f, true},
		{"Tubular Bell", TKind::TubeBell, -1, 0.58f, 0,  1.0f,     0.0f, 0.0f, false},
		{"B3 Organ",     TKind::BeeThree, -1, 0.55f, 0,  1.0f,     0.0f, 0.0f, true},
		{"FM Voices",    TKind::FMVoices, -1, 0.3f, 0,  1.0f,     0.0f, 0.0f, true},
		// STK PercFlut sounds a fifth above the note (carrier ratio 1.5)
		{"Perc Flute",   TKind::PercFlut, -1, 0.83f, 0,  1.0f / 1.5f, 0.0f, 0.0f, true},
		{"Heavy Metal",  TKind::HevyMetl, -1, 0.59f, 0,  1.0f,     0.0f, 0.0f, true},
		{"Tibetan Bowl", TKind::BandedWG, 3,  2.4f, 0,  1.0f,     0.0f, 2.0f, false},
		{"Moog",         TKind::Moog,     -1, 0.45f, 0,  1.0f,     0.0f, 0.0f, true},
		{"Shakers",      TKind::Shakers,  -1, 1.8f, 0,  1.0f,     0.0f, 0.0f, false},
	};

	constexpr unsigned ProgramCount = sizeof(Programs) / sizeof(Programs[0]);

	// MIDI CC -> STK controller number (STK uses its own numbers, see the STK
	// instrument headers). Index = slot in m_ControllerValues. CC 73 maps to the
	// instrument specific TProgram::ExtraCC.
	struct TControllerMap
	{
		uint8_t MIDI;
		int STK;
	};
	const TControllerMap ControllerMap[] = {
		{1, 1},   // mod wheel: vibrato / LFO depth
		{70, 2},  // e.g. reed stiffness, lip tension, bow pressure, modulator index
		{71, 4},  // e.g. noise, slide, bow position, crossfade, stick position
		{72, 11}, // e.g. vibrato / LFO speed, string sustain
		{73, 0},  // instrument specific (Saxophone: reed aperture, ModalBar: direct stick mix)
	};
	constexpr unsigned ControllerSlots = sizeof(ControllerMap) / sizeof(ControllerMap[0]);

	// Breath controller (CC 2) and channel pressure: STK 128 (breath pressure, bow
	// velocity, volume, ...), only sent to sounding voices
	constexpr int STKPressure = 128;

	constexpr float MinFrequency = 20.0f; // lowest note frequency (delay line sizes)
	constexpr size_t BlockFrames = 64;
	constexpr float SilenceLevel = 1e-4f;
	constexpr unsigned SilentBlocksToFree = 75; // 0.1 s at 48 kHz
	constexpr float ReleaseFadeLevel = 0.001f;  // -60 dB after TProgram::ReleaseTime

	// Decaying filters produce denormal numbers, which are very slow on x86 (and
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

	stk::Instrmnt* CreateInstrument(const TProgram& Program)
	{
		switch (Program.Kind)
		{
			case TKind::Clarinet: return new (std::nothrow) stk::Clarinet(MinFrequency);
			case TKind::Saxofony: return new (std::nothrow) stk::Saxofony(MinFrequency);
			case TKind::Flute: return new (std::nothrow) stk::Flute(MinFrequency);
			case TKind::BlowBotl: return new (std::nothrow) stk::BlowBotl();
			case TKind::Bowed: return new (std::nothrow) stk::Bowed(MinFrequency);
			case TKind::StifKarp: return new (std::nothrow) stk::StifKarp(MinFrequency);
			case TKind::Sitar: return new (std::nothrow) stk::Sitar(MinFrequency);
			case TKind::Mandolin: return new (std::nothrow) stk::Mandolin(MinFrequency);
			case TKind::ModalBar:
			{
				stk::ModalBar* const pBar = new (std::nothrow) stk::ModalBar();
				if (pBar)
					pBar->setPreset(Program.Preset);
				return pBar;
			}
			case TKind::Rhodey: return new (std::nothrow) stk::Rhodey();
			case TKind::Wurley: return new (std::nothrow) stk::Wurley();
			case TKind::TubeBell: return new (std::nothrow) stk::TubeBell();
			case TKind::BeeThree: return new (std::nothrow) stk::BeeThree();
			case TKind::FMVoices: return new (std::nothrow) stk::FMVoices();
			case TKind::PercFlut: return new (std::nothrow) stk::PercFlut();
			case TKind::HevyMetl: return new (std::nothrow) stk::HevyMetl();
			case TKind::BandedWG:
			{
				stk::BandedWG* const pBar = new (std::nothrow) stk::BandedWG();
				if (pBar)
					pBar->setPreset(Program.Preset);
				return pBar;
			}
			case TKind::Moog: return new (std::nothrow) stk::Moog();
			case TKind::Shakers: return new (std::nothrow) stk::Shakers();
		}
		return nullptr;
	}

	inline float NoteFrequency(int nNote)
	{
		const float nFrequency = 440.0f * std::pow(2.0f, (nNote - 69) / 12.0f);
		return nFrequency < MinFrequency ? MinFrequency : nFrequency;
	}

	// Mandolin: STK leaves the strings ringing after noteOff; the string sustain
	// (STK 11, loop gain 0.97..1.0) is lowered on release and restored on the next
	// note (STK default loop gain 0.995 = value 107)
	constexpr int MandolinSustainCC = 11;
	constexpr uint8_t MandolinDefaultSustain = 107;
}

unsigned stk::nACRSynthErrorCount = 0;

float CStkCore::PlayFrequency(float nFrequency) const
{
	// Tuning correction and pitch bend
	const TProgram& Program = Programs[m_nProgram];
	const float nBent = nFrequency * std::pow(2.0f, m_nPitchBend * m_nPitchBendRange / 12.0f);
	const float nPeriod = (m_nSampleRate / nBent - Program.PeriodOffset) / Program.PeriodScale;
	return m_nSampleRate / nPeriod;
}

CStkCore::CStkCore(unsigned nSampleRate)
	: m_nSampleRate(nSampleRate),
	  m_nProgram(0),
	  m_nVoices(8),
	  m_Voices{},
	  m_nAgeCounter(0),
	  m_bSustain(false),
	  m_nVolume(100.0f / 127.0f),
	  m_nExpression(1.0f),
	  m_nGain(0.0f),
	  m_nPitchBend(0.0f),
	  m_nPitchBendRange(2)
{
	// Must be set before any STK object is created (delay line lengths, rates)
	stk::Stk::setSampleRate(nSampleRate);
	stk::Stk::showWarnings(false);
	stk::Stk::printErrors(false);

	for (int& nValue : m_ControllerValues)
		nValue = -1;
}

CStkCore::~CStkCore()
{
	DeleteVoices();
}

unsigned CStkCore::GetProgramCount()
{
	return ProgramCount;
}

const char* CStkCore::GetProgramName(unsigned nProgram)
{
	return nProgram < ProgramCount ? Programs[nProgram].Name : "";
}

bool CStkCore::IsHarmonic(unsigned nProgram)
{
	return nProgram < ProgramCount && Programs[nProgram].Harmonic;
}

unsigned CStkCore::GetErrorCount()
{
	return stk::nACRSynthErrorCount;
}

unsigned CStkCore::GetActiveVoices() const
{
	unsigned nActive = 0;
	for (unsigned i = 0; i < m_nVoices; ++i)
		nActive += m_Voices[i].Note >= 0;
	return nActive;
}

void CStkCore::DeleteVoices()
{
	for (TVoice& Voice : m_Voices)
	{
		delete Voice.pInstrument;
		Voice = TVoice{};
		Voice.Note = -1;
	}
}

bool CStkCore::CreateVoices()
{
	DeleteVoices();

	const unsigned nErrors = stk::nACRSynthErrorCount;
	const TProgram& Program = Programs[m_nProgram];
	for (unsigned i = 0; i < m_nVoices; ++i)
	{
		stk::Instrmnt* const pInstrument = CreateInstrument(Program);
		if (!pInstrument)
			return false;
		m_Voices[i].pInstrument = pInstrument;

		// Controllers received before the program change
		for (unsigned nSlot = 0; nSlot < ControllerSlots; ++nSlot)
		{
			const int nSTK = nSlot == ControllerSlots - 1 ? Program.ExtraCC : ControllerMap[nSlot].STK;
			if (nSTK && m_ControllerValues[nSlot] >= 0)
				pInstrument->controlChange(nSTK, m_ControllerValues[nSlot]);
		}
	}

	return stk::nACRSynthErrorCount == nErrors;
}

bool CStkCore::SetPolyphony(unsigned nVoices)
{
	m_nVoices = nVoices < 1 ? 1 : (nVoices > MaxVoices ? MaxVoices : nVoices);
	return CreateVoices();
}

bool CStkCore::SetProgram(unsigned nProgram)
{
	m_nProgram = nProgram % ProgramCount;
	return CreateVoices();
}

void CStkCore::AllSoundOff()
{
	m_bSustain = false;
	CreateVoices();
}

void CStkCore::ShortMessage(uint32_t nMessage)
{
	const uint8_t nStatus = nMessage & 0xF0;
	const uint8_t nData1 = (nMessage >> 8) & 0x7F;
	const uint8_t nData2 = (nMessage >> 16) & 0x7F;

	switch (nStatus)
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
			SetProgram(nData1);
			break;

		case 0xD0:
			SendControl(STKPressure, nData1, true);
			break;

		case 0xE0:
			m_nPitchBend = ((nData2 << 7 | nData1) - 8192) / 8192.0f;
			UpdatePitchBend();
			break;

		default:
			break;
	}
}

void CStkCore::NoteOn(uint8_t nNote, uint8_t nVelocity)
{
	// Same note again: retrigger its voice, otherwise a free voice, otherwise the
	// oldest released one, otherwise the oldest
	TVoice* pVoice = nullptr;
	for (unsigned i = 0; i < m_nVoices && !pVoice; ++i)
		if (m_Voices[i].Note == nNote)
			pVoice = &m_Voices[i];
	for (unsigned i = 0; i < m_nVoices && !pVoice; ++i)
		if (m_Voices[i].Note < 0)
			pVoice = &m_Voices[i];
	for (int nPass = 0; nPass < 2 && !pVoice; ++nPass)
	{
		uint32_t nOldest = UINT32_MAX;
		for (unsigned i = 0; i < m_nVoices; ++i)
			if ((nPass == 1 || !m_Voices[i].Gate) && m_Voices[i].Age < nOldest)
			{
				nOldest = m_Voices[i].Age;
				pVoice = &m_Voices[i];
			}
	}
	if (!pVoice || !pVoice->pInstrument)
		return;

	pVoice->Note = nNote;
	pVoice->Gate = true;
	pVoice->Sustained = false;
	pVoice->SilentBlocks = 0;
	pVoice->Age = m_nAgeCounter++;
	pVoice->BaseFrequency = NoteFrequency(nNote);
	pVoice->Fade = 1.0f;

	if (Programs[m_nProgram].Kind == TKind::Mandolin)
	{
		const int nSustain = m_ControllerValues[3]; // MIDI CC 72 -> STK 11
		pVoice->pInstrument->controlChange(MandolinSustainCC, nSustain >= 0 ? nSustain : MandolinDefaultSustain);
	}
	pVoice->pInstrument->noteOn(PlayFrequency(pVoice->BaseFrequency), nVelocity / 127.0f);
}

void CStkCore::NoteOff(uint8_t nNote)
{
	for (unsigned i = 0; i < m_nVoices; ++i)
	{
		TVoice& Voice = m_Voices[i];
		if (Voice.Note != nNote || !Voice.Gate)
			continue;

		Voice.Gate = false;
		if (m_bSustain)
			Voice.Sustained = true;
		else
			ReleaseVoice(Voice);
	}
}

void CStkCore::ReleaseVoice(TVoice& Voice)
{
	Voice.pInstrument->noteOff(0.5);
	if (Programs[m_nProgram].Kind == TKind::Mandolin)
		Voice.pInstrument->controlChange(MandolinSustainCC, 0);
}

void CStkCore::SendControl(int nSTKNumber, uint8_t nValue, bool bOnlyGated)
{
	for (unsigned i = 0; i < m_nVoices; ++i)
	{
		TVoice& Voice = m_Voices[i];
		if (Voice.pInstrument && (!bOnlyGated || (Voice.Note >= 0 && (Voice.Gate || Voice.Sustained))))
			Voice.pInstrument->controlChange(nSTKNumber, nValue);
	}
}

void CStkCore::ControlChange(uint8_t nController, uint8_t nValue)
{
	for (unsigned nSlot = 0; nSlot < ControllerSlots; ++nSlot)
	{
		if (ControllerMap[nSlot].MIDI != nController)
			continue;

		const int nSTK = nSlot == ControllerSlots - 1 ? Programs[m_nProgram].ExtraCC : ControllerMap[nSlot].STK;
		m_ControllerValues[nSlot] = nValue;
		if (nSTK)
			SendControl(nSTK, nValue, false);
		return;
	}

	switch (nController)
	{
		case 2: // breath controller
			SendControl(STKPressure, nValue, true);
			break;

		case 7:
			m_nVolume = nValue / 127.0f;
			break;

		case 11:
			m_nExpression = nValue / 127.0f;
			break;

		case 64:
			m_bSustain = nValue >= 64;
			if (!m_bSustain)
				for (unsigned i = 0; i < m_nVoices; ++i)
					if (m_Voices[i].Sustained)
					{
						m_Voices[i].Sustained = false;
						ReleaseVoice(m_Voices[i]);
					}
			break;

		case 120: // all sound off
			AllSoundOff();
			break;

		case 121: // reset all controllers
			m_nExpression = 1.0f;
			m_nPitchBend = 0.0f;
			UpdatePitchBend();
			ControlChange(64, 0);
			break;

		case 123: // all notes off
			for (unsigned i = 0; i < m_nVoices; ++i)
				if (m_Voices[i].Gate)
					NoteOff(m_Voices[i].Note);
			ControlChange(64, 0);
			break;

		default:
			break;
	}
}

void CStkCore::UpdatePitchBend()
{
	// Shakers have no pitch (Instrmnt::setFrequency only reports an error)
	if (Programs[m_nProgram].Kind == TKind::Shakers)
		return;

	for (unsigned i = 0; i < m_nVoices; ++i)
		if (m_Voices[i].Note >= 0)
			m_Voices[i].pInstrument->setFrequency(PlayFrequency(m_Voices[i].BaseFrequency));
}

void CStkCore::Render(float* pOutBuffer, size_t nFrames)
{
	EnableFlushToZero();

	const float nVolume = m_nVolume * m_nExpression;
	const float nTargetGain = nVolume * nVolume * Programs[m_nProgram].Gain;
	const float nReleaseTime = Programs[m_nProgram].ReleaseTime;
	const float nFadeFactor = nReleaseTime > 0.0f ? std::pow(ReleaseFadeLevel, 1.0f / (nReleaseTime * m_nSampleRate)) : 1.0f;

	while (nFrames)
	{
		const size_t nCount = nFrames < BlockFrames ? nFrames : BlockFrames;
		float Mix[BlockFrames] = {};

		for (unsigned v = 0; v < m_nVoices; ++v)
		{
			TVoice& Voice = m_Voices[v];
			if (Voice.Note < 0)
				continue;

			float nPeak = 0.0f;
			if (nFadeFactor < 1.0f && !Voice.Gate && !Voice.Sustained)
			{
				// Fade-out after the release
				for (size_t i = 0; i < nCount; ++i)
				{
					Voice.Fade *= nFadeFactor;
					const float nSample = static_cast<float>(Voice.pInstrument->tick()) * Voice.Fade;
					Mix[i] += nSample;
					nPeak = std::fabs(nSample) > nPeak ? std::fabs(nSample) : nPeak;
				}
			}
			else
				for (size_t i = 0; i < nCount; ++i)
				{
					const float nSample = static_cast<float>(Voice.pInstrument->tick());
					Mix[i] += nSample;
					nPeak = std::fabs(nSample) > nPeak ? std::fabs(nSample) : nPeak;
				}

			// A released voice is free once it has been silent for a while
			if (Voice.Gate || Voice.Sustained || nPeak > SilenceLevel)
				Voice.SilentBlocks = 0;
			else if (++Voice.SilentBlocks >= SilentBlocksToFree)
				Voice.Note = -1;
		}

		// Gain ramp per block (CC 7 / CC 11 without zipper noise)
		const float nGainStep = (nTargetGain - m_nGain) / nCount;
		for (size_t i = 0; i < nCount; ++i)
		{
			m_nGain += nGainStep;
			pOutBuffer[i * 2] = pOutBuffer[i * 2 + 1] = Mix[i] * m_nGain;
		}
		m_nGain = nTargetGain;

		pOutBuffer += nCount * 2;
		nFrames -= nCount;
	}
}
