//
// vectorsynth.cpp
//
// ACRSynth: engine Vector (viz vectorsynth.h). Bez souborů a ROM: tabulky vln se
// generují při Initialize(), která selže jen při nedostatku paměti.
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
#include "synth/vector/vectorcore.h"
#include "synth/vectorsynth.h"
#include "utility.h"

LOGMODULE("vector");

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

CVectorSynth::CVectorSynth(unsigned nSampleRate)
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

CVectorSynth::~CVectorSynth()
{
	delete m_pCore;
}

bool CVectorSynth::Initialize()
{
	const CConfig* const pConfig = CConfig::Get();

	m_nGain = pConfig->VectorGain;
	const unsigned nVoices = Utility::Clamp(pConfig->VectorVoices, 1, static_cast<int>(CVectorCore::MaxVoices));
	const unsigned nStart = CTimer::GetClockTicks();
	m_pCore = new (std::nothrow) CVectorCore(m_nSampleRate);
	if (!m_pCore || !m_pCore->Initialize(nVoices))
	{
		m_pInitError = "Out of memory";
		LOGERR("Out of memory");
		return false;
	}
	m_pCore->SetPitchBendRange(Utility::Clamp(pConfig->VectorPitchBendRange, 0, 24));

	// Režim podle [vector] mode: "vs" nebo "wavesequence" (i název varianty)
	const char* pMode = pConfig->VectorMode;
	CVectorCore::TMode Mode = CVectorCore::TMode::VS;
	if (EqualsNoCase(pMode, "wavesequence") || EqualsNoCase(pMode, CVectorCore::GetModeName(CVectorCore::TMode::WaveSequence)))
		Mode = CVectorCore::TMode::WaveSequence;
	m_pCore->SetMode(Mode);
	m_pCore->SetPreset(Utility::Clamp(pConfig->VectorPreset, 1, static_cast<int>(CVectorCore::GetPresetCount(Mode))) - 1);

	LOGNOTE("%u voices, %u waves, mode %s, tables in %u ms", nVoices, CVectorCore::WaveCount, CVectorCore::GetModeName(Mode),
	        (CTimer::GetClockTicks() - nStart) / 1000);
	return true;
}

void CVectorSynth::HandleMIDIShortMessage(u32 nMessage)
{
	const u8 nStatus = nMessage & 0xFF;

	if (nStatus == 0xFF)
	{
		AllSoundOff();
		return;
	}
	if (nStatus < 0x80 || nStatus >= 0xF0)
		return;

	const int nChannel = CConfig::Get()->VectorChannel;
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

void CVectorSynth::HandleMIDISysExMessage(const u8* pData, size_t nSize)
{
	// Vector does not use SysEx
	(void)pData;
	(void)nSize;
}

bool CVectorSynth::IsActive()
{
	return m_nSilentFrames < m_nSampleRate;
}

void CVectorSynth::AllSoundOff()
{
	m_Lock.Acquire();
	m_pCore->AllNotesOff();
	m_Lock.Release();

	CSynthBase::AllSoundOff();
}

void CVectorSynth::SetMasterVolume(u8 nVolume)
{
	m_Lock.Acquire();
	m_nVolume = Utility::Clamp(nVolume, static_cast<u8>(0), static_cast<u8>(100)) / 100.0f;
	m_Lock.Release();
}

size_t CVectorSynth::Render(float* pOutBuffer, size_t nFrames)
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

size_t CVectorSynth::Render(s16* pOutBuffer, size_t nFrames)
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

void CVectorSynth::ReportStatus() const
{
	if (!m_pUI)
		return;

	char Preset[24], Text[48];
	GetPresetName(Preset, sizeof(Preset));
	snprintf(Text, sizeof(Text), "Vector %s", Preset);
	m_pUI->ShowSystemMessage(Text);
}

void CVectorSynth::UpdateLCD(CLCD& LCD, unsigned int nTicks)
{
	if (m_bLoadReport)
	{
		LOGNOTE("Render load %u%% (max %u%%) with voices active", m_nReportLoad, m_nReportMaxLoad);
		m_bLoadReport = false;
	}

	const unsigned nColumns = LCD.GetType() == CLCD::TType::Graphical ? 21 : LCD.Width();
	char Text[48], Name[32];

	// Řádek 1 = preset, řádek 2 = režim a poloha vektoru (X/Y -9..+9)
	GetPresetName(Name, sizeof(Name));
	snprintf(Text, sizeof(Text), "%-*.*s", static_cast<int>(nColumns - 2), static_cast<int>(nColumns - 2), Name);
	LCD.Print(Text, 0, 0, true, false);

	if (LCD.Height() < 2)
		return;
	float nX, nY;
	m_pCore->GetVectorPosition(nX, nY);
	snprintf(Text, sizeof(Text), "%-*.*s X%+d Y%+d", static_cast<int>(nColumns - 10), static_cast<int>(nColumns - 10),
	         m_pCore->GetMode() == CVectorCore::TMode::VS ? "VS" : "WaveSeq", static_cast<int>(lroundf(nX * 9.0f)),
	         static_cast<int>(lroundf(nY * 9.0f)));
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

// Varianty = režimy (Vector VS, Wave sequence)
size_t CVectorSynth::GetVariantCount() const
{
	return m_pCore ? CVectorCore::ModeCount : 0;
}

size_t CVectorSynth::GetVariantIndex() const
{
	return m_pCore ? static_cast<size_t>(m_pCore->GetMode()) : 0;
}

void CVectorSynth::GetVariantName(char* pBuffer, size_t nSize) const
{
	if (nSize)
		snprintf(pBuffer, nSize, "%s", m_pCore ? CVectorCore::GetModeName(m_pCore->GetMode()) : "");
}

bool CVectorSynth::SetVariant(size_t nIndex)
{
	if (nIndex >= GetVariantCount())
		return false;
	m_Lock.Acquire();
	m_pCore->SetMode(static_cast<CVectorCore::TMode>(nIndex));
	m_Lock.Release();
	return true;
}

size_t CVectorSynth::GetPresetCount() const
{
	return m_pCore ? CVectorCore::GetPresetCount(m_pCore->GetMode()) : 0;
}

size_t CVectorSynth::GetPresetIndex() const
{
	return m_pCore ? m_pCore->GetPresetIndex() : 0;
}

void CVectorSynth::GetPresetName(char* pBuffer, size_t nSize) const
{
	if (nSize)
		snprintf(pBuffer, nSize, "%s", m_pCore ? CVectorCore::GetPreset(m_pCore->GetMode(), m_pCore->GetPresetIndex()).pName : "");
}

bool CVectorSynth::SetPreset(size_t nIndex)
{
	if (nIndex >= GetPresetCount())
		return false;
	m_Lock.Acquire();
	m_pCore->SetPreset(static_cast<unsigned>(nIndex));
	m_Lock.Release();
	return true;
}
