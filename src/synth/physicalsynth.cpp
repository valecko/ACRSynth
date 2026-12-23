//
// physicalsynth.cpp
//
// mt32-pi - A baremetal MIDI synthesizer for Raspberry Pi
// Copyright (C) 2020-2023 Dale Whinham <daleyo@gmail.com>
//
// ACRSynth: physical modelling engine based on Elements and Rings by Mutable
// Instruments (https://github.com/pichenettes/eurorack).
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

#include "config.h"
#include "lcd/ui.h"
#include "synth/physical/physicalcore.h"
#include "synth/physicalsynth.h"
#include "utility.h"

LOGMODULE("physical");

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

	// Log the render load after this much audio has been rendered while active
	constexpr unsigned LoadReportSeconds = 10;
}

CPhysicalSynth::CPhysicalSynth(unsigned nSampleRate)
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
	  m_nReportMaxLoad(0),
	  m_nReportModel(0),
	  m_nReportVoices(0)
{
}

CPhysicalSynth::~CPhysicalSynth()
{
	delete m_pCore;
}

bool CPhysicalSynth::Initialize()
{
	const CConfig* const pConfig = CConfig::Get();

	// Rings is built for 48 kHz, Elements (32 kHz) is resampled to 48 kHz
	if (m_nSampleRate != CPhysicalCore::SampleRate)
	{
		LOGWARN("Physical needs a sample rate of %d Hz (configured: %d Hz)", CPhysicalCore::SampleRate, m_nSampleRate);
		return false;
	}

	m_nGain = pConfig->PhysicalGain;

	m_pCore = new CPhysicalCore;
	if (!m_pCore)
		return false;

	const unsigned nVoices = Utility::Clamp(pConfig->PhysicalPolyphony, 1, static_cast<int>(CPhysicalCore::MaxElementsVoices));
	const unsigned nStrings = Utility::Clamp(pConfig->PhysicalRingsPolyphony, 1, static_cast<int>(CPhysicalCore::MaxRingsPolyphony));
	const unsigned nWarps = Utility::Clamp(pConfig->PhysicalWarpsPolyphony, 1, static_cast<int>(CPhysicalCore::MaxWarpsVoices));
	const unsigned nTides = Utility::Clamp(pConfig->PhysicalTidesPolyphony, 1, static_cast<int>(CPhysicalCore::MaxTidesVoices));
	if (!m_pCore->Initialize(nVoices, nStrings, nWarps, nTides))
	{
		LOGERR("Out of memory");
		return false;
	}

	m_pCore->SetPitchBendRange(Utility::Clamp(pConfig->PhysicalPitchBendRange, 0, 24));
	// mt32-pi.cfg counts models from 1, like the LCD
	m_pCore->SetModel(Utility::Clamp(pConfig->PhysicalModel, 1, static_cast<int>(CPhysicalCore::Models)) - 1);

	LOGNOTE("Physical initialized: %d voices, %d strings, %d Warps / %d Tides voices, model %d (%s)", nVoices, nStrings, nWarps,
	        nTides, m_pCore->GetModel() + 1, CPhysicalCore::GetModelName(m_pCore->GetModel()));
	return true;
}

void CPhysicalSynth::NextModel()
{
	m_Lock.Acquire();
	m_pCore->SetModel(m_pCore->GetModel() + 1);
	m_Lock.Release();
	ReportStatus();
}

void CPhysicalSynth::HandleMIDIShortMessage(u32 nMessage)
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
	const int nChannel = CConfig::Get()->PhysicalChannel;
	if (nChannel >= 1 && nChannel <= 16 && (nStatus & 0x0F) != nChannel - 1)
		return;

	m_Lock.Acquire();
	m_pCore->ShortMessage(nMessage);
	m_Lock.Release();

	CSynthBase::HandleMIDIShortMessage(nMessage);
}

void CPhysicalSynth::HandleMIDISysExMessage(const u8* pData, size_t nSize)
{
	// No SysEx
}

bool CPhysicalSynth::IsActive()
{
	m_Lock.Acquire();
	const bool bActive = m_pCore->GetActiveVoices() > 0 || m_nSilentFrames < m_nSampleRate / 2;
	m_Lock.Release();

	return bActive;
}

void CPhysicalSynth::AllSoundOff()
{
	m_Lock.Acquire();
	m_pCore->AllNotesOff();
	m_Lock.Release();

	CSynthBase::AllSoundOff();
}

void CPhysicalSynth::SetMasterVolume(u8 nVolume)
{
	m_Lock.Acquire();
	m_nVolume = Utility::Clamp(nVolume, static_cast<u8>(0), static_cast<u8>(100)) / 100.0f;
	m_Lock.Release();
}

size_t CPhysicalSynth::Render(float* pOutBuffer, size_t nFrames)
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

	// CPU load of this engine (only counted while it plays)
	if (m_nSilentFrames == 0)
	{
		m_nLoadMicros += nMicros;
		m_nLoadFrames += nFrames;
		const unsigned nBlockPercent = static_cast<unsigned>(100.0f * nMicros * m_nSampleRate / (1000000.0f * nFrames));
		m_nMaxLoadPercent = Utility::Max(m_nMaxLoadPercent, nBlockPercent);
		if (m_nLoadFrames >= LoadReportSeconds * m_nSampleRate && !m_bLoadReport)
		{
			m_nReportLoad = static_cast<unsigned>(100.0f * m_nLoadMicros * m_nSampleRate / (1000000.0f * m_nLoadFrames));
			m_nReportMaxLoad = m_nMaxLoadPercent;
			m_nReportModel = m_pCore->GetModel() + 1;
			m_nReportVoices = m_pCore->GetActiveVoices();
			m_nLoadMicros = 0;
			m_nLoadFrames = 0;
			m_nMaxLoadPercent = 0;
			m_bLoadReport = true;
		}
	}

	m_Lock.Release();
	return nFrames;
}

