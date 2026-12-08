//
// hammondsynth.cpp
//
// mt32-pi - A baremetal MIDI synthesizer for Raspberry Pi
// Copyright (C) 2020-2023 Dale Whinham <daleyo@gmail.com>
//
// Tonewheel organ engine based on setBfree (https://github.com/pantherb/setBfree),
// which is derived from Beatrix by Fredrik Kilander.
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
#include <cstdlib>
#include <cstring>

#include "config.h"
#include "lcd/ui.h"
#include "synth/hammondsynth.h"
#include "utility.h"

extern "C"
{
#include "global_inst.h"
#include "cfgParser.h"
#include "main.h"
#include "midi.h"
#include "overdrive.h"
#include "pgmParser.h"
#include "program.h"
#include "reverb.h"
#include "state.h"
#include "tonegen.h"
#include "vibrato.h"
#include "whirl.h"
}

LOGMODULE("hammondsynth");

static_assert(BUFFER_SIZE_SAMPLES == 128, "CHammondSynth::BlockFrames must match setBfree's BUFFER_SIZE_SAMPLES");

// Symbols normally provided by setBfree's main.c (JACK application) or lv2.c
extern "C"
{
	double SampleRateD = 48000.0;

	int mainConfig(ConfigContext* cfg) { return 0; }
	const ConfigDoc* mainDoc() { return nullptr; }
}

namespace
{
	// Soft knee limiter: linear up to the knee, then smoothly approaches +/-1.0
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

	// Below this level the output is treated as silence (for power saving)
	constexpr float SilenceThreshold = 1.0f / 32768.0f;

	// Number of silent blocks (~1s at 48kHz) before we report being inactive,
	// so that reverb and Leslie tails are not cut off
	constexpr unsigned int SilentBlocksBeforeInactive = 375;

	bool FileExists(const char* pPath)
	{
		FILINFO FileInfo;
		return f_stat(pPath, &FileInfo) == FR_OK;
	}

	// Engine state mirrored for the LCD (written from setBfree's control callback)
	struct TDisplayState
	{
		int UpperDrawbarIDs[9];
		int RotaryPresetID;
		int PercussionEnableID;
		int VibratoKnobID;
		int VibratoUpperID;

		volatile u8 UpperDrawbars[9]; // 0-8
		volatile u8 RotaryPreset;     // WHIRL_SLOW/STOP/FAST
		volatile bool Percussion;
		volatile u8 VibratoKnob; // 0-5: V1 C1 V2 C2 V3 C3
		volatile bool VibratoUpper;
	};

	TDisplayState DisplayState;

	const char* const UpperDrawbarNames[9] = {
		"upper.drawbar16",
		"upper.drawbar513",
		"upper.drawbar8",
		"upper.drawbar4",
		"upper.drawbar223",
		"upper.drawbar2",
		"upper.drawbar135",
		"upper.drawbar113",
		"upper.drawbar1",
	};

	void ControlCallback(int nFunctionID, const char* pName, unsigned char nValue, midiCCmap* pMap, void* pArg)
	{
		TDisplayState& State = *static_cast<TDisplayState*>(pArg);

		for (u8 i = 0; i < 9; ++i)
		{
			if (nFunctionID == State.UpperDrawbarIDs[i])
			{
				// Drawbar CCs are inverted: 0 = fully out (8), 127 = fully in (0)
				State.UpperDrawbars[i] = static_cast<u8>(((127 - nValue) * 8 + 63) / 127);
				return;
			}
		}

		if (nFunctionID == State.RotaryPresetID)
			State.RotaryPreset = nValue / 43;
		else if (nFunctionID == State.PercussionEnableID)
			State.Percussion = nValue >= 64;
		else if (nFunctionID == State.VibratoKnobID)
			State.VibratoKnob = Utility::Min(nValue / 23, 5);
		else if (nFunctionID == State.VibratoUpperID)
			State.VibratoUpper = nValue >= 64;
	}
}

