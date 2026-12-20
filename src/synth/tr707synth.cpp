//
// tr707synth.cpp
//
// mt32-pi - A baremetal MIDI synthesizer for Raspberry Pi
// Copyright (C) 2020-2023 Dale Whinham <daleyo@gmail.com>
//
// ACRSynth: TR707 engine (MAME sound circuits + own MIDI layer), see
// tr707synth.h and src/synth/tr707/.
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
#include "synth/tr707/tr707core.h"
#include "synth/tr707synth.h"
#include "utility.h"

LOGMODULE("tr707");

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

	// Součet velikostí oblastí (128 KB)
	constexpr size_t TotalRomSize()
	{
		size_t n = 0;
		for (size_t s : CTR707Audio::RomSize)
			n += s;
		return n;
	}
}

CTR707Synth::CTR707Synth(unsigned nSampleRate)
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

CTR707Synth::~CTR707Synth()
{
	delete m_pCore;
	delete[] m_pRomData;
}

bool CTR707Synth::Initialize()
{
	const CConfig* const pConfig = CConfig::Get();
	m_nGain = pConfig->TR707Gain;

	m_pCore = new (std::nothrow) CTR707Core(m_nSampleRate);
	m_pRomData = new (std::nothrow) u8[TotalRomSize()];
	if (!m_pCore || !m_pRomData)
	{
		m_pInitError = "Out of memory";
		return false;
	}

	// path: složka na SD kartě (bez "SD:"), nebo celá cesta se svazkem
	const char* pPath = pConfig->TR707Path;
	char Directory[64];
	snprintf(Directory, sizeof(Directory), strchr(pPath, ':') ? "%s" : "SD:%s", pPath);
	if (!LoadRoms(Directory))
	{
		m_pInitError = "Missing TR-707 ROMs";
		LOGWARN("Voice ROMs missing in %s, see tr707/README.txt", Directory);
		return false;
	}

	m_pCore->SetChannel(static_cast<unsigned>(Utility::Clamp(pConfig->TR707Channel, 0, 16)));
	m_pCore->SetKit(static_cast<unsigned>(Utility::Clamp(pConfig->TR707Preset, 0, static_cast<int>(CTR707Core::NumKits) - 1)));
	return true;
}

bool CTR707Synth::LoadRoms(const char* pDirectory)
{
	memset(m_pRomData, 0, TotalRomSize());

	// Oblasti po sobě v jednom bloku
	u8* pRegion[CTR707Audio::NumRoms];
	size_t nOffset = 0;
	for (unsigned r = 0; r < CTR707Audio::NumRoms; ++r)
	{
		pRegion[r] = m_pRomData + nOffset;
		nOffset += CTR707Audio::RomSize[r];
	}

	unsigned nMissing = 0, nLoaded = 0;
	for (const CTR707Core::TRomFile& File : CTR707Core::RomFiles)
	{
		char Path[128];
		snprintf(Path, sizeof(Path), "%s/%s", pDirectory, File.pName);
		u8* const pData = pRegion[File.Region] + File.nOffset;

		FIL Fil;
		UINT nRead = 0;
		bool bOk = false;
		if (f_open(&Fil, Path, FA_READ | FA_OPEN_EXISTING) == FR_OK)
		{
			bOk = f_size(&Fil) == CTR707Core::RomFileSize &&
			      f_read(&Fil, pData, CTR707Core::RomFileSize, &nRead) == FR_OK && nRead == CTR707Core::RomFileSize;
			f_close(&Fil);
		}

		if (!bOk)
		{
			LOGWARN("%s: missing or not 32768 bytes", File.pName);
			++nMissing;
			continue;
		}

		++nLoaded;
		const u32 nCRC = CTR707Core::CRC32(pData, CTR707Core::RomFileSize);
		if (nCRC != File.nCRC32)
			LOGWARN("%s: CRC32 %08x, expected %08x (used anyway)", File.pName, nCRC, File.nCRC32);
	}

	if (nMissing)
		return false;

	for (unsigned r = 0; r < CTR707Audio::NumRoms; ++r)
		m_pCore->GetAudio().SetRom(static_cast<CTR707Audio::TRom>(r), pRegion[r]);
	LOGNOTE("%u voice ROMs loaded from %s", nLoaded, pDirectory);
	return true;
}

