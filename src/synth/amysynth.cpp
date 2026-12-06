//
// amysynth.cpp
//
// mt32-pi - A baremetal MIDI synthesizer for Raspberry Pi
// Copyright (C) 2020-2023 Dale Whinham <daleyo@gmail.com>
//
// ACRSynth: multitimbral engine based on AMY by Brian Whitman and Dan Ellis
// (https://github.com/shorepine/amy).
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
#include "synth/amy/amycore.h"
#include "synth/amysynth.h"
#include "utility.h"

LOGMODULE("amy");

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

CAmySynth::CAmySynth(unsigned nSampleRate)
	: CSynthBase(nSampleRate),
	  m_pCore(nullptr),
	  m_nGain(1.0f),
	  m_nVolume(1.0f),
	  m_nSilentFrames(0)
{
}

CAmySynth::~CAmySynth()
{
	delete m_pCore;
}

bool CAmySynth::Initialize()
{
	const CConfig* const pConfig = CConfig::Get();

	m_nGain = pConfig->AmyGain;

	m_pCore = new CAmyCore(m_nSampleRate);
	if (!m_pCore)
		return false;

	const unsigned nJunoVoices = Utility::Clamp(pConfig->AmyJunoVoices, 1, 16);
	const unsigned nDX7Voices = Utility::Clamp(pConfig->AmyDX7Voices, 1, 16);
	if (!m_pCore->Initialize(nJunoVoices, nDX7Voices))
	{
		LOGERR("AMY start failed");
		return false;
	}

	LOGNOTE("AMY initialized: Juno-6 %d voices (ch 1), DX7 %d voices (ch 2), drums (ch 10)", nJunoVoices, nDX7Voices);
	return true;
}

void CAmySynth::HandleMIDIShortMessage(u32 nMessage)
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

	m_Lock.Acquire();
	m_pCore->ShortMessage(nMessage);
	m_Lock.Release();

	if ((nStatus & 0xF0) == 0xC0)
		ReportStatus();

	CSynthBase::HandleMIDIShortMessage(nMessage);
}

void CAmySynth::HandleMIDISysExMessage(const u8* pData, size_t nSize)
{
	// AMY understands its own wire protocol over SysEx
	m_Lock.Acquire();
	m_pCore->SysEx(pData, nSize);
	m_Lock.Release();
}

bool CAmySynth::IsActive()
{
	// AMY keeps no simple "voices busy" count; activity follows the output level
	return m_nSilentFrames < m_nSampleRate;
}

void CAmySynth::AllSoundOff()
{
	m_Lock.Acquire();
	m_pCore->AllNotesOff();
	m_Lock.Release();

	CSynthBase::AllSoundOff();
}

void CAmySynth::SetMasterVolume(u8 nVolume)
{
	m_Lock.Acquire();
	m_nVolume = Utility::Clamp(nVolume, static_cast<u8>(0), static_cast<u8>(100)) / 100.0f;
	m_Lock.Release();
}

size_t CAmySynth::Render(float* pOutBuffer, size_t nFrames)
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

size_t CAmySynth::Render(s16* pOutBuffer, size_t nFrames)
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

void CAmySynth::ReportStatus() const
{
	if (!m_pUI)
		return;

	char Text[24];
	snprintf(Text, sizeof(Text), "AMY Juno %d DX7 %d", m_pCore->GetProgram(0) + 1, m_pCore->GetProgram(1) + 1);
	m_pUI->ShowSystemMessage(Text);
}

void CAmySynth::UpdateLCD(CLCD& LCD, unsigned int nTicks)
{
	// 16 MIDI channel level bars, as in SoundFont mode (channel 10 is percussion)
	const u8 nBarHeight = LCD.Height();
	float ChannelLevels[16], PeakLevels[16];
	m_MIDIMonitor.GetChannelLevels(nTicks, ChannelLevels, PeakLevels, 1 << 9);
	CUserInterface::DrawChannelLevels(LCD, nBarHeight, ChannelLevels, PeakLevels, 16, true);
}
