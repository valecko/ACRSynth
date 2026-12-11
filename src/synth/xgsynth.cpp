//
// xgsynth.cpp
//
// ACRSynth: engine XG – obal jádra CXGCore (výběr modelu podle ROM na SD, načtení
// ROM, zámek, hlasitost, limiter, zátěž, OLED).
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
#include "synth/xgsynth.h"
#include "utility.h"

LOGMODULE("xg");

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

	// Hodnoty klíče [xg] model, pořadí CXGCore::TModel
	const char* const ModelKeys[] = {"db50xg", "mu10", "mu50"};

	// Firmware modelu (názvy souborů jako v MAME)
	const char* const FirmwareNames[] = {"xr253a0.ic7", "xs289a0.ic07", "xr174c0.ic7"};
	static_assert(sizeof(ModelKeys) / sizeof(ModelKeys[0]) == static_cast<size_t>(CXGCore::TModel::Count),
	              "one [xg] model key per model");
	static_assert(sizeof(FirmwareNames) / sizeof(FirmwareNames[0]) == static_cast<size_t>(CXGCore::TModel::Count),
	              "firmware names per model");

	// Vlnová ROM (stejný obsah u všech modelů): MU10 jeden 4MB čip, DB50XG a
	// MU50 dvě 2MB poloviny
	const char* const WaveSets[][2] = {
		{"xr709a0.ic11", nullptr},
		{"xq730b0.ic9", "xq731b0.ic10"},
		{"xq057c0.ic18", "xq058c0.ic19"},
	};

	bool FileExists(const char* pDirectory, const char* pName)
	{
		char Path[128];
		snprintf(Path, sizeof(Path), "%s/%s", pDirectory, pName);
		FILINFO Info;
		return f_stat(Path, &Info) == FR_OK;
	}

	// Celý soubor očekávané velikosti do pBuffer (false = chybí, jiná velikost)
	bool ReadFile(const char* pDirectory, const char* pName, u8* pBuffer, size_t nExpected)
	{
		char Path[128];
		snprintf(Path, sizeof(Path), "%s/%s", pDirectory, pName);

		FIL File;
		if (f_open(&File, Path, FA_READ | FA_OPEN_EXISTING) != FR_OK)
			return false;

		const size_t nSize = f_size(&File);
		UINT nRead = 0;
		const bool bOk = nSize == nExpected && f_read(&File, pBuffer, nSize, &nRead) == FR_OK && nRead == nSize;
		f_close(&File);
		if (!bOk)
			LOGWARN("%s: cannot read %u bytes (size %u)", Path, static_cast<unsigned>(nExpected), static_cast<unsigned>(nSize));
		return bOk;
	}

	const char* FindFirmware(const char* pDirectory, CXGCore::TModel Model)
	{
		const char* pName = FirmwareNames[static_cast<size_t>(Model)];
		return FileExists(pDirectory, pName) ? pName : nullptr;
	}
}

CXGSynth::CXGSynth(unsigned nSampleRate)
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

CXGSynth::~CXGSynth()
{
	delete m_pCore;
}

bool CXGSynth::Initialize()
{
	const CConfig* const pConfig = CConfig::Get();
	m_nGain = pConfig->XGGain;

	// rom_path: složka na SD kartě (bez "SD:"), nebo celá cesta se svazkem
	const char* pRomPath = pConfig->XGRomPath;
	snprintf(m_RomPath, sizeof(m_RomPath), strchr(pRomPath, ':') ? "%s" : "SD:%s", pRomPath);

	bool bWave = false;
	for (const auto& Set : WaveSets)
		bWave = bWave || (FileExists(m_RomPath, Set[0]) && (!Set[1] || FileExists(m_RomPath, Set[1])));

	// Varianty = modely s firmwarem
	m_nModels = 0;
	for (size_t i = 0; i < ModelCount; ++i)
		if (FindFirmware(m_RomPath, static_cast<TModel>(i)))
			m_Models[m_nModels++] = static_cast<TModel>(i);

	if (!bWave || !m_nModels)
	{
		m_pInitError = "Missing XG ROMs";
		LOGWARN("No %s in %s (see README_XG.md)", bWave ? "XG firmware" : "XG wave ROM", m_RomPath);
		return false;
	}

	// [xg] model: auto = první dostupný
	const char* pModel = pConfig->XGModel;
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
			LOGWARN("Model '%s' not available, using %s", pModel, CXGCore::GetModelName(m_Models[0]));
	}

	m_pCore = new (std::nothrow) CXGCore(m_nSampleRate);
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
	m_pInitError = "XG boot failed";
	return false;
}

// Vlnová ROM do nového bufferu 4 MB (první úplná sada), nullptr = chyba
u8* CXGSynth::LoadWave()
{
	u8* pWave = new (std::nothrow) u8[CXGCore::WaveSize];
	if (!pWave)
		return nullptr;

	for (const auto& Set : WaveSets)
	{
		if (!FileExists(m_RomPath, Set[0]) || (Set[1] && !FileExists(m_RomPath, Set[1])))
			continue;
		const size_t nPart = Set[1] ? CXGCore::WaveSize / 2 : CXGCore::WaveSize;
		if (ReadFile(m_RomPath, Set[0], pWave, nPart) && (!Set[1] || ReadFile(m_RomPath, Set[1], pWave + nPart, nPart)))
			return pWave;
	}

	delete[] pWave;
	return nullptr;
}

