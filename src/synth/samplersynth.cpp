//
// samplersynth.cpp
//
// mt32-pi - A baremetal MIDI synthesizer for Raspberry Pi
// Copyright (C) 2020-2023 Dale Whinham <daleyo@gmail.com>
//
// ACRSynth: Sampler engine (Akai S1000/S3000, E-mu EIII / EOS images from the
// SD card), see samplersynth.h and src/synth/sampler/.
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
#include "synth/sampler/samplercore.h"
#include "synth/sampler/samplerlibrary.h"
#include "synth/samplersynth.h"
#include "utility.h"

LOGMODULE("sampler");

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

	// Rezerva pro součet hlasů: vzorky jsou normalizované na plný rozsah a program
	// Akai / E-mu je často na 0 dB; akord 4 not pak sedí kolem -6 dB jako ostatní enginy
	constexpr float Headroom = 0.4f;
}

// Soubory obrazů přes FatFs (na Pi i ve Windows shim)
class CSamplerFatStorage : public CSamplerStorage
{
public:
	static constexpr int MaxFiles = 2;

	virtual ~CSamplerFatStorage() override
	{
		for (int i = 0; i < MaxFiles; ++i)
			if (m_bOpen[i])
				f_close(&m_Files[i]);
	}

	virtual int Open(const char* pPath, uint64_t& nSize) override
	{
		for (int i = 0; i < MaxFiles; ++i)
			if (!m_bOpen[i])
			{
				if (f_open(&m_Files[i], pPath, FA_READ | FA_OPEN_EXISTING) != FR_OK)
					return 0;
				m_bOpen[i] = true;
				nSize = f_size(&m_Files[i]);
				return i + 1;
			}
		return 0;
	}

	virtual bool Read(int nFile, uint64_t nOffset, void* pBuffer, size_t nSize) override
	{
		FIL& File = m_Files[nFile - 1];
		if (f_lseek(&File, static_cast<FSIZE_t>(nOffset)) != FR_OK)
			return false;
		UINT nRead = 0;
		return f_read(&File, pBuffer, static_cast<UINT>(nSize), &nRead) == FR_OK && nRead == nSize;
	}

	virtual void Close(int nFile) override
	{
		f_close(&m_Files[nFile - 1]);
		m_bOpen[nFile - 1] = false;
	}

	virtual bool List(const char* pDirectory, std::vector<std::string>& Names) override
	{
		DIR Dir;
		FILINFO FileInfo;
		FRESULT Result = f_findfirst(&Dir, &FileInfo, pDirectory, "*");
		if (Result != FR_OK)
			return false;
		while (Result == FR_OK && *FileInfo.fname)
		{
			if (!(FileInfo.fattrib & (AM_DIR | AM_HID | AM_SYS)))
				Names.push_back(FileInfo.fname);
			Result = f_findnext(&Dir, &FileInfo);
		}
		f_closedir(&Dir);
		return true;
	}

private:
	FIL m_Files[MaxFiles];
	bool m_bOpen[MaxFiles] = {};
};

CSamplerSynth::CSamplerSynth(unsigned nSampleRate)
	: CSynthBase(nSampleRate),
	  m_pStorage(nullptr),
	  m_pLibrary(nullptr),
	  m_pCore(nullptr),
	  m_pProgram(nullptr),
	  m_nGain(1.0f),
	  m_nVolume(1.0f),
	  m_nMaxBytes(0),
	  m_nSilentFrames(0),
	  m_nPreset(0),
	  m_pLoadError(nullptr),
	  m_nLoadMicros(0),
	  m_nLoadFrames(0),
	  m_nMaxLoadPercent(0),
	  m_bLoadReport(false),
	  m_nReportLoad(0),
	  m_nReportMaxLoad(0)
{
}

CSamplerSynth::~CSamplerSynth()
{
	if (m_pCore)
		m_pCore->SetProgram(nullptr);
	delete m_pProgram;
	delete m_pCore;
	delete m_pLibrary;
	delete m_pStorage;
}

