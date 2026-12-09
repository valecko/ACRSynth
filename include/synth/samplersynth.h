//
// samplersynth.h
//
// mt32-pi - A baremetal MIDI synthesizer for Raspberry Pi
// Copyright (C) 2020-2023 Dale Whinham <daleyo@gmail.com>
//
// ACRSynth: Sampler engine – plays Akai S1000/S3000 and E-mu EIII / EIV (EOS)
// CD and disk images straight from the SD card (folder [sampler] path).
// Variant = Akai volume / E-mu bank, preset = Akai program / E-mu preset.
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

#ifndef _samplersynth_h
#define _samplersynth_h

#include <circle/types.h>

#include "synth/synthbase.h"

// Knihovna obrazů a přehrávač: hlavičky jen v samplersynth.cpp
class CSamplerLibrary;
class CSamplerCore;
class CSamplerFatStorage;
struct TSamplerProgram;

class CSamplerSynth : public CSynthBase
{
public:
	CSamplerSynth(unsigned nSampleRate);
	virtual ~CSamplerSynth() override;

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

	// CSynthBase: varianta = svazek Akai / banka E-mu, preset = program
	virtual size_t GetVariantCount() const override;
	virtual size_t GetVariantIndex() const override;
	virtual void GetVariantName(char* pBuffer, size_t nSize) const override;
	virtual bool SetVariant(size_t nIndex) override;

	virtual size_t GetPresetCount() const override;
	virtual size_t GetPresetIndex() const override;
	virtual void GetPresetName(char* pBuffer, size_t nSize) const override;
	virtual bool SetPreset(size_t nIndex) override;

private:
	bool LoadPreset(size_t nIndex);

	CSamplerFatStorage* m_pStorage;
	CSamplerLibrary* m_pLibrary;
	CSamplerCore* m_pCore;
	TSamplerProgram* m_pProgram;

	float m_nGain;
	float m_nVolume;
	size_t m_nMaxBytes;
	unsigned m_nSilentFrames;
	size_t m_nPreset;
	const char* m_pLoadError; // poslední chyba načtení (OLED řádek 2), nullptr = OK

	// Zátěž: doba Render() za 10 s výstupu, zapsaná do logu z UpdateLCD
	unsigned m_nLoadMicros;
	unsigned m_nLoadFrames;
	unsigned m_nMaxLoadPercent;
	volatile bool m_bLoadReport;
	unsigned m_nReportLoad;
	unsigned m_nReportMaxLoad;
};

#endif
