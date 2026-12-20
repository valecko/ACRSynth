//
// mks20synth.cpp
//
// mt32-pi - A baremetal MIDI synthesizer for Raspberry Pi
// Copyright (C) 2020-2023 Dale Whinham <daleyo@gmail.com>
//
// ACRSynth: MKS-20 engine (Roland SA piano from the original ROMs), see
// mks20synth.h and src/synth/mks20/.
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
#include "synth/mks20synth.h"
#include "utility.h"

LOGMODULE("mks20");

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
}

CMKS20Synth::CMKS20Synth(unsigned nSampleRate)
	: CSynthBase(nSampleRate),
	  m_pCore(nullptr),
	  m_pRomSets{},
	  m_Models{},
	  m_nModels(0),
	  m_nModel(0),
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

CMKS20Synth::~CMKS20Synth()
{
	delete m_pCore;
	for (CMKS20RomSet* pSet : m_pRomSets)
		delete pSet;
}

bool CMKS20Synth::ReadRom(const char* pName, uint8_t* pBuffer, size_t nSize, void* pContext)
{
	const std::string Path = *static_cast<const std::string*>(pContext) + "/" + pName;
	FIL File;
	if (f_open(&File, Path.c_str(), FA_READ | FA_OPEN_EXISTING) != FR_OK)
		return false;
	UINT nRead = 0;
	const bool bRead = f_size(&File) == nSize && f_read(&File, pBuffer, nSize, &nRead) == FR_OK && nRead == nSize;
	f_close(&File);
	return bRead;
}

bool CMKS20Synth::Initialize()
{
	const CConfig* const pConfig = CConfig::Get();
	m_nGain = pConfig->MKS20Gain;

	// path: složka na SD kartě (bez "SD:"), nebo celá cesta se svazkem
	const char* pPath = pConfig->MKS20Path;
	char Directory[64];
	snprintf(Directory, sizeof(Directory), strchr(pPath, ':') ? "%s" : "SD:%s", pPath);
	m_Directory = Directory;

	// Varianty = modely, jejichž ROM jsou kompletní (MKS-20 první)
	const char* pMissing = nullptr;
	for (unsigned i = 0; i < CMKS20Core::ModelCount; ++i)
	{
		const CMKS20Core::TModel Model = static_cast<CMKS20Core::TModel>(i);
		CMKS20RomSet* pSet = new (std::nothrow) CMKS20RomSet();
		if (pSet && pSet->Load(Model, ReadRom, &m_Directory))
		{
			LOGNOTE("%s ROMs loaded", CMKS20Core::GetModelName(Model));
			m_pRomSets[i] = pSet;
			m_Models[m_nModels++] = Model;
			continue;
		}
		if (pSet)
		{
			LOGNOTE("%s: missing %s/%s", CMKS20Core::GetModelName(Model), Directory, pSet->GetMissing());
			if (!pMissing)
				pMissing = pSet->GetMissing();
		}
		delete pSet;
	}

	if (!m_nModels)
	{
		m_pInitError = "Missing MKS-20 ROMs";
		LOGWARN("No MKS-20 / MK-80 ROMs in %s (first missing: %s), see sdcard/mks20/README.txt", Directory,
		        pMissing ? pMissing : "?");
		return false;
	}

	m_pCore = new (std::nothrow) CMKS20Core(m_nSampleRate);
	if (!m_pCore)
	{
		m_pInitError = "Out of memory";
		return false;
	}
	// Výchozí efekty z konfigurace (rychlost a hloubka 0-14)
	m_pCore->SetChorus(pConfig->MKS20Chorus, Utility::Clamp(pConfig->MKS20ChorusRate, 0, 14),
	                   Utility::Clamp(pConfig->MKS20ChorusDepth, 0, 14));
	m_pCore->SetTremolo(pConfig->MKS20Tremolo, Utility::Clamp(pConfig->MKS20TremoloRate, 0, 14),
	                    Utility::Clamp(pConfig->MKS20TremoloDepth, 0, 14));

	const unsigned nTone = static_cast<unsigned>(Utility::Clamp(pConfig->MKS20Tone, 1, static_cast<int>(CMKS20Core::ToneCount)) - 1);
	const unsigned nStart = CTimer::GetClockTicks();
	if (!m_pCore->Start(m_Models[0], m_pRomSets[m_Models[0]]->GetRoms(), nTone))
	{
		m_pInitError = "Out of memory";
		return false;
	}
	LOGNOTE("%s started, tone %s (%u kHz), %u ms", CMKS20Core::GetModelName(m_Models[0]),
	        CMKS20Core::GetToneName(m_Models[0], nTone), m_pCore->GetSourceRate() / 1000,
	        (CTimer::GetClockTicks() - nStart) / 1000);
	return true;
}

void CMKS20Synth::HandleMIDIShortMessage(u32 nMessage)
{
	const u8 nStatus = nMessage & 0xFF;
	if (nStatus < 0x80 || nStatus >= 0xF0)
		return;

	m_Lock.Acquire();
	m_pCore->ShortMessage(nStatus, (nMessage >> 8) & 0x7F, (nMessage >> 16) & 0x7F);
	m_Lock.Release();

	CSynthBase::HandleMIDIShortMessage(nMessage);
}

