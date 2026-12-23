//
// refaceycsynth.cpp
//
// mt32-pi - A baremetal MIDI synthesizer for Raspberry Pi
// Copyright (C) 2020-2023 Dale Whinham <daleyo@gmail.com>
//
// ACRSynth: reface YC instrument of the Pico engine (PicoFaceYC, see
// refaceycsynth.h and docs/README_PICO.md).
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
#include "synth/refaceycsynth.h"
#include "utility.h"

#include "yc_engine/yc_engine.h"

LOGMODULE("refaceyc");

// Stav enginu PicoFaceYC (header-only, stav je ve strukturách volajícího)
struct CRefaceYCSynth::TEngine
{
	static constexpr size_t BlockFrames = 64;

	yc_engine_state_t State;
	yc_rotary_state_t Rotary;
	yc_vibrato_state_t Vibrato;
	yc_percussion_state_t Percussion;
	yc_reverb_state_t Reverb;

	float BlockL[BlockFrames];
	float BlockR[BlockFrames];
	size_t nBlockPos = BlockFrames;
};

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
	constexpr unsigned MaxSampleRate = 96000;

	// Plné registrace jsou hlasité (akord C-E-G-C: medián špiček 0,89, řada v
	// limiteru); ×0,5 na úroveň ostatních nástrojů Pico (tests/pico/pico_refaceyc_test.cpp)
	constexpr float OutputGain = 0.5f;

	const char WaveNames[YC_NUM_WAVE_TYPES] = {'H', 'V', 'F', 'A', 'Y'};

	// Registrace ACRSynth: stopy 16', 5 1/3', 8', 4', 2 2/3', 2', 1 3/5', 1 1/3', 1'
	// (0-6 jako páčky reface YC); vlna H (tonewheel), V (Vox), F (Farfisa),
	// A (Ace Tone), Y (Yamaha); perkuse zap., 2./3. harmonická, délka 0-4;
	// vibrato/chorus 0 = vibrato, 1 = chorus, hloubka 0-4; rotary 0 vyp., 1 stop,
	// 2 pomalu, 3 rychle; zkreslení a dozvuk 0-127
	struct TYCPreset
	{
		const char* pName;
		u8 nWave;
		u8 Footage[YC_NUM_FOOTAGES];
		u8 nPercOn, nPercType, nPercLength;
		u8 nVibSelect, nVibDepth;
		u8 nRotary;
		u8 nDistortion, nReverb;
	};

	const TYCPreset Presets[] = {
		{"H Jazz 888", 0, {6, 6, 6, 0, 0, 0, 0, 0, 0}, 1, 1, 1, 1, 3, 2, 0, 20},
		{"H Full Organ", 0, {6, 6, 6, 6, 6, 6, 6, 6, 6}, 0, 0, 2, 1, 3, 3, 25, 30},
		{"H Gospel", 0, {6, 6, 6, 0, 0, 0, 0, 0, 6}, 0, 0, 2, 1, 3, 3, 10, 35},
		{"H Ballad", 0, {0, 0, 6, 3, 0, 0, 0, 0, 0}, 0, 0, 2, 1, 2, 2, 0, 40},
		{"H Rock Drive", 0, {6, 6, 6, 5, 0, 0, 0, 0, 0}, 0, 0, 2, 1, 0, 3, 80, 20},
		{"H Perc 2nd", 0, {6, 0, 6, 0, 0, 0, 0, 0, 0}, 1, 0, 2, 1, 0, 2, 0, 20},
		{"H Mellow Flute", 0, {0, 0, 5, 0, 0, 3, 0, 0, 0}, 0, 0, 2, 0, 2, 0, 0, 30},
		{"V Combo", 1, {0, 0, 6, 6, 6, 0, 0, 0, 0}, 0, 0, 2, 0, 2, 0, 0, 20},
		{"V Bright Combo", 1, {0, 0, 6, 6, 6, 6, 0, 0, 6}, 0, 0, 2, 0, 0, 0, 0, 15},
		{"F Lead", 2, {0, 0, 6, 6, 6, 6, 0, 0, 0}, 0, 0, 2, 0, 3, 0, 0, 30},
		{"F Full", 2, {6, 0, 6, 6, 6, 6, 6, 6, 6}, 0, 0, 2, 0, 1, 0, 0, 20},
		{"A Transistor", 3, {6, 0, 6, 6, 0, 6, 0, 0, 6}, 0, 0, 2, 1, 2, 0, 0, 20},
		{"Y Combo", 4, {6, 0, 6, 6, 6, 6, 0, 0, 0}, 0, 0, 2, 1, 0, 2, 0, 25},
		{"Y Spacey", 4, {0, 0, 6, 0, 6, 0, 6, 0, 6}, 0, 0, 2, 1, 4, 2, 0, 70},
	};
	constexpr size_t PresetCount = sizeof(Presets) / sizeof(Presets[0]);

	// Rozsahy CC podle Data List reface YC (stejné jako midi_reface.cpp PicoFaceYC)
	u8 Quantize2(u8 nValue) { return nValue < 64 ? 0 : 1; }
	u8 Quantize5(u8 nValue) { return nValue <= 25 ? 0 : nValue <= 51 ? 1 : nValue <= 76 ? 2 : nValue <= 102 ? 3 : 4; }
	u8 Quantize7(u8 nValue)
	{
		return nValue <= 18 ? 0 : nValue <= 36 ? 1 : nValue <= 54 ? 2 : nValue <= 73 ? 3 : nValue <= 91 ? 4 : nValue <= 109 ? 5 : 6;
	}
	u8 QuantizeRotary(u8 nValue) { return nValue <= 32 ? 0 : nValue <= 64 ? 1 : nValue <= 95 ? 2 : 3; }
}

