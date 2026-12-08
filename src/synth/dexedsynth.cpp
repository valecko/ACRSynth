//
// dexedsynth.cpp
//
// mt32-pi - A baremetal MIDI synthesizer for Raspberry Pi
// Copyright (C) 2020-2023 Dale Whinham <daleyo@gmail.com>
//
// ACRSynth: 6-operator FM (DX7 compatible) engine based on Synth_Dexed
// (https://codeberg.org/dcoredump/Synth_Dexed), a port of Dexed / MSFA.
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
#include "synth/dexedsynth.h"
#include "utility.h"

#include "dexed.h"

LOGMODULE("dexedsynth");

// Synth_Dexed keeps getSamples() protected (it is meant to be wrapped, e.g. by an
// audio stream class); expose it the same way MiniDexed does
class CDexedEngine : public Dexed
{
public:
	CDexedEngine(uint8_t nMaxNotes, uint32_t nSampleRate) : Dexed(nMaxNotes, nSampleRate) {}
	using Dexed::getSamples;

	// loadVoiceParameters() only flags the voice for refresh; the refresh then runs in the next
	// getSamples() and resets every live note to envelope stage 3. A note played between the
	// load and the next render (program change directly followed by a note) would lose its
	// attack and decay, and voices with sustain level 0 would be silent. loadVoiceParameters()
	// already stops all notes (panic), so the refresh is done here right away instead.
	void LoadVoice(uint8_t* pData)
	{
		loadVoiceParameters(pData);
		lfo.reset(data + 137);
		refreshVoice = false;
	}
};

namespace
{
	// Synth_Dexed sample block size must be a multiple of its internal block (_N_)
	static_assert(128 % _N_ == 0, "CDexedSynth::BlockFrames must be a multiple of _N_");

	// DX7 bulk dump (32 voices): F0 43 0n 09 20 00 <4096 bytes> <checksum> F7
	constexpr size_t BankFileSize = 4104;
	constexpr size_t BankHeaderSize = 6;

	// Built-in fallback voice when no banks are found (FM piano from the Synth_Dexed
	// SimplePlay example), unpacked VCED format: 6 x 21 operator bytes + 29 global bytes
	u8 FallbackVoice[156] = {
		95, 29, 20, 50, 99, 95, 0, 0, 41, 0, 19, 0, 0, 3, 0, 6, 79, 0, 1, 0, 14,
		95, 20, 20, 50, 99, 95, 0, 0, 0, 0, 0, 0, 0, 3, 0, 0, 99, 0, 1, 0, 0,
		95, 29, 20, 50, 99, 95, 0, 0, 0, 0, 0, 0, 0, 3, 0, 6, 89, 0, 1, 0, 7,
		95, 20, 20, 50, 99, 95, 0, 0, 0, 0, 0, 0, 0, 3, 0, 2, 99, 0, 1, 0, 7,
		95, 50, 35, 78, 99, 75, 0, 0, 0, 0, 0, 0, 0, 3, 0, 7, 58, 0, 14, 0, 7,
		96, 25, 25, 67, 99, 75, 0, 0, 0, 0, 0, 0, 0, 3, 0, 2, 99, 0, 1, 0, 10,
		94, 67, 95, 60, 50, 50, 50, 50,
		4, 6, 0,
		34, 33, 0, 0, 0, 4,
		3, 24,
		'F', 'M', '-', 'P', 'i', 'a', 'n', 'o', ' ', ' ',
		0x3F,
	};

	// Soft knee limiter (as in the Hammond engine): linear up to the knee, then
	// smoothly approaches +/-1.0, so dense chords do not clip hard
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

	// Number of silent blocks (~0.5s at 48kHz) before we report being inactive
	constexpr unsigned int SilentBlocksBeforeInactive = 190;

	const char* const BankDirectory = "SD:dexed";

