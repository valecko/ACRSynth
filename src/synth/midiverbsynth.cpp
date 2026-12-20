//
// midiverbsynth.cpp
//
// mt32-pi - A baremetal MIDI synthesizer for Raspberry Pi
// Copyright (C) 2020-2023 Dale Whinham <daleyo@gmail.com>
//
// ACRSynth: MIDIverb engine (MAME DSP + built-in source), see midiverbsynth.h
// and src/synth/midiverb/.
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
#include "synth/midiverb/midiverbcore.h"
#include "synth/midiverbsynth.h"
#include "utility.h"

LOGMODULE("midiverb");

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

	// Sady ROM mikrokódu (ROM_START v MAME). MIDIverb: 27256 (32 KB, použitá horní
	// polovina – A14 na VCC) nebo 27128 (16 KB) se stejným štítkem; MIDIFEX: 27128.
	struct TRomFile
	{
		const char* pName;   // název sady (varianta)
		const char* pKey;    // hodnota klíče variant v mt32-pi.cfg
		const char* pFile;   // soubor v MAME
		u32 nCRC32;          // CRC celého souboru v MAME
	};

	const TRomFile RomFiles[] = {
		{"MIDIverb", "midiverb", "mvobj_2-6-86.u51", 0x1aa25250},
		{"MIDIFEX", "midifex", "midifex_7-17-86.u51", 0x098cc1b4},
	};

	u32 CRC32(const u8* pData, size_t nSize)
	{
		u32 nCRC = 0xFFFFFFFF;
		for (size_t i = 0; i < nSize; ++i)
		{
			nCRC ^= pData[i];
			for (int b = 0; b < 8; ++b)
				nCRC = (nCRC >> 1) ^ (0xEDB88320 & (0 - (nCRC & 1)));
		}
		return ~nCRC;
	}
}

CMidiverbSynth::CMidiverbSynth(unsigned nSampleRate)
	: CSynthBase(nSampleRate),
	  m_pCore(nullptr),
	  m_Sets{},
	  m_nSetCount(0),
	  m_nSet(0),
	  m_nGain(1.0f),
	  m_nVolume(1.0f),
	  m_nSilentFrames(0),
	  m_nInputPeak(0.0f),
	  m_nLoadMicros(0),
	  m_nLoadFrames(0),
	  m_nMaxLoadPercent(0),
	  m_bLoadReport(false),
	  m_nReportLoad(0),
	  m_nReportMaxLoad(0)
{
}

CMidiverbSynth::~CMidiverbSynth()
{
	delete m_pCore;
	for (TRomSet& Set : m_Sets)
		delete[] Set.pMicrocode;
}

bool CMidiverbSynth::Initialize()
{
	const CConfig* const pConfig = CConfig::Get();
	m_nGain = pConfig->MidiverbGain;

	m_pCore = new (std::nothrow) CMidiverbCore(m_nSampleRate);
	if (!m_pCore)
	{
		m_pInitError = "Out of memory";
		return false;
	}

	// path: složka na SD kartě (bez "SD:"), nebo celá cesta se svazkem
	const char* pPath = pConfig->MidiverbPath;
	char Directory[64];
	snprintf(Directory, sizeof(Directory), strchr(pPath, ':') ? "%s" : "SD:%s", pPath);
	for (unsigned r = 0; r < sizeof(RomFiles) / sizeof(RomFiles[0]); ++r)
		LoadRom(Directory, r);
	if (!m_nSetCount)
	{
		m_pInitError = "Missing MIDIverb ROM";
		LOGWARN("No DSP microcode ROM in %s, see midiverb/README.txt", Directory);
		return false;
	}

	// variant: midiverb / midifex (když sada chybí, první načtená)
	const char* pVariant = pConfig->MidiverbVariant;
	m_nSet = 0;
	for (unsigned s = 0; s < m_nSetCount; ++s)
		if (!strcmp(m_Sets[s].pKey, pVariant))
			m_nSet = s;
	m_pCore->SetMicrocode(m_Sets[m_nSet].pMicrocode);

	m_pCore->SetProgram(static_cast<unsigned>(Utility::Clamp(pConfig->MidiverbProgram, 1, 63) - 1));
	m_pCore->SetSource(static_cast<unsigned>(Utility::Clamp(pConfig->MidiverbSource, 0, static_cast<int>(CMidiverbCore::NumSources) - 1)));
	m_pCore->SetMix(Utility::Clamp(pConfig->MidiverbMix, 0, 100) / 100.0f);
	return true;
}

