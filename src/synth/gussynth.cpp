//
// gussynth.cpp
//
// mt32-pi - A baremetal MIDI synthesizer for Raspberry Pi
// Copyright (C) 2020-2023 Dale Whinham <daleyo@gmail.com>
//
// ACRSynth: GUS engine (GF1 with GUS patches), see gussynth.h and src/synth/gus/.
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
#include "synth/gus/guscore.h"
#include "synth/gus/guspatch.h"
#include "synth/gussynth.h"
#include "utility.h"

LOGMODULE("gus");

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

	// Konfigurace sady patchů: TiMidity .cfg nebo ultrasnd.ini (bez ohledu na velikost písmen)
	bool IsSetFile(const char* pName)
	{
		const size_t nLength = strlen(pName);
		if (nLength < 5)
			return false;
		const char* pExt = pName + nLength - 4;
		return pExt[0] == '.' && (!strcasecmp(pExt + 1, "cfg") || !strcasecmp(pExt + 1, "ini"));
	}

	// Celý soubor do paměti (nullptr = chyba)
	uint8_t* ReadFile(const char* pPath, size_t& nSize)
	{
		FIL File;
		if (f_open(&File, pPath, FA_READ | FA_OPEN_EXISTING) != FR_OK)
			return nullptr;
		nSize = f_size(&File);
		u8* pData = new (std::nothrow) u8[nSize ? nSize : 1];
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

CGusSynth::CGusSynth(unsigned nSampleRate)
	: CSynthBase(nSampleRate),
	  m_pCore(nullptr),
	  m_pSet(nullptr),
	  m_Directory{},
	  m_SetFiles{},
	  m_nSets(0),
	  m_nSet(0),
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

CGusSynth::~CGusSynth()
{
	delete m_pCore;
	delete m_pSet;
}

bool CGusSynth::Initialize()
{
	const CConfig* const pConfig = CConfig::Get();
	m_nGain = pConfig->GUSGain;

	// path: složka na SD kartě (bez "SD:"), nebo celá cesta se svazkem
	const char* pPath = pConfig->GUSPath;
	snprintf(m_Directory, sizeof(m_Directory), strchr(pPath, ':') ? "%s" : "SD:%s", pPath);

	// Sady patchů *.cfg / *.ini seřazené podle názvu
	DIR Dir;
	FILINFO FileInfo;
	FRESULT Result = f_findfirst(&Dir, &FileInfo, m_Directory, "*");
	const bool bOpened = Result == FR_OK;
	while (Result == FR_OK && *FileInfo.fname && m_nSets < MaxSets)
	{
		if (!(FileInfo.fattrib & (AM_DIR | AM_HID | AM_SYS)) && IsSetFile(FileInfo.fname) &&
		    strlen(FileInfo.fname) < sizeof(m_SetFiles[0]))
		{
			size_t i = m_nSets++;
			for (; i > 0 && strcasecmp(m_SetFiles[i - 1], FileInfo.fname) > 0; --i)
				strcpy(m_SetFiles[i], m_SetFiles[i - 1]);
			strcpy(m_SetFiles[i], FileInfo.fname);
		}
		Result = f_findnext(&Dir, &FileInfo);
	}
	if (bOpened)
		f_closedir(&Dir);

	m_pCore = new (std::nothrow) CGusCore(m_nSampleRate);
	if (!m_pCore || !m_pCore->Initialize())
	{
		m_pInitError = "Out of memory";
		return false;
	}
	m_pCore->SetVoices(static_cast<unsigned>(Utility::Clamp(pConfig->GUSVoices, 14, 32)));
	m_pCore->SetInterWave(pConfig->GUSInterWave);

	if (m_nSets == 0)
	{
		m_pInitError = "Missing GUS patches";
		LOGWARN("No patch set config (*.cfg / ultrasnd.ini) with GUS patches in %s, see README_ACRSynth.md (GUS)",
		        m_Directory);
		return false;
	}

	// Výchozí je první sada (podle názvu), kterou jde načíst
	for (size_t i = 0; i < m_nSets; ++i)
		if (LoadSet(i))
			return true;

	m_pInitError = "Missing GUS patches";
	return false;
}

bool CGusSynth::LoadSet(size_t nIndex)
{
	const unsigned nStart = CTimer::GetClockTicks();
	CGusPatchSet* pSet = new (std::nothrow) CGusPatchSet();
	const char* pError = pSet ? pSet->Load(m_Directory, m_SetFiles[nIndex], ReadFile) : "out of memory";
	if (pError)
	{
		LOGWARN("%s/%s: %s (%u patches missing)", m_Directory, m_SetFiles[nIndex], pError,
		        pSet ? pSet->GetMissingCount() : 0);
		delete pSet;
		return false;
	}

	// Výměna sady pod zámkem: RAM čipu se vyprázdní, patche se nahrají podle potřeby
	m_Lock.Acquire();
	m_pCore->SetPatchSet(pSet);
	m_Lock.Release();

	LOGNOTE("%s: %u patches (%u missing), %u KB, %s %u voices at %u Hz, %u ms", m_SetFiles[nIndex], pSet->GetPatchCount(),
	        pSet->GetMissingCount(), static_cast<unsigned>(pSet->GetDataBytes() >> 10),
	        m_pCore->IsInterWave() ? "InterWave" : "GF1", m_pCore->GetVoices(), static_cast<unsigned>(m_pCore->GetChipRate()),
	        (CTimer::GetClockTicks() - nStart) / 1000);

	delete m_pSet;
	m_pSet = pSet;
	m_nSet = nIndex;
	return true;
}

// Čip GF1 / InterWave: RAM čipu se vyprázdní, patche se nahrají podle potřeby
void CGusSynth::SetChip(bool bInterWave)
{
	if (bInterWave == m_pCore->IsInterWave())
		return;
	m_Lock.Acquire();
	m_pCore->SetInterWave(bInterWave);
	m_Lock.Release();
	LOGNOTE("%s: %u voices at %u Hz", bInterWave ? "InterWave" : "GF1", m_pCore->GetVoices(),
	        static_cast<unsigned>(m_pCore->GetChipRate()));
}

void CGusSynth::HandleMIDIShortMessage(u32 nMessage)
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

void CGusSynth::HandleMIDISysExMessage(const u8* pData, size_t nSize)
{
	// GM reset, GS reset, master volume
	m_Lock.Acquire();
	m_pCore->SysEx(pData, nSize);
	m_nProgram = m_pCore->GetProgram(PresetChannel);
	m_Lock.Release();
}

bool CGusSynth::IsActive()
{
	return m_nSilentFrames < m_nSampleRate;
}

void CGusSynth::AllSoundOff()
{
	m_Lock.Acquire();
	m_pCore->AllSoundOff();
	m_Lock.Release();

	CSynthBase::AllSoundOff();
}

void CGusSynth::SetMasterVolume(u8 nVolume)
{
	m_Lock.Acquire();
	m_nVolume = Utility::Clamp(nVolume, static_cast<u8>(0), static_cast<u8>(100)) / 100.0f;
	m_Lock.Release();
}

size_t CGusSynth::Render(float* pOutBuffer, size_t nFrames)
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

size_t CGusSynth::Render(s16* pOutBuffer, size_t nFrames)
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

void CGusSynth::ReportStatus() const
{
	if (!m_pUI)
		return;

	char Preset[24], Text[48];
	GetPresetName(Preset, sizeof(Preset));
	snprintf(Text, sizeof(Text), "GUS %s", Preset);
	m_pUI->ShowSystemMessage(Text);
}

void CGusSynth::UpdateLCD(CLCD& LCD, unsigned int nTicks)
{
	if (m_bLoadReport)
	{
		LOGNOTE("Render load %u%% (max %u%%) with voices active, card RAM %u KB", m_nReportLoad, m_nReportMaxLoad,
		        m_pCore->GetRamUsedKB());
		m_bLoadReport = false;
	}

	const unsigned nColumns = LCD.GetType() == CLCD::TType::Graphical ? 21 : LCD.Width();
	char Text[48], Name[32];

	// Řádek 1 = číslo a název programu kanálu 1, řádek 2 = sada a hlasy
	GetPresetName(Name, sizeof(Name));
	snprintf(Text, sizeof(Text), "%03u %-*.*s", static_cast<unsigned>(m_nProgram) + 1, static_cast<int>(nColumns - 4),
	         static_cast<int>(nColumns - 4), Name);
	LCD.Print(Text, 0, 0, true, false);

	if (LCD.Height() < 2)
		return;
	GetVariantName(Name, sizeof(Name));
	snprintf(Text, sizeof(Text), "%-12.12s %2u/%-2u", Name, m_pCore->GetActiveVoices(), m_pCore->GetVoices());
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

size_t CGusSynth::GetVariantCount() const
{
	// Každá sada s GF1 a s InterWave
	return m_nSets * 2;
}

size_t CGusSynth::GetVariantIndex() const
{
	return m_nSet + (m_pCore && m_pCore->IsInterWave() ? m_nSets : 0);
}

void CGusSynth::GetVariantName(char* pBuffer, size_t nSize) const
{
	if (!nSize)
		return;
	// Název souboru bez přípony (freepats, ultrasnd), InterWave s "IW "
	const char* pName = m_nSets ? m_SetFiles[m_nSet] : "";
	const size_t nLength = strlen(pName);
	const int nShown = static_cast<int>(nLength >= 4 ? nLength - 4 : nLength);
	snprintf(pBuffer, nSize, "%s%.*s", m_pCore && m_pCore->IsInterWave() ? "IW " : "", nShown, pName);
}

bool CGusSynth::SetVariant(size_t nIndex)
{
	if (!m_pCore || nIndex >= GetVariantCount())
		return false;
	if (nIndex == GetVariantIndex())
		return true;
	// Načtení sady trvá (všechny patche ze SD karty); program kanálu 1 zůstane
	const size_t nSet = nIndex % m_nSets;
	const u8 nProgram = m_nProgram;
	if (nSet != m_nSet && !LoadSet(nSet))
		return false;
	SetChip(nIndex >= m_nSets);
	SetPreset(nProgram);
	return true;
}

size_t CGusSynth::GetPresetCount() const
{
	return m_pCore ? CGusCore::ProgramCount : 0;
}

size_t CGusSynth::GetPresetIndex() const
{
	return m_nProgram;
}

void CGusSynth::GetPresetName(char* pBuffer, size_t nSize) const
{
	if (nSize)
		snprintf(pBuffer, nSize, "%s", m_pCore ? CGusCore::GetProgramName(m_nProgram) : "");
}

bool CGusSynth::SetPreset(size_t nIndex)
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