	bool HasSysExExtension(const char* pFileName)
	{
		const size_t nLength = strlen(pFileName);
		if (nLength < 4)
			return false;

		const char* pExt = pFileName + nLength - 4;
		return pExt[0] == '.' && (pExt[1] == 's' || pExt[1] == 'S') && (pExt[2] == 'y' || pExt[2] == 'Y') && (pExt[3] == 'x' || pExt[3] == 'X');
	}
}

CDexedSynth::CDexedSynth(unsigned nSampleRate)
	: CSynthBase(nSampleRate),
	  m_pDexed(nullptr),
	  m_pBanks(nullptr),
	  m_nBanks(0),
	  m_bSysExBank(false),
	  m_nCurrentBank(0),
	  m_nCurrentVoice(0),
	  m_nBankSelectMSB(0),
	  m_nBankSelectLSB(0),
	  m_VoiceName{0},
	  m_Buffer{0},
	  m_nBlockOffset(BlockFrames),
	  m_nGain(0.5f),
	  m_nVolume(1.0f),
	  m_nExpression(1.0f),
	  m_nChannelVolume(100.0f / 127.0f),
	  m_nSilentBlocks(SilentBlocksBeforeInactive)
{
}

CDexedSynth::~CDexedSynth()
{
	delete m_pDexed;
	delete[] m_pBanks;
}

bool CDexedSynth::Initialize()
{
	const CConfig* const pConfig = CConfig::Get();

	m_nGain = pConfig->DexedGain;

	const u8 nPolyphony = Utility::Clamp(pConfig->DexedPolyphony, 1, 32);
	m_pDexed = new CDexedEngine(nPolyphony, m_nSampleRate);
	if (!m_pDexed)
	{
		LOGERR("Out of memory");
		return false;
	}

	m_pBanks = new TBank[MaxBanks + 1];
	if (!m_pBanks)
	{
		LOGERR("Out of memory");
		return false;
	}

	// Engine variant: 0 = modern (MSFA), 1 = Mark I (DX7 accurate), 2 = OPL
	const u8 nEngine = Utility::Clamp(pConfig->DexedEngine, 0, 2);
	m_pDexed->setEngineType(nEngine);

	// Controller defaults (as on MiniDexed): pitch bend range in semitones,
	// mod wheel / breath / foot / aftertouch with full range, assigned to pitch modulation
	m_pDexed->setPBController(Utility::Clamp(pConfig->DexedPitchBendRange, 0, 12), 0);
	m_pDexed->setMWController(99, 1, 0);
	m_pDexed->setFCController(99, 1, 0);
	m_pDexed->setBCController(99, 1, 0);
	m_pDexed->setATController(99, 1, 0);
	m_pDexed->setTranspose(24);
	m_pDexed->setGain(1.0f);
	m_pDexed->setCompressor(false);

	ScanBanks();

	if (m_nBanks > 0)
		SelectVoice(0, 0);
	else
	{
		LOGWARN("No DX7 banks found in '%s', using built-in voice", BankDirectory);
		m_pDexed->LoadVoice(FallbackVoice);
		m_pDexed->setOPAll(0x3F);
		m_pDexed->getName(m_VoiceName);
	}

	m_pDexed->activate();

	LOGNOTE("Synth_Dexed initialized at %d Hz, %d voices, engine %d", m_nSampleRate, nPolyphony, nEngine);
	return true;
}

