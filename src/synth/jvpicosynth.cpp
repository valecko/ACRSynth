//
// jvpicosynth.cpp
//
// mt32-pi - A baremetal MIDI synthesizer for Raspberry Pi
// Copyright (C) 2020-2023 Dale Whinham <daleyo@gmail.com>
//
// ACRSynth: JV-880 instrument of the Pico engine (PicoFaceJV), see jvpicosynth.h
// and src/synth/jvpico/.
//
// This file is part of mt32-pi.
//
// mt32-pi is free software: you can redistribute it and/or modify it under the
// terms of the GNU General Public License as published by the Free Software
// Foundation, either version 3 of the License, or (at your option) any later
// version.
//
// mt32-pi is distributed in the hope that it will be useful, but WITHOUT ANY
// WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS
// FOR A PARTICULAR PURPOSE. See the GNU General Public License for more
// details.
//
// You should have received a copy of the GNU General Public License along with
// mt32-pi. If not, see <http://www.gnu.org/licenses/>.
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
#include "synth/jvpico/jvpicocore.h"
#include "synth/jvpicosynth.h"
#include "utility.h"

LOGMODULE("jvpico");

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
	// Akord 4 not: medián špičky 192 patchů 0,35, 90 % 0,70, plochy (B33, I86)
	// přes 2 – výstup -6 dB, zbytek dorovná limiter (TESTS_PICO.md)
	constexpr float OutputGain = 0.5f;

	// Celý soubor o přesné velikosti (nullptr = chybí nebo má jinou velikost)
	u8* ReadRom(const char* pDirectory, const char* pName, size_t nSize)
	{
		char Path[96];
		snprintf(Path, sizeof(Path), "%s/%s", pDirectory, pName);
		FIL File;
		if (f_open(&File, Path, FA_READ | FA_OPEN_EXISTING) != FR_OK)
		{
			LOGWARN("'%s' not found", Path);
			return nullptr;
		}
		u8* pData = f_size(&File) == nSize ? new (std::nothrow) u8[nSize] : nullptr;
		UINT nRead = 0;
		const bool bRead = pData && f_read(&File, pData, nSize, &nRead) == FR_OK && nRead == nSize;
		f_close(&File);
		if (!bRead)
		{
			LOGWARN("'%s': cannot read or wrong size (expected %u bytes)", Path, static_cast<unsigned>(nSize));
			delete[] pData;
			return nullptr;
		}
		return pData;
	}
}

CJVPicoSynth::CJVPicoSynth(unsigned nSampleRate)
	: CSynthBase(nSampleRate),
	  m_pCore(nullptr),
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

CJVPicoSynth::~CJVPicoSynth()
{
	delete m_pCore;
}

bool CJVPicoSynth::Initialize()
{
	const CConfig* const pConfig = CConfig::Get();
	m_nGain = pConfig->PicoJV880Gain;

	// path: složka na SD kartě (bez "SD:"), nebo celá cesta se svazkem;
	// výchozí jv880/ sdílí ROM s enginem JV-880
	const char* pPath = pConfig->PicoJV880Path;
	char Directory[64];
	snprintf(Directory, sizeof(Directory), strchr(pPath, ':') ? "%s" : "SD:%s", pPath);

	const unsigned nStart = CTimer::GetClockTicks();
	u8* pRom2 = ReadRom(Directory, "jv880_rom2.bin", CJVPicoCore::Rom2Size);
	if (!pRom2)
	{
		m_pInitError = "Missing JV-880 ROMs";
		return false;
	}
	m_pCore = new (std::nothrow) CJVPicoCore(m_nSampleRate);
	const char* pError = m_pCore ? m_pCore->Initialize(pRom2) : "Out of memory";
	delete[] pRom2;
	if (pError)
	{
		m_pInitError = pError;
		LOGWARN("%s/jv880_rom2.bin: %s", Directory, pError);
		return false;
	}

	// Wave ROM po jedné (2 MB zašifrovaně), rozšifrují se do jádra
	const char* const WaveRoms[2] = {"jv880_waverom1.bin", "jv880_waverom2.bin"};
	for (unsigned i = 0; i < 2; ++i)
	{
		u8* pWave = ReadRom(Directory, WaveRoms[i], CJVPicoCore::WaveRomSize);
		const bool bRead = pWave != nullptr;
		const bool bLoaded = bRead && m_pCore->LoadWaveRom(i, pWave);
		delete[] pWave;
		if (!bLoaded)
		{
			m_pInitError = bRead ? "Out of memory" : "Missing JV-880 ROMs";
			return false;
		}
	}

	m_pCore->SetVoices(static_cast<unsigned>(Utility::Clamp(pConfig->PicoJV880Voices, 1, static_cast<int>(CJVPicoCore::MaxVoices))));
	LOGNOTE("JV-880 ROMs loaded from %s, %u voices, %u ms", Directory, m_pCore->GetVoices(),
	        (CTimer::GetClockTicks() - nStart) / 1000);
	return true;
}

