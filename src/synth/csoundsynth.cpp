//
// csoundsynth.cpp
//
// ACRSynth: engine Csound (viz csoundsynth.h). Banky a soubory .csd hledá a čte přes
// FatFs (na Pi SD karta, ve Windows složka vedle EXE); Csound dostane celý text .csd,
// sám žádné soubory neotevírá. Bez použitelného .csd Initialize() selže
// ("No Csound files" / "No valid .csd") a engine zůstane v menu jako nedostupný.
//
// This file is part of ACRSynth (mt32-pi fork), GPLv3+.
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
#include "synth/csound/csoundcore.h"
#include "synth/csoundsynth.h"
#include "utility.h"

LOGMODULE("csound");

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
	constexpr size_t MaxBanks = 32;
	constexpr size_t MaxPresets = 128;
	constexpr size_t MaxCsdSize = 256 * 1024;

	// Knoby CC 20-27 -> k1-k8, táhla CC 70-77 -> f1-f8, CC 7 -> f9
	const char* const ChannelNames[] = {"k1", "k2", "k3", "k4", "k5", "k6", "k7", "k8", "f1",
	                                    "f2", "f3", "f4", "f5", "f6", "f7", "f8", "f9"};

	int ChannelForCC(unsigned nCC)
	{
		if (nCC >= 20 && nCC <= 27)
			return static_cast<int>(nCC - 20);
		if (nCC >= 70 && nCC <= 77)
			return static_cast<int>(nCC - 70 + 8);
		if (nCC == 7)
			return 16;
		return -1;
	}

	bool HasCsdExtension(const char* pName)
	{
		const size_t nLength = strlen(pName);
		return nLength > 4 && pName[nLength - 4] == '.' && (pName[nLength - 3] | 0x20) == 'c' &&
		       (pName[nLength - 2] | 0x20) == 's' && (pName[nLength - 1] | 0x20) == 'd';
	}

	bool EqualsNoCase(const char* a, const char* b)
	{
		for (; *a && *b; ++a, ++b)
			if ((*a | 0x20) != (*b | 0x20))
				return false;
		return *a == *b;
	}

	// Banky (podsložky) nebo presety (*.csd), seřazené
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
			const char* pName = FileInfo.fname;
			const bool bDirectory = (FileInfo.fattrib & AM_DIR) != 0;
			if (!(FileInfo.fattrib & (AM_HID | AM_SYS)) && pName[0] != '.' && bDirectory == bDirectories &&
			    (bDirectories || HasCsdExtension(pName)))
				Names.push_back(pName);
			Result = f_findnext(&Dir, &FileInfo);
		}
		f_closedir(&Dir);
		std::sort(Names.begin(), Names.end());
		return Names;
	}

	// Celý soubor přes FatFs; prázdný řetězec = chyba
	std::string ReadFile(const std::string& Path)
	{
		std::string Text;
		FIL File;
		if (f_open(&File, Path.c_str(), FA_READ | FA_OPEN_EXISTING) != FR_OK)
			return Text;
		const FSIZE_t nSize = f_size(&File);
		if (nSize > 0 && nSize <= MaxCsdSize)
		{
			Text.resize(static_cast<size_t>(nSize));
			UINT nRead = 0;
			if (f_read(&File, &Text[0], static_cast<UINT>(nSize), &nRead) != FR_OK || nRead != nSize)
				Text.clear();
		}
		f_close(&File);
		return Text;
	}

	std::string PresetName(const std::string& File) { return File.substr(0, File.size() - 4); }
}

CCsoundSynth::CCsoundSynth(unsigned nSampleRate)
	: CSynthBase(nSampleRate),
	  m_pCore(nullptr),
	  m_nBank(0),
	  m_nPreset(0),
	  m_bLoaded(false),
	  m_nGain(1.0f),
	  m_nVolume(1.0f),
	  m_nCCVolume(1.0f),
	  m_nSilentFrames(0),
	  m_nVoices(0),
	  m_nLoadMicros(0),
	  m_nLoadFrames(0),
	  m_nMaxLoadPercent(0),
	  m_bLoadReport(false),
	  m_nReportLoad(0),
	  m_nReportMaxLoad(0)
{
	for (float& nValue : m_Channels)
		nValue = -1.0f;
}

