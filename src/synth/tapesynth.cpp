//
// tapesynth.cpp
//
// ACRSynth: engine Tape (viz tapesynth.h). Sady pásků čte přes FatFs (na Pi SD karta,
// ve Windows složka vedle EXE): každá podsložka [tape] path je jedna sada, v ní
// jeden WAV na klávesu. Bez použitelné sady Initialize() selže ("No tape samples")
// a engine zůstane v menu jako nedostupný.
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
#include "synth/granular/granularwav.h"
#include "synth/tape/tapecore.h"
#include "synth/tapesynth.h"
#include "utility.h"

LOGMODULE("tape");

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
	constexpr size_t MaxSets = 32;
	constexpr size_t MaxFilesPerSet = 128;

	bool HasWavExtension(const char* pName)
	{
		const size_t nLength = strlen(pName);
		if (nLength < 5 || pName[nLength - 4] != '.')
			return false;
		const char* p = pName + nLength - 3;
		return (p[0] | 0x20) == 'w' && (p[1] | 0x20) == 'a' && (p[2] | 0x20) == 'v';
	}

	bool EqualsNoCase(const char* a, const char* b)
	{
		for (; *a && *b; ++a, ++b)
			if ((*a | 0x20) != (*b | 0x20))
				return false;
		return *a == *b;
	}

	// Soubor WAV přes FatFs
	class CFatReader : public CGranularReader
	{
	public:
		bool Open(const char* pPath) { return m_bOpen = f_open(&m_File, pPath, FA_READ | FA_OPEN_EXISTING) == FR_OK; }
		virtual ~CFatReader() override
		{
			if (m_bOpen)
				f_close(&m_File);
		}
		virtual uint64_t GetSize() const override { return f_size(&m_File); }
		virtual bool Read(uint64_t nOffset, void* pBuffer, size_t nSize) override
		{
			if (f_lseek(&m_File, static_cast<FSIZE_t>(nOffset)) != FR_OK)
				return false;
			UINT nRead = 0;
			return f_read(&m_File, pBuffer, static_cast<UINT>(nSize), &nRead) == FR_OK && nRead == nSize;
		}

	private:
		FIL m_File;
		bool m_bOpen = false;
	};

	// Položky složky (podsložky nebo soubory WAV), seřazené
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
			if (!(FileInfo.fattrib & (AM_HID | AM_SYS)) && FileInfo.fname[0] != '.' && bDirectory == bDirectories &&
			    (bDirectories || HasWavExtension(FileInfo.fname)))
				Names.push_back(FileInfo.fname);
			Result = f_findnext(&Dir, &FileInfo);
		}
		f_closedir(&Dir);
		std::sort(Names.begin(), Names.end());
		return Names;
	}
}

CTapeSynth::CTapeSynth(unsigned nSampleRate)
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

CTapeSynth::~CTapeSynth()
{
	delete m_pCore;
	delete m_pSet;
}

bool CTapeSynth::Initialize()
{
	const CConfig* const pConfig = CConfig::Get();

	m_nGain = pConfig->TapeGain;
	const unsigned nVoices = Utility::Clamp(pConfig->TapeVoices, 1, static_cast<int>(CTapeCore::MaxVoices));
	m_pCore = new (std::nothrow) CTapeCore(m_nSampleRate);
	if (!m_pCore || !m_pCore->Initialize(nVoices))
	{
		m_pInitError = "Out of memory";
		LOGERR("Out of memory");
		return false;
	}
	m_pCore->SetPitchBendRange(Utility::Clamp(pConfig->TapePitchBendRange, 0, 24));
	m_pCore->SetPreset(Utility::Clamp(pConfig->TapePreset, 1, static_cast<int>(CTapeCore::PresetCount)) - 1);

	// path: složka na SD kartě (bez "SD:"), nebo celá cesta se svazkem
	const char* pPath = pConfig->TapePath;
	char Directory[64];
	snprintf(Directory, sizeof(Directory), strchr(pPath, ':') ? "%s" : "SD:%s", pPath);
	m_Directory = Directory;
	ScanSets();
	LOGNOTE("%u voices, %u tape sets in %s", nVoices, static_cast<unsigned>(m_Sets.size()), Directory);

	// Výchozí sada podle [tape] set (název podsložky), jinak první, která jde načíst
	size_t nFirst = 0;
	for (size_t i = 0; i < m_Sets.size(); ++i)
		if (EqualsNoCase(m_Sets[i].c_str(), pConfig->TapeSet))
			nFirst = i;
	bool bLoaded = false;
	for (size_t i = 0; i < m_Sets.size() && !bLoaded; ++i)
		bLoaded = LoadSet((nFirst + i) % m_Sets.size());
	if (!bLoaded)
	{
		m_pInitError = "No tape samples";
		LOGWARN("No tape samples: put WAV files (one per key, e.g. \"Flute C3.wav\") in %s/<set name>/", Directory);
		return false;
	}
	return true;
}

