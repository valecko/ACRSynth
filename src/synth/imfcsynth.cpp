//
// imfcsynth.cpp
//
// mt32-pi - A baremetal MIDI synthesizer for Raspberry Pi
// Copyright (C) 2020-2023 Dale Whinham <daleyo@gmail.com>
//
// ACRSynth: IBM Music Feature Card (Yamaha FB-01 core, the FM module of the
// Sierra games): firmware port from DOSBox Staging (GPL-2.0-or-later) and a
// YM2164 emulated by ymfm (BSD-3-Clause). No ROM needed.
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
#include "synth/imfc/imfccore.h"
#include "synth/imfcsynth.h"
#include "utility.h"

LOGMODULE("imfc");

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

	// Varianta -> banka firmwaru: nejdřív ROM (rom1-rom5), pak RAM (user 1-2,
	// po zapnutí kopie rom1, plní je SysEx)
	constexpr unsigned VariantBanks[CImfcFirmware::Banks] = {2, 3, 4, 5, 6, 0, 1};

	// Nástroj, na který působí výběr hlasu tlačítky (první nástroj konfigurace)
	constexpr unsigned PanelInstrument = 0;

	unsigned BankToVariant(unsigned nBank)
	{
		for (unsigned i = 0; i < CImfcFirmware::Banks; ++i)
			if (VariantBanks[i] == nBank)
				return i;
		return 0;
	}
}

CImfcSynth::CImfcSynth(unsigned nSampleRate)
	: CSynthBase(nSampleRate),
	  m_pCore(nullptr),
	  m_nGain(1.0f),
	  m_nVolume(1.0f),
	  m_nSilentFrames(0)
{
}

CImfcSynth::~CImfcSynth()
{
	delete m_pCore;
}

bool CImfcSynth::Initialize()
{
	const CConfig* const pConfig = CConfig::Get();

	m_nGain = pConfig->IMFCGain;

	m_pCore = new CImfcCore(m_nSampleRate);
	if (!m_pCore)
		return false;

	CImfcFirmware& Firmware = m_pCore->GetFirmware();

	// mt32-pi.cfg counts configurations from 1 (1-16 user, 17 single, 18 mono 8,
	// 19 dual, 20 split); the card powers up with 17
	const unsigned nConfiguration = Utility::Clamp(pConfig->IMFCConfiguration, 1, static_cast<int>(CImfcFirmware::Configurations)) - 1;
	if (nConfiguration != Firmware.GetConfiguration())
		Firmware.SetConfiguration(nConfiguration);

	// bank / program 0 = voice of the configuration
	if (pConfig->IMFCBank >= 1 || pConfig->IMFCProgram >= 1)
	{
		const unsigned nBank = pConfig->IMFCBank >= 1
		                           ? VariantBanks[Utility::Clamp(pConfig->IMFCBank, 1, static_cast<int>(CImfcFirmware::Banks)) - 1]
		                           : Firmware.GetInstrumentBank(PanelInstrument);
		const unsigned nVoice = pConfig->IMFCProgram >= 1
		                            ? Utility::Clamp(pConfig->IMFCProgram, 1, static_cast<int>(CImfcFirmware::VoicesPerBank)) - 1
		                            : Firmware.GetInstrumentVoice(PanelInstrument);
		Firmware.SetInstrumentVoice(PanelInstrument, nBank, nVoice);
	}

	char ConfigName[16], BankName[16], VoiceName[16];
	Firmware.GetConfigurationName(Firmware.GetConfiguration(), ConfigName, sizeof(ConfigName));
	Firmware.GetBankName(Firmware.GetInstrumentBank(PanelInstrument), BankName, sizeof(BankName));
	Firmware.GetVoiceName(Firmware.GetInstrumentBank(PanelInstrument), Firmware.GetInstrumentVoice(PanelInstrument), VoiceName,
	                      sizeof(VoiceName));
	LOGNOTE("IMFC initialized at %d Hz: configuration %d (%s), %s voice %d (%s)", m_nSampleRate, Firmware.GetConfiguration() + 1,
	        ConfigName, BankName, Firmware.GetInstrumentVoice(PanelInstrument) + 1, VoiceName);
	return true;
}

// Výběr hlasu nástroje 1 (stejný zámek jako MIDI)
void CImfcSynth::SelectVoice(unsigned nBank, unsigned nVoice)
{
	m_Lock.Acquire();
	m_pCore->GetFirmware().SetInstrumentVoice(PanelInstrument, nBank, nVoice);
	m_Lock.Release();
}

// Varianta / preset: jen čtení stavu firmwaru (bez zámku), aktuální i po
// program change z MIDI
size_t CImfcSynth::GetVariantCount() const
{
	return CImfcFirmware::Banks;
}

size_t CImfcSynth::GetVariantIndex() const
{
	return m_pCore ? BankToVariant(m_pCore->GetFirmware().GetInstrumentBank(PanelInstrument)) : 0;
}

void CImfcSynth::GetVariantName(char* pBuffer, size_t nSize) const
{
	if (!m_pCore)
	{
		if (nSize)
			pBuffer[0] = '\0';
		return;
	}
	m_pCore->GetFirmware().GetBankName(VariantBanks[GetVariantIndex()], pBuffer, nSize);
}

