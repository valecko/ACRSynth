//
// tx81zsynth.cpp
//
// mt32-pi - A baremetal MIDI synthesizer for Raspberry Pi
// Copyright (C) 2020-2023 Dale Whinham <daleyo@gmail.com>
//
// ACRSynth: TX81Z engine – Yamaha 4-operator FM emulated by ymfm with a MIDI
// layer (CTX81ZCore, src/synth/tx81z/tx81zcore.cpp) and SysEx voice banks
// (src/synth/tx81z/tx81zvoice.cpp).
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
#include "synth/tx81z/tx81zcore.h"
#include "synth/tx81zsynth.h"
#include "utility.h"

LOGMODULE("tx81z");

namespace
{
	const char* const BankDirectory = "SD:tx81z";
	constexpr size_t MaxFileSize = 6400; // největší banka: FB-01 6363 B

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

	const char* ChipName(TTX81ZChip Chip) { return Chip == TTX81ZChip::OPZ ? "OPZ" : "OPP"; }
}

CTX81ZSynth::CTX81ZSynth(unsigned nSampleRate)
	: CSynthBase(nSampleRate),
	  m_pCore(nullptr),
	  m_pBanks(nullptr),
	  m_nBanks(0),
	  m_bSysExBank(false),
	  m_nCurrentBank(0),
	  m_nCurrentVoice(0),
	  m_bPendingAced(false),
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
	memset(&m_PendingAced, 0, sizeof(m_PendingAced));
}

CTX81ZSynth::~CTX81ZSynth()
{
	delete m_pCore;
	delete[] m_pBanks;
}

bool CTX81ZSynth::Initialize()
{
	const CConfig* const pConfig = CConfig::Get();
	m_nGain = pConfig->TX81ZGain;

	m_pBanks = new (std::nothrow) TBank[MaxBanks];
	m_pCore = new (std::nothrow) CTX81ZCore(m_nSampleRate);
	if (!m_pBanks || !m_pCore)
	{
		m_pInitError = "Out of memory";
		LOGWARN("Start failed (out of memory)");
		return false;
	}

	// Vestavěné banky (vlastní hlasy, engine hraje i bez SD karty)
	const TTX81ZChip BuiltinChips[] = {TTX81ZChip::OPZ, TTX81ZChip::OPP};
	const char* const BuiltinNames[] = {"TX81Z built-in", "FB-01 built-in"};
	for (size_t b = 0; b < 2; ++b)
	{
		TBank& Bank = m_pBanks[b];
		snprintf(Bank.Name, sizeof(Bank.Name), "%s", BuiltinNames[b]);
		Bank.Chip = BuiltinChips[b];
		Bank.nVoices = TX81ZBank::GetBuiltinCount(Bank.Chip);
		for (size_t v = 0; v < Bank.nVoices; ++v)
			TX81ZBank::GetBuiltin(Bank.Chip, v, Bank.Voices[v]);
	}
	m_nBanks = 2;
	ScanBanks();

	// Počáteční banka podle [tx81z] bank: "tx81z", "fb01" nebo název souboru bez .syx
	size_t nBank = 0;
	const char* pBank = pConfig->TX81ZBankName;
	if (strcasecmp(pBank, "fb01") == 0 || strcasecmp(pBank, "fb-01") == 0)
		nBank = 1;
	else if (*pBank && strcasecmp(pBank, "tx81z") != 0)
	{
		for (size_t i = 2; i < m_nBanks; ++i)
			if (strcasecmp(m_pBanks[i].Name, pBank) == 0)
				nBank = i;
		if (nBank == 0)
			LOGWARN("Bank '%s' not found", pBank);
	}

	const size_t nVoice = static_cast<size_t>(Utility::Max(pConfig->TX81ZPreset, 1) - 1);
	if (!SelectVoice(nBank, nVoice % m_pBanks[nBank].nVoices))
	{
		m_pInitError = "Out of memory";
		LOGWARN("Start failed (out of memory)");
		return false;
	}

	LOGNOTE("%u banks, %s at %u Hz", static_cast<unsigned>(m_nBanks), m_pBanks[nBank].Name, m_pCore->GetNativeRate());
	return true;
}

