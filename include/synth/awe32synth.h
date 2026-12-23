//
// awe32synth.h
//
// mt32-pi - A baremetal MIDI synthesizer for Raspberry Pi
// Copyright (C) 2020-2023 Dale Whinham <daleyo@gmail.com>
//
// ACRSynth: AWE32 engine – Creative Sound Blaster AWE32 / AWE64 (E-mu EMU8000
// from 86Box) as a General MIDI module. The chip plays SoundFont 2 banks from
// the SD card folder [awe32] path: banks with their own samples are loaded into
// the chip RAM (up to 28 MB as on the card), banks with ROM samples (SYNTHGM.SF2
// of the AWE32 driver) need the 1 MB GM ROM AWE32.RAW in the same folder.
// Variant = SoundFont bank, preset = GM program on MIDI channel 1.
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

#ifndef _awe32synth_h
#define _awe32synth_h

#include <circle/types.h>

#include "synth/synthbase.h"

class CAwe32Core;
class CSf2Bank;

class CAwe32Synth : public CSynthBase
{
public:
	CAwe32Synth(unsigned nSampleRate);
	virtual ~CAwe32Synth() override;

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

	// CSynthBase: varianta = banka SoundFont, preset = GM program na kanálu 1
	virtual size_t GetVariantCount() const override;
	virtual size_t GetVariantIndex() const override;
	virtual void GetVariantName(char* pBuffer, size_t nSize) const override;
	virtual bool SetVariant(size_t nIndex) override;

	// Chybějící volitelná ROM (OLED, info displej)
	virtual const char* GetOptionalRomNote(const char*& pNeed) const override;

	virtual size_t GetPresetCount() const override;
	virtual size_t GetPresetIndex() const override;
	virtual void GetPresetName(char* pBuffer, size_t nSize) const override;
	virtual bool SetPreset(size_t nIndex) override;

private:
	static constexpr size_t MaxBanks = 16;

	bool LoadRom();
	bool LoadBank(size_t nIndex);

	CAwe32Core* m_pCore;
	CSf2Bank* m_pBank;

	char m_Directory[64];
	char m_BankFiles[MaxBanks][32];
	size_t m_nBanks;
	size_t m_nBank;

	float m_nGain;
	float m_nVolume;
	unsigned int m_nSilentFrames;

	// Program na kanálu 1 (sledovaný z MIDI)
	volatile u8 m_nProgram;

	// Zátěž: doba Render() za 10 s výstupu, zapsaná do logu z UpdateLCD
	unsigned m_nLoadMicros;
	unsigned m_nLoadFrames;
	unsigned m_nMaxLoadPercent;
	volatile bool m_bLoadReport;
	unsigned m_nReportLoad;
	unsigned m_nReportMaxLoad;
};

#endif