CCsoundSynth::~CCsoundSynth()
{
	delete m_pCore;
}

bool CCsoundSynth::Initialize()
{
	const CConfig* const pConfig = CConfig::Get();

	m_nGain = pConfig->CsoundGain;
	m_pCore = new (std::nothrow) CCsoundCore;
	if (!m_pCore || !m_pCore->Initialize(m_nSampleRate))
	{
		m_pInitError = "Out of memory";
		LOGERR("Out of memory");
		return false;
	}

	// path: složka na SD kartě (bez "SD:"), nebo celá cesta se svazkem
	const char* pPath = pConfig->CsoundPath;
	char Directory[64];
	snprintf(Directory, sizeof(Directory), strchr(pPath, ':') ? "%s" : "SD:%s", pPath);
	m_Directory = Directory;
	m_Banks = ListDirectory(m_Directory, true, MaxBanks);
	LOGNOTE("%u Csound banks in %s", static_cast<unsigned>(m_Banks.size()), Directory);

	// Výchozí banka a preset podle [csound] bank / preset (názvy), jinak první, který
	// jde přeložit
	size_t nFirst = 0;
	for (size_t i = 0; i < m_Banks.size(); ++i)
		if (EqualsNoCase(m_Banks[i].c_str(), pConfig->CsoundBank))
			nFirst = i;
	bool bAnyPreset = false;
	for (size_t i = 0; i < m_Banks.size() && !m_bLoaded; ++i)
	{
		const size_t nBank = (nFirst + i) % m_Banks.size();
		const std::vector<std::string> Presets = ListPresets(nBank);
		bAnyPreset |= !Presets.empty();
		size_t nStart = 0;
		for (size_t j = 0; j < Presets.size(); ++j)
			if (i == 0 && EqualsNoCase(PresetName(Presets[j]).c_str(), pConfig->CsoundPreset))
				nStart = j;
		for (size_t j = 0; j < Presets.size() && !m_bLoaded; ++j)
			LoadPreset(nBank, Presets, (nStart + j) % Presets.size());
	}
	if (!m_bLoaded)
	{
		m_pInitError = bAnyPreset ? "No valid .csd" : "No Csound files";
		LOGWARN("%s: put Csound files (*.csd) in %s/<bank name>/", m_pInitError, Directory);
		return false;
	}
	return true;
}

std::vector<std::string> CCsoundSynth::ListPresets(size_t nBank) const
{
	if (nBank >= m_Banks.size())
		return {};
	return ListDirectory(m_Directory + "/" + m_Banks[nBank], false, MaxPresets);
}

bool CCsoundSynth::LoadPreset(size_t nBank, const std::vector<std::string>& Presets, size_t nIndex)
{
	if (nIndex >= Presets.size())
		return false;

	const std::string Path = m_Directory + "/" + m_Banks[nBank] + "/" + Presets[nIndex];
	const std::string Text = ReadFile(Path);
	if (Text.empty() || !CCsoundCore::IsCsdText(Text.data(), Text.size()))
	{
		LOGWARN("%s: not a Csound file", Path.c_str());
		return false;
	}

	// Csound překládá orchestru a alokuje paměť: pod zámkem audia, výpisy pak mimo něj
	const unsigned nStart = CTimer::GetClockTicks();
	m_Lock.Acquire();
	const bool bOk = m_pCore->Load(Text.data(), Text.size(), Presets[nIndex].c_str());
	if (bOk)
	{
		m_nBank = nBank;
		m_Presets = Presets;
		m_nPreset = nIndex;
		m_bLoaded = true;
		ApplyChannels();
	}
	else if (m_bLoaded)
	{
		// Chybný soubor: zpět na předchozí preset, ať engine nezůstane bez zvuku
		const std::string Previous = ReadFile(m_Directory + "/" + m_Banks[m_nBank] + "/" + m_Presets[m_nPreset]);
		if (!m_pCore->Load(Previous.data(), Previous.size(), m_Presets[m_nPreset].c_str()))
			m_bLoaded = false;
		else
			ApplyChannels();
	}
	m_nSilentFrames = 0;
	m_Lock.Release();
	FlushLog();

	if (!bOk)
	{
		LOGWARN("%s: %s", Path.c_str(), m_pCore->GetError() ? m_pCore->GetError() : "error");
		return false;
	}
	LOGNOTE("\"%s/%s\" compiled in %u ms (ksmps %u)", m_Banks[nBank].c_str(), Presets[nIndex].c_str(),
	        (CTimer::GetClockTicks() - nStart) / 1000, m_pCore->GetKsmps());
	return true;
}