bool CXGSynth::StartModel(TModel Model)
{
	const char* pName = FindFirmware(m_RomPath, Model);
	if (!pName)
		return false;

	// Soubory mimo zámek (čtení z SD trvá), jádro si je zkopíruje
	u8* pFirmware = new (std::nothrow) u8[CXGCore::FirmwareSize];
	const bool bFirmware = pFirmware && ReadFile(m_RomPath, pName, pFirmware, CXGCore::FirmwareSize);
	u8* pWave = bFirmware ? LoadWave() : nullptr;
	if (!pWave)
	{
		delete[] pFirmware;
		LOGWARN("%s: cannot load ROMs from %s", CXGCore::GetModelName(Model), m_RomPath);
		return false;
	}

	const unsigned nStart = CTimer::GetClockTicks();
	m_Lock.Acquire();
	const bool bResult = m_pCore->Start(Model, pFirmware, CXGCore::FirmwareSize, pWave, CXGCore::WaveSize);
	m_nProgram = 0;
	m_nSilentFrames = 0;
	m_Lock.Release();
	const unsigned nMillis = (CTimer::GetClockTicks() - nStart) / 1000;

	delete[] pWave;
	delete[] pFirmware;

	if (!bResult)
	{
		LOGWARN("%s: firmware %s/%s did not start (wrong ROM?)", CXGCore::GetModelName(Model), m_RomPath, pName);
		return false;
	}

	LOGNOTE("%s running from %s/%s (boot %u ms emulated, %u ms)", CXGCore::GetModelName(Model), m_RomPath, pName,
	        m_pCore->GetBootMillis(), nMillis);
	return true;
}

void CXGSynth::HandleMIDIShortMessage(u32 nMessage)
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

void CXGSynth::HandleMIDISysExMessage(const u8* pData, size_t nSize)
{
	// GM reset and other SysEx go straight to the emulated firmware
	m_Lock.Acquire();
	m_pCore->SysEx(pData, nSize);
	m_Lock.Release();
}

bool CXGSynth::IsActive()
{
	return m_nSilentFrames < m_nSampleRate;
}

void CXGSynth::AllSoundOff()
{
	m_Lock.Acquire();
	m_pCore->AllNotesOff();
	m_Lock.Release();

	CSynthBase::AllSoundOff();
}

void CXGSynth::SetMasterVolume(u8 nVolume)
{
	m_Lock.Acquire();
	m_nVolume = Utility::Clamp(nVolume, static_cast<u8>(0), static_cast<u8>(100)) / 100.0f;
	m_Lock.Release();
}

size_t CXGSynth::Render(float* pOutBuffer, size_t nFrames)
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

size_t CXGSynth::Render(s16* pOutBuffer, size_t nFrames)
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

void CXGSynth::ReportStatus() const
{
	if (!m_pUI)
		return;

	char Model[16], Preset[24], Text[48];
	GetVariantName(Model, sizeof(Model));
	GetPresetName(Preset, sizeof(Preset));
	snprintf(Text, sizeof(Text), "%s %s", Model, Preset);
	m_pUI->ShowSystemMessage(Text);
}

void CXGSynth::UpdateLCD(CLCD& LCD, unsigned int nTicks)
{
	if (m_bLoadReport)
	{
		LOGNOTE("Render load %u%% (max %u%%), %u voices", m_nReportLoad, m_nReportMaxLoad,
		        m_pCore ? m_pCore->GetActiveVoices() : 0);
		m_bLoadReport = false;
	}

	const unsigned nColumns = LCD.GetType() == CLCD::TType::Graphical ? 21 : LCD.Width();
	char Text[48], Preset[24];

	// Řádek 1 = číslo a název programu kanálu 1, řádek 2 = model a hlasy čipu,
	// vpravo úroveň výstupu
	GetPresetName(Preset, sizeof(Preset));
	snprintf(Text, sizeof(Text), "%03u %.*s", static_cast<unsigned>(m_nProgram) + 1, static_cast<int>(nColumns - 4), Preset);
	LCD.Print(Text, 0, 0, true, false);

	if (LCD.Height() < 2)
		return;
	const unsigned nVoices = m_pCore ? m_pCore->GetActiveVoices() : 0;
	char Model[16];
	GetVariantName(Model, sizeof(Model));
	snprintf(Text, sizeof(Text), "%-6s %2u voices    ", Model, nVoices);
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

size_t CXGSynth::GetVariantCount() const
{
	return m_pCore ? m_nModels : 0;
}

size_t CXGSynth::GetVariantIndex() const
{
	return m_nModelIndex;
}

void CXGSynth::GetVariantName(char* pBuffer, size_t nSize) const
{
	if (nSize)
		snprintf(pBuffer, nSize, "%s", m_nModels ? CXGCore::GetModelName(m_Models[m_nModelIndex]) : "");
}

bool CXGSynth::SetVariant(size_t nIndex)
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

size_t CXGSynth::GetPresetCount() const
{
	return m_pCore ? CXGCore::ProgramCount : 0;
}

size_t CXGSynth::GetPresetIndex() const
{
	return m_nProgram;
}

void CXGSynth::GetPresetName(char* pBuffer, size_t nSize) const
{
	if (nSize)
		snprintf(pBuffer, nSize, "%s", m_pCore ? CXGCore::GetProgramName(m_nProgram) : "");
}

bool CXGSynth::SetPreset(size_t nIndex)
{
	if (!m_pCore || nIndex >= CXGCore::ProgramCount)
		return false;

	// Program change na kanálu 1 jako z MIDI
	const u32 nMessage = (0xC0 | PresetChannel) | (static_cast<u32>(nIndex) << 8);
	m_Lock.Acquire();
	m_pCore->ShortMessage(nMessage);
	m_Lock.Release();

	m_nProgram = static_cast<u8>(nIndex);
	return true;
}
