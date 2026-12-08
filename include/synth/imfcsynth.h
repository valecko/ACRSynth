//
// imfcsynth.h
//
// mt32-pi - A baremetal MIDI synthesizer for Raspberry Pi
// Copyright (C) 2020-2023 Dale Whinham <daleyo@gmail.com>
//
// ACRSynth: IBM Music Feature Card (Yamaha FB-01 core, the FM module of the
// Sierra games): firmware port from DOSBox Staging (GPL-2.0-or-later) and a
// YM2164 emulated by ymfm (BSD-3-Clause). No ROM needed.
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

#ifndef _imfcsynth_h
#define _imfcsynth_h

#include <circle/types.h>

#include "synth/synthbase.h"

class CImfcCore;

class CImfcSynth : public CSynthBase
{
public:
	CImfcSynth(unsigned nSampleRate);
	virtual ~CImfcSynth() override;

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

	// CSynthBase: varianta = banka hlasů (rom1-rom5, user 1-2), preset = hlas
	// banky (48); obojí platí pro nástroj 1 aktivní konfigurace
	virtual size_t GetVariantCount() const override;
	virtual size_t GetVariantIndex() const override;
	virtual void GetVariantName(char* pBuffer, size_t nSize) const override;
	virtual bool SetVariant(size_t nIndex) override;
	virtual size_t GetPresetCount() const override;
	virtual size_t GetPresetIndex() const override;
	virtual void GetPresetName(char* pBuffer, size_t nSize) const override;
	virtual bool SetPreset(size_t nIndex) override;

private:
	void SelectVoice(unsigned nBank, unsigned nVoice);

	CImfcCore* m_pCore;

	float m_nGain;
	float m_nVolume;
	unsigned int m_nSilentFrames;
};

#endif
