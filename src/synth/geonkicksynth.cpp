//
// geonkicksynth.cpp
//
// mt32-pi - A baremetal MIDI synthesizer for Raspberry Pi
// Copyright (C) 2020-2023 Dale Whinham <daleyo@gmail.com>
//
// ACRSynth: Geonkick engine (percussion synthesis with the Geonkick DSP).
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
#include <cstring>
#include <new>

#include "config.h"
#include "lcd/ui.h"
#include "synth/geonkicksynth.h"
#include "utility.h"

LOGMODULE("geonkick");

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

CGeonkickSynth::CGeonkickSynth(unsigned nSampleRate)
	: CSynthBase(nSampleRate),
	  m_pCore(nullptr),
	  m_RenderLock(TASK_LEVEL),
	  m_pCache{},
	  m_nWantedKit(0),
	  m_bRendering(false),
	  m_nGain(1.0f),
	  m_nVolume(1.0f),
	  m_nSilentFrames(0),
	  m_nLoadMicros(0),
	  m_nLoadFrames(0),
	  m_nMaxLoadPercent(0),
	  m_bLoadReport(false),
	  m_nReportLoad(0),
	  m_nReportMaxLoad(0),
	  m_nLastRenderMillis(0),
	  m_bRenderReport(false)
{
	static_assert(sizeof(m_pCache) / sizeof(m_pCache[0]) >= 9, "kit cache too small");
}

CGeonkickSynth::~CGeonkickSynth()
{
	for (CGeonkickCore::TBank* pBank : m_pCache)
		CGeonkickCore::FreeBank(pBank);
	delete m_pCore;
}

bool CGeonkickSynth::Initialize()
{
	const CConfig* const pConfig = CConfig::Get();
	m_nGain = pConfig->GeonkickGain;

	m_pCore = new (std::nothrow) CGeonkickCore(m_nSampleRate);
	if (!m_pCore || !m_pCore->IsReady())
	{
		m_pInitError = "Out of memory";
		return false;
	}

	const unsigned nKits = Utility::Min(CGeonkickCore::GetKitCount(), static_cast<unsigned>(sizeof(m_pCache) / sizeof(m_pCache[0])));
	m_nWantedKit = static_cast<unsigned>(Utility::Clamp(pConfig->GeonkickKit, 1, static_cast<int>(nKits)) - 1);
	m_pCore->SetChannel(static_cast<unsigned>(Utility::Clamp(pConfig->GeonkickChannel, 0, 16)));

	// Kit se renderuje až při prvním použití enginu (start ostatních enginů nezdržuje)
	LOGNOTE("%u kits, %u percussions, kit %s on channel %u (rendered on first use)", nKits,
	        CGeonkickCore::GetPercussionCount(), CGeonkickCore::GetKitName(m_nWantedKit), m_pCore->GetChannel());
	return true;
}

bool CGeonkickSynth::LoadKit(unsigned nKit)
{
	if (!m_pCore || nKit >= CGeonkickCore::GetKitCount() || nKit >= sizeof(m_pCache) / sizeof(m_pCache[0]))
		return false;

	// Render je pomalý (na Pi sekundy): mimo audio zámek, jen jeden najednou
	m_RenderLock.Acquire();
	if (!m_pCache[nKit])
	{
		m_bRendering = true;
		const unsigned nStart = CTimer::GetClockTicks();
		m_pCache[nKit] = m_pCore->RenderKit(nKit);
		m_nLastRenderMillis = (CTimer::GetClockTicks() - nStart) / 1000;
		m_bRendering = false;
		m_bRenderReport = true;
	}
	CGeonkickCore::TBank* const pBank = m_pCache[nKit];
	m_RenderLock.Release();

	if (!pBank)
	{
		LOGERR("Out of memory for kit %s", CGeonkickCore::GetKitName(nKit));
		return false;
	}

	m_Lock.Acquire();
	m_pCore->InstallKit(pBank);	// stará banka zůstává v paměti (m_pCache)
	m_Lock.Release();
	m_nWantedKit = nKit;
	return true;
}

void CGeonkickSynth::HandleMIDIShortMessage(u32 nMessage)
{
	const u8 nStatus = nMessage & 0xFF;
	if (!m_pCore)
		return;

	// Program change na kanálu bicích = kit (jako výběr bicí sady GM / GS)
	const unsigned nChannel = m_pCore->GetChannel();
	if ((nStatus & 0xF0) == 0xC0 && (!nChannel || (nStatus & 0x0F) == nChannel - 1))
	{
		const unsigned nProgram = (nMessage >> 8) & 0x7F;
		LoadKit(nProgram % CGeonkickCore::GetKitCount());
	}
	else
	{
		// První zpráva enginu: render zvoleného kitu
		if (!m_pCore->HasKit())
			LoadKit(m_nWantedKit);

		m_Lock.Acquire();
		m_pCore->ShortMessage(nMessage);
		m_Lock.Release();
	}

	if (nStatus >= 0x80 && nStatus < 0xF0)
		CSynthBase::HandleMIDIShortMessage(nMessage);
}

void CGeonkickSynth::HandleMIDISysExMessage(const u8* pData, size_t nSize)
{
	// GM / GS reset: výchozí ovladače a zastavení hlasů
	static const u8 GMReset[] = {0xF0, 0x7E, 0x7F, 0x09, 0x01, 0xF7};
	static const u8 GSReset[] = {0xF0, 0x41, 0x10, 0x42, 0x12, 0x40, 0x00, 0x7F, 0x00, 0x41, 0xF7};
	if (m_pCore && ((nSize == sizeof(GMReset) && !memcmp(pData, GMReset, nSize)) ||
	                (nSize == sizeof(GSReset) && !memcmp(pData, GSReset, nSize))))
	{
		m_Lock.Acquire();
		m_pCore->ShortMessage(0xFF);
		m_Lock.Release();
	}
}

