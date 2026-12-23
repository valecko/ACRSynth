//
// juno60synth.cpp
//
// mt32-pi - A baremetal MIDI synthesizer for Raspberry Pi
// Copyright (C) 2020-2023 Dale Whinham <daleyo@gmail.com>
//
// ACRSynth: Juno-60 instrument of the Pico engine (PicoFaceJ6, see
// juno60synth.h and docs/README_PICO.md).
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

#include <cmath>
#include <cstdio>
#include <new>

#include "config.h"
#include "lcd/ui.h"
#include "synth/juno60synth.h"
#include "utility.h"

#include "juno/juno.h"

LOGMODULE("juno60");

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

	// PicoFaceJ6 přidává šum výstupu Juno (JUNO_HISS_LEVEL 3e-5), ticho je pod -80 dB
	constexpr float SilenceThreshold = 1.0e-4f;
	constexpr unsigned MaxSampleRate = 96000; // délka linek chorusu (juno_fx.h)

	static_assert(CJuno60Synth::Voices == JUNO_VOICES, "voice count of PicoFaceJ6");
}

CJuno60Synth::CJuno60Synth(unsigned nSampleRate)
	: CSynthBase(nSampleRate),
	  m_pJuno(nullptr),
	  m_nGain(1.0f),
	  m_nVolume(1.0f),
	  m_nExpression(1.0f),
	  m_nSilentFrames(0)
{
}

CJuno60Synth::~CJuno60Synth()
{
	delete m_pJuno;
}

bool CJuno60Synth::Initialize()
{
	if (m_nSampleRate > MaxSampleRate)
	{
		LOGERR("Sample rate %d Hz not supported (max. %d Hz)", m_nSampleRate, MaxSampleRate);
		m_pInitError = "Sample rate > 96 kHz";
		return false;
	}

	m_nGain = CConfig::Get()->PicoJuno60Gain;

	// Konstruktor Juno nastaví 44,1 kHz a patch 0, pak skutečný kmitočet
	m_pJuno = new (std::nothrow) Juno();
	if (!m_pJuno)
	{
		m_pInitError = "Out of memory";
		return false;
	}
	m_pJuno->setSampleRate(static_cast<float>(m_nSampleRate));

	char Name[32];
	GetPresetName(Name, sizeof(Name));
	LOGNOTE("Juno-60 initialized at %d Hz, %u voices, %u B: %s", m_nSampleRate, Voices,
	        static_cast<unsigned>(sizeof(Juno)), Name);
	return true;
}

void CJuno60Synth::GetVariantName(char* pBuffer, size_t nSize) const
{
	if (nSize)
		snprintf(pBuffer, nSize, "Juno-60");
}

size_t CJuno60Synth::GetPresetCount() const
{
	return JUNO_NPROGRAMS;
}

size_t CJuno60Synth::GetPresetIndex() const
{
	return m_pJuno ? static_cast<size_t>(m_pJuno->getProgram()) : 0;
}

// „11 Strings 1“: banka 1-7 a číslo 1-8 jako paměti Juno-60
void CJuno60Synth::GetPresetName(char* pBuffer, size_t nSize) const
{
	if (!nSize)
		return;
	const size_t nIndex = GetPresetIndex();
	snprintf(pBuffer, nSize, "%u%u %s", static_cast<unsigned>(nIndex / 8 + 1), static_cast<unsigned>(nIndex % 8 + 1),
	         junoPrograms[nIndex].name);
}

bool CJuno60Synth::SetPreset(size_t nIndex)
{
	if (!m_pJuno || nIndex >= JUNO_NPROGRAMS)
		return false;

	m_Lock.Acquire();
	m_pJuno->setProgram(static_cast<int32_t>(nIndex));
	m_Lock.Release();
	return true;
}

unsigned CJuno60Synth::GetActiveVoices() const
{
	return m_pJuno ? static_cast<unsigned>(m_pJuno->activeVoices()) : 0;
}

