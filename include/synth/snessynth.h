//
// snessynth.h
//
// mt32-pi - A baremetal MIDI synthesizer for Raspberry Pi
// Copyright (C) 2020-2023 Dale Whinham <daleyo@gmail.com>
//
// ACRSynth: SNES engine – the Super Nintendo sound chip S-DSP (emulated by
// blargg's snes_spc 0.9.0 SPC_DSP, without the SPC700 CPU) played as a General
// MIDI module: 8 voices, BRR samples in 64 KB of ARAM, ADSR/GAIN envelopes,
// noise and the 8-tap FIR echo, 32 kHz. Variant = sample source: the built-in
// synthetic set or a SoundFont (*.sf2) from the [snes] folder or soundfonts/,
// converted to BRR so that the GM set fits into 64 KB. Preset = GM program on
// MIDI channel 1.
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

#ifndef _snessynth_h
#define _snessynth_h

#include <circle/types.h>

#include <string>
#include <vector>

#include "synth/synthbase.h"

class CSnesCore;
class CSnesBank;

class CSnesSynth : public CSynthBase
{
public:
	CSnesSynth(unsigned nSampleRate);
	virtual ~CSnesSynth() override;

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

	// CSynthBase: varianta = zdroj vzorků (vestavěná sada, SoundFonty), preset = program GM kanálu 1
	virtual size_t GetVariantCount() const override;
	virtual size_t GetVariantIndex() const override;
	virtual void GetVariantName(char* pBuffer, size_t nSize) const override;
	virtual bool SetVariant(size_t nIndex) override;

	virtual size_t GetPresetCount() const override;
	virtual size_t GetPresetIndex() const override;
	virtual void GetPresetName(char* pBuffer, size_t nSize) const override;
	virtual bool SetPreset(size_t nIndex) override;

private:
	bool LoadVariant(size_t nIndex);

	CSnesCore* m_pCore;
	CSnesBank* m_pBank;

	// Varianty: 0 = vestavěná sada, dál cesty k SoundFontům
	std::vector<std::string> m_Files;
	size_t m_nVariant;
	unsigned m_nEchoDelay;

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
