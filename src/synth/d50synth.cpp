//
// d50synth.cpp
//
// mt32-pi - A baremetal MIDI synthesizer for Raspberry Pi
// Copyright (C) 2020-2023 Dale Whinham <daleyo@gmail.com>
//
// ACRSynth: D-50 engine (PicoFaceD5 LA engine), see d50synth.h and
// src/synth/d50/d50core.cpp.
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
#include <string>
#include <vector>

#include "config.h"
#include "lcd/ui.h"
#include "synth/d50/d50core.h"
#include "synth/d50synth.h"
#include "utility.h"

LOGMODULE("d50");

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
	// ROM: čip 256 KB, kombinovaná 512 KB, zdvojené výpisy až 2 MB
	constexpr size_t MaxRomSize = 2u << 20;
	constexpr size_t MaxBankSize = 256u << 10;
	constexpr size_t MaxBanks = 32;
	constexpr size_t BankNameLength = 16;

	bool HasExtension(const char* pName, const char* pExtension)
	{
		const size_t nName = strlen(pName), nExtension = strlen(pExtension);
		return nName > nExtension && !strcasecmp(pName + nName - nExtension, pExtension);
	}

	// Soubory složky (bez podsložek), seřazené
	std::vector<std::string> ListFiles(const char* pDirectory)
	{
		std::vector<std::string> Names;
		DIR Dir;
		FILINFO FileInfo;
		FRESULT Result = f_findfirst(&Dir, &FileInfo, pDirectory, "*");
		if (Result != FR_OK)
			return Names;
		while (Result == FR_OK && *FileInfo.fname)
		{
			if (!(FileInfo.fattrib & (AM_DIR | AM_HID | AM_SYS)) && FileInfo.fname[0] != '.')
				Names.push_back(FileInfo.fname);
			Result = f_findnext(&Dir, &FileInfo);
		}
		f_closedir(&Dir);
		std::sort(Names.begin(), Names.end());
		return Names;
	}

	// Celý soubor do paměti (prázdný = chyba nebo větší než nMax)
	std::vector<u8> ReadFile(const std::string& Path, size_t nMax)
	{
		std::vector<u8> Data;
		FIL File;
		if (f_open(&File, Path.c_str(), FA_READ | FA_OPEN_EXISTING) != FR_OK)
			return Data;
		const size_t nSize = f_size(&File);
		if (nSize && nSize <= nMax)
		{
			Data.resize(nSize);
			UINT nRead = 0;
			if (f_read(&File, Data.data(), nSize, &nRead) != FR_OK || nRead != nSize)
				Data.clear();
		}
		f_close(&File);
		return Data;
	}
}

CD50Synth::CD50Synth(unsigned nSampleRate)
	: CSynthBase(nSampleRate),
	  m_pCore(nullptr),
	  m_nGain(1.0f),
	  m_nVolume(1.0f),
	  m_nSilentFrames(0),
	  m_nShedHoldoff(0),
	  m_nShedTotal(0),
	  m_nLoadMicros(0),
	  m_nLoadFrames(0),
	  m_nMaxLoadPercent(0),
	  m_bLoadReport(false),
	  m_nReportLoad(0),
	  m_nReportMaxLoad(0)
{
}

CD50Synth::~CD50Synth()
{
	delete m_pCore;
}

bool CD50Synth::Initialize()
{
	const CConfig* const pConfig = CConfig::Get();
	m_nGain = pConfig->D50Gain;

	// path: složka na SD kartě (bez "SD:"), nebo celá cesta se svazkem
	const char* pPath = pConfig->D50Path;
	char Directory[64];
	snprintf(Directory, sizeof(Directory), strchr(pPath, ':') ? "%s" : "SD:%s", pPath);

	m_pCore = new (std::nothrow) CD50Core(m_nSampleRate);
	if (!m_pCore || !m_pCore->Initialize())
	{
		m_pInitError = "Out of memory";
		return false;
	}
	const int nChannel = pConfig->D50Channel;
	m_pCore->SetChannel(nChannel >= 1 && nChannel <= 16 ? nChannel - 1 : -1);
	m_pCore->SetMaxVoices(Utility::Clamp(pConfig->D50Voices, 1, 16));

	if (!LoadRoms(Directory))
	{
		m_pInitError = "Missing D-50 PCM ROMs";
		LOGWARN("No D-50 PCM ROM pair (IC29 + IC30) in %s, see README_ACRSynth.md (D-50)", Directory);
		return false;
	}
	LoadBanks(Directory);
	return true;
}

