//
// bristolsynth.cpp
//
// ACRSynth: engine Bristol (viz bristolsynth.h). Bez souborů a ROM: engine,
// GUI emulací a paměti jsou v kernelu; Initialize() selže jen při nedostatku
// paměti (~2,5 MB).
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
#include "synth/bristol/bristolcore.h"
#include "synth/bristolsynth.h"
#include "utility.h"

LOGMODULE("bristol");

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

	// Názvy variant v [bristol] variant (pořadí = varianty CBristolCore)
	const char* const VariantKeys[CBristolCore::VariantCount] = {"minimoog", "voyager", "prophet5", "obx", "juno60", "odyssey"};

	bool EqualsNoCase(const char* a, const char* b)
	{
		for (; *a && *b; ++a, ++b)
			if ((*a | 0x20) != (*b | 0x20))
				return false;
		return *a == *b;
	}
}

CBristolSynth::CBristolSynth(unsigned nSampleRate)
	: CSynthBase(nSampleRate),
	  m_pCore(nullptr),
	  m_nGain(1.0f),
	  m_nVolume(1.0f),
	  m_nSilentFrames(0),
	  m_nActiveVoices(0),
	  m_nLoadMicros(0),
	  m_nLoadFrames(0),
	  m_nMaxLoadPercent(0),
	  m_bLoadReport(false),
	  m_nReportLoad(0),
	  m_nReportMaxLoad(0)
{
}

CBristolSynth::~CBristolSynth()
{
	delete m_pCore;
}

bool CBristolSynth::Initialize()
{
	const CConfig* const pConfig = CConfig::Get();

	m_nGain = pConfig->BristolGain;
	const unsigned nVoices = Utility::Clamp(pConfig->BristolVoices, 1, static_cast<int>(CBristolCore::MaxVoices));
	const unsigned nStart = CTimer::GetClockTicks();
	m_pCore = new (std::nothrow) CBristolCore(m_nSampleRate);
	if (!m_pCore || !m_pCore->Initialize(nVoices))
	{
		m_pInitError = "Out of memory";
		LOGERR("Out of memory");
		return false;
	}
	m_pCore->SetPitchBendRange(Utility::Clamp(pConfig->BristolPitchBendRange, 0, 24));
	m_pCore->SetDetune(Utility::Clamp(pConfig->BristolDetune, 0, 1000));

	// Varianta podle [bristol] variant: klíč (minimoog, prophet5…) nebo název
	unsigned nVariant = 0;
	for (unsigned i = 0; i < CBristolCore::VariantCount; ++i)
		if (EqualsNoCase(pConfig->BristolVariant, VariantKeys[i]) ||
		    EqualsNoCase(pConfig->BristolVariant, CBristolCore::GetVariantName(i)))
			nVariant = i;
	m_pCore->SetVariant(nVariant);
	// Preset: 0 = výchozí preset varianty, jinak pořadí v seznamu (od 1)
	if (pConfig->BristolPreset >= 1)
		m_pCore->SetPreset(Utility::Clamp(pConfig->BristolPreset, 1, static_cast<int>(m_pCore->GetPresetCount())) - 1);

	LOGNOTE("%u poly voices, variant %s, %lu KB in %u ms", nVoices, CBristolCore::GetVariantName(nVariant),
	        m_pCore->GetAllocatedBytes() / 1024, (CTimer::GetClockTicks() - nStart) / 1000);
	return true;
}

