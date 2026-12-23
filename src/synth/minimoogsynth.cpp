//
// minimoogsynth.cpp
//
// mt32-pi - A baremetal MIDI synthesizer for Raspberry Pi
// Copyright (C) 2020-2023 Dale Whinham <daleyo@gmail.com>
//
// ACRSynth: Minimoog instrument of the Pico engine (PicoFaceMD, see
// minimoogsynth.h and docs/README_PICO.md). MIDI podle MD_Midi.cpp a
// MD_Synth_Bridge.cpp (PicoFaceMD).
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

#include <circle/logger.h>

#include <cmath>
#include <cstdio>
#include <new>

#include "config.h"
#include "lcd/ui.h"
#include "synth/minimoogsynth.h"
#include "utility.h"

#include "moog/moog.h"

LOGMODULE("minimoog");

namespace
{
	// Soft knee limiter (as in the other ACRSynth engines)
	constexpr float LimiterKnee = 0.75f;

	inline float SoftLimit(float nSample)
	{
		const float nAbs = std::fabs(nSample);
		if (nAbs <= LimiterKnee)
			return nSample;

		const float nRange = 1.0f - LimiterKnee;
		const float nOut = LimiterKnee + nRange * std::tanh((nAbs - LimiterKnee) / nRange);
		return nSample < 0.0f ? -nOut : nOut;
	}

	constexpr float SilenceThreshold = 1.0f / 32768.0f;
	constexpr unsigned MaxSampleRate = 96000;

	// Výstupní stupeň enginu už měkce omezuje; úroveň srovnaná s ostatními
	// nástroji Pico (tests/pico/pico_minimoog_test.cpp)
	constexpr float OutputGain = 1.0f;
}

CMinimoogSynth::CMinimoogSynth(unsigned nSampleRate)
	: CSynthBase(nSampleRate),
	  m_pMoog(nullptr),
	  m_nStep(1.0f),
	  m_nPhase(1.0f),
	  m_History{},
	  m_BlockL{},
	  m_BlockR{},
	  m_HistoryR{},
	  m_nBlockPos(BlockFrames),
	  m_nGain(1.0f),
	  m_nVolume(1.0f),
	  m_nSilentFrames(0)
{
}

CMinimoogSynth::~CMinimoogSynth()
{
	delete m_pMoog;
}

bool CMinimoogSynth::Initialize()
{
	if (m_nSampleRate > MaxSampleRate)
	{
		LOGERR("Sample rate %d Hz not supported (max. %d Hz)", m_nSampleRate, MaxSampleRate);
		m_pInitError = "Sample rate > 96 kHz";
		return false;
	}

	m_pMoog = new (std::nothrow) Moog();
	if (!m_pMoog)
	{
		m_pInitError = "Out of memory";
		return false;
	}

	// Engine na 44,1 kHz (MD_Synth_Bridge), první preset Fat Bass
	m_pMoog->setSampleRate(static_cast<float>(EngineRate));
	m_pMoog->setProgram(0);
	m_nGain = CConfig::Get()->PicoMinimoogGain;
	m_nStep = static_cast<float>(EngineRate) / static_cast<float>(m_nSampleRate);

	LOGNOTE("Minimoog initialized at %d Hz (engine %d Hz), %u bytes", m_nSampleRate, EngineRate,
	        static_cast<unsigned>(sizeof(Moog)));
	return true;
}

void CMinimoogSynth::GetVariantName(char* pBuffer, size_t nSize) const
{
	if (nSize)
		snprintf(pBuffer, nSize, "Minimoog");
}

size_t CMinimoogSynth::GetPresetCount() const
{
	return MOOG_NPROGRAMS;
}

size_t CMinimoogSynth::GetPresetIndex() const
{
	return m_pMoog ? static_cast<size_t>(m_pMoog->getProgram()) : 0;
}

void CMinimoogSynth::GetPresetName(char* pBuffer, size_t nSize) const
{
	if (!nSize)
		return;
	char Name[sizeof(moogPrograms[0].name)] = "";
	if (m_pMoog)
		m_pMoog->getProgramName(Name);
	snprintf(pBuffer, nSize, "%s", Name);
}