void CDexedSynth::ScanBanks()
{
	DIR Dir;
	FILINFO FileInfo;

	m_nBanks = 0;
	FRESULT Result = f_findfirst(&Dir, &FileInfo, BankDirectory, "*");

	while (Result == FR_OK && *FileInfo.fname && m_nBanks < MaxBanks)
	{
		if (!(FileInfo.fattrib & (AM_DIR | AM_HID | AM_SYS)) && FileInfo.fsize == BankFileSize && HasSysExExtension(FileInfo.fname))
		{
			char Path[300];
			snprintf(Path, sizeof(Path), "%s/%s", BankDirectory, FileInfo.fname);

			TBank& Bank = m_pBanks[m_nBanks];
			if (LoadBankFile(Path, Bank))
			{
				// Bank name = file name without extension
				snprintf(Bank.Name, sizeof(Bank.Name), "%s", FileInfo.fname);
				char* pDot = strrchr(Bank.Name, '.');
				if (pDot)
					*pDot = '\0';
				++m_nBanks;
			}
			else
				LOGWARN("'%s' is not a valid DX7 32-voice bank", Path);
		}

		Result = f_findnext(&Dir, &FileInfo);
	}
	f_closedir(&Dir);

	// Sort banks by name (insertion sort; few entries, called once)
	for (size_t i = 1; i < m_nBanks; ++i)
	{
		for (size_t j = i; j > 0 && strcasecmp(m_pBanks[j - 1].Name, m_pBanks[j].Name) > 0; --j)
		{
			TBank Temp;
			memcpy(&Temp, &m_pBanks[j], sizeof(TBank));
			memcpy(&m_pBanks[j], &m_pBanks[j - 1], sizeof(TBank));
			memcpy(&m_pBanks[j - 1], &Temp, sizeof(TBank));
		}
	}

	LOGNOTE("%d DX7 banks found", m_nBanks);
	for (size_t i = 0; i < m_nBanks; ++i)
		LOGNOTE("%d: %s", i, m_pBanks[i].Name);
}

bool CDexedSynth::LoadBankFile(const char* pPath, TBank& Bank)
{
	FIL File;
	if (f_open(&File, pPath, FA_READ) != FR_OK)
		return false;

	u8 Header[BankHeaderSize];
	UINT nRead = 0;
	bool bResult = f_read(&File, Header, sizeof(Header), &nRead) == FR_OK && nRead == sizeof(Header);

	// F0 43 0n 09 20 00 (Yamaha, 32 voice bulk data, 4096 bytes)
	bResult = bResult && Header[0] == 0xF0 && Header[1] == 0x43 && (Header[2] & 0xF0) == 0x00 && Header[3] == 0x09 &&
	          Header[4] == 0x20 && Header[5] == 0x00;

	bResult = bResult && f_read(&File, Bank.Data, BankDataSize, &nRead) == FR_OK && nRead == BankDataSize;

	f_close(&File);
	return bResult;
}

void CDexedSynth::SelectVoice(size_t nBank, u8 nVoice)
{
	const size_t nBankCount = m_nBanks + (m_bSysExBank ? 1 : 0);
	if (nBankCount == 0)
		return;

	// The SysEx bank lives in the slot after the last SD card bank
	if (nBank >= nBankCount)
		nBank %= nBankCount;
	const size_t nSlot = (m_bSysExBank && nBank == nBankCount - 1) ? MaxBanks : nBank;

	nVoice %= VoicesPerBank;
	u8 Unpacked[156];

	m_Lock.Acquire();
	m_pDexed->decodeVoice(Unpacked, m_pBanks[nSlot].Data + nVoice * PackedVoiceSize);
	m_pDexed->LoadVoice(Unpacked);
	m_pDexed->setOPAll(0x3F);
	m_pDexed->getName(m_VoiceName);
	m_Lock.Release();

	m_nCurrentBank = nBank;
	m_nCurrentVoice = nVoice;
}

void CDexedSynth::NextBank()
{
	const size_t nBankCount = m_nBanks + (m_bSysExBank ? 1 : 0);
	if (nBankCount == 0)
	{
		if (m_pUI)
			m_pUI->ShowSystemMessage("No DX7 banks!");
		return;
	}

	SelectVoice((m_nCurrentBank + 1) % nBankCount, m_nCurrentVoice);
	ReportStatus();
}

