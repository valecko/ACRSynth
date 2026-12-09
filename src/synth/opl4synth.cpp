//
// opl4synth.cpp
//
// mt32-pi - A baremetal MIDI synthesizer for Raspberry Pi
// Copyright (C) 2020-2023 Dale Whinham <daleyo@gmail.com>
//
// ACRSynth: Yamaha OPL4 (YMF278B + YRW801) General MIDI engine (GM player
// ported from 86Box midi_opl4.c, chip ymfm, user-provided wavetable ROM).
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
#include "synth/opl4/opl4core.h"
#include "synth/opl4synth.h"
#include "utility.h"

LOGMODULE("opl4");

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

	// Soubor ve složce rom_path (název jako v 86Boxu: roms/sound/yamaha/yrw801.rom)
	const char* const RomFile = "yrw801.rom";

	// Celý soubor do nového bufferu (nullptr, když chybí nebo nejde přečíst)
	u8* LoadFile(const char* pDirectory, const char* pName, size_t& nSize)
	{
		char Path[128];
		snprintf(Path, sizeof(Path), "%s/%s", pDirectory, pName);

		nSize = 0;
		FIL File;
		if (f_open(&File, Path, FA_READ | FA_OPEN_EXISTING) != FR_OK)
			return nullptr;

		nSize = f_size(&File);
		u8* pData = new (std::nothrow) u8[nSize ? nSize : 1];
		UINT nRead = 0;
		const bool bOk = pData && f_read(&File, pData, nSize, &nRead) == FR_OK && nRead == nSize;
		f_close(&File);

		if (!bOk)
		{
			LOGWARN("Cannot read '%s'", Path);
			delete[] pData;
			nSize = 0;
			return nullptr;
		}
		return pData;
	}
}

COPL4Synth::COPL4Synth(unsigned nSampleRate)
	: CSynthBase(nSampleRate),
	  m_pCore(nullptr),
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

COPL4Synth::~COPL4Synth()
{
	delete m_pCore;
}

bool COPL4Synth::Initialize()
{
	const CConfig* const pConfig = CConfig::Get();
	m_nGain = pConfig->OPL4Gain;

	// rom_path: složka na SD kartě (bez "SD:"), nebo celá cesta se svazkem
	char Directory[64];
	const char* pRomPath = pConfig->OPL4RomPath;
	snprintf(Directory, sizeof(Directory), strchr(pRomPath, ':') ? "%s" : "SD:%s", pRomPath);

	size_t nRomSize = 0;
	u8* pRom = LoadFile(Directory, RomFile, nRomSize);

	bool bResult = false;
	if (!pRom)
	{
		m_pInitError = "Missing yrw801.rom";
		LOGWARN("%s/%s needed (YRW801 ROM, 2 MB), see README_ACRSynth.md (OPL4)", Directory, RomFile);
	}
	else if (nRomSize != COPL4Core::RomSize)
	{
		m_pInitError = "yrw801.rom: bad size";
		LOGWARN("%s/%s has %u bytes, expected %u", Directory, RomFile, static_cast<unsigned>(nRomSize),
		        static_cast<unsigned>(COPL4Core::RomSize));
	}
	else
	{
		m_pCore = new (std::nothrow) COPL4Core(m_nSampleRate);
		if (m_pCore && m_pCore->Start(pRom, nRomSize))
		{
			LOGNOTE("YMF278B with %s from %s, %u voices", RomFile, Directory, COPL4Core::Voices);
			bResult = true;
		}
		else
		{
			m_pInitError = "Out of memory";
			LOGWARN("Start failed (out of memory?)");
			delete m_pCore;
			m_pCore = nullptr;
		}
	}

	delete[] pRom;
	return bResult;
}

void COPL4Synth::HandleMIDIShortMessage(u32 nMessage)
{
	const u8 nStatus = nMessage & 0xFF;

	// System reset: reset kanálů jako v 86Boxu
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

void COPL4Synth::HandleMIDISysExMessage(const u8* pData, size_t nSize)
{
	// GM reset, XG system on, master volume a XG master tune (jako v 86Boxu)
	m_Lock.Acquire();
	m_pCore->SysEx(pData, nSize);
	m_nProgram = m_pCore->GetProgram(PresetChannel);
	m_Lock.Release();
}

bool COPL4Synth::IsActive()
{
	return m_nSilentFrames < m_nSampleRate;
}

void COPL4Synth::AllSoundOff()
{
	m_Lock.Acquire();
	m_pCore->AllSoundOff();
	m_Lock.Release();

	CSynthBase::AllSoundOff();
}

void COPL4Synth::SetMasterVolume(u8 nVolume)
{
	m_Lock.Acquire();
	m_nVolume = Utility::Clamp(nVolume, static_cast<u8>(0), static_cast<u8>(100)) / 100.0f;
	m_Lock.Release();
}

size_t COPL4Synth::Render(float* pOutBuffer, size_t nFrames)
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

	// Zátěž: čip běží pořád (i v tichu), počítá se tedy každý blok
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

size_t COPL4Synth::Render(s16* pOutBuffer, size_t nFrames)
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

void COPL4Synth::ReportStatus() const
{
	if (!m_pUI)
		return;

	char Preset[24], Text[48];
	GetPresetName(Preset, sizeof(Preset));
	snprintf(Text, sizeof(Text), "OPL4 %s", Preset);
	m_pUI->ShowSystemMessage(Text);
}

void COPL4Synth::UpdateLCD(CLCD& LCD, unsigned int nTicks)
{
	if (m_bLoadReport)
	{
		LOGNOTE("Render load %u%% (max %u%%)", m_nReportLoad, m_nReportMaxLoad);
		m_bLoadReport = false;
	}

	const unsigned nColumns = LCD.GetType() == CLCD::TType::Graphical ? 21 : LCD.Width();
	char Text[48], Preset[24];

	// Řádek 1 = číslo a název programu kanálu 1, řádek 2 = čip a hlasy, vpravo úroveň výstupu
	GetPresetName(Preset, sizeof(Preset));
	snprintf(Text, sizeof(Text), "%03u %-*.*s", static_cast<unsigned>(m_nProgram) + 1, static_cast<int>(nColumns - 4),
	         static_cast<int>(nColumns - 4), Preset);
	LCD.Print(Text, 0, 0, true, false);

	if (LCD.Height() < 2)
		return;
	snprintf(Text, sizeof(Text), "OPL4 YRW801 %2u/%-2u", m_pCore->GetActiveVoices(), COPL4Core::Voices);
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

size_t COPL4Synth::GetPresetCount() const
{
	return m_pCore ? COPL4Core::ProgramCount : 0;
}

size_t COPL4Synth::GetPresetIndex() const
{
	return m_nProgram;
}

void COPL4Synth::GetPresetName(char* pBuffer, size_t nSize) const
{
	if (nSize)
		snprintf(pBuffer, nSize, "%s", m_pCore ? COPL4Core::GetProgramName(m_nProgram) : "");
}

bool COPL4Synth::SetPreset(size_t nIndex)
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
