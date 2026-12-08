//
// amysynth.cpp
//
// mt32-pi - A baremetal MIDI synthesizer for Raspberry Pi
// Copyright (C) 2020-2023 Dale Whinham <daleyo@gmail.com>
//
// ACRSynth: multitimbral engine based on AMY by Brian Whitman and Dan Ellis
// (https://github.com/shorepine/amy).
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

#include "config.h"
#include "lcd/ui.h"
#include "synth/amy/amycore.h"
#include "synth/amysynth.h"
#include "utility.h"

LOGMODULE("amy");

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

	// Názvy vestavěných patchů AMY (src/patches.h, komentáře u patchů 0-255) bez
	// předpony "Juno " / "DX7 " a bez poznámek v závorkách
	const char* const JunoPatchNames[128] = {
		"A11 Brass Set 1", "A12 Brass Swell", "A13 Trumpet", "A14 Flutes",
		"A15 Moving Strings", "A16 Brass & Strings", "A17 Choir", "A18 Piano I",
		"A21 Organ I", "A22 Organ II", "A23 Combo Organ", "A24 Calliope",
		"A25 Donald Pluck", "A26 Celeste", "A27 Elect. Piano I", "A28 Elect. Piano II",
		"A31 Clock Chimes", "A32 Steel Drums", "A33 Xylophone", "A34 Brass III",
		"A35 Fanfare", "A36 String III", "A37 Pizzicato", "A38 High Strings",
		"A41 Bass clarinet", "A42 English Horn", "A43 Brass Ensemble", "A44 Guitar",
		"A45 Koto", "A46 Dark Pluck", "A47 Funky I", "A48 Synth Bass I",
		"A51 Lead I", "A52 Lead II", "A53 Lead III", "A54 Funky II",
		"A55 Synth Bass II", "A56 Funky III", "A57 Thud Wah", "A58 Going Up",
		"A61 Piano II", "A62 Clav", "A63 Frontier Organ", "A64 Snare Drum",
		"A65 Tom Toms", "A66 Timpani", "A67 Shaker", "A68 Synth Pad",
		"A71 Sweep I", "A72 Pluck Sweep", "A73 Repeater", "A74 Sweep II",
		"A75 Pluck Bell", "A76 Dark Synth Piano", "A77 Sustainer", "A78 Wah Release",
		"A81 Gong", "A82 Resonance Funk", "A83 Drum Booms", "A84 Dust Storm",
		"A85 Rocket Men", "A86 Hand Claps", "A87 FX Sweep", "A88 Caverns",
		"B11 Strings", "B12 Violin", "B13 Chorus Vibes", "B14 Organ 1",
		"B15 Harpsichord 1", "B16 Recorder", "B17 Perc. Pluck", "B18 Noise Sweep",
		"B21 Space Chimes", "B22 Nylon Guitar", "B23 Orchestral Pad", "B24 Bright Pluck",
		"B25 Organ Bell", "B26 Accordion", "B27 FX Rise 1", "B28 FX Rise 2",
		"B31 Brass", "B32 Helicopter", "B33 Lute", "B34 Chorus Funk",
		"B35 Tomita", "B36 FX Sweep 1", "B37 Sharp Reed", "B38 Bass Pluck",
		"B41 Resonant Rise", "B42 Harpsichord 2", "B43 Dark Ensemble", "B44 Contact Wah",
		"B45 Noise Sweep 2", "B46 Glassy Wah", "B47 Phase Ensemble", "B48 Chorused Bell",
		"B51 Clav", "B52 Organ 2", "B53 Bassoon", "B54 Auto Release Noise Sweep",
		"B55 Brass Ensemble", "B56 Ethereal", "B57 Chorus Bell 2", "B58 Blizzard",
		"B61 E. Piano with Tremolo", "B62 Clarinet", "B63 Thunder", "B64 Reedy Organ",
		"B65 Flute / Horn", "B66 Toy Rhodes", "B67 Surf's Up", "B68 OW Bass",
		"B71 Piccolo", "B72 Melodic Taps", "B73 Meow Brass", "B74 Violin",
		"B75 High Bells", "B76 Rolling Wah", "B77 Ping Bell", "B78 Brassy Organ",
		"B81 Low Dark Strings", "B82 Piccolo Trumpet", "B83 Cello", "B84 High Strings",
		"B85 Rocket Men", "B86 Forbidden Planet", "B87 Froggy", "B88 Owgan",
	};

	const char* const DX7PatchNames[128] = {
		"BRASS 1", "BRASS 2", "BRASS 3", "STRINGS 1",
		"STRINGS 2", "STRINGS 3", "ORCHESTRA", "PIANO 1",
		"PIANO 2", "PIANO 3", "E.PIANO 1", "GUITAR 1",
		"GUITAR 2", "SYN-LEAD 1", "BASS 1", "BASS 2",
		"E.ORGAN 1", "PIPES 1", "HARPSICH 1", "CLAV 1",
		"VIBE 1", "MARIMBA", "KOTO", "FLUTE 1",
		"ORCH-CHIME", "TUB BELLS", "STEEL DRUM", "TIMPANI",
		"REFS WHISL", "VOICE 1", "TRAIN", "TAKE OFF",
		"PIANO 4", "PIANO 5", "E.PIANO 2", "E.PIANO 3",
		"E.PIANO 4", "PIANO 5THS", "CELESTE", "TOY PIANO",
		"HARPSICH 2", "HARPSICH 3", "CLAV 2", "CLAV 3",
		"E.ORGAN 2", "E.ORGAN 3", "E.ORGAN 4", "E.ORGAN 5",
		"PIPES 2", "PIPES 3", "PIPES 4", "CALIOPE",
		"ACCORDION", "SITAR", "GUITAR 3", "GUITAR 4",
		"GUITAR 5", "GUITAR 6", "LUTE", "BANJO",
		"HARP 1", "HARP 2", "BASS 3", "BASS 4",
		"PICCOLO", "FLUTE 2", "OBOE", "CLARINET",
		"SAX BC", "BASSOON", "STRINGS 4", "STRINGS 5",
		"STRINGS 6", "STRINGS 7", "STRINGS 8", "BRASS 4",
		"BRASS 5", "BRASS 6 BC", "BRASS 7", "BRASS 8",
		"RECORDER", "HARMONICA1", "HRMNCA2 BC", "VOICE 2",
		"VOICE 3", "GLOKENSPL", "VIBE 2", "XYLOPHONE",
		"CHIMES", "GONG 1", "GONG 2", "BELLS",
		"COW BELL", "BLOCK", "FLEXATONE", "LOG DRUM",
		"SYN-LEAD 2", "SYN-LEAD 3", "SYN-LEAD 4", "SYN-LEAD 5",
		"SYN-CLAV 1", "SYN-CLAV 2", "SYN-CLAV 3", "SYN-PIANO",
		"SYNBRASS 1", "SYNBRASS 2", "SYNORGAN 1", "SYNORGAN 2",
		"SYN-VOX", "SYN-ORCH", "SYN-BASS 1", "SYN-BASS 2",
		"HARP-FLUTE", "BELL-FLUTE", "E.P-BRS BC", "T.BL-EXPA",
		"CHIME-STRG", "B.DRM-SNAR", "SHIMMER", "EVOLUTION",
		"WATER GDN", "WASP STING", "LASER GUN", "DESCENT",
		"OCTAVE WAR", "GRAND PRIX", "ST.HELENS", "EXPLOSION",
	};
}

