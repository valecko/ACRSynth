//
// minisynthsynth.cpp
//
// mt32-pi - A baremetal MIDI synthesizer for Raspberry Pi
// Copyright (C) 2020-2023 Dale Whinham <daleyo@gmail.com>
//
// ACRSynth: polyphonic virtual analog engine based on MiniSynth Pi by Rene Stange
// (https://github.com/rsta2/minisynth).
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

#include "config.h"
#include "lcd/ui.h"
#include "synth/minisynth/minisynthcore.h"
#include "synth/minisynthsynth.h"
#include "utility.h"

LOGMODULE("minisynth");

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

	const char* const PatchDirectory = "SD:minisynth";
}

CMiniSynthSynth::CMiniSynthSynth(unsigned nSampleRate)
	: CSynthBase(nSampleRate),
	  m_pCore(nullptr),
	  m_nGain(0.5f),
	  m_nVolume(1.0f),
	  m_nSilentFrames(0)
{
}

CMiniSynthSynth::~CMiniSynthSynth()
{
	delete m_pCore;
}

bool CMiniSynthSynth::Initialize()
{
	const CConfig* const pConfig = CConfig::Get();

	// The MiniSynth modules have the sample rate compiled in
	if (m_nSampleRate != CMiniSynthCore::SampleRate)
	{
		LOGWARN("MiniSynth needs a sample rate of %d Hz (configured: %d Hz)", CMiniSynthCore::SampleRate, m_nSampleRate);
		return false;
	}

	m_nGain = pConfig->MiniSynthGain;

	m_pCore = new CMiniSynthCore;
	if (!m_pCore)
		return false;

	const unsigned nVoices = Utility::Clamp(pConfig->MiniSynthPolyphony, 1, static_cast<int>(CMiniSynthCore::MaxVoices));
	unsigned nPatchesFound = 0;
	if (!m_pCore->Initialize(nVoices, PatchDirectory, &nPatchesFound))
	{
		LOGERR("Out of memory");
		return false;
	}

	LOGNOTE("MiniSynth initialized: %d voices, %d patch files in '%s'", nVoices, nPatchesFound, PatchDirectory);
	return true;
}

void CMiniSynthSynth::NextPatch()
{
	m_Lock.Acquire();
	m_pCore->ProgramChange((m_pCore->GetPatchNumber() + 1) % CMiniSynthCore::Patches);
	m_Lock.Release();
	ReportStatus();
}

void CMiniSynthSynth::HandleMIDIShortMessage(u32 nMessage)
{
	const u8 nStatus = nMessage & 0xFF;
	const u8 nData1 = (nMessage >> 8) & 0x7F;
	const u8 nData2 = (nMessage >> 16) & 0x7F;

	// System reset
	if (nStatus == 0xFF)
	{
		AllSoundOff();
		return;
	}

	if (nStatus < 0x80 || nStatus >= 0xF0)
		return;

	// Channel filter (0 = omni)
	const int nChannel = CConfig::Get()->MiniSynthChannel;
	if (nChannel >= 1 && nChannel <= 16 && (nStatus & 0x0F) != nChannel - 1)
		return;

	bool bReportStatus = false;

	m_Lock.Acquire();
	switch (nStatus & 0xF0)
	{
		case 0x80:
			m_pCore->NoteOff(nData1);
			break;

		case 0x90:
			m_pCore->NoteOn(nData1, nData2);
			break;

		case 0xB0:
			m_pCore->ControlChange(nData1, nData2);
			break;

		case 0xC0:
			m_pCore->ProgramChange(nData1);
			bReportStatus = true;
			break;

		default:
			break;
	}
	m_Lock.Release();

	if (bReportStatus)
		ReportStatus();

	CSynthBase::HandleMIDIShortMessage(nMessage);
}

void CMiniSynthSynth::HandleMIDISysExMessage(const u8* pData, size_t nSize)
{
	// MiniSynth does not use SysEx
}

bool CMiniSynthSynth::IsActive()
{
	m_Lock.Acquire();
	const bool bActive = m_pCore->GetActiveVoices() > 0 || m_nSilentFrames < m_nSampleRate;
	m_Lock.Release();

	return bActive;
}

void CMiniSynthSynth::AllSoundOff()
{
	m_Lock.Acquire();
	m_pCore->AllNotesOff();
	m_Lock.Release();

	CSynthBase::AllSoundOff();
}

void CMiniSynthSynth::SetMasterVolume(u8 nVolume)
{
	m_Lock.Acquire();
	m_nVolume = Utility::Clamp(nVolume, static_cast<u8>(0), static_cast<u8>(100)) / 100.0f;
	m_Lock.Release();
}

