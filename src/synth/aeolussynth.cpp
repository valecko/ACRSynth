//
// aeolussynth.cpp
//
// mt32-pi - A baremetal MIDI synthesizer for Raspberry Pi
// Copyright (C) 2020-2023 Dale Whinham <daleyo@gmail.com>
//
// ACRSynth: synthesised pipe organ after Aeolus by Fons Adriaensen (GPLv3+),
// stop data from the Aeolus "stops" (GPLv2+).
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
#include <circle/timer.h>

#include <cmath>
#include <cstdio>

#include "config.h"
#include "lcd/ui.h"
#include "synth/aeolus/aeoluscore.h"
#include "synth/aeolussynth.h"
#include "utility.h"

LOGMODULE("aeolus");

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

CAeolusSynth::CAeolusSynth(unsigned nSampleRate)
	: CSynthBase(nSampleRate),
	  m_pCore(nullptr),
	  m_nGain(1.0f),
	  m_nVolume(1.0f),
	  m_nSilentFrames(0)
{
}

CAeolusSynth::~CAeolusSynth()
{
	delete m_pCore;
}

bool CAeolusSynth::Initialize()
{
	const CConfig* const pConfig = CConfig::Get();

	m_nGain = pConfig->AeolusGain;

	m_pCore = new CAeolusCore(m_nSampleRate);
	if (!m_pCore)
		return false;

	// Pipe waves of all stops are generated here (no files, no cache)
	const unsigned nTemperament = Utility::Clamp(pConfig->AeolusTemperament, 0, static_cast<int>(CAeolusCore::Temperaments) - 1);
	const unsigned nStart = CTimer::GetClockTicks();
	if (!m_pCore->Initialize(nTemperament))
	{
		LOGERR("Stop data invalid");
		return false;
	}
	const unsigned nMillis = (CTimer::GetClockTicks() - nStart) / 1000;

	// mt32-pi.cfg counts registrations from 1, like the LCD
	m_pCore->SetRegistration(Utility::Clamp(pConfig->AeolusProgram, 1, static_cast<int>(CAeolusCore::Registrations)) - 1);

	LOGNOTE("Aeolus initialized at %d Hz: %d stops, %s, pipe waves in %d ms, registration %d (%s)", m_nSampleRate,
	        CAeolusCore::Stops, CAeolusCore::GetTemperamentName(nTemperament), nMillis, m_pCore->GetRegistration() + 1,
	        CAeolusCore::GetRegistrationName(m_pCore->GetRegistration()));
	return true;
}

void CAeolusSynth::NextRegistration()
{
	m_Lock.Acquire();
	m_pCore->SetRegistration(m_pCore->GetRegistration() + 1);
	m_Lock.Release();
	ReportStatus();
}

// Preset = registrace; jen čtení stavu jádra (bez zámku), aktuální i po program change
size_t CAeolusSynth::GetPresetCount() const
{
	return CAeolusCore::Registrations;
}

size_t CAeolusSynth::GetPresetIndex() const
{
	return m_pCore ? m_pCore->GetRegistration() : 0;
}

void CAeolusSynth::GetPresetName(char* pBuffer, size_t nSize) const
{
	snprintf(pBuffer, nSize, "%s", CAeolusCore::GetRegistrationName(GetPresetIndex()));
}

// Stejný zámek jako NextRegistration(), ale bez zprávy na LCD
bool CAeolusSynth::SetPreset(size_t nIndex)
{
	if (!m_pCore || nIndex >= GetPresetCount())
		return false;

	m_Lock.Acquire();
	m_pCore->SetRegistration(static_cast<unsigned>(nIndex));
	m_Lock.Release();
	return true;
}

