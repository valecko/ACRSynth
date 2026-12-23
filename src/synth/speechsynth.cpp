//
// speechsynth.cpp
//
// mt32-pi - A baremetal MIDI synthesizer for Raspberry Pi
// Copyright (C) 2020-2023 Dale Whinham <daleyo@gmail.com>
//
// ACRSynth: Speech engine (singing speech chips), see speechsynth.h and
// src/synth/speech/.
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
#include "synth/speech/speechcore.h"
#include "synth/speechsynth.h"
#include "utility.h"

LOGMODULE("speech");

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

	// CRC-32 (IEEE) pro kontrolu ROM
	u32 CRC32(const u8* pData, size_t nSize)
	{
		u32 nCRC = 0xFFFFFFFFu;
		for (size_t i = 0; i < nSize; ++i)
		{
			nCRC ^= pData[i];
			for (int b = 0; b < 8; ++b)
				nCRC = (nCRC >> 1) ^ (0xEDB88320u & (0u - (nCRC & 1u)));
		}
		return ~nCRC;
	}

	const char* const NoteNames[12] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
}

CSpeechSynth::CSpeechSynth(unsigned nSampleRate)
	: CSynthBase(nSampleRate),
	  m_pCore(nullptr),
	  m_nVariant(0),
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

CSpeechSynth::~CSpeechSynth()
{
	delete m_pCore;
}

bool CSpeechSynth::LoadRom(const char* pDirectory, const char* pFile, size_t nSize, u32 nCRC, int nChip)
{
	char Path[96];
	snprintf(Path, sizeof(Path), "%s/%s", pDirectory, pFile);
	FIL File;
	if (f_open(&File, Path, FA_READ | FA_OPEN_EXISTING) != FR_OK)
	{
		LOGNOTE("%s not found, %s skipped", Path, CSpeechCore::GetChipName(static_cast<CSpeechCore::TChip>(nChip)));
		return false;
	}
	u8 Data[CSpeechCore::SP0256RomSize];
	UINT nRead = 0;
	const bool bRead = f_size(&File) == nSize && f_read(&File, Data, nSize, &nRead) == FR_OK && nRead == nSize;
	f_close(&File);
	if (!bRead)
	{
		LOGWARN("%s: wrong size (expected %u bytes), skipped", Path, static_cast<unsigned>(nSize));
		return false;
	}
	const u32 nFileCRC = CRC32(Data, nSize);
	if (nFileCRC != nCRC)
		LOGWARN("%s: CRC32 %08x, expected %08x (other dump?)", Path, nFileCRC, nCRC);
	m_pCore->SetRom(static_cast<CSpeechCore::TChip>(nChip), Data, nSize);
	return true;
}

bool CSpeechSynth::Initialize()
{
	const CConfig* const pConfig = CConfig::Get();
	m_nGain = pConfig->SpeechGain;

	m_pCore = new (std::nothrow) CSpeechCore(m_nSampleRate);
	if (!m_pCore)
	{
		m_pInitError = "Out of memory";
		return false;
	}

	// ROM SP0256-AL2 a SC-01A ze složky path (bez nich se čip přeskočí)
	const char* pPath = pConfig->SpeechPath;
	char Directory[64];
	snprintf(Directory, sizeof(Directory), strchr(pPath, ':') ? "%s" : "SD:%s", pPath);
	LoadRom(Directory, "sp0256-al2.bin", CSpeechCore::SP0256RomSize, 0xB504AC15u, CSpeechCore::ChipSP0256);
	LoadRom(Directory, "sc01a.bin", CSpeechCore::VotraxRomSize, 0xFC416227u, CSpeechCore::ChipVotrax);

	for (int c = 0; c < CSpeechCore::ChipCount; ++c)
		if (m_pCore->IsChipAvailable(static_cast<CSpeechCore::TChip>(c)))
			m_Variants.push_back(c);

	// variant: 1-5 = čip podle čísla (SP0256, Votrax, TMS5220, TMS5100, MEA 8000), 0 = první dostupný
	const int nWanted = pConfig->SpeechVariant - 1;
	size_t nVariant = 0;
	for (size_t i = 0; i < m_Variants.size(); ++i)
		if (m_Variants[i] == nWanted)
			nVariant = i;
	if (m_Variants.empty() || !m_pCore->SetChip(static_cast<CSpeechCore::TChip>(m_Variants[nVariant])))
	{
		m_pInitError = "No speech chip";
		return false;
	}
	m_nVariant = nVariant;

	const int nChannel = pConfig->SpeechChannel;
	m_pCore->SetChannel(nChannel >= 1 && nChannel <= 16 ? nChannel - 1 : -1);
	m_pCore->SetPitchBendRange(Utility::Clamp(pConfig->SpeechPitchBendRange, 0, 24));
	m_pCore->SetPreset(static_cast<size_t>(Utility::Clamp(pConfig->SpeechPreset - 1, 0, static_cast<int>(CSpeechCore::GetPresetCount()) - 1)));

	LOGNOTE("%u chips available, %s", static_cast<unsigned>(m_Variants.size()), CSpeechCore::GetChipName(m_pCore->GetChip()));
	return true;
}

