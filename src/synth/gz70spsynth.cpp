//
// gz70spsynth.cpp
//
// ACRSynth: engine GZ-70SP – obal jádra CGZ70SPCore (načtení ROM z SD, zámek,
// hlasitost, limiter, zátěž, OLED).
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
#include "synth/gz70spsynth.h"
#include "utility.h"

LOGMODULE("gz70sp");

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
	const char* const RomName = "romsxgm.bin";
}

CGZ70SPSynth::CGZ70SPSynth(unsigned nSampleRate)
	: CSynthBase(nSampleRate),
	  m_pCore(nullptr),
	  m_nGain(1.0f),
	  m_nVolume(1.0f),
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

CGZ70SPSynth::~CGZ70SPSynth()
{
	delete m_pCore;
}

bool CGZ70SPSynth::Initialize()
{
	const CConfig* const pConfig = CConfig::Get();
	m_nGain = pConfig->GZ70SPGain;

	// rom_path: složka na SD kartě (bez "SD:"), nebo celá cesta se svazkem
	const char* pRomPath = pConfig->GZ70SPRomPath;
	char Path[128];
	snprintf(Path, sizeof(Path), strchr(pRomPath, ':') ? "%s/%s" : "SD:%s/%s", pRomPath, RomName);

	FIL File;
	if (f_open(&File, Path, FA_READ | FA_OPEN_EXISTING) != FR_OK)
	{
		m_pInitError = "Missing gz70sp rom";
		LOGWARN("%s not found (see README_GZ70SP.md)", Path);
		return false;
	}

	const size_t nSize = f_size(&File);
	if (nSize != CGZ70SPCore::RomSize)
	{
		f_close(&File);
		m_pInitError = "Wrong gz70sp rom size";
		LOGWARN("%s: %u bytes, expected %u", Path, static_cast<unsigned>(nSize), static_cast<unsigned>(CGZ70SPCore::RomSize));
		return false;
	}

	u8* pRom = new (std::nothrow) u8[nSize];
	UINT nRead = 0;
	const bool bRead = pRom && f_read(&File, pRom, nSize, &nRead) == FR_OK && nRead == nSize;
	f_close(&File);
	if (!bRead)
	{
		delete[] pRom;
		m_pInitError = "Unreadable gz70sp rom";
		LOGWARN("Cannot read %s", Path);
		return false;
	}

	// Jiná verze ROM může fungovat, jen se varuje
	const u32 nCRC = CGZ70SPCore::CRC32(pRom, nSize);
	if (nCRC != CGZ70SPCore::RomCRC32)
		LOGWARN("%s: CRC32 %08x, expected %08x (SW-10 romsxgm.bin)", Path, nCRC, CGZ70SPCore::RomCRC32);

	m_pCore = new (std::nothrow) CGZ70SPCore(m_nSampleRate);
	const unsigned nStart = CTimer::GetClockTicks();
	const bool bStarted = m_pCore && m_pCore->Start(pRom, nSize);
	const unsigned nMillis = (CTimer::GetClockTicks() - nStart) / 1000;
	delete[] pRom;

	if (!bStarted)
	{
		delete m_pCore;
		m_pCore = nullptr;
		m_pInitError = "GZ-70SP boot failed";
		LOGWARN("GZ-70SP firmware did not start (wrong ROM?)");
		return false;
	}

	LOGNOTE("GZ-70SP running from %s (boot %u ms emulated, %u ms)", Path, m_pCore->GetBootMillis(), nMillis);
	return true;
}

void CGZ70SPSynth::HandleMIDIShortMessage(u32 nMessage)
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

void CGZ70SPSynth::HandleMIDISysExMessage(const u8* pData, size_t nSize)
{
	// GM reset and other SysEx go straight to the emulated firmware
	m_Lock.Acquire();
	m_pCore->SysEx(pData, nSize);
	m_Lock.Release();
}

bool CGZ70SPSynth::IsActive()
{
	return m_nSilentFrames < m_nSampleRate;
}

void CGZ70SPSynth::AllSoundOff()
{
	m_Lock.Acquire();
	m_pCore->AllNotesOff();
	m_Lock.Release();

	CSynthBase::AllSoundOff();
}

void CGZ70SPSynth::SetMasterVolume(u8 nVolume)
{
	m_Lock.Acquire();
	m_nVolume = Utility::Clamp(nVolume, static_cast<u8>(0), static_cast<u8>(100)) / 100.0f;
	m_Lock.Release();
}

size_t CGZ70SPSynth::Render(float* pOutBuffer, size_t nFrames)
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

size_t CGZ70SPSynth::Render(s16* pOutBuffer, size_t nFrames)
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

void CGZ70SPSynth::ReportStatus() const
{
	if (!m_pUI)
		return;

	char Preset[24], Text[48];
	GetPresetName(Preset, sizeof(Preset));
	snprintf(Text, sizeof(Text), "GZ-70SP %s", Preset);
	m_pUI->ShowSystemMessage(Text);
}

void CGZ70SPSynth::UpdateLCD(CLCD& LCD, unsigned int nTicks)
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
	snprintf(Text, sizeof(Text), "GZ-70SP %2u voices   ", nVoices);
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

size_t CGZ70SPSynth::GetPresetCount() const
{
	return m_pCore ? CGZ70SPCore::ProgramCount : 0;
}

size_t CGZ70SPSynth::GetPresetIndex() const
{
	return m_nProgram;
}

void CGZ70SPSynth::GetPresetName(char* pBuffer, size_t nSize) const
{
	if (nSize)
		snprintf(pBuffer, nSize, "%s", m_pCore ? CGZ70SPCore::GetProgramName(m_nProgram) : "");
}

bool CGZ70SPSynth::SetPreset(size_t nIndex)
{
	if (!m_pCore || nIndex >= CGZ70SPCore::ProgramCount)
		return false;

	// Program change na kanálu 1 jako z MIDI
	const u32 nMessage = (0xC0 | PresetChannel) | (static_cast<u32>(nIndex) << 8);
	m_Lock.Acquire();
	m_pCore->ShortMessage(nMessage);
	m_Lock.Release();

	m_nProgram = static_cast<u8>(nIndex);
	return true;
}
