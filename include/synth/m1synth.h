//
// m1synth.h
//
// mt32-pi - A baremetal MIDI synthesizer for Raspberry Pi
// Copyright (C) 2020-2023 Dale Whinham <daleyo@gmail.com>
//
// ACRSynth: M1 engine – Korg M1 (1988, AI synthesis: PCM multisounds, digital
// filter and amplifier, two effects, programs and combinations), native engine
// PicoFaceM1 by Michi71 over the user's M1 ROM set (m1/m1rom.bin, converted by
// tools/m1_extract/m1_make_sd.py). Variant = bank (factory preload or a .syx
// dump in m1/), preset = program 0-99 or combination 0-99.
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

#ifndef _m1synth_h
#define _m1synth_h

#include <circle/types.h>

#include <string>
#include <vector>

#include "synth/synthbase.h"

class CM1Core;
class CM1Rom;

class CM1Synth : public CSynthBase
{
public:
	CM1Synth(unsigned nSampleRate);
	virtual ~CM1Synth() override;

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

	// CSynthBase: varianta = banka (tovární / .syx), preset = program nebo kombinace
	virtual size_t GetVariantCount() const override;
	virtual size_t GetVariantIndex() const override;
	virtual void GetVariantName(char* pBuffer, size_t nSize) const override;
	virtual bool SetVariant(size_t nIndex) override;

	virtual size_t GetPresetCount() const override;
	virtual size_t GetPresetIndex() const override;
	virtual void GetPresetName(char* pBuffer, size_t nSize) const override;
	virtual bool SetPreset(size_t nIndex) override;

private:
	bool LoadBank(size_t nIndex);

	CM1Rom* m_pRom;
	CM1Core* m_pCore;

	std::string m_Directory;
	// Banky: 0 = Factory (preload z m1rom.bin), dál soubory .syx ze složky
	std::vector<std::string> m_Banks;
	size_t m_nBank;

	float m_nGain;
	float m_nVolume;
	unsigned int m_nSilentFrames;

	// Zátěž: doba Render() za 10 s výstupu, zapsaná do logu z UpdateLCD
	unsigned m_nLoadMicros;
	unsigned m_nLoadFrames;
	unsigned m_nMaxLoadPercent;
	volatile bool m_bLoadReport;
	unsigned m_nReportLoad;
	unsigned m_nReportMaxLoad;
};

#endif