bool CSamplerSynth::Initialize()
{
	const CConfig* const pConfig = CConfig::Get();
	m_nGain = pConfig->SamplerGain;
	m_nMaxBytes = static_cast<size_t>(Utility::Clamp(pConfig->SamplerMaxMemory, 1, 900)) << 20;

	// path: složka na SD kartě (bez "SD:"), nebo celá cesta se svazkem
	char Directory[64];
	const char* pPath = pConfig->SamplerPath;
	snprintf(Directory, sizeof(Directory), strchr(pPath, ':') ? "%s" : "SD:%s", pPath);

	m_pStorage = new (std::nothrow) CSamplerFatStorage();
	m_pLibrary = new (std::nothrow) CSamplerLibrary();
	m_pCore = new (std::nothrow) CSamplerCore(m_nSampleRate);
	if (!m_pStorage || !m_pLibrary || !m_pCore)
	{
		m_pInitError = "Out of memory";
		return false;
	}
	m_pCore->SetChannel(Utility::Clamp(pConfig->SamplerMIDIChannel, 0, 16));

	const size_t nVariants = m_pLibrary->Scan(m_pStorage, Directory);
	if (nVariants == 0)
	{
		m_pInitError = "No sampler images";
		LOGWARN("No Akai / E-mu images in %s (.iso, .img, .hda, .e4b...), see README_ACRSynth.md (Sampler)", Directory);
		return false;
	}
	LOGNOTE("%u volumes / banks in %s, memory limit %u MB", static_cast<unsigned>(nVariants), Directory,
	        static_cast<unsigned>(m_nMaxBytes >> 20));

	// První varianta, ve které jde načíst první program
	for (size_t i = 0; i < nVariants; ++i)
		if (m_pLibrary->SelectVariant(i))
		{
			LoadPreset(0);
			break;
		}
	return true;
}

bool CSamplerSynth::LoadPreset(size_t nIndex)
{
	// Starý program uvolnit dřív než načíst nový (menší špička paměti)
	m_Lock.Acquire();
	m_pCore->SetProgram(nullptr);
	TSamplerProgram* pOld = m_pProgram;
	m_pProgram = nullptr;
	m_Lock.Release();
	delete pOld;

	const unsigned nStart = CTimer::GetClockTicks();
	const char* pError = nullptr;
	TSamplerProgram* pProgram = m_pLibrary->LoadPreset(nIndex, m_nMaxBytes, pError);
	m_nPreset = nIndex;
	if (!pProgram)
	{
		m_pLoadError = pError;
		LOGWARN("%s / %s: %s (%u KB of samples, limit %u MB)", m_pLibrary->GetVariantName(m_pLibrary->GetSelectedVariant()),
		        m_pLibrary->GetPresetName(nIndex), pError ? pError : "?",
		        static_cast<unsigned>(m_pLibrary->GetLastRequiredBytes() >> 10), static_cast<unsigned>(m_nMaxBytes >> 20));
		return false;
	}

	LOGNOTE("%s / %s: %u zones, %u KB in %u ms", m_pLibrary->GetVariantName(m_pLibrary->GetSelectedVariant()), pProgram->Name,
	        static_cast<unsigned>(pProgram->Zones.size()), static_cast<unsigned>(pProgram->nMemoryBytes >> 10),
	        (CTimer::GetClockTicks() - nStart) / 1000);
	m_pLoadError = nullptr;
	m_Lock.Acquire();
	m_pProgram = pProgram;
	m_pCore->SetProgram(pProgram);
	m_Lock.Release();
	return true;
}

void CSamplerSynth::HandleMIDIShortMessage(u32 nMessage)
{
	const u8 nStatus = nMessage & 0xFF;

	// Program change: program vybrané varianty (načte vzorky)
	if ((nStatus & 0xF0) == 0xC0)
	{
		const unsigned nChannel = CConfig::Get()->SamplerMIDIChannel;
		if (!nChannel || (nStatus & 0x0F) == nChannel - 1)
			SetPreset((nMessage >> 8) & 0x7F);
		return;
	}
	if (nStatus < 0x80 || (nStatus >= 0xF0 && nStatus != 0xFF))
		return;

	m_Lock.Acquire();
	m_pCore->ShortMessage(nMessage);
	m_Lock.Release();

	CSynthBase::HandleMIDIShortMessage(nMessage);
}

void CSamplerSynth::HandleMIDISysExMessage(const u8* pData, size_t nSize)
{
	(void)pData;
	(void)nSize;
}

