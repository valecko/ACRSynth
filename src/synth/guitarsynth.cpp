//
// guitarsynth.cpp
//
// mt32-pi - A baremetal MIDI synthesizer for Raspberry Pi
// Copyright (C) 2020-2023 Dale Whinham <daleyo@gmail.com>
//
// ACRSynth: guitar physical-model engine (own DSP, src/synth/guitar), GPLv3+.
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
#include "synth/guitar/guitarcore.h"
#include "synth/guitarsynth.h"
#include "utility.h"

LOGMODULE("guitar");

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

CGuitarSynth::CGuitarSynth(unsigned nSampleRate)
	: CSynthBase(nSampleRate),
	  m_pCore(nullptr),
	  m_nGain(1.0f),
	  m_nVolume(1.0f),
	  m_nSilentFrames(0)
{
}

CGuitarSynth::~CGuitarSynth()
{
	delete m_pCore;
}

bool CGuitarSynth::Initialize()
{
	const CConfig* const pConfig = CConfig::Get();

	m_nGain = pConfig->GuitarGain;

	m_pCore = new (std::nothrow) CGuitarCore(m_nSampleRate);
	if (!m_pCore || !m_pCore->IsValid())
	{
		m_pInitError = "Out of memory";
		return false;
	}

	// mt32-pi.cfg počítá typy a kytary od 1 jako displej
	m_pCore->SetPitchBendRange(Utility::Clamp(pConfig->GuitarPitchBendRange, 0, 24));
	m_pCore->SetAmpEnabled(pConfig->GuitarAmp);
	m_pCore->SetStrumMs(static_cast<float>(Utility::Clamp(pConfig->GuitarStrum, 0, 100)));
	m_pCore->SetType(Utility::Clamp(pConfig->GuitarVariant, 1, static_cast<int>(Guitar::Types)) - 1);
	m_pCore->SetPreset(Utility::Clamp(pConfig->GuitarPreset, 1, static_cast<int>(m_pCore->GetPresetCount())) - 1);
	m_pCore->Controller(91, static_cast<u8>(Utility::Clamp(pConfig->GuitarReverb, 0, 127)));

	LOGNOTE("Guitar initialized at %d Hz: %s, preset %d (%s), strum %d ms", m_nSampleRate,
	        Guitar::TypeName(static_cast<Guitar::TType>(m_pCore->GetType())), m_pCore->GetPreset() + 1,
	        m_pCore->GetPresetName(m_pCore->GetPreset()), static_cast<int>(m_pCore->GetStrumMs()));
	return true;
}

// Varianta = typ nástroje; přepnutí typu ponechá číslo kytary (modulo počtu)
size_t CGuitarSynth::GetVariantCount() const
{
	return m_pCore ? Guitar::Types : 0;
}

size_t CGuitarSynth::GetVariantIndex() const
{
	return m_pCore ? m_pCore->GetType() : 0;
}

void CGuitarSynth::GetVariantName(char* pBuffer, size_t nSize) const
{
	if (nSize)
		snprintf(pBuffer, nSize, "%s", m_pCore ? Guitar::TypeName(static_cast<Guitar::TType>(m_pCore->GetType())) : "");
}

bool CGuitarSynth::SetVariant(size_t nIndex)
{
	if (!m_pCore || nIndex >= Guitar::Types)
		return false;

	m_Lock.Acquire();
	m_pCore->SetType(static_cast<unsigned>(nIndex));
	m_Lock.Release();
	return true;
}

// Preset = kytara aktuálního typu (i po program change)
size_t CGuitarSynth::GetPresetCount() const
{
	return m_pCore ? m_pCore->GetPresetCount() : 0;
}

size_t CGuitarSynth::GetPresetIndex() const
{
	return m_pCore ? m_pCore->GetPreset() : 0;
}

void CGuitarSynth::GetPresetName(char* pBuffer, size_t nSize) const
{
	if (nSize)
		snprintf(pBuffer, nSize, "%s", m_pCore ? m_pCore->GetPresetName(m_pCore->GetPreset()) : "");
}

bool CGuitarSynth::SetPreset(size_t nIndex)
{
	if (!m_pCore || nIndex >= m_pCore->GetPresetCount())
		return false;

	m_Lock.Acquire();
	m_pCore->SetPreset(static_cast<unsigned>(nIndex));
	m_Lock.Release();
	return true;
}

