//
// soundscapesynth.cpp
//
// mt32-pi - A baremetal MIDI synthesizer for Raspberry Pi
// Copyright (C) 2020-2023 Dale Whinham <daleyo@gmail.com>
//
// ACRSynth: Ensoniq SoundScape S-2000 engine (86Box board emulation, user-provided
// sample ROM and on-board processor code).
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
#include "synth/soundscapesynth.h"
#include "utility.h"

LOGMODULE("soundscape");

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

	// Soubory ve složce rom_path (názvy jako v 86Boxu a ovladači Ensoniq / ALSA)
	const char* const RomFile = "ensoniq.2m";
	const char* const BootFile = "scope.cod";
	const char* const CodeFiles[CSoundScapeCore::CodeFileCount] = {"sndscape.co0", "sndscape.co1", "sndscape.co2",
	                                                               "sndscape.co3", "sndscape.co4", "sndscape.cod"};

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

CSoundScapeSynth::CSoundScapeSynth(unsigned nSampleRate)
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

CSoundScapeSynth::~CSoundScapeSynth()
{
	delete m_pCore;
}

bool CSoundScapeSynth::Initialize()
{
	const CConfig* const pConfig = CConfig::Get();
	m_nGain = pConfig->SoundScapeGain;

	// rom_path: složka na SD kartě (bez "SD:"), nebo celá cesta se svazkem
	char Directory[64];
	const char* pRomPath = pConfig->SoundScapeRomPath;
	snprintf(Directory, sizeof(Directory), strchr(pRomPath, ':') ? "%s" : "SD:%s", pRomPath);

	size_t nRomSize = 0, nBootSize = 0;
	u8* pRom = LoadFile(Directory, RomFile, nRomSize);
	u8* pBoot = LoadFile(Directory, BootFile, nBootSize);
	u8* pCodes[CSoundScapeCore::CodeFileCount] = {};
	size_t nCodeSizes[CSoundScapeCore::CodeFileCount] = {};
	bool bAnyCode = false;
	for (size_t i = 0; i < CSoundScapeCore::CodeFileCount; ++i)
	{
		pCodes[i] = LoadFile(Directory, CodeFiles[i], nCodeSizes[i]);
		bAnyCode |= pCodes[i] != nullptr;
	}

	bool bResult = false;
	if (!pRom || !bAnyCode)
	{
		m_pInitError = !pRom ? "Missing ensoniq.2m" : "Missing SNDSCAPE.CO?";
		LOGWARN("%s/%s and sndscape.co? (or sndscape.cod) needed, see README_ACRSynth.md (SoundScape)", Directory,
		        RomFile);
	}
	else
	{
		m_pCore = new (std::nothrow) CSoundScapeCore(m_nSampleRate);
		if (m_pCore)
		{
			const unsigned nStart = CTimer::GetClockTicks();
			const CSoundScapeCore::TStartResult Result =
				m_pCore->Start(pRom, nRomSize, pBoot, nBootSize, pCodes, nCodeSizes);
			const unsigned nMillis = (CTimer::GetClockTicks() - nStart) / 1000;

			if (Result == CSoundScapeCore::TStartResult::OK)
			{
				LOGNOTE("Running %s (code version %d) from %s, %u voices at %u Hz, boot %u ms",
				        CodeFiles[m_pCore->GetCodeFile()], m_pCore->GetCodeVersion(), Directory,
				        m_pCore->GetActiveVoices(), m_pCore->GetNativeSampleRate(), nMillis);
				if (!m_pCore->HostCommandsAccepted() || !m_pCore->MPUAcknowledged())
					LOGWARN("Firmware did not acknowledge %s", !m_pCore->HostCommandsAccepted() ? "the MIDI volume" : "MPU-401 reset");
				bResult = true;
			}
			else
			{
				m_pInitError = "Firmware start failed";
				LOGWARN("Start failed: %s", CSoundScapeCore::GetStartError(Result));
				delete m_pCore;
				m_pCore = nullptr;
			}
		}
	}

	delete[] pRom;
	delete[] pBoot;
	for (u8* pCode : pCodes)
		delete[] pCode;
	return bResult;
}

void CSoundScapeSynth::HandleMIDIShortMessage(u32 nMessage)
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

	m_Lock.Acquire();
	m_pCore->ShortMessage(nMessage);
	m_Lock.Release();

	if (nStatus == (0xC0 | PresetChannel))
		m_nProgram = (nMessage >> 8) & 0x7F;

	CSynthBase::HandleMIDIShortMessage(nMessage);
}

void CSoundScapeSynth::HandleMIDISysExMessage(const u8* pData, size_t nSize)
{
	// GM reset apod. jdou přímo do firmwaru karty
	m_Lock.Acquire();
	m_pCore->SysEx(pData, nSize);
	m_Lock.Release();
}

bool CSoundScapeSynth::IsActive()
{
	return m_nSilentFrames < m_nSampleRate;
}

void CSoundScapeSynth::AllSoundOff()
{
	m_Lock.Acquire();
	m_pCore->AllNotesOff();
	m_Lock.Release();

	CSynthBase::AllSoundOff();
}

void CSoundScapeSynth::SetMasterVolume(u8 nVolume)
{
	m_Lock.Acquire();
	m_nVolume = Utility::Clamp(nVolume, static_cast<u8>(0), static_cast<u8>(100)) / 100.0f;
	m_Lock.Release();
}

size_t CSoundScapeSynth::Render(float* pOutBuffer, size_t nFrames)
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

	// Zátěž: emulace běží pořád (i v tichu), počítá se tedy každý blok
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

size_t CSoundScapeSynth::Render(s16* pOutBuffer, size_t nFrames)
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

void CSoundScapeSynth::ReportStatus() const
{
	if (!m_pUI)
		return;

	char Preset[24], Text[48];
	GetPresetName(Preset, sizeof(Preset));
	snprintf(Text, sizeof(Text), "SoundScape %s", Preset);
	m_pUI->ShowSystemMessage(Text);
}

void CSoundScapeSynth::UpdateLCD(CLCD& LCD, unsigned int nTicks)
{
	if (m_bLoadReport)
	{
		LOGNOTE("Render load %u%% (max %u%%)", m_nReportLoad, m_nReportMaxLoad);
		m_bLoadReport = false;
	}

	const unsigned nColumns = LCD.GetType() == CLCD::TType::Graphical ? 21 : LCD.Width();
	char Text[48], Preset[24];

	// Řádek 1 = číslo a název programu kanálu 1, řádek 2 = karta, vpravo úroveň výstupu
	GetPresetName(Preset, sizeof(Preset));
	snprintf(Text, sizeof(Text), "%03u %-*.*s", static_cast<unsigned>(m_nProgram) + 1, static_cast<int>(nColumns - 4),
	         static_cast<int>(nColumns - 4), Preset);
	LCD.Print(Text, 0, 0, true, false);

	if (LCD.Height() < 2)
		return;
	snprintf(Text, sizeof(Text), "%-18s", "SoundScape S-2000");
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

size_t CSoundScapeSynth::GetPresetCount() const
{
	return m_pCore ? CSoundScapeCore::ProgramCount : 0;
}

size_t CSoundScapeSynth::GetPresetIndex() const
{
	return m_nProgram;
}

void CSoundScapeSynth::GetPresetName(char* pBuffer, size_t nSize) const
{
	if (nSize)
		snprintf(pBuffer, nSize, "%s", m_pCore ? CSoundScapeCore::GetProgramName(m_nProgram) : "");
}

bool CSoundScapeSynth::SetPreset(size_t nIndex)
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
