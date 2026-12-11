//
// pdsynth.cpp
//
// ACRSynth: engine Pd (viz pdsynth.h). Banky a patche hledá přes FatFs (na Pi SD karta,
// ve Windows složka vedle EXE); soubor patche i abstrakce pak čte Pd samo přes
// open()/read() (na Pi newlib z circle-stdlib nad FatFs). Bez použitelného patche
// Initialize() selže ("No Pd patches" / "No valid Pd patch") a engine zůstane v menu
// jako nedostupný.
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
#include "synth/pd/pdcore.h"
#include "synth/pdsynth.h"
#include "utility.h"

LOGMODULE("pd");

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
	constexpr size_t MaxPatches = 128;
	constexpr char LibFolder[] = "lib";

	bool HasPdExtension(const char* pName)
	{
		const size_t nLength = strlen(pName);
		return nLength > 3 && pName[nLength - 3] == '.' && (pName[nLength - 2] | 0x20) == 'p' &&
		       (pName[nLength - 1] | 0x20) == 'd';
	}

	bool EqualsNoCase(const char* a, const char* b)
	{
		for (; *a && *b; ++a, ++b)
			if ((*a | 0x20) != (*b | 0x20))
				return false;
		return *a == *b;
	}

	// Banky (podsložky kromě lib) nebo patche (*.pd kromě abstrakcí "_*"), seřazené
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
			if (!(FileInfo.fattrib & (AM_HID | AM_SYS)) && pName[0] != '.' && pName[0] != '_' && bDirectory == bDirectories &&
			    (bDirectories ? !EqualsNoCase(pName, LibFolder) : HasPdExtension(pName)))
				Names.push_back(pName);
			Result = f_findnext(&Dir, &FileInfo);
		}
		f_closedir(&Dir);
		std::sort(Names.begin(), Names.end());
		return Names;
	}

	// Začátek souboru přes FatFs: je to patch Pd?
	bool IsPatchFile(const std::string& Path)
	{
		FIL File;
		if (f_open(&File, Path.c_str(), FA_READ | FA_OPEN_EXISTING) != FR_OK)
			return false;
		char Header[64];
		UINT nRead = 0;
		const bool bOk = f_read(&File, Header, sizeof(Header), &nRead) == FR_OK && CPdCore::IsPatchText(Header, nRead);
		f_close(&File);
		return bOk;
	}

	// Cesta FatFs -> cesta pro open() v Pd: na Pi beze změny ("SD:pd/synth", newlib
	// předá cestu FatFs), ve Windows složka vedle EXE s lomítky
	std::string PdPath(const std::string& FatPath)
	{
#ifdef _WIN32
		char Path[512];
		std::string Result = ACR_MapPath(FatPath.c_str(), Path, sizeof(Path));
		std::replace(Result.begin(), Result.end(), '\\', '/');
		return Result;
#else
		return FatPath;
#endif
	}

	std::string PatchName(const std::string& File) { return File.substr(0, File.size() - 3); }
}

CPdSynth::CPdSynth(unsigned nSampleRate)
	: CSynthBase(nSampleRate),
	  m_pCore(nullptr),
	  m_nBank(0),
	  m_nPatch(0),
	  m_bLoaded(false),
	  m_nGain(1.0f),
	  m_nVolume(1.0f),
	  m_nCCVolume(1.0f),
	  m_nSilentFrames(0),
	  m_nLoadMicros(0),
	  m_nLoadFrames(0),
	  m_nMaxLoadPercent(0),
	  m_bLoadReport(false),
	  m_nReportLoad(0),
	  m_nReportMaxLoad(0)
{
}

CPdSynth::~CPdSynth()
{
	delete m_pCore;
}

