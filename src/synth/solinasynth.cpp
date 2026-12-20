//
// solinasynth.cpp
//
// mt32-pi - A baremetal MIDI synthesizer for Raspberry Pi
// Copyright (C) 2020-2023 Dale Whinham <daleyo@gmail.com>
//
// ACRSynth: ARP / Eminent Solina String Ensemble engine (PicoFaceSM DSP from
// PicoVintageSynthCollection, GPLv3+; models from string-machine, BSL-1.0).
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
#include "synth/solina/solinacore.h"
#include "synth/solinasynth.h"
#include "utility.h"

LOGMODULE("solina");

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

CSolinaSynth::CSolinaSynth(unsigned nSampleRate)
	: CSynthBase(nSampleRate),
	  m_pCore(nullptr),
	  m_nGain(1.0f),
	  m_nVolume(1.0f),
	  m_nSilentFrames(0)
{
}

CSolinaSynth::~CSolinaSynth()
{
	delete m_pCore;
}

bool CSolinaSynth::Initialize()
{
	const CConfig* const pConfig = CConfig::Get();

	// Zpožďovací linky ensemble PicoFaceSM mají místo pro nejvýš 48 kHz
	if (m_nSampleRate > CSolinaCore::MaxSampleRate)
	{
		LOGERR("Sample rate %d Hz not supported (max. %d Hz)", m_nSampleRate, CSolinaCore::MaxSampleRate);
		m_pInitError = "Sample rate > 48 kHz";
		return false;
	}

	m_nGain = pConfig->SolinaGain;

	m_pCore = new (std::nothrow) CSolinaCore(m_nSampleRate);
	if (!m_pCore || !m_pCore->IsValid())
	{
		m_pInitError = "Out of memory";
		return false;
	}

	// mt32-pi.cfg počítá od 1 jako LCD
	m_pCore->SetVariant(Utility::Clamp(pConfig->SolinaVariant, 1, static_cast<int>(CSolinaCore::Variants)) - 1);
	m_pCore->SetPreset(Utility::Clamp(pConfig->SolinaPreset, 1, static_cast<int>(CSolinaCore::Presets)) - 1);

	LOGNOTE("Solina initialized at %d Hz: variant %s, preset %d (%s)", m_nSampleRate,
	        CSolinaCore::GetVariantName(m_pCore->GetVariant()), m_pCore->GetPreset() + 1,
	        CSolinaCore::GetPresetName(m_pCore->GetPreset()));
	return true;
}

// Varianta = charakter ensemble; preset zůstává
size_t CSolinaSynth::GetVariantCount() const
{
	return CSolinaCore::Variants;
}

size_t CSolinaSynth::GetVariantIndex() const
{
	return m_pCore ? m_pCore->GetVariant() : 0;
}

void CSolinaSynth::GetVariantName(char* pBuffer, size_t nSize) const
{
	if (nSize)
		snprintf(pBuffer, nSize, "%s", CSolinaCore::GetVariantName(GetVariantIndex()));
}

bool CSolinaSynth::SetVariant(size_t nIndex)
{
	if (!m_pCore || nIndex >= CSolinaCore::Variants)
		return false;

	m_Lock.Acquire();
	m_pCore->SetVariant(static_cast<unsigned>(nIndex));
	m_Lock.Release();
	return true;
}

// Preset = registrace (i po program change)
size_t CSolinaSynth::GetPresetCount() const
{
	return CSolinaCore::Presets;
}

size_t CSolinaSynth::GetPresetIndex() const
{
	return m_pCore ? m_pCore->GetPreset() : 0;
}

void CSolinaSynth::GetPresetName(char* pBuffer, size_t nSize) const
{
	if (nSize)
		snprintf(pBuffer, nSize, "%s", CSolinaCore::GetPresetName(GetPresetIndex()));
}

bool CSolinaSynth::SetPreset(size_t nIndex)
{
	if (!m_pCore || nIndex >= CSolinaCore::Presets)
		return false;

	m_Lock.Acquire();
	m_pCore->SetPreset(static_cast<unsigned>(nIndex));
	m_Lock.Release();
	return true;
}

void CSolinaSynth::HandleMIDIShortMessage(u32 nMessage)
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
	const int nChannel = CConfig::Get()->SolinaChannel;
	if (nChannel >= 1 && nChannel <= 16 && (nStatus & 0x0F) != nChannel - 1)
		return;

	m_Lock.Acquire();
	m_pCore->ShortMessage(nMessage);
	m_Lock.Release();

	CSynthBase::HandleMIDIShortMessage(nMessage);
}

void CSolinaSynth::HandleMIDISysExMessage(const u8* pData, size_t nSize)
{
	// No SysEx
}

bool CSolinaSynth::IsActive()
{
	m_Lock.Acquire();
	const bool bActive = m_pCore->GetActiveKeys() > 0 || m_nSilentFrames < m_nSampleRate / 2;
	m_Lock.Release();

	return bActive;
}

void CSolinaSynth::AllSoundOff()
{
	m_Lock.Acquire();
	m_pCore->AllSoundOff();
	m_Lock.Release();

	CSynthBase::AllSoundOff();
}

void CSolinaSynth::SetMasterVolume(u8 nVolume)
{
	m_Lock.Acquire();
	m_nVolume = Utility::Clamp(nVolume, static_cast<u8>(0), static_cast<u8>(100)) / 100.0f;
	m_Lock.Release();
}

size_t CSolinaSynth::Render(float* pOutBuffer, size_t nFrames)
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

size_t CSolinaSynth::Render(s16* pOutBuffer, size_t nFrames)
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

void CSolinaSynth::ReportStatus() const
{
	if (!m_pUI)
		return;

	char Text[24];
	snprintf(Text, sizeof(Text), "Solina %d %.12s", m_pCore->GetPreset() + 1, CSolinaCore::GetPresetName(m_pCore->GetPreset()));
	m_pUI->ShowSystemMessage(Text);
}

void CSolinaSynth::UpdateLCD(CLCD& LCD, unsigned int nTicks)
{
	// Řádek 1 = preset, řádek 2 = varianta a počet znějících kláves, vpravo úroveň
	float ChannelLevels[16], PeakLevels[16];
	m_MIDIMonitor.GetChannelLevels(nTicks, ChannelLevels, PeakLevels, 0);

	float nLevel = 0.0f, nPeak = 0.0f;
	for (u8 i = 0; i < 16; ++i)
	{
		nLevel = Utility::Max(nLevel, ChannelLevels[i]);
		nPeak = Utility::Max(nPeak, PeakLevels[i]);
	}

	char Text[32];
	const unsigned nPreset = m_pCore->GetPreset();

	if (LCD.GetType() == CLCD::TType::Graphical)
	{
		snprintf(Text, sizeof(Text), "%d %.16s", nPreset + 1, CSolinaCore::GetPresetName(nPreset));
		LCD.Print(Text, 0, 0, true, false);
		snprintf(Text, sizeof(Text), "%-15.15s %2u", CSolinaCore::GetVariantName(m_pCore->GetVariant()), m_pCore->GetActiveKeys());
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
		snprintf(Text, sizeof(Text), "%d %-14.14s", nPreset + 1, CSolinaCore::GetPresetName(nPreset));
		LCD.Print(Text, 0, LCD.Height() - 1, true, false);
	}
}
