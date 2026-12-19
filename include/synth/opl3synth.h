//
// opl3synth.h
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

#ifndef _opl3synth_h
#define _opl3synth_h

#include <circle/types.h>

#include "synth/synthbase.h"

class COPLMidi;

class COPL3Synth : public CSynthBase
{
public:
	COPL3Synth(unsigned nSampleRate);
	virtual ~COPL3Synth() override;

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

	// Button 2: next bank (built-in DMXOPL3, then *.op2 files in SD:opl3 by name)
	void NextBank();

private:
	static constexpr size_t MaxBanks = 64;
	static constexpr size_t BankNameSize = 24;

	bool LoadBankFile(const char* pPath);
	void ScanBanks();
	bool SelectBank(size_t nBank);
	void GetBankName(char* pBuffer, size_t nSize) const;

	COPLMidi* m_pOPL;
	bool m_bCustomBank;

	// Bank 0 = built-in, 1..m_nBanks = files found in SD:opl3
	char (*m_pBankNames)[BankNameSize];
	size_t m_nBanks;
	size_t m_nCurrentBank;

	float m_nGain;
	float m_nVolume;
	unsigned int m_nSilentFrames;
};

#endif
