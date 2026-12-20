//
// snessynth.cpp
//
// mt32-pi - A baremetal MIDI synthesizer for Raspberry Pi
// Copyright (C) 2020-2023 Dale Whinham <daleyo@gmail.com>
//
// ACRSynth: SNES engine (S-DSP with BRR samples), see snessynth.h and
// src/synth/snes/.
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
#include "synth/snes/snesbank.h"
#include "synth/snes/snescore.h"
#include "synth/snessynth.h"
#include "utility.h"

LOGMODULE("snes");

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
	constexpr size_t MaxVariants = 64;
	// SoundFont se čte celý do paměti jen na dobu převodu
	constexpr size_t MaxSoundFontSize = 256u << 20;
	const char BuiltinName[] = "Built-in";

	bool IsSoundFont(const char* pName)
	{
		const size_t nLength = strlen(pName);
		return nLength > 4 && (!strcmp(pName + nLength - 4, ".sf2") || !strcmp(pName + nLength - 4, ".SF2") ||
		                       !strcmp(pName + nLength - 4, ".Sf2"));
	}

	// SoundFonty ve složce a v jejích podsložkách (jedna úroveň), seřazené
	void ListSoundFonts(const std::string& Directory, std::vector<std::string>& Files, bool bSubfolders)
	{
		std::vector<std::string> Names, Folders;
		DIR Dir;
		FILINFO FileInfo;
		FRESULT Result = f_findfirst(&Dir, &FileInfo, Directory.c_str(), "*");
		while (Result == FR_OK && *FileInfo.fname)
		{
			if (!(FileInfo.fattrib & (AM_HID | AM_SYS)) && FileInfo.fname[0] != '.')
			{
				if (FileInfo.fattrib & AM_DIR)
					Folders.push_back(FileInfo.fname);
				else if (IsSoundFont(FileInfo.fname))
					Names.push_back(FileInfo.fname);
			}
			Result = f_findnext(&Dir, &FileInfo);
		}
		f_closedir(&Dir);
		std::sort(Names.begin(), Names.end());
		for (const std::string& Name : Names)
			if (Files.size() < MaxVariants)
				Files.push_back(Directory + "/" + Name);
		if (!bSubfolders)
			return;
		std::sort(Folders.begin(), Folders.end());
		for (const std::string& Folder : Folders)
			ListSoundFonts(Directory + "/" + Folder, Files, false);
	}

	// Celý soubor do paměti (nullptr = chyba)
	u8* ReadFile(const char* pPath, size_t& nSize)
	{
		FIL File;
		if (f_open(&File, pPath, FA_READ | FA_OPEN_EXISTING) != FR_OK)
			return nullptr;
		nSize = f_size(&File);
		u8* pData = nSize <= MaxSoundFontSize ? new (std::nothrow) u8[nSize ? nSize : 1] : nullptr;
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

	// Název varianty: soubor bez složky a přípony
	std::string VariantName(const std::string& Path)
	{
		const size_t nSlash = Path.find_last_of('/');
		std::string Name = nSlash == std::string::npos ? Path : Path.substr(nSlash + 1);
		const size_t nDot = Name.find_last_of('.');
		return nDot == std::string::npos ? Name : Name.substr(0, nDot);
	}
}

CSnesSynth::CSnesSynth(unsigned nSampleRate)
	: CSynthBase(nSampleRate),
	  m_pCore(nullptr),
	  m_pBank(nullptr),
	  m_nVariant(0),
	  m_nEchoDelay(4),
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

CSnesSynth::~CSnesSynth()
{
	delete m_pCore;
	delete m_pBank;
}

