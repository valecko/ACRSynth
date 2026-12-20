//
// paulasynth.cpp
//
// mt32-pi - A baremetal MIDI synthesizer for Raspberry Pi
// Copyright (C) 2020-2023 Dale Whinham <daleyo@gmail.com>
//
// ACRSynth: Paula engine (Amiga Paula with MOD samples), see paulasynth.h and
// src/synth/paula/.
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
#include <fatfs/ff.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <new>

#include "config.h"
#include "lcd/ui.h"
#include "synth/paula/modbank.h"
#include "synth/paula/paulacore.h"
#include "synth/paulasynth.h"
#include "utility.h"

LOGMODULE("paula");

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
	constexpr u8 PresetChannel = 0;
	constexpr size_t MaxSets = 32;
	constexpr size_t MaxModulesPerSet = 256;
	// Moduly větší než tohle se přeskočí (MOD má nejvýš 31 × 128 kB vzorků + vzory)
	constexpr size_t MaxModuleSize = 8u << 20;
	// Název modulu ve jménech presetů (OLED má 21 znaků včetně čísla presetu)
	constexpr size_t ModuleNameLength = 8;

	// Položky složky (podsložky nebo moduly), seřazené
	std::vector<std::string> ListDirectory(const std::string& Directory, bool bDirectories, size_t nMax)
	{
		std::vector<std::string> Names;
		DIR Dir;
		FILINFO FileInfo;
		FRESULT Result = f_findfirst(&Dir, &FileInfo, Directory.c_str(), "*");
		if (Result != FR_OK)
			return Names;
		while (Result == FR_OK && *FileInfo.fname && Names.size() < nMax)
		{
			const bool bDirectory = (FileInfo.fattrib & AM_DIR) != 0;
			if (!(FileInfo.fattrib & (AM_HID | AM_SYS)) && FileInfo.fname[0] != '.' && bDirectory == bDirectories &&
			    (bDirectories || CModBank::IsModuleFile(FileInfo.fname)))
				Names.push_back(FileInfo.fname);
			Result = f_findnext(&Dir, &FileInfo);
		}
		f_closedir(&Dir);
		std::sort(Names.begin(), Names.end());
		return Names;
	}

	// Celý soubor do paměti (nullptr = chyba)
	u8* ReadFile(const char* pPath, size_t& nSize)
	{
		FIL File;
		if (f_open(&File, pPath, FA_READ | FA_OPEN_EXISTING) != FR_OK)
			return nullptr;
		nSize = f_size(&File);
		u8* pData = nSize <= MaxModuleSize ? new (std::nothrow) u8[nSize ? nSize : 1] : nullptr;
		UINT nRead = 0;
		const bool bRead = pData && f_read(&File, pData, nSize, &nRead) == FR_OK && nRead == nSize;
		f_close(&File);
		if (!bRead)
		{
			delete[] pData;
			return nullptr;
		}
		return pData;
	}
}

CPaulaSynth::CPaulaSynth(unsigned nSampleRate)
	: CSynthBase(nSampleRate),
	  m_pCore(nullptr),
	  m_pBank(nullptr),
	  m_nSet(0),
	  m_nGain(1.0f),
	  m_nVolume(1.0f),
	  m_nSilentFrames(0),
	  m_nPreset(0),
	  m_nLoadMicros(0),
	  m_nLoadFrames(0),
	  m_nMaxLoadPercent(0),
	  m_bLoadReport(false),
	  m_nReportLoad(0),
	  m_nReportMaxLoad(0)
{
}

CPaulaSynth::~CPaulaSynth()
{
	delete m_pCore;
	delete m_pBank;
}