size_t CPhysicalSynth::Render(s16* pOutBuffer, size_t nFrames)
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

void CPhysicalSynth::ReportStatus() const
{
	if (!m_pUI)
		return;

	char Text[24];
	snprintf(Text, sizeof(Text), "Phys %02d %.12s", m_pCore->GetModel() + 1, CPhysicalCore::GetModelName(m_pCore->GetModel()));
	m_pUI->ShowSystemMessage(Text);
}

void CPhysicalSynth::UpdateLCD(CLCD& LCD, unsigned int nTicks)
{
	// Model number and name, source module, busy voices, and a level meter at the right edge
	float ChannelLevels[16], PeakLevels[16];
	m_MIDIMonitor.GetChannelLevels(nTicks, ChannelLevels, PeakLevels, 0);

	float nLevel = 0.0f, nPeak = 0.0f;
	for (u8 i = 0; i < 16; ++i)
	{
		nLevel = Utility::Max(nLevel, ChannelLevels[i]);
		nPeak = Utility::Max(nPeak, PeakLevels[i]);
	}

	if (m_bLoadReport)
	{
		LOGNOTE("Render load %d%% (max %d%%), model %d, %d voices", m_nReportLoad, m_nReportMaxLoad, m_nReportModel, m_nReportVoices);
		m_bLoadReport = false;
	}

	char Text[24];
	const unsigned nModel = m_pCore->GetModel();
	if (LCD.GetType() == CLCD::TType::Graphical)
	{
		snprintf(Text, sizeof(Text), "%02d %.16s", nModel + 1, CPhysicalCore::GetModelName(nModel));
		LCD.Print(Text, 0, 0, true, false);
		snprintf(Text, sizeof(Text), "%s  %d voices", CPhysicalCore::GetModuleName(CPhysicalCore::GetModule(nModel)),
		         m_pCore->GetActiveVoices());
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
		snprintf(Text, sizeof(Text), "%02d %-13.13s", nModel + 1, CPhysicalCore::GetModelName(nModel));
		LCD.Print(Text, 0, LCD.Height() - 1, true, false);
	}
}

namespace
{
	// ACRSynth: krátký název pro OLED – jen tisknutelné ASCII, bez mezer na začátku a konci,
	// nejvýše nMaxLength znaků (a vždy ukončený nulou)
	void CopyDisplayName(char* pBuffer, size_t nSize, const char* pName, size_t nMaxLength = 20)
	{
		if (nSize == 0)
			return;

		size_t nLength = 0;
		if (pName)
		{
			while (*pName == ' ')
				++pName;
			for (size_t i = 0; pName[i] && i < nMaxLength && nLength + 1 < nSize; ++i)
			{
				const char c = pName[i];
				pBuffer[nLength++] = (c >= 0x20 && c < 0x7F) ? c : ' ';
			}
		}
		while (nLength > 0 && pBuffer[nLength - 1] == ' ')
			--nLength;
		pBuffer[nLength] = '\0';
	}
}

// ACRSynth: varianta = modul (Elements, Rings, Warps, Tides), preset = model ve
// zvoleném modulu; program change a [physical] model číslují modely 1-36 napříč moduly
size_t CPhysicalSynth::GetVariantCount() const
{
	return m_pCore ? CPhysicalCore::Modules : 0;
}

size_t CPhysicalSynth::GetVariantIndex() const
{
	return m_pCore ? m_pCore->GetModule() : 0;
}

void CPhysicalSynth::GetVariantName(char* pBuffer, size_t nSize) const
{
	CopyDisplayName(pBuffer, nSize, m_pCore ? CPhysicalCore::GetModuleName(m_pCore->GetModule()) : "");
}

bool CPhysicalSynth::SetVariant(size_t nIndex)
{
	if (nIndex >= GetVariantCount())
		return false;

	m_Lock.Acquire();
	m_pCore->SetModel(CPhysicalCore::GetModuleFirstModel(static_cast<CPhysicalCore::TModule>(nIndex)));
	m_Lock.Release();
	return true;
}

size_t CPhysicalSynth::GetPresetCount() const
{
	if (!m_pCore)
		return 0;
	return CPhysicalCore::GetModuleModelCount(m_pCore->GetModule());
}

size_t CPhysicalSynth::GetPresetIndex() const
{
	return m_pCore ? m_pCore->GetModel() - CPhysicalCore::GetModuleFirstModel(m_pCore->GetModule()) : 0;
}

void CPhysicalSynth::GetPresetName(char* pBuffer, size_t nSize) const
{
	CopyDisplayName(pBuffer, nSize, m_pCore ? CPhysicalCore::GetModelName(m_pCore->GetModel()) : "");
}

bool CPhysicalSynth::SetPreset(size_t nIndex)
{
	if (nIndex >= GetPresetCount())
		return false;

	m_Lock.Acquire();
	m_pCore->SetModel(CPhysicalCore::GetModuleFirstModel(m_pCore->GetModule()) + static_cast<unsigned>(nIndex));
	m_Lock.Release();
	return true;
}

int CPhysicalSynth::GetControllerProfile() const
{
	return m_pCore ? static_cast<int>(m_pCore->GetModule()) : -1;
}