void CAeolusSynth::HandleMIDIShortMessage(u32 nMessage)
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

	// Channel routing: pedal channel, manual channel (0 = omni), optional pedal
	// split on the manual channel (notes below the split play the pedal)
	const CConfig* const pConfig = CConfig::Get();
	const int nChannel = (nStatus & 0x0F) + 1;
	CAeolusCore::TKeyboard Keyboard = CAeolusCore::TKeyboard::Manual;
	if (pConfig->AeolusPedalChannel >= 1 && pConfig->AeolusPedalChannel <= 16 && nChannel == pConfig->AeolusPedalChannel)
		Keyboard = CAeolusCore::TKeyboard::Pedal;
	else if (pConfig->AeolusChannel >= 1 && pConfig->AeolusChannel <= 16 && nChannel != pConfig->AeolusChannel)
		return;
	else
	{
		const u8 nType = nStatus & 0xF0;
		const int nNote = (nMessage >> 8) & 0x7F;
		if ((nType == 0x80 || nType == 0x90) && nNote < pConfig->AeolusSplitPedals)
			Keyboard = CAeolusCore::TKeyboard::Pedal;
	}

	m_Lock.Acquire();
	m_pCore->ShortMessage(nMessage, Keyboard);
	m_Lock.Release();

	if ((nStatus & 0xF0) == 0xC0)
		ReportStatus();

	CSynthBase::HandleMIDIShortMessage(nMessage);
}

void CAeolusSynth::HandleMIDISysExMessage(const u8* pData, size_t nSize)
{
	// No SysEx
}

bool CAeolusSynth::IsActive()
{
	m_Lock.Acquire();
	const bool bActive = m_pCore->IsSounding() || m_nSilentFrames < m_nSampleRate / 2;
	m_Lock.Release();

	return bActive;
}

void CAeolusSynth::AllSoundOff()
{
	m_Lock.Acquire();
	m_pCore->AllNotesOff();
	m_Lock.Release();

	CSynthBase::AllSoundOff();
}

void CAeolusSynth::SetMasterVolume(u8 nVolume)
{
	m_Lock.Acquire();
	m_nVolume = Utility::Clamp(nVolume, static_cast<u8>(0), static_cast<u8>(100)) / 100.0f;
	m_Lock.Release();
}

size_t CAeolusSynth::Render(float* pOutBuffer, size_t nFrames)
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

size_t CAeolusSynth::Render(s16* pOutBuffer, size_t nFrames)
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

void CAeolusSynth::ReportStatus() const
{
	if (!m_pUI)
		return;

	char Text[24];
	snprintf(Text, sizeof(Text), "Organ %d %.13s", m_pCore->GetRegistration() + 1,
	         CAeolusCore::GetRegistrationName(m_pCore->GetRegistration()));
	m_pUI->ShowSystemMessage(Text);
}

void CAeolusSynth::UpdateLCD(CLCD& LCD, unsigned int nTicks)
{
	// Registration number and name, active stops and pipes, and a level meter
	// at the right edge
	float ChannelLevels[16], PeakLevels[16];
	m_MIDIMonitor.GetChannelLevels(nTicks, ChannelLevels, PeakLevels, 0);

	float nLevel = 0.0f, nPeak = 0.0f;
	for (u8 i = 0; i < 16; ++i)
	{
		nLevel = Utility::Max(nLevel, ChannelLevels[i]);
		nPeak = Utility::Max(nPeak, PeakLevels[i]);
	}

	char Text[24];
	const unsigned nRegistration = m_pCore->GetRegistration();
	if (LCD.GetType() == CLCD::TType::Graphical)
	{
		snprintf(Text, sizeof(Text), "%d %.16s", nRegistration + 1, CAeolusCore::GetRegistrationName(nRegistration));
		LCD.Print(Text, 0, 0, true, false);
		snprintf(Text, sizeof(Text), "%u stops %u pipes%s", m_pCore->GetActiveStops(), m_pCore->GetActivePipes(),
		         m_pCore->GetTremulant() ? " T" : "");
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
		snprintf(Text, sizeof(Text), "%d %-14.14s", nRegistration + 1, CAeolusCore::GetRegistrationName(nRegistration));
		LCD.Print(Text, 0, LCD.Height() - 1, true, false);
	}
}