void CTapeSynth::ScanSets()
{
	m_Sets = ListDirectory(m_Directory, true, MaxSets);
}

bool CTapeSynth::LoadSet(size_t nIndex)
{
	if (nIndex >= m_Sets.size())
		return false;

	// Načíst mimo zámek audia, předat pod zámkem
	const std::string Directory = m_Directory + "/" + m_Sets[nIndex];
	const std::vector<std::string> Files = ListDirectory(Directory, false, MaxFilesPerSet);
	const int nMiddleC = CConfig::Get()->TapeMiddleCOctave == 3 ? 3 : 4;
	const unsigned nStart = CTimer::GetClockTicks();

	CTapeSet* pSet = new (std::nothrow) CTapeSet;
	if (!pSet)
		return false;
	unsigned nFailed = 0;
	for (const std::string& Name : Files)
	{
		const std::string Path = Directory + "/" + Name;
		CFatReader Reader;
		const char* pError = "Cannot open file";
		if (!Reader.Open(Path.c_str()) || !pSet->LoadFile(Name.c_str(), Reader, nMiddleC, pError))
		{
			LOGWARN("%s: %s", Path.c_str(), pError);
			++nFailed;
		}
	}
	pSet->Finalize();
	if (pSet->GetNoteCount() == 0)
	{
		LOGWARN("%s: no usable WAV files", Directory.c_str());
		delete pSet;
		return false;
	}
	LOGNOTE("Set \"%s\": %u notes (%u-%u), %u skipped, %u KB, loaded in %u ms", m_Sets[nIndex].c_str(), pSet->GetNoteCount(),
	        pSet->GetLowestNote(), pSet->GetHighestNote(), nFailed, static_cast<unsigned>(pSet->GetMemorySize() / 1024),
	        (CTimer::GetClockTicks() - nStart) / 1000);

	m_Lock.Acquire();
	m_pCore->SetTapeSet(pSet);
	CTapeSet* pOld = m_pSet;
	m_pSet = pSet;
	m_nVariant = nIndex;
	m_Lock.Release();
	delete pOld;
	return true;
}

void CTapeSynth::HandleMIDIShortMessage(u32 nMessage)
{
	const u8 nStatus = nMessage & 0xFF;

	if (nStatus == 0xFF)
	{
		AllSoundOff();
		return;
	}
	if (nStatus < 0x80 || nStatus >= 0xF0)
		return;

	const int nChannel = CConfig::Get()->TapeChannel;
	if (nChannel >= 1 && nChannel <= 16 && (nStatus & 0x0F) != nChannel - 1)
		return;

	// Program change = charakter pásku (preset)
	if ((nStatus & 0xF0) == 0xC0)
	{
		const size_t nProgram = (nMessage >> 8) & 0x7F;
		// Program change vždy změní preset (nad počtem presetů dokola)
		if (GetPresetCount() > 0)
			SetPreset(nProgram % GetPresetCount());
		return;
	}

	m_Lock.Acquire();
	m_pCore->ShortMessage(nMessage);
	m_Lock.Release();

	CSynthBase::HandleMIDIShortMessage(nMessage);
}

void CTapeSynth::HandleMIDISysExMessage(const u8* pData, size_t nSize)
{
	// Tape does not use SysEx
	(void)pData;
	(void)nSize;
}