bool CSnesSynth::Initialize()
{
	const CConfig* const pConfig = CConfig::Get();
	m_nGain = pConfig->SnesGain;
	m_nEchoDelay = static_cast<unsigned>(Utility::Clamp(pConfig->SnesEchoDelay, 0, static_cast<int>(CSnesBank::MaxEchoDelay)));

	m_pCore = new (std::nothrow) CSnesCore(m_nSampleRate);
	if (!m_pCore || !m_pCore->IsReady())
	{
		m_pInitError = "Out of memory";
		return false;
	}
	m_pCore->SetEchoFeedback(Utility::Clamp(pConfig->SnesEchoFeedback, -128, 127));
	m_pCore->SetEchoFilter(static_cast<unsigned>(Utility::Clamp(pConfig->SnesEchoFilter, 0, 3)));

	// Varianty: vestavěná sada, SoundFonty ze složky [snes] path a ze soundfonts/
	m_Files.push_back(BuiltinName);
	const char* pPath = pConfig->SnesPath;
	char Directory[64];
	snprintf(Directory, sizeof(Directory), strchr(pPath, ':') ? "%s" : "SD:%s", pPath);
	ListSoundFonts(Directory, m_Files, true);
	ListSoundFonts("SD:soundfonts", m_Files, true);

	if (!LoadVariant(0))
	{
		m_pInitError = "Out of memory";
		return false;
	}
	LOGNOTE("%u SoundFonts found for conversion", static_cast<unsigned>(m_Files.size() - 1));
	return true;
}

bool CSnesSynth::LoadVariant(size_t nIndex)
{
	const unsigned nStart = CTimer::GetClockTicks();
	CSnesBank* pBank = new (std::nothrow) CSnesBank();
	if (!pBank || !pBank->GetRam())
	{
		delete pBank;
		return false;
	}

	if (nIndex == 0)
	{
		if (!pBank->BuildBuiltin(m_nEchoDelay))
		{
			delete pBank;
			return false;
		}
	}
	else
	{
		size_t nSize = 0;
		u8* pData = ReadFile(m_Files[nIndex].c_str(), nSize);
		if (!pData)
		{
			LOGWARN("%s: cannot read (or larger than %u MB)", m_Files[nIndex].c_str(), static_cast<unsigned>(MaxSoundFontSize >> 20));
			delete pBank;
			return false;
		}
		const char* pError = pBank->BuildFromSf2(pData, nSize, m_nEchoDelay);
		delete[] pData;
		if (pError)
		{
			LOGWARN("%s: %s", m_Files[nIndex].c_str(), pError);
			delete pBank;
			return false;
		}
	}

	// Výměna banky pod zámkem: čip se resetuje, kanály si nechají program
	m_Lock.Acquire();
	m_pCore->SetBank(pBank);
	m_Lock.Release();

	LOGNOTE("%s: %u samples, %u of %u bytes, max %u Hz, echo %u ms, %u ms", VariantName(m_Files[nIndex]).c_str(),
	        pBank->GetSourceCount(), pBank->GetSampleBytes(), pBank->GetSampleSpace(), pBank->GetMaxRate(),
	        pBank->GetEchoDelay() * 16, (CTimer::GetClockTicks() - nStart) / 1000);

	delete m_pBank;
	m_pBank = pBank;
	m_nVariant = nIndex;
	return true;
}

void CSnesSynth::HandleMIDIShortMessage(u32 nMessage)
{
	const u8 nStatus = nMessage & 0xFF;

	// System reset: reset kanálů
	if (nStatus == 0xFF)
	{
		m_Lock.Acquire();
		m_pCore->ShortMessage(nMessage);
		m_Lock.Release();
		return;
	}

	if (nStatus < 0x80 || nStatus >= 0xF0)
		return;

	m_Lock.Acquire();
	m_pCore->ShortMessage(nMessage);
	m_Lock.Release();

	CSynthBase::HandleMIDIShortMessage(nMessage);
}

void CSnesSynth::HandleMIDISysExMessage(const u8* pData, size_t nSize)
{
	// GM reset, GS reset, master volume
	m_Lock.Acquire();
	m_pCore->SysEx(pData, nSize);
	m_Lock.Release();
}

bool CSnesSynth::IsActive()
{
	return m_nSilentFrames < m_nSampleRate;
}

void CSnesSynth::AllSoundOff()
{
	m_Lock.Acquire();
	m_pCore->AllSoundOff();
	m_Lock.Release();

	CSynthBase::AllSoundOff();
}

