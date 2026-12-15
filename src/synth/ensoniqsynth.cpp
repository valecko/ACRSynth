//
// ensoniqsynth.cpp
//
// ACRSynth: engine Ensoniq – obal jádra CEnsoniqCore (načtení ROM z SD, výběr
// modelu, zámek, hlasitost, limiter, zátěž, OLED).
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
#include "synth/ensoniqsynth.h"
#include "utility.h"

LOGMODULE("ensoniq");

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
	// Firmware přijímá na základním kanálu 1 (tovární nastavení)
	constexpr u8 FirmwareChannel = 0;

	// Cesta k souboru ROM: rom_path/<model>/<soubor>; rom_path bez svazku = SD karta
	void RomPath(char* pPath, size_t nSize, CEnsoniqCore::TModel Model, const char* pName)
	{
		const char* pRomPath = CConfig::Get()->EnsoniqRomPath;
		snprintf(pPath, nSize, strchr(pRomPath, ':') ? "%s/%s/%s" : "SD:%s/%s/%s", pRomPath,
		         CEnsoniqCore::GetModelDir(Model), pName);
	}

	bool FileExists(CEnsoniqCore::TModel Model, const char* pName)
	{
		if (!pName)
			return false;
		char Path[160];
		RomPath(Path, sizeof(Path), Model, pName);
		FILINFO Info;
		return f_stat(Path, &Info) == FR_OK;
	}

	// Celý soubor do paměti; nullptr = chybí nebo nejde přečíst
	u8* ReadFile(CEnsoniqCore::TModel Model, const char* pName, size_t& nSize)
	{
		char Path[160];
		RomPath(Path, sizeof(Path), Model, pName);
		FIL File;
		if (f_open(&File, Path, FA_READ | FA_OPEN_EXISTING) != FR_OK)
		{
			LOGWARN("%s not found (see README_ENSONIQ.md)", Path);
			return nullptr;
		}
		nSize = static_cast<size_t>(f_size(&File));
		u8* pData = nSize ? new (std::nothrow) u8[nSize] : nullptr;
		UINT nRead = 0;
		const bool bRead = pData && f_read(&File, pData, nSize, &nRead) == FR_OK && nRead == nSize;
		f_close(&File);
		if (!bRead)
		{
			delete[] pData;
			LOGWARN("Cannot read %s", Path);
			return nullptr;
		}
		return pData;
	}

	// Model v [ensoniq] model: auto, vfx, vfxsd, sd1, sd132 (nebo 1–4)
	int ParseModel(const char* pText)
	{
		for (int m = 0; m < CEnsoniqCore::ModelCount; ++m)
			if (strcasecmp(pText, CEnsoniqCore::GetModelDir(static_cast<CEnsoniqCore::TModel>(m))) == 0)
				return m;
		if (pText[0] >= '1' && pText[0] <= '4' && pText[1] == '\0')
			return pText[0] - '1';
		return -1;
	}
}

CEnsoniqSynth::TRomSet::~TRomSet()
{
	for (u8* p : pData)
		delete[] p;
}

CEnsoniqSynth::CEnsoniqSynth(unsigned nSampleRate)
	: CSynthBase(nSampleRate),
	  m_pCore(nullptr),
	  m_nModels(0),
	  m_nModelIndex(0),
	  m_nGain(1.0f),
	  m_nVolume(1.0f),
	  m_bEffects(false),
	  m_nChannel(0),
	  m_nSilentFrames(0),
	  m_nProgram(0),
	  m_nLoadMicros(0),
	  m_nLoadFrames(0),
	  m_nMaxLoadPercent(0),
	  m_bLoadReport(false),
	  m_nReportLoad(0),
	  m_nReportMaxLoad(0)
{
}

CEnsoniqSynth::~CEnsoniqSynth()
{
	delete m_pCore;
}

bool CEnsoniqSynth::HasRoms(CEnsoniqCore::TModel Model) const
{
	const CEnsoniqCore::TRomNames& N = CEnsoniqCore::GetRomNames(Model);
	bool bOS = false;
	for (int v = 0; v < 2 && !bOS; ++v)
		bOS = FileExists(Model, N.pOSHigh[v]) && FileExists(Model, N.pOSLow[v]);
	bool bWave = FileExists(Model, N.pWave0) && FileExists(Model, N.pWave1) && FileExists(Model, N.pNibbles);
	if (N.pWave2A)
		bWave = bWave && FileExists(Model, N.pWave2A) && FileExists(Model, N.pWave2B);
	return bOS && bWave;
}

