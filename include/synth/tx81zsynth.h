//
// tx81zsynth.h
//
// mt32-pi - A baremetal MIDI synthesizer for Raspberry Pi
// Copyright (C) 2020-2023 Dale Whinham <daleyo@gmail.com>
//
// ACRSynth: TX81Z engine – Yamaha 4-operator FM (TX81Z / DX11 on YM2414 OPZ,
// FB-01 on YM2164 OPP; ymfm emulation) with SysEx voice banks (CTX81ZCore).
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

#ifndef _tx81zsynth_h
#define _tx81zsynth_h

#include <circle/types.h>

#include "synth/synthbase.h"
#include "synth/tx81z/tx81zvoice.h"

class CTX81ZCore;

class CTX81ZSynth : public CSynthBase
{
public:
	CTX81ZSynth(unsigned nSampleRate);
	virtual ~CTX81ZSynth() override;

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

	// CSynthBase: varianta = banka (vestavěné TX81Z a FB-01, soubory SD:tx81z/*.syx,
	// banka ze SysEx), preset = hlas banky
	virtual size_t GetVariantCount() const override;
	virtual size_t GetVariantIndex() const override;
	virtual void GetVariantName(char* pBuffer, size_t nSize) const override;
	virtual bool SetVariant(size_t nIndex) override;

	virtual size_t GetPresetCount() const override;
	virtual size_t GetPresetIndex() const override;
	virtual void GetPresetName(char* pBuffer, size_t nSize) const override;
	virtual bool SetPreset(size_t nIndex) override;

private:
	struct TBank
	{
		char Name[24];
		TTX81ZChip Chip;
		size_t nVoices;
		TTX81ZVoice Voices[TX81ZBank::MaxVoices];
	};

	static constexpr size_t MaxFileBanks = 32;
	static constexpr size_t MaxBanks = MaxFileBanks + 3; // 2 vestavěné + soubory + SysEx

	void ScanBanks();
	bool SelectVoice(size_t nBank, size_t nVoice);

	CTX81ZCore* m_pCore;
	TBank* m_pBanks;
	size_t m_nBanks;      // vestavěné + soubory
	bool m_bSysExBank;    // poslední slot = banka / hlas ze SysEx
	size_t m_nCurrentBank;
	size_t m_nCurrentVoice;
	TTX81ZVoice m_PendingAced; // ACED přijaté před VCED (TX81Z posílá ACED první)
	bool m_bPendingAced;

	float m_nGain;
	float m_nVolume;
	unsigned m_nSilentFrames;

	// Zátěž: doba Render() za 10 s výstupu, zapsaná do logu z UpdateLCD
	unsigned m_nLoadMicros;
	unsigned m_nLoadFrames;
	unsigned m_nMaxLoadPercent;
	volatile bool m_bLoadReport;
	unsigned m_nReportLoad;
	unsigned m_nReportMaxLoad;
};

#endif