size_t CMiniSynthSynth::Render(float* pOutBuffer, size_t nFrames)
{
	m_Lock.Acquire();

	m_pCore->Render(pOutBuffer, nFrames);

	const float nGain = m_nGain * m_nVolume;
	float nPeak = 0.0f;
	for (size_t i = 0; i < nFrames * 2; ++i)
	{
		const float nSample = pOutBuffer[i] * nGain;
		nPeak = Utility::Max(nPeak, std::fabs(nSample));
		pOutBuffer[i] = SoftLimit(nSample);
	}

	// Reverb tails count as sound; ~1 s of silence before reporting inactive
	if (nPeak > SilenceThreshold)
		m_nSilentFrames = 0;
	else if (m_nSilentFrames < m_nSampleRate)
		m_nSilentFrames += nFrames;

	m_Lock.Release();
	return nFrames;
}

size_t CMiniSynthSynth::Render(s16* pOutBuffer, size_t nFrames)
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

void CMiniSynthSynth::ReportStatus() const
{
	if (!m_pUI)
		return;

	char Text[24];
	snprintf(Text, sizeof(Text), "P%02d %.16s", m_pCore->GetPatchNumber(), m_pCore->GetPatchName());
	m_pUI->ShowSystemMessage(Text);
}

void CMiniSynthSynth::UpdateLCD(CLCD& LCD, unsigned int nTicks)
{
	// Patch number and name, active voices, and a level meter at the right edge
	float ChannelLevels[16], PeakLevels[16];
	m_MIDIMonitor.GetChannelLevels(nTicks, ChannelLevels, PeakLevels, 0);

	float nLevel = 0.0f, nPeak = 0.0f;
	for (u8 i = 0; i < 16; ++i)
	{
		nLevel = Utility::Max(nLevel, ChannelLevels[i]);
		nPeak = Utility::Max(nPeak, PeakLevels[i]);
	}

	char Text[24];
	if (LCD.GetType() == CLCD::TType::Graphical)
	{
		snprintf(Text, sizeof(Text), "P%02d %.15s", m_pCore->GetPatchNumber(), m_pCore->GetPatchName());
		LCD.Print(Text, 0, 0, true, false);
		snprintf(Text, sizeof(Text), "MiniSynth %2d voices", m_pCore->GetActiveVoices());
		LCD.Print(Text, 0, 1, true, false);

		const u8 nHeight = LCD.Height();
		const u8 nWidth = LCD.Width();
		const u8 nX1 = nWidth - 5, nX2 = nWidth - 1;
		const u8 nBarHeight = static_cast<u8>(Utility::Clamp(nLevel, 0.0f, 1.0f) * nHeight);
		if (nBarHeight > 0)
			LCD.DrawFilledRect(nX1, nHeight - nBarHeight, nX2, nHeight - 1);
		const u8 nPeakY = nHeight - 1 - static_cast<u8>(Utility::Clamp(nPeak, 0.0f, 1.0f) * (nHeight - 1));
		LCD.DrawFilledRect(nX1, nPeakY, nX2, nPeakY);
	}
	else
	{
		snprintf(Text, sizeof(Text), "P%02d %-12.12s", m_pCore->GetPatchNumber(), m_pCore->GetPatchName());
		LCD.Print(Text, 0, LCD.Height() - 1, true, false);
	}
}

namespace
{
	// ACRSynth: krátký název pro OLED – jen tisknutelné ASCII, bez mezer na začátku a konci,
	// nejvýše nMaxLength znaků (a vždy ukončený nulou)
	void CopyDisplayName(char* pBuffer, size_t nSize, const char* pName, size_t nMaxLength = 20)
	{
		if (nSize == 0)
			return;

		size_t nLength = 0;
		if (pName)
		{
			while (*pName == ' ')
				++pName;
			for (size_t i = 0; pName[i] && i < nMaxLength && nLength + 1 < nSize; ++i)
			{
				const char c = pName[i];
				pBuffer[nLength++] = (c >= 0x20 && c < 0x7F) ? c : ' ';
			}
		}
		while (nLength > 0 && pBuffer[nLength - 1] == ' ')
			--nLength;
		pBuffer[nLength] = '\0';
	}
}

// ACRSynth: preset = patch MiniSynth (0-47), bez variant
size_t CMiniSynthSynth::GetPresetCount() const
{
	if (!m_pCore)
		return 0;
	return CMiniSynthCore::Patches;
}

size_t CMiniSynthSynth::GetPresetIndex() const
{
	return m_pCore ? m_pCore->GetPatchNumber() : 0;
}

void CMiniSynthSynth::GetPresetName(char* pBuffer, size_t nSize) const
{
	CopyDisplayName(pBuffer, nSize, m_pCore ? m_pCore->GetPatchName() : "");
}

bool CMiniSynthSynth::SetPreset(size_t nIndex)
{
	if (nIndex >= GetPresetCount())
		return false;

	m_Lock.Acquire();
	m_pCore->ProgramChange(static_cast<uint8_t>(nIndex));
	m_Lock.Release();
	return true;
}
