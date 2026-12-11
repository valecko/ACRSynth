//
// cz101synth.cpp
//
// mt32-pi - A baremetal MIDI synthesizer for Raspberry Pi
// Copyright (C) 2020-2023 Dale Whinham <daleyo@gmail.com>
//
// ACRSynth: CZ-101 engine – Casio phase distortion on the uPD933 port from MAME
// with an own MIDI layer (CCZ101Core, src/synth/cz101/cz101core.cpp) and CZ
// SysEx tone banks (src/synth/cz101/cz101voice.cpp).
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
#include "synth/cz101/cz101core.h"
#include "synth/cz101synth.h"
#include "utility.h"

LOGMODULE("cz101");

namespace
{
	const char* const BankDirectory = "SD:cz101";
	constexpr size_t MaxFileSize = 64 * 296 + 64; // 64 tónů CZ-1 (296 B na zprávu)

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

	bool HasSysExExtension(const char* pFileName)
	{
		const size_t nLength = strlen(pFileName);
		return nLength >= 4 && strcasecmp(pFileName + nLength - 4, ".syx") == 0;
	}

	// Tóny CZ-101 nemají název: "Tone 01"…
	void NameTones(TCZ101Tone* pTones, size_t nTones)
	{
		for (size_t i = 0; i < nTones; ++i)
			if (!pTones[i].Name[0])
				snprintf(pTones[i].Name, sizeof(pTones[i].Name), "Tone %02u", static_cast<unsigned>(i) + 1);
	}
}

CCZ101Synth::CCZ101Synth(unsigned nSampleRate)
	: CSynthBase(nSampleRate),
	  m_pCore(nullptr),
	  m_pBanks(nullptr),
	  m_nBanks(0),
	  m_bSysExBank(false),
	  m_nCurrentBank(0),
	  m_nCurrentTone(0),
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

CCZ101Synth::~CCZ101Synth()
{
	delete m_pCore;
	delete[] m_pBanks;
}

bool CCZ101Synth::Initialize()
{
	const CConfig* const pConfig = CConfig::Get();
	m_nGain = pConfig->CZ101Gain;

	m_pBanks = new (std::nothrow) TBank[MaxBanks];
	m_pCore = new (std::nothrow) CCZ101Core(m_nSampleRate);
	if (!m_pBanks || !m_pCore)
	{
		m_pInitError = "Out of memory";
		LOGWARN("Start failed (out of memory)");
		return false;
	}
	m_pCore->SetPitchBendRange(static_cast<unsigned>(Utility::Clamp(pConfig->CZ101PitchBendRange, 0, 24)));

	// Vestavěná banka (vlastní tóny, engine hraje i bez SD karty)
	TBank& Builtin = m_pBanks[0];
	snprintf(Builtin.Name, sizeof(Builtin.Name), "CZ built-in");
	Builtin.nTones = CZ101Tone::GetBuiltinCount();
	for (size_t i = 0; i < Builtin.nTones; ++i)
		CZ101Tone::GetBuiltin(i, Builtin.Tones[i]);
	m_nBanks = 1;
	ScanBanks();

	// Počáteční banka podle [cz101] bank: "builtin" nebo název souboru bez .syx
	size_t nBank = 0;
	const char* pBank = pConfig->CZ101BankName;
	if (*pBank && strcasecmp(pBank, "builtin") != 0)
	{
		for (size_t i = 1; i < m_nBanks; ++i)
			if (strcasecmp(m_pBanks[i].Name, pBank) == 0)
				nBank = i;
		if (nBank == 0)
			LOGWARN("Bank '%s' not found", pBank);
	}

	const size_t nTone = static_cast<size_t>(Utility::Max(pConfig->CZ101Preset, 1) - 1);
	SelectTone(nBank, nTone % m_pBanks[nBank].nTones);

	LOGNOTE("%u banks, %s, uPD933 at %u Hz", static_cast<unsigned>(m_nBanks), m_pBanks[nBank].Name,
	        CCZ101Core::NativeRate);
	return true;
}

