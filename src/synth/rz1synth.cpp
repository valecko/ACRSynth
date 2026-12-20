//
// rz1synth.cpp
//
// mt32-pi - A baremetal MIDI synthesizer for Raspberry Pi
// Copyright (C) 2020-2023 Dale Whinham <daleyo@gmail.com>
//
// ACRSynth: RZ1 engine (MAME uPD934G + own MIDI layer), see rz1synth.h and
// src/synth/rz1/.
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
#include "synth/rz1/rz1core.h"
#include "synth/rz1synth.h"
#include "utility.h"

LOGMODULE("rz1");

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

	// Obě ROM po sobě (64 KB)
	constexpr size_t TotalRomSize() { return CRZ1Audio::NumRoms * CRZ1Audio::RomSize; }

	// Největší přijatý WAV vzorku (stačí na 4096 vzorků 16 bitů stereo 48 kHz)
	constexpr size_t MaxWavSize = 64 * 1024;
}

CRZ1Synth::CRZ1Synth(unsigned nSampleRate)
	: CSynthBase(nSampleRate),
	  m_pCore(nullptr),
	  m_pRomData(nullptr),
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

CRZ1Synth::~CRZ1Synth()
{
	delete m_pCore;
	delete[] m_pRomData;
}

bool CRZ1Synth::Initialize()
{
	const CConfig* const pConfig = CConfig::Get();
	m_nGain = pConfig->RZ1Gain;

	m_pCore = new (std::nothrow) CRZ1Core(m_nSampleRate);
	m_pRomData = new (std::nothrow) u8[TotalRomSize()];
	if (!m_pCore || !m_pRomData)
	{
		m_pInitError = "Out of memory";
		return false;
	}

	// path: složka na SD kartě (bez "SD:"), nebo celá cesta se svazkem
	const char* pPath = pConfig->RZ1Path;
	char Directory[64];
	snprintf(Directory, sizeof(Directory), strchr(pPath, ':') ? "%s" : "SD:%s", pPath);
	if (!LoadRoms(Directory))
	{
		m_pInitError = "Missing RZ-1 ROMs";
		LOGWARN("Sound ROMs missing in %s, see rz1/README.txt", Directory);
		return false;
	}
	LoadSamples(Directory);

	m_pCore->SetChannel(static_cast<unsigned>(Utility::Clamp(pConfig->RZ1Channel, 0, 16)));
	m_pCore->SetKit(static_cast<unsigned>(Utility::Clamp(pConfig->RZ1Preset, 0, static_cast<int>(CRZ1Core::NumKits) - 1)));
	return true;
}

bool CRZ1Synth::LoadRoms(const char* pDirectory)
{
	memset(m_pRomData, 0, TotalRomSize());

	unsigned nMissing = 0;
	for (const CRZ1Core::TRomFile& File : CRZ1Core::RomFiles)
	{
		char Path[128];
		snprintf(Path, sizeof(Path), "%s/%s", pDirectory, File.pName);
		u8* const pData = m_pRomData + File.Rom * CRZ1Audio::RomSize;

		FIL Fil;
		UINT nRead = 0;
		bool bOk = false;
		if (f_open(&Fil, Path, FA_READ | FA_OPEN_EXISTING) == FR_OK)
		{
			bOk = f_size(&Fil) == CRZ1Audio::RomSize &&
			      f_read(&Fil, pData, CRZ1Audio::RomSize, &nRead) == FR_OK && nRead == CRZ1Audio::RomSize;
			f_close(&Fil);
		}

		if (!bOk)
		{
			memset(pData, 0, CRZ1Audio::RomSize);
			LOGWARN("%s: missing or not 32768 bytes", File.pName);
			++nMissing;
			continue;
		}

		const u32 nCRC = CRZ1Core::CRC32(pData, CRZ1Audio::RomSize);
		if (nCRC != File.nCRC32)
			LOGWARN("%s: CRC32 %08x, expected %08x (used anyway)", File.pName, nCRC, File.nCRC32);
	}

	if (nMissing)
		return false;

	for (unsigned r = 0; r < CRZ1Audio::NumRoms; ++r)
		m_pCore->GetAudio().SetRom(static_cast<CRZ1Audio::TRom>(r), m_pRomData + r * CRZ1Audio::RomSize);
	LOGNOTE("Sound ROMs loaded from %s", pDirectory);
	return true;
}

