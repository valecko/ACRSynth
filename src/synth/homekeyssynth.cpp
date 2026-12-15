//
// homekeyssynth.cpp
//
// ACRSynth: engine Home Keys – obal jádra CHomeKeysCore (výběr modelu podle ROM
// na SD, načtení ROM, filtr kanálu, zámek, hlasitost, limiter, zátěž, OLED).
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
#include "synth/homekeyssynth.h"
#include "utility.h"

LOGMODULE("homekeys");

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

	// Cesta k ROM modelu (název souboru jako v MAME, nebo starší název ze sad MAME);
	// vrací false, když na SD není ani jeden
	bool RomFilePath(char* pBuffer, size_t nSize, const char* pDirectory, CHomeKeysCore::TModel Model)
	{
		const CHomeKeysCore::TModelInfo& Info = CHomeKeysCore::GetModelInfo(Model);
		FILINFO FileInfo;
		snprintf(pBuffer, nSize, "%s/%s", pDirectory, Info.pRomFileOld);
		if (f_stat(pBuffer, &FileInfo) == FR_OK)
			return true;
		snprintf(pBuffer, nSize, "%s/%s", pDirectory, Info.pRomFile);
		return f_stat(pBuffer, &FileInfo) == FR_OK;
	}

	bool RomExists(const char* pDirectory, CHomeKeysCore::TModel Model)
	{
		char Path[160];
		return RomFilePath(Path, sizeof(Path), pDirectory, Model);
	}
}

CHomeKeysSynth::CHomeKeysSynth(unsigned nSampleRate)
	: CSynthBase(nSampleRate),
	  m_pCore(nullptr),
	  m_nGain(1.0f),
	  m_nVolume(1.0f),
	  m_nChannel(0),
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

CHomeKeysSynth::~CHomeKeysSynth()
{
	delete m_pCore;
}

bool CHomeKeysSynth::Initialize()
{
	const CConfig* const pConfig = CConfig::Get();
	m_nGain = pConfig->HomeKeysGain;
	m_nChannel = pConfig->HomeKeysChannel;

	// rom_path: složka na SD kartě (bez "SD:"), nebo celá cesta se svazkem
	const char* pRomPath = pConfig->HomeKeysRomPath;
	snprintf(m_RomPath, sizeof(m_RomPath), strchr(pRomPath, ':') ? "%s" : "SD:%s", pRomPath);

	// Varianty = modely s ROM
	m_nModels = 0;
	for (size_t i = 0; i < ModelCount; ++i)
		if (RomExists(m_RomPath, static_cast<TModel>(i)))
			m_Models[m_nModels++] = static_cast<TModel>(i);

	if (!m_nModels)
	{
		m_pInitError = "No Home Keys ROM";
		LOGWARN("No keyboard ROM in %s (see README_HOMEKEYS.md)", m_RomPath);
		return false;
	}

	// [homekeys] model: auto = první dostupný
	const char* pModel = pConfig->HomeKeysModel;
	size_t nStart = 0;
	if (strcmp(pModel, "auto") != 0)
	{
		bool bFound = false;
		for (size_t i = 0; i < m_nModels && !bFound; ++i)
			if (strcmp(pModel, CHomeKeysCore::GetModelInfo(m_Models[i]).pKey) == 0)
			{
				nStart = i;
				bFound = true;
			}
		if (!bFound)
			LOGWARN("Model '%s' not available, using %s", pModel, CHomeKeysCore::GetModelName(m_Models[0]));
	}

	m_pCore = new (std::nothrow) CHomeKeysCore(m_nSampleRate);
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
	m_pInitError = "Home Keys boot failed";
	return false;
}

bool CHomeKeysSynth::StartModel(TModel Model)
{
	const CHomeKeysCore::TModelInfo& Info = CHomeKeysCore::GetModelInfo(Model);
	char Path[160];
	RomFilePath(Path, sizeof(Path), m_RomPath, Model);

	// Soubor mimo zámek (čtení z SD trvá), jádro si ho zkopíruje a dekóduje
	u8* pRom = new (std::nothrow) u8[Info.nRomSize];
	if (!pRom)
		return false;
	FIL File;
	bool bRead = false;
	if (f_open(&File, Path, FA_READ | FA_OPEN_EXISTING) == FR_OK)
	{
		UINT nRead = 0;
		bRead = f_size(&File) == Info.nRomSize && f_read(&File, pRom, Info.nRomSize, &nRead) == FR_OK && nRead == Info.nRomSize;
		f_close(&File);
	}
	if (!bRead)
	{
		delete[] pRom;
		LOGWARN("%s: cannot read %s (%u bytes expected)", Info.pName, Path, static_cast<unsigned>(Info.nRomSize));
		return false;
	}
	const u32 nCRC = CHomeKeysCore::CRC32(pRom, Info.nRomSize);
	if (nCRC != Info.nRomCRC32)
		LOGWARN("%s: %s CRC32 %08x, MAME expects %08x", Info.pName, Path, nCRC, Info.nRomCRC32);

	const unsigned nStart = CTimer::GetClockTicks();
	m_Lock.Acquire();
	const bool bResult = m_pCore->Start(Model, pRom, Info.nRomSize);
	m_nProgram = 0;
	m_nSilentFrames = 0;
	m_Lock.Release();
	const unsigned nMillis = (CTimer::GetClockTicks() - nStart) / 1000;
	delete[] pRom;

	if (!bResult)
	{
		LOGWARN("%s: firmware %s did not start (wrong ROM?)", Info.pName, Path);
		return false;
	}

	LOGNOTE("%s running from %s (boot %u ms emulated, %u ms)", Info.pName, Path, m_pCore->GetBootMillis(), nMillis);
	return true;
}