void CBristolSynth::HandleMIDIShortMessage(u32 nMessage)
{
	const u8 nStatus = nMessage & 0xFF;

	if (nStatus == 0xFF)
	{
		AllSoundOff();
		return;
	}
	if (nStatus < 0x80 || nStatus >= 0xF0)
		return;

	const int nChannel = CConfig::Get()->BristolChannel;
	if (nChannel >= 1 && nChannel <= 16 && (nStatus & 0x0F) != nChannel - 1)
		return;

	// Program change = preset aktuální varianty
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

void CBristolSynth::HandleMIDISysExMessage(const u8* pData, size_t nSize)
{
	// Bristol does not use SysEx
	(void)pData;
	(void)nSize;
}

bool CBristolSynth::IsActive()
{
	return m_nSilentFrames < m_nSampleRate;
}

void CBristolSynth::AllSoundOff()
{
	m_Lock.Acquire();
	m_pCore->AllNotesOff();
	m_Lock.Release();

	CSynthBase::AllSoundOff();
}

void CBristolSynth::SetMasterVolume(u8 nVolume)
{
	m_Lock.Acquire();
	m_nVolume = Utility::Clamp(nVolume, static_cast<u8>(0), static_cast<u8>(100)) / 100.0f;
	m_Lock.Release();
}

size_t CBristolSynth::Render(float* pOutBuffer, size_t nFrames)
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

	// Znějící hlasy pro displej (UI vlákno nesmí procházet seznamy hlasů enginu)
	m_nActiveVoices = m_pCore->GetActiveVoices();

	// Zátěž: jen bloky s aktivními hlasy
	if (m_nActiveVoices)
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

size_t CBristolSynth::Render(s16* pOutBuffer, size_t nFrames)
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

void CBristolSynth::ReportStatus() const
{
	if (!m_pUI)
		return;

	char Preset[24], Text[48];
	GetPresetName(Preset, sizeof(Preset));
	snprintf(Text, sizeof(Text), "Bristol %s", Preset);
	m_pUI->ShowSystemMessage(Text);
}

void CBristolSynth::UpdateLCD(CLCD& LCD, unsigned int nTicks)
{
	if (m_bLoadReport)
	{
		LOGNOTE("Render load %u%% (max %u%%) with voices active", m_nReportLoad, m_nReportMaxLoad);
		m_bLoadReport = false;
	}

	const unsigned nColumns = LCD.GetType() == CLCD::TType::Graphical ? 21 : LCD.Width();
	char Text[48], Name[32];

	// Řádek 1 = preset, řádek 2 = nástroj a znějící hlasy / polyfonie
	GetPresetName(Name, sizeof(Name));
	snprintf(Text, sizeof(Text), "%-*.*s", static_cast<int>(nColumns - 2), static_cast<int>(nColumns - 2), Name);
	LCD.Print(Text, 0, 0, true, false);

	if (LCD.Height() < 2)
		return;
	const unsigned nVariant = m_pCore->GetVariant();
	snprintf(Text, sizeof(Text), "%-*.*s %2u/%-2u", static_cast<int>(nColumns - 8), static_cast<int>(nColumns - 8),
	         CBristolCore::GetVariantName(nVariant), Utility::Min(static_cast<unsigned>(m_nActiveVoices), 99u),
	         m_pCore->GetVoices(nVariant));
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

// Varianty = emulované nástroje
size_t CBristolSynth::GetVariantCount() const
{
	return m_pCore ? CBristolCore::VariantCount : 0;
}

size_t CBristolSynth::GetVariantIndex() const
{
	return m_pCore ? m_pCore->GetVariant() : 0;
}

void CBristolSynth::GetVariantName(char* pBuffer, size_t nSize) const
{
	if (nSize)
		snprintf(pBuffer, nSize, "%s", m_pCore ? CBristolCore::GetVariantName(m_pCore->GetVariant()) : "");
}

bool CBristolSynth::SetVariant(size_t nIndex)
{
	if (nIndex >= GetVariantCount())
		return false;
	m_Lock.Acquire();
	const bool bResult = m_pCore->SetVariant(static_cast<unsigned>(nIndex));
	m_Lock.Release();
	return bResult;
}

size_t CBristolSynth::GetPresetCount() const
{
	return m_pCore ? m_pCore->GetPresetCount() : 0;
}

size_t CBristolSynth::GetPresetIndex() const
{
	return m_pCore ? m_pCore->GetPresetIndex() : 0;
}

void CBristolSynth::GetPresetName(char* pBuffer, size_t nSize) const
{
	if (!nSize)
		return;
	if (m_pCore)
		m_pCore->GetPresetName(pBuffer, nSize);
	else
		pBuffer[0] = '\0';
}

bool CBristolSynth::SetPreset(size_t nIndex)
{
	if (nIndex >= GetPresetCount())
		return false;
	m_Lock.Acquire();
	const bool bResult = m_pCore->SetPreset(static_cast<unsigned>(nIndex));
	m_Lock.Release();
	return bResult;
}