void CRZ1Synth::LoadSamples(const char* pDirectory)
{
	// Vlastní vzorky 1–4 (sampling originálu): WAV ze SD, chybějící = ticho
	u8* const pWav = new (std::nothrow) u8[MaxWavSize];
	int8_t Pcm[CRZ1Audio::UserSampleSize];
	if (!pWav)
		return;

	for (unsigned n = 0; n < CRZ1Audio::NumUserSamples; ++n)
	{
		char Path[128];
		snprintf(Path, sizeof(Path), "%s/%s", pDirectory, CRZ1Core::SampleFiles[n]);

		FIL Fil;
		if (f_open(&Fil, Path, FA_READ | FA_OPEN_EXISTING) != FR_OK)
			continue;
		UINT nRead = 0;
		const bool bOk = f_read(&Fil, pWav, MaxWavSize, &nRead) == FR_OK;
		f_close(&Fil);

		const size_t nLength = bOk ? CRZ1Core::DecodeWav(pWav, nRead, Pcm, sizeof(Pcm)) : 0;
		if (!nLength)
		{
			LOGWARN("%s: not a PCM WAV file (8/16 bit, mono/stereo)", CRZ1Core::SampleFiles[n]);
			continue;
		}
		m_pCore->GetAudio().SetUserSample(n, Pcm, nLength);
		LOGNOTE("%s: %u samples at 20 kHz", CRZ1Core::SampleFiles[n], static_cast<unsigned>(nLength));
	}

	delete[] pWav;
}

void CRZ1Synth::HandleMIDIShortMessage(u32 nMessage)
{
	const u8 nStatus = nMessage & 0xFF;

	m_Lock.Acquire();
	m_pCore->ShortMessage(nMessage);
	m_Lock.Release();

	if (nStatus >= 0x80 && nStatus < 0xF0)
		CSynthBase::HandleMIDIShortMessage(nMessage);
}

void CRZ1Synth::HandleMIDISysExMessage(const u8* pData, size_t nSize)
{
	// GM / GS reset: výchozí potenciometry a zastavení hlasů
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

bool CRZ1Synth::IsActive()
{
	return m_nSilentFrames < m_nSampleRate;
}

void CRZ1Synth::AllSoundOff()
{
	m_Lock.Acquire();
	m_pCore->AllSoundOff();
	m_Lock.Release();

	CSynthBase::AllSoundOff();
}

void CRZ1Synth::SetMasterVolume(u8 nVolume)
{
	m_Lock.Acquire();
	m_nVolume = Utility::Clamp(nVolume, static_cast<u8>(0), static_cast<u8>(100)) / 100.0f;
	m_Lock.Release();
}

size_t CRZ1Synth::Render(float* pOutBuffer, size_t nFrames)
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

	// Zátěž: měří se jen bloky s hrajícími hlasy
	if (m_pCore->GetAudio().GetActiveVoices())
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

size_t CRZ1Synth::Render(s16* pOutBuffer, size_t nFrames)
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

void CRZ1Synth::ReportStatus() const
{
	if (!m_pUI)
		return;

	char Preset[48], Text[64];
	GetPresetName(Preset, sizeof(Preset));
	snprintf(Text, sizeof(Text), "RZ-1 %s", Preset);
	m_pUI->ShowSystemMessage(Text);
}

void CRZ1Synth::UpdateLCD(CLCD& LCD, unsigned int nTicks)
{
	if (m_bLoadReport)
	{
		LOGNOTE("Render load %u%% (max %u%%) with voices active", m_nReportLoad, m_nReportMaxLoad);
		m_bLoadReport = false;
	}

	const unsigned nColumns = LCD.GetType() == CLCD::TType::Graphical ? 21 : LCD.Width();
	char Text[64], Name[48];

	// Řádek 1 = kit, řádek 2 = poslední zvuk a hrající kanály čipů
	GetPresetName(Name, sizeof(Name));
	snprintf(Text, sizeof(Text), "%-*.*s", static_cast<int>(nColumns - 2), static_cast<int>(nColumns - 2), Name);
	LCD.Print(Text, 0, 0, true, false);

	if (LCD.Height() < 2)
		return;
	snprintf(Text, sizeof(Text), "%-12.12s %2u/8 ", CRZ1Core::GetSoundName(m_pCore->GetLastSound()),
	         m_pCore->GetAudio().GetActiveVoices());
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

size_t CRZ1Synth::GetVariantCount() const
{
	return 1;
}

size_t CRZ1Synth::GetVariantIndex() const
{
	return 0;
}

void CRZ1Synth::GetVariantName(char* pBuffer, size_t nSize) const
{
	if (nSize)
		snprintf(pBuffer, nSize, "RZ-1 ROMs");
}

bool CRZ1Synth::SetVariant(size_t nIndex)
{
	return m_pCore && nIndex == 0;
}

size_t CRZ1Synth::GetPresetCount() const
{
	return m_pCore ? CRZ1Core::NumKits : 0;
}

size_t CRZ1Synth::GetPresetIndex() const
{
	return m_pCore ? m_pCore->GetKit() : 0;
}

void CRZ1Synth::GetPresetName(char* pBuffer, size_t nSize) const
{
	if (nSize)
		snprintf(pBuffer, nSize, "%s", m_pCore ? CRZ1Core::GetKitName(m_pCore->GetKit()) : "");
}

bool CRZ1Synth::SetPreset(size_t nIndex)
{
	if (!m_pCore || nIndex >= CRZ1Core::NumKits)
		return false;
	m_Lock.Acquire();
	m_pCore->SetKit(static_cast<unsigned>(nIndex));
	m_Lock.Release();
	return true;
}
