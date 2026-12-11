//
// tg100synth.cpp
//
// ACRSynth: engine TG100 – obal jádra CTG100Core (načtení ROM z SD, zámek,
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
#include "synth/tg100synth.h"
#include "utility.h"

LOGMODULE("tg100");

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
	const char* const FirmwareName = "xk731c0.ic4";
	const char* const WaveName = "xk992a0.ic6";
}

CTG100Synth::CTG100Synth(unsigned nSampleRate)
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

CTG100Synth::~CTG100Synth()
{
	delete m_pCore;
}

// Načte ROM ze složky rom_path; nullptr = chybí nebo je špatná (m_pInitError nastaven)
u8* CTG100Synth::LoadRom(const char* pName, size_t nSize, u32 nCRC)
{
	// rom_path: složka na SD kartě (bez "SD:"), nebo celá cesta se svazkem
	const char* pRomPath = CConfig::Get()->TG100RomPath;
	char Path[128];
	snprintf(Path, sizeof(Path), strchr(pRomPath, ':') ? "%s/%s" : "SD:%s/%s", pRomPath, pName);

	FIL File;
	if (f_open(&File, Path, FA_READ | FA_OPEN_EXISTING) != FR_OK)
	{
		m_pInitError = "Missing TG100 ROMs";
		LOGWARN("%s not found (see README_TG100.md)", Path);
		return nullptr;
	}

	if (f_size(&File) != nSize)
	{
		const unsigned nFound = static_cast<unsigned>(f_size(&File));
		f_close(&File);
		m_pInitError = "Wrong TG100 ROM size";
		LOGWARN("%s: %u bytes, expected %u", Path, nFound, static_cast<unsigned>(nSize));
		return nullptr;
	}

	u8* pRom = new (std::nothrow) u8[nSize];
	UINT nRead = 0;
	const bool bRead = pRom && f_read(&File, pRom, nSize, &nRead) == FR_OK && nRead == nSize;
	f_close(&File);
	if (!bRead)
	{
		delete[] pRom;
		m_pInitError = "Unreadable TG100 ROM";
		LOGWARN("Cannot read %s", Path);
		return nullptr;
	}

	// Jiná verze ROM může fungovat, jen se varuje
	const u32 nFound = CTG100Core::CRC32(pRom, nSize);
	if (nFound != nCRC)
		LOGWARN("%s: CRC32 %08x, expected %08x", Path, nFound, nCRC);

	return pRom;
}

bool CTG100Synth::Initialize()
{
	m_nGain = CConfig::Get()->TG100Gain;

	u8* pFirmware = LoadRom(FirmwareName, CTG100Core::FirmwareSize, CTG100Core::FirmwareCRC32);
	if (!pFirmware)
		return false;
	u8* pWave = LoadRom(WaveName, CTG100Core::WaveSize, CTG100Core::WaveCRC32);
	if (!pWave)
	{
		delete[] pFirmware;
		return false;
	}

	m_pCore = new (std::nothrow) CTG100Core(m_nSampleRate);
	const unsigned nStart = CTimer::GetClockTicks();
	const bool bStarted = m_pCore && m_pCore->Start(pFirmware, CTG100Core::FirmwareSize, pWave, CTG100Core::WaveSize);
	const unsigned nMillis = (CTimer::GetClockTicks() - nStart) / 1000;
	delete[] pWave;
	delete[] pFirmware;

	if (!bStarted)
	{
		delete m_pCore;
		m_pCore = nullptr;
		m_pInitError = "TG100 boot failed";
		LOGWARN("TG100 firmware did not start (wrong ROM?)");
		return false;
	}

	LOGNOTE("TG100 running (boot %u ms emulated, %u ms)", m_pCore->GetBootMillis(), nMillis);
	return true;
}

void CTG100Synth::HandleMIDIShortMessage(u32 nMessage)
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

void CTG100Synth::HandleMIDISysExMessage(const u8* pData, size_t nSize)
{
	// GM reset and other SysEx go straight to the emulated firmware
	m_Lock.Acquire();
	m_pCore->SysEx(pData, nSize);
	m_Lock.Release();
}

bool CTG100Synth::IsActive()
{
	return m_nSilentFrames < m_nSampleRate;
}

void CTG100Synth::AllSoundOff()
{
	m_Lock.Acquire();
	m_pCore->AllNotesOff();
	m_Lock.Release();

	CSynthBase::AllSoundOff();
}

void CTG100Synth::SetMasterVolume(u8 nVolume)
{
	m_Lock.Acquire();
	m_nVolume = Utility::Clamp(nVolume, static_cast<u8>(0), static_cast<u8>(100)) / 100.0f;
	m_Lock.Release();
}

size_t CTG100Synth::Render(float* pOutBuffer, size_t nFrames)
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

size_t CTG100Synth::Render(s16* pOutBuffer, size_t nFrames)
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

void CTG100Synth::ReportStatus() const
{
	if (!m_pUI)
		return;

	char Preset[24], Text[48];
	GetPresetName(Preset, sizeof(Preset));
	snprintf(Text, sizeof(Text), "TG100 %s", Preset);
	m_pUI->ShowSystemMessage(Text);
}

void CTG100Synth::UpdateLCD(CLCD& LCD, unsigned int nTicks)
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
	snprintf(Text, sizeof(Text), "TG100 %2u voices     ", nVoices);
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

size_t CTG100Synth::GetPresetCount() const
{
	return m_pCore ? CTG100Core::ProgramCount : 0;
}

size_t CTG100Synth::GetPresetIndex() const
{
	return m_nProgram;
}

void CTG100Synth::GetPresetName(char* pBuffer, size_t nSize) const
{
	if (nSize)
		snprintf(pBuffer, nSize, "%s", m_pCore ? CTG100Core::GetProgramName(m_nProgram) : "");
}

bool CTG100Synth::SetPreset(size_t nIndex)
{
	if (!m_pCore || nIndex >= CTG100Core::ProgramCount)
		return false;

	// Program change na kanálu 1 jako z MIDI
	const u32 nMessage = (0xC0 | PresetChannel) | (static_cast<u32>(nIndex) << 8);
	m_Lock.Acquire();
	m_pCore->ShortMessage(nMessage);
	m_Lock.Release();

	m_nProgram = static_cast<u8>(nIndex);
	return true;
}