void CJVPicoSynth::HandleMIDIShortMessage(u32 nMessage)
{
	const u8 nStatus = nMessage & 0xFF;
	if (nStatus < 0x80 || nStatus >= 0xF0)
		return;

	m_Lock.Acquire();
	m_pCore->ShortMessage(nMessage);
	m_Lock.Release();

	CSynthBase::HandleMIDIShortMessage(nMessage);
}

void CJVPicoSynth::HandleMIDISysExMessage(const u8* pData, size_t nSize)
{
	// SysEx JV-880 (dump patche) engine nezná
}

bool CJVPicoSynth::IsActive()
{
	return m_nSilentFrames < m_nSampleRate;
}

void CJVPicoSynth::AllSoundOff()
{
	m_Lock.Acquire();
	m_pCore->AllSoundOff();
	m_Lock.Release();

	CSynthBase::AllSoundOff();
}

void CJVPicoSynth::SetMasterVolume(u8 nVolume)
{
	m_Lock.Acquire();
	m_nVolume = Utility::Clamp(nVolume, static_cast<u8>(0), static_cast<u8>(100)) / 100.0f;
	m_Lock.Release();
}

size_t CJVPicoSynth::Render(float* pOutBuffer, size_t nFrames)
{
	m_Lock.Acquire();

	const unsigned nStart = CTimer::GetClockTicks();
	m_pCore->Render(pOutBuffer, nFrames);
	const unsigned nMicros = CTimer::GetClockTicks() - nStart;

	const float nGain = OutputGain * m_nGain * m_nVolume;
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

	// Zátěž: měří se jen bloky s aktivními hlasy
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

size_t CJVPicoSynth::Render(s16* pOutBuffer, size_t nFrames)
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

void CJVPicoSynth::ReportStatus() const
{
	if (!m_pUI)
		return;

	char Preset[48], Text[64];
	GetPresetName(Preset, sizeof(Preset));
	snprintf(Text, sizeof(Text), "JV-880 %s", Preset);
	m_pUI->ShowSystemMessage(Text);
}

void CJVPicoSynth::UpdateLCD(CLCD& LCD, unsigned int nTicks)
{
	if (m_bLoadReport)
	{
		LOGNOTE("Render load %u%% (max %u%%) with voices active", m_nReportLoad, m_nReportMaxLoad);
		m_bLoadReport = false;
	}

	const unsigned nColumns = LCD.GetType() == CLCD::TType::Graphical ? 21 : LCD.Width();
	char Text[64], Name[48];

	// Řádek 1 = patch, řádek 2 = banka a hlasy
	GetPresetName(Name, sizeof(Name));
	snprintf(Text, sizeof(Text), "%-*.*s", static_cast<int>(nColumns - 2), static_cast<int>(nColumns - 2), Name);
	LCD.Print(Text, 0, 0, true, false);

	if (LCD.Height() < 2)
		return;
	GetVariantName(Name, sizeof(Name));
	snprintf(Text, sizeof(Text), "%-13.13s %2u/%-2u", Name, m_pCore->GetActiveVoices(), m_pCore->GetVoices());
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

size_t CJVPicoSynth::GetVariantCount() const
{
	return m_pCore ? CJVPicoCore::Banks : 0;
}

size_t CJVPicoSynth::GetVariantIndex() const
{
	return m_pCore ? m_pCore->GetBank() : 0;
}

void CJVPicoSynth::GetVariantName(char* pBuffer, size_t nSize) const
{
	if (nSize)
		snprintf(pBuffer, nSize, "%s", m_pCore ? CJVPicoCore::GetBankName(m_pCore->GetBank()) : "");
}

bool CJVPicoSynth::SetVariant(size_t nIndex)
{
	if (!m_pCore || nIndex >= CJVPicoCore::Banks)
		return false;

	m_Lock.Acquire();
	m_pCore->SelectPatch(static_cast<unsigned>(nIndex), m_pCore->GetPatch());
	m_Lock.Release();
	return true;
}

size_t CJVPicoSynth::GetPresetCount() const
{
	return m_pCore ? CJVPicoCore::Patches : 0;
}

size_t CJVPicoSynth::GetPresetIndex() const
{
	return m_pCore ? m_pCore->GetPatch() : 0;
}

void CJVPicoSynth::GetPresetName(char* pBuffer, size_t nSize) const
{
	if (!nSize)
		return;
	if (m_pCore)
		m_pCore->GetPatchName(m_pCore->GetBank(), m_pCore->GetPatch(), pBuffer, nSize);
	else
		pBuffer[0] = '\0';
}

bool CJVPicoSynth::SetPreset(size_t nIndex)
{
	if (!m_pCore || nIndex >= CJVPicoCore::Patches)
		return false;

	m_Lock.Acquire();
	m_pCore->SelectPatch(m_pCore->GetBank(), static_cast<unsigned>(nIndex));
	m_Lock.Release();
	return true;
}
