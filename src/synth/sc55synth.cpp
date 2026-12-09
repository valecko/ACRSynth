//
// sc55synth.cpp
//
// mt32-pi - A baremetal MIDI synthesizer for Raspberry Pi
// Copyright (C) 2020-2023 Dale Whinham <daleyo@gmail.com>
//
// ACRSynth: Roland SC-55 family engine (Nuked-SC55 emulator, user-provided ROMs).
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
#include "synth/sc55synth.h"
#include "utility.h"

LOGMODULE("sc55");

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

	// Hodnoty klíče [sc55] model (jako přepínače příkazové řádky Nuked-SC55),
	// pořadí CNukedSC55Core::TModel
	const char* const ModelKeys[] = {"mk2", "st", "mk1", "cm300", "jv880", "scb55", "rlp3237", "sc155", "sc155mk2"};
	static_assert(sizeof(ModelKeys) / sizeof(ModelKeys[0]) == static_cast<size_t>(CNukedSC55Core::TModel::Count),
	              "one [sc55] model key per Nuked-SC55 ROM set");

	// JV-880: ROMs also in the folder of the JV-880 engine
	const char* const JV880Directory = "SD:jv880";

	constexpr size_t SCProgramCount = CNukedSC55Core::ProgramCount;
	constexpr size_t JV880PatchCount = 64;
	constexpr u8 PresetChannel = 0;

	bool FileExists(const char* pDirectory, const char* pName)
	{
		char Path[128];
		snprintf(Path, sizeof(Path), "%s/%s", pDirectory, pName);
		FILINFO Info;
		return f_stat(Path, &Info) == FR_OK;
	}

	// Whole file into a new buffer (nullptr when missing or unreadable)
	u8* LoadFile(const char* pDirectory, const char* pName, size_t& nSize)
	{
		char Path[128];
		snprintf(Path, sizeof(Path), "%s/%s", pDirectory, pName);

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
			return nullptr;
		}
		return pData;
	}
}

CSC55Synth::CSC55Synth(unsigned nSampleRate)
	: CSynthBase(nSampleRate),
	  m_pCore(nullptr),
	  m_nGain(1.0f),
	  m_nVolume(1.0f),
	  m_nSilentFrames(0),
	  m_RomPath{},
	  m_Models{},
	  m_nModels(0),
	  m_nModelIndex(0),
	  m_nProgram(0),
	  m_nLoadMicros(0),
	  m_nLoadFrames(0),
	  m_nMaxLoadPercent(0),
	  m_bLoadReport(false),
	  m_nReportLoad(0),
	  m_nReportMaxLoad(0)
{
}

CSC55Synth::~CSC55Synth()
{
	delete m_pCore;
}

const char* CSC55Synth::FindRomDirectory(TModel Model) const
{
	const char* const Directories[] = {m_RomPath, Model == TModel::JV880 ? JV880Directory : nullptr};
	for (const char* pDirectory : Directories)
	{
		if (!pDirectory)
			continue;

		bool bComplete = true;
		for (size_t i = 0; i < CNukedSC55Core::RomFileCount && bComplete; ++i)
		{
			bool bRequired = false;
			const char* pName = CNukedSC55Core::GetRomFileName(Model, i, &bRequired);
			if (*pName && bRequired)
				bComplete = FileExists(pDirectory, pName);
		}
		if (bComplete)
			return pDirectory;
	}
	return nullptr;
}