CRefaceYCSynth::CRefaceYCSynth(unsigned nSampleRate)
	: CSynthBase(nSampleRate),
	  m_pEngine(nullptr),
	  m_nPreset(0),
	  m_nGain(1.0f),
	  m_nVolume(1.0f),
	  m_nSilentFrames(0),
	  m_nStep(1.0f),
	  m_nPhase(0.0f),
	  m_HistoryL{},
	  m_HistoryR{}
{
}

CRefaceYCSynth::~CRefaceYCSynth()
{
	delete m_pEngine;
}

unsigned CRefaceYCSynth::GetVoices()
{
	return YC_MAX_VOICES;
}

bool CRefaceYCSynth::Initialize()
{
	if (m_nSampleRate > MaxSampleRate)
	{
		LOGERR("Sample rate %d Hz not supported (max. %d Hz)", m_nSampleRate, MaxSampleRate);
		m_pInitError = "Sample rate > 96 kHz";
		return false;
	}

	m_nGain = CConfig::Get()->PicoRefaceYCGain;

	m_pEngine = new (std::nothrow) TEngine();
	if (!m_pEngine)
	{
		m_pInitError = "Out of memory";
		return false;
	}

	// Engine počítá pevně na 44,1 kHz (délky linek a koeficienty v počtu vzorků)
	m_nStep = static_cast<float>(EngineSampleRate) / static_cast<float>(m_nSampleRate);
	yc_engine_init(m_pEngine->State);
	ApplyPreset(0);

	LOGNOTE("reface YC initialized at %d Hz (engine %u Hz), %u voices, %u B: %s", m_nSampleRate, EngineSampleRate,
	        GetVoices(), static_cast<unsigned>(sizeof(TEngine)), Presets[0].pName);
	return true;
}

// Volá se pod zámkem nebo před prvním Render
void CRefaceYCSynth::ApplyPreset(size_t nIndex)
{
	const TYCPreset& P = Presets[nIndex];
	yc_engine_state_t& State = m_pEngine->State;
	m_nPreset = nIndex;

	yc_engine_set_param(State, YC_PARAM_WAVE, P.nWave);
	for (u8 i = 0; i < YC_NUM_FOOTAGES; ++i)
		yc_engine_set_param(State, YC_PARAM_FOOTAGE_16 + i, P.Footage[i]);
	yc_engine_set_param(State, YC_PARAM_PERC_ON, P.nPercOn);
	yc_engine_set_param(State, YC_PARAM_PERC_TYPE, P.nPercType);
	yc_engine_set_param(State, YC_PARAM_PERC_LENGTH, P.nPercLength);
	yc_engine_set_param(State, YC_PARAM_VIBCHO_SELECT, P.nVibSelect);
	yc_engine_set_param(State, YC_PARAM_VIBCHO_DEPTH, P.nVibDepth);
	yc_engine_set_param(State, YC_PARAM_DISTORTION, P.nDistortion);
	yc_engine_set_param(State, YC_PARAM_REVERB, P.nReverb);
	State.rotary_speed = P.nRotary;
}

void CRefaceYCSynth::GetVariantName(char* pBuffer, size_t nSize) const
{
	if (nSize)
		snprintf(pBuffer, nSize, "reface YC");
}

size_t CRefaceYCSynth::GetPresetCount() const
{
	return PresetCount;
}

void CRefaceYCSynth::GetPresetName(char* pBuffer, size_t nSize) const
{
	if (nSize)
		snprintf(pBuffer, nSize, "%s", Presets[m_nPreset].pName);
}