bool CD50Synth::LoadRoms(const char* pDirectory)
{
	const unsigned nStart = CTimer::GetClockTicks();
	std::vector<u8> ChipA, ChipB;

	// Soubory se poznají podle obsahu (CRC32), ne podle názvu
	for (const std::string& Name : ListFiles(pDirectory))
	{
		if (HasExtension(Name.c_str(), ".syx") || HasExtension(Name.c_str(), ".txt"))
			continue;
		std::vector<u8> Data = ReadFile(std::string(pDirectory) + "/" + Name, MaxRomSize);
		if (Data.empty())
			continue;
		size_t nSize = Data.size();
		const CD50Core::TRomKind Kind = CD50Core::IdentifyRom(Data.data(), nSize);
		Data.resize(nSize);
		switch (Kind)
		{
			case CD50Core::TRomKind::PcmA:
				LOGNOTE("%s: PCM ROM A (IC30)", Name.c_str());
				ChipA.swap(Data);
				break;
			case CD50Core::TRomKind::PcmB:
				LOGNOTE("%s: PCM ROM B (IC29)", Name.c_str());
				ChipB.swap(Data);
				break;
			case CD50Core::TRomKind::PcmCombined:
				LOGNOTE("%s: PCM ROM A+B (late boards)", Name.c_str());
				ChipA.assign(Data.begin(), Data.begin() + CD50Core::PcmChipBytes);
				ChipB.assign(Data.begin() + CD50Core::PcmChipBytes, Data.end());
				break;
			default:
				LOGDBG("%s: not a D-50 PCM ROM", Name.c_str());
				break;
		}
	}

	if (ChipA.size() != CD50Core::PcmChipBytes || ChipB.size() != CD50Core::PcmChipBytes)
		return false;
	if (!m_pCore->LoadPcm(ChipA.data(), ChipB.data()))
	{
		LOGERR("Out of memory decoding the PCM ROMs");
		return false;
	}
	LOGNOTE("PCM ROMs decoded in %u ms", (CTimer::GetClockTicks() - nStart) / 1000);
	return true;
}

void CD50Synth::LoadBanks(const char* pDirectory)
{
	for (const std::string& Name : ListFiles(pDirectory))
	{
		if (!HasExtension(Name.c_str(), ".syx"))
			continue;
		if (m_pCore->HasBanks() && m_pCore->GetBankCount() >= MaxBanks)
		{
			LOGWARN("More than %u banks, the rest is skipped", static_cast<unsigned>(MaxBanks));
			break;
		}
		const std::vector<u8> Data = ReadFile(std::string(pDirectory) + "/" + Name, MaxBankSize);
		CD50Core::TBank Bank;
		const char* pError = Data.empty() ? "cannot read" : CD50Core::ParseBank(Data.data(), Data.size(), Bank);
		if (pError)
		{
			LOGWARN("%s: %s, skipped", Name.c_str(), pError);
			continue;
		}
		// Název banky = název souboru bez přípony
		Bank.Name = Name.substr(0, std::min(Name.rfind('.'), BankNameLength));
		LOGNOTE("%s: %u patches", Name.c_str(), static_cast<unsigned>(Bank.Names.size()));
		m_pCore->AddBank(std::move(Bank));
	}
	if (!m_pCore->HasBanks())
		LOGNOTE("No patch bank (*.syx), using the 8 built-in presets");
}

void CD50Synth::HandleMIDIShortMessage(u32 nMessage)
{
	const u8 nStatus = nMessage & 0xFF;
	if (nStatus < 0x80 || (nStatus >= 0xF0 && nStatus != 0xFF))
		return;

	m_Lock.Acquire();
	m_pCore->ShortMessage(nMessage);
	m_Lock.Release();

	if (nStatus != 0xFF)
		CSynthBase::HandleMIDIShortMessage(nMessage);
}

void CD50Synth::HandleMIDISysExMessage(const u8* pData, size_t nSize)
{
	// Roland D-50 DT1: dočasná oblast (hraný patch) a paměť patchů (RAM)
	m_Lock.Acquire();
	m_pCore->SysEx(pData, nSize);
	m_Lock.Release();
}

bool CD50Synth::IsActive()
{
	return m_nSilentFrames < m_nSampleRate;
}

void CD50Synth::AllSoundOff()
{
	m_Lock.Acquire();
	m_pCore->AllSoundOff();
	m_Lock.Release();

	CSynthBase::AllSoundOff();
}