bool CTapeSynth::IsActive()
{
	return m_nSilentFrames < m_nSampleRate;
}

void CTapeSynth::AllSoundOff()
{
	m_Lock.Acquire();
	m_pCore->AllNotesOff();
	m_Lock.Release();

	CSynthBase::AllSoundOff();
}

void CTapeSynth::SetMasterVolume(u8 nVolume)
{
	m_Lock.Acquire();
	m_nVolume = Utility::Clamp(nVolume, static_cast<u8>(0), static_cast<u8>(100)) / 100.0f;
	m_Lock.Release();
}

size_t CTapeSynth::Render(float* pOutBuffer, size_t nFrames)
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

	// Zátěž: jen bloky s aktivními hlasy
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

size_t CTapeSynth::Render(s16* pOutBuffer, size_t nFrames)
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

void CTapeSynth::ReportStatus() const
{
	if (!m_pUI)
		return;

	char Preset[24], Text[48];
	GetPresetName(Preset, sizeof(Preset));
	snprintf(Text, sizeof(Text), "Tape %s", Preset);
	m_pUI->ShowSystemMessage(Text);
}

void CTapeSynth::UpdateLCD(CLCD& LCD, unsigned int nTicks)
{
	if (m_bLoadReport)
	{
		LOGNOTE("Render load %u%% (max %u%%) with voices active", m_nReportLoad, m_nReportMaxLoad);
		m_bLoadReport = false;
	}

	const unsigned nColumns = LCD.GetType() == CLCD::TType::Graphical ? 21 : LCD.Width();
	char Text[48], Name[40];

	// Řádek 1 = preset (charakter pásku), řádek 2 = sada a zbývající pásek
	// (při hře) nebo délka pásku, v desetinách sekundy
	GetPresetName(Name, sizeof(Name));
	snprintf(Text, sizeof(Text), "%-*.*s", static_cast<int>(nColumns - 2), static_cast<int>(nColumns - 2), Name);
	LCD.Print(Text, 0, 0, true, false);

	if (LCD.Height() < 2)
		return;
	GetVariantName(Name, sizeof(Name));
	const float nRemaining = m_pCore->GetRemainingSeconds();
	const unsigned nTenths = static_cast<unsigned>((nRemaining > 0.0f ? nRemaining : m_pCore->GetTapeLengthSeconds()) * 10.0f + 0.5f);
	snprintf(Text, sizeof(Text), "%-*.*s %2u.%us", static_cast<int>(nColumns - 7), static_cast<int>(nColumns - 7), Name,
	         nTenths / 10, nTenths % 10);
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

// Varianty = sady pásků (podsložky [tape] path)
size_t CTapeSynth::GetVariantCount() const
{
	return m_pSet ? m_Sets.size() : 0;
}

size_t CTapeSynth::GetVariantIndex() const
{
	return m_nVariant;
}

void CTapeSynth::GetVariantName(char* pBuffer, size_t nSize) const
{
	if (nSize)
		snprintf(pBuffer, nSize, "%s", m_pSet && m_nVariant < m_Sets.size() ? m_Sets[m_nVariant].c_str() : "");
}

bool CTapeSynth::SetVariant(size_t nIndex)
{
	if (nIndex >= GetVariantCount())
		return false;
	if (nIndex == m_nVariant)
		return true;
	return LoadSet(nIndex);
}

size_t CTapeSynth::GetPresetCount() const
{
	return m_pCore ? CTapeCore::PresetCount : 0;
}

size_t CTapeSynth::GetPresetIndex() const
{
	return m_pCore ? m_pCore->GetPresetIndex() : 0;
}

void CTapeSynth::GetPresetName(char* pBuffer, size_t nSize) const
{
	if (nSize)
		snprintf(pBuffer, nSize, "%s", m_pCore ? CTapeCore::GetPreset(m_pCore->GetPresetIndex()).pName : "");
}

bool CTapeSynth::SetPreset(size_t nIndex)
{
	if (nIndex >= GetPresetCount())
		return false;
	m_Lock.Acquire();
	m_pCore->SetPreset(static_cast<unsigned>(nIndex));
	m_Lock.Release();
	return true;
}
