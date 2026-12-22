//
// gussynth.h
//
// mt32-pi - A baremetal MIDI synthesizer for Raspberry Pi
// Copyright (C) 2020-2023 Dale Whinham <daleyo@gmail.com>
//
// ACRSynth: GUS engine – Gravis UltraSound (GF1 chip from 86Box) as a General
// MIDI module like the Gravis driver: GUS patches (.pat) listed in a patch set
// config (TiMidity .cfg such as freepats.cfg, or ultrasnd.ini of the Gravis
// driver) in the SD card folder [gus] path are loaded into the 1 MB card RAM
// when needed. Variant = patch set (config file) on the GF1, then the same
// sets on the InterWave (GUS PnP chip in enhanced mode, "IW <set>"), preset =
// GM program on MIDI channel 1.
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

#ifndef _gussynth_h
#define _gussynth_h

#include <circle/types.h>

#include "synth/synthbase.h"

class CGusCore;
class CGusPatchSet;

class CGusSynth : public CSynthBase
{
public:
	CGusSynth(unsigned nSampleRate);
	virtual ~CGusSynth() override;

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

	// CSynthBase: varianta = sada patchů (konfigurační soubor) s čipem GF1, za nimi
	// tytéž sady s InterWave; preset = GM program na kanálu 1
	virtual size_t GetVariantCount() const override;
	virtual size_t GetVariantIndex() const override;
	virtual void GetVariantName(char* pBuffer, size_t nSize) const override;
	virtual bool SetVariant(size_t nIndex) override;

	virtual size_t GetPresetCount() const override;
	virtual size_t GetPresetIndex() const override;
	virtual void GetPresetName(char* pBuffer, size_t nSize) const override;
	virtual bool SetPreset(size_t nIndex) override;

private:
	static constexpr size_t MaxSets = 16;

	bool LoadSet(size_t nIndex);
	void SetChip(bool bInterWave);

	CGusCore* m_pCore;
	CGusPatchSet* m_pSet;

	char m_Directory[64];
	char m_SetFiles[MaxSets][32];
	size_t m_nSets;
	size_t m_nSet;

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
