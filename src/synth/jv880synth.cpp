//
// jv880synth.cpp
//
// mt32-pi - A baremetal MIDI synthesizer for Raspberry Pi
// Copyright (C) 2020-2023 Dale Whinham <daleyo@gmail.com>
//
// ACRSynth: Roland JV-880 engine (Mini-JV880 emulator, user-provided ROMs).
// Only built with JV880=1 – see the licence note in synth/jv880/jv880core.h.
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
#include <fatfs/ff.h>

#include <cmath>
#include <cstdio>
#include <cstring>
#include <new>

#include "config.h"
#include "lcd/ui.h"
#include "synth/jv880/jv880core.h"
#include "synth/jv880synth.h"
#include "utility.h"

LOGMODULE("jv880");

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

	const char* const RomDirectory = "SD:jv880";

	// Výběr presetu tlačítky hatu: režim Patch = 64 vnitřních patchů (program change
	// na kanálu 1), režim Performance = 16 vnitřních performancí (program change na
	// kontrolním kanálu JV-880, výchozí 16)
	constexpr size_t PatchCount = 64;
	constexpr size_t PerformCount = 16;
	constexpr u8 PatchChannel = 0;
	constexpr u8 PerformControlChannel = 15;

	// Reads exactly nSize bytes of SD:jv880/<pName> into a new buffer
	u8* LoadFile(const char* pName, size_t nSize, bool bRequired)
	{
		char Path[64];
		snprintf(Path, sizeof(Path), "%s/%s", RomDirectory, pName);

		FIL File;
		if (f_open(&File, Path, FA_READ | FA_OPEN_EXISTING) != FR_OK)
		{
			if (bRequired)
				LOGWARN("'%s' not found", Path);
			return nullptr;
		}

		u8* pData = new (std::nothrow) u8[nSize];
		UINT nRead = 0;
		const bool bOk = pData && f_size(&File) == nSize && f_read(&File, pData, nSize, &nRead) == FR_OK && nRead == nSize;
		f_close(&File);

		if (!bOk)
		{
			LOGWARN("'%s' has the wrong size (expected %u bytes)", Path, static_cast<unsigned>(nSize));
			delete[] pData;
			return nullptr;
		}
		return pData;
	}
}

CJV880Synth::CJV880Synth(unsigned nSampleRate)
	: CSynthBase(nSampleRate),
	  m_pCore(nullptr),
	  m_nGain(1.0f),
	  m_nVolume(1.0f),
	  m_nSilentFrames(0),
	  m_bPerformMode(true),
	  m_nPatchProgram(0),
	  m_nPerformProgram(0)
{
}

CJV880Synth::~CJV880Synth()
{
	delete m_pCore;
}