void CCsoundSynth::ApplyChannels()
{
	// Volá se pod zámkem: knoby, kterými uživatel pohnul, platí i pro nový .csd
	for (unsigned i = 0; i < KnobChannels; ++i)
		if (m_Channels[i] >= 0.0f)
			m_pCore->SetChannel(ChannelNames[i], m_Channels[i]);
	m_pCore->SetChannel("f9", m_nCCVolume);
}

void CCsoundSynth::FlushLog()
{
	// Výpisy Csoundu (chyby překladu, print) do logu, mimo zámek audia
	char Lines[8][120];
	unsigned nCount = 0;
	m_Lock.Acquire();
	while (nCount < 8 && m_pCore->PopLog(Lines[nCount], sizeof(Lines[nCount])))
		++nCount;
	m_Lock.Release();
	for (unsigned i = 0; i < nCount; ++i)
		LOGNOTE("%s", Lines[i]);
}

void CCsoundSynth::HandleMIDIShortMessage(u32 nMessage)
{
	const u8 nStatus = nMessage & 0xFF;

	if (nStatus == 0xFF)
	{
		AllSoundOff();
		return;
	}
	if (nStatus < 0x80 || nStatus >= 0xF0)
		return;

	// Program change = preset v bance (nad počtem presetů dokola), do Csoundu nejde
	if ((nStatus & 0xF0) == 0xC0)
	{
		const size_t nProgram = (nMessage >> 8) & 0x7F;
		if (GetPresetCount() > 0)
			SetPreset(nProgram % GetPresetCount());
		return;
	}

	m_Lock.Acquire();
	if ((nStatus & 0xF0) == 0xB0)
	{
		// Knoby a táhla -> řídicí kanály (0-1); CC 7 = hlasitost enginu
		const unsigned nCC = (nMessage >> 8) & 0x7F;
		const float nValue = ((nMessage >> 16) & 0x7F) / 127.0f;
		const int nChannel = ChannelForCC(nCC);
		if (nChannel >= 0)
		{
			m_Channels[nChannel] = nValue;
			m_pCore->SetChannel(ChannelNames[nChannel], nValue);
		}
		if (nCC == 7)
			m_nCCVolume = nValue;
	}
	m_pCore->ShortMessage(nMessage);
	m_Lock.Release();

	CSynthBase::HandleMIDIShortMessage(nMessage);
}

void CCsoundSynth::HandleMIDISysExMessage(const u8* pData, size_t nSize)
{
	// Csound SysEx z externího MIDI neumí: zahodit
	(void)pData;
	(void)nSize;
}

bool CCsoundSynth::IsActive()
{
	return m_nSilentFrames < m_nSampleRate;
}

void CCsoundSynth::AllSoundOff()
{
	m_Lock.Acquire();
	m_pCore->AllNotesOff();
	m_Lock.Release();

	CSynthBase::AllSoundOff();
}

void CCsoundSynth::SetMasterVolume(u8 nVolume)
{
	m_Lock.Acquire();
	m_nVolume = Utility::Clamp(nVolume, static_cast<u8>(0), static_cast<u8>(100)) / 100.0f;
	m_Lock.Release();
}