bool CPaulaSynth::Initialize()
{
	const CConfig* const pConfig = CConfig::Get();
	m_nGain = pConfig->PaulaGain;

	m_pCore = new (std::nothrow) CPaulaCore(m_nSampleRate);
	if (!m_pCore)
	{
		m_pInitError = "Out of memory";
		return false;
	}
	// Hlasy po čtyřech (jedna Paula = 4 kanály)
	const int nVoices = Utility::Clamp(pConfig->PaulaVoices, 4, static_cast<int>(CPaulaCore::MaxVoices));
	m_pCore->SetChips(static_cast<unsigned>(nVoices + 3) / 4);
	m_pCore->SetBaseNote(Utility::Clamp(pConfig->PaulaBaseNote, 0, 127));

	// path: složka na SD kartě (bez "SD:"), nebo celá cesta se svazkem
	const char* pPath = pConfig->PaulaPath;
	char Directory[64];
	snprintf(Directory, sizeof(Directory), strchr(pPath, ':') ? "%s" : "SD:%s", pPath);
	m_Directory = Directory;
	m_Sets = ListDirectory(m_Directory, true, MaxSets);

	// Výchozí je první složka (podle názvu), ve které jsou vzorky
	for (size_t i = 0; i < m_Sets.size(); ++i)
		if (LoadSet(i))
			return true;

	m_Sets.clear();
	m_pInitError = "Missing MOD files";
	LOGWARN("No MOD files with samples in %s/<folder>/, see README_ACRSynth.md (Paula)", Directory);
	return false;
}

bool CPaulaSynth::LoadSet(size_t nIndex)
{
	const unsigned nStart = CTimer::GetClockTicks();
	const std::string Directory = m_Directory + "/" + m_Sets[nIndex];
	const std::vector<std::string> Files = ListDirectory(Directory, false, MaxModulesPerSet);

	CModBank* pBank = new (std::nothrow) CModBank();
	if (!pBank)
		return false;

	for (const std::string& File : Files)
	{
		const std::string FilePath = Directory + "/" + File;
		size_t nSize = 0;
		u8* pData = ReadFile(FilePath.c_str(), nSize);
		if (!pData)
		{
			LOGWARN("%s: cannot read (or larger than %u MB)", FilePath.c_str(), static_cast<unsigned>(MaxModuleSize >> 20));
			continue;
		}
		char Name[ModuleNameLength + 1];
		CModBank::ModuleName(File.c_str(), Name, sizeof(Name));
		const CModBank::TResult Result = pBank->AddModule(Name, pData, nSize);
		delete[] pData;
		if (Result.pError)
			LOGWARN("%s: %s, skipped", File.c_str(), Result.pError);
		else
			LOGNOTE("%s: %s %u ch, %u samples (%u merged, %u skipped)", File.c_str(), Result.Format, Result.nChannels,
			        Result.nAdded, Result.nMerged, Result.nSkipped);
	}

	if (!pBank->GetSampleCount())
	{
		LOGWARN("%s: no samples in MOD files", Directory.c_str());
		delete pBank;
		return false;
	}

	// Výměna banky pod zámkem: hlasy se zastaví, kanály si nechají program
	m_Lock.Acquire();
	m_pCore->SetBank(pBank);
	m_Lock.Release();

	LOGNOTE("%s: %u modules, %u samples, %u KB, %u voices, %u ms", m_Sets[nIndex].c_str(), pBank->GetModuleCount(),
	        static_cast<unsigned>(pBank->GetSampleCount()), pBank->GetRamSize() >> 10, m_pCore->GetVoices(),
	        (CTimer::GetClockTicks() - nStart) / 1000);

	delete m_pBank;
	m_pBank = pBank;
	m_nSet = nIndex;
	return true;
}

void CPaulaSynth::UpdatePreset()
{
	m_nPreset = m_pCore->GetChannelSample(PresetChannel);
}

void CPaulaSynth::HandleMIDIShortMessage(u32 nMessage)
{
	const u8 nStatus = nMessage & 0xFF;

	// System reset: reset kanálů
	if (nStatus == 0xFF)
	{
		m_Lock.Acquire();
		m_pCore->ShortMessage(nMessage);
		UpdatePreset();
		m_Lock.Release();
		return;
	}

	if (nStatus < 0x80 || nStatus >= 0xF0)
		return;

	m_Lock.Acquire();
	m_pCore->ShortMessage(nMessage);
	if ((nStatus & 0x0F) == PresetChannel)
		UpdatePreset();
	m_Lock.Release();

	CSynthBase::HandleMIDIShortMessage(nMessage);
}

void CPaulaSynth::HandleMIDISysExMessage(const u8* pData, size_t nSize)
{
	// GM reset, GS reset
	m_Lock.Acquire();
	m_pCore->SysEx(pData, nSize);
	UpdatePreset();
	m_Lock.Release();
}

bool CPaulaSynth::IsActive()
{
	return m_nSilentFrames < m_nSampleRate;
}