bool CJV880Synth::Initialize()
{
	const CConfig* const pConfig = CConfig::Get();
	m_nGain = pConfig->JV880Gain;

	u8* pRom1 = LoadFile("jv880_rom1.bin", CJV880Core::Rom1Size, true);
	u8* pRom2 = LoadFile("jv880_rom2.bin", CJV880Core::Rom2Size, true);
	u8* pWave1 = LoadFile("jv880_waverom1.bin", CJV880Core::WaveRomSize, true);
	u8* pWave2 = LoadFile("jv880_waverom2.bin", CJV880Core::WaveRomSize, true);
	u8* pNVRam = LoadFile("jv880_nvram.bin", CJV880Core::NVRamSize, false);

	bool bResult = false;
	if (pRom1 && pRom2 && pWave1 && pWave2)
	{
		m_pCore = new (std::nothrow) CJV880Core(m_nSampleRate);
		if (m_pCore)
		{
			if (!pNVRam)
				LOGNOTE("No jv880_nvram.bin: running Utility/Factory preset");
			bResult = m_pCore->Initialize(pRom1, pRom2, pWave1, pWave2, pNVRam);
		}
	}
	else
		m_pInitError = "Missing JV-880 ROMs";
	if (!(pRom1 && pRom2 && pWave1 && pWave2))
		LOGWARN("JV-880 ROMs missing in %s (jv880_rom1/rom2/waverom1/waverom2.bin)", RomDirectory);

	delete[] pRom1;
	delete[] pRom2;
	delete[] pWave1;
	delete[] pWave2;

	if (!bResult)
		return false;

	// Keep the initialised memory, so the factory preset runs only once
	if (!pNVRam)
	{
		char Path[64];
		snprintf(Path, sizeof(Path), "%s/jv880_nvram.bin", RomDirectory);
		FIL File;
		UINT nWritten = 0;
		if (f_open(&File, Path, FA_WRITE | FA_CREATE_ALWAYS) == FR_OK)
		{
			f_write(&File, m_pCore->GetNVRam(), CJV880Core::NVRamSize, &nWritten);
			f_close(&File);
			LOGNOTE("Initialised NVRAM saved to %s", Path);
		}
	}
	delete[] pNVRam;

	// Firmware startuje v režimu Performance (displej "Perf ..."), jinak je v režimu Patch
	m_bPerformMode = strstr(m_pCore->GetLCDLine(0), "Perf") != nullptr;

	LOGNOTE("JV-880 running: '%s'", m_pCore->GetLCDLine(0));
	return true;
}

void CJV880Synth::TogglePatchPerform()
{
	m_Lock.Acquire();
	m_pCore->TogglePatchPerform();
	m_bPerformMode = !m_bPerformMode;
	m_Lock.Release();
}

void CJV880Synth::HandleMIDIShortMessage(u32 nMessage)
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

	if ((nStatus & 0xF0) == 0xC0)
		TrackProgramChange(nStatus & 0x0F, (nMessage >> 8) & 0x7F);

	CSynthBase::HandleMIDIShortMessage(nMessage);
}

void CJV880Synth::HandleMIDISysExMessage(const u8* pData, size_t nSize)
{
	// Roland JV-880 SysEx goes straight to the emulated firmware
	m_Lock.Acquire();
	m_pCore->SysEx(pData, nSize);
	m_Lock.Release();
}

bool CJV880Synth::IsActive()
{
	return m_nSilentFrames < m_nSampleRate;
}

void CJV880Synth::AllSoundOff()
{
	m_Lock.Acquire();
	m_pCore->AllNotesOff();
	m_Lock.Release();

	CSynthBase::AllSoundOff();
}

void CJV880Synth::SetMasterVolume(u8 nVolume)
{
	m_Lock.Acquire();
	m_nVolume = Utility::Clamp(nVolume, static_cast<u8>(0), static_cast<u8>(100)) / 100.0f;
	m_Lock.Release();
}

size_t CJV880Synth::Render(float* pOutBuffer, size_t nFrames)
{
	m_Lock.Acquire();

	m_pCore->Render(pOutBuffer, nFrames);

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

	m_Lock.Release();
	return nFrames;
}

size_t CJV880Synth::Render(s16* pOutBuffer, size_t nFrames)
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

void CJV880Synth::ReportStatus() const
{
	if (!m_pUI)
		return;

	char Text[24];
	snprintf(Text, sizeof(Text), "%.20s", m_pCore->GetLCDLine(1));
	m_pUI->ShowSystemMessage(Text);
}

void CJV880Synth::UpdateLCD(CLCD& LCD, unsigned int nTicks)
{
	// Mirror the JV-880's own 2 x 24 character display (cut to the width of the OLED)
	char Text[25];
	const unsigned nColumns = LCD.GetType() == CLCD::TType::Graphical ? 21 : LCD.Width();
	for (unsigned nLine = 0; nLine < 2 && nLine < LCD.Height(); ++nLine)
	{
		snprintf(Text, sizeof(Text), "%.*s", static_cast<int>(Utility::Min(nColumns, 24u)), m_pCore->GetLCDLine(nLine));
		LCD.Print(Text, 0, nLine, true, false);
	}
}

