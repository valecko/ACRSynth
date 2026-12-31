//
// sc88synth.cpp
//
// ACRSynth: engine SC-88 – obal jádra CSC88Core (nalezení ROM na SD podle CRC32,
// výběr modelu, zámek, hlasitost, limiter, zátěž, OLED).
//
// This file is part of ACRSynth (mt32-pi fork), GPLv3+.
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
#include "synth/sc88synth.h"
#include "utility.h"

LOGMODULE("sc88");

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
}

CSC88Synth::CSC88Synth(unsigned nSampleRate)
	: CSynthBase(nSampleRate),
	  m_pCore(nullptr),
	  m_nGain(1.0f),
	  m_nVolume(1.0f),
	  m_nSilentFrames(0),
	  m_RomPath{},
	  m_RomFiles{},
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

CSC88Synth::~CSC88Synth()
{
	delete m_pCore;
}

bool CSC88Synth::ReadFile(const char* pName, u8* pBuffer, size_t nSize) const
{
	char Path[160];
	snprintf(Path, sizeof(Path), "%s/%s", m_RomPath, pName);
	FIL File;
	if (f_open(&File, Path, FA_READ | FA_OPEN_EXISTING) != FR_OK)
		return false;
	UINT nRead = 0;
	const bool bRead = f_size(&File) == nSize && f_read(&File, pBuffer, nSize, &nRead) == FR_OK && nRead == nSize;
	f_close(&File);
	return bRead;
}

// Projde složku ROM: soubory s velikostí ze sady MAME se poznají podle CRC32
// (název nerozhoduje); první nalezený soubor dané položky vyhrává
void CSC88Synth::ScanRoms()
{
	size_t nCount = 0;
	const CSC88Core::TRomInfo* pTable = CSC88Core::GetRomTable(nCount);
	u8* pBuffer = new (std::nothrow) u8[0x400000];
	if (!pBuffer)
		return;

	DIR Dir;
	FILINFO FileInfo;
	FRESULT Result = f_findfirst(&Dir, &FileInfo, m_RomPath, "*");
	while (Result == FR_OK && *FileInfo.fname)
	{
		const size_t nSize = static_cast<size_t>(FileInfo.fsize);
		bool bKnownSize = false;
		for (size_t i = 0; i < nCount; ++i)
			bKnownSize = bKnownSize || pTable[i].nSize == nSize;

		if (!(FileInfo.fattrib & (AM_DIR | AM_HID | AM_SYS)) && bKnownSize && strlen(FileInfo.fname) < sizeof(m_RomFiles[0]) &&
		    ReadFile(FileInfo.fname, pBuffer, nSize))
		{
			const CSC88Core::TRomInfo* pInfo = CSC88Core::FindRom(CSC88Core::CRC32(pBuffer, nSize), nSize);
			const size_t nIndex = pInfo ? static_cast<size_t>(pInfo - pTable) : MaxRoms;
			if (nIndex < MaxRoms && !m_RomFiles[nIndex][0])
			{
				snprintf(m_RomFiles[nIndex], sizeof(m_RomFiles[nIndex]), "%s", FileInfo.fname);
				LOGDBG("%s = %s", FileInfo.fname, pInfo->pName);
			}
		}
		Result = f_findnext(&Dir, &FileInfo);
	}
	f_closedir(&Dir);
	delete[] pBuffer;

	// Varianty = modely s firmwarem a všemi vlnovými ROM
	m_nModels = 0;
	for (size_t m = 0; m < ModelCount; ++m)
	{
		const TModel Model = static_cast<TModel>(m);
		bool bProgram = false;
		unsigned nChips = 0;
		for (size_t i = 0; i < nCount && i < MaxRoms; ++i)
			if (pTable[i].Model == Model && m_RomFiles[i][0])
			{
				if (pTable[i].nChip < 0)
					bProgram = true;
				else
					nChips |= 1u << pTable[i].nChip;
			}
		if (bProgram && nChips == (1u << CSC88Core::GetWaveChipCount(Model)) - 1)
			m_Models[m_nModels++] = Model;
		else if (bProgram || nChips)
			LOGWARN("%s: incomplete ROM set in %s", CSC88Core::GetModelName(Model), m_RomPath);
	}
}

bool CSC88Synth::HasModel(TModel Model) const
{
	for (size_t i = 0; i < m_nModels; ++i)
		if (m_Models[i] == Model)
			return true;
	return false;
}

