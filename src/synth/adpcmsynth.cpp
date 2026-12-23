//
// adpcmsynth.cpp
//
// mt32-pi - A baremetal MIDI synthesizer for Raspberry Pi
// Copyright (C) 2020-2023 Dale Whinham <daleyo@gmail.com>
//
// ACRSynth: ADPCM engine (MAME sample chips + own MIDI layer), see
// adpcmsynth.h and src/synth/adpcm/.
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

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <new>

#include "config.h"
#include "lcd/ui.h"
#include "synth/adpcm/adpcmcore.h"
#include "synth/adpcmsynth.h"
#include "utility.h"

LOGMODULE("adpcm");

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
	constexpr size_t MaxSets = 64;
	constexpr size_t MaxFilesPerSet = 32;
	constexpr size_t MaxRomSize = 32 * 1024 * 1024; // YMZ280B má až 16 MB
	constexpr size_t MaxTextSize = 64 * 1024;

	bool EqualsNoCase(const char* a, const char* b)
	{
		for (; *a && *b; ++a, ++b)
			if ((*a | 0x20) != (*b | 0x20))
				return false;
		return *a == *b;
	}

	bool HasExtension(const char* pName, const char* pExtension)
	{
		const size_t nLength = strlen(pName), nExt = strlen(pExtension);
		return nLength > nExt && EqualsNoCase(pName + nLength - nExt, pExtension);
	}

	// Položky složky (podsložky nebo soubory), seřazené
	std::vector<std::string> ListDirectory(const std::string& Directory, bool bDirectories, size_t nMax)
	{
		std::vector<std::string> Names;
		DIR Dir;
		FILINFO FileInfo;
		FRESULT Result = f_findfirst(&Dir, &FileInfo, Directory.c_str(), "*");
		if (Result != FR_OK)
			return Names;
		while (Result == FR_OK && *FileInfo.fname && Names.size() < nMax)
		{
			const bool bDirectory = (FileInfo.fattrib & AM_DIR) != 0;
			if (!(FileInfo.fattrib & (AM_HID | AM_SYS)) && FileInfo.fname[0] != '.' && bDirectory == bDirectories)
				Names.push_back(FileInfo.fname);
			Result = f_findnext(&Dir, &FileInfo);
		}
		f_closedir(&Dir);
		std::sort(Names.begin(), Names.end());
		return Names;
	}

	// Celý soubor do vektoru (nMax = horní mez), false když chybí / je moc velký
	bool ReadFile(const std::string& Path, std::vector<uint8_t>& Data, size_t nMax)
	{
		FIL File;
		if (f_open(&File, Path.c_str(), FA_READ | FA_OPEN_EXISTING) != FR_OK)
			return false;
		const size_t nSize = f_size(&File);
		bool bOk = nSize <= nMax;
		if (bOk)
		{
			const size_t nOld = Data.size();
			Data.resize(nOld + nSize);
			UINT nRead = 0;
			bOk = f_read(&File, Data.data() + nOld, static_cast<UINT>(nSize), &nRead) == FR_OK && nRead == nSize;
		}
		f_close(&File);
		return bOk;
	}

	bool ReadText(const std::string& Path, std::string& Text)
	{
		std::vector<uint8_t> Data;
		if (!ReadFile(Path, Data, MaxTextSize))
			return false;
		Text.assign(Data.begin(), Data.end());
		return true;
	}
}

CAdpcmSynth::CAdpcmSynth(unsigned nSampleRate)
	: CSynthBase(nSampleRate),
	  m_pCore(nullptr),
	  m_pSet(nullptr),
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

CAdpcmSynth::~CAdpcmSynth()
{
	delete m_pCore;
	delete m_pSet;
}

