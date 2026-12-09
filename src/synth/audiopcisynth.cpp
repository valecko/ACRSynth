//
// audiopcisynth.cpp
//
// mt32-pi - A baremetal MIDI synthesizer for Raspberry Pi
// Copyright (C) 2020-2023 Dale Whinham <daleyo@gmail.com>
//
// ACRSynth: AudioPCI engine (ECW banks of the Ensoniq AudioPCI driver), see
// audiopcisynth.h and src/synth/audiopci/.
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

#include <cmath>
#include <cstdio>
#include <cstring>
#include <new>

#include "config.h"
#include "lcd/ui.h"
#include "synth/audiopci/audiopcicore.h"
#include "synth/audiopci/ecwbank.h"
#include "synth/audiopcisynth.h"
#include "utility.h"

LOGMODULE("audiopci");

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

	// Rezerva pro součet hlasů: vzorky banky jsou na plný rozsah a vrstvy mají
	// zesílení až +10 dB; GM skladba pak sedí kolem -6 dB jako ostatní enginy
	constexpr float Headroom = 0.5f;

	// Přípona .ecw bez ohledu na velikost písmen
	bool IsEcwFile(const char* pName)
	{
		const size_t nLength = strlen(pName);
		if (nLength < 5)
			return false;
		const char* pExt = pName + nLength - 4;
		return pExt[0] == '.' && (pExt[1] | 0x20) == 'e' && (pExt[2] | 0x20) == 'c' && (pExt[3] | 0x20) == 'w';
	}
}

CAudioPCISynth::CAudioPCISynth(unsigned nSampleRate)
	: CSynthBase(nSampleRate),
	  m_pCore(nullptr),
	  m_pBank(nullptr),
	  m_Directory{},
	  m_BankFiles{},
	  m_nBanks(0),
	  m_nBank(0),
	  m_nGain(1.0f),
	  m_nVolume(1.0f),
	  m_nSilentFrames(0),
	  m_nProgram(0),
	  m_nLoadMicros(0),
	  m_nLoadFrames(0),
	  m_nMaxLoadPercent(0),
	  m_bLoadReport(false),
	  m_nReportLoad(0),
	  m_nReportMaxLoad(0)
{
}

CAudioPCISynth::~CAudioPCISynth()
{
	delete m_pCore;
	delete m_pBank;
}

bool CAudioPCISynth::Initialize()
{
	const CConfig* const pConfig = CConfig::Get();
	m_nGain = pConfig->AudioPCIGain;

	// path: složka na SD kartě (bez "SD:"), nebo celá cesta se svazkem
	const char* pPath = pConfig->AudioPCIPath;
	snprintf(m_Directory, sizeof(m_Directory), strchr(pPath, ':') ? "%s" : "SD:%s", pPath);

	// Banky *.ecw seřazené podle velikosti (2M, 4M, 8M)
	FSIZE_t Sizes[MaxBanks] = {};
	DIR Dir;
	FILINFO FileInfo;
	FRESULT Result = f_findfirst(&Dir, &FileInfo, m_Directory, "*");
	const bool bOpened = Result == FR_OK;
	while (Result == FR_OK && *FileInfo.fname && m_nBanks < MaxBanks)
	{
		if (!(FileInfo.fattrib & (AM_DIR | AM_HID | AM_SYS)) && IsEcwFile(FileInfo.fname) &&
		    strlen(FileInfo.fname) < sizeof(m_BankFiles[0]))
		{
			size_t i = m_nBanks++;
			for (; i > 0 && Sizes[i - 1] > FileInfo.fsize; --i)
			{
				Sizes[i] = Sizes[i - 1];
				strcpy(m_BankFiles[i], m_BankFiles[i - 1]);
			}
			Sizes[i] = FileInfo.fsize;
			strcpy(m_BankFiles[i], FileInfo.fname);
		}
		Result = f_findnext(&Dir, &FileInfo);
	}
	if (bOpened)
		f_closedir(&Dir);

	if (m_nBanks == 0)
	{
		m_pInitError = "Missing eapci*.ecw";
		LOGWARN("No ECW banks in %s (eapci2m / 4m / 8m.ecw from the AudioPCI driver), see README_ACRSynth.md (AudioPCI)",
		        m_Directory);
		return false;
	}

	m_pCore = new (std::nothrow) CAudioPCICore(m_nSampleRate);
	if (!m_pCore)
	{
		m_pInitError = "Out of memory";
		return false;
	}

	// Výchozí je největší banka; nejde-li načíst, zkusí se menší
	for (size_t i = m_nBanks; i-- > 0;)
		if (LoadBank(i))
			return true;

	m_pInitError = "Bad ECW banks";
	return false;
}