void CSpeechSynth::HandleMIDIShortMessage(u32 nMessage)
{
	const u8 nStatus = nMessage & 0xFF;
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

void CSpeechSynth::HandleMIDISysExMessage(const u8* pData, size_t nSize)
{
	// F0 7D 20 <fonémy SAM v ASCII> F7: vlastní text (preset "SysEx text")
	if (nSize < 5 || pData[0] != 0xF0 || pData[1] != 0x7D || pData[2] != 0x20 || pData[nSize - 1] != 0xF7)
		return;
	char Text[CSpeechCore::MaxTextLength + 1];
	const size_t nLength = Utility::Min(nSize - 4, CSpeechCore::MaxTextLength);
	for (size_t i = 0; i < nLength; ++i)
		Text[i] = static_cast<char>(pData[3 + i] & 0x7F);
	Text[nLength] = '\0';

	m_Lock.Acquire();
	const bool bOK = m_pCore->SetText(Text);
	m_Lock.Release();
	if (bOK)
		LOGNOTE("SysEx text: %s", Text);
	else
		LOGWARN("SysEx text rejected (unknown phoneme): %s", Text);
}

bool CSpeechSynth::IsActive()
{
	return m_nSilentFrames < m_nSampleRate;
}

void CSpeechSynth::AllSoundOff()
{
	m_Lock.Acquire();
	m_pCore->AllSoundOff();
	m_Lock.Release();

	CSynthBase::AllSoundOff();
}

void CSpeechSynth::SetMasterVolume(u8 nVolume)
{
	m_Lock.Acquire();
	m_nVolume = Utility::Clamp(nVolume, static_cast<u8>(0), static_cast<u8>(100)) / 100.0f;
	m_Lock.Release();
}

size_t CSpeechSynth::Render(float* pOutBuffer, size_t nFrames)
{
	m_Lock.Acquire();

	const bool bSounding = m_pCore->IsSounding();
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

	// Zátěž: měří se jen bloky, kdy čip mluví
	if (bSounding)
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

size_t CSpeechSynth::Render(s16* pOutBuffer, size_t nFrames)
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

void CSpeechSynth::ReportStatus() const
{
	if (!m_pUI)
		return;

	char Preset[48], Text[64];
	GetPresetName(Preset, sizeof(Preset));
	snprintf(Text, sizeof(Text), "Speech %s", Preset);
	m_pUI->ShowSystemMessage(Text);
}

void CSpeechSynth::UpdateLCD(CLCD& LCD, unsigned int nTicks)
{
	if (m_bLoadReport)
	{
		LOGNOTE("Render load %u%% (max %u%%) while speaking", m_nReportLoad, m_nReportMaxLoad);
		m_bLoadReport = false;
	}

	const unsigned nColumns = LCD.GetType() == CLCD::TType::Graphical ? 21 : LCD.Width();
	char Text[64], Name[48];

	// Řádek 1 = věta, řádek 2 = čip, slabika a nota
	GetPresetName(Name, sizeof(Name));
	snprintf(Text, sizeof(Text), "%-*.*s", static_cast<int>(nColumns - 2), static_cast<int>(nColumns - 2), Name);
	LCD.Print(Text, 0, 0, true, false);

	if (LCD.Height() < 2)
		return;
	char Note[8] = "";
	const int nNote = m_pCore->GetNote();
	if (nNote >= 0)
		snprintf(Note, sizeof(Note), "%s%d", NoteNames[nNote % 12], nNote / 12 - 1);
	GetVariantName(Name, sizeof(Name));
	snprintf(Text, sizeof(Text), "%-8.8s %-6.6s %-4s", Name, m_pCore->IsSpeakMode() ? "speak" : m_pCore->GetSyllableText(), Note);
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

// Čipy SP0256-AL2 a SC-01-A hrají jen s ROM (ostatní čipy ROM nepotřebují)
const char* CSpeechSynth::GetOptionalRomNote(const char*& pNeed) const
{
	pNeed = nullptr;
	if (!m_pCore)
		return nullptr;
	const bool bSP0256 = m_pCore->IsChipAvailable(CSpeechCore::ChipSP0256);
	const bool bVotrax = m_pCore->IsChipAvailable(CSpeechCore::ChipVotrax);
	if (bSP0256 && bVotrax)
		return nullptr;
	pNeed = "ROMs -> speech/";
	return !bSP0256 && !bVotrax ? "No SP0256/SC-01 ROM" : !bSP0256 ? "No SP0256-AL2 ROM" : "No SC-01-A ROM";
}

size_t CSpeechSynth::GetVariantCount() const
{
	return m_Variants.size();
}

size_t CSpeechSynth::GetVariantIndex() const
{
	return m_nVariant;
}

void CSpeechSynth::GetVariantName(char* pBuffer, size_t nSize) const
{
	if (nSize)
		snprintf(pBuffer, nSize, "%s",
		         m_nVariant < m_Variants.size() ? CSpeechCore::GetChipName(static_cast<CSpeechCore::TChip>(m_Variants[m_nVariant])) : "");
}

bool CSpeechSynth::SetVariant(size_t nIndex)
{
	if (!m_pCore || nIndex >= m_Variants.size())
		return false;
	m_Lock.Acquire();
	const bool bOK = m_pCore->SetChip(static_cast<CSpeechCore::TChip>(m_Variants[nIndex]));
	m_Lock.Release();
	if (bOK)
		m_nVariant = nIndex;
	return bOK;
}

size_t CSpeechSynth::GetPresetCount() const
{
	return CSpeechCore::GetPresetCount();
}

size_t CSpeechSynth::GetPresetIndex() const
{
	return m_pCore ? m_pCore->GetPreset() : 0;
}

void CSpeechSynth::GetPresetName(char* pBuffer, size_t nSize) const
{
	if (nSize)
		snprintf(pBuffer, nSize, "%s", m_pCore ? CSpeechCore::GetPresetName(m_pCore->GetPreset()) : "");
}

bool CSpeechSynth::SetPreset(size_t nIndex)
{
	if (!m_pCore || nIndex >= GetPresetCount())
		return false;
	m_Lock.Acquire();
	const bool bOK = m_pCore->SetPreset(nIndex);
	m_Lock.Release();
	return bOK;
}
