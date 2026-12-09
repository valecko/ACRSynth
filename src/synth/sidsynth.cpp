//
// sidsynth.cpp
//
// mt32-pi - A baremetal MIDI synthesizer for Raspberry Pi
// Copyright (C) 2020-2023 Dale Whinham <daleyo@gmail.com>
//
// ACRSynth: Commodore 64 SID engine (MOS 6581 / CSG 8580 emulated by reSIDfp
// from libresidfp, MIDI layer CSidCore, no ROM needed).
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

#include <cmath>
#include <cstdio>
#include <new>

#include "config.h"
#include "lcd/ui.h"
#include "synth/sid/sidcore.h"
#include "synth/sidsynth.h"
#include "utility.h"

LOGMODULE("sid");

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

	const char* const VariantNames[] = {"MOS 6581", "CSG 8580"};
	const char* const ModelNames[] = {"6581", "8580"};
}

CSidSynth::CSidSynth(unsigned nSampleRate)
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

CSidSynth::~CSidSynth()
{
	delete m_pCore;
}

bool CSidSynth::Initialize()
{
	const CConfig* const pConfig = CConfig::Get();
	m_nGain = pConfig->SidGain;

	const CSidCore::TModel Model = pConfig->SidModel == 8580 ? CSidCore::TModel::CSG8580 : CSidCore::TModel::MOS6581;

	// Tabulky filtru 6581 a 8580 (op-amp model) se počítají při startu
	const unsigned nStart = CTimer::GetClockTicks();
	m_pCore = new (std::nothrow) CSidCore(m_nSampleRate);
	if (!m_pCore || !m_pCore->Start(Model))
	{
		m_pInitError = "Out of memory";
		LOGWARN("Start failed (out of memory?)");
		delete m_pCore;
		m_pCore = nullptr;
		return false;
	}
	const unsigned nMicros = CTimer::GetClockTicks() - nStart;

	m_pCore->SetPitchBendRange(Utility::Clamp(pConfig->SidPitchBendRange, 0, 24));
	// mt32-pi.cfg counts programs from 1, like the LCD
	m_pCore->SetProgram(Utility::Clamp(pConfig->SidProgram, 1, static_cast<int>(CSidCore::Programs)) - 1);

	LOGNOTE("SID %s (reSIDfp) at %d Hz, tables %u ms, program %u (%s)", ModelNames[static_cast<int>(Model)], m_nSampleRate,
	        nMicros / 1000, m_pCore->GetProgram() + 1, CSidCore::GetProgramName(m_pCore->GetProgram()));
	return true;
}

void CSidSynth::HandleMIDIShortMessage(u32 nMessage)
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

	// Channel filter (0 = omni)
	const int nChannel = CConfig::Get()->SidChannel;
	if (nChannel >= 1 && nChannel <= 16 && (nStatus & 0x0F) != nChannel - 1)
		return;

	m_Lock.Acquire();
	m_pCore->ShortMessage(nMessage);
	m_Lock.Release();

	if ((nStatus & 0xF0) == 0xC0)
		ReportStatus();

	CSynthBase::HandleMIDIShortMessage(nMessage);
}

void CSidSynth::HandleMIDISysExMessage(const u8* pData, size_t nSize)
{
	// No SysEx
}

bool CSidSynth::IsActive()
{
	m_Lock.Acquire();
	const bool bActive = m_pCore->GetActiveVoices() > 0 || m_nSilentFrames < m_nSampleRate / 2;
	m_Lock.Release();

	return bActive;
}

void CSidSynth::AllSoundOff()
{
	m_Lock.Acquire();
	m_pCore->AllSoundOff();
	m_Lock.Release();

	CSynthBase::AllSoundOff();
}

void CSidSynth::SetMasterVolume(u8 nVolume)
{
	m_Lock.Acquire();
	m_nVolume = Utility::Clamp(nVolume, static_cast<u8>(0), static_cast<u8>(100)) / 100.0f;
	m_Lock.Release();
}

size_t CSidSynth::Render(float* pOutBuffer, size_t nFrames)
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

	// Zátěž: čip běží pořád (1 MHz i v tichu), počítá se každý blok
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

size_t CSidSynth::Render(s16* pOutBuffer, size_t nFrames)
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

