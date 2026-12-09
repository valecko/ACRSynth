//
// thereminsynth.cpp
//
// mt32-pi - A baremetal MIDI synthesizer for Raspberry Pi
// Copyright (C) 2020-2023 Dale Whinham <daleyo@gmail.com>
//
// ACRSynth: monophonic theremin engine (own DSP, src/synth/theremin), GPLv3+.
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
#include "synth/theremin/theremincore.h"
#include "synth/thereminsynth.h"
#include "utility.h"

LOGMODULE("theremin");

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

	const char* const NoteNames[12] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
}

CThereminSynth::CThereminSynth(unsigned nSampleRate)
	: CSynthBase(nSampleRate),
	  m_pCore(nullptr),
	  m_nGain(1.0f),
	  m_nVolume(1.0f),
	  m_nSilentFrames(0)
{
}

CThereminSynth::~CThereminSynth()
{
	delete m_pCore;
}

bool CThereminSynth::Initialize()
{
	const CConfig* const pConfig = CConfig::Get();

	m_nGain = pConfig->ThereminGain;

	m_pCore = new (std::nothrow) CThereminCore(m_nSampleRate);
	if (!m_pCore || !m_pCore->IsValid())
	{
		m_pInitError = "Out of memory";
		return false;
	}

	m_pCore->SetPitchBendRange(Utility::Clamp(pConfig->ThereminPitchBendRange, 0, 48));
	// mt32-pi.cfg counts programs from 1, like the LCD
	m_pCore->SetProgram(Utility::Clamp(pConfig->ThereminProgram, 1, static_cast<int>(CThereminCore::Programs)) - 1);

	LOGNOTE("Theremin initialized at %d Hz: program %d (%s), model %s", m_nSampleRate, m_pCore->GetProgram() + 1,
	        CThereminCore::GetProgramName(m_pCore->GetProgram()), CThereminCore::GetModelName(m_pCore->GetModel()));
	return true;
}

// Varianta = model; jen čtení stavu jádra (bez zámku)
size_t CThereminSynth::GetVariantCount() const
{
	return m_pCore ? CThereminCore::Models : 0;
}

size_t CThereminSynth::GetVariantIndex() const
{
	return m_pCore ? m_pCore->GetModel() : 0;
}

void CThereminSynth::GetVariantName(char* pBuffer, size_t nSize) const
{
	if (nSize)
		snprintf(pBuffer, nSize, "%s", m_pCore ? CThereminCore::GetModelName(m_pCore->GetModel()) : "");
}

bool CThereminSynth::SetVariant(size_t nIndex)
{
	if (!m_pCore || nIndex >= CThereminCore::Models)
		return false;

	m_Lock.Acquire();
	m_pCore->SetModel(static_cast<unsigned>(nIndex));
	m_Lock.Release();
	return true;
}

// Preset = program (i po program change)
size_t CThereminSynth::GetPresetCount() const
{
	return m_pCore ? CThereminCore::Programs : 0;
}

size_t CThereminSynth::GetPresetIndex() const
{
	return m_pCore ? m_pCore->GetProgram() : 0;
}

void CThereminSynth::GetPresetName(char* pBuffer, size_t nSize) const
{
	if (nSize)
		snprintf(pBuffer, nSize, "%s", m_pCore ? CThereminCore::GetProgramName(m_pCore->GetProgram()) : "");
}

bool CThereminSynth::SetPreset(size_t nIndex)
{
	if (!m_pCore || nIndex >= CThereminCore::Programs)
		return false;

	m_Lock.Acquire();
	m_pCore->SetProgram(static_cast<unsigned>(nIndex));
	m_Lock.Release();
	return true;
}

void CThereminSynth::HandleMIDIShortMessage(u32 nMessage)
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
	const int nChannel = CConfig::Get()->ThereminChannel;
	if (nChannel >= 1 && nChannel <= 16 && (nStatus & 0x0F) != nChannel - 1)
		return;

	m_Lock.Acquire();
	m_pCore->ShortMessage(nMessage);
	m_Lock.Release();

	if ((nStatus & 0xF0) == 0xC0)
		ReportStatus();

	CSynthBase::HandleMIDIShortMessage(nMessage);
}

void CThereminSynth::HandleMIDISysExMessage(const u8* pData, size_t nSize)
{
	// No SysEx
}

bool CThereminSynth::IsActive()
{
	m_Lock.Acquire();
	const bool bActive = m_pCore->IsSounding() || m_nSilentFrames < m_nSampleRate / 2;
	m_Lock.Release();

	return bActive;
}

void CThereminSynth::AllSoundOff()
{
	m_Lock.Acquire();
	m_pCore->ShortMessage(0xB0 | (120 << 8));
	m_Lock.Release();

	CSynthBase::AllSoundOff();
}

void CThereminSynth::SetMasterVolume(u8 nVolume)
{
	m_Lock.Acquire();
	m_nVolume = Utility::Clamp(nVolume, static_cast<u8>(0), static_cast<u8>(100)) / 100.0f;
	m_Lock.Release();
}

size_t CThereminSynth::Render(float* pOutBuffer, size_t nFrames)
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

size_t CThereminSynth::Render(s16* pOutBuffer, size_t nFrames)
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

void CThereminSynth::ReportStatus() const
{
	if (!m_pUI)
		return;

	char Text[24];
	snprintf(Text, sizeof(Text), "Theremin %d %.10s", m_pCore->GetProgram() + 1, CThereminCore::GetProgramName(m_pCore->GetProgram()));
	m_pUI->ShowSystemMessage(Text);
}

void CThereminSynth::UpdateLCD(CLCD& LCD, unsigned int nTicks)
{
	// Řádek 1 = program, řádek 2 = model a aktuální výška (nota a centy), vpravo úroveň
	float ChannelLevels[16], PeakLevels[16];
	m_MIDIMonitor.GetChannelLevels(nTicks, ChannelLevels, PeakLevels, 0);

	float nLevel = 0.0f, nPeak = 0.0f;
	for (u8 i = 0; i < 16; ++i)
	{
		nLevel = Utility::Max(nLevel, ChannelLevels[i]);
		nPeak = Utility::Max(nPeak, PeakLevels[i]);
	}

	char Text[32], Pitch[12] = "";
	const unsigned nProgram = m_pCore->GetProgram();
	if (m_pCore->IsSounding())
	{
		const float nPitch = m_pCore->GetPitch();
		const int nNote = static_cast<int>(std::floor(nPitch + 0.5f));
		const int nCents = static_cast<int>(std::floor((nPitch - nNote) * 100.0f + 0.5f));
		if (nNote >= 0 && nNote < 128)
			snprintf(Pitch, sizeof(Pitch), "%s%d%+d", NoteNames[nNote % 12], nNote / 12 - 1, nCents);
	}

	if (LCD.GetType() == CLCD::TType::Graphical)
	{
		snprintf(Text, sizeof(Text), "%d %.16s", nProgram + 1, CThereminCore::GetProgramName(nProgram));
		LCD.Print(Text, 0, 0, true, false);
		snprintf(Text, sizeof(Text), "%-10s %-8s", CThereminCore::GetModelName(m_pCore->GetModel()), Pitch);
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
		snprintf(Text, sizeof(Text), "%d %-14.14s", nProgram + 1, CThereminCore::GetProgramName(nProgram));
		LCD.Print(Text, 0, LCD.Height() - 1, true, false);
	}
}