bool CAudioPCISynth::LoadBank(size_t nIndex)
{
	char Path[128];
	snprintf(Path, sizeof(Path), "%s/%s", m_Directory, m_BankFiles[nIndex]);

	const unsigned nStart = CTimer::GetClockTicks();
	FIL File;
	if (f_open(&File, Path, FA_READ | FA_OPEN_EXISTING) != FR_OK)
	{
		LOGWARN("Cannot open '%s'", Path);
		return false;
	}

	// O 1 B delší buffer: banka zarovná 16bitové vzorky (CEcwBank::Load)
	const size_t nSize = f_size(&File);
	u8* pData = new (std::nothrow) u8[nSize + 1];
	UINT nRead = 0;
	const bool bRead = pData && f_read(&File, pData, nSize, &nRead) == FR_OK && nRead == nSize;
	f_close(&File);
	if (!bRead)
	{
		LOGWARN("Cannot read '%s' (%u bytes)", Path, static_cast<unsigned>(nSize));
		delete[] pData;
		return false;
	}

	CEcwBank* pBank = new (std::nothrow) CEcwBank();
	if (!pBank)
	{
		delete[] pData;
		return false;
	}
	const char* pError = pBank->Load(pData, nSize);
	if (pError)
	{
		LOGWARN("%s: %s", Path, pError);
		delete pBank;
		return false;
	}

	LOGNOTE("%s: '%s', %u instruments, %u patches, %u samples, %u KB in %u ms", m_BankFiles[nIndex], pBank->GetName(),
	        pBank->GetInstrumentCount(), pBank->GetPatchCount(), pBank->GetSampleCount(),
	        static_cast<unsigned>(nSize >> 10), (CTimer::GetClockTicks() - nStart) / 1000);

	// Výměna banky pod zámkem, stará se uvolní až potom
	m_Lock.Acquire();
	m_pCore->SetBank(pBank);
	CEcwBank* pOld = m_pBank;
	m_pBank = pBank;
	m_nBank = nIndex;
	m_Lock.Release();
	delete pOld;
	return true;
}

void CAudioPCISynth::HandleMIDIShortMessage(u32 nMessage)
{
	const u8 nStatus = nMessage & 0xFF;

	// System reset: reset kanálů
	if (nStatus == 0xFF)
	{
		m_Lock.Acquire();
		m_pCore->ShortMessage(nMessage);
		m_nProgram = m_pCore->GetProgram(PresetChannel);
		m_Lock.Release();
		return;
	}

	if (nStatus < 0x80 || nStatus >= 0xF0)
		return;

	m_Lock.Acquire();
	m_pCore->ShortMessage(nMessage);
	m_Lock.Release();

	if (nStatus == (0xC0 | PresetChannel))
		m_nProgram = (nMessage >> 8) & 0x7F;

	CSynthBase::HandleMIDIShortMessage(nMessage);
}

void CAudioPCISynth::HandleMIDISysExMessage(const u8* pData, size_t nSize)
{
	// GM reset, GS reset, master volume
	m_Lock.Acquire();
	m_pCore->SysEx(pData, nSize);
	m_nProgram = m_pCore->GetProgram(PresetChannel);
	m_Lock.Release();
}

bool CAudioPCISynth::IsActive()
{
	return m_nSilentFrames < m_nSampleRate;
}

void CAudioPCISynth::AllSoundOff()
{
	m_Lock.Acquire();
	m_pCore->AllSoundOff();
	m_Lock.Release();

	CSynthBase::AllSoundOff();
}

void CAudioPCISynth::SetMasterVolume(u8 nVolume)
{
	m_Lock.Acquire();
	m_nVolume = Utility::Clamp(nVolume, static_cast<u8>(0), static_cast<u8>(100)) / 100.0f;
	m_Lock.Release();
}