void CCZ101Synth::ScanBanks()
{
	u8* pBuffer = new (std::nothrow) u8[MaxFileSize];
	if (!pBuffer)
		return;

	DIR Dir;
	FILINFO FileInfo;
	FRESULT Result = f_findfirst(&Dir, &FileInfo, BankDirectory, "*");
	const size_t nFirst = m_nBanks;

	while (Result == FR_OK && *FileInfo.fname && m_nBanks < nFirst + MaxFileBanks)
	{
		if (!(FileInfo.fattrib & (AM_DIR | AM_HID | AM_SYS)) && FileInfo.fsize <= MaxFileSize &&
		    HasSysExExtension(FileInfo.fname))
		{
			char Path[300];
			snprintf(Path, sizeof(Path), "%s/%s", BankDirectory, FileInfo.fname);

			FIL File;
			UINT nRead = 0;
			bool bRead = false;
			if (f_open(&File, Path, FA_READ) == FR_OK)
			{
				bRead = f_read(&File, pBuffer, MaxFileSize, &nRead) == FR_OK;
				f_close(&File);
			}

			TBank& Bank = m_pBanks[m_nBanks];
			Bank.nTones = bRead ? CZ101Tone::Parse(pBuffer, nRead, Bank.Tones, CZ101Tone::MaxTones) : 0;
			if (Bank.nTones > 0)
			{
				// název banky = název souboru bez přípony
				snprintf(Bank.Name, sizeof(Bank.Name), "%s", FileInfo.fname);
				char* pDot = strrchr(Bank.Name, '.');
				if (pDot)
					*pDot = '\0';
				NameTones(Bank.Tones, Bank.nTones);
				++m_nBanks;
			}
			else
				LOGWARN("'%s' has no CZ tone", Path);
		}

		Result = f_findnext(&Dir, &FileInfo);
	}
	f_closedir(&Dir);
	delete[] pBuffer;

	// Banky ze souborů podle názvu (vkládání, málo položek, jednou při startu)
	for (size_t i = nFirst + 1; i < m_nBanks; ++i)
		for (size_t j = i; j > nFirst && strcasecmp(m_pBanks[j - 1].Name, m_pBanks[j].Name) > 0; --j)
		{
			TBank Temp;
			memcpy(&Temp, &m_pBanks[j], sizeof(TBank));
			memcpy(&m_pBanks[j], &m_pBanks[j - 1], sizeof(TBank));
			memcpy(&m_pBanks[j - 1], &Temp, sizeof(TBank));
		}

	LOGNOTE("%u tone banks found in %s", static_cast<unsigned>(m_nBanks - nFirst), BankDirectory);
	for (size_t i = nFirst; i < m_nBanks; ++i)
		LOGNOTE("%u: %s (%u tones)", static_cast<unsigned>(i), m_pBanks[i].Name,
		        static_cast<unsigned>(m_pBanks[i].nTones));
}

bool CCZ101Synth::SelectTone(size_t nBank, size_t nTone)
{
	if (nBank >= GetVariantCount())
		return false;
	const TBank& Bank = m_pBanks[nBank];
	if (nTone >= Bank.nTones)
		return false;

	m_Lock.Acquire();
	m_pCore->SetTone(Bank.Tones[nTone]);
	m_Lock.Release();

	m_nCurrentBank = nBank;
	m_nCurrentTone = nTone;
	return true;
}