void CD50Synth::SetMasterVolume(u8 nVolume)
{
	m_Lock.Acquire();
	m_nVolume = Utility::Clamp(nVolume, static_cast<u8>(0), static_cast<u8>(100)) / 100.0f;
	m_Lock.Release();
}

size_t CD50Synth::Render(float* pOutBuffer, size_t nFrames)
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

	// Governor PicoFaceD5 (D5_Bridge::fillBufferI32): nad 92 % zátěže bloku se
	// ukončí nejdéle doznívající hlas v každém bloku, nad 86 % jednou za 6 bloků.
	// Držené klávesy se neruší.
	const unsigned nBlockPercent = static_cast<unsigned>(100.0f * nMicros * m_nSampleRate / (1000000.0f * nFrames));
	if (nBlockPercent > 92)
	{
		m_nShedHoldoff = 0;
		if (m_pCore->ShedVoice())
			++m_nShedTotal;
	}
	else if (nBlockPercent > 86)
	{
		if (++m_nShedHoldoff >= 6)
		{
			m_nShedHoldoff = 0;
			if (m_pCore->ShedVoice())
				++m_nShedTotal;
		}
	}
	else if (m_nShedHoldoff > 0)
		--m_nShedHoldoff;

	// Zátěž: měří se jen bloky s aktivními hlasy
	if (m_pCore->GetActiveVoices())
	{
		m_nLoadMicros += nMicros;
		m_nLoadFrames += nFrames;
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

size_t CD50Synth::Render(s16* pOutBuffer, size_t nFrames)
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

void CD50Synth::ReportStatus() const
{
	if (!m_pUI)
		return;

	char Preset[48], Text[64];
	GetPresetName(Preset, sizeof(Preset));
	snprintf(Text, sizeof(Text), "D-50 %s", Preset);
	m_pUI->ShowSystemMessage(Text);
}

void CD50Synth::UpdateLCD(CLCD& LCD, unsigned int nTicks)
{
	if (m_bLoadReport)
	{
		LOGNOTE("Render load %u%% (max %u%%) with voices active, %u voices shed", m_nReportLoad, m_nReportMaxLoad,
		        m_nShedTotal);
		m_bLoadReport = false;
	}

	const unsigned nColumns = LCD.GetType() == CLCD::TType::Graphical ? 21 : LCD.Width();
	char Text[64], Name[48];

	// Řádek 1 = patch, řádek 2 = banka, struktura horního tónu a hlasy
	GetPresetName(Name, sizeof(Name));
	snprintf(Text, sizeof(Text), "%-*.*s", static_cast<int>(nColumns - 2), static_cast<int>(nColumns - 2), Name);
	LCD.Print(Text, 0, 0, true, false);

	if (LCD.Height() < 2)
		return;
	GetVariantName(Name, sizeof(Name));
	snprintf(Text, sizeof(Text), "%-9.9s %-3s %2u/%-2u", Name, m_pCore->GetStructureName(), m_pCore->GetActiveVoices(),
	         m_pCore->GetMaxVoices());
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

size_t CD50Synth::GetVariantCount() const
{
	return m_pCore ? m_pCore->GetBankCount() : 0;
}

size_t CD50Synth::GetVariantIndex() const
{
	return m_pCore ? m_pCore->GetBank() : 0;
}

void CD50Synth::GetVariantName(char* pBuffer, size_t nSize) const
{
	if (nSize)
		snprintf(pBuffer, nSize, "%s", m_pCore ? m_pCore->GetBankName() : "");
}

bool CD50Synth::SetVariant(size_t nIndex)
{
	if (!m_pCore)
		return false;
	m_Lock.Acquire();
	const bool bResult = m_pCore->SelectBank(nIndex);
	m_Lock.Release();
	return bResult;
}

size_t CD50Synth::GetPresetCount() const
{
	return m_pCore ? m_pCore->GetPatchCount() : 0;
}

size_t CD50Synth::GetPresetIndex() const
{
	return m_pCore ? m_pCore->GetPatch() : 0;
}

void CD50Synth::GetPresetName(char* pBuffer, size_t nSize) const
{
	if (nSize)
		snprintf(pBuffer, nSize, "%s", m_pCore ? m_pCore->GetPatchName() : "");
}

bool CD50Synth::SetPreset(size_t nIndex)
{
	if (!m_pCore)
		return false;
	m_Lock.Acquire();
	const bool bResult = m_pCore->SelectPatch(nIndex);
	m_Lock.Release();
	return bResult;
}