CAmySynth::CAmySynth(unsigned nSampleRate)
	: CSynthBase(nSampleRate),
	  m_pCore(nullptr),
	  m_nGain(1.0f),
	  m_nVolume(1.0f),
	  m_nSilentFrames(0),
	  m_nChannel1Bank(0),
	  m_nChannel1BankSelect(-1)
{
}

CAmySynth::~CAmySynth()
{
	delete m_pCore;
}

bool CAmySynth::Initialize()
{
	const CConfig* const pConfig = CConfig::Get();

	m_nGain = pConfig->AmyGain;

	m_pCore = new CAmyCore(m_nSampleRate);
	if (!m_pCore)
		return false;

	const unsigned nJunoVoices = Utility::Clamp(pConfig->AmyJunoVoices, 1, 16);
	const unsigned nDX7Voices = Utility::Clamp(pConfig->AmyDX7Voices, 1, 16);
	if (!m_pCore->Initialize(nJunoVoices, nDX7Voices))
	{
		LOGERR("AMY start failed");
		return false;
	}

	LOGNOTE("AMY initialized: Juno-6 %d voices (ch 1), DX7 %d voices (ch 2), drums (ch 10)", nJunoVoices, nDX7Voices);
	return true;
}

void CAmySynth::HandleMIDIShortMessage(u32 nMessage)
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

	m_Lock.Acquire();
	m_pCore->ShortMessage(nMessage);
	m_Lock.Release();

	TrackChannel1Message(nMessage);

	if ((nStatus & 0xF0) == 0xC0)
		ReportStatus();

	CSynthBase::HandleMIDIShortMessage(nMessage);
}

void CAmySynth::HandleMIDISysExMessage(const u8* pData, size_t nSize)
{
	// AMY understands its own wire protocol over SysEx
	m_Lock.Acquire();
	m_pCore->SysEx(pData, nSize);
	m_Lock.Release();
}

bool CAmySynth::IsActive()
{
	// AMY keeps no simple "voices busy" count; activity follows the output level
	return m_nSilentFrames < m_nSampleRate;
}

void CAmySynth::AllSoundOff()
{
	m_Lock.Acquire();
	m_pCore->AllNotesOff();
	m_Lock.Release();

	CSynthBase::AllSoundOff();
}

void CAmySynth::SetMasterVolume(u8 nVolume)
{
	m_Lock.Acquire();
	m_nVolume = Utility::Clamp(nVolume, static_cast<u8>(0), static_cast<u8>(100)) / 100.0f;
	m_Lock.Release();
}

