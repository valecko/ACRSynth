//
// opl3synth.cpp
//
// mt32-pi - A baremetal MIDI synthesizer for Raspberry Pi
// Copyright (C) 2020-2023 Dale Whinham <daleyo@gmail.com>
//
// ACRSynth: Yamaha OPL3 (YMF262) General MIDI engine, chip emulated by ymfm
// (https://github.com/aaronsgiles/ymfm) or by the OPL3 clones Creative CQM and
// ESS ESFM (variants), instruments from a DMX GENMIDI bank.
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
#include <cstring>

#include "config.h"
#include "lcd/ui.h"
#include "synth/opl3/genmidi_dmxopl3.h"
#include "synth/opl3/oplmidi.h"
#include "synth/opl3synth.h"
#include "utility.h"

LOGMODULE("opl3synth");

namespace
{
	// Soft knee limiter (as in the Hammond and DX7 engines)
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

	// GENMIDI.op2 is always 11908 bytes; allow a little slack for padded files
	constexpr size_t MaxBankFileSize = 16384;
	constexpr size_t Op2BankFileSize = 11908;

	const char* const BankDirectory = "SD:opl3";
}

COPL3Synth::COPL3Synth(unsigned nSampleRate)
	: CSynthBase(nSampleRate),
	  m_pOPL(nullptr),
	  m_bCustomBank(false),
	  m_pBankNames(nullptr),
	  m_nBanks(0),
	  m_nCurrentBank(0),
	  m_nGain(1.0f),
	  m_nVolume(1.0f),
	  m_nSilentFrames(0)
{
}

COPL3Synth::~COPL3Synth()
{
	delete m_pOPL;
	delete[] m_pBankNames;
}

bool COPL3Synth::Initialize()
{
	const CConfig* const pConfig = CConfig::Get();

	m_nGain = pConfig->OPL3Gain;

	m_pOPL = new COPLMidi(m_nSampleRate);
	if (!m_pOPL)
	{
		LOGERR("Out of memory");
		return false;
	}

	m_pOPL->SetDefaultPitchBendRange(Utility::Clamp(pConfig->OPL3PitchBendRange, 0, 24));

	const char* pBankFile = pConfig->OPL3BankFile;
	if (pBankFile && *pBankFile && LoadBankFile(pBankFile))
	{
		m_bCustomBank = true;
		LOGNOTE("Loaded OPL bank '%s'", pBankFile);
	}
	else if (!m_pOPL->LoadBank(GenMidiDMXOPL3, sizeof(GenMidiDMXOPL3)))
	{
		LOGERR("Built-in OPL bank is invalid");
		return false;
	}

	m_pOPL->Reset();

	m_pBankNames = new char[MaxBanks][BankNameSize];
	if (m_pBankNames)
		ScanBanks();

	LOGNOTE("OPL3 (ymfm) initialized at %d Hz, %s bank, %d banks in '%s'", m_nSampleRate,
	        m_bCustomBank ? "custom" : "built-in DMXOPL3", m_nBanks, BankDirectory);
	return true;
}

void COPL3Synth::ScanBanks()
{
	DIR Dir;
	FILINFO FileInfo;

	m_nBanks = 0;
	FRESULT Result = f_findfirst(&Dir, &FileInfo, BankDirectory, "*");
	while (Result == FR_OK && *FileInfo.fname && m_nBanks < MaxBanks)
	{
		const char* pDot = strrchr(FileInfo.fname, '.');
		if (!(FileInfo.fattrib & (AM_DIR | AM_HID | AM_SYS)) && FileInfo.fsize == Op2BankFileSize && pDot &&
		    strcasecmp(pDot, ".op2") == 0)
		{
			snprintf(m_pBankNames[m_nBanks], BankNameSize, "%.*s", static_cast<int>(pDot - FileInfo.fname), FileInfo.fname);
			++m_nBanks;
		}
		Result = f_findnext(&Dir, &FileInfo);
	}
	f_closedir(&Dir);

	// Sort by name (insertion sort; few entries, called once)
	for (size_t i = 1; i < m_nBanks; ++i)
		for (size_t j = i; j > 0 && strcasecmp(m_pBankNames[j - 1], m_pBankNames[j]) > 0; --j)
		{
			char Temp[BankNameSize];
			memcpy(Temp, m_pBankNames[j], BankNameSize);
			memcpy(m_pBankNames[j], m_pBankNames[j - 1], BankNameSize);
			memcpy(m_pBankNames[j - 1], Temp, BankNameSize);
		}

	for (size_t i = 0; i < m_nBanks; ++i)
		LOGNOTE("%d: %s", i + 1, m_pBankNames[i]);
}