bool CImfcSynth::SetVariant(size_t nIndex)
{
	if (!m_pCore || nIndex >= GetVariantCount())
		return false;

	// Číslo hlasu zůstává, mění se banka (jako u DX7)
	SelectVoice(VariantBanks[nIndex], m_pCore->GetFirmware().GetInstrumentVoice(PanelInstrument));
	return true;
}

size_t CImfcSynth::GetPresetCount() const
{
	return CImfcFirmware::VoicesPerBank;
}

size_t CImfcSynth::GetPresetIndex() const
{
	return m_pCore ? m_pCore->GetFirmware().GetInstrumentVoice(PanelInstrument) : 0;
}

void CImfcSynth::GetPresetName(char* pBuffer, size_t nSize) const
{
	if (!m_pCore)
	{
		if (nSize)
			pBuffer[0] = '\0';
		return;
	}
	const CImfcFirmware& Firmware = m_pCore->GetFirmware();
	Firmware.GetVoiceName(Firmware.GetInstrumentBank(PanelInstrument), Firmware.GetInstrumentVoice(PanelInstrument), pBuffer, nSize);
}

bool CImfcSynth::SetPreset(size_t nIndex)
{
	if (!m_pCore || nIndex >= GetPresetCount())
		return false;

	SelectVoice(m_pCore->GetFirmware().GetInstrumentBank(PanelInstrument), static_cast<unsigned>(nIndex));
	return true;
}

void CImfcSynth::HandleMIDIShortMessage(u32 nMessage)
{
	const u8 nStatus = nMessage & 0xFF;

	// System reset
	if (nStatus == 0xFF)
	{
		AllSoundOff();
		return;
	}

	if (nStatus < 0x80)
		return;

	// Every channel goes to the card: the active configuration decides which
	// instruments listen on which MIDI channel
	m_Lock.Acquire();
	m_pCore->ShortMessage(nMessage);
	m_Lock.Release();

	if ((nStatus & 0xF0) == 0xC0)
		ReportStatus();

	CSynthBase::HandleMIDIShortMessage(nMessage);
}

void CImfcSynth::HandleMIDISysExMessage(const u8* pData, size_t nSize)
{
	// IMFC / FB-01 SysEx (Yamaha, 0x43): voices, configurations, parameters
	m_Lock.Acquire();
	m_pCore->SysEx(pData, nSize);
	m_Lock.Release();
}

bool CImfcSynth::IsActive()
{
	m_Lock.Acquire();
	const bool bActive = m_pCore->GetActiveVoices() > 0 || m_nSilentFrames < m_nSampleRate / 2;
	m_Lock.Release();

	return bActive;
}

void CImfcSynth::AllSoundOff()
{
	m_Lock.Acquire();
	m_pCore->AllSoundOff();
	m_Lock.Release();

	CSynthBase::AllSoundOff();
}

void CImfcSynth::SetMasterVolume(u8 nVolume)
{
	m_Lock.Acquire();
	m_nVolume = Utility::Clamp(nVolume, static_cast<u8>(0), static_cast<u8>(100)) / 100.0f;
	m_Lock.Release();
}

size_t CImfcSynth::Render(float* pOutBuffer, size_t nFrames)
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

size_t CImfcSynth::Render(s16* pOutBuffer, size_t nFrames)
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

void CImfcSynth::ReportStatus() const
{
	if (!m_pUI)
		return;

	char Bank[16], Voice[16], Text[48];
	GetVariantName(Bank, sizeof(Bank));
	GetPresetName(Voice, sizeof(Voice));
	snprintf(Text, sizeof(Text), "IMFC %.8s:%d %.8s", Bank, static_cast<int>(GetPresetIndex()) + 1, Voice);
	m_pUI->ShowSystemMessage(Text);
}

void CImfcSynth::UpdateLCD(CLCD& LCD, unsigned int nTicks)
{
	// Banka:hlas a název, konfigurace a znějící hlasy, ukazatel úrovně vpravo
	float ChannelLevels[16], PeakLevels[16];
	m_MIDIMonitor.GetChannelLevels(nTicks, ChannelLevels, PeakLevels, 0);

	float nLevel = 0.0f, nPeak = 0.0f;
	for (u8 i = 0; i < 16; ++i)
	{
		nLevel = Utility::Max(nLevel, ChannelLevels[i]);
		nPeak = Utility::Max(nPeak, PeakLevels[i]);
	}

	char Bank[16], Voice[16], Text[48];
	GetVariantName(Bank, sizeof(Bank));
	GetPresetName(Voice, sizeof(Voice));
	const int nVoice = static_cast<int>(GetPresetIndex()) + 1;
	if (LCD.GetType() == CLCD::TType::Graphical)
	{
		snprintf(Text, sizeof(Text), "%.8s:%d %.8s", Bank, nVoice, Voice);
		LCD.Print(Text, 0, 0, true, false);

		char Config[16];
		const CImfcFirmware& Firmware = m_pCore->GetFirmware();
		Firmware.GetConfigurationName(Firmware.GetConfiguration(), Config, sizeof(Config));
		snprintf(Text, sizeof(Text), "IMFC %.8s %u voices", Config, m_pCore->GetActiveVoices());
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
		snprintf(Text, sizeof(Text), "%d %-14.14s", nVoice, Voice);
		LCD.Print(Text, 0, LCD.Height() - 1, true, false);
	}
}
