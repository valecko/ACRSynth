//
// cz101synth.h
//
// mt32-pi - A baremetal MIDI synthesizer for Raspberry Pi
// Copyright (C) 2020-2023 Dale Whinham <daleyo@gmail.com>
//
// ACRSynth: CZ-101 engine – Casio phase distortion (CZ-101 / CZ-1000 / CZ-230S)
// on a port of the MAME uPD933 emulation with an own MIDI layer instead of the
// CZ firmware (CCZ101Core) and CZ SysEx tone banks.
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

#ifndef _cz101synth_h
#define _cz101synth_h

#include <circle/types.h>

#include "synth/cz101/cz101voice.h"
#include "synth/synthbase.h"

class CCZ101Core;

class CCZ101Synth : public CSynthBase
{
public:
	CCZ101Synth(unsigned nSampleRate);
	virtual ~CCZ101Synth() override;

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

	// CSynthBase: varianta = banka (vestavěné tóny, soubory SD:cz101/*.syx, tóny ze
	// SysEx), preset = tón banky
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
		size_t nTones;
		TCZ101Tone Tones[CZ101Tone::MaxTones];
	};

	static constexpr size_t MaxFileBanks = 32;
	static constexpr size_t MaxBanks = MaxFileBanks + 2; // vestavěná + soubory + SysEx

	void ScanBanks();
	bool SelectTone(size_t nBank, size_t nTone);

	CCZ101Core* m_pCore;
	TBank* m_pBanks;
	size_t m_nBanks;   // vestavěná + soubory
	bool m_bSysExBank; // poslední slot = tóny ze SysEx
	size_t m_nCurrentBank;
	size_t m_nCurrentTone;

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