bool CMinimoogSynth::SetPreset(size_t nIndex)
{
	if (!m_pMoog || nIndex >= MOOG_NPROGRAMS)
		return false;

	m_Lock.Acquire();
	m_pMoog->setProgram(static_cast<int32_t>(nIndex));
	m_Lock.Release();
	return true;
}

float CMinimoogSynth::GetParameter(int nParam) const
{
	return m_pMoog ? m_pMoog->getParameter(nParam) : 0.0f;
}

// Omni; CC podle tabulky panelu PicoFaceMD (moog_params.cpp, přes processMidiController),
// 64 sustain, 120 / 123, 121 = reset ovladačů (MD_Midi: pedál, bend, mod kolo);
// program change mod 25; pitch bend v rozsahu parametru Bend (výchozí ±2)
void CMinimoogSynth::HandleMIDIShortMessage(u32 nMessage)
{
	const u8 nStatus = nMessage & 0xFF;

	// System reset
	if (nStatus == 0xFF)
	{
		AllSoundOff();
		return;
	}

	if (nStatus < 0x80 || nStatus >= 0xF0)
		return;

	const u8 nData1 = (nMessage >> 8) & 0x7F;
	const u8 nData2 = (nMessage >> 16) & 0x7F;

	m_Lock.Acquire();
	switch (nStatus & 0xF0)
	{
		case 0x80:
			m_pMoog->noteOff(nData1);
			break;

		case 0x90:
			m_pMoog->noteOn(nData1, nData2);
			break;

		case 0xB0:
			m_pMoog->processMidiController(nData1, nData2);
			break;

		case 0xC0:
			m_pMoog->setProgram(nData1 % MOOG_NPROGRAMS);
			break;

		case 0xE0:
			m_pMoog->setPitchBend(nData1 | (nData2 << 7));
			break;

		default:
			break;
	}
	m_Lock.Release();

	CSynthBase::HandleMIDIShortMessage(nMessage);
}

void CMinimoogSynth::HandleMIDISysExMessage(const u8* pData, size_t nSize)
{
	// PicoFaceMD SysEx nemá (Model D nemá paměť ani MIDI)
}

bool CMinimoogSynth::IsActive()
{
	m_Lock.Acquire();
	const bool bActive = m_nSilentFrames < m_nSampleRate / 2;
	m_Lock.Release();

	return bActive;
}

void CMinimoogSynth::AllSoundOff()
{
	m_Lock.Acquire();
	m_pMoog->resetVoices();
	m_Lock.Release();

	CSynthBase::AllSoundOff();
}

void CMinimoogSynth::SetMasterVolume(u8 nVolume)
{
	m_Lock.Acquire();
	m_nVolume = Utility::Clamp(nVolume, static_cast<u8>(0), static_cast<u8>(100)) / 100.0f;
	m_Lock.Release();
}

// Další vzorek enginu (44,1 kHz) do historie převzorkování
void CMinimoogSynth::PullEngineFrame()
{
	if (m_nBlockPos == BlockFrames)
	{
		m_pMoog->processFloat(m_BlockL, m_BlockR, BlockFrames);
		m_nBlockPos = 0;
	}

	for (unsigned k = 0; k < 3; ++k)
	{
		m_History[k] = m_History[k + 1];
		m_HistoryR[k] = m_HistoryR[k + 1];
	}
	m_History[3] = m_BlockL[m_nBlockPos];
	m_HistoryR[3] = m_BlockR[m_nBlockPos];
	++m_nBlockPos;
}