size_t CAudioPCISynth::Render(float* pOutBuffer, size_t nFrames)
{
	m_Lock.Acquire();

	const unsigned nStart = CTimer::GetClockTicks();
	m_pCore->Render(pOutBuffer, nFrames);
	const unsigned nMicros = CTimer::GetClockTicks() - nStart;

	const float nGain = m_nGain * m_nVolume * Headroom;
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

	// Zátěž: měří se jen bloky s aktivními hlasy (v tichu přehrávač nic nepočítá)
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

size_t CAudioPCISynth::Render(s16* pOutBuffer, size_t nFrames)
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

void CAudioPCISynth::ReportStatus() const
{
	if (!m_pUI)
		return;

	char Preset[24], Text[48];
	GetPresetName(Preset, sizeof(Preset));
	snprintf(Text, sizeof(Text), "AudioPCI %s", Preset);
	m_pUI->ShowSystemMessage(Text);
}

void CAudioPCISynth::UpdateLCD(CLCD& LCD, unsigned int nTicks)
{
	if (m_bLoadReport)
	{
		LOGNOTE("Render load %u%% (max %u%%) with voices active", m_nReportLoad, m_nReportMaxLoad);
		m_bLoadReport = false;
	}

	const unsigned nColumns = LCD.GetType() == CLCD::TType::Graphical ? 21 : LCD.Width();
	char Text[48], Name[32];

	// Řádek 1 = číslo a název programu kanálu 1, řádek 2 = banka a hlasy
	GetPresetName(Name, sizeof(Name));
	snprintf(Text, sizeof(Text), "%03u %-*.*s", static_cast<unsigned>(m_nProgram) + 1, static_cast<int>(nColumns - 4),
	         static_cast<int>(nColumns - 4), Name);
	LCD.Print(Text, 0, 0, true, false);

	if (LCD.Height() < 2)
		return;
	GetVariantName(Name, sizeof(Name));
	snprintf(Text, sizeof(Text), "%-12.12s %2u/%-2u", Name, m_pCore->GetActiveVoices(), CAudioPCICore::Voices);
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

size_t CAudioPCISynth::GetVariantCount() const
{
	return m_nBanks;
}

size_t CAudioPCISynth::GetVariantIndex() const
{
	return m_nBank;
}

void CAudioPCISynth::GetVariantName(char* pBuffer, size_t nSize) const
{
	if (!nSize)
		return;
	// Název souboru bez přípony (eapci8m)
	const char* pName = m_nBanks ? m_BankFiles[m_nBank] : "";
	const size_t nLength = strlen(pName);
	const int nShown = static_cast<int>(nLength >= 4 ? nLength - 4 : nLength);
	snprintf(pBuffer, nSize, "%.*s", nShown, pName);
}

bool CAudioPCISynth::SetVariant(size_t nIndex)
{
	if (!m_pCore || nIndex >= m_nBanks)
		return false;
	if (nIndex == m_nBank)
		return true;
	// Načtení trvá (8 MB ze SD karty); program kanálu 1 zůstane
	const u8 nProgram = m_nProgram;
	if (!LoadBank(nIndex))
		return false;
	SetPreset(nProgram);
	return true;
}

size_t CAudioPCISynth::GetPresetCount() const
{
	return m_pCore ? CAudioPCICore::ProgramCount : 0;
}

size_t CAudioPCISynth::GetPresetIndex() const
{
	return m_nProgram;
}

void CAudioPCISynth::GetPresetName(char* pBuffer, size_t nSize) const
{
	if (nSize)
		snprintf(pBuffer, nSize, "%s", m_pCore ? CAudioPCICore::GetProgramName(m_nProgram) : "");
}

bool CAudioPCISynth::SetPreset(size_t nIndex)
{
	if (!m_pCore || nIndex >= GetPresetCount())
		return false;

	// Program change na kanálu 1 jako z MIDI
	const u32 nMessage = (0xC0 | PresetChannel) | (static_cast<u32>(nIndex) << 8);
	m_Lock.Acquire();
	m_pCore->ShortMessage(nMessage);
	m_Lock.Release();

	m_nProgram = static_cast<u8>(nIndex);
	return true;
}