bool CSC88Synth::Initialize()
{
#if !defined(_WIN32) && !defined(ACR_HOST_FATFS)
	// Emulace H8/510 + XP potřebuje 1,5–4 jádra Pi 3 (README_SC88.md, „Zátěž“); na PC
	// běží (Windows i hostitelský build přehrávače, ACR_HOST_FATFS z win/shim)
	m_pInitError = "Too slow for Pi 3";
	LOGWARN("SC-88 emulation needs a PC (see README_SC88.md)");
	return false;
#else
	const CConfig* const pConfig = CConfig::Get();
	m_nGain = pConfig->SC88Gain;

	// rom_path: složka na SD kartě (bez "SD:"), nebo celá cesta se svazkem
	const char* pRomPath = pConfig->SC88RomPath;
	snprintf(m_RomPath, sizeof(m_RomPath), strchr(pRomPath, ':') ? "%s" : "SD:%s", pRomPath);

	ScanRoms();
	if (!m_nModels)
	{
		m_pInitError = "Missing SC-88 ROMs";
		LOGWARN("No complete SC-88 / SC-88Pro ROM set in %s (see README_SC88.md)", m_RomPath);
		return false;
	}

	// [sc88] model: auto = SC-88Pro, když má ROM, jinak SC-88
	const char* pModel = pConfig->SC88Model;
	size_t nStart = HasModel(TModel::SC88Pro) && m_Models[0] != TModel::SC88Pro ? 1 : 0;
	if (strcmp(pModel, "sc88") == 0 || strcmp(pModel, "sc88pro") == 0)
	{
		const TModel Wanted = strcmp(pModel, "sc88") == 0 ? TModel::SC88 : TModel::SC88Pro;
		if (HasModel(Wanted))
			nStart = m_Models[0] == Wanted ? 0 : 1;
		else
			LOGWARN("Model '%s' not available, using %s", pModel, CSC88Core::GetModelName(m_Models[nStart]));
	}

	m_pCore = new (std::nothrow) CSC88Core(m_nSampleRate);
	if (!m_pCore)
		return false;

	// Když vybraný model nenaběhne, zkusí se druhý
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
	m_pInitError = "SC-88 boot failed";
	return false;
#endif
}

bool CSC88Synth::StartModel(TModel Model)
{
	size_t nCount = 0;
	const CSC88Core::TRomInfo* pTable = CSC88Core::GetRomTable(nCount);
	const size_t nProgramSize = CSC88Core::GetProgramSize(Model);
	const size_t nChipSize = CSC88Core::GetWaveChipSize(Model);

	u8* pProgram = new (std::nothrow) u8[nProgramSize];
	if (!pProgram)
		return false;

	// Jádro přestane hrát (ticho), vlnové ROM se čtou mimo zámek přímo do jeho bufferu
	m_Lock.Acquire();
	u8* pWave = m_pCore->PrepareWave(Model);
	m_Lock.Release();

	bool bProgram = false, bSwap = false, bWave = pWave != nullptr;
	const char* pVersion = "";
	for (size_t i = 0; i < nCount && i < MaxRoms; ++i)
	{
		if (pTable[i].Model != Model || !m_RomFiles[i][0])
			continue;
		if (pTable[i].nChip < 0)
		{
			if (!bProgram && ReadFile(m_RomFiles[i], pProgram, nProgramSize))
			{
				bProgram = true;
				bSwap = pTable[i].bWordSwap;
				pVersion = pTable[i].pVersion;
			}
		}
		else if (bWave)
			bWave = ReadFile(m_RomFiles[i], pWave + pTable[i].nChip * nChipSize, nChipSize);
	}
	if (!bProgram || !bWave)
	{
		delete[] pProgram;
		LOGWARN("%s: cannot read the ROMs in %s", CSC88Core::GetModelName(Model), m_RomPath);
		return false;
	}

	const unsigned nStart = CTimer::GetClockTicks();
	m_Lock.Acquire();
	const bool bResult = m_pCore->Start(Model, pProgram, nProgramSize, bSwap);
	m_nProgram = 0;
	m_nSilentFrames = 0;
	m_Lock.Release();
	const unsigned nMillis = (CTimer::GetClockTicks() - nStart) / 1000;
	delete[] pProgram;

	if (!bResult)
	{
		LOGWARN("%s: firmware %s did not start", CSC88Core::GetModelName(Model), pVersion);
		return false;
	}

	LOGNOTE("%s firmware %s running (boot %u ms emulated, %u ms)", CSC88Core::GetModelName(Model), pVersion,
	        m_pCore->GetBootMillis(), nMillis);
	return true;
}

void CSC88Synth::HandleMIDIShortMessage(u32 nMessage)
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

	// CC 74 / 71 / 73 / 72 (knoby jasu, rezonance, náběhu a doznění) SC-88
	// nezná: převedou se na GS NRPN 01 20 / 21 / 63 / 66 a výběr NRPN se pak zruší
	const u8 nCC = (nMessage >> 8) & 0x7F;
	const u8 nNRPN = (nStatus & 0xF0) != 0xB0 ? 0 : nCC == 74 ? 0x20 : nCC == 71 ? 0x21 : nCC == 73 ? 0x63 : nCC == 72 ? 0x66 : 0;

	m_Lock.Acquire();
	if (nNRPN)
	{
		const u8 nValue = (nMessage >> 16) & 0x7F;
		const u8 NRPN[] = {nStatus, 99, 0x01, nStatus, 98, nNRPN, nStatus, 6, nValue, nStatus, 99, 0x7F, nStatus, 98, 0x7F};
		m_pCore->SysEx(NRPN, sizeof(NRPN));
	}
	else
		m_pCore->ShortMessage(nMessage);
	m_Lock.Release();

	if (nStatus == (0xC0 | PresetChannel))
		m_nProgram = (nMessage >> 8) & 0x7F;

	CSynthBase::HandleMIDIShortMessage(nMessage);
}