void CDexedSynth::HandleMIDIShortMessage(u32 nMessage)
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

	if (nStatus < 0x80 || nStatus >= 0xF0)
		return;

	// Channel filter (0 = omni)
	const int nChannel = CConfig::Get()->DexedChannel;
	if (nChannel >= 1 && nChannel <= 16 && (nStatus & 0x0F) != nChannel - 1)
		return;

	bool bReportStatus = false;

	m_Lock.Acquire();
	switch (nStatus & 0xF0)
	{
		case 0x80:
			m_pDexed->keyup(nData1);
			break;

		case 0x90:
			if (nData2)
				m_pDexed->keydown(nData1, nData2);
			else
				m_pDexed->keyup(nData1);
			break;

		case 0xB0:
			switch (nData1)
			{
				case 0x00: // Bank select MSB
					m_nBankSelectMSB = nData2;
					break;

				case 0x20: // Bank select LSB
					m_nBankSelectLSB = nData2;
					break;

				case 0x01: // Mod wheel
					m_pDexed->setModWheel(nData2);
					m_pDexed->ControllersRefresh();
					break;

				case 0x02: // Breath controller
					m_pDexed->setBreathController(nData2);
					m_pDexed->ControllersRefresh();
					break;

				case 0x04: // Foot controller
					m_pDexed->setFootController(nData2);
					m_pDexed->ControllersRefresh();
					break;

				case 0x05: // Portamento time
					m_pDexed->setPortamentoTime(nData2);
					break;

				case 0x07: // Channel volume
					m_nChannelVolume = nData2 / 127.0f;
					break;

				case 0x0B: // Expression
					m_nExpression = nData2 / 127.0f;
					break;

				case 0x40: // Sustain
					m_pDexed->setSustain(nData2 >= 64);
					break;

				case 0x41: // Portamento on/off
					m_pDexed->setPortamentoMode(nData2 >= 64);
					break;

				case 0x42: // Sostenuto
					m_pDexed->setSostenuto(nData2 >= 64);
					break;

				case 0x47: // Filter resonance
					m_pDexed->setFilterResonance(nData2 / 127.0f);
					break;

				case 0x4A: // Filter cutoff
					m_pDexed->setFilterCutoff(nData2 / 127.0f);
					break;

				case 0x78: // All sound off
					m_pDexed->panic();
					break;

				case 0x79: // Reset all controllers
					m_pDexed->resetControllers();
					m_nExpression = 1.0f;
					break;

				case 0x7B: // All notes off
					m_pDexed->notesOff();
					break;

				default:
					break;
			}
			break;

		case 0xC0:
		{
			// Program change selects a voice; programs 32-127 reach the following banks.
			// Bank select: MSB * 128 + LSB (either one alone works for up to 128 banks)
			const size_t nBank = m_nBankSelectMSB * 128u + m_nBankSelectLSB + nData1 / VoicesPerBank;
			m_Lock.Release();
			SelectVoice(nBank, nData1 % VoicesPerBank);
			m_Lock.Acquire();
			bReportStatus = true;
			break;
		}

		case 0xD0: // Channel aftertouch
			m_pDexed->setAftertouch(nData1);
			m_pDexed->ControllersRefresh();
			break;

		case 0xE0: // Pitch bend
			m_pDexed->setPitchbend(nData1, nData2);
			break;

		default:
			break;
	}
	m_Lock.Release();

	if (bReportStatus)
		ReportStatus();

	CSynthBase::HandleMIDIShortMessage(nMessage);
}

