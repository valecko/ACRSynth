//
// demoscenesynth.cpp
//
// mt32-pi - A baremetal MIDI synthesizer for Raspberry Pi
// Copyright (C) 2020-2023 Dale Whinham <daleyo@gmail.com>
//
// ACRSynth: Demoscene engine (WaveSabre Falcon / Slaughter, Tunefish 4), see
// demoscenesynth.h and src/synth/demoscene/.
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
#include <cstring>
#include <new>

#include "config.h"
#include "lcd/ui.h"
#include "synth/demoscene/demoscenecore.h"
#include "synth/demoscenesynth.h"
#include "utility.h"

LOGMODULE("demoscene");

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
	constexpr unsigned LoadReportSeconds = 10;
	constexpr unsigned MaxVoices = 64;
}

CDemosceneSynth::CDemosceneSynth(unsigned nSampleRate)
	: CSynthBase(nSampleRate),
	  m_pCore(nullptr),
	  m_nGain(1.0f),
	  m_nVolume(1.0f),
	  m_nSilentFrames(0),
	  m_nLoadMicros(0),
	  m_nLoadFrames(0),
	  m_nMaxLoadPercent(0),
	  m_bLoadReport(false),
	  m_nReportLoad(0),
	  m_nReportMaxLoad(0)
{
}

CDemosceneSynth::~CDemosceneSynth()
{
	delete m_pCore;
}

bool CDemosceneSynth::Initialize()
{
	const CConfig* const pConfig = CConfig::Get();

	m_nGain = pConfig->DemosceneGain;
	m_pCore = new (std::nothrow) CDemosceneCore(m_nSampleRate);
	if (!m_pCore)
	{
		m_pInitError = "Out of memory";
		LOGERR("Out of memory");
		return false;
	}
	m_pCore->SetChannel(static_cast<unsigned>(Utility::Clamp(pConfig->DemosceneChannel, 0, 16)));
	m_pCore->SetVoiceLimit(static_cast<unsigned>(Utility::Clamp(pConfig->DemosceneVoices, 0, static_cast<int>(MaxVoices))));

	const unsigned nVariant = static_cast<unsigned>(Utility::Clamp(pConfig->DemosceneSynth, 1, static_cast<int>(CDemosceneCore::VariantCount)) - 1);
	const unsigned nPreset = static_cast<unsigned>(Utility::Clamp(pConfig->DemoscenePreset, 1, static_cast<int>(CDemosceneCore::GetPresetCount(nVariant))) - 1);
	if (!Select(nVariant, nPreset))
	{
		m_pInitError = "Out of memory";
		LOGERR("Out of memory");
		return false;
	}

	LOGNOTE("%u Falcon, %u Slaughter, %u Tunefish 4 presets", CDemosceneCore::GetPresetCount(CDemosceneCore::Falcon),
	        CDemosceneCore::GetPresetCount(CDemosceneCore::Slaughter), CDemosceneCore::GetPresetCount(CDemosceneCore::Tunefish));
	return true;
}

bool CDemosceneSynth::Select(unsigned nVariant, unsigned nPreset)
{
	// Nový stroj se staví mimo zámek audia (alokace), vymění se pod zámkem a starý
	// se smaže zase mimo zámek
	const unsigned nStart = CTimer::GetClockTicks();
	CDemosceneEngine* pEngine = m_pCore->Prepare(nVariant, nPreset);
	if (!pEngine)
	{
		LOGWARN("%s / %s: out of memory", CDemosceneCore::GetVariantName(nVariant), CDemosceneCore::GetPresetName(nVariant, nPreset));
		return false;
	}

	m_Lock.Acquire();
	CDemosceneEngine* pOld = m_pCore->Install(pEngine);
	m_Lock.Release();
	CDemosceneCore::Free(pOld);

	LOGNOTE("%s / %s (%u voices), ready in %u ms", CDemosceneCore::GetVariantName(nVariant),
	        CDemosceneCore::GetPresetName(nVariant, nPreset), m_pCore->GetVoiceLimit(nVariant),
	        (CTimer::GetClockTicks() - nStart) / 1000);
	return true;
}

void CDemosceneSynth::HandleMIDIShortMessage(u32 nMessage)
{
	const u8 nStatus = nMessage & 0xFF;

	m_Lock.Acquire();
	const CDemosceneCore::TRequest Request = m_pCore->ShortMessage(nMessage);
	m_Lock.Release();

	// Program change: patch zvoleného syntezátoru (CC 0 = syntezátor)
	if (Request.bSelect)
		Select(Request.nVariant, Request.nPreset);

	if (nStatus >= 0x80 && nStatus < 0xF0)
		CSynthBase::HandleMIDIShortMessage(nMessage);
}

void CDemosceneSynth::HandleMIDISysExMessage(const u8* pData, size_t nSize)
{
	// GM / GS reset: výchozí ovladače a zastavení hlasů
	static const u8 GMReset[] = {0xF0, 0x7E, 0x7F, 0x09, 0x01, 0xF7};
	static const u8 GSReset[] = {0xF0, 0x41, 0x10, 0x42, 0x12, 0x40, 0x00, 0x7F, 0x00, 0x41, 0xF7};
	if ((nSize == sizeof(GMReset) && !memcmp(pData, GMReset, nSize)) ||
	    (nSize == sizeof(GSReset) && !memcmp(pData, GSReset, nSize)))
	{
		m_Lock.Acquire();
		m_pCore->AllSoundOff();
		m_pCore->ResetControllers();
		m_Lock.Release();
	}
}