bool CGeonkickSynth::IsActive()
{
	return m_nSilentFrames < m_nSampleRate;
}

void CGeonkickSynth::AllSoundOff()
{
	if (m_pCore)
	{
		m_Lock.Acquire();
		m_pCore->AllSoundOff();
		m_Lock.Release();
	}

	CSynthBase::AllSoundOff();
}

void CGeonkickSynth::SetMasterVolume(u8 nVolume)
{
	m_Lock.Acquire();
	m_nVolume = Utility::Clamp(nVolume, static_cast<u8>(0), static_cast<u8>(100)) / 100.0f;
	m_Lock.Release();
}

size_t CGeonkickSynth::Render(float* pOutBuffer, size_t nFrames)
{
	m_Lock.Acquire();

	const unsigned nStart = CTimer::GetClockTicks();
	m_pCore->Render(pOutBuffer, nFrames);
	const unsigned nMicros = CTimer::GetClockTicks() - nStart;
	const bool bVoices = m_pCore->GetActiveVoices() > 0;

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

	// Zátěž: jen bloky se znějícími hlasy
	if (bVoices)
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

size_t CGeonkickSynth::Render(s16* pOutBuffer, size_t nFrames)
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

void CGeonkickSynth::ReportStatus() const
{
	if (!m_pUI)
		return;

	char Preset[48], Text[64];
	GetPresetName(Preset, sizeof(Preset));
	snprintf(Text, sizeof(Text), "%s %s", CGeonkickCore::GetKitName(GetVariantIndex()), Preset);
	m_pUI->ShowSystemMessage(Text);
}

void CGeonkickSynth::UpdateLCD(CLCD& LCD, unsigned int nTicks)
{
	if (m_bLoadReport)
	{
		LOGNOTE("Render load %u%% (max %u%%)", m_nReportLoad, m_nReportMaxLoad);
		m_bLoadReport = false;
	}
	if (m_bRenderReport)
	{
		LOGNOTE("Kit %s rendered in %u ms", CGeonkickCore::GetKitName(m_nWantedKit), m_nLastRenderMillis);
		m_bRenderReport = false;
	}

	const unsigned nColumns = LCD.GetType() == CLCD::TType::Graphical ? 21 : LCD.Width();
	char Text[64], Name[48];

	// Řádek 1 = vybraný nástroj (preset), řádek 2 = kit a znějící hlasy
	if (m_bRendering)
		snprintf(Name, sizeof(Name), "Rendering kit...");
	else
		GetPresetName(Name, sizeof(Name));
	snprintf(Text, sizeof(Text), "%-*.*s", static_cast<int>(nColumns - 2), static_cast<int>(nColumns - 2), Name);
	LCD.Print(Text, 0, 0, true, false);

	if (LCD.Height() < 2)
		return;
	snprintf(Text, sizeof(Text), "%-13.13s %2u vc", CGeonkickCore::GetKitName(GetVariantIndex()),
	         m_pCore ? m_pCore->GetActiveVoices() : 0);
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

size_t CGeonkickSynth::GetVariantCount() const
{
	return m_pCore ? CGeonkickCore::GetKitCount() : 0;
}

size_t CGeonkickSynth::GetVariantIndex() const
{
	if (!m_pCore)
		return 0;
	return m_pCore->HasKit() ? m_pCore->GetKitIndex() : m_nWantedKit;
}

void CGeonkickSynth::GetVariantName(char* pBuffer, size_t nSize) const
{
	if (nSize)
		snprintf(pBuffer, nSize, "%s", m_pCore ? CGeonkickCore::GetKitName(GetVariantIndex()) : "");
}

bool CGeonkickSynth::SetVariant(size_t nIndex)
{
	if (!m_pCore || nIndex >= CGeonkickCore::GetKitCount())
		return false;
	return LoadKit(static_cast<unsigned>(nIndex));
}

size_t CGeonkickSynth::GetPresetCount() const
{
	if (!m_pCore)
		return 0;
	return m_pCore->HasKit() ? m_pCore->GetSlotCount() : CGeonkickCore::GetKit(m_nWantedKit).nSlots;
}

size_t CGeonkickSynth::GetPresetIndex() const
{
	return m_pCore ? m_pCore->GetSelectedSlot() : 0;
}

void CGeonkickSynth::GetPresetName(char* pBuffer, size_t nSize) const
{
	if (!nSize)
		return;
	if (!m_pCore)
	{
		pBuffer[0] = '\0';
		return;
	}
	const unsigned nSlot = m_pCore->GetSelectedSlot();
	const TGeonkickKit& Kit = CGeonkickCore::GetKit(GetVariantIndex());
	if (nSlot < Kit.nSlots)
		snprintf(pBuffer, nSize, "%u %s", Kit.pSlots[nSlot].nNote, Kit.pSlots[nSlot].pName);
	else
		pBuffer[0] = '\0';
}

bool CGeonkickSynth::SetPreset(size_t nIndex)
{
	if (!m_pCore)
		return false;
	if (!m_pCore->HasKit() && !LoadKit(m_nWantedKit))
		return false;
	if (nIndex >= m_pCore->GetSlotCount())
		return false;
	m_Lock.Acquire();
	m_pCore->SelectSlot(static_cast<unsigned>(nIndex));
	m_Lock.Release();
	return true;
}