bool CMidiverbSynth::LoadRom(const char* pDirectory, unsigned nRom)
{
	const TRomFile& File = RomFiles[nRom];
	char Path[128];
	snprintf(Path, sizeof(Path), "%s/%s", pDirectory, File.pFile);

	FIL Fil;
	if (f_open(&Fil, Path, FA_READ | FA_OPEN_EXISTING) != FR_OK)
	{
		LOGNOTE("%s: not found (%s set not available)", File.pFile, File.pName);
		return false;
	}

	// 32 KB (27256) nebo 16 KB (27128); použitých je vždy posledních 16 KB
	const FSIZE_t nSize = f_size(&Fil);
	u8* const pData = new (std::nothrow) u8[0x8000];
	UINT nRead = 0;
	const bool bOk = pData && (nSize == 0x8000 || nSize == 0x4000) &&
	                 f_read(&Fil, pData, static_cast<UINT>(nSize), &nRead) == FR_OK && nRead == nSize;
	f_close(&Fil);
	if (!bOk)
	{
		LOGWARN("%s: not 16 or 32 KB or read error", File.pFile);
		delete[] pData;
		return false;
	}

	const u32 nCRC = CRC32(pData, nRead);
	if (nCRC != File.nCRC32)
		LOGWARN("%s: CRC32 %08x, expected %08x (used anyway)", File.pFile, nCRC, File.nCRC32);
	if (nRead == 0x8000)
		memmove(pData, pData + 0x4000, 0x4000);

	m_Sets[m_nSetCount].pName = File.pName;
	m_Sets[m_nSetCount].pKey = File.pKey;
	m_Sets[m_nSetCount].pMicrocode = pData;
	++m_nSetCount;
	LOGNOTE("%s microcode loaded from %s", File.pName, Path);
	return true;
}

void CMidiverbSynth::HandleMIDIShortMessage(u32 nMessage)
{
	const u8 nStatus = nMessage & 0xFF;

	m_Lock.Acquire();
	m_pCore->ShortMessage(nMessage);
	m_Lock.Release();

	if (nStatus >= 0x80 && nStatus < 0xF0)
		CSynthBase::HandleMIDIShortMessage(nMessage);
}

void CMidiverbSynth::HandleMIDISysExMessage(const u8* pData, size_t nSize)
{
	// GM / GS reset: výchozí ovladače a zastavení hlasů
	static const u8 GMReset[] = {0xF0, 0x7E, 0x7F, 0x09, 0x01, 0xF7};
	static const u8 GSReset[] = {0xF0, 0x41, 0x10, 0x42, 0x12, 0x40, 0x00, 0x7F, 0x00, 0x41, 0xF7};
	if ((nSize == sizeof(GMReset) && !memcmp(pData, GMReset, nSize)) ||
	    (nSize == sizeof(GSReset) && !memcmp(pData, GSReset, nSize)))
	{
		m_Lock.Acquire();
		m_pCore->ShortMessage(0xFF);
		m_Lock.Release();
	}
}

bool CMidiverbSynth::IsActive()
{
	return m_nSilentFrames < m_nSampleRate;
}

void CMidiverbSynth::AllSoundOff()
{
	m_Lock.Acquire();
	m_pCore->AllSoundOff();
	m_Lock.Release();

	CSynthBase::AllSoundOff();
}

void CMidiverbSynth::SetMasterVolume(u8 nVolume)
{
	m_Lock.Acquire();
	m_nVolume = Utility::Clamp(nVolume, static_cast<u8>(0), static_cast<u8>(100)) / 100.0f;
	m_Lock.Release();
}