bool CRefaceYCSynth::SetPreset(size_t nIndex)
{
	if (!m_pEngine || nIndex >= PresetCount)
		return false;

	m_Lock.Acquire();
	ApplyPreset(nIndex);
	m_Lock.Release();
	return true;
}

unsigned CRefaceYCSynth::GetActiveVoices() const
{
	return m_pEngine ? m_pEngine->State.active_count : 0;
}

unsigned CRefaceYCSynth::GetWave() const
{
	return m_pEngine ? m_pEngine->State.wave : 0;
}

unsigned CRefaceYCSynth::GetFootage(unsigned nIndex) const
{
	return m_pEngine && nIndex < YC_NUM_FOOTAGES ? m_pEngine->State.footage[nIndex] : 0;
}

unsigned CRefaceYCSynth::GetRotarySpeed() const
{
	return m_pEngine ? m_pEngine->State.rotary_speed : 0;
}

// Omni; CC podle Data List reface YC (jako midi_reface.cpp PicoFaceYC, panelové
// CC vždy povolené – bez přepínače MIDI Control)
void CRefaceYCSynth::HandleMIDIShortMessage(u32 nMessage)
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
	yc_engine_state_t& State = m_pEngine->State;

	m_Lock.Acquire();
	switch (nStatus & 0xF0)
	{
		case 0x80:
			yc_engine_note_off(State, nData1);
			break;

		case 0x90:
			if (nData2)
				yc_engine_note_on(State, m_pEngine->Percussion, nData1, nData2);
			else
				yc_engine_note_off(State, nData1);
			break;

		case 0xB0:
			switch (nData1)
			{
				case 1: // modulační kolo = rotary pomalu / rychle (jako reface YC)
					State.rotary_speed = nData2 >= 64 ? 3 : 2;
					break;
				case 7:
					yc_engine_set_midi_volume(State, nData2);
					break;
				case 11:
					yc_engine_set_expression(State, nData2);
					break;
				case 64:
					State.sustain_held = nData2 >= 64;
					if (!State.sustain_held)
						yc_engine_release_sustained(State);
					break;
				case 120:
				case 123:
				case 126:
				case 127:
					yc_engine_all_notes_off(State);
					break;
				case 121: // bend na střed, expression naplno, sustain vyp.; rotary zůstává
					yc_engine_set_pitch_bend(State, 8192);
					yc_engine_set_expression(State, 127);
					State.sustain_held = false;
					yc_engine_release_sustained(State);
					break;
				case 18:
					yc_engine_set_param(State, YC_PARAM_DISTORTION, nData2);
					break;
				case 19:
					State.rotary_speed = QuantizeRotary(nData2);
					break;
				case 77:
					yc_engine_set_param(State, YC_PARAM_VIBCHO_DEPTH, Quantize5(nData2));
					break;
				case 79:
					yc_engine_set_param(State, YC_PARAM_VIBCHO_SELECT, Quantize2(nData2));
					break;
				case 80:
					yc_engine_set_param(State, YC_PARAM_WAVE, Quantize5(nData2));
					break;
				case 91:
					yc_engine_set_param(State, YC_PARAM_REVERB, nData2);
					break;
				case 111:
					yc_engine_set_param(State, YC_PARAM_PERC_ON, Quantize2(nData2));
					break;
				case 112:
					yc_engine_set_param(State, YC_PARAM_PERC_TYPE, Quantize2(nData2));
					break;
				case 113:
					yc_engine_set_param(State, YC_PARAM_PERC_LENGTH, Quantize5(nData2));
					break;
				default:
					if (nData1 >= 102 && nData1 <= 110) // stopy 16' ... 1'
						yc_engine_set_param(State, YC_PARAM_FOOTAGE_16 + (nData1 - 102), Quantize7(nData2));
					break;
			}
			break;

		case 0xC0: // reface YC program change nemá; zde registrace ACRSynth
			if (nData1 < PresetCount)
				ApplyPreset(nData1);
			break;

		case 0xE0:
			yc_engine_set_pitch_bend(State, nData1 | (nData2 << 7));
			break;

		default:
			break;
	}
	m_Lock.Release();

	CSynthBase::HandleMIDIShortMessage(nMessage);
}

void CRefaceYCSynth::HandleMIDISysExMessage(const u8* pData, size_t nSize)
{
	// SysEx reface YC (blok TG 30 00 00) zatím ne, viz TODO_PICO.md
}

bool CRefaceYCSynth::IsActive()
{
	m_Lock.Acquire();
	const bool bActive = m_pEngine->State.active_count > 0 || m_pEngine->Percussion.active ||
	                     m_nSilentFrames < m_nSampleRate / 2;
	m_Lock.Release();

	return bActive;
}