// Načte ROM modelu; false = chybí nebo mají špatnou velikost (m_pInitError nastaven)
bool CEnsoniqSynth::LoadRoms(CEnsoniqCore::TModel Model, TRomSet& Set, CEnsoniqCore::TRoms& Roms)
{
	const CEnsoniqCore::TRomNames& N = CEnsoniqCore::GetRomNames(Model);

	// Firmware: první verze, jejíž oba soubory jsou na SD
	int nVersion = -1;
	for (int v = 0; v < 2 && nVersion < 0; ++v)
		if (FileExists(Model, N.pOSHigh[v]) && FileExists(Model, N.pOSLow[v]))
			nVersion = v;
	if (nVersion < 0)
	{
		m_pInitError = "Missing Ensoniq ROMs";
		return false;
	}

	const char* Names[7] = {N.pOSHigh[nVersion], N.pOSLow[nVersion], N.pWave0, N.pWave1, N.pNibbles, N.pWave2A, N.pWave2B};
	const size_t Sizes[7] = {0, 0, CEnsoniqCore::WaveSize, CEnsoniqCore::WaveSize, CEnsoniqCore::WaveSize,
	                         CEnsoniqCore::Wave2Size, CEnsoniqCore::Wave2Size};
	for (unsigned i = 0; i < 7; ++i)
	{
		if (!Names[i])
			continue;
		Set.pData[i] = ReadFile(Model, Names[i], Set.nSize[i]);
		if (!Set.pData[i])
		{
			m_pInitError = "Missing Ensoniq ROMs";
			return false;
		}
		// Firmware: 64 nebo 128 kB na soubor, vzorky přesně
		const bool bSizeOk = Sizes[i] ? Set.nSize[i] == Sizes[i]
		                              : (Set.nSize[i] == 0x10000 || Set.nSize[i] == 0x20000);
		if (!bSizeOk)
		{
			m_pInitError = "Wrong Ensoniq ROM size";
			LOGWARN("%s/%s: %u bytes", CEnsoniqCore::GetModelDir(Model), Names[i], static_cast<unsigned>(Set.nSize[i]));
			return false;
		}
		LOGDBG("%s/%s CRC32 %08x", CEnsoniqCore::GetModelDir(Model), Names[i], CEnsoniqCore::CRC32(Set.pData[i], Set.nSize[i]));
	}

	Roms.pOSHigh = Set.pData[0];
	Roms.nOSHighSize = Set.nSize[0];
	Roms.pOSLow = Set.pData[1];
	Roms.nOSLowSize = Set.nSize[1];
	Roms.pWave0 = Set.pData[2];
	Roms.pWave1 = Set.pData[3];
	Roms.pNibbles = Set.pData[4];
	Roms.pWave2A = Set.pData[5];
	Roms.pWave2B = Set.pData[6];
	LOGNOTE("%s firmware %s / %s", CEnsoniqCore::GetModelName(Model), Names[0], Names[1]);
	return true;
}

// Nastartuje model (jádro musí být zastavené: Musashi je jen jeden)
bool CEnsoniqSynth::StartModel(CEnsoniqCore::TModel Model)
{
	TRomSet Set;
	CEnsoniqCore::TRoms Roms;
	if (!LoadRoms(Model, Set, Roms))
		return false;

	CEnsoniqCore* pCore = new (std::nothrow) CEnsoniqCore(m_nSampleRate);
	if (!pCore)
	{
		m_pInitError = "Out of memory";
		return false;
	}
	pCore->SetEffects(m_bEffects);
	const unsigned nStart = CTimer::GetClockTicks();
	const bool bStarted = pCore->Start(Model, Roms);
	const unsigned nMillis = (CTimer::GetClockTicks() - nStart) / 1000;
	if (!bStarted)
	{
		delete pCore;
		m_pInitError = "Ensoniq boot failed";
		LOGWARN("%s firmware did not start (wrong ROM?)", CEnsoniqCore::GetModelName(Model));
		return false;
	}

	LOGNOTE("%s running (boot %u ms emulated, %u ms), %u voices, effects %s", CEnsoniqCore::GetModelName(Model),
	        pCore->GetBootMillis(), nMillis, pCore->GetVoices(), m_bEffects ? "on" : "off");
	if (pCore->GetUnmappedAccesses())
		LOGDBG("%u unmapped accesses (last %06x)", pCore->GetUnmappedAccesses(), pCore->GetLastUnmappedAddress());

	m_Lock.Acquire();
	m_pCore = pCore;
	m_nProgram = 0;
	m_Lock.Release();
	return true;
}