bool CSamplerSynth::IsActive()
{
	return m_nSilentFrames < m_nSampleRate;
}

void CSamplerSynth::AllSoundOff()
{
	m_Lock.Acquire();
	m_pCore->AllSoundOff();
	m_Lock.Release();

	CSynthBase::AllSoundOff();
}

void CSamplerSynth::SetMasterVolume(u8 nVolume)
{
	m_Lock.Acquire();
	m_nVolume = Utility::Clamp(nVolume, static_cast<u8>(0), static_cast<u8>(100)) / 100.0f;
	m_Lock.Release();
}

size_t CSamplerSynth::Render(float* pOutBuffer, size_t nFrames)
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

size_t CSamplerSynth::Render(s16* pOutBuffer, size_t nFrames)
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

void CSamplerSynth::ReportStatus() const
{
	if (!m_pUI)
		return;

	char Preset[24], Text[48];
	GetPresetName(Preset, sizeof(Preset));
	snprintf(Text, sizeof(Text), "Sampler %s", Preset);
	m_pUI->ShowSystemMessage(Text);
}

void CSamplerSynth::UpdateLCD(CLCD& LCD, unsigned int nTicks)
{
	if (m_bLoadReport)
	{
		LOGNOTE("Render load %u%% (max %u%%) with voices active", m_nReportLoad, m_nReportMaxLoad);
		m_bLoadReport = false;
	}

	const unsigned nColumns = LCD.GetType() == CLCD::TType::Graphical ? 21 : LCD.Width();
	char Text[48], Name[24];

	// Řádek 1 = číslo a název programu, řádek 2 = svazek / banka nebo chyba načtení
	GetPresetName(Name, sizeof(Name));
	snprintf(Text, sizeof(Text), "%03u %-*.*s", static_cast<unsigned>(m_nPreset) + 1, static_cast<int>(nColumns - 4),
	         static_cast<int>(nColumns - 4), Name);
	LCD.Print(Text, 0, 0, true, false);

	if (LCD.Height() < 2)
		return;
	if (m_pLoadError)
		snprintf(Text, sizeof(Text), "%-*.*s", static_cast<int>(nColumns - 2), static_cast<int>(nColumns - 2), m_pLoadError);
	else
	{
		GetVariantName(Name, sizeof(Name));
		snprintf(Text, sizeof(Text), "%-*.*s", static_cast<int>(nColumns - 2), static_cast<int>(nColumns - 2), Name);
	}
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

size_t CSamplerSynth::GetVariantCount() const
{
	return m_pLibrary ? m_pLibrary->GetVariantCount() : 0;
}

size_t CSamplerSynth::GetVariantIndex() const
{
	return m_pLibrary ? m_pLibrary->GetSelectedVariant() : 0;
}

void CSamplerSynth::GetVariantName(char* pBuffer, size_t nSize) const
{
	if (nSize)
		snprintf(pBuffer, nSize, "%s", m_pLibrary ? m_pLibrary->GetVariantName(m_pLibrary->GetSelectedVariant()) : "");
}

bool CSamplerSynth::SetVariant(size_t nIndex)
{
	if (!m_pLibrary || nIndex >= m_pLibrary->GetVariantCount() || !m_pLibrary->SelectVariant(nIndex))
		return false;
	LoadPreset(0);
	return true;
}

size_t CSamplerSynth::GetPresetCount() const
{
	return m_pLibrary ? m_pLibrary->GetPresetCount() : 0;
}

size_t CSamplerSynth::GetPresetIndex() const
{
	return m_nPreset;
}

void CSamplerSynth::GetPresetName(char* pBuffer, size_t nSize) const
{
	if (nSize)
		snprintf(pBuffer, nSize, "%s", m_pLibrary ? m_pLibrary->GetPresetName(m_nPreset) : "");
}

bool CSamplerSynth::SetPreset(size_t nIndex)
{
	if (!m_pLibrary || nIndex >= m_pLibrary->GetPresetCount())
		return false;
	// Načtení trvá (čtení vzorků ze SD karty); program bez vzorků (limit paměti)
	// zůstane vybraný s chybou na OLED
	LoadPreset(nIndex);
	return true;
}
