//
// obxpicosynth.cpp
//
// mt32-pi - A baremetal MIDI synthesizer for Raspberry Pi
// Copyright (C) 2020-2023 Dale Whinham <daleyo@gmail.com>
//
// ACRSynth: OB-X instrument of the Pico engine (PicoFaceOB, see obxpicosynth.h
// and docs/README_PICO.md).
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
#include <cstring>
#include <new>

#include "config.h"
#include "lcd/ui.h"
#include "synth/obxpicosynth.h"
#include "utility.h"

#include "OB_Engine.h"

LOGMODULE("obxpico");

using picofaceob::OB_Engine;
using picofaceob::obParams;
using picofaceob::obPresetCategories;
using picofaceob::obPresets;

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

	// Patche OB-Xf jsou hlasité (akord C-E-G-C: medián špiček 0,85, řada v limiteru);
	// zeslabení na úroveň ostatních nástrojů Pico (tests/pico/pico_obx_test.cpp)
	constexpr float OutputGain = 0.4f;

	constexpr float SilenceThreshold = 1.0f / 32768.0f;
	constexpr unsigned MaxSampleRate = 96000;

	// Start na kategorii Brass (typický zvuk OB-X), jinak první
	constexpr const char* StartCategory = "Brass";

	constexpr size_t ChunkFrames = 128;
}

CObxPicoSynth::CObxPicoSynth(unsigned nSampleRate)
	: CSynthBase(nSampleRate),
	  m_pEngine(nullptr),
	  m_nCategory(0),
	  m_nPreset(0),
	  m_nBank(0),
	  m_nGain(1.0f),
	  m_nVolume(1.0f),
	  m_nMIDIVolume(1.0f),
	  m_nExpression(1.0f),
	  m_nSilentFrames(0)
{
}

CObxPicoSynth::~CObxPicoSynth()
{
	delete m_pEngine;
}

unsigned CObxPicoSynth::GetVoices()
{
	return picofaceob::MAX_VOICES;
}

size_t CObxPicoSynth::GetPatchCount()
{
	return picofaceob::OB_NPRESETS;
}

bool CObxPicoSynth::Initialize()
{
	if (m_nSampleRate > MaxSampleRate)
	{
		LOGERR("Sample rate %d Hz not supported (max. %d Hz)", m_nSampleRate, MaxSampleRate);
		m_pInitError = "Sample rate > 96 kHz";
		return false;
	}

	m_nGain = CConfig::Get()->PicoObxGain;

	m_pEngine = new (std::nothrow) OB_Engine();
	if (!m_pEngine)
	{
		m_pInitError = "Out of memory";
		return false;
	}

	// Engine běží přímo na výstupním kmitočtu (filtr je navržený kolem 44 kHz)
	m_pEngine->init(static_cast<float>(m_nSampleRate));

	for (size_t i = 0; i < static_cast<size_t>(picofaceob::OB_NPRESET_CATS); ++i)
		if (!strcmp(obPresetCategories[i].name, StartCategory))
			m_nCategory = i;
	SelectPatch(m_nCategory, 0);

	char Name[32];
	GetPresetName(Name, sizeof(Name));
	LOGNOTE("OB-X initialized at %d Hz, %u voices, %u patches, %u B: %s", m_nSampleRate, GetVoices(),
	        static_cast<unsigned>(GetPatchCount()), static_cast<unsigned>(sizeof(OB_Engine)), Name);
	return true;
}

// Volá se pod zámkem nebo před prvním Render
void CObxPicoSynth::SelectPatch(size_t nCategory, size_t nPreset)
{
	m_nCategory = nCategory;
	m_nPreset = nPreset;
	m_pEngine->applyPreset(obPresetCategories[nCategory].first + static_cast<int>(nPreset));
}

size_t CObxPicoSynth::GetVariantCount() const
{
	return picofaceob::OB_NPRESET_CATS;
}

void CObxPicoSynth::GetVariantName(char* pBuffer, size_t nSize) const
{
	if (nSize)
		snprintf(pBuffer, nSize, "%s", obPresetCategories[m_nCategory].name);
}

bool CObxPicoSynth::SetVariant(size_t nIndex)
{
	if (!m_pEngine || nIndex >= static_cast<size_t>(picofaceob::OB_NPRESET_CATS))
		return false;

	m_Lock.Acquire();
	SelectPatch(nIndex, 0);
	m_Lock.Release();
	return true;
}

size_t CObxPicoSynth::GetPresetCount() const
{
	return obPresetCategories[m_nCategory].count;
}

void CObxPicoSynth::GetPresetName(char* pBuffer, size_t nSize) const
{
	if (nSize)
		snprintf(pBuffer, nSize, "%s", obPresets[obPresetCategories[m_nCategory].first + m_nPreset].name);
}

bool CObxPicoSynth::SetPreset(size_t nIndex)
{
	if (!m_pEngine || nIndex >= GetPresetCount())
		return false;

	m_Lock.Acquire();
	SelectPatch(m_nCategory, nIndex);
	m_Lock.Release();
	return true;
}

unsigned CObxPicoSynth::GetActiveVoices() const
{
	return m_pEngine ? static_cast<unsigned>(m_pEngine->soundingVoices()) : 0;
}