bool CSC55Synth::Initialize()
{
	const CConfig* const pConfig = CConfig::Get();
	m_nGain = pConfig->SC55Gain;

	// rom_path: složka na SD kartě (bez "SD:"), nebo celá cesta se svazkem
	const char* pRomPath = pConfig->SC55RomPath;
	snprintf(m_RomPath, sizeof(m_RomPath), strchr(pRomPath, ':') ? "%s" : "SD:%s", pRomPath);

	// Varianty = modely s kompletní sadou ROM
	m_nModels = 0;
	for (size_t i = 0; i < ModelCount; ++i)
		if (FindRomDirectory(static_cast<TModel>(i)))
			m_Models[m_nModels++] = static_cast<TModel>(i);

	if (!m_nModels)
	{
		m_pInitError = "No complete ROM set";
		LOGWARN("No complete SC-55 ROM set in %s (see README_ACRSynth.md, SC-55)", m_RomPath);
		return false;
	}

	// [sc55] model: auto = první dostupný
	const char* pModel = pConfig->SC55Model;
	size_t nStart = 0;
	if (strcmp(pModel, "auto") != 0)
	{
		bool bFound = false;
		for (size_t i = 0; i < m_nModels && !bFound; ++i)
			if (strcmp(pModel, ModelKeys[static_cast<size_t>(m_Models[i])]) == 0)
			{
				nStart = i;
				bFound = true;
			}
		if (!bFound)
			LOGWARN("Model '%s' not available, using %s", pModel, CNukedSC55Core::GetModelName(m_Models[0]));
	}

	m_pCore = new (std::nothrow) CNukedSC55Core(m_nSampleRate);
	if (!m_pCore)
		return false;

	// Když vybraný model nenaběhne, zkusí se ostatní
	for (size_t i = 0; i < m_nModels; ++i)
	{
		const size_t nIndex = (nStart + i) % m_nModels;
		if (StartModel(m_Models[nIndex]))
		{
			m_nModelIndex = nIndex;
			return true;
		}
	}

	delete m_pCore;
	m_pCore = nullptr;
	return false;
}

bool CSC55Synth::StartModel(TModel Model)
{
	const char* pDirectory = FindRomDirectory(Model);
	if (!pDirectory)
		return false;

	// Soubory mimo zámek (čtení z SD trvá), jádro si je zkopíruje
	u8* pRoms[CNukedSC55Core::RomFileCount] = {};
	size_t nSizes[CNukedSC55Core::RomFileCount] = {};
	for (size_t i = 0; i < CNukedSC55Core::RomFileCount; ++i)
	{
		const char* pName = CNukedSC55Core::GetRomFileName(Model, i);
		if (*pName && FileExists(pDirectory, pName))
			pRoms[i] = LoadFile(pDirectory, pName, nSizes[i]);
	}

	size_t nNVRamSize = 0;
	u8* pNVRam = Model == TModel::JV880 ? LoadFile(pDirectory, "jv880_nvram.bin", nNVRamSize) : nullptr;
	if (pNVRam && nNVRamSize != CNukedSC55Core::NVRamSize)
	{
		LOGWARN("%s/jv880_nvram.bin has the wrong size, ignored", pDirectory);
		delete[] pNVRam;
		pNVRam = nullptr;
	}

	const unsigned nStart = CTimer::GetClockTicks();
	m_Lock.Acquire();
	const bool bResult = m_pCore->Start(Model, pRoms, nSizes, pNVRam);
	m_nProgram = 0;
	m_nSilentFrames = 0;
	m_Lock.Release();
	const unsigned nMillis = (CTimer::GetClockTicks() - nStart) / 1000;

	for (u8* pRom : pRoms)
		delete[] pRom;
	delete[] pNVRam;

	if (!bResult)
	{
		LOGWARN("%s: ROMs in %s rejected (sizes / versions?)", CNukedSC55Core::GetModelName(Model), pDirectory);
		return false;
	}

	// JV-880 bez NVRAM: po tovární inicializaci se paměť uloží (jen jednou)
	if (m_pCore->WasFactoryPresetRun())
	{
		char Path[128];
		snprintf(Path, sizeof(Path), "%s/jv880_nvram.bin", pDirectory);
		FIL File;
		UINT nWritten = 0;
		if (f_open(&File, Path, FA_WRITE | FA_CREATE_ALWAYS) == FR_OK)
		{
			f_write(&File, m_pCore->GetNVRam(), CNukedSC55Core::NVRamSize, &nWritten);
			f_close(&File);
			LOGNOTE("Initialised NVRAM saved to %s", Path);
		}
	}

	LOGNOTE("%s running from %s (%u Hz native, boot %u ms): '%s'", CNukedSC55Core::GetModelName(Model), pDirectory,
	        m_pCore->GetNativeSampleRate(), nMillis, m_pCore->GetLCDLine(0));
	return true;
}

