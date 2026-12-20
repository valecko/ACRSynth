//
// midiverbsynth.h
//
// mt32-pi - A baremetal MIDI synthesizer for Raspberry Pi
// Copyright (C) 2020-2023 Dale Whinham <daleyo@gmail.com>
//
// ACRSynth: MIDIverb engine – the Alesis MIDIverb (1986) digital reverb/delay
// (discrete-logic DSP and analog path ported from MAME, no 80C31 firmware)
// fed by a small built-in synth played over MIDI. The DSP microcode ROMs are
// loaded from the SD card ([midiverb] path). Variant = ROM set (MIDIverb,
// MIDIFEX), preset = effect program 1-63, see
// include/synth/midiverb/midiverbcore.h.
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

#ifndef _midiverbsynth_h
#define _midiverbsynth_h

#include <circle/types.h>

#include "synth/synthbase.h"

class CMidiverbCore;

class CMidiverbSynth : public CSynthBase
{
public:
	CMidiverbSynth(unsigned nSampleRate);
	virtual ~CMidiverbSynth() override;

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

	// CSynthBase: varianta = sada ROM (MIDIverb, MIDIFEX), preset = program 1–63
	virtual size_t GetVariantCount() const override;
	virtual size_t GetVariantIndex() const override;
	virtual void GetVariantName(char* pBuffer, size_t nSize) const override;
	virtual bool SetVariant(size_t nIndex) override;

	virtual size_t GetPresetCount() const override;
	virtual size_t GetPresetIndex() const override;
	virtual void GetPresetName(char* pBuffer, size_t nSize) const override;
	virtual bool SetPreset(size_t nIndex) override;

private:
	static constexpr unsigned MaxSets = 2;

	struct TRomSet
	{
		const char* pName;
		const char* pKey;
		u8* pMicrocode;  // 16 KB
	};

	bool LoadRom(const char* pDirectory, unsigned nRom);

	CMidiverbCore* m_pCore;
	TRomSet m_Sets[MaxSets];
	unsigned m_nSetCount;
	unsigned m_nSet;

	float m_nGain;
	float m_nVolume;
	unsigned int m_nSilentFrames;
	volatile float m_nInputPeak;  // vstup ADC (V), pro indikátor přebuzení

	// Zátěž: doba Render() za 10 s výstupu, zapsaná do logu z UpdateLCD
	unsigned m_nLoadMicros;
	unsigned m_nLoadFrames;
	unsigned m_nMaxLoadPercent;
	volatile bool m_bLoadReport;
	unsigned m_nReportLoad;
	unsigned m_nReportMaxLoad;
};

#endif