CHammondSynth::CHammondSynth(unsigned nSampleRate)
	: CSynthBase(nSampleRate),
	  m_pInstance(nullptr),
	  m_BufferA{0},
	  m_BufferB{0},
	  m_BufferC{0},
	  m_DrumBuffer{{0}},
	  m_OutBuffer{{0}},
	  m_nBlockOffset(BlockFrames),
	  m_nGain(0.5f),
	  m_nVolume(1.0f),
	  m_nSilentBlocks(SilentBlocksBeforeInactive),
	  m_nProgram(0),
	  m_nUpperChannel(0),
	  m_nProgramCount(128)
{
}

CHammondSynth::~CHammondSynth()
{
	if (!m_pInstance)
		return;

	freeReverb(m_pInstance->reverb);
	freeWhirl(m_pInstance->whirl);
	freeToneGenerator(m_pInstance->synth);
	freeMidiCfg(m_pInstance->midicfg);
	freePreamp(m_pInstance->preamp);
	freeProgs(m_pInstance->progs);
	freeRunningConfig(m_pInstance->state);
	free(m_pInstance);
}

bool CHammondSynth::Initialize()
{
	const CConfig* const pConfig = CConfig::Get();
	char Value[16];

	SampleRateD = static_cast<double>(m_nSampleRate);
	m_nGain = pConfig->HammondGain;

	// Allocate engine (equivalent to allocSynth() in setBfree's lv2.c)
	m_pInstance = static_cast<b_instance*>(calloc(1, sizeof(b_instance)));
	if (!m_pInstance)
		return false;

	m_pInstance->state = allocRunningConfig();
	m_pInstance->progs = allocProgs();
	m_pInstance->reverb = allocReverb();
	m_pInstance->whirl = allocWhirl();
	m_pInstance->midicfg = allocMidiCfg(m_pInstance->state);
	m_pInstance->synth = allocTonegen();
	m_pInstance->preamp = allocPreamp();

	if (!m_pInstance->state || !m_pInstance->progs || !m_pInstance->reverb || !m_pInstance->whirl ||
	    !m_pInstance->midicfg || !m_pInstance->synth || !m_pInstance->preamp)
	{
		LOGERR("Out of memory");
		return false;
	}

	initControllerTable(m_pInstance->midicfg);
	midiPrimeControllerMapping(m_pInstance->midicfg);

	// MIDI channels from mt32-pi.cfg (setBfree uses 1-based channel numbers)
	snprintf(Value, sizeof(Value), "%d", pConfig->HammondUpperChannel);
	evaluateConfigKeyValue(m_pInstance, "midi.upper.channel", Value);
	snprintf(Value, sizeof(Value), "%d", pConfig->HammondLowerChannel);
	evaluateConfigKeyValue(m_pInstance, "midi.lower.channel", Value);
	snprintf(Value, sizeof(Value), "%d", pConfig->HammondPedalChannel);
	evaluateConfigKeyValue(m_pInstance, "midi.pedals.channel", Value);
	m_nUpperChannel = static_cast<u8>(Utility::Clamp(static_cast<int>(pConfig->HammondUpperChannel), 1, 16) - 1);

	// Optional setBfree configuration and programme files on the SD card
	const char* pConfigFile = pConfig->HammondConfigFile;
	if (pConfigFile && *pConfigFile)
	{
		if (FileExists(pConfigFile))
		{
			LOGNOTE("Loading config file '%s'", pConfigFile);
			if (parseConfigurationFile(m_pInstance, pConfigFile))
				LOGWARN("Errors in config file '%s'", pConfigFile);
		}
		else
			LOGNOTE("Config file '%s' not found, using defaults", pConfigFile);
	}

	const char* pProgramFile = pConfig->HammondProgramFile;
	if (pProgramFile && *pProgramFile)
	{
		if (FileExists(pProgramFile))
		{
			LOGNOTE("Loading programme file '%s'", pProgramFile);
			if (loadProgrammeFile(m_pInstance->progs, const_cast<char*>(pProgramFile)))
				LOGWARN("Errors in programme file '%s'", pProgramFile);
		}
		else
			LOGNOTE("Programme file '%s' not found", pProgramFile);
	}

	// Track engine state for the LCD
	for (u8 i = 0; i < 9; ++i)
	{
		DisplayState.UpperDrawbarIDs[i] = getCCFunctionId(UpperDrawbarNames[i]);
		DisplayState.UpperDrawbars[i] = 0;
	}
	DisplayState.RotaryPresetID = getCCFunctionId("rotary.speed-preset");
	DisplayState.PercussionEnableID = getCCFunctionId("percussion.enable");
	DisplayState.VibratoKnobID = getCCFunctionId("vibrato.knob");
	DisplayState.VibratoUpperID = getCCFunctionId("vibrato.upper");
	DisplayState.RotaryPreset = WHIRL_SLOW;
	DisplayState.Percussion = false;
	DisplayState.VibratoKnob = 0;
	DisplayState.VibratoUpper = false;
	setControlFunctionCallback(m_pInstance->midicfg, ControlCallback, &DisplayState);

	// Initialize engine (equivalent to initSynth() in setBfree's lv2.c)
	initToneGenerator(m_pInstance->synth, m_pInstance->midicfg);
	initVibrato(m_pInstance->synth, m_pInstance->midicfg);
	initPreamp(m_pInstance->preamp, m_pInstance->midicfg);
	initReverb(m_pInstance->reverb, m_pInstance->midicfg, SampleRateD);
	initWhirl(m_pInstance->whirl, m_pInstance->midicfg, SampleRateD);
	initRunningConfig(m_pInstance->state, m_pInstance->midicfg);
	initMidiTables(m_pInstance->midicfg);

	unsigned int DefaultDrawbars[9] = {8, 8, 6, 0, 0, 0, 0, 0, 0};
	setDrawBars(m_pInstance, 0, DefaultDrawbars);

	// Keyboard split on the upper manual's channel: [pedals | lower | upper]
	// setBfree flags: 1 = pedal split point, 2 = lower split point
	const int nSplitPedals = pConfig->HammondSplitPedals;
	const int nSplitLower = pConfig->HammondSplitLower;
	if (nSplitPedals > 0 || nSplitLower > 0)
	{
		setKeyboardSplitMulti(m_pInstance->midicfg, 1 | 2, nSplitPedals, nSplitLower, 0, 0, 0);
		LOGNOTE("Keyboard split: pedals < %d, lower < %d, upper from %d", nSplitPedals, nSplitLower, Utility::Max(nSplitPedals, nSplitLower));
	}

	// Presety pro tlačítka hatu: program change p vybírá programme[p + offset]
	// (installProgram() v program.c), počet končí posledním použitým programem
	const int nOffset = m_pInstance->progs->MIDIControllerPgmOffset;
	m_nProgramCount = 0;
	for (int nProgram = 0; nProgram < 128; ++nProgram)
	{
		const int nSlot = nProgram + nOffset;
		if (nSlot > 0 && nSlot < MAXPROGS && (m_pInstance->progs->programmes[nSlot].flags[0] & FL_INUSE))
			m_nProgramCount = nProgram + 1;
	}
	if (m_nProgramCount == 0)
		m_nProgramCount = 128;

	LOGNOTE("setBfree initialized at %d Hz, %d programs", m_nSampleRate, static_cast<int>(m_nProgramCount));
	return true;
}

