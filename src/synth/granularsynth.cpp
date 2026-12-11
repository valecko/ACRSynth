//
// granularsynth.cpp
//
// ACRSynth: engine Granular (viz granularsynth.h). Soubory WAV čte přes FatFs (na Pi
// SD karta, ve Windows složka vedle EXE). Engine hraje i bez souborů (vestavěné
// zdroje), Initialize() selže jen při nedostatku paměti nebo jiném kmitočtu.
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
#include "synth/granular/granularcore.h"
#include "synth/granular/granularwav.h"
#include "synth/granularsynth.h"
#include "utility.h"

LOGMODULE("granular");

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
	constexpr size_t MaxFiles = 64;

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
}

CGranularSynth::CGranularSynth(unsigned nSampleRate)
	: CSynthBase(nSampleRate),
	  m_pCore(nullptr),
	  m_nVariant(0),
	  m_pLoadError(nullptr),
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

CGranularSynth::~CGranularSynth()
{
	delete m_pCore;
}

bool CGranularSynth::Initialize()
{
	const CConfig* const pConfig = CConfig::Get();

	// Bloky Beads (filtry, reverb, generátor zrn) mají kmitočet 48 kHz
	if (m_nSampleRate != CGranularCore::SampleRate)
	{
		LOGWARN("Granular needs a sample rate of %u Hz (configured: %u Hz)", CGranularCore::SampleRate, m_nSampleRate);
		m_pInitError = "Needs 48000 Hz";
		return false;
	}

	m_nGain = pConfig->GranularGain;
	m_pCore = new (std::nothrow) CGranularCore;
	const unsigned nVoices = Utility::Clamp(pConfig->GranularVoices, 1, static_cast<int>(CGranularCore::MaxVoices));
	if (!m_pCore || !m_pCore->Initialize(nVoices))
	{
		m_pInitError = "Out of memory";
		LOGERR("Out of memory");
		return false;
	}
	m_pCore->SetPitchBendRange(Utility::Clamp(pConfig->GranularPitchBendRange, 0, 24));

	// path: složka na SD kartě (bez "SD:"), nebo celá cesta se svazkem
	const char* pPath = pConfig->GranularPath;
	char Directory[64];
	snprintf(Directory, sizeof(Directory), strchr(pPath, ':') ? "%s" : "SD:%s", pPath);
	m_Directory = Directory;
	ScanFiles();
	LOGNOTE("%u voices, %u WAV files in %s", nVoices, static_cast<unsigned>(m_Files.size()), Directory);

	// Výchozí zdroj podle [granular] source (název vestavěného zdroje nebo souboru)
	size_t nVariant = 0;
	const char* pSource = pConfig->GranularSource;
	for (size_t i = 0; *pSource && i < GetVariantCount(); ++i)
	{
		char Name[64];
		snprintf(Name, sizeof(Name), "%s",
		         i < CGranularCore::BuiltinCount ? CGranularCore::GetBuiltinName(i) : m_Files[i - CGranularCore::BuiltinCount].c_str());
		if (EqualsNoCase(Name, pSource))
			nVariant = i;
	}
	if (!LoadVariant(nVariant))
		LoadVariant(0);

	m_pCore->SetPreset(Utility::Clamp(pConfig->GranularPreset, 1, static_cast<int>(CGranularCore::PresetCount)) - 1);
	return true;
}

void CGranularSynth::ScanFiles()
{
	m_Files.clear();
	DIR Dir;
	FILINFO FileInfo;
	FRESULT Result = f_findfirst(&Dir, &FileInfo, m_Directory.c_str(), "*");
	if (Result != FR_OK)
		return;
	while (Result == FR_OK && *FileInfo.fname && m_Files.size() < MaxFiles)
	{
		if (!(FileInfo.fattrib & (AM_DIR | AM_HID | AM_SYS)) && HasWavExtension(FileInfo.fname))
			m_Files.push_back(FileInfo.fname);
		Result = f_findnext(&Dir, &FileInfo);
	}
	f_closedir(&Dir);
	std::sort(m_Files.begin(), m_Files.end());
}

bool CGranularSynth::LoadVariant(size_t nIndex)
{
	if (nIndex >= GetVariantCount())
		return false;

	if (nIndex < CGranularCore::BuiltinCount && CGranularCore::IsBuiltinWavetable(nIndex))
	{
		m_Lock.Acquire();
		m_pCore->SetWavetableSource();
		m_Lock.Release();
		m_nVariant = nIndex;
		m_pLoadError = nullptr;
		return true;
	}

	// Načíst mimo zámek audia, předat pod zámkem
	std::vector<int16_t> Frames;
	unsigned nRoot = 60;
	if (nIndex < CGranularCore::BuiltinCount)
		CGranularCore::GenerateBuiltin(nIndex, Frames, nRoot);
	else
	{
		const std::string& Name = m_Files[nIndex - CGranularCore::BuiltinCount];
		const std::string Path = m_Directory + "/" + Name;
		const unsigned nStart = CTimer::GetClockTicks();
		CFatReader Reader;
		TGranularWavInfo Info;
		const char* pError = "Cannot open file";
		if (!Reader.Open(Path.c_str()) || !GranularLoadWav(Reader, CGranularCore::MaxSourceFrames, Frames, Info, pError))
		{
			LOGWARN("%s: %s", Path.c_str(), pError);
			m_pLoadError = pError;
			return false;
		}
		nRoot = Info.nRootNote;
		LOGNOTE("%s: %u Hz, %u ch, %u bit, root %u, %u ms at 48 kHz%s, loaded in %u ms", Name.c_str(), Info.nSampleRate,
		        Info.nChannels, Info.nBits, nRoot, static_cast<unsigned>(Frames.size() / 2 / 48),
		        Info.bTruncated ? " (truncated to 10 s)" : "", (CTimer::GetClockTicks() - nStart) / 1000);
	}

	m_Lock.Acquire();
	m_pCore->SetBufferSource(Frames, nRoot);
	m_Lock.Release();
	m_nVariant = nIndex;
	m_pLoadError = nullptr;
	return true;
}

