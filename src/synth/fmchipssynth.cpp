//
// fmchipssynth.cpp
//
// mt32-pi - A baremetal MIDI synthesizer for Raspberry Pi
// Copyright (C) 2020-2023 Dale Whinham <daleyo@gmail.com>
//
// ACRSynth: FM Chips engine – Yamaha FM chips emulated by ymfm with a MIDI
// layer (CFMChipsCore, src/synth/fmchips/fmchipscore.cpp).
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
#include <new>

#include "config.h"
#include "lcd/ui.h"
#include "synth/fmchips/fmchipscore.h"
#include "synth/fmchipssynth.h"
#include "utility.h"

LOGMODULE("fmchips");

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

	// Vnitřní ROM rytmu YM2608 (název jako v 86Boxu / MAME); není volně šiřitelná,
	// uživatel ji nahraje sám. Bez ní hraje YM2608 bicí z FM + šumu SSG.
	const char* const RhythmRomPath = "SD:fmchips/ym2608_adpcm_rom.bin";

	void LoadRhythmRom(CFMChipsCore& Core)
	{
		FIL File;
		if (f_open(&File, RhythmRomPath, FA_READ | FA_OPEN_EXISTING) != FR_OK)
		{
			LOGNOTE("No %s, YM2608 drums use FM + SSG", RhythmRomPath);
			return;
		}

		const size_t nSize = f_size(&File);
		u8* pData = nSize == CFMChipsCore::RhythmRomSize ? new (std::nothrow) u8[nSize] : nullptr;
		UINT nRead = 0;
		const bool bOk = pData && f_read(&File, pData, nSize, &nRead) == FR_OK && nRead == nSize;
		f_close(&File);

		if (bOk && Core.LoadRhythmRom(pData, nSize))
		{
			const u32 nCrc = CFMChipsCore::Crc32(pData, nSize);
			if (nCrc == CFMChipsCore::RhythmRomCrc)
				LOGNOTE("YM2608 rhythm ROM loaded");
			else
				LOGWARN("YM2608 rhythm ROM loaded, unknown CRC32 %08X (expected %08X)", nCrc, CFMChipsCore::RhythmRomCrc);
		}
		else
			LOGWARN("Cannot use %s (%u bytes, expected %u)", RhythmRomPath, static_cast<unsigned>(nSize),
			        static_cast<unsigned>(CFMChipsCore::RhythmRomSize));
		delete[] pData;
	}

	// Own ADPCM-A drum set of the YM2610 (tests/fmchips/wav2adpcma.py); without it the
	// YM2610 uses the YM2608 rhythm ROM above, without both FM + SSG drums.
	const char* const AdpcmASetPath = "SD:fmchips/ym2610_adpcma.bin";

	void LoadAdpcmASet(CFMChipsCore& Core)
	{
		FIL File;
		if (f_open(&File, AdpcmASetPath, FA_READ | FA_OPEN_EXISTING) != FR_OK)
		{
			LOGNOTE("No %s, YM2610 drums %s", AdpcmASetPath,
			        Core.HasAdpcmASet() ? "use the YM2608 rhythm ROM" : "use FM + SSG");
			return;
		}

		const size_t nSize = f_size(&File);
		u8* pData = nSize <= CFMChipsCore::AdpcmAMaxSize ? new (std::nothrow) u8[nSize] : nullptr;
		UINT nRead = 0;
		const bool bOk = pData && f_read(&File, pData, nSize, &nRead) == FR_OK && nRead == nSize;
		f_close(&File);

		if (bOk && Core.LoadAdpcmASet(pData, nSize))
			LOGNOTE("YM2610 ADPCM-A drum set loaded (%u bytes)", static_cast<unsigned>(nSize));
		else
			LOGWARN("Cannot use %s (%u bytes, bad header or too large)", AdpcmASetPath, static_cast<unsigned>(nSize));
		delete[] pData;
	}
}

CFMChipsSynth::CFMChipsSynth(unsigned nSampleRate)
	: CSynthBase(nSampleRate),
	  m_pCore(nullptr),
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

CFMChipsSynth::~CFMChipsSynth()
{
	delete m_pCore;
}

bool CFMChipsSynth::Initialize()
{
	const CConfig* const pConfig = CConfig::Get();
	m_nGain = pConfig->FMChipsGain;

	const char* pChip = pConfig->FMChipsChip;
	int nChip = CFMChipsCore::FindChip(pChip);
	if (nChip < 0)
	{
		LOGWARN("Unknown chip '%s', using %s", pChip, CFMChipsCore::GetChipName(0));
		nChip = 0;
	}

	m_pCore = new (std::nothrow) CFMChipsCore(m_nSampleRate);
	if (m_pCore)
	{
		LoadRhythmRom(*m_pCore);
		LoadAdpcmASet(*m_pCore);
	}
	if (!m_pCore || !m_pCore->SetChip(static_cast<unsigned>(nChip)))
	{
		m_pInitError = "Out of memory";
		LOGWARN("Start failed (out of memory?)");
		delete m_pCore;
		m_pCore = nullptr;
		return false;
	}

	LOGNOTE("%s, %u channels, %u presets", CFMChipsCore::GetChipName(m_pCore->GetChip()), m_pCore->GetChannelCount(),
	        m_pCore->GetPresetCount());
	return true;
}