void CSC55Synth::HandleMIDIShortMessage(u32 nMessage)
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

void CSC55Synth::HandleMIDISysExMessage(const u8* pData, size_t nSize)
{
	// Roland GS / JV-880 SysEx (and GM reset) go straight to the emulated firmware
	m_Lock.Acquire();
	m_pCore->SysEx(pData, nSize);
	m_Lock.Release();
}

bool CSC55Synth::IsActive()
{
	return m_nSilentFrames < m_nSampleRate;
}

void CSC55Synth::AllSoundOff()
{
	m_Lock.Acquire();
	m_pCore->AllNotesOff();
	m_Lock.Release();

	CSynthBase::AllSoundOff();
}

void CSC55Synth::SetMasterVolume(u8 nVolume)
{
	m_Lock.Acquire();
	m_nVolume = Utility::Clamp(nVolume, static_cast<u8>(0), static_cast<u8>(100)) / 100.0f;
	m_Lock.Release();
}

size_t CSC55Synth::Render(float* pOutBuffer, size_t nFrames)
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

size_t CSC55Synth::Render(s16* pOutBuffer, size_t nFrames)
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

void CSC55Synth::ReportStatus() const
{
	if (!m_pUI)
		return;

	char Preset[24], Text[48];
	GetPresetName(Preset, sizeof(Preset));
	snprintf(Text, sizeof(Text), "%s %s", CNukedSC55Core::GetModelName(m_Models[m_nModelIndex]), Preset);
	m_pUI->ShowSystemMessage(Text);
}