void CSidSynth::ReportStatus() const
{
	if (!m_pUI)
		return;

	char Text[24];
	snprintf(Text, sizeof(Text), "SID %u %s", m_pCore->GetProgram() + 1, CSidCore::GetProgramName(m_pCore->GetProgram()));
	m_pUI->ShowSystemMessage(Text);
}

void CSidSynth::UpdateLCD(CLCD& LCD, unsigned int nTicks)
{
	if (m_bLoadReport)
	{
		LOGNOTE("Render load %u%% (max %u%%)", m_nReportLoad, m_nReportMaxLoad);
		m_bLoadReport = false;
	}

	// Program, model čipu a hlasy, vpravo úroveň výstupu
	float ChannelLevels[16], PeakLevels[16];
	m_MIDIMonitor.GetChannelLevels(nTicks, ChannelLevels, PeakLevels, 0);

	float nLevel = 0.0f, nPeak = 0.0f;
	for (u8 i = 0; i < 16; ++i)
	{
		nLevel = Utility::Max(nLevel, ChannelLevels[i]);
		nPeak = Utility::Max(nPeak, PeakLevels[i]);
	}

	char Text[24];
	const unsigned nProgram = m_pCore->GetProgram();
	const char* pName = CSidCore::GetProgramName(nProgram);
	if (LCD.GetType() == CLCD::TType::Graphical)
	{
		snprintf(Text, sizeof(Text), "%u %.16s", nProgram + 1, pName);
		LCD.Print(Text, 0, 0, true, false);
		snprintf(Text, sizeof(Text), "SID %s  %u/%u voices", ModelNames[static_cast<int>(m_pCore->GetModel())],
		         m_pCore->GetActiveVoices(), CSidCore::Voices);
		LCD.Print(Text, 0, 1, true, false);

		const u8 nHeight = LCD.Height();
		const u8 nWidth = LCD.Width();
		const u8 nX1 = nWidth - 5, nX2 = nWidth - 1;
		const u8 nBarHeight = static_cast<u8>(Utility::Clamp(nLevel, 0.0f, 1.0f) * nHeight);
		if (nBarHeight > 0)
			LCD.DrawFilledRect(nX1, nHeight - nBarHeight, nX2, nHeight - 1);
		const u8 nPeakY = nHeight - 1 - static_cast<u8>(Utility::Clamp(nPeak, 0.0f, 1.0f) * (nHeight - 1));
		LCD.DrawFilledRect(nX1, nPeakY, nX2, nPeakY);
	}
	else
	{
		snprintf(Text, sizeof(Text), "%u %-14.14s", nProgram + 1, pName);
		LCD.Print(Text, 0, LCD.Height() - 1, true, false);
	}
}

// Varianta = model čipu; jen čtení stavu jádra (bez zámku)
size_t CSidSynth::GetVariantCount() const
{
	return m_pCore ? 2 : 0;
}

size_t CSidSynth::GetVariantIndex() const
{
	return m_pCore ? static_cast<size_t>(m_pCore->GetModel()) : 0;
}

void CSidSynth::GetVariantName(char* pBuffer, size_t nSize) const
{
	if (nSize)
		snprintf(pBuffer, nSize, "%s", VariantNames[GetVariantIndex()]);
}

bool CSidSynth::SetVariant(size_t nIndex)
{
	if (!m_pCore || nIndex >= GetVariantCount())
		return false;

	// Tabulky obou modelů už jsou spočítané: přepnutí je rychlé (DAC, vlny)
	m_Lock.Acquire();
	m_pCore->SetModel(static_cast<CSidCore::TModel>(nIndex));
	m_Lock.Release();
	return true;
}

size_t CSidSynth::GetPresetCount() const
{
	return m_pCore ? CSidCore::Programs : 0;
}

size_t CSidSynth::GetPresetIndex() const
{
	return m_pCore ? m_pCore->GetProgram() : 0;
}

void CSidSynth::GetPresetName(char* pBuffer, size_t nSize) const
{
	if (nSize)
		snprintf(pBuffer, nSize, "%s", m_pCore ? CSidCore::GetProgramName(m_pCore->GetProgram()) : "");
}

bool CSidSynth::SetPreset(size_t nIndex)
{
	if (!m_pCore || nIndex >= GetPresetCount())
		return false;

	m_Lock.Acquire();
	m_pCore->SetProgram(static_cast<unsigned>(nIndex));
	m_Lock.Release();
	return true;
}