void CFMChipsSynth::HandleMIDIShortMessage(u32 nMessage)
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

void CFMChipsSynth::HandleMIDISysExMessage(const u8* pData, size_t nSize)
{
	// čipy nemají SysEx (přepnutí čipu: tlačítka, viz README_ACRSynth.md)
	(void)pData;
	(void)nSize;
}

bool CFMChipsSynth::IsActive()
{
	return m_nSilentFrames < m_nSampleRate;
}

void CFMChipsSynth::AllSoundOff()
{
	m_Lock.Acquire();
	m_pCore->AllSoundOff();
	m_Lock.Release();

	CSynthBase::AllSoundOff();
}

void CFMChipsSynth::SetMasterVolume(u8 nVolume)
{
	m_Lock.Acquire();
	m_nVolume = Utility::Clamp(nVolume, static_cast<u8>(0), static_cast<u8>(100)) / 100.0f;
	m_Lock.Release();
}

size_t CFMChipsSynth::Render(float* pOutBuffer, size_t nFrames)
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

size_t CFMChipsSynth::Render(s16* pOutBuffer, size_t nFrames)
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

void CFMChipsSynth::ReportStatus() const
{
	if (!m_pUI)
		return;

	char Preset[24], Text[48];
	GetPresetName(Preset, sizeof(Preset));
	snprintf(Text, sizeof(Text), "%s %s", CFMChipsCore::GetChipName(m_pCore->GetChip()), Preset);
	m_pUI->ShowSystemMessage(Text);
}

void CFMChipsSynth::UpdateLCD(CLCD& LCD, unsigned int nTicks)
{
	if (m_bLoadReport)
	{
		LOGNOTE("Render load %u%% (max %u%%)", m_nReportLoad, m_nReportMaxLoad);
		m_bLoadReport = false;
	}

	const unsigned nColumns = LCD.GetType() == CLCD::TType::Graphical ? 21 : LCD.Width();
	char Text[48], Preset[24];

	// Řádek 1 = číslo a název nástroje kanálu 1, řádek 2 = čip a znějící kanály, vpravo úroveň
	GetPresetName(Preset, sizeof(Preset));
	snprintf(Text, sizeof(Text), "%02u %-*.*s", static_cast<unsigned>(GetPresetIndex()) + 1, static_cast<int>(nColumns - 3),
	         static_cast<int>(nColumns - 3), Preset);
	LCD.Print(Text, 0, 0, true, false);

	if (LCD.Height() < 2)
		return;
	snprintf(Text, sizeof(Text), "%-12s %u/%u", CFMChipsCore::GetChipName(m_pCore->GetChip()), m_pCore->GetActiveChannels(),
	         m_pCore->GetChannelCount());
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

// Bicí YM2608 (a YM2610 bez vlastní sady) potřebují ROM rytmu, jinak hrají FM + SSG
const char* CFMChipsSynth::GetOptionalRomNote(const char*& pNeed) const
{
	pNeed = nullptr;
	if (!m_pCore || m_pCore->HasRhythmRom())
		return nullptr;
	const unsigned nChip = m_pCore->GetChip();
	if (nChip != CFMChipsCore::YM2608 && !(nChip == CFMChipsCore::YM2610 && !m_pCore->HasAdpcmASet()))
		return nullptr;
	pNeed = "ROM -> fmchips/";
	return "No YM2608 rhythm ROM";
}

size_t CFMChipsSynth::GetVariantCount() const
{
	return m_pCore ? static_cast<size_t>(CFMChipsCore::ChipCount) : 0;
}

size_t CFMChipsSynth::GetVariantIndex() const
{
	return m_pCore ? m_pCore->GetChip() : 0;
}

void CFMChipsSynth::GetVariantName(char* pBuffer, size_t nSize) const
{
	if (nSize)
		snprintf(pBuffer, nSize, "%s", m_pCore ? CFMChipsCore::GetChipName(m_pCore->GetChip()) : "");
}

bool CFMChipsSynth::SetVariant(size_t nIndex)
{
	if (!m_pCore || nIndex >= GetVariantCount())
		return false;

	m_Lock.Acquire();
	const bool bResult = m_pCore->SetChip(static_cast<unsigned>(nIndex));
	m_Lock.Release();

	if (bResult)
		LOGNOTE("%s, %u channels, %u presets", CFMChipsCore::GetChipName(m_pCore->GetChip()), m_pCore->GetChannelCount(),
		        m_pCore->GetPresetCount());
	return bResult;
}

size_t CFMChipsSynth::GetPresetCount() const
{
	return m_pCore ? m_pCore->GetPresetCount() : 0;
}

size_t CFMChipsSynth::GetPresetIndex() const
{
	return m_pCore ? m_pCore->GetProgram(PresetChannel) : 0;
}

void CFMChipsSynth::GetPresetName(char* pBuffer, size_t nSize) const
{
	if (nSize)
		snprintf(pBuffer, nSize, "%s", m_pCore ? m_pCore->GetPresetName(m_pCore->GetProgram(PresetChannel)) : "");
}

bool CFMChipsSynth::SetPreset(size_t nIndex)
{
	if (!m_pCore || nIndex >= GetPresetCount())
		return false;

	m_Lock.Acquire();
	m_pCore->SetProgram(PresetChannel, static_cast<unsigned>(nIndex));
	m_Lock.Release();
	return true;
}