void CTR707Synth::HandleMIDIShortMessage(u32 nMessage)
{
	const u8 nStatus = nMessage & 0xFF;

	m_Lock.Acquire();
	m_pCore->ShortMessage(nMessage);
	m_Lock.Release();

	if (nStatus >= 0x80 && nStatus < 0xF0)
		CSynthBase::HandleMIDIShortMessage(nMessage);
}

void CTR707Synth::HandleMIDISysExMessage(const u8* pData, size_t nSize)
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

bool CTR707Synth::IsActive()
{
	return m_nSilentFrames < m_nSampleRate;
}

void CTR707Synth::AllSoundOff()
{
	m_Lock.Acquire();
	m_pCore->AllSoundOff();
	m_Lock.Release();

	CSynthBase::AllSoundOff();
}

void CTR707Synth::SetMasterVolume(u8 nVolume)
{
	m_Lock.Acquire();
	m_nVolume = Utility::Clamp(nVolume, static_cast<u8>(0), static_cast<u8>(100)) / 100.0f;
	m_Lock.Release();
}

size_t CTR707Synth::Render(float* pOutBuffer, size_t nFrames)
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

size_t CTR707Synth::Render(s16* pOutBuffer, size_t nFrames)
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

void CTR707Synth::ReportStatus() const
{
	if (!m_pUI)
		return;

	char Preset[48], Text[64];
	GetPresetName(Preset, sizeof(Preset));
	snprintf(Text, sizeof(Text), "TR-707 %s", Preset);
	m_pUI->ShowSystemMessage(Text);
}

void CTR707Synth::UpdateLCD(CLCD& LCD, unsigned int nTicks)
{
	if (m_bLoadReport)
	{
		LOGNOTE("Render load %u%% (max %u%%) with voices active", m_nReportLoad, m_nReportMaxLoad);
		m_bLoadReport = false;
	}

	const unsigned nColumns = LCD.GetType() == CLCD::TType::Graphical ? 21 : LCD.Width();
	char Text[64], Name[48];

	// Řádek 1 = kit, řádek 2 = poslední zvuk a hrající hlasy
	GetPresetName(Name, sizeof(Name));
	snprintf(Text, sizeof(Text), "%-*.*s", static_cast<int>(nColumns - 2), static_cast<int>(nColumns - 2), Name);
	LCD.Print(Text, 0, 0, true, false);

	if (LCD.Height() < 2)
		return;
	snprintf(Text, sizeof(Text), "%-12.12s %2u/10", CTR707Core::GetSoundName(m_pCore->GetLastSound()),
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

size_t CTR707Synth::GetVariantCount() const
{
	return 1;
}

size_t CTR707Synth::GetVariantIndex() const
{
	return 0;
}

void CTR707Synth::GetVariantName(char* pBuffer, size_t nSize) const
{
	if (nSize)
		snprintf(pBuffer, nSize, "TR-707 ROMs");
}

bool CTR707Synth::SetVariant(size_t nIndex)
{
	return m_pCore && nIndex == 0;
}

size_t CTR707Synth::GetPresetCount() const
{
	return m_pCore ? CTR707Core::NumKits : 0;
}

size_t CTR707Synth::GetPresetIndex() const
{
	return m_pCore ? m_pCore->GetKit() : 0;
}

void CTR707Synth::GetPresetName(char* pBuffer, size_t nSize) const
{
	if (nSize)
		snprintf(pBuffer, nSize, "%s", m_pCore ? CTR707Core::GetKitName(m_pCore->GetKit()) : "");
}

bool CTR707Synth::SetPreset(size_t nIndex)
{
	if (!m_pCore || nIndex >= CTR707Core::NumKits)
		return false;
	m_Lock.Acquire();
	m_pCore->SetKit(static_cast<unsigned>(nIndex));
	m_Lock.Release();
	return true;
}