bool CEnsoniqSynth::Initialize()
{
	const CConfig* pConfig = CConfig::Get();
	m_nGain = pConfig->EnsoniqGain;
	m_bEffects = pConfig->EnsoniqEffects;
	m_nChannel = Utility::Clamp(pConfig->EnsoniqChannel, 0, 16);

	m_nModels = 0;
	for (int m = 0; m < CEnsoniqCore::ModelCount; ++m)
		if (HasRoms(static_cast<CEnsoniqCore::TModel>(m)))
			m_Models[m_nModels++] = static_cast<CEnsoniqCore::TModel>(m);
	if (m_nModels == 0)
	{
		m_pInitError = "Missing Ensoniq ROMs";
		LOGWARN("No Ensoniq ROMs in %s/vfx, vfxsd, sd1 or sd132 (see README_ENSONIQ.md)",
		        static_cast<const char*>(pConfig->EnsoniqRomPath));
		return false;
	}

	// Model z konfigurace, pokud má ROM; jinak první dostupný
	const int nWanted = ParseModel(pConfig->EnsoniqModel);
	m_nModelIndex = 0;
	for (unsigned i = 0; i < m_nModels; ++i)
		if (static_cast<int>(m_Models[i]) == nWanted)
			m_nModelIndex = i;
	if (nWanted >= 0 && static_cast<int>(m_Models[m_nModelIndex]) != nWanted)
		LOGWARN("No ROMs for model %s, using %s", static_cast<const char*>(pConfig->EnsoniqModel),
		        CEnsoniqCore::GetModelName(m_Models[m_nModelIndex]));

	return StartModel(m_Models[m_nModelIndex]);
}

void CEnsoniqSynth::HandleMIDIShortMessage(u32 nMessage)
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

	// Kanál: 0 = všechny, jinak jen zvolený; firmware dostane vše na kanálu 1
	const u8 nChannel = nStatus & 0x0F;
	if (m_nChannel && nChannel != m_nChannel - 1)
		return;
	u32 nForward = (nMessage & ~0x0Fu) | FirmwareChannel;

	// Program change: jen programy INT0–INT9, mimo rozsah dokola (modulo)
	if ((nStatus & 0xF0) == 0xC0)
	{
		const u8 nProgram = static_cast<u8>(((nMessage >> 8) & 0x7F) % CEnsoniqCore::PresetCount);
		nForward = (0xC0 | FirmwareChannel) | (static_cast<u32>(nProgram) << 8);
		m_nProgram = nProgram;
	}

	m_Lock.Acquire();
	if (m_pCore)
		m_pCore->ShortMessage(nForward);
	m_Lock.Release();

	CSynthBase::HandleMIDIShortMessage(nMessage);
}

void CEnsoniqSynth::HandleMIDISysExMessage(const u8* pData, size_t nSize)
{
	// SysEx Ensoniq (programy, parametry) jde přímo do firmwaru
	m_Lock.Acquire();
	if (m_pCore)
		m_pCore->SysEx(pData, nSize);
	m_Lock.Release();
}

bool CEnsoniqSynth::IsActive()
{
	return m_nSilentFrames < m_nSampleRate;
}

void CEnsoniqSynth::AllSoundOff()
{
	m_Lock.Acquire();
	if (m_pCore)
		m_pCore->AllNotesOff();
	m_Lock.Release();

	CSynthBase::AllSoundOff();
}

void CEnsoniqSynth::SetMasterVolume(u8 nVolume)
{
	m_Lock.Acquire();
	m_nVolume = Utility::Clamp(nVolume, static_cast<u8>(0), static_cast<u8>(100)) / 100.0f;
	m_Lock.Release();
}