void CJV880Synth::TrackProgramChange(u8 nChannel, u8 nProgram)
{
	// Číslo patche / performance, které firmware vybere (vyšší čísla míří na kartu)
	if (!m_bPerformMode && nChannel == PatchChannel && nProgram < PatchCount)
		m_nPatchProgram = nProgram;
	else if (m_bPerformMode && nChannel == PerformControlChannel && nProgram < PerformCount)
		m_nPerformProgram = nProgram;
}

size_t CJV880Synth::GetVariantCount() const
{
	return m_pCore ? 2 : 0;
}

size_t CJV880Synth::GetVariantIndex() const
{
	return m_bPerformMode ? 1 : 0;
}

void CJV880Synth::GetVariantName(char* pBuffer, size_t nSize) const
{
	if (nSize)
		snprintf(pBuffer, nSize, "%s", m_bPerformMode ? "Performance" : "Patch");
}

bool CJV880Synth::SetVariant(size_t nIndex)
{
	if (!m_pCore || nIndex >= 2)
		return false;

	// Režim se přepíná tlačítkem PATCH/PERFORM emulovaného panelu (jako tlačítko 2)
	if ((nIndex == 1) != m_bPerformMode)
		TogglePatchPerform();

	return true;
}

size_t CJV880Synth::GetPresetCount() const
{
	if (!m_pCore)
		return 0;
	return m_bPerformMode ? PerformCount : PatchCount;
}

size_t CJV880Synth::GetPresetIndex() const
{
	return m_bPerformMode ? m_nPerformProgram : m_nPatchProgram;
}

void CJV880Synth::GetPresetName(char* pBuffer, size_t nSize) const
{
	if (!nSize)
		return;

	if (m_bPerformMode || !m_pCore)
	{
		snprintf(pBuffer, nSize, "Perform %u", static_cast<unsigned>(m_nPerformProgram) + 1);
		return;
	}

	// V režimu Patch ukazuje displej JV-880 číslo a název patche ("I01 JV Strings");
	// název se převezme, jen když displej ukazuje právě sledované číslo
	const unsigned nPatch = static_cast<unsigned>(m_nPatchProgram) + 1;
	char Token[12];
	snprintf(Token, sizeof(Token), "I%02u", nPatch);

	for (unsigned nLine = 0; nLine < 2; ++nLine)
	{
		char Line[25];
		snprintf(Line, sizeof(Line), "%s", m_pCore->GetLCDLine(nLine));

		const char* pToken = strstr(Line, Token);
		if (!pToken || (pToken != Line && pToken[-1] != ' '))
			continue;

		const char* pName = pToken + strlen(Token);
		if (*pName != ' ' && *pName != ':' && *pName != '-')
			continue;
		while (*pName == ' ' || *pName == ':' || *pName == '-')
			++pName;

		size_t nLength = strlen(pName);
		while (nLength && pName[nLength - 1] == ' ')
			--nLength;
		if (!nLength)
			continue;

		snprintf(pBuffer, nSize, "%.*s", static_cast<int>(nLength), pName);
		return;
	}

	snprintf(pBuffer, nSize, "Patch I%02u", nPatch);
}

bool CJV880Synth::SetPreset(size_t nIndex)
{
	if (!m_pCore || nIndex >= GetPresetCount())
		return false;

	// Program change jako z MIDI: v režimu Patch na kanálu 1, v režimu Performance
	// na kontrolním kanálu
	const u8 nChannel = m_bPerformMode ? PerformControlChannel : PatchChannel;
	const u32 nMessage = (0xC0 | nChannel) | (static_cast<u32>(nIndex) << 8);

	m_Lock.Acquire();
	m_pCore->ShortMessage(nMessage);
	m_Lock.Release();

	TrackProgramChange(nChannel, static_cast<u8>(nIndex));
	return true;
}