// Omni; CC panelu jdou přes tabulku obParams (jako PicoFaceOB), CC 7 a 11 jsou
// hlasitost a expression obalu (parametr Volume patche zůstává na CC 87)
void CObxPicoSynth::HandleMIDIShortMessage(u32 nMessage)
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
			m_pEngine->noteOff(nData1);
			break;

		case 0x90:
			if (nData2)
				m_pEngine->noteOn(nData1, nData2);
			else
				m_pEngine->noteOff(nData1);
			break;

		case 0xB0:
			switch (nData1)
			{
				case 0:
					break; // bank select MSB se ignoruje (jako PicoFaceOB)
				case 32:
					m_nBank = nData2;
					break;
				case 1:
					m_pEngine->setModWheel(nData2 / 127.0f);
					break;
				case 7:
					m_nMIDIVolume = nData2 / 127.0f;
					break;
				case 11:
					m_nExpression = nData2 / 127.0f;
					break;
				case 64:
					m_pEngine->setSustain(nData2 >= 64);
					break;
				case 120:
				case 123:
					m_pEngine->allNotesOff();
					break;
				case 121:
					m_pEngine->setPitchBend(0.0f);
					m_pEngine->setModWheel(0.0f);
					m_pEngine->setSustain(false);
					m_nExpression = 1.0f;
					break;
				default:
					for (u8 i = 0; i < picofaceob::OB_PARAM_COUNT; ++i)
						if (obParams[i].cc == nData1)
						{
							m_pEngine->setParam(i, nData2 / 127.0f);
							break;
						}
					break;
			}
			break;

		// Program = banka (CC 32) * 128 + program v celé tabulce patchů, jako PicoFaceOB;
		// kategorie (varianta) se nastaví podle patche
		case 0xC0:
		{
			const size_t nIndex = static_cast<size_t>(m_nBank) * 128 + nData1;
			if (nIndex < GetPatchCount())
				for (size_t i = 0; i < static_cast<size_t>(picofaceob::OB_NPRESET_CATS); ++i)
				{
					const size_t nFirst = obPresetCategories[i].first;
					if (nIndex >= nFirst && nIndex < nFirst + obPresetCategories[i].count)
						SelectPatch(i, nIndex - nFirst);
				}
			break;
		}

		case 0xE0:
			m_pEngine->setPitchBend((static_cast<int>(nData1 | (nData2 << 7)) - 8192) / 8192.0f);
			break;

		default:
			break;
	}
	m_Lock.Release();

	CSynthBase::HandleMIDIShortMessage(nMessage);
}

void CObxPicoSynth::HandleMIDISysExMessage(const u8* pData, size_t nSize)
{
	// OB-X SysEx nemá (PicoFaceOB také ne)
}

bool CObxPicoSynth::IsActive()
{
	m_Lock.Acquire();
	const bool bActive = m_pEngine->soundingVoices() > 0 || m_nSilentFrames < m_nSampleRate / 2;
	m_Lock.Release();

	return bActive;
}

void CObxPicoSynth::AllSoundOff()
{
	m_Lock.Acquire();
	m_pEngine->setSustain(false);
	m_pEngine->allNotesOff();
	m_Lock.Release();

	CSynthBase::AllSoundOff();
}

void CObxPicoSynth::SetMasterVolume(u8 nVolume)
{
	m_Lock.Acquire();
	m_nVolume = Utility::Clamp(nVolume, static_cast<u8>(0), static_cast<u8>(100)) / 100.0f;
	m_Lock.Release();
}

// Engine je mono (PicoFaceOB sčítá hlasy bez panoramy), obě strany stejně
size_t CObxPicoSynth::Render(float* pOutBuffer, size_t nFrames)
{
	float Mono[ChunkFrames];

	m_Lock.Acquire();

	const float nGain = OutputGain * m_nGain * m_nVolume * m_nMIDIVolume * m_nExpression;
	float nPeak = 0.0f;
	for (size_t nDone = 0; nDone < nFrames;)
	{
		const size_t nCount = Utility::Min(nFrames - nDone, ChunkFrames);
		m_pEngine->renderBlock(Mono, static_cast<int>(nCount));
		for (size_t i = 0; i < nCount; ++i)
		{
			const float nSample = Mono[i] * nGain;
			nPeak = Utility::Max(nPeak, std::fabs(nSample));
			pOutBuffer[(nDone + i) * 2] = pOutBuffer[(nDone + i) * 2 + 1] = SoftLimit(nSample);
		}
		nDone += nCount;
	}

	if (nPeak > SilenceThreshold)
		m_nSilentFrames = 0;
	else if (m_nSilentFrames < m_nSampleRate)
		m_nSilentFrames += nFrames;

	m_Lock.Release();
	return nFrames;
}

size_t CObxPicoSynth::Render(s16* pOutBuffer, size_t nFrames)
{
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

void CObxPicoSynth::ReportStatus() const
{
	if (!m_pUI)
		return;

	char Name[32], Text[32];
	GetPresetName(Name, sizeof(Name));
	snprintf(Text, sizeof(Text), "OB-X %.16s", Name);
	m_pUI->ShowSystemMessage(Text);
}

void CObxPicoSynth::UpdateLCD(CLCD& LCD, unsigned int nTicks)
{
	const unsigned nColumns = LCD.GetType() == CLCD::TType::Graphical ? 21 : LCD.Width();
	char Text[64], Name[48];

	// Řádek 1 = patch, řádek 2 = kategorie a hlasy
	GetPresetName(Name, sizeof(Name));
	snprintf(Text, sizeof(Text), "%-*.*s", static_cast<int>(nColumns - 2), static_cast<int>(nColumns - 2), Name);
	LCD.Print(Text, 0, 0, true, false);

	if (LCD.Height() < 2)
		return;
	snprintf(Text, sizeof(Text), "OB-X %-11.11s%2u/%u", obPresetCategories[m_nCategory].name, GetActiveVoices(),
	         GetVoices());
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