unsigned CHomeKeysSynth::PresetCount() const
{
	return m_pCore ? CHomeKeysCore::GetModelInfo(m_pCore->GetModel()).nPresets : 0;
}

void CHomeKeysSynth::HandleMIDIShortMessage(u32 nMessage)
{
	u8 nStatus = nMessage & 0xFF;

	// System reset
	if (nStatus == 0xFF)
	{
		AllSoundOff();
		return;
	}

	if (nStatus < 0x80 || nStatus >= 0xF0)
		return;

	// Filtr kanálu: vybraný kanál hraje jako kanál 1 kláves
	if (m_nChannel >= 1 && m_nChannel <= 16)
	{
		if ((nStatus & 0x0F) != m_nChannel - 1)
			return;
		nStatus &= 0xF0;
		nMessage = (nMessage & ~0xFFu) | nStatus;
	}

	// Program change mimo rozsah hlasů modelu se zabalí (modulo)
	if ((nStatus & 0xF0) == 0xC0)
	{
		const unsigned nCount = PresetCount();
		unsigned nProgram = (nMessage >> 8) & 0x7F;
		if (nCount && nProgram >= nCount)
			nProgram %= nCount;
		nMessage = nStatus | (nProgram << 8);
		if (nStatus == 0xC0)
			m_nProgram = static_cast<u8>(nProgram);
	}

	m_Lock.Acquire();
	m_pCore->ShortMessage(nMessage);
	m_Lock.Release();

	CSynthBase::HandleMIDIShortMessage(nMessage);
}

void CHomeKeysSynth::HandleMIDISysExMessage(const u8* pData, size_t nSize)
{
	// SysEx jde rovnou do emulovaného firmwaru
	m_Lock.Acquire();
	m_pCore->SysEx(pData, nSize);
	m_Lock.Release();
}

bool CHomeKeysSynth::IsActive()
{
	return m_nSilentFrames < m_nSampleRate;
}

void CHomeKeysSynth::AllSoundOff()
{
	m_Lock.Acquire();
	m_pCore->AllNotesOff();
	m_Lock.Release();

	CSynthBase::AllSoundOff();
}

void CHomeKeysSynth::SetMasterVolume(u8 nVolume)
{
	m_Lock.Acquire();
	m_nVolume = Utility::Clamp(nVolume, static_cast<u8>(0), static_cast<u8>(100)) / 100.0f;
	m_Lock.Release();
}

size_t CHomeKeysSynth::Render(float* pOutBuffer, size_t nFrames)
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

size_t CHomeKeysSynth::Render(s16* pOutBuffer, size_t nFrames)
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

void CHomeKeysSynth::ReportStatus() const
{
	if (!m_pUI)
		return;

	char Model[16], Preset[24], Text[48];
	GetVariantName(Model, sizeof(Model));
	GetPresetName(Preset, sizeof(Preset));
	snprintf(Text, sizeof(Text), "%s %s", Model, Preset);
	m_pUI->ShowSystemMessage(Text);
}

void CHomeKeysSynth::UpdateLCD(CLCD& LCD, unsigned int nTicks)
{
	if (m_bLoadReport)
	{
		LOGNOTE("Render load %u%% (max %u%%), %u voices", m_nReportLoad, m_nReportMaxLoad,
		        m_pCore ? m_pCore->GetActiveVoices() : 0);
		m_bLoadReport = false;
	}

	const unsigned nColumns = LCD.GetType() == CLCD::TType::Graphical ? 21 : LCD.Width();
	char Text[48], Preset[24];

	// Řádek 1 = číslo a název hlasu (číslování jako na panelu kláves),
	// řádek 2 = model a hlasy čipu, vpravo úroveň výstupu
	GetPresetName(Preset, sizeof(Preset));
	snprintf(Text, sizeof(Text), "%03u %.*s", static_cast<unsigned>(m_nProgram), static_cast<int>(nColumns - 4), Preset);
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

size_t CHomeKeysSynth::GetVariantCount() const
{
	return m_pCore ? m_nModels : 0;
}

size_t CHomeKeysSynth::GetVariantIndex() const
{
	return m_nModelIndex;
}

void CHomeKeysSynth::GetVariantName(char* pBuffer, size_t nSize) const
{
	if (nSize)
		snprintf(pBuffer, nSize, "%s", m_nModels ? CHomeKeysCore::GetModelName(m_Models[m_nModelIndex]) : "");
}

bool CHomeKeysSynth::SetVariant(size_t nIndex)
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

size_t CHomeKeysSynth::GetPresetCount() const
{
	return PresetCount();
}

size_t CHomeKeysSynth::GetPresetIndex() const
{
	return m_nProgram;
}

void CHomeKeysSynth::GetPresetName(char* pBuffer, size_t nSize) const
{
	if (!nSize)
		return;
	if (!m_pCore)
	{
		pBuffer[0] = '\0';
		return;
	}
	const char* pName = CHomeKeysCore::GetPresetName(m_pCore->GetModel(), m_nProgram);
	if (*pName)
		snprintf(pBuffer, nSize, "%s", pName);
	else
		snprintf(pBuffer, nSize, "Tone %03u", static_cast<unsigned>(m_nProgram));
}

bool CHomeKeysSynth::SetPreset(size_t nIndex)
{
	if (!m_pCore || nIndex >= PresetCount())
		return false;

	// Program change na kanálu 1 jako z MIDI
	const u32 nMessage = 0xC0 | (static_cast<u32>(nIndex) << 8);
	m_Lock.Acquire();
	m_pCore->ShortMessage(nMessage);
	m_Lock.Release();

	m_nProgram = static_cast<u8>(nIndex);
	return true;
}