size_t CCsoundSynth::Render(float* pOutBuffer, size_t nFrames)
{
	m_Lock.Acquire();

	const unsigned nStart = CTimer::GetClockTicks();
	m_pCore->Render(pOutBuffer, nFrames);
	const unsigned nMicros = CTimer::GetClockTicks() - nStart;
	m_nVoices = m_pCore->GetVoices();

	const float nGain = m_nGain * m_nVolume * m_nCCVolume;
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

	// Zátěž: Csound počítá i bez not (alwayson nástroje, dozvuk), měří se vždy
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

size_t CCsoundSynth::Render(s16* pOutBuffer, size_t nFrames)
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

void CCsoundSynth::ReportStatus() const
{
	if (!m_pUI)
		return;

	char Preset[24], Text[48];
	GetPresetName(Preset, sizeof(Preset));
	snprintf(Text, sizeof(Text), "Csound %s", Preset);
	m_pUI->ShowSystemMessage(Text);
}

void CCsoundSynth::UpdateLCD(CLCD& LCD, unsigned int nTicks)
{
	if (m_bLoadReport)
	{
		LOGNOTE("Render load %u%% (max %u%%), %u voices", m_nReportLoad, m_nReportMaxLoad, m_nVoices);
		m_bLoadReport = false;
	}
	FlushLog();

	const unsigned nColumns = LCD.GetType() == CLCD::TType::Graphical ? 21 : LCD.Width();
	char Text[48], Name[40];

	// Řádek 1 = preset, řádek 2 = banka a počet hlasů
	GetPresetName(Name, sizeof(Name));
	snprintf(Text, sizeof(Text), "%-*.*s", static_cast<int>(nColumns - 2), static_cast<int>(nColumns - 2), Name);
	LCD.Print(Text, 0, 0, true, false);

	if (LCD.Height() < 2)
		return;
	GetVariantName(Name, sizeof(Name));
	snprintf(Text, sizeof(Text), "%-*.*s V%2u", static_cast<int>(nColumns - 6), static_cast<int>(nColumns - 6), Name,
	         Utility::Min(static_cast<unsigned>(m_nVoices), 99u));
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

// Varianty = banky (podsložky [csound] path)
size_t CCsoundSynth::GetVariantCount() const
{
	return m_bLoaded ? m_Banks.size() : 0;
}

size_t CCsoundSynth::GetVariantIndex() const
{
	return m_nBank;
}

void CCsoundSynth::GetVariantName(char* pBuffer, size_t nSize) const
{
	if (nSize)
		snprintf(pBuffer, nSize, "%s", m_bLoaded && m_nBank < m_Banks.size() ? m_Banks[m_nBank].c_str() : "");
}

bool CCsoundSynth::SetVariant(size_t nIndex)
{
	if (nIndex >= GetVariantCount())
		return false;
	if (nIndex == m_nBank)
		return true;
	// První preset banky, který jde přeložit
	const std::vector<std::string> Presets = ListPresets(nIndex);
	for (size_t i = 0; i < Presets.size(); ++i)
		if (LoadPreset(nIndex, Presets, i))
			return true;
	return false;
}

// Presety = soubory .csd aktuální banky
size_t CCsoundSynth::GetPresetCount() const
{
	return m_bLoaded ? m_Presets.size() : 0;
}

size_t CCsoundSynth::GetPresetIndex() const
{
	return m_nPreset;
}

void CCsoundSynth::GetPresetName(char* pBuffer, size_t nSize) const
{
	if (nSize)
		snprintf(pBuffer, nSize, "%s",
		         m_bLoaded && m_nPreset < m_Presets.size() ? PresetName(m_Presets[m_nPreset]).c_str() : "");
}

bool CCsoundSynth::SetPreset(size_t nIndex)
{
	if (nIndex >= GetPresetCount())
		return false;
	const std::vector<std::string> Presets = m_Presets;
	return LoadPreset(m_nBank, Presets, nIndex);
}