void CSC55Synth::UpdateLCD(CLCD& LCD, unsigned int nTicks)
{
	if (m_bLoadReport)
	{
		LOGNOTE("Render load %u%% (max %u%%), %s", m_nReportLoad, m_nReportMaxLoad,
		        CNukedSC55Core::GetModelName(m_Models[m_nModelIndex]));
		m_bLoadReport = false;
	}

	const unsigned nColumns = LCD.GetType() == CLCD::TType::Graphical ? 21 : LCD.Width();
	char Text[48];

	// JV-880: displej 2 × 24 znaků jako u enginu JV-880
	if (IsJV880())
	{
		for (unsigned nLine = 0; nLine < 2 && nLine < LCD.Height(); ++nLine)
		{
			snprintf(Text, sizeof(Text), "%.*s", static_cast<int>(Utility::Min(nColumns, 24u)), m_pCore->GetLCDLine(nLine));
			LCD.Print(Text, 0, nLine, true, false);
		}
		return;
	}

	// SC-55: řádek 1 = displej jednotky (part, číslo a název nástroje), bez displeje
	// číslo a název programu kanálu 1; řádek 2 = model, vpravo úroveň výstupu
	const char* pLine = m_pCore->GetLCDLine(0);
	while (*pLine == ' ')
		++pLine;
	if (*pLine)
		snprintf(Text, sizeof(Text), "%.*s", static_cast<int>(nColumns), pLine);
	else
	{
		char Preset[24];
		GetPresetName(Preset, sizeof(Preset));
		snprintf(Text, sizeof(Text), "%03u %.*s", static_cast<unsigned>(m_nProgram) + 1, static_cast<int>(nColumns - 4), Preset);
	}
	LCD.Print(Text, 0, 0, true, false);

	if (LCD.Height() < 2)
		return;
	snprintf(Text, sizeof(Text), "%-18s", CNukedSC55Core::GetModelName(m_Models[m_nModelIndex]));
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

size_t CSC55Synth::GetVariantCount() const
{
	return m_pCore ? m_nModels : 0;
}

size_t CSC55Synth::GetVariantIndex() const
{
	return m_nModelIndex;
}

void CSC55Synth::GetVariantName(char* pBuffer, size_t nSize) const
{
	if (nSize)
		snprintf(pBuffer, nSize, "%s", m_nModels ? CNukedSC55Core::GetModelName(m_Models[m_nModelIndex]) : "");
}

bool CSC55Synth::SetVariant(size_t nIndex)
{
	if (!m_pCore || nIndex >= m_nModels)
		return false;
	if (nIndex == m_nModelIndex && m_pCore->IsRunning())
		return true;

	// Jiný model = nové načtení ROM a restart emulátoru; když selže, vrátí se původní
	const size_t nPrevious = m_nModelIndex;
	if (StartModel(m_Models[nIndex]))
	{
		m_nModelIndex = nIndex;
		return true;
	}
	StartModel(m_Models[nPrevious]);
	return false;
}

size_t CSC55Synth::GetPresetCount() const
{
	if (!m_pCore)
		return 0;
	return IsJV880() ? JV880PatchCount : SCProgramCount;
}

size_t CSC55Synth::GetPresetIndex() const
{
	return m_nProgram;
}

void CSC55Synth::GetPresetName(char* pBuffer, size_t nSize) const
{
	if (!nSize)
		return;

	const unsigned nNumber = static_cast<unsigned>(m_nProgram) + 1;
	if (!m_pCore)
	{
		pBuffer[0] = '\0';
		return;
	}

	if (IsJV880())
	{
		// Displej JV-880 v režimu Patch: "I01:JV Strings    [U001]" – název se
		// převezme, jen když displej ukazuje právě sledované číslo
		char Token[8];
		snprintf(Token, sizeof(Token), "I%02u", nNumber);
		char Line[25];
		snprintf(Line, sizeof(Line), "%s", m_pCore->GetLCDLine(1));
		const char* pName = strncmp(Line, Token, 3) == 0 ? Line + 3 : nullptr;
		if (pName)
		{
			while (*pName == ':' || *pName == ' ')
				++pName;
			const char* pEnd = strchr(pName, '[');
			size_t nLength = pEnd ? static_cast<size_t>(pEnd - pName) : strlen(pName);
			while (nLength && pName[nLength - 1] == ' ')
				--nLength;
			if (nLength)
			{
				snprintf(pBuffer, nSize, "%.*s", static_cast<int>(nLength), pName);
				return;
			}
		}
		snprintf(pBuffer, nSize, "Patch I%02u", nNumber);
		return;
	}

	// SC-55: název nástroje z displeje (" 01 081 Square Wave"), když ukazuje part 1
	// a sledované číslo programu; jinak tabulka GS v jádře
	char Line[24];
	snprintf(Line, sizeof(Line), "%s", m_pCore->GetLCDLine(0));
	char Token[8];
	snprintf(Token, sizeof(Token), "01 %03u ", nNumber);
	const char* pName = strstr(Line, Token);
	if (pName && pName <= Line + 1)
	{
		pName += strlen(Token);
		size_t nLength = strlen(pName);
		while (nLength && pName[nLength - 1] == ' ')
			--nLength;
		if (nLength)
		{
			snprintf(pBuffer, nSize, "%.*s", static_cast<int>(nLength), pName);
			return;
		}
	}
	snprintf(pBuffer, nSize, "%s", CNukedSC55Core::GetProgramName(m_nProgram));
}

bool CSC55Synth::SetPreset(size_t nIndex)
{
	if (!m_pCore || nIndex >= GetPresetCount())
		return false;

	// Program change na kanálu 1 jako z MIDI (u JV-880 v režimu Patch = vnitřní patch)
	const u32 nMessage = (0xC0 | PresetChannel) | (static_cast<u32>(nIndex) << 8);
	m_Lock.Acquire();
	m_pCore->ShortMessage(nMessage);
	m_Lock.Release();

	m_nProgram = static_cast<u8>(nIndex);
	return true;
}