void CTX81ZSynth::ScanBanks()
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
			Bank.nVoices = bRead ? TX81ZBank::Parse(pBuffer, nRead, Bank.Voices, TX81ZBank::MaxVoices, Bank.Chip) : 0;
			if (Bank.nVoices > 1)
			{
				// název banky = název souboru bez přípony
				snprintf(Bank.Name, sizeof(Bank.Name), "%s", FileInfo.fname);
				char* pDot = strrchr(Bank.Name, '.');
				if (pDot)
					*pDot = '\0';
				++m_nBanks;
			}
			else
				LOGWARN("'%s' is not a TX81Z / DX / FB-01 voice bank", Path);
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

	LOGNOTE("%u voice banks found in %s", static_cast<unsigned>(m_nBanks - nFirst), BankDirectory);
	for (size_t i = nFirst; i < m_nBanks; ++i)
		LOGNOTE("%u: %s (%s, %u voices)", static_cast<unsigned>(i), m_pBanks[i].Name, ChipName(m_pBanks[i].Chip),
		        static_cast<unsigned>(m_pBanks[i].nVoices));
}

bool CTX81ZSynth::SelectVoice(size_t nBank, size_t nVoice)
{
	if (nBank >= GetVariantCount())
		return false;
	const TBank& Bank = m_pBanks[nBank];
	if (nVoice >= Bank.nVoices)
		return false;

	bool bResult = true;
	m_Lock.Acquire();
	if (m_pCore->GetChip() != Bank.Chip || m_pCore->GetNativeRate() == 0)
	{
		m_pCore->SetVoice(Bank.Voices[nVoice]);
		bResult = m_pCore->SetChip(Bank.Chip);
	}
	else
		m_pCore->SetVoice(Bank.Voices[nVoice]);
	m_Lock.Release();

	if (bResult)
	{
		m_nCurrentBank = nBank;
		m_nCurrentVoice = nVoice;
	}
	return bResult;
}