bool CAdpcmSynth::Initialize()
{
	const CConfig* const pConfig = CConfig::Get();

	m_nGain = pConfig->AdpcmGain;
	const unsigned nVoices = Utility::Clamp(pConfig->AdpcmVoices, 1, static_cast<int>(CAdpcmCore::MaxVoices));
	m_pCore = new (std::nothrow) CAdpcmCore(m_nSampleRate);
	if (!m_pCore || !m_pCore->Initialize(nVoices))
	{
		m_pInitError = "Out of memory";
		LOGERR("Out of memory");
		return false;
	}
	m_pCore->SetChannel(static_cast<unsigned>(Utility::Clamp(pConfig->AdpcmChannel, 0, 16)));
	m_pCore->SetInterpolation(pConfig->AdpcmInterpolate != 0);
	m_pCore->SetFilterHz(static_cast<unsigned>(Utility::Clamp(pConfig->AdpcmFilter, 0, 20000)));
	m_pCore->SetRelease(static_cast<unsigned>(Utility::Clamp(pConfig->AdpcmRelease, 0, 127)));

	// path: složka na SD kartě (bez "SD:"), nebo celá cesta se svazkem
	const char* pPath = pConfig->AdpcmPath;
	char Directory[64];
	snprintf(Directory, sizeof(Directory), strchr(pPath, ':') ? "%s" : "SD:%s", pPath);
	m_Directory = Directory;
	m_Sets = ListDirectory(m_Directory, true, MaxSets);
	LOGNOTE("%u voices, %u ROM sets in %s", nVoices, static_cast<unsigned>(m_Sets.size()), Directory);

	// Výchozí sada podle [adpcm] set (název podsložky), jinak první, která jde načíst
	size_t nFirst = 0;
	for (size_t i = 0; i < m_Sets.size(); ++i)
		if (EqualsNoCase(m_Sets[i].c_str(), pConfig->AdpcmSet))
			nFirst = i;
	bool bLoaded = false;
	for (size_t i = 0; i < m_Sets.size() && !bLoaded; ++i)
		bLoaded = LoadSet((nFirst + i) % m_Sets.size());
	if (!bLoaded)
	{
		m_pInitError = "No ADPCM ROM sets";
		LOGWARN("No ADPCM ROM sets: put sample ROMs in %s/<set name>/, see adpcm/README.txt", Directory);
		return false;
	}

	m_pCore->SetPreset(static_cast<unsigned>(Utility::Clamp(pConfig->AdpcmPreset, 1, static_cast<int>(CAdpcmCore::NumPresets)) - 1));
	return true;
}

bool CAdpcmSynth::LoadSet(size_t nIndex)
{
	if (nIndex >= m_Sets.size())
		return false;

	// Načíst mimo zámek audia, předat pod zámkem
	const std::string Directory = m_Directory + "/" + m_Sets[nIndex];
	const unsigned nStart = CTimer::GetClockTicks();

	CAdpcmRomSet* pSet = new (std::nothrow) CAdpcmRomSet;
	if (!pSet)
		return false;
	pSet->SetName(m_Sets[nIndex].c_str());

	std::string SetText, SamplesText, Error;
	ReadText(Directory + "/set.txt", SetText);
	const bool bSamples = ReadText(Directory + "/samples.txt", SamplesText);
	if (!pSet->ParseSetText(SetText.c_str(), Error))
	{
		LOGWARN("%s: %s", Directory.c_str(), Error.c_str());
		delete pSet;
		return false;
	}

	// ROM: soubory z set.txt (rom=) v uvedeném pořadí, jinak všechny kromě textů podle abecedy
	std::vector<std::string> Files = pSet->GetRomFiles();
	if (Files.empty())
		for (const std::string& Name : ListDirectory(Directory, false, MaxFilesPerSet))
			if (!HasExtension(Name.c_str(), ".txt") && !HasExtension(Name.c_str(), ".md"))
				Files.push_back(Name);
	std::vector<uint8_t> Rom;
	for (const std::string& Name : Files)
		if (!ReadFile(Directory + "/" + Name, Rom, MaxRomSize - Rom.size()))
		{
			LOGWARN("%s/%s: missing or too large", Directory.c_str(), Name.c_str());
			delete pSet;
			return false;
		}
	pSet->SetRom(std::move(Rom));
	if (!pSet->Finalize(bSamples ? SamplesText.c_str() : nullptr, Error))
	{
		LOGWARN("%s: %s", Directory.c_str(), Error.c_str());
		delete pSet;
		return false;
	}
	LOGNOTE("Set \"%s\": %s, %u KB in %u files, %u phrases in %u banks, %u Hz, loaded in %u ms", pSet->GetName(),
	        CAdpcmRomSet::GetChipName(pSet->GetChip()), static_cast<unsigned>(pSet->GetRomSize() / 1024),
	        static_cast<unsigned>(Files.size()), pSet->GetPhraseCount(), pSet->GetBankCount(),
	        static_cast<unsigned>(pSet->GetChipRate()), (CTimer::GetClockTicks() - nStart) / 1000);

	m_Lock.Acquire();
	m_pCore->SetRomSet(pSet);
	CAdpcmRomSet* pOld = m_pSet;
	m_pSet = pSet;
	m_nVariant = nIndex;
	m_Lock.Release();
	delete pOld;
	return true;
}