bool COPL3Synth::SelectBank(size_t nBank)
{
	// Read the file before taking the lock (no SD card access with the spin lock held)
	u8* pBuffer = nullptr;
	if (nBank > 0)
	{
		char Path[64];
		snprintf(Path, sizeof(Path), "%s/%s.op2", BankDirectory, m_pBankNames[nBank - 1]);

		FIL File;
		if (f_open(&File, Path, FA_READ) != FR_OK)
			return false;
		UINT nRead = 0;
		pBuffer = new u8[Op2BankFileSize];
		const bool bRead = pBuffer && f_read(&File, pBuffer, Op2BankFileSize, &nRead) == FR_OK && nRead == Op2BankFileSize;
		f_close(&File);
		if (!bRead)
		{
			delete[] pBuffer;
			return false;
		}
	}

	m_Lock.Acquire();
	m_pOPL->AllNotesOff(true);
	const bool bResult = pBuffer ? m_pOPL->LoadBank(pBuffer, Op2BankFileSize) : m_pOPL->LoadBank(GenMidiDMXOPL3, sizeof(GenMidiDMXOPL3));
	m_Lock.Release();

	delete[] pBuffer;
	if (!bResult)
		LOGWARN("OPL bank %d is not a valid DMX GENMIDI (.op2) bank", nBank);

	if (bResult)
	{
		m_nCurrentBank = nBank;
		// ACRSynth: banka z konfigurace (bank_file) už není nahraná
		m_bCustomBank = false;
	}
	return bResult;
}

void COPL3Synth::NextBank()
{
	if (m_nBanks == 0)
	{
		if (m_pUI)
			m_pUI->ShowSystemMessage("No OPL banks!");
		return;
	}

	// On failure fall back to the built-in bank so that something always plays
	const size_t nBank = (m_nCurrentBank + 1) % (m_nBanks + 1);
	if (!SelectBank(nBank))
		SelectBank(0);

	if (m_pUI)
	{
		char Text[24];
		snprintf(Text, sizeof(Text), "OPL %.19s", m_nCurrentBank ? m_pBankNames[m_nCurrentBank - 1] : "DMXOPL3");
		m_pUI->ShowSystemMessage(Text);
	}
}

bool COPL3Synth::LoadBankFile(const char* pPath)
{
	FIL File;
	if (f_open(&File, pPath, FA_READ) != FR_OK)
	{
		LOGNOTE("OPL bank '%s' not found, using built-in bank", pPath);
		return false;
	}

	const size_t nSize = f_size(&File);
	bool bResult = false;
	if (nSize <= MaxBankFileSize)
	{
		u8* pBuffer = new u8[nSize];
		UINT nRead = 0;
		if (pBuffer && f_read(&File, pBuffer, nSize, &nRead) == FR_OK && nRead == nSize)
			bResult = m_pOPL->LoadBank(pBuffer, nSize);
		delete[] pBuffer;
	}
	f_close(&File);

	if (!bResult)
		LOGWARN("'%s' is not a valid DMX GENMIDI (.op2) bank", pPath);

	return bResult;
}

void COPL3Synth::HandleMIDIShortMessage(u32 nMessage)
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
	m_pOPL->ShortMessage(nMessage);
	m_Lock.Release();

	CSynthBase::HandleMIDIShortMessage(nMessage);
}

