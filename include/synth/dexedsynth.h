//
// dexedsynth.h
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

#ifndef _dexedsynth_h
#define _dexedsynth_h

#include <circle/types.h>

#include "synth/synthbase.h"

class CDexedEngine;

class CDexedSynth : public CSynthBase
{
public:
	CDexedSynth(unsigned nSampleRate);
	virtual ~CDexedSynth() override;

	// CSynthBase
	virtual bool Initialize() override;
	virtual void HandleMIDIShortMessage(u32 nMessage) override;
	virtual void HandleMIDISysExMessage(const u8* pData, size_t nSize) override;
	virtual bool IsActive() override;
	virtual void AllSoundOff() override;
	virtual void SetMasterVolume(u8 nVolume) override;
	virtual size_t Render(s16* pOutBuffer, size_t nFrames) override;
	virtual size_t Render(float* pOutBuffer, size_t nFrames) override;
	virtual void ReportStatus() const override;
	virtual void UpdateLCD(CLCD& LCD, unsigned int nTicks) override;

	// ACRSynth: výběr varianty / presetu tlačítky hatu (viz CSynthBase)
	virtual size_t GetVariantCount() const override;
	virtual size_t GetVariantIndex() const override;
	virtual void GetVariantName(char* pBuffer, size_t nSize) const override;
	virtual bool SetVariant(size_t nIndex) override;
	virtual size_t GetPresetCount() const override;
	virtual size_t GetPresetIndex() const override;
	virtual void GetPresetName(char* pBuffer, size_t nSize) const override;
	virtual bool SetPreset(size_t nIndex) override;

	// Select next bank of voices (front panel button)
	void NextBank();

private:
	// Synth_Dexed renders in multiples of 64 frames (_N_)
	static constexpr size_t BlockFrames = 128;

	// DX7 bank: 32 voices in packed (VMEM) format, 128 bytes each
	static constexpr size_t VoicesPerBank = 32;
	static constexpr size_t PackedVoiceSize = 128;
	static constexpr size_t BankDataSize = VoicesPerBank * PackedVoiceSize;
	static constexpr size_t MaxBanks = 128;

	struct TBank
	{
		char Name[24];
		u8 Data[BankDataSize];
	};

	void ScanBanks();
	bool LoadBankFile(const char* pPath, TBank& Bank);
	void SelectVoice(size_t nBank, u8 nVoice);
	void RenderBlock();

	CDexedEngine* m_pDexed;

	// Banks loaded from the SD card; the last slot holds a bank received via SysEx
	TBank* m_pBanks;
	size_t m_nBanks;
	bool m_bSysExBank;

	size_t m_nCurrentBank;
	u8 m_nCurrentVoice;
	u8 m_nBankSelectMSB;
	u8 m_nBankSelectLSB;
	char m_VoiceName[11];

	float m_Buffer[BlockFrames];
	size_t m_nBlockOffset;

	float m_nGain;
	float m_nVolume;
	float m_nExpression;
	float m_nChannelVolume;
	unsigned int m_nSilentBlocks;
};

#endif