size_t CEnsoniqSynth::Render(float* pOutBuffer, size_t nFrames)
{
	m_Lock.Acquire();

	if (!m_pCore)
	{
		// Přepínání modelu: ticho
		memset(pOutBuffer, 0, nFrames * 2 * sizeof(float));
		m_Lock.Release();
		return nFrames;
	}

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

size_t CEnsoniqSynth::Render(s16* pOutBuffer, size_t nFrames)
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

void CEnsoniqSynth::ReportStatus() const
{
	if (!m_pUI)
		return;

	char Preset[24], Text[48];
	GetPresetName(Preset, sizeof(Preset));
	snprintf(Text, sizeof(Text), "%s %s", m_nModels ? CEnsoniqCore::GetModelName(m_Models[m_nModelIndex]) : "Ensoniq", Preset);
	m_pUI->ShowSystemMessage(Text);
}

void CEnsoniqSynth::UpdateLCD(CLCD& LCD, unsigned int nTicks)
{
	if (m_bLoadReport)
	{
		LOGNOTE("Render load %u%% (max %u%%), %u voices, MIDI overruns %u", m_nReportLoad, m_nReportMaxLoad,
		        m_pCore ? m_pCore->GetActiveVoices() : 0, m_pCore ? m_pCore->GetMIDIOverruns() : 0);
		m_bLoadReport = false;
	}

	const unsigned nColumns = LCD.GetType() == CLCD::TType::Graphical ? 21 : LCD.Width();
	char Text[48], Preset[24];

	// Řádek 1 = banka, číslo a název programu, řádek 2 = model a znějící hlasy, vpravo úroveň
	GetPresetName(Preset, sizeof(Preset));
	snprintf(Text, sizeof(Text), "%-*.*s", static_cast<int>(nColumns), static_cast<int>(nColumns), Preset);
	LCD.Print(Text, 0, 0, true, false);

	if (LCD.Height() < 2)
		return;
	const unsigned nVoices = m_pCore ? m_pCore->GetActiveVoices() : 0;
	snprintf(Text, sizeof(Text), "%-8s %2u voices   ", m_nModels ? CEnsoniqCore::GetModelName(m_Models[m_nModelIndex]) : "",
	         nVoices);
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

size_t CEnsoniqSynth::GetVariantCount() const
{
	return m_nModels;
}

size_t CEnsoniqSynth::GetVariantIndex() const
{
	return m_nModelIndex;
}

void CEnsoniqSynth::GetVariantName(char* pBuffer, size_t nSize) const
{
	if (nSize)
		snprintf(pBuffer, nSize, "%s", m_nModels ? CEnsoniqCore::GetModelName(m_Models[m_nModelIndex]) : "");
}

// Přepnutí modelu: staré jádro se zastaví (ticho), nové naběhne (na Pi ~2 s)
bool CEnsoniqSynth::SetVariant(size_t nIndex)
{
	if (nIndex >= m_nModels)
		return false;
	if (nIndex == m_nModelIndex && m_pCore)
		return true;

	m_Lock.Acquire();
	CEnsoniqCore* pOld = m_pCore;
	m_pCore = nullptr;
	m_Lock.Release();
	delete pOld;

	const unsigned nOld = m_nModelIndex;
	m_nModelIndex = static_cast<unsigned>(nIndex);
	if (StartModel(m_Models[m_nModelIndex]))
		return true;

	// Nový model nenaběhl: zpět na předchozí
	m_nModelIndex = nOld;
	StartModel(m_Models[m_nModelIndex]);
	return false;
}

size_t CEnsoniqSynth::GetPresetCount() const
{
	return m_pCore ? CEnsoniqCore::PresetCount : 0;
}

size_t CEnsoniqSynth::GetPresetIndex() const
{
	return m_nProgram;
}

void CEnsoniqSynth::GetPresetName(char* pBuffer, size_t nSize) const
{
	if (!nSize)
		return;
	// "INT3-4 NAME": banka a číslo programu jako na panelu, název z VFD
	const unsigned nProgram = m_nProgram;
	const char* pName = m_pCore ? m_pCore->GetPresetName(nProgram) : "";
	snprintf(pBuffer, nSize, "INT%u-%u %s", nProgram / 6, nProgram % 6 + 1, pName);
}

bool CEnsoniqSynth::SetPreset(size_t nIndex)
{
	if (!m_pCore || nIndex >= CEnsoniqCore::PresetCount)
		return false;

	// Program change na kanálu firmwaru jako z MIDI
	const u32 nMessage = (0xC0 | FirmwareChannel) | (static_cast<u32>(nIndex) << 8);
	m_Lock.Acquire();
	if (m_pCore)
		m_pCore->ShortMessage(nMessage);
	m_Lock.Release();

	m_nProgram = static_cast<u8>(nIndex);
	return true;
}