size_t CMidiverbSynth::Render(float* pOutBuffer, size_t nFrames)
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
	const float nInputPeak = m_pCore->GetFx().TakeInputPeak();
	if (nInputPeak > m_nInputPeak)
		m_nInputPeak = nInputPeak;

	if (nPeak > SilenceThreshold)
		m_nSilentFrames = 0;
	else if (m_nSilentFrames < m_nSampleRate)
		m_nSilentFrames += nFrames;

	// Zátěž: DSP běží pořád (dozvuk), měří se všechny bloky
	m_nLoadMicros += nMicros;
	m_nLoadFrames += nFrames;
	const unsigned nBlockPercent = static_cast<unsigned>(100.0f * nMicros * m_nSampleRate / (1000000.0f * nFrames));
	m_nMaxLoadPercent = Utility::Max(m_nMaxLoadPercent, nBlockPercent);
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

size_t CMidiverbSynth::Render(s16* pOutBuffer, size_t nFrames)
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

void CMidiverbSynth::ReportStatus() const
{
	if (!m_pUI)
		return;

	char Preset[48], Text[64];
	GetPresetName(Preset, sizeof(Preset));
	snprintf(Text, sizeof(Text), "%s %s", m_Sets[m_nSet].pName, Preset);
	m_pUI->ShowSystemMessage(Text);
}

void CMidiverbSynth::UpdateLCD(CLCD& LCD, unsigned int nTicks)
{
	if (m_bLoadReport)
	{
		LOGNOTE("Render load %u%% (max %u%%)", m_nReportLoad, m_nReportMaxLoad);
		m_bLoadReport = false;
	}

	const unsigned nColumns = LCD.GetType() == CLCD::TType::Graphical ? 21 : LCD.Width();
	char Text[64], Name[48];

	// Řádek 1 = program, řádek 2 = zdroj, mix, hlasy a přebuzení vstupu ADC
	GetPresetName(Name, sizeof(Name));
	snprintf(Text, sizeof(Text), "%-*.*s", static_cast<int>(nColumns - 2), static_cast<int>(nColumns - 2), Name);
	LCD.Print(Text, 0, 0, true, false);

	if (LCD.Height() < 2)
		return;
	const bool bClip = m_nInputPeak >= CMidiverbDSP::DacMaxVolts;
	m_nInputPeak = 0.0f;
	snprintf(Text, sizeof(Text), "%-5s mix%3u%% %u/8%s", CMidiverbCore::GetSourceName(m_pCore->GetSource()),
	         static_cast<unsigned>(m_pCore->GetMix() * 100.0f + 0.5f), m_pCore->GetActiveVoices(), bClip ? " CLIP" : "");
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

size_t CMidiverbSynth::GetVariantCount() const
{
	return m_nSetCount;
}

size_t CMidiverbSynth::GetVariantIndex() const
{
	return m_nSet;
}

void CMidiverbSynth::GetVariantName(char* pBuffer, size_t nSize) const
{
	if (nSize)
		snprintf(pBuffer, nSize, "%s", m_nSet < m_nSetCount ? m_Sets[m_nSet].pName : "");
}

bool CMidiverbSynth::SetVariant(size_t nIndex)
{
	if (!m_pCore || nIndex >= m_nSetCount)
		return false;
	m_Lock.Acquire();
	m_nSet = static_cast<unsigned>(nIndex);
	m_pCore->SetMicrocode(m_Sets[m_nSet].pMicrocode);
	m_Lock.Release();
	return true;
}

size_t CMidiverbSynth::GetPresetCount() const
{
	return m_pCore ? CMidiverbCore::NumPrograms : 0;
}

size_t CMidiverbSynth::GetPresetIndex() const
{
	return m_pCore ? m_pCore->GetProgram() : 0;
}

void CMidiverbSynth::GetPresetName(char* pBuffer, size_t nSize) const
{
	// Názvy programů z manuálu zatím nejsou (docs/TODO_MIDIVERB.md), jen číslo jako na displeji
	if (nSize)
		snprintf(pBuffer, nSize, "Program %02u", m_pCore ? m_pCore->GetProgram() + 1 : 0);
}

bool CMidiverbSynth::SetPreset(size_t nIndex)
{
	if (!m_pCore || nIndex >= CMidiverbCore::NumPrograms)
		return false;
	m_Lock.Acquire();
	m_pCore->SetProgram(static_cast<unsigned>(nIndex));
	m_Lock.Release();
	return true;
}