void CDexedSynth::HandleMIDISysExMessage(const u8* pData, size_t nSize)
{
	// Yamaha DX7 SysEx only: parameter change (7), single voice (163) or 32 voice bank (4104).
	// checkSystemExclusive() reads the bulk checksum at a fixed offset, so filter by size first.
	if ((nSize != 7 && nSize != 163 && nSize != BankFileSize) || pData[0] != 0xF0 || pData[1] != 0x43)
		return;

	const int16_t nResult = m_pDexed->checkSystemExclusive(pData, static_cast<uint16_t>(nSize));

	if (nResult == 100)
	{
		// Single voice (VCED, unpacked 155 bytes)
		u8 Voice[156];
		memcpy(Voice, pData + BankHeaderSize, 155);
		Voice[155] = 0x3F;

		m_Lock.Acquire();
		m_pDexed->LoadVoice(Voice);
		m_pDexed->setOPAll(0x3F);
		m_pDexed->getName(m_VoiceName);
		m_Lock.Release();

		LOGNOTE("SysEx voice '%s' loaded", m_VoiceName);
		ReportStatus();
	}
	else if (nResult == 200)
	{
		// 32 voice bank (VMEM, packed): becomes the extra "SysEx" bank
		TBank& Bank = m_pBanks[MaxBanks];
		snprintf(Bank.Name, sizeof(Bank.Name), "SysEx");
		memcpy(Bank.Data, pData + BankHeaderSize, BankDataSize);
		m_bSysExBank = true;

		SelectVoice(m_nBanks, 0);
		LOGNOTE("SysEx bank loaded");
		ReportStatus();
	}
	else if (nResult >= 300)
	{
		// Voice parameter change (already applied by Synth_Dexed); name may have changed
		m_Lock.Acquire();
		m_pDexed->getName(m_VoiceName);
		m_Lock.Release();
	}
	else if (nResult < 0)
		LOGNOTE("SysEx ignored (%d)", nResult);
}

bool CDexedSynth::IsActive()
{
	m_Lock.Acquire();
	const bool bActive = m_pDexed->getNumNotesPlaying() > 0 || m_nSilentBlocks < SilentBlocksBeforeInactive;
	m_Lock.Release();

	return bActive;
}

void CDexedSynth::AllSoundOff()
{
	m_Lock.Acquire();
	m_pDexed->panic();
	m_Lock.Release();

	CSynthBase::AllSoundOff();
}

void CDexedSynth::SetMasterVolume(u8 nVolume)
{
	m_Lock.Acquire();
	m_nVolume = Utility::Clamp(nVolume, static_cast<u8>(0), static_cast<u8>(100)) / 100.0f;
	m_Lock.Release();
}

void CDexedSynth::RenderBlock()
{
	m_pDexed->getSamples(m_Buffer, BlockFrames);

	const float nGain = m_nGain * m_nVolume * m_nChannelVolume * m_nExpression;
	float nPeak = 0.0f;
	for (size_t i = 0; i < BlockFrames; ++i)
	{
		float nSample = m_Buffer[i] * nGain;
		nPeak = Utility::Max(nPeak, std::fabs(nSample));
		m_Buffer[i] = SoftLimit(nSample);
	}

	if (nPeak > SilenceThreshold)
		m_nSilentBlocks = 0;
	else if (m_nSilentBlocks < SilentBlocksBeforeInactive)
		++m_nSilentBlocks;
}

size_t CDexedSynth::Render(float* pOutBuffer, size_t nFrames)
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

		// Mono engine: same signal on both channels
		const size_t nCount = Utility::Min(nFrames - nWritten, BlockFrames - m_nBlockOffset);
		for (size_t i = 0; i < nCount; ++i)
		{
			const float nSample = m_Buffer[m_nBlockOffset + i];
			pOutBuffer[(nWritten + i) * 2] = nSample;
			pOutBuffer[(nWritten + i) * 2 + 1] = nSample;
		}

		nWritten += nCount;
		m_nBlockOffset += nCount;
	}

	m_Lock.Release();
	return nFrames;
}

size_t CDexedSynth::Render(s16* pOutBuffer, size_t nFrames)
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