// Omni; CC jdou do tabulky panelu PicoFaceJ6 (juno_params.cpp), CC 11 je
// expression obalu (Juno-60 ho nemá)
void CJuno60Synth::HandleMIDIShortMessage(u32 nMessage)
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

	const u8 nData1 = (nMessage >> 8) & 0x7F;
	const u8 nData2 = (nMessage >> 16) & 0x7F;

	m_Lock.Acquire();
	switch (nStatus & 0xF0)
	{
		case 0x80:
			m_pJuno->noteOff(nData1);
			break;

		case 0x90:
			m_pJuno->noteOn(nData1, nData2); // velocity 0 = note off
			break;

		case 0xB0:
			if (nData1 == 11)
				m_nExpression = nData2 / 127.0f;
			else
			{
				if (nData1 == 121)
					m_nExpression = 1.0f;
				m_pJuno->processMidiController(nData1, nData2);
			}
			break;

		case 0xC0:
			if (nData1 < JUNO_NPROGRAMS)
				m_pJuno->setProgram(nData1);
			break;

		case 0xE0:
			m_pJuno->setPitchBend(nData1 | (nData2 << 7));
			break;

		default:
			break;
	}
	m_Lock.Release();

	CSynthBase::HandleMIDIShortMessage(nMessage);
}

void CJuno60Synth::HandleMIDISysExMessage(const u8* pData, size_t nSize)
{
	// Juno-60 SysEx nemá
}

bool CJuno60Synth::IsActive()
{
	m_Lock.Acquire();
	const bool bActive = m_pJuno->activeVoices() > 0 || m_nSilentFrames < m_nSampleRate / 2;
	m_Lock.Release();

	return bActive;
}

void CJuno60Synth::AllSoundOff()
{
	m_Lock.Acquire();
	m_pJuno->resetVoices();
	m_Lock.Release();

	CSynthBase::AllSoundOff();
}

void CJuno60Synth::SetMasterVolume(u8 nVolume)
{
	m_Lock.Acquire();
	m_nVolume = Utility::Clamp(nVolume, static_cast<u8>(0), static_cast<u8>(100)) / 100.0f;
	m_Lock.Release();
}

size_t CJuno60Synth::Render(float* pOutBuffer, size_t nFrames)
{
	constexpr size_t ChunkFrames = 128;
	float Left[ChunkFrames], Right[ChunkFrames];

	m_Lock.Acquire();

	const float nGain = m_nGain * m_nVolume * m_nExpression;
	float nPeak = 0.0f;
	for (size_t nDone = 0; nDone < nFrames;)
	{
		const size_t nCount = Utility::Min(nFrames - nDone, ChunkFrames);
		m_pJuno->processFloat(Left, Right, static_cast<int>(nCount));
		for (size_t i = 0; i < nCount; ++i)
		{
			const float nL = Left[i] * nGain, nR = Right[i] * nGain;
			nPeak = Utility::Max(nPeak, Utility::Max(std::fabs(nL), std::fabs(nR)));
			pOutBuffer[(nDone + i) * 2] = SoftLimit(nL);
			pOutBuffer[(nDone + i) * 2 + 1] = SoftLimit(nR);
		}
		nDone += nCount;
	}

	if (nPeak > SilenceThreshold)
		m_nSilentFrames = 0;
	else if (m_nSilentFrames < m_nSampleRate)
		m_nSilentFrames += nFrames;

	m_Lock.Release();
	return nFrames;
}

size_t CJuno60Synth::Render(s16* pOutBuffer, size_t nFrames)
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

void CJuno60Synth::ReportStatus() const
{
	if (!m_pUI)
		return;

	char Name[32], Text[32];
	GetPresetName(Name, sizeof(Name));
	snprintf(Text, sizeof(Text), "Juno-60 %.16s", Name);
	m_pUI->ShowSystemMessage(Text);
}

void CJuno60Synth::UpdateLCD(CLCD& LCD, unsigned int nTicks)
{
	const unsigned nColumns = LCD.GetType() == CLCD::TType::Graphical ? 21 : LCD.Width();
	char Text[64], Name[48];

	// Řádek 1 = patch, řádek 2 = nástroj a hlasy
	GetPresetName(Name, sizeof(Name));
	snprintf(Text, sizeof(Text), "%-*.*s", static_cast<int>(nColumns - 2), static_cast<int>(nColumns - 2), Name);
	LCD.Print(Text, 0, 0, true, false);

	if (LCD.Height() < 2)
		return;
	snprintf(Text, sizeof(Text), "%-15.15s %u/%u", "Juno-60", GetActiveVoices(), Voices);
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
