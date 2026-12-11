//
// faustsynth.cpp
//
// ACRSynth: engine Faust (viz faustsynth.h). Bez souborů a ROM: Initialize() vytvoří
// instance všech modelů pro všechny hlasy a selže jen při nedostatku paměti.
//
// This file is part of ACRSynth (mt32-pi fork), GPLv3+.
//

#include <circle/logger.h>
#include <circle/timer.h>

#include <cmath>
#include <cstdio>
#include <cstring>
#include <new>

#include "config.h"
#include "lcd/ui.h"
#include "synth/faust/faustcore.h"
#include "synth/faustsynth.h"
#include "utility.h"

LOGMODULE("faust");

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

	bool EqualsNoCase(const char* a, const char* b)
	{
		for (; *a && *b; ++a, ++b)
			if ((*a | 0x20) != (*b | 0x20))
				return false;
		return *a == *b;
	}
}

CFaustSynth::CFaustSynth(unsigned nSampleRate)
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

CFaustSynth::~CFaustSynth()
{
	delete m_pCore;
}

bool CFaustSynth::Initialize()
{
	const CConfig* const pConfig = CConfig::Get();

	m_nGain = pConfig->FaustGain;
	const unsigned nVoices = Utility::Clamp(pConfig->FaustVoices, 1, static_cast<int>(CFaustCore::MaxVoices));
	const unsigned nStart = CTimer::GetClockTicks();
	m_pCore = new (std::nothrow) CFaustCore(m_nSampleRate);
	if (!m_pCore || !m_pCore->Initialize(nVoices))
	{
		m_pInitError = "Out of memory";
		LOGERR("Out of memory");
		return false;
	}
	m_pCore->SetPitchBendRange(Utility::Clamp(pConfig->FaustPitchBendRange, 0, 24));

	// Nástroj podle [faust] instrument (klíč nebo název varianty), preset 1..n
	const char* pInstrument = pConfig->FaustInstrument;
	unsigned nVariant = 0;
	for (unsigned i = 0; i < CFaustCore::GetVariantCount(); ++i)
		if (EqualsNoCase(pInstrument, CFaustCore::GetVariant(i).pKey) || EqualsNoCase(pInstrument, CFaustCore::GetVariant(i).pName))
			nVariant = i;
	m_pCore->SetVariant(nVariant);
	m_pCore->SetPreset(Utility::Clamp(pConfig->FaustPreset, 1, static_cast<int>(CFaustCore::GetVariant(nVariant).nPresets)) - 1);

	LOGNOTE("%u voices, instrument %s, preset %s, init %u ms", nVoices, CFaustCore::GetVariant(nVariant).pName,
	        m_pCore->GetPreset().pName, (CTimer::GetClockTicks() - nStart) / 1000);
	return true;
}

void CFaustSynth::HandleMIDIShortMessage(u32 nMessage)
{
	const u8 nStatus = nMessage & 0xFF;

	if (nStatus == 0xFF)
	{
		AllSoundOff();
		return;
	}
	if (nStatus < 0x80 || nStatus >= 0xF0)
		return;

	const int nChannel = CConfig::Get()->FaustChannel;
	if (nChannel >= 1 && nChannel <= 16 && (nStatus & 0x0F) != nChannel - 1)
		return;

	// Program change = preset aktuálního režimu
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

void CFaustSynth::HandleMIDISysExMessage(const u8* pData, size_t nSize)
{
	// Faust does not use SysEx
	(void)pData;
	(void)nSize;
}

bool CFaustSynth::IsActive()
{
	return m_nSilentFrames < m_nSampleRate;
}

void CFaustSynth::AllSoundOff()
{
	m_Lock.Acquire();
	m_pCore->AllNotesOff();
	m_Lock.Release();

	CSynthBase::AllSoundOff();
}

void CFaustSynth::SetMasterVolume(u8 nVolume)
{
	m_Lock.Acquire();
	m_nVolume = Utility::Clamp(nVolume, static_cast<u8>(0), static_cast<u8>(100)) / 100.0f;
	m_Lock.Release();
}

size_t CFaustSynth::Render(float* pOutBuffer, size_t nFrames)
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

size_t CFaustSynth::Render(s16* pOutBuffer, size_t nFrames)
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

void CFaustSynth::ReportStatus() const
{
	if (!m_pUI)
		return;

	char Preset[24], Text[48];
	GetPresetName(Preset, sizeof(Preset));
	snprintf(Text, sizeof(Text), "Faust %s", Preset);
	m_pUI->ShowSystemMessage(Text);
}

void CFaustSynth::UpdateLCD(CLCD& LCD, unsigned int nTicks)
{
	if (m_bLoadReport)
	{
		LOGNOTE("Render load %u%% (max %u%%) with voices active", m_nReportLoad, m_nReportMaxLoad);
		m_bLoadReport = false;
	}

	const unsigned nColumns = LCD.GetType() == CLCD::TType::Graphical ? 21 : LCD.Width();
	char Text[48], Name[32];

	// Řádek 1 = preset, řádek 2 = nástroj a počet znějících hlasů
	GetPresetName(Name, sizeof(Name));
	snprintf(Text, sizeof(Text), "%-*.*s", static_cast<int>(nColumns - 2), static_cast<int>(nColumns - 2), Name);
	LCD.Print(Text, 0, 0, true, false);

	if (LCD.Height() < 2)
		return;
	GetVariantName(Name, sizeof(Name));
	snprintf(Text, sizeof(Text), "%-*.*s %uv", static_cast<int>(nColumns - 5), static_cast<int>(nColumns - 5), Name,
	         m_pCore->GetActiveVoices());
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

// Varianty = nástroje (Strings, Flute, …)
size_t CFaustSynth::GetVariantCount() const
{
	return m_pCore ? CFaustCore::GetVariantCount() : 0;
}

size_t CFaustSynth::GetVariantIndex() const
{
	return m_pCore ? m_pCore->GetVariantIndex() : 0;
}

void CFaustSynth::GetVariantName(char* pBuffer, size_t nSize) const
{
	if (nSize)
		snprintf(pBuffer, nSize, "%s", m_pCore ? CFaustCore::GetVariant(m_pCore->GetVariantIndex()).pName : "");
}

bool CFaustSynth::SetVariant(size_t nIndex)
{
	if (nIndex >= GetVariantCount())
		return false;
	m_Lock.Acquire();
	m_pCore->SetVariant(static_cast<unsigned>(nIndex));
	m_Lock.Release();
	return true;
}

size_t CFaustSynth::GetPresetCount() const
{
	return m_pCore ? CFaustCore::GetVariant(m_pCore->GetVariantIndex()).nPresets : 0;
}

size_t CFaustSynth::GetPresetIndex() const
{
	return m_pCore ? m_pCore->GetPresetIndex() : 0;
}

void CFaustSynth::GetPresetName(char* pBuffer, size_t nSize) const
{
	if (nSize)
		snprintf(pBuffer, nSize, "%s", m_pCore ? m_pCore->GetPreset().pName : "");
}

bool CFaustSynth::SetPreset(size_t nIndex)
{
	if (nIndex >= GetPresetCount())
		return false;
	m_Lock.Acquire();
	m_pCore->SetPreset(static_cast<unsigned>(nIndex));
	m_Lock.Release();
	return true;
}