void CCZ101Synth::HandleMIDIShortMessage(u32 nMessage)
{
	const u8 nStatus = nMessage & 0xFF;

	if (nStatus == 0xFF)
	{
		AllSoundOff();
		return;
	}
	if (nStatus < 0x80 || nStatus >= 0xF0)
		return;

	const int nChannel = CConfig::Get()->CZ101Channel;
	if (nChannel >= 1 && nChannel <= 16 && (nStatus & 0x0F) != nChannel - 1)
		return;

	// Program change = tón aktuální banky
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

void CCZ101Synth::HandleMIDISysExMessage(const u8* pData, size_t nSize)
{
	// Casio (0x44): tón CZ (F0 44 00 00 7n 20 pp …, odpověď 30, CZ-1 21); i soubor
	// s více zprávami poslaný jako jeden blok
	if (nSize < 8 || pData[0] != 0xF0 || pData[1] != 0x44)
		return;

	TBank& Bank = m_pBanks[m_nBanks]; // slot SysEx za bankami ze SD
	if (!m_bSysExBank)
	{
		Bank.nTones = 0;
		snprintf(Bank.Name, sizeof(Bank.Name), "SysEx tones");
	}

	// nejdřív do pomocného tónu: slot se přepíše, až když je zpráva platná
	TCZ101Tone Tone;
	u8 nProgram = 0xFF;
	if (!CZ101Tone::ParseMessage(pData, nSize, Tone, &nProgram))
		return;

	// pp: 00–0F preset, 20–2F interní, 40–4F karta (CZ-1 až 0x3F na banku), 60 = zvuk
	// k editaci; tón jde na stejné číslo ve slotu SysEx, editační do tónu 1
	size_t nIndex = 0;
	if (nProgram != 0xFF && nProgram != 0x60)
		nIndex = (nSize > 7 + 256 + 1) ? (nProgram & 0x3F) : (nProgram & 0x0F);
	if (!Tone.Name[0])
		snprintf(Tone.Name, sizeof(Tone.Name), "SysEx %02u", static_cast<unsigned>(nIndex) + 1);
	Bank.Tones[nIndex] = Tone;
	for (size_t i = Bank.nTones; i < nIndex; ++i)
		CZ101Tone::GetInit(Bank.Tones[i]); // díry v číslování
	if (Bank.nTones <= nIndex)
		Bank.nTones = nIndex + 1;

	m_bSysExBank = true;
	SelectTone(m_nBanks, nIndex);
	LOGNOTE("SysEx tone %u received (%s)", static_cast<unsigned>(nIndex) + 1, Tone.Name);
	ReportStatus();
}

bool CCZ101Synth::IsActive()
{
	return m_nSilentFrames < m_nSampleRate;
}

void CCZ101Synth::AllSoundOff()
{
	m_Lock.Acquire();
	m_pCore->AllSoundOff();
	m_Lock.Release();

	CSynthBase::AllSoundOff();
}

void CCZ101Synth::SetMasterVolume(u8 nVolume)
{
	m_Lock.Acquire();
	m_nVolume = Utility::Clamp(nVolume, static_cast<u8>(0), static_cast<u8>(100)) / 100.0f;
	m_Lock.Release();
}

size_t CCZ101Synth::Render(float* pOutBuffer, size_t nFrames)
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

	// Zátěž: čip běží pořád (i v tichu), počítá se tedy každý blok
	m_nLoadMicros += nMicros;
	m_nLoadFrames += nFrames;
	const unsigned nBlockPercent = static_cast<unsigned>(100.0f * nMicros * m_nSampleRate / (1000000.0f * nFrames));
	m_nMaxLoadPercent = Utility::Max(m_nMaxLoadPercent, nBlockPercent);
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

size_t CCZ101Synth::Render(s16* pOutBuffer, size_t nFrames)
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

void CCZ101Synth::ReportStatus() const
{
	if (!m_pUI)
		return;

	char Preset[24], Text[48];
	GetPresetName(Preset, sizeof(Preset));
	snprintf(Text, sizeof(Text), "%02u %s", static_cast<unsigned>(m_nCurrentTone) + 1, Preset);
	m_pUI->ShowSystemMessage(Text);
}

void CCZ101Synth::UpdateLCD(CLCD& LCD, unsigned int nTicks)
{
	if (m_bLoadReport)
	{
		LOGNOTE("Render load %u%% (max %u%%)", m_nReportLoad, m_nReportMaxLoad);
		m_bLoadReport = false;
	}

	const unsigned nColumns = LCD.GetType() == CLCD::TType::Graphical ? 21 : LCD.Width();
	char Text[48], Name[24];

	// Řádek 1 = číslo a název tónu, řádek 2 = banka a znějící hlasy čipu, vpravo úroveň
	GetPresetName(Name, sizeof(Name));
	snprintf(Text, sizeof(Text), "%02u %-*.*s", static_cast<unsigned>(m_nCurrentTone) + 1, static_cast<int>(nColumns - 3),
	         static_cast<int>(nColumns - 3), Name);
	LCD.Print(Text, 0, 0, true, false);

	if (LCD.Height() < 2)
		return;
	GetVariantName(Name, sizeof(Name));
	snprintf(Text, sizeof(Text), "%-14.14s %u/8", Name, m_pCore->GetActiveVoices());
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

size_t CCZ101Synth::GetVariantCount() const
{
	return m_pBanks ? m_nBanks + (m_bSysExBank ? 1 : 0) : 0;
}

size_t CCZ101Synth::GetVariantIndex() const
{
	return m_nCurrentBank;
}

void CCZ101Synth::GetVariantName(char* pBuffer, size_t nSize) const
{
	if (nSize)
		snprintf(pBuffer, nSize, "%s", m_pBanks ? m_pBanks[m_nCurrentBank].Name : "");
}

bool CCZ101Synth::SetVariant(size_t nIndex)
{
	if (!m_pCore || nIndex >= GetVariantCount())
		return false;
	const bool bResult = SelectTone(nIndex, 0);
	if (bResult)
		LOGNOTE("Bank %s (%u tones)", m_pBanks[nIndex].Name, static_cast<unsigned>(m_pBanks[nIndex].nTones));
	return bResult;
}

size_t CCZ101Synth::GetPresetCount() const
{
	return m_pBanks ? m_pBanks[m_nCurrentBank].nTones : 0;
}

size_t CCZ101Synth::GetPresetIndex() const
{
	return m_nCurrentTone;
}

void CCZ101Synth::GetPresetName(char* pBuffer, size_t nSize) const
{
	if (nSize)
		snprintf(pBuffer, nSize, "%s", m_pBanks ? m_pBanks[m_nCurrentBank].Tones[m_nCurrentTone].Name : "");
}

bool CCZ101Synth::SetPreset(size_t nIndex)
{
	if (!m_pCore || nIndex >= GetPresetCount())
		return false;
	return SelectTone(m_nCurrentBank, nIndex);
}