size_t CMinimoogSynth::Render(float* pOutBuffer, size_t nFrames)
{
	// Hermite (4 body): výstup leží mezi History[1] a History[2] ve fázi m_nPhase
	auto Hermite = [](const float* x, float t) {
		const float c1 = 0.5f * (x[2] - x[0]);
		const float c2 = x[0] - 2.5f * x[1] + 2.0f * x[2] - 0.5f * x[3];
		const float c3 = 0.5f * (x[3] - x[0]) + 1.5f * (x[1] - x[2]);
		return ((c3 * t + c2) * t + c1) * t + x[1];
	};

	m_Lock.Acquire();

	const float nGain = OutputGain * m_nGain * m_nVolume;
	float nPeak = 0.0f;
	for (size_t i = 0; i < nFrames; ++i)
	{
		while (m_nPhase >= 1.0f)
		{
			PullEngineFrame();
			m_nPhase -= 1.0f;
		}

		const float nL = Hermite(m_History, m_nPhase) * nGain;
		const float nR = Hermite(m_HistoryR, m_nPhase) * nGain;
		m_nPhase += m_nStep;

		nPeak = Utility::Max(nPeak, Utility::Max(std::fabs(nL), std::fabs(nR)));
		pOutBuffer[i * 2] = SoftLimit(nL);
		pOutBuffer[i * 2 + 1] = SoftLimit(nR);
	}

	if (nPeak > SilenceThreshold)
		m_nSilentFrames = 0;
	else if (m_nSilentFrames < m_nSampleRate)
		m_nSilentFrames += nFrames;

	m_Lock.Release();
	return nFrames;
}

size_t CMinimoogSynth::Render(s16* pOutBuffer, size_t nFrames)
{
	constexpr size_t ChunkFrames = 128;
	float FloatBuffer[ChunkFrames * 2];

	size_t nWritten = 0;
	while (nWritten < nFrames)
	{
		const size_t nCount = Utility::Min(nFrames - nWritten, ChunkFrames);
		Render(FloatBuffer, nCount);
		for (size_t i = 0; i < nCount * 2; ++i)
			pOutBuffer[nWritten * 2 + i] = static_cast<s16>(FloatBuffer[i] * 32767.0f);
		nWritten += nCount;
	}

	return nFrames;
}

void CMinimoogSynth::ReportStatus() const
{
	if (!m_pUI)
		return;

	char Name[32], Text[40];
	GetPresetName(Name, sizeof(Name));
	snprintf(Text, sizeof(Text), "Minimoog %.16s", Name);
	m_pUI->ShowSystemMessage(Text);
}

void CMinimoogSynth::UpdateLCD(CLCD& LCD, unsigned int nTicks)
{
	const unsigned nColumns = LCD.GetType() == CLCD::TType::Graphical ? 21 : LCD.Width();
	char Text[64], Name[48];

	// Řádek 1 = preset, řádek 2 = cutoff, emphasis a contour (0-10 jako na panelu)
	GetPresetName(Name, sizeof(Name));
	snprintf(Text, sizeof(Text), "%-*.*s", static_cast<int>(nColumns - 2), static_cast<int>(nColumns - 2), Name);
	LCD.Print(Text, 0, 0, true, false);

	if (LCD.Height() < 2)
		return;
	const float nCutoff = (GetParameter(MOOG_CUTOFF) * 2.0f - 1.0f) * 4.0f;
	snprintf(Text, sizeof(Text), "MD F%+.1f E%2d C%2d", static_cast<double>(nCutoff),
	         static_cast<int>(GetParameter(MOOG_EMPHASIS) * 10.0f + 0.5f),
	         static_cast<int>(GetParameter(MOOG_CONTOUR_AMT) * 10.0f + 0.5f));
	LCD.Print(Text, 0, 1, true, false);

	if (LCD.GetType() == CLCD::TType::Graphical)
	{
		float ChannelLevels[16], PeakLevels[16];
		m_MIDIMonitor.GetChannelLevels(nTicks, ChannelLevels, PeakLevels, 0);
		float nLevel = 0.0f, nPeak = 0.0f;
		for (u8 i = 0; i < 16; ++i)
		{
			nLevel = Utility::Max(nLevel, ChannelLevels[i]);
			nPeak = Utility::Max(nPeak, PeakLevels[i]);
		}

		const u8 nHeight = LCD.Height();
		const u8 nWidth = LCD.Width();
		const u8 nX1 = nWidth - 5, nX2 = nWidth - 1;
		const u8 nBarHeight = static_cast<u8>(Utility::Clamp(nLevel, 0.0f, 1.0f) * nHeight);
		if (nBarHeight > 0)
			LCD.DrawFilledRect(nX1, nHeight - nBarHeight, nX2, nHeight - 1);
		const u8 nPeakY = nHeight - 1 - static_cast<u8>(Utility::Clamp(nPeak, 0.0f, 1.0f) * (nHeight - 1));
		LCD.DrawFilledRect(nX1, nPeakY, nX2, nPeakY);
	}
}