void CSnesSynth::SetMasterVolume(u8 nVolume)
{
	m_Lock.Acquire();
	m_nVolume = Utility::Clamp(nVolume, static_cast<u8>(0), static_cast<u8>(100)) / 100.0f;
	m_Lock.Release();
}

size_t CSnesSynth::Render(float* pOutBuffer, size_t nFrames)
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

	// Zátěž: měří se jen bloky s aktivními hlasy (čip ale běží pořád, i echo)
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

size_t CSnesSynth::Render(s16* pOutBuffer, size_t nFrames)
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

void CSnesSynth::ReportStatus() const
{
	if (!m_pUI)
		return;

	char Preset[48], Text[64];
	GetPresetName(Preset, sizeof(Preset));
	snprintf(Text, sizeof(Text), "SNES %s", Preset);
	m_pUI->ShowSystemMessage(Text);
}

void CSnesSynth::UpdateLCD(CLCD& LCD, unsigned int nTicks)
{
	if (m_bLoadReport)
	{
		LOGNOTE("Render load %u%% (max %u%%) with voices active", m_nReportLoad, m_nReportMaxLoad);
		m_bLoadReport = false;
	}

	const unsigned nColumns = LCD.GetType() == CLCD::TType::Graphical ? 21 : LCD.Width();
	char Text[64], Name[48];

	// Řádek 1 = program kanálu 1, řádek 2 = zdroj vzorků, echo a hlasy
	GetPresetName(Name, sizeof(Name));
	snprintf(Text, sizeof(Text), "%-*.*s", static_cast<int>(nColumns - 2), static_cast<int>(nColumns - 2), Name);
	LCD.Print(Text, 0, 0, true, false);

	if (LCD.Height() < 2)
		return;
	GetVariantName(Name, sizeof(Name));
	snprintf(Text, sizeof(Text), "%-9.9s E%-3u %u/%u", Name, m_pCore->GetEchoDelay() * 16, m_pCore->GetActiveVoices(),
	         CSnesCore::Voices);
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

size_t CSnesSynth::GetVariantCount() const
{
	return m_Files.size();
}

size_t CSnesSynth::GetVariantIndex() const
{
	return m_nVariant;
}

void CSnesSynth::GetVariantName(char* pBuffer, size_t nSize) const
{
	if (nSize)
		snprintf(pBuffer, nSize, "%s", m_nVariant < m_Files.size() ? VariantName(m_Files[m_nVariant]).c_str() : "");
}

bool CSnesSynth::SetVariant(size_t nIndex)
{
	if (!m_pCore || nIndex >= m_Files.size())
		return false;
	if (nIndex == m_nVariant)
		return true;
	// Převod SoundFontu na BRR trvá (čtení souboru ze SD karty, převzorkování, kódování)
	return LoadVariant(nIndex);
}

size_t CSnesSynth::GetPresetCount() const
{
	return m_pBank ? CSnesBank::ProgramCount : 0;
}

size_t CSnesSynth::GetPresetIndex() const
{
	return m_pCore ? m_pCore->GetChannelProgram(PresetChannel) : 0;
}

void CSnesSynth::GetPresetName(char* pBuffer, size_t nSize) const
{
	if (!nSize)
		return;
	if (m_pBank && m_pCore)
	{
		const unsigned nProgram = m_pCore->GetChannelProgram(PresetChannel);
		snprintf(pBuffer, nSize, "%03u %s", nProgram + 1, m_pBank->GetProgramName(nProgram));
	}
	else
		snprintf(pBuffer, nSize, "%s", "");
}

bool CSnesSynth::SetPreset(size_t nIndex)
{
	if (!m_pCore || nIndex >= GetPresetCount())
		return false;

	// Program change na kanálu 1 jako z MIDI
	m_Lock.Acquire();
	m_pCore->ShortMessage((0xC0 | PresetChannel) | (static_cast<u32>(nIndex) << 8));
	m_Lock.Release();
	return true;
}