void CDexedSynth::ReportStatus() const
{
	if (!m_pUI)
		return;

	char Text[24];
	if (m_nBanks > 0 || m_bSysExBank)
		snprintf(Text, sizeof(Text), "%03d:%02d %.10s", static_cast<int>(m_nCurrentBank + 1), m_nCurrentVoice + 1, m_VoiceName);
	else
		snprintf(Text, sizeof(Text), "DX7 %.10s", m_VoiceName);
	m_pUI->ShowSystemMessage(Text);
}

void CDexedSynth::UpdateLCD(CLCD& LCD, unsigned int nTicks)
{
	// Single part: show the level of the active MIDI channel(s) as one wide bar plus the voice name
	float ChannelLevels[16], PeakLevels[16];
	m_MIDIMonitor.GetChannelLevels(nTicks, ChannelLevels, PeakLevels, 0);

	float nLevel = 0.0f, nPeak = 0.0f;
	for (u8 i = 0; i < 16; ++i)
	{
		nLevel = Utility::Max(nLevel, ChannelLevels[i]);
		nPeak = Utility::Max(nPeak, PeakLevels[i]);
	}

	char Text[24];
	const char* pBankName = (m_bSysExBank && m_nCurrentBank == m_nBanks) ? "SysEx" : (m_nBanks ? m_pBanks[m_nCurrentBank].Name : "built-in");

	if (LCD.GetType() == CLCD::TType::Graphical)
	{
		snprintf(Text, sizeof(Text), "%02d %.10s", m_nCurrentVoice + 1, m_VoiceName);
		LCD.Print(Text, 0, 0, true, false);
		// Two text rows (16px each) fill a 128x32 display; keep the right 8px free
		snprintf(Text, sizeof(Text), "%.19s", pBankName);
		LCD.Print(Text, 0, 1, true, false);

		// Vertical level meter at the right edge (with peak marker)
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
		snprintf(Text, sizeof(Text), "%02d %-10.10s", m_nCurrentVoice + 1, m_VoiceName);
		LCD.Print(Text, 0, LCD.Height() - 1, true, false);
	}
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

// ACRSynth: varianta = banka (soubory .syx v SD:dexed, případně banka ze SysEx),
// preset = hlas 1-32 aktuální banky
size_t CDexedSynth::GetVariantCount() const
{
	return m_nBanks + (m_bSysExBank ? 1 : 0);
}

size_t CDexedSynth::GetVariantIndex() const
{
	return m_nCurrentBank;
}

void CDexedSynth::GetVariantName(char* pBuffer, size_t nSize) const
{
	const char* pName = (m_bSysExBank && m_nCurrentBank == m_nBanks) ? "SysEx" : (m_nBanks ? m_pBanks[m_nCurrentBank].Name : "built-in");
	CopyDisplayName(pBuffer, nSize, pName);
}

bool CDexedSynth::SetVariant(size_t nIndex)
{
	if (nIndex >= GetVariantCount())
		return false;

	// Hlas zůstává stejný, mění se jen banka (jako NextBank)
	SelectVoice(nIndex, m_nCurrentVoice);
	return true;
}

size_t CDexedSynth::GetPresetCount() const
{
	// Bez bank hraje jen vestavěný hlas, není z čeho vybírat
	if (GetVariantCount() == 0)
		return 0;
	return VoicesPerBank;
}

size_t CDexedSynth::GetPresetIndex() const
{
	return m_nCurrentVoice;
}

void CDexedSynth::GetPresetName(char* pBuffer, size_t nSize) const
{
	// Kopie názvu hlasu (10 znaků z dat hlasu); m_VoiceName se mění jen při výběru hlasu
	char Name[sizeof(m_VoiceName)];
	memcpy(Name, m_VoiceName, sizeof(Name));
	Name[sizeof(Name) - 1] = '\0';
	CopyDisplayName(pBuffer, nSize, Name);
}

bool CDexedSynth::SetPreset(size_t nIndex)
{
	if (nIndex >= GetPresetCount())
		return false;

	SelectVoice(m_nCurrentBank, static_cast<u8>(nIndex));
	return true;
}