void CMKS20Synth::HandleMIDISysExMessage(const u8* pData, size_t nSize)
{
	// MKS-20 nemá vlastní SysEx (jen MIDI zprávy kanálu)
	(void)pData;
	(void)nSize;
}

bool CMKS20Synth::IsActive()
{
	return m_nSilentFrames < m_nSampleRate;
}

void CMKS20Synth::AllSoundOff()
{
	m_Lock.Acquire();
	m_pCore->AllSoundOff();
	m_Lock.Release();

	CSynthBase::AllSoundOff();
}

void CMKS20Synth::SetMasterVolume(u8 nVolume)
{
	m_Lock.Acquire();
	m_nVolume = Utility::Clamp(nVolume, static_cast<u8>(0), static_cast<u8>(100)) / 100.0f;
	m_Lock.Release();
}

size_t CMKS20Synth::Render(float* pOutBuffer, size_t nFrames)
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

	// Zátěž: měří se jen bloky, kdy něco zní (emulace běží pořád, ale tóny zatěžují čip)
	if (m_nSilentFrames == 0)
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

size_t CMKS20Synth::Render(s16* pOutBuffer, size_t nFrames)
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

void CMKS20Synth::ReportStatus() const
{
	if (!m_pUI)
		return;

	char Preset[48], Text[64];
	GetPresetName(Preset, sizeof(Preset));
	snprintf(Text, sizeof(Text), "MKS-20 %s", Preset);
	m_pUI->ShowSystemMessage(Text);
}

void CMKS20Synth::UpdateLCD(CLCD& LCD, unsigned int nTicks)
{
	if (m_bLoadReport)
	{
		LOGNOTE("Render load %u%% (max %u%%) while sounding", m_nReportLoad, m_nReportMaxLoad);
		m_bLoadReport = false;
	}

	const unsigned nColumns = LCD.GetType() == CLCD::TType::Graphical ? 21 : LCD.Width();
	char Text[64], Name[48];

	// Řádek 1 = zvuk, řádek 2 = model, efekty a vzorkovací kmitočet zvuku
	GetPresetName(Name, sizeof(Name));
	snprintf(Text, sizeof(Text), "%-*.*s", static_cast<int>(nColumns - 2), static_cast<int>(nColumns - 2), Name);
	LCD.Print(Text, 0, 0, true, false);

	if (LCD.Height() < 2)
		return;
	GetVariantName(Name, sizeof(Name));
	snprintf(Text, sizeof(Text), "%-6.6s %s %s %2uk", Name, m_pCore->GetChorusOn() ? "Cho" : "   ",
	         m_pCore->GetTremoloOn() ? "Trm" : "   ", m_pCore->GetSourceRate() / 1000);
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

size_t CMKS20Synth::GetVariantCount() const
{
	return m_nModels;
}

size_t CMKS20Synth::GetVariantIndex() const
{
	return m_nModel;
}

void CMKS20Synth::GetVariantName(char* pBuffer, size_t nSize) const
{
	if (nSize)
		snprintf(pBuffer, nSize, "%s", m_nModel < m_nModels ? CMKS20Core::GetModelName(m_Models[m_nModel]) : "");
}

bool CMKS20Synth::SetVariant(size_t nIndex)
{
	if (!m_pCore || nIndex >= m_nModels)
		return false;
	if (nIndex == m_nModel)
		return true;

	// Jiný model = nová emulace (dekódování vln a reset firmwaru), zvuk zůstane
	const CMKS20Core::TModel Model = m_Models[nIndex];
	m_Lock.Acquire();
	const bool bStarted = m_pCore->Start(Model, m_pRomSets[Model]->GetRoms(), m_pCore->GetTone());
	m_Lock.Release();
	if (!bStarted)
	{
		LOGERR("%s: cannot start (out of memory)", CMKS20Core::GetModelName(Model));
		return false;
	}
	m_nModel = nIndex;
	return true;
}

size_t CMKS20Synth::GetPresetCount() const
{
	return m_pCore && m_pCore->IsStarted() ? CMKS20Core::ToneCount : 0;
}

size_t CMKS20Synth::GetPresetIndex() const
{
	return m_pCore ? m_pCore->GetTone() : 0;
}

void CMKS20Synth::GetPresetName(char* pBuffer, size_t nSize) const
{
	if (nSize)
		snprintf(pBuffer, nSize, "%s", m_pCore ? CMKS20Core::GetToneName(m_pCore->GetModel(), m_pCore->GetTone()) : "");
}

bool CMKS20Synth::SetPreset(size_t nIndex)
{
	if (!m_pCore || nIndex >= GetPresetCount())
		return false;

	m_Lock.Acquire();
	m_pCore->SetTone(static_cast<unsigned>(nIndex));
	m_Lock.Release();
	return true;
}
