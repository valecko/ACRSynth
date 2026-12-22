//
// prophetvssynth.cpp
//
// mt32-pi - A baremetal MIDI synthesizer for Raspberry Pi
// Copyright (C) 2020-2023 Dale Whinham <daleyo@gmail.com>
//
// ACRSynth: Prophet VS instrument of the Pico engine (PicoFaceVS), see prophetvssynth.h
// and src/synth/prophetvs/.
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
#include "synth/prophetvs/prophetvscore.h"
#include "synth/prophetvssynth.h"
#include "utility.h"

LOGMODULE("prophetvs");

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
	// Úroveň výstupu PicoFaceVS (gain 0,7) – změřeno host testem tests/prophetvs
	constexpr float OutputGain = 1.0f;
	constexpr size_t MaxBanks = 64;
	// Banka VS = 16 405 B, vlny 12 293 B; soubor .syx může mít víc zpráv
	constexpr size_t MaxBankSize = 256 * 1024;
	constexpr const char* FactoryBank = "ACRSynth";

	bool IsBankFile(const char* pName)
	{
		const char* pDot = strrchr(pName, '.');
		return pDot && (!strcmp(pDot, ".syx") || !strcmp(pDot, ".SYX"));
	}

	std::vector<std::string> ListBanks(const std::string& Directory)
	{
		std::vector<std::string> Names;
		DIR Dir;
		FILINFO FileInfo;
		FRESULT Result = f_findfirst(&Dir, &FileInfo, Directory.c_str(), "*");
		if (Result != FR_OK)
			return Names;
		while (Result == FR_OK && *FileInfo.fname && Names.size() < MaxBanks)
		{
			if (!(FileInfo.fattrib & (AM_DIR | AM_HID | AM_SYS)) && FileInfo.fname[0] != '.' && IsBankFile(FileInfo.fname))
				Names.push_back(FileInfo.fname);
			Result = f_findnext(&Dir, &FileInfo);
		}
		f_closedir(&Dir);
		std::sort(Names.begin(), Names.end());
		return Names;
	}

	// Celý soubor do paměti (nullptr = chyba nebo větší než nMax)
	u8* ReadFile(const char* pPath, size_t nMax, size_t& nSize)
	{
		FIL File;
		if (f_open(&File, pPath, FA_READ | FA_OPEN_EXISTING) != FR_OK)
			return nullptr;
		nSize = f_size(&File);
		u8* pData = nSize <= nMax ? new (std::nothrow) u8[nSize ? nSize : 1] : nullptr;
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

CProphetVSSynth::CProphetVSSynth(unsigned nSampleRate)
	: CSynthBase(nSampleRate),
	  m_pCore(nullptr),
	  m_nBank(0),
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

CProphetVSSynth::~CProphetVSSynth()
{
	delete m_pCore;
}

bool CProphetVSSynth::Initialize()
{
	const CConfig* const pConfig = CConfig::Get();
	m_nGain = pConfig->ProphetVSGain;

	// path: složka na SD kartě (bez "SD:"), nebo celá cesta se svazkem
	const char* pPath = pConfig->ProphetVSPath;
	char Directory[64];
	snprintf(Directory, sizeof(Directory), strchr(pPath, ':') ? "%s" : "SD:%s", pPath);
	m_Directory = Directory;

	m_pCore = new (std::nothrow) CProphetVSCore();
	const char* pError = m_pCore ? m_pCore->Initialize(m_nSampleRate) : "Out of memory";
	if (pError)
	{
		m_pInitError = pError;
		return false;
	}

	m_Banks.clear();
	m_Banks.push_back(FactoryBank);
	for (const std::string& Name : ListBanks(m_Directory))
		m_Banks.push_back(Name);

	LOGNOTE("Prophet VS: %u own programs, %u bank(s)", CProphetVSCore::GetFactoryCount(),
	        static_cast<unsigned>(m_Banks.size()));
	return true;
}

bool CProphetVSSynth::LoadBank(size_t nIndex)
{
	if (nIndex == 0)
	{
		m_Lock.Acquire();
		m_pCore->LoadFactory();
		m_Lock.Release();
		m_nBank = 0;
		return true;
	}

	const std::string Path = m_Directory + "/" + m_Banks[nIndex];
	size_t nSize = 0;
	u8* pData = ReadFile(Path.c_str(), MaxBankSize, nSize);
	if (!pData)
	{
		LOGWARN("%s: cannot read (or larger than %u KB)", Path.c_str(), static_cast<unsigned>(MaxBankSize >> 10));
		return false;
	}
	m_Lock.Acquire();
	const char* pError = m_pCore->LoadBank(pData, nSize);
	m_Lock.Release();
	delete[] pData;
	if (pError)
	{
		LOGWARN("%s: %s", Path.c_str(), pError);
		return false;
	}
	LOGNOTE("Bank %s loaded", m_Banks[nIndex].c_str());
	m_nBank = nIndex;
	return true;
}

void CProphetVSSynth::HandleMIDIShortMessage(u32 nMessage)
{
	const u8 nStatus = nMessage & 0xFF;
	if (nStatus != 0xFF && (nStatus < 0x80 || nStatus >= 0xF0))
		return;

	m_Lock.Acquire();
	m_pCore->ShortMessage(nMessage);
	m_Lock.Release();

	if (nStatus != 0xFF)
		CSynthBase::HandleMIDIShortMessage(nMessage);
}

void CProphetVSSynth::HandleMIDISysExMessage(const u8* pData, size_t nSize)
{
	m_Lock.Acquire();
	m_pCore->SysEx(pData, nSize);
	m_Lock.Release();
}

bool CProphetVSSynth::IsActive()
{
	return m_nSilentFrames < m_nSampleRate;
}

void CProphetVSSynth::AllSoundOff()
{
	m_Lock.Acquire();
	m_pCore->AllSoundOff();
	m_Lock.Release();

	CSynthBase::AllSoundOff();
}

void CProphetVSSynth::SetMasterVolume(u8 nVolume)
{
	m_Lock.Acquire();
	m_nVolume = Utility::Clamp(nVolume, static_cast<u8>(0), static_cast<u8>(100)) / 100.0f;
	m_Lock.Release();
}

size_t CProphetVSSynth::Render(float* pOutBuffer, size_t nFrames)
{
	m_Lock.Acquire();

	// Jádro vrací oddělené kanály, obal prokládá po blocích
	const unsigned nStart = CTimer::GetClockTicks();
	constexpr size_t ChunkFrames = 64;
	float Left[ChunkFrames], Right[ChunkFrames];
	for (size_t nDone = 0; nDone < nFrames;)
	{
		const size_t nCount = Utility::Min(nFrames - nDone, ChunkFrames);
		m_pCore->Render(Left, Right, nCount);
		for (size_t i = 0; i < nCount; ++i)
		{
			pOutBuffer[(nDone + i) * 2] = Left[i];
			pOutBuffer[(nDone + i) * 2 + 1] = Right[i];
		}
		nDone += nCount;
	}
	const unsigned nMicros = CTimer::GetClockTicks() - nStart;

	const float nGain = OutputGain * m_nGain * m_nVolume;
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

size_t CProphetVSSynth::Render(s16* pOutBuffer, size_t nFrames)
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

void CProphetVSSynth::ReportStatus() const
{
	if (!m_pUI)
		return;

	char Preset[48], Text[64];
	GetPresetName(Preset, sizeof(Preset));
	snprintf(Text, sizeof(Text), "VS %s", Preset);
	m_pUI->ShowSystemMessage(Text);
}

void CProphetVSSynth::UpdateLCD(CLCD& LCD, unsigned int nTicks)
{
	if (m_bLoadReport)
	{
		LOGNOTE("Render load %u%% (max %u%%) with voices active", m_nReportLoad, m_nReportMaxLoad);
		m_bLoadReport = false;
	}

	const unsigned nColumns = LCD.GetType() == CLCD::TType::Graphical ? 21 : LCD.Width();
	char Text[64], Name[48];

	// Řádek 1 = program, řádek 2 = banka a hlasy
	GetPresetName(Name, sizeof(Name));
	snprintf(Text, sizeof(Text), "%-*.*s", static_cast<int>(nColumns - 2), static_cast<int>(nColumns - 2), Name);
	LCD.Print(Text, 0, 0, true, false);

	if (LCD.Height() < 2)
		return;
	GetVariantName(Name, sizeof(Name));
	snprintf(Text, sizeof(Text), "%-13.13s %2u/%-2u", Name, m_pCore->GetActiveVoices(), CProphetVSCore::Voices);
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

size_t CProphetVSSynth::GetVariantCount() const
{
	return m_Banks.size();
}

size_t CProphetVSSynth::GetVariantIndex() const
{
	return m_nBank;
}

void CProphetVSSynth::GetVariantName(char* pBuffer, size_t nSize) const
{
	if (!nSize)
		return;
	if (m_nBank >= m_Banks.size())
	{
		pBuffer[0] = '\0';
		return;
	}
	// Název souboru bez přípony
	const std::string& Name = m_Banks[m_nBank];
	const size_t nDot = Name.rfind('.');
	snprintf(pBuffer, nSize, "%.*s", static_cast<int>(nDot == std::string::npos ? Name.size() : nDot), Name.c_str());
}

bool CProphetVSSynth::SetVariant(size_t nIndex)
{
	if (!m_pCore || nIndex >= m_Banks.size())
		return false;
	if (nIndex == m_nBank)
		return true;
	return LoadBank(nIndex);
}

size_t CProphetVSSynth::GetPresetCount() const
{
	return m_pCore ? m_pCore->GetPresetCount() : 0;
}

size_t CProphetVSSynth::GetPresetIndex() const
{
	return m_pCore ? m_pCore->GetPreset() : 0;
}

void CProphetVSSynth::GetPresetName(char* pBuffer, size_t nSize) const
{
	if (!nSize)
		return;
	if (m_pCore)
		m_pCore->GetPresetName(m_pCore->GetPreset(), pBuffer, nSize);
	else
		pBuffer[0] = '\0';
}

bool CProphetVSSynth::SetPreset(size_t nIndex)
{
	if (!m_pCore || nIndex >= m_pCore->GetPresetCount())
		return false;

	m_Lock.Acquire();
	m_pCore->SelectPreset(static_cast<unsigned>(nIndex));
	m_Lock.Release();
	return true;
}