void COPL3Synth::HandleMIDISysExMessage(const u8* pData, size_t nSize)
{
	// GM System On (F0 7E xx 09 01 F7) or GS reset (F0 41 xx 42 12 40 00 7F 00 41 F7): reset all channels
	const bool bGMReset = nSize == 6 && pData[1] == 0x7E && pData[3] == 0x09 && pData[4] == 0x01;
	const bool bGSReset = nSize == 11 && pData[1] == 0x41 && pData[3] == 0x42 && pData[4] == 0x12 && pData[5] == 0x40 &&
	                      pData[6] == 0x00 && pData[7] == 0x7F;

	if (bGMReset || bGSReset)
	{
		m_Lock.Acquire();
		m_pOPL->Reset();
		m_Lock.Release();
		m_MIDIMonitor.AllNotesOff();
	}
}

bool COPL3Synth::IsActive()
{
	m_Lock.Acquire();
	// About 0.5 s of silence after the last voice ended before reporting inactive
	const bool bActive = m_pOPL->GetActiveVoices() > 0 || m_nSilentFrames < m_nSampleRate / 2;
	m_Lock.Release();

	return bActive;
}

void COPL3Synth::AllSoundOff()
{
	m_Lock.Acquire();
	m_pOPL->AllNotesOff(true);
	m_Lock.Release();

	CSynthBase::AllSoundOff();
}

void COPL3Synth::SetMasterVolume(u8 nVolume)
{
	m_Lock.Acquire();
	m_nVolume = Utility::Clamp(nVolume, static_cast<u8>(0), static_cast<u8>(100)) / 100.0f;
	m_Lock.Release();
}