void CHammondSynth::SendMIDI(u8 nStatus, u8 nData1, u8 nData2)
{
	uint8_t Message[3] = {nStatus, nData1, nData2};
	const size_t nSize = (nStatus & 0xF0) == 0xC0 ? 2 : 3;
	parse_raw_midi_data(m_pInstance, Message, nSize);
}

void CHammondSynth::HandleMIDIShortMessage(u32 nMessage)
{
	const u8 nStatus = nMessage & 0xFF;
	const u8 nData1 = (nMessage >> 8) & 0x7F;
	const u8 nData2 = (nMessage >> 16) & 0x7F;

	// System reset
	if (nStatus == 0xFF)
	{
		AllSoundOff();
		return;
	}

	// setBfree only handles channel voice messages (note on/off, CC, program change)
	switch (nStatus & 0xF0)
	{
		case 0x80:
		case 0x90:
		case 0xB0:
		case 0xC0:
			m_Lock.Acquire();
			SendMIDI(nStatus, nData1, nData2);
			m_Lock.Release();

			if ((nStatus & 0xF0) == 0xC0)
			{
				m_nProgram = nData1;
				ReportStatus();
			}
			break;

		default:
			break;
	}

	CSynthBase::HandleMIDIShortMessage(nMessage);
}

void CHammondSynth::HandleMIDISysExMessage(const u8* pData, size_t nSize)
{
	// setBfree does not use SysEx
}