bool CDemosceneSynth::IsActive()
{
	return m_nSilentFrames < m_nSampleRate;
}

void CDemosceneSynth::AllSoundOff()
{
	m_Lock.Acquire();
	m_pCore->AllSoundOff();
	m_Lock.Release();

	CSynthBase::AllSoundOff();
}

void CDemosceneSynth::SetMasterVolume(u8 nVolume)
{
	m_Lock.Acquire();
	m_nVolume = Utility::Clamp(nVolume, static_cast<u8>(0), static_cast<u8>(100)) / 100.0f;
	m_Lock.Release();
}

size_t CDemosceneSynth::Render(float* pOutBuffer, size_t nFrames)
{
	m_Lock.Acquire();

	const unsigned nStart = CTimer::GetClockTicks();
	m_pCore->Render(pOutBuffer, nFrames);
	const unsigned nMicros = CTimer::GetClockTicks() - nStart;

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

	// Zátěž: měří se jen bloky s hrajícími hlasy
	if (m_pCore->GetActiveVoices())
	{
		m_nLoadMicros += nMicros;
		m_nLoadFrames += nFrames;
		const unsigned nBlockPercent = static_cast<unsigned>(100.0f * nMicros * m_nSampleRate / (1000000.0f * nFrames));
		m_nMaxLoadPercent = Utility::Max(m_nMaxLoadPercent, nBlockPercent);
	}
	if (m_nLoadFrames >= LoadReportSeconds * m_nSampleRate && !m_bLoadReport)
	{
		m_nReportLoad = static_cast<unsigned>(100.0f * m_nLoadMicros * m_nSampleRate / (1000000.0f * m_nLoadFrames));
		m_nReportMaxLoad = m_nMaxLoadPercent;
		m_nLoadMicros = 0;
		m_nLoadFrames = 0;
		m_nMaxLoadPercent = 0;
		m_bLoadReport = true;
	}

	m_Lock.Release();
	return nFrames;
}

size_t CDemosceneSynth::Render(s16* pOutBuffer, size_t nFrames)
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

void CDemosceneSynth::ReportStatus() const
{
	if (!m_pUI)
		return;

	char Preset[48], Text[64];
	GetPresetName(Preset, sizeof(Preset));
	snprintf(Text, sizeof(Text), "%s %s", CDemosceneCore::GetVariantName(m_pCore->GetVariant()), Preset);
	m_pUI->ShowSystemMessage(Text);
}

void CDemosceneSynth::UpdateLCD(CLCD& LCD, unsigned int nTicks)
{
	if (m_bLoadReport)
	{
		LOGNOTE("Render load %u%% (max %u%%) with voices active", m_nReportLoad, m_nReportMaxLoad);
		m_bLoadReport = false;
	}

	const unsigned nColumns = LCD.GetType() == CLCD::TType::Graphical ? 21 : LCD.Width();
	char Text[48], Name[48];

	// Řádek 1 = preset, řádek 2 = syntezátor a hrající hlasy / strop
	GetPresetName(Name, sizeof(Name));
	snprintf(Text, sizeof(Text), "%-*.*s", static_cast<int>(nColumns - 2), static_cast<int>(nColumns - 2), Name);
	LCD.Print(Text, 0, 0, true, false);

	if (LCD.Height() < 2)
		return;
	const unsigned nVariant = m_pCore->GetVariant();
	snprintf(Text, sizeof(Text), "%-10.10s %3u %2u/%-2u", CDemosceneCore::GetVariantName(nVariant), m_pCore->GetPreset() + 1,
	         m_pCore->GetActiveVoices(), m_pCore->GetVoiceLimit(nVariant));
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

// Varianty = syntezátory
size_t CDemosceneSynth::GetVariantCount() const
{
	return m_pCore && m_pCore->IsReady() ? static_cast<size_t>(CDemosceneCore::VariantCount) : 0;
}

size_t CDemosceneSynth::GetVariantIndex() const
{
	return m_pCore ? m_pCore->GetVariant() : 0;
}

void CDemosceneSynth::GetVariantName(char* pBuffer, size_t nSize) const
{
	if (nSize)
		snprintf(pBuffer, nSize, "%s", m_pCore ? CDemosceneCore::GetVariantName(m_pCore->GetVariant()) : "");
}

bool CDemosceneSynth::SetVariant(size_t nIndex)
{
	if (nIndex >= GetVariantCount())
		return false;
	if (nIndex == m_pCore->GetVariant())
		return true;
	return Select(static_cast<unsigned>(nIndex), 0);
}

size_t CDemosceneSynth::GetPresetCount() const
{
	return m_pCore && m_pCore->IsReady() ? CDemosceneCore::GetPresetCount(m_pCore->GetVariant()) : 0;
}

size_t CDemosceneSynth::GetPresetIndex() const
{
	return m_pCore ? m_pCore->GetPreset() : 0;
}

void CDemosceneSynth::GetPresetName(char* pBuffer, size_t nSize) const
{
	if (nSize)
		snprintf(pBuffer, nSize, "%s", m_pCore ? CDemosceneCore::GetPresetName(m_pCore->GetVariant(), m_pCore->GetPreset()) : "");
}

bool CDemosceneSynth::SetPreset(size_t nIndex)
{
	if (nIndex >= GetPresetCount())
		return false;
	return Select(m_pCore->GetVariant(), static_cast<unsigned>(nIndex));
}

int CDemosceneSynth::GetControllerProfile() const
{
	return m_pCore ? static_cast<int>(m_pCore->GetVariant()) : -1;
}