size_t COPL3Synth::Render(float* pOutBuffer, size_t nFrames)
{
	m_Lock.Acquire();

	m_pOPL->Render(pOutBuffer, nFrames);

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

size_t COPL3Synth::Render(s16* pOutBuffer, size_t nFrames)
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

void COPL3Synth::ReportStatus() const
{
	if (!m_pUI)
		return;

	char Text[24];
	snprintf(Text, sizeof(Text), "%s %.14s", COPLMidi::GetChipName(m_pOPL->GetChip()), m_pOPL->GetProgramName(0));
	m_pUI->ShowSystemMessage(Text);
}

void COPL3Synth::UpdateLCD(CLCD& LCD, unsigned int nTicks)
{
	// 16 MIDI channel level bars, as in SoundFont mode (channel 10 is percussion)
	const u8 nBarHeight = LCD.Height();
	float ChannelLevels[16], PeakLevels[16];
	m_MIDIMonitor.GetChannelLevels(nTicks, ChannelLevels, PeakLevels, 1 << 9);
	CUserInterface::DrawChannelLevels(LCD, nBarHeight, ChannelLevels, PeakLevels, 16, true);
}

namespace
{
	// ACRSynth: krátký název pro OLED – jen tisknutelné ASCII, bez mezer na začátku a konci,
	// nejvýše nMaxLength znaků (a vždy ukončený nulou)
	void CopyDisplayName(char* pBuffer, size_t nSize, const char* pName, size_t nMaxLength = 20)
	{
		if (nSize == 0)
			return;

		size_t nLength = 0;
		if (pName)
		{
			while (*pName == ' ')
				++pName;
			for (size_t i = 0; pName[i] && i < nMaxLength && nLength + 1 < nSize; ++i)
			{
				const char c = pName[i];
				pBuffer[nLength++] = (c >= 0x20 && c < 0x7F) ? c : ' ';
			}
		}
		while (nLength > 0 && pBuffer[nLength - 1] == ' ')
			--nLength;
		pBuffer[nLength] = '\0';
	}
}

// ACRSynth: varianta = čip × banka. Nejdřív všechny banky na OPL3 (ymfm) jako dřív
// (0 = vestavěná DMXOPL3 nebo banka z konfigurace, 1.. = soubory *.op2 v SD:opl3),
// pak stejné banky na Creative CQM a nakonec na ESS ESFM. Preset = GM program na
// MIDI kanálu 1.
size_t COPL3Synth::GetVariantCount() const
{
	return m_pOPL ? (m_nBanks + 1) * COPLMidi::ChipCount : 0;
}

size_t COPL3Synth::GetVariantIndex() const
{
	const size_t nChip = m_pOPL ? static_cast<size_t>(m_pOPL->GetChip()) : 0;
	return nChip * (m_nBanks + 1) + m_nCurrentBank;
}

void COPL3Synth::GetVariantName(char* pBuffer, size_t nSize) const
{
	// Na klonech OPL3 předpona čipu, např. "CQM DMXOPL3", "ESFM GENMIDI"
	const COPLMidi::TChip Chip = m_pOPL ? m_pOPL->GetChip() : COPLMidi::TChip::YMF262;
	char BankName[BankNameSize];
	GetBankName(BankName, sizeof(BankName));

	if (Chip == COPLMidi::TChip::YMF262)
	{
		CopyDisplayName(pBuffer, nSize, BankName);
		return;
	}

	char Text[BankNameSize + 8];
	snprintf(Text, sizeof(Text), "%s %s", COPLMidi::GetChipName(Chip), BankName);
	CopyDisplayName(pBuffer, nSize, Text);
}

void COPL3Synth::GetBankName(char* pBuffer, size_t nSize) const
{
	if (m_nCurrentBank > 0 && m_pBankNames)
	{
		CopyDisplayName(pBuffer, nSize, m_pBankNames[m_nCurrentBank - 1]);
		return;
	}

	if (!m_bCustomBank)
	{
		CopyDisplayName(pBuffer, nSize, "DMXOPL3");
		return;
	}

	// Banka z konfigurace (bank_file): název souboru bez cesty a přípony
	const char* pPath = CConfig::Get()->OPL3BankFile;
	const char* pName = pPath;
	for (const char* p = pPath; *p; ++p)
		if (*p == '/' || *p == '\\' || *p == ':')
			pName = p + 1;

	char Name[BankNameSize];
	snprintf(Name, sizeof(Name), "%s", pName);
	char* pDot = strrchr(Name, '.');
	if (pDot)
		*pDot = '\0';
	CopyDisplayName(pBuffer, nSize, Name);
}

bool COPL3Synth::SetVariant(size_t nIndex)
{
	if (nIndex >= GetVariantCount())
		return false;

	const size_t nBank = nIndex % (m_nBanks + 1);
	const COPLMidi::TChip Chip = static_cast<COPLMidi::TChip>(nIndex / (m_nBanks + 1));

	// Při chybě zůstává nahraná původní banka (LoadBank ověřuje hlavičku před přepsáním)
	if (nBank != m_nCurrentBank && !SelectBank(nBank))
		return false;

	if (Chip == m_pOPL->GetChip())
		return true;

	m_Lock.Acquire();
	const bool bResult = m_pOPL->SetChip(Chip);
	m_Lock.Release();

	if (bResult)
		LOGNOTE("OPL chip: %s", COPLMidi::GetChipName(Chip));
	else
		LOGWARN("Out of memory for the %s chip", COPLMidi::GetChipName(Chip));
	return bResult;
}

size_t COPL3Synth::GetPresetCount() const
{
	return m_pOPL ? 128 : 0;
}

size_t COPL3Synth::GetPresetIndex() const
{
	return m_pOPL ? m_pOPL->GetProgram(0) & 0x7F : 0;
}

void COPL3Synth::GetPresetName(char* pBuffer, size_t nSize) const
{
	if (!m_pOPL)
	{
		CopyDisplayName(pBuffer, nSize, "");
		return;
	}

	// Název nástroje z banky (32 znaků, zkrácený); bez názvu "Program N" (číslováno od 1)
	CopyDisplayName(pBuffer, nSize, m_pOPL->GetProgramName(0));
	if (nSize > 0 && pBuffer[0] == '\0')
		snprintf(pBuffer, nSize, "Program %d", (m_pOPL->GetProgram(0) & 0x7F) + 1);
}

bool COPL3Synth::SetPreset(size_t nIndex)
{
	if (!m_pOPL || nIndex >= GetPresetCount())
		return false;

	// Program change na kanálu 1, stejně jako z MIDI
	const u32 nMessage = 0xC0 | (static_cast<u32>(nIndex) << 8);
	m_Lock.Acquire();
	m_pOPL->ShortMessage(nMessage);
	m_Lock.Release();
	return true;
}