bool CHammondSynth::IsActive()
{
	m_Lock.Acquire();
	const bool bActive = m_pInstance->synth->keyDownCount > 0 || m_nSilentBlocks < SilentBlocksBeforeInactive;
	m_Lock.Release();

	return bActive;
}

void CHammondSynth::AllSoundOff()
{
	m_Lock.Acquire();
	midi_panic(m_pInstance);
	m_Lock.Release();

	CSynthBase::AllSoundOff();
}

void CHammondSynth::SetMasterVolume(u8 nVolume)
{
	m_Lock.Acquire();
	m_nVolume = Utility::Clamp(nVolume, static_cast<u8>(0), static_cast<u8>(100)) / 100.0f;
	m_Lock.Release();
}

void CHammondSynth::RenderBlock()
{
	b_instance* const pInst = m_pInstance;

	oscGenerateFragment(pInst->synth, m_BufferA, BlockFrames);
	preamp(pInst->preamp, m_BufferA, m_BufferB, BlockFrames);
	reverb(pInst->reverb, m_BufferB, m_BufferC, BlockFrames);
	whirlProc3(pInst->whirl, m_BufferC, m_OutBuffer[0], m_OutBuffer[1], m_DrumBuffer[0], m_DrumBuffer[1], BlockFrames);

	const float nGain = m_nGain * m_nVolume;
	float nPeak = 0.0f;
	for (size_t i = 0; i < BlockFrames; ++i)
	{
		const float nLeft = m_OutBuffer[0][i] * nGain;
		const float nRight = m_OutBuffer[1][i] * nGain;
		nPeak = Utility::Max(nPeak, Utility::Max(std::fabs(nLeft), std::fabs(nRight)));
		m_OutBuffer[0][i] = SoftLimit(nLeft);
		m_OutBuffer[1][i] = SoftLimit(nRight);
	}

	if (nPeak > SilenceThreshold)
		m_nSilentBlocks = 0;
	else if (m_nSilentBlocks < SilentBlocksBeforeInactive)
		++m_nSilentBlocks;
}

size_t CHammondSynth::Render(float* pOutBuffer, size_t nFrames)
{
	m_Lock.Acquire();

	size_t nWritten = 0;
	while (nWritten < nFrames)
	{
		if (m_nBlockOffset >= BlockFrames)
		{
			RenderBlock();
			m_nBlockOffset = 0;
		}

		const size_t nCount = Utility::Min(nFrames - nWritten, BlockFrames - m_nBlockOffset);
		for (size_t i = 0; i < nCount; ++i)
		{
			pOutBuffer[(nWritten + i) * 2] = m_OutBuffer[0][m_nBlockOffset + i];
			pOutBuffer[(nWritten + i) * 2 + 1] = m_OutBuffer[1][m_nBlockOffset + i];
		}

		nWritten += nCount;
		m_nBlockOffset += nCount;
	}

	m_Lock.Release();
	return nFrames;
}

size_t CHammondSynth::Render(s16* pOutBuffer, size_t nFrames)
{
	float FloatBuffer[BlockFrames * 2];

	size_t nWritten = 0;
	while (nWritten < nFrames)
	{
		const size_t nCount = Utility::Min(nFrames - nWritten, BlockFrames);
		Render(FloatBuffer, nCount);
		for (size_t i = 0; i < nCount * 2; ++i)
			pOutBuffer[nWritten * 2 + i] = static_cast<s16>(FloatBuffer[i] * 32767.0f);
		nWritten += nCount;
	}

	return nFrames;
}

void CHammondSynth::ReportStatus() const
{
	if (!m_pUI)
		return;

	char Text[24];
	snprintf(Text, sizeof(Text), "Hammond P%03d", m_nProgram + 1);
	m_pUI->ShowSystemMessage(Text);
}