void CRefaceYCSynth::AllSoundOff()
{
	m_Lock.Acquire();
	m_pEngine->State.sustain_held = false;
	yc_engine_all_notes_off(m_pEngine->State);
	m_pEngine->Percussion.active = false;
	m_Lock.Release();

	CSynthBase::AllSoundOff();
}

void CRefaceYCSynth::SetMasterVolume(u8 nVolume)
{
	m_Lock.Acquire();
	m_nVolume = Utility::Clamp(nVolume, static_cast<u8>(0), static_cast<u8>(100)) / 100.0f;
	m_Lock.Release();
}

// Další snímek enginu (44,1 kHz) do historie převzorkování
void CRefaceYCSynth::PullEngineFrame()
{
	TEngine& E = *m_pEngine;
	if (E.nBlockPos >= TEngine::BlockFrames)
	{
		yc_engine_render_block(E.State, E.Rotary, E.Vibrato, E.Percussion, E.Reverb, E.BlockL, E.BlockR,
		                       TEngine::BlockFrames);
		E.nBlockPos = 0;
	}

	for (unsigned i = 0; i < 3; ++i)
	{
		m_HistoryL[i] = m_HistoryL[i + 1];
		m_HistoryR[i] = m_HistoryR[i + 1];
	}
	m_HistoryL[3] = E.BlockL[E.nBlockPos];
	m_HistoryR[3] = E.BlockR[E.nBlockPos];
	++E.nBlockPos;
}

size_t CRefaceYCSynth::Render(float* pOutBuffer, size_t nFrames)
{
	// Hermite (4 body): výstup leží mezi History[1] a History[2] ve fázi m_nPhase
	auto Hermite = [](const float* x, float t) {
		const float c1 = 0.5f * (x[2] - x[0]);
		const float c2 = x[0] - 2.5f * x[1] + 2.0f * x[2] - 0.5f * x[3];
		const float c3 = 0.5f * (x[3] - x[0]) + 1.5f * (x[1] - x[2]);
		return ((c3 * t + c2) * t + c1) * t + x[1];
	};

	m_Lock.Acquire();

	const float nGain = OutputGain * m_nGain * m_nVolume;
	float nPeak = 0.0f;
	for (size_t i = 0; i < nFrames; ++i)
	{
		while (m_nPhase >= 1.0f)
		{
			PullEngineFrame();
			m_nPhase -= 1.0f;
		}

		const float nL = Hermite(m_HistoryL, m_nPhase) * nGain;
		const float nR = Hermite(m_HistoryR, m_nPhase) * nGain;
		m_nPhase += m_nStep;

		nPeak = Utility::Max(nPeak, Utility::Max(std::fabs(nL), std::fabs(nR)));
		pOutBuffer[i * 2] = SoftLimit(nL);
		pOutBuffer[i * 2 + 1] = SoftLimit(nR);
	}

	if (nPeak > SilenceThreshold)
		m_nSilentFrames = 0;
	else if (m_nSilentFrames < m_nSampleRate)
		m_nSilentFrames += nFrames;

	m_Lock.Release();
	return nFrames;
}

size_t CRefaceYCSynth::Render(s16* pOutBuffer, size_t nFrames)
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

void CRefaceYCSynth::ReportStatus() const
{
	if (!m_pUI)
		return;

	char Name[32], Text[32];
	GetPresetName(Name, sizeof(Name));
	snprintf(Text, sizeof(Text), "reface YC %.16s", Name);
	m_pUI->ShowSystemMessage(Text);
}

void CRefaceYCSynth::UpdateLCD(CLCD& LCD, unsigned int nTicks)
{
	const unsigned nColumns = LCD.GetType() == CLCD::TType::Graphical ? 21 : LCD.Width();
	char Text[64], Name[48];

	// Řádek 1 = registrace, řádek 2 = vlna, rotary a hlasy
	GetPresetName(Name, sizeof(Name));
	snprintf(Text, sizeof(Text), "%-*.*s", static_cast<int>(nColumns - 2), static_cast<int>(nColumns - 2), Name);
	LCD.Print(Text, 0, 0, true, false);

	if (LCD.Height() < 2)
		return;
	static const char* const RotaryNames[] = {"off", "stop", "slow", "fast"};
	const yc_engine_state_t& State = m_pEngine->State;
	snprintf(Text, sizeof(Text), "YC %c rot %-4s %2u/%u", WaveNames[State.wave < YC_NUM_WAVE_TYPES ? State.wave : 0],
	         RotaryNames[State.rotary_speed & 3], GetActiveVoices(), GetVoices());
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
