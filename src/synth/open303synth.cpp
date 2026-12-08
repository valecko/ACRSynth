//
// open303synth.cpp
//
// mt32-pi - A baremetal MIDI synthesizer for Raspberry Pi
// Copyright (C) 2020-2023 Dale Whinham <daleyo@gmail.com>
//
// ACRSynth: TB-303 style bass line engine based on Open303 by Robin Schmidt
// (https://github.com/RobinSchmidt/Open303).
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
#include "synth/open303/open303core.h"
#include "synth/open303synth.h"
#include "utility.h"

LOGMODULE("open303");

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
}

COpen303Synth::COpen303Synth(unsigned nSampleRate)
	: CSynthBase(nSampleRate),
	  m_pCore(nullptr),
	  m_nGain(1.0f),
	  m_nVolume(1.0f),
	  m_nSilentFrames(0)
{
}

COpen303Synth::~COpen303Synth()
{
	delete m_pCore;
}

bool COpen303Synth::Initialize()
{
	const CConfig* const pConfig = CConfig::Get();

	m_nGain = pConfig->Open303Gain;

	m_pCore = new COpen303Core(m_nSampleRate);
	if (!m_pCore)
		return false;

	m_pCore->SetPitchBendRange(Utility::Clamp(pConfig->Open303PitchBendRange, 0, 24));

	LOGNOTE("Open303 initialized at %d Hz, %d presets", m_nSampleRate, COpen303Core::PresetCount);
	return true;
}

void COpen303Synth::NextPreset()
{
	m_Lock.Acquire();
	m_pCore->SelectPreset(m_pCore->GetPreset() + 1);
	m_Lock.Release();
	ReportStatus();
}

void COpen303Synth::HandleMIDIShortMessage(u32 nMessage)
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

	// Channel filter (0 = omni)
	const int nChannel = CConfig::Get()->Open303Channel;
	if (nChannel >= 1 && nChannel <= 16 && (nStatus & 0x0F) != nChannel - 1)
		return;

	m_Lock.Acquire();
	m_pCore->ShortMessage(nMessage);
	m_Lock.Release();

	if ((nStatus & 0xF0) == 0xC0)
		ReportStatus();

	CSynthBase::HandleMIDIShortMessage(nMessage);
}

void COpen303Synth::HandleMIDISysExMessage(const u8* pData, size_t nSize)
{
	// Open303 does not use SysEx
}

bool COpen303Synth::IsActive()
{
	m_Lock.Acquire();
	const bool bActive = m_pCore->IsPlaying() || m_nSilentFrames < m_nSampleRate / 2;
	m_Lock.Release();

	return bActive;
}

void COpen303Synth::AllSoundOff()
{
	m_Lock.Acquire();
	m_pCore->AllNotesOff();
	m_Lock.Release();

	CSynthBase::AllSoundOff();
}

void COpen303Synth::SetMasterVolume(u8 nVolume)
{
	m_Lock.Acquire();
	m_nVolume = Utility::Clamp(nVolume, static_cast<u8>(0), static_cast<u8>(100)) / 100.0f;
	m_Lock.Release();
}

size_t COpen303Synth::Render(float* pOutBuffer, size_t nFrames)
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

	if (nPeak > SilenceThreshold)
		m_nSilentFrames = 0;
	else if (m_nSilentFrames < m_nSampleRate)
		m_nSilentFrames += nFrames;

	m_Lock.Release();
	return nFrames;
}

size_t COpen303Synth::Render(s16* pOutBuffer, size_t nFrames)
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

void COpen303Synth::ReportStatus() const
{
	if (!m_pUI)
		return;

	char Text[24];
	snprintf(Text, sizeof(Text), "303 %d %.14s", m_pCore->GetPreset() + 1, m_pCore->GetPresetName());
	m_pUI->ShowSystemMessage(Text);
}

void COpen303Synth::UpdateLCD(CLCD& LCD, unsigned int nTicks)
{
	// Preset, cutoff and resonance, and a level meter at the right edge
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
		snprintf(Text, sizeof(Text), "303 %d %.14s", m_pCore->GetPreset() + 1, m_pCore->GetPresetName());
		LCD.Print(Text, 0, 0, true, false);
		snprintf(Text, sizeof(Text), "Cut %4d  Res %3d%%", static_cast<int>(m_pCore->GetCutoff()), static_cast<int>(m_pCore->GetResonance()));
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
		snprintf(Text, sizeof(Text), "303 C%4d R%3d", static_cast<int>(m_pCore->GetCutoff()), static_cast<int>(m_pCore->GetResonance()));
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

// ACRSynth: preset = vestavěný preset Open303, bez variant
size_t COpen303Synth::GetPresetCount() const
{
	return m_pCore ? COpen303Core::PresetCount : 0;
}

size_t COpen303Synth::GetPresetIndex() const
{
	return m_pCore ? m_pCore->GetPreset() : 0;
}

void COpen303Synth::GetPresetName(char* pBuffer, size_t nSize) const
{
	CopyDisplayName(pBuffer, nSize, m_pCore ? m_pCore->GetPresetName() : "");
}

bool COpen303Synth::SetPreset(size_t nIndex)
{
	if (nIndex >= GetPresetCount())
		return false;

	m_Lock.Acquire();
	m_pCore->SelectPreset(static_cast<unsigned>(nIndex));
	m_Lock.Release();
	return true;
}