void CGranularSynth::HandleMIDIShortMessage(u32 nMessage)
{
	const u8 nStatus = nMessage & 0xFF;

	if (nStatus == 0xFF)
	{
		AllSoundOff();
		return;
	}
	if (nStatus < 0x80 || nStatus >= 0xF0)
		return;

	const int nChannel = CConfig::Get()->GranularChannel;
	if (nChannel >= 1 && nChannel <= 16 && (nStatus & 0x0F) != nChannel - 1)
		return;

	// Program change = preset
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

void CGranularSynth::HandleMIDISysExMessage(const u8* pData, size_t nSize)
{
	// Granular does not use SysEx
	(void)pData;
	(void)nSize;
}

bool CGranularSynth::IsActive()
{
	return m_nSilentFrames < m_nSampleRate;
}

void CGranularSynth::AllSoundOff()
{
	m_Lock.Acquire();
	m_pCore->AllNotesOff();
	m_Lock.Release();

	CSynthBase::AllSoundOff();
}

void CGranularSynth::SetMasterVolume(u8 nVolume)
{
	m_Lock.Acquire();
	m_nVolume = Utility::Clamp(nVolume, static_cast<u8>(0), static_cast<u8>(100)) / 100.0f;
	m_Lock.Release();
}

size_t CGranularSynth::Render(float* pOutBuffer, size_t nFrames)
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

size_t CGranularSynth::Render(s16* pOutBuffer, size_t nFrames)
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

void CGranularSynth::ReportStatus() const
{
	if (!m_pUI)
		return;

	char Preset[24], Text[48];
	GetPresetName(Preset, sizeof(Preset));
	snprintf(Text, sizeof(Text), "Granular %s", Preset);
	m_pUI->ShowSystemMessage(Text);
}

void CGranularSynth::UpdateLCD(CLCD& LCD, unsigned int nTicks)
{
	if (m_bLoadReport)
	{
		LOGNOTE("Render load %u%% (max %u%%) with voices active", m_nReportLoad, m_nReportMaxLoad);
		m_bLoadReport = false;
	}

	const unsigned nColumns = LCD.GetType() == CLCD::TType::Graphical ? 21 : LCD.Width();
	char Text[48], Name[64];

	// Řádek 1 = preset a freeze, řádek 2 = zdroj (nebo chyba načtení), hlasy a zrna
	GetPresetName(Name, sizeof(Name));
	snprintf(Text, sizeof(Text), "%-*.*s%s", static_cast<int>(nColumns - 5), static_cast<int>(nColumns - 5), Name,
	         m_pCore->IsFrozen() ? " FRZ" : "    ");
	LCD.Print(Text, 0, 0, true, false);

	if (LCD.Height() < 2)
		return;
	if (m_pLoadError)
		snprintf(Text, sizeof(Text), "%-*.*s", static_cast<int>(nColumns - 2), static_cast<int>(nColumns - 2), m_pLoadError);
	else
	{
		GetVariantName(Name, sizeof(Name));
		snprintf(Text, sizeof(Text), "%-*.*s %ug", static_cast<int>(nColumns - 6), static_cast<int>(nColumns - 6), Name,
		         Utility::Min(m_pCore->GetActiveGrains(), 99u));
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

// Varianty: vestavěné zdroje, pak soubory WAV ze složky [granular] path
size_t CGranularSynth::GetVariantCount() const
{
	return m_pCore ? CGranularCore::BuiltinCount + m_Files.size() : 0;
}

size_t CGranularSynth::GetVariantIndex() const
{
	return m_nVariant;
}

void CGranularSynth::GetVariantName(char* pBuffer, size_t nSize) const
{
	if (!nSize)
		return;
	if (m_nVariant < CGranularCore::BuiltinCount)
		snprintf(pBuffer, nSize, "%s", CGranularCore::GetBuiltinName(m_nVariant));
	else if (m_nVariant - CGranularCore::BuiltinCount < m_Files.size())
		snprintf(pBuffer, nSize, "%s", m_Files[m_nVariant - CGranularCore::BuiltinCount].c_str());
	else
		pBuffer[0] = '\0';
}

bool CGranularSynth::SetVariant(size_t nIndex)
{
	if (nIndex >= GetVariantCount())
		return false;
	// Soubor, který nejde načíst, zůstane vybraný s chybou na OLED (zní předchozí zdroj)
	if (!LoadVariant(nIndex))
		m_nVariant = nIndex;
	return true;
}

size_t CGranularSynth::GetPresetCount() const
{
	return m_pCore ? CGranularCore::PresetCount : 0;
}

size_t CGranularSynth::GetPresetIndex() const
{
	return m_pCore ? m_pCore->GetPreset() : 0;
}

void CGranularSynth::GetPresetName(char* pBuffer, size_t nSize) const
{
	if (nSize)
		snprintf(pBuffer, nSize, "%s", m_pCore ? CGranularCore::Presets[m_pCore->GetPreset()].pName : "");
}

bool CGranularSynth::SetPreset(size_t nIndex)
{
	if (nIndex >= GetPresetCount())
		return false;
	m_Lock.Acquire();
	m_pCore->SetPreset(static_cast<unsigned>(nIndex));
	m_Lock.Release();
	return true;
}