void CPaulaSynth::AllSoundOff()
{
	m_Lock.Acquire();
	m_pCore->AllSoundOff();
	m_Lock.Release();

	CSynthBase::AllSoundOff();
}

void CPaulaSynth::SetMasterVolume(u8 nVolume)
{
	m_Lock.Acquire();
	m_nVolume = Utility::Clamp(nVolume, static_cast<u8>(0), static_cast<u8>(100)) / 100.0f;
	m_Lock.Release();
}

size_t CPaulaSynth::Render(float* pOutBuffer, size_t nFrames)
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

	// Zátěž: měří se jen bloky s aktivními hlasy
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

size_t CPaulaSynth::Render(s16* pOutBuffer, size_t nFrames)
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

void CPaulaSynth::ReportStatus() const
{
	if (!m_pUI)
		return;

	char Preset[48], Text[64];
	GetPresetName(Preset, sizeof(Preset));
	snprintf(Text, sizeof(Text), "Paula %s", Preset);
	m_pUI->ShowSystemMessage(Text);
}

void CPaulaSynth::UpdateLCD(CLCD& LCD, unsigned int nTicks)
{
	if (m_bLoadReport)
	{
		LOGNOTE("Render load %u%% (max %u%%) with voices active", m_nReportLoad, m_nReportMaxLoad);
		m_bLoadReport = false;
	}

	const unsigned nColumns = LCD.GetType() == CLCD::TType::Graphical ? 21 : LCD.Width();
	char Text[64], Name[48];

	// Řádek 1 = vzorek kanálu 1, řádek 2 = složka, hlasy a filtr LED
	GetPresetName(Name, sizeof(Name));
	snprintf(Text, sizeof(Text), "%-*.*s", static_cast<int>(nColumns - 2), static_cast<int>(nColumns - 2), Name);
	LCD.Print(Text, 0, 0, true, false);

	if (LCD.Height() < 2)
		return;
	GetVariantName(Name, sizeof(Name));
	snprintf(Text, sizeof(Text), "%-9.9s %s %2u/%-2u", Name, m_pCore->GetLedFilter() ? "LED" : "   ",
	         m_pCore->GetActiveVoices(), m_pCore->GetVoices());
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

size_t CPaulaSynth::GetVariantCount() const
{
	return m_Sets.size();
}

size_t CPaulaSynth::GetVariantIndex() const
{
	return m_nSet;
}

void CPaulaSynth::GetVariantName(char* pBuffer, size_t nSize) const
{
	if (nSize)
		snprintf(pBuffer, nSize, "%s", m_nSet < m_Sets.size() ? m_Sets[m_nSet].c_str() : "");
}

bool CPaulaSynth::SetVariant(size_t nIndex)
{
	if (!m_pCore || nIndex >= m_Sets.size())
		return false;
	if (nIndex == m_nSet)
		return true;
	// Načtení trvá (všechny moduly složky ze SD karty); vzorek kanálu 1 zůstane,
	// pokud ho nová složka má
	if (!LoadSet(nIndex))
		return false;
	if (m_nPreset >= GetPresetCount())
		SetPreset(0);
	return true;
}

size_t CPaulaSynth::GetPresetCount() const
{
	return m_pBank ? m_pBank->GetSampleCount() : 0;
}

size_t CPaulaSynth::GetPresetIndex() const
{
	return m_nPreset;
}

void CPaulaSynth::GetPresetName(char* pBuffer, size_t nSize) const
{
	if (!nSize)
		return;
	const size_t nPreset = m_nPreset;
	if (m_pBank && nPreset < m_pBank->GetSampleCount())
		snprintf(pBuffer, nSize, "%s", m_pBank->GetSample(nPreset).Name);
	else
		snprintf(pBuffer, nSize, "%s", m_pBank ? "(no sample)" : "");
}

bool CPaulaSynth::SetPreset(size_t nIndex)
{
	if (!m_pCore || nIndex >= GetPresetCount())
		return false;

	// Bank select a program change na kanálu 1 jako z MIDI
	m_Lock.Acquire();
	m_pCore->ShortMessage((0xB0 | PresetChannel) | (static_cast<u32>(nIndex / 128) << 16));
	m_pCore->ShortMessage((0xC0 | PresetChannel) | (static_cast<u32>(nIndex % 128) << 8));
	UpdatePreset();
	m_Lock.Release();
	return true;
}