void CAdpcmSynth::HandleMIDIShortMessage(u32 nMessage)
{
	const u8 nStatus = nMessage & 0xFF;

	m_Lock.Acquire();
	m_pCore->ShortMessage(nMessage);
	m_Lock.Release();

	if (nStatus >= 0x80 && nStatus < 0xF0)
		CSynthBase::HandleMIDIShortMessage(nMessage);
}

void CAdpcmSynth::HandleMIDISysExMessage(const u8* pData, size_t nSize)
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

bool CAdpcmSynth::IsActive()
{
	return m_nSilentFrames < m_nSampleRate;
}

void CAdpcmSynth::AllSoundOff()
{
	m_Lock.Acquire();
	m_pCore->AllSoundOff();
	m_Lock.Release();

	CSynthBase::AllSoundOff();
}

void CAdpcmSynth::SetMasterVolume(u8 nVolume)
{
	m_Lock.Acquire();
	m_nVolume = Utility::Clamp(nVolume, static_cast<u8>(0), static_cast<u8>(100)) / 100.0f;
	m_Lock.Release();
}

size_t CAdpcmSynth::Render(float* pOutBuffer, size_t nFrames)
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

size_t CAdpcmSynth::Render(s16* pOutBuffer, size_t nFrames)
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

void CAdpcmSynth::ReportStatus() const
{
	if (!m_pUI)
		return;

	char Preset[32], Text[48];
	GetPresetName(Preset, sizeof(Preset));
	snprintf(Text, sizeof(Text), "ADPCM %s", Preset);
	m_pUI->ShowSystemMessage(Text);
}

void CAdpcmSynth::UpdateLCD(CLCD& LCD, unsigned int nTicks)
{
	if (m_bLoadReport)
	{
		LOGNOTE("Render load %u%% (max %u%%) with voices active", m_nReportLoad, m_nReportMaxLoad);
		m_bLoadReport = false;
	}

	const unsigned nColumns = LCD.GetType() == CLCD::TType::Graphical ? 21 : LCD.Width();
	char Text[48], Name[40];

	// Řádek 1 = preset (mapa not), řádek 2 = čip, poslední fráze a hrající hlasy
	GetPresetName(Name, sizeof(Name));
	snprintf(Text, sizeof(Text), "%-*.*s", static_cast<int>(nColumns - 2), static_cast<int>(nColumns - 2), Name);
	LCD.Print(Text, 0, 0, true, false);

	if (LCD.Height() < 2)
		return;
	const int nPhrase = m_pCore->GetLastPhrase();
	char Phrase[8] = "---";
	if (nPhrase >= 0)
		snprintf(Phrase, sizeof(Phrase), "%3d", nPhrase);
	snprintf(Text, sizeof(Text), "%-8.8s #%s %2u/%-2u", m_pSet ? CAdpcmRomSet::GetChipName(m_pSet->GetChip()) : "", Phrase,
	         m_pCore->GetActiveVoices(), m_pCore->GetVoiceCount());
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

// Varianty = sady ROM (podsložky [adpcm] path)
size_t CAdpcmSynth::GetVariantCount() const
{
	return m_pSet ? m_Sets.size() : 0;
}

size_t CAdpcmSynth::GetVariantIndex() const
{
	return m_nVariant;
}

void CAdpcmSynth::GetVariantName(char* pBuffer, size_t nSize) const
{
	if (nSize)
		snprintf(pBuffer, nSize, "%s", m_pSet ? m_pSet->GetName() : "");
}

bool CAdpcmSynth::SetVariant(size_t nIndex)
{
	if (nIndex >= GetVariantCount())
		return false;
	if (nIndex == m_nVariant)
		return true;
	return LoadSet(nIndex);
}

size_t CAdpcmSynth::GetPresetCount() const
{
	return m_pCore && m_pSet ? m_pCore->GetPresetCount() : 0;
}

size_t CAdpcmSynth::GetPresetIndex() const
{
	return m_pCore ? m_pCore->GetPreset() : 0;
}

void CAdpcmSynth::GetPresetName(char* pBuffer, size_t nSize) const
{
	if (nSize)
		snprintf(pBuffer, nSize, "%s", m_pCore ? CAdpcmCore::GetPresetName(m_pCore->GetPreset()) : "");
}

bool CAdpcmSynth::SetPreset(size_t nIndex)
{
	if (nIndex >= GetPresetCount())
		return false;
	m_Lock.Acquire();
	const bool bOk = m_pCore->SetPreset(static_cast<unsigned>(nIndex));
	m_Lock.Release();
	return bOk;
}