void CSC88Synth::HandleMIDISysExMessage(const u8* pData, size_t nSize)
{
	// GS reset a další SysEx jdou rovnou do emulovaného sub-CPU
	m_Lock.Acquire();
	m_pCore->SysEx(pData, nSize);
	m_Lock.Release();
}

bool CSC88Synth::IsActive()
{
	return m_nSilentFrames < m_nSampleRate;
}

void CSC88Synth::AllSoundOff()
{
	m_Lock.Acquire();
	m_pCore->AllNotesOff();
	m_Lock.Release();

	CSynthBase::AllSoundOff();
}

void CSC88Synth::SetMasterVolume(u8 nVolume)
{
	m_Lock.Acquire();
	m_nVolume = Utility::Clamp(nVolume, static_cast<u8>(0), static_cast<u8>(100)) / 100.0f;
	m_Lock.Release();
}

size_t CSC88Synth::Render(float* pOutBuffer, size_t nFrames)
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

size_t CSC88Synth::Render(s16* pOutBuffer, size_t nFrames)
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

void CSC88Synth::ReportStatus() const
{
	if (!m_pUI)
		return;

	char Model[16], Preset[24], Text[48];
	GetVariantName(Model, sizeof(Model));
	GetPresetName(Preset, sizeof(Preset));
	snprintf(Text, sizeof(Text), "%s %s", Model, Preset);
	m_pUI->ShowSystemMessage(Text);
}

void CSC88Synth::UpdateLCD(CLCD& LCD, unsigned int nTicks)
{
	if (m_bLoadReport)
	{
		LOGNOTE("Render load %u%% (max %u%%), %u voices, %u MIDI bytes queued", m_nReportLoad, m_nReportMaxLoad,
		        m_pCore ? m_pCore->GetActiveVoices() : 0, m_pCore ? m_pCore->GetPendingMIDIBytes() : 0);
		m_bLoadReport = false;
	}

	const unsigned nColumns = LCD.GetType() == CLCD::TType::Graphical ? 21 : LCD.Width();
	char Text[48], Preset[24];

	// Řádek 1 = číslo a název programu kanálu 1, řádek 2 = model a hlasy čipu XP,
	// vpravo úroveň výstupu
	GetPresetName(Preset, sizeof(Preset));
	snprintf(Text, sizeof(Text), "%03u %.*s", static_cast<unsigned>(m_nProgram) + 1, static_cast<int>(nColumns - 4), Preset);
	LCD.Print(Text, 0, 0, true, false);

	if (LCD.Height() < 2)
		return;
	const unsigned nVoices = m_pCore ? m_pCore->GetActiveVoices() : 0;
	char Model[16];
	GetVariantName(Model, sizeof(Model));
	snprintf(Text, sizeof(Text), "%-8s %2u voices  ", Model, nVoices);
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

size_t CSC88Synth::GetVariantCount() const
{
	return m_pCore ? m_nModels : 0;
}

size_t CSC88Synth::GetVariantIndex() const
{
	return m_nModelIndex;
}

void CSC88Synth::GetVariantName(char* pBuffer, size_t nSize) const
{
	if (nSize)
		snprintf(pBuffer, nSize, "%s", m_nModels ? CSC88Core::GetModelName(m_Models[m_nModelIndex]) : "");
}

bool CSC88Synth::SetVariant(size_t nIndex)
{
	if (!m_pCore || nIndex >= m_nModels)
		return false;
	if (nIndex == m_nModelIndex && m_pCore->IsRunning())
		return true;

	// Jiný model = nové načtení ROM a náběh firmwaru; když selže, vrátí se původní
	const size_t nPrevious = m_nModelIndex;
	if (StartModel(m_Models[nIndex]))
	{
		m_nModelIndex = nIndex;
		return true;
	}
	StartModel(m_Models[nPrevious]);
	return false;
}

size_t CSC88Synth::GetPresetCount() const
{
	return m_pCore ? CSC88Core::ProgramCount : 0;
}

size_t CSC88Synth::GetPresetIndex() const
{
	return m_nProgram;
}

void CSC88Synth::GetPresetName(char* pBuffer, size_t nSize) const
{
	if (nSize)
		snprintf(pBuffer, nSize, "%s", m_pCore ? CSC88Core::GetProgramName(m_nProgram) : "");
}

bool CSC88Synth::SetPreset(size_t nIndex)
{
	if (!m_pCore)
		return false;

	// Program change na kanálu 1 jako z MIDI; index mimo rozsah se zabalí
	nIndex %= CSC88Core::ProgramCount;
	const u32 nMessage = (0xC0 | PresetChannel) | (static_cast<u32>(nIndex) << 8);
	m_Lock.Acquire();
	m_pCore->ShortMessage(nMessage);
	m_Lock.Release();

	m_nProgram = static_cast<u8>(nIndex);
	return true;
}