bool CPdSynth::Initialize()
{
	const CConfig* const pConfig = CConfig::Get();

	m_nGain = pConfig->PdGain;
	m_pCore = new (std::nothrow) CPdCore;
	if (!m_pCore)
	{
		m_pInitError = "Out of memory";
		LOGERR("Out of memory");
		return false;
	}
	if (!m_pCore->Initialize(m_nSampleRate))
	{
		m_pInitError = "libpd init failed";
		LOGERR("libpd init failed");
		return false;
	}

	// path: složka na SD kartě (bez "SD:"), nebo celá cesta se svazkem
	const char* pPath = pConfig->PdPath;
	char Directory[64];
	snprintf(Directory, sizeof(Directory), strchr(pPath, ':') ? "%s" : "SD:%s", pPath);
	m_Directory = Directory;
	m_pCore->AddSearchPath(PdPath(m_Directory + "/" + LibFolder).c_str());
	m_Banks = ListDirectory(m_Directory, true, MaxBanks);
	FlushLog();
	LOGNOTE("%u Pd banks in %s", static_cast<unsigned>(m_Banks.size()), Directory);

	// Výchozí banka a patch podle [pd] bank / patch (názvy), jinak první, který jde otevřít
	size_t nFirst = 0;
	for (size_t i = 0; i < m_Banks.size(); ++i)
		if (EqualsNoCase(m_Banks[i].c_str(), pConfig->PdBank))
			nFirst = i;
	bool bAnyPatch = false;
	for (size_t i = 0; i < m_Banks.size() && !m_bLoaded; ++i)
	{
		const size_t nBank = (nFirst + i) % m_Banks.size();
		const std::vector<std::string> Patches = ListPatches(nBank);
		bAnyPatch |= !Patches.empty();
		size_t nStart = 0;
		for (size_t j = 0; j < Patches.size(); ++j)
			if (i == 0 && EqualsNoCase(PatchName(Patches[j]).c_str(), pConfig->PdPatch))
				nStart = j;
		for (size_t j = 0; j < Patches.size() && !m_bLoaded; ++j)
			LoadPatch(nBank, Patches, (nStart + j) % Patches.size());
	}
	if (!m_bLoaded)
	{
		m_pInitError = bAnyPatch ? "No valid Pd patch" : "No Pd patches";
		LOGWARN("%s: put Pd patches (*.pd) in %s/<bank name>/", m_pInitError, Directory);
		return false;
	}
	return true;
}

std::vector<std::string> CPdSynth::ListPatches(size_t nBank) const
{
	if (nBank >= m_Banks.size())
		return {};
	return ListDirectory(m_Directory + "/" + m_Banks[nBank], false, MaxPatches);
}

bool CPdSynth::LoadPatch(size_t nBank, const std::vector<std::string>& Patches, size_t nIndex)
{
	if (nIndex >= Patches.size())
		return false;

	const std::string Directory = m_Directory + "/" + m_Banks[nBank];
	if (!IsPatchFile(Directory + "/" + Patches[nIndex]))
	{
		LOGWARN("%s/%s: not a Pd patch", Directory.c_str(), Patches[nIndex].c_str());
		return false;
	}

	// Pd vytváří objekty patche: pod zámkem audia (Pd není vícevláknové)
	const std::string PdDirectory = PdPath(Directory);
	const unsigned nStart = CTimer::GetClockTicks();
	m_Lock.Acquire();
	const bool bOk = m_pCore->Open(Patches[nIndex].c_str(), PdDirectory.c_str());
	if (bOk)
	{
		m_nBank = nBank;
		m_Patches = Patches;
		m_nPatch = nIndex;
		m_bLoaded = true;
	}
	m_Lock.Release();
	FlushLog();

	if (!bOk)
	{
		LOGWARN("%s/%s: %s", Directory.c_str(), Patches[nIndex].c_str(), m_pCore->GetError());
		return false;
	}
	LOGNOTE("Patch \"%s/%s\" opened in %u ms, %u object errors", m_Banks[nBank].c_str(), Patches[nIndex].c_str(),
	        (CTimer::GetClockTicks() - nStart) / 1000, m_pCore->GetCreateErrors());
	return true;
}

void CPdSynth::FlushLog()
{
	// Výpisy Pd (print, chyby objektů) do logu, mimo zámek audia
	char Lines[8][96];
	unsigned nCount = 0;
	m_Lock.Acquire();
	while (nCount < 8 && m_pCore->PopLog(Lines[nCount], sizeof(Lines[nCount])))
		++nCount;
	m_Lock.Release();
	for (unsigned i = 0; i < nCount; ++i)
		LOGNOTE("%s", Lines[i]);
}

void CPdSynth::HandleMIDIShortMessage(u32 nMessage)
{
	const u8 nStatus = nMessage & 0xFF;

	if (nStatus == 0xFF)
	{
		AllSoundOff();
		return;
	}
	if (nStatus < 0x80 || nStatus >= 0xF0)
		return;

	// Program change = patch v bance (nad počtem patchů dokola), do patche nejde
	if ((nStatus & 0xF0) == 0xC0)
	{
		const size_t nProgram = (nMessage >> 8) & 0x7F;
		if (GetPresetCount() > 0)
			SetPreset(nProgram % GetPresetCount());
		return;
	}

	m_Lock.Acquire();
	// CC 7 = hlasitost enginu (táhlo F9), patch ji dostane také
	if ((nStatus & 0xF0) == 0xB0 && ((nMessage >> 8) & 0x7F) == 7)
		m_nCCVolume = ((nMessage >> 16) & 0x7F) / 127.0f;
	m_pCore->ShortMessage(nMessage);
	m_Lock.Release();

	CSynthBase::HandleMIDIShortMessage(nMessage);
}