size_t CAmySynth::Render(float* pOutBuffer, size_t nFrames)
{
	m_Lock.Acquire();

	m_pCore->Render(pOutBuffer, nFrames);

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

	m_Lock.Release();
	return nFrames;
}

size_t CAmySynth::Render(s16* pOutBuffer, size_t nFrames)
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

void CAmySynth::ReportStatus() const
{
	if (!m_pUI)
		return;

	char Text[24];
	snprintf(Text, sizeof(Text), "AMY Juno %d DX7 %d", m_pCore->GetProgram(0) + 1, m_pCore->GetProgram(1) + 1);
	m_pUI->ShowSystemMessage(Text);
}

void CAmySynth::UpdateLCD(CLCD& LCD, unsigned int nTicks)
{
	// 16 MIDI channel level bars, as in SoundFont mode (channel 10 is percussion)
	const u8 nBarHeight = LCD.Height();
	float ChannelLevels[16], PeakLevels[16];
	m_MIDIMonitor.GetChannelLevels(nTicks, ChannelLevels, PeakLevels, 1 << 9);
	CUserInterface::DrawChannelLevels(LCD, nBarHeight, ChannelLevels, PeakLevels, 16, true);
}

void CAmySynth::TrackChannel1Message(u32 nMessage)
{
	const u8 nStatus = nMessage & 0xFF;
	const u8 nData1 = (nMessage >> 8) & 0x7F;
	const u8 nData2 = (nMessage >> 16) & 0x7F;

	// Stejně jako amy_received_control_change() / amy_received_program_change():
	// CC 0 nastaví banku, program change ji použije; bez CC 0 zůstává banka patche
	if (nStatus == 0xB0 && nData1 == 0)
		m_nChannel1BankSelect = nData2;
	else if (nStatus == 0xC0 && m_nChannel1BankSelect >= 0)
		m_nChannel1Bank = static_cast<u8>(m_nChannel1BankSelect);
}

size_t CAmySynth::GetVariantCount() const
{
	// Banka syntezátoru na kanálu 1: Juno-6 nebo DX7
	return m_pCore ? 2 : 0;
}

size_t CAmySynth::GetVariantIndex() const
{
	return m_nChannel1Bank == 1 ? 1 : 0;
}

void CAmySynth::GetVariantName(char* pBuffer, size_t nSize) const
{
	if (!nSize)
		return;

	const u8 nBank = m_nChannel1Bank;
	if (nBank == 0)
		snprintf(pBuffer, nSize, "Juno-6");
	else if (nBank == 1)
		snprintf(pBuffer, nSize, "DX7");
	else
		snprintf(pBuffer, nSize, "Bank %u", static_cast<unsigned>(nBank));
}

bool CAmySynth::SetVariant(size_t nIndex)
{
	if (!m_pCore || nIndex >= 2)
		return false;

	if (nIndex == m_nChannel1Bank)
		return true;

	// CC 0 (banka) + program change se stejným číslem programu, jako by přišly z MIDI
	const u32 nBankSelect = 0xB0 | (static_cast<u32>(nIndex) << 16);
	const u32 nProgramChange = 0xC0 | (static_cast<u32>(m_pCore->GetProgram(0)) << 8);

	m_Lock.Acquire();
	m_pCore->ShortMessage(nBankSelect);
	m_pCore->ShortMessage(nProgramChange);
	m_Lock.Release();

	TrackChannel1Message(nBankSelect);
	TrackChannel1Message(nProgramChange);
	return true;
}

size_t CAmySynth::GetPresetCount() const
{
	// Program change 0-127 na kanálu 1 v aktuální bance
	return m_pCore ? 128 : 0;
}

size_t CAmySynth::GetPresetIndex() const
{
	return m_pCore ? (m_pCore->GetProgram(0) & 0x7F) : 0;
}

void CAmySynth::GetPresetName(char* pBuffer, size_t nSize) const
{
	if (!nSize)
		return;

	const unsigned nProgram = GetPresetIndex();
	const u8 nBank = m_nChannel1Bank;
	if (nBank == 0)
		snprintf(pBuffer, nSize, "%s", JunoPatchNames[nProgram]);
	else if (nBank == 1)
		snprintf(pBuffer, nSize, "%s", DX7PatchNames[nProgram]);
	else
		snprintf(pBuffer, nSize, "Patch %u", nBank * 128u + nProgram);
}

bool CAmySynth::SetPreset(size_t nIndex)
{
	if (!m_pCore || nIndex >= 128)
		return false;

	// Program change na kanálu 1 jako z MIDI, jen bez hlášení na LCD
	const u32 nProgramChange = 0xC0 | (static_cast<u32>(nIndex) << 8);

	m_Lock.Acquire();
	m_pCore->ShortMessage(nProgramChange);
	m_Lock.Release();

	TrackChannel1Message(nProgramChange);
	return true;
}