void CGuitarSynth::HandleMIDIShortMessage(u32 nMessage)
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
	const int nChannel = CConfig::Get()->GuitarChannel;
	if (nChannel >= 1 && nChannel <= 16 && (nStatus & 0x0F) != nChannel - 1)
		return;

	m_Lock.Acquire();
	m_pCore->ShortMessage(nMessage);
	m_Lock.Release();

	CSynthBase::HandleMIDIShortMessage(nMessage);
}

void CGuitarSynth::HandleMIDISysExMessage(const u8* pData, size_t nSize)
{
	// No SysEx
}

bool CGuitarSynth::IsActive()
{
	m_Lock.Acquire();
	const bool bActive = m_pCore->IsSounding() || m_nSilentFrames < m_nSampleRate;
	m_Lock.Release();

	return bActive;
}

void CGuitarSynth::AllSoundOff()
{
	m_Lock.Acquire();
	m_pCore->AllSoundOff();
	m_Lock.Release();

	CSynthBase::AllSoundOff();
}

void CGuitarSynth::SetMasterVolume(u8 nVolume)
{
	m_Lock.Acquire();
	m_nVolume = Utility::Clamp(nVolume, static_cast<u8>(0), static_cast<u8>(100)) / 100.0f;
	m_Lock.Release();
}

size_t CGuitarSynth::Render(float* pOutBuffer, size_t nFrames)
{
	m_Lock.Acquire();

	m_pCore->Render(pOutBuffer, static_cast<unsigned>(nFrames));

	const float nGain = m_nGain * m_nVolume;
	float nPeak = 0.0f;
	for (size_t i = 0; i < nFrames * 2; ++i)
	{
		const float nSample = pOutBuffer[i] * nGain;
		nPeak = Utility::Max(nPeak, std::fabs(nSample));
		pOutBuffer[i] = SoftLimit(nSample);
	}

	// Dozvuk doznívá i po utlumení strun: aktivní ještě 1 s ticha
	if (nPeak > SilenceThreshold)
		m_nSilentFrames = 0;
	else if (m_nSilentFrames < m_nSampleRate * 2)
		m_nSilentFrames += nFrames;

	m_Lock.Release();
	return nFrames;
}

size_t CGuitarSynth::Render(s16* pOutBuffer, size_t nFrames)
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

void CGuitarSynth::ReportStatus() const
{
	if (!m_pUI)
		return;

	char Text[24];
	snprintf(Text, sizeof(Text), "Guitar %d %.12s", m_pCore->GetPreset() + 1, m_pCore->GetPresetName(m_pCore->GetPreset()));
	m_pUI->ShowSystemMessage(Text);
}

void CGuitarSynth::UpdateLCD(CLCD& LCD, unsigned int nTicks)
{
	// Řádek 1 = kytara (preset), řádek 2 = snímač a počet znějících strun, vpravo úroveň
	float ChannelLevels[16], PeakLevels[16];
	m_MIDIMonitor.GetChannelLevels(nTicks, ChannelLevels, PeakLevels, 0);

	float nLevel = 0.0f, nPeak = 0.0f;
	for (u8 i = 0; i < 16; ++i)
	{
		nLevel = Utility::Max(nLevel, ChannelLevels[i]);
		nPeak = Utility::Max(nPeak, PeakLevels[i]);
	}

	char Text[32], Pickup[24];
	const unsigned nPreset = m_pCore->GetPreset();
	m_pCore->GetPickupLabel(Pickup, sizeof(Pickup));

	if (LCD.GetType() == CLCD::TType::Graphical)
	{
		snprintf(Text, sizeof(Text), "%d %.16s", nPreset + 1, m_pCore->GetPresetName(nPreset));
		LCD.Print(Text, 0, 0, true, false);
		snprintf(Text, sizeof(Text), "%-15.15s %2u", Pickup, m_pCore->GetActiveStrings());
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
		snprintf(Text, sizeof(Text), "%d %-14.14s", nPreset + 1, m_pCore->GetPresetName(nPreset));
		LCD.Print(Text, 0, LCD.Height() - 1, true, false);
	}
}