void CPdSynth::HandleMIDISysExMessage(const u8* pData, size_t nSize)
{
	// [sysexin] v patchi
	m_Lock.Acquire();
	m_pCore->SysEx(pData, nSize);
	m_Lock.Release();
}

bool CPdSynth::IsActive()
{
	return m_nSilentFrames < m_nSampleRate;
}

void CPdSynth::AllSoundOff()
{
	m_Lock.Acquire();
	m_pCore->AllNotesOff();
	m_Lock.Release();

	CSynthBase::AllSoundOff();
}

void CPdSynth::SetMasterVolume(u8 nVolume)
{
	m_Lock.Acquire();
	m_nVolume = Utility::Clamp(nVolume, static_cast<u8>(0), static_cast<u8>(100)) / 100.0f;
	m_Lock.Release();
}

size_t CPdSynth::Render(float* pOutBuffer, size_t nFrames)
{
	m_Lock.Acquire();

	const unsigned nStart = CTimer::GetClockTicks();
	m_pCore->Render(pOutBuffer, nFrames);
	const unsigned nMicros = CTimer::GetClockTicks() - nStart;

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

	// Zátěž: Pd počítá celý patch i bez not, měří se vždy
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

size_t CPdSynth::Render(s16* pOutBuffer, size_t nFrames)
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

void CPdSynth::ReportStatus() const
{
	if (!m_pUI)
		return;

	char Preset[24], Text[48];
	GetPresetName(Preset, sizeof(Preset));
	snprintf(Text, sizeof(Text), "Pd %s", Preset);
	m_pUI->ShowSystemMessage(Text);
}

void CPdSynth::UpdateLCD(CLCD& LCD, unsigned int nTicks)
{
	if (m_bLoadReport)
	{
		LOGNOTE("Render load %u%% (max %u%%)", m_nReportLoad, m_nReportMaxLoad);
		m_bLoadReport = false;
	}
	FlushLog();

	const unsigned nColumns = LCD.GetType() == CLCD::TType::Graphical ? 21 : LCD.Width();
	char Text[48], Name[40];

	// Řádek 1 = patch, řádek 2 = banka a počet objektů, které nešlo vytvořit
	GetPresetName(Name, sizeof(Name));
	snprintf(Text, sizeof(Text), "%-*.*s", static_cast<int>(nColumns - 2), static_cast<int>(nColumns - 2), Name);
	LCD.Print(Text, 0, 0, true, false);

	if (LCD.Height() < 2)
		return;
	GetVariantName(Name, sizeof(Name));
	const unsigned nErrors = m_pCore->GetCreateErrors();
	if (nErrors)
		snprintf(Text, sizeof(Text), "%-*.*s E%2u", static_cast<int>(nColumns - 6), static_cast<int>(nColumns - 6), Name,
		         Utility::Min(nErrors, 99u));
	else
		snprintf(Text, sizeof(Text), "%-*.*s", static_cast<int>(nColumns - 2), static_cast<int>(nColumns - 2), Name);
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

// Varianty = banky (podsložky [pd] path kromě lib)
size_t CPdSynth::GetVariantCount() const
{
	return m_bLoaded ? m_Banks.size() : 0;
}

size_t CPdSynth::GetVariantIndex() const
{
	return m_nBank;
}

void CPdSynth::GetVariantName(char* pBuffer, size_t nSize) const
{
	if (nSize)
		snprintf(pBuffer, nSize, "%s", m_bLoaded && m_nBank < m_Banks.size() ? m_Banks[m_nBank].c_str() : "");
}

bool CPdSynth::SetVariant(size_t nIndex)
{
	if (nIndex >= GetVariantCount())
		return false;
	if (nIndex == m_nBank)
		return true;
	// První patch banky, který jde otevřít
	const std::vector<std::string> Patches = ListPatches(nIndex);
	for (size_t i = 0; i < Patches.size(); ++i)
		if (LoadPatch(nIndex, Patches, i))
			return true;
	return false;
}

// Presety = patche aktuální banky
size_t CPdSynth::GetPresetCount() const
{
	return m_bLoaded ? m_Patches.size() : 0;
}

size_t CPdSynth::GetPresetIndex() const
{
	return m_nPatch;
}

void CPdSynth::GetPresetName(char* pBuffer, size_t nSize) const
{
	if (nSize)
		snprintf(pBuffer, nSize, "%s", m_bLoaded && m_nPatch < m_Patches.size() ? PatchName(m_Patches[m_nPatch]).c_str() : "");
}

bool CPdSynth::SetPreset(size_t nIndex)
{
	if (nIndex >= GetPresetCount())
		return false;
	const std::vector<std::string> Patches = m_Patches;
	return LoadPatch(m_nBank, Patches, nIndex);
}