void CHammondSynth::UpdateLCD(CLCD& LCD, unsigned int nTicks)
{
	static const char* const RotaryNames[] = {"SLO", "STP", "FST"};
	static const char* const VibratoNames[] = {"V1", "C1", "V2", "C2", "V3", "C3"};

	const u8 nRotary = DisplayState.RotaryPreset;
	const char* pRotary = nRotary < 3 ? RotaryNames[nRotary] : "???";

	char VibratoText[8];
	snprintf(VibratoText, sizeof(VibratoText), "%c%s", DisplayState.Percussion ? 'P' : ' ',
	         DisplayState.VibratoUpper ? VibratoNames[DisplayState.VibratoKnob % 6] : "--");

	if (LCD.GetType() == CLCD::TType::Graphical)
	{
		// Nine drawbar columns (upper manual), 8px wide, 4px per drawbar step
		const u8 nHeight = LCD.Height();
		const u8 nStep = nHeight / 8;
		for (u8 i = 0; i < 9; ++i)
		{
			const u8 nX = 1 + i * 11;
			const u8 nLevel = DisplayState.UpperDrawbars[i];
			const u8 nBarHeight = Utility::Max(static_cast<u8>(nLevel * nStep), static_cast<u8>(1));
			LCD.DrawFilledRect(nX, nHeight - nBarHeight, nX + 7, nHeight - 1);
		}

		// Status text in the right-hand columns (6px font, 16px rows)
		LCD.Print(pRotary, 16, 0, false, false);
		LCD.Print(VibratoText, 16, 1, false, false);
	}
	else
	{
		// Character LCD: drawbar registration as digits, e.g. "886000000 SLO P C3"
		char Text[24];
		for (u8 i = 0; i < 9; ++i)
			Text[i] = '0' + DisplayState.UpperDrawbars[i];
		snprintf(Text + 9, sizeof(Text) - 9, " %s %s", pRotary, VibratoText);
		LCD.Print(Text, 0, LCD.Height() - 1, true, false);
	}
}

size_t CHammondSynth::GetPresetCount() const
{
	// Program přijatý z MIDI může ležet i za posledním použitým programem
	const size_t nProgram = m_nProgram;
	return Utility::Max(m_nProgramCount, nProgram + 1);
}

size_t CHammondSynth::GetPresetIndex() const
{
	return m_nProgram;
}

void CHammondSynth::GetPresetName(char* pBuffer, size_t nSize) const
{
	if (!nSize)
		return;

	// Názvy programů z tabulky setBfree se po startu nemění, čtou se bez zámku
	const char* pName = nullptr;
	if (m_pInstance && m_pInstance->progs)
	{
		const int nSlot = m_nProgram + m_pInstance->progs->MIDIControllerPgmOffset;
		if (nSlot > 0 && nSlot < MAXPROGS)
		{
			const Programme& Program = m_pInstance->progs->programmes[nSlot];
			if ((Program.flags[0] & FL_INUSE) && Program.name[0])
				pName = Program.name;
		}
	}

	if (!pName)
	{
		snprintf(pBuffer, nSize, "(empty)");
		return;
	}

	// Jen tisknutelné ASCII, bez mezer na konci
	size_t nLength = 0;
	for (; nLength < NAMESZ && pName[nLength] && nLength < nSize - 1; ++nLength)
	{
		const char ch = pName[nLength];
		pBuffer[nLength] = (ch >= 0x20 && ch < 0x7F) ? ch : ' ';
	}
	while (nLength && pBuffer[nLength - 1] == ' ')
		--nLength;
	pBuffer[nLength] = '\0';
}

bool CHammondSynth::SetPreset(size_t nIndex)
{
	if (!m_pInstance || nIndex > 127 || nIndex >= GetPresetCount())
		return false;

	// Stejně jako program change z MIDI na kanálu horního manuálu, jen bez hlášení na LCD
	m_Lock.Acquire();
	SendMIDI(0xC0 | m_nUpperChannel, static_cast<u8>(nIndex), 0);
	m_Lock.Release();

	m_nProgram = static_cast<u8>(nIndex);
	return true;
}