void CTX81ZSynth::HandleMIDIShortMessage(u32 nMessage)
{
	const u8 nStatus = nMessage & 0xFF;

	if (nStatus == 0xFF)
	{
		AllSoundOff();
		return;
	}
	if (nStatus < 0x80 || nStatus >= 0xF0)
		return;

	const int nChannel = CConfig::Get()->TX81ZChannel;
	if (nChannel >= 1 && nChannel <= 16 && (nStatus & 0x0F) != nChannel - 1)
		return;

	// Program change = hlas aktuální banky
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

void CTX81ZSynth::HandleMIDISysExMessage(const u8* pData, size_t nSize)
{
	// Yamaha (0x43): banka VMEM, VCED + ACED (TX81Z / DX), banka nebo hlas FB-01
	if (nSize < 8 || pData[0] != 0xF0 || pData[1] != 0x43)
		return;

	TBank& Bank = m_pBanks[m_nBanks]; // slot SysEx za bankami ze SD
	TTX81ZChip Chip = TTX81ZChip::OPZ;
	bool bAced = false;
	TTX81ZVoice Single;
	memset(&Single, 0, sizeof(Single));

	// nejdřív do pomocného hlasu: banka se přepíše, až když je zpráva platná
	size_t nVoices = TX81ZBank::Parse(pData, nSize, &Single, 1, Chip, &bAced);
	if (bAced)
	{
		m_PendingAced = Single;
		m_bPendingAced = true;
		return;
	}
	if (nVoices == 1 && nSize < 200)
	{
		// jeden hlas (VCED s případným ACED, nebo FB-01)
		if (m_bPendingAced && Chip == TTX81ZChip::OPZ)
			TX81ZBank::CopyAced(m_PendingAced, Single);
		Bank.Voices[0] = Single;
		Bank.nVoices = 1;
		snprintf(Bank.Name, sizeof(Bank.Name), "SysEx voice");
	}
	else if (nVoices >= 1)
	{
		nVoices = TX81ZBank::Parse(pData, nSize, Bank.Voices, TX81ZBank::MaxVoices, Chip);
		if (!nVoices)
			return;
		Bank.nVoices = nVoices;
		snprintf(Bank.Name, sizeof(Bank.Name), "SysEx bank");
	}
	else
		return;
	m_bPendingAced = false;

	Bank.Chip = Chip;
	m_bSysExBank = true;
	SelectVoice(m_nBanks, 0);
	LOGNOTE("%s received (%s, %u voices)", Bank.Name, ChipName(Chip), static_cast<unsigned>(Bank.nVoices));
	ReportStatus();
}

bool CTX81ZSynth::IsActive()
{
	return m_nSilentFrames < m_nSampleRate;
}

void CTX81ZSynth::AllSoundOff()
{
	m_Lock.Acquire();
	m_pCore->AllSoundOff();
	m_Lock.Release();

	CSynthBase::AllSoundOff();
}

void CTX81ZSynth::SetMasterVolume(u8 nVolume)
{
	m_Lock.Acquire();
	m_nVolume = Utility::Clamp(nVolume, static_cast<u8>(0), static_cast<u8>(100)) / 100.0f;
	m_Lock.Release();
}

size_t CTX81ZSynth::Render(float* pOutBuffer, size_t nFrames)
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

size_t CTX81ZSynth::Render(s16* pOutBuffer, size_t nFrames)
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

void CTX81ZSynth::ReportStatus() const
{
	if (!m_pUI)
		return;

	char Preset[24], Text[48];
	GetPresetName(Preset, sizeof(Preset));
	snprintf(Text, sizeof(Text), "%02u %s", static_cast<unsigned>(m_nCurrentVoice) + 1, Preset);
	m_pUI->ShowSystemMessage(Text);
}

void CTX81ZSynth::UpdateLCD(CLCD& LCD, unsigned int nTicks)
{
	if (m_bLoadReport)
	{
		LOGNOTE("Render load %u%% (max %u%%)", m_nReportLoad, m_nReportMaxLoad);
		m_bLoadReport = false;
	}

	const unsigned nColumns = LCD.GetType() == CLCD::TType::Graphical ? 21 : LCD.Width();
	char Text[48], Name[24];

	// Řádek 1 = číslo a název hlasu, řádek 2 = banka a znějící noty, vpravo úroveň
	GetPresetName(Name, sizeof(Name));
	snprintf(Text, sizeof(Text), "%02u %-*.*s", static_cast<unsigned>(m_nCurrentVoice) + 1, static_cast<int>(nColumns - 3),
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

size_t CTX81ZSynth::GetVariantCount() const
{
	return m_pBanks ? m_nBanks + (m_bSysExBank ? 1 : 0) : 0;
}

size_t CTX81ZSynth::GetVariantIndex() const
{
	return m_nCurrentBank;
}

void CTX81ZSynth::GetVariantName(char* pBuffer, size_t nSize) const
{
	if (nSize)
		snprintf(pBuffer, nSize, "%s", m_pBanks ? m_pBanks[m_nCurrentBank].Name : "");
}

bool CTX81ZSynth::SetVariant(size_t nIndex)
{
	if (!m_pCore || nIndex >= GetVariantCount())
		return false;
	const bool bResult = SelectVoice(nIndex, 0);
	if (bResult)
		LOGNOTE("Bank %s (%s, %u voices)", m_pBanks[nIndex].Name, ChipName(m_pBanks[nIndex].Chip),
		        static_cast<unsigned>(m_pBanks[nIndex].nVoices));
	return bResult;
}

size_t CTX81ZSynth::GetPresetCount() const
{
	return m_pBanks ? m_pBanks[m_nCurrentBank].nVoices : 0;
}

size_t CTX81ZSynth::GetPresetIndex() const
{
	return m_nCurrentVoice;
}

void CTX81ZSynth::GetPresetName(char* pBuffer, size_t nSize) const
{
	if (nSize)
		snprintf(pBuffer, nSize, "%s", m_pBanks ? m_pBanks[m_nCurrentBank].Voices[m_nCurrentVoice].Name : "");
}

bool CTX81ZSynth::SetPreset(size_t nIndex)
{
	if (!m_pCore || nIndex >= GetPresetCount())
		return false;
	return SelectVoice(m_nCurrentBank, nIndex);
}
