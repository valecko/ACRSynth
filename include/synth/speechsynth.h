//
// speechsynth.h
//
// mt32-pi - A baremetal MIDI synthesizer for Raspberry Pi
// Copyright (C) 2020-2023 Dale Whinham <daleyo@gmail.com>
//
// ACRSynth: Speech engine – speech chips (SP0256-AL2, Votrax SC-01A, TMS5220,
// TMS5100, MEA 8000; ports of MAME via ACRComp) singing a phrase from MIDI:
// each note sings the next syllable at the note's pitch. Variant = chip,
// preset = phrase (SAM phonemes); SysEx F0 7D 20 <phonemes> F7 sets own text.
// See src/synth/speech/ and docs/README_SPEECH.md.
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

#ifndef _speechsynth_h
#define _speechsynth_h

#include <circle/types.h>

#include <vector>

#include "synth/synthbase.h"

class CSpeechCore;

class CSpeechSynth : public CSynthBase
{
public:
	CSpeechSynth(unsigned nSampleRate);
	virtual ~CSpeechSynth() override;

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

	// CSynthBase: varianta = čip (jen dostupné), preset = věta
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
	bool LoadRom(const char* pDirectory, const char* pFile, size_t nSize, u32 nCRC, int nChip);

	CSpeechCore* m_pCore;
	std::vector<int> m_Variants;   // dostupné čipy (CSpeechCore::TChip)
	size_t m_nVariant;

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
