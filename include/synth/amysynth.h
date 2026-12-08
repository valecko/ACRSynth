//
// amysynth.h
//
// mt32-pi - A baremetal MIDI synthesizer for Raspberry Pi
// Copyright (C) 2020-2023 Dale Whinham <daleyo@gmail.com>
//
// ACRSynth: multitimbral engine based on AMY by Brian Whitman and Dan Ellis
// (https://github.com/shorepine/amy): Juno-6 patches on MIDI channel 1, DX7
// patches on channel 2, GM drums on channel 10.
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

#ifndef _amysynth_h
#define _amysynth_h

#include <circle/types.h>

#include "synth/synthbase.h"

class CAmyCore;

class CAmySynth : public CSynthBase
{
public:
	CAmySynth(unsigned nSampleRate);
	virtual ~CAmySynth() override;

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

	// ACRSynth: výběr varianty / presetu tlačítky hatu (viz CSynthBase)
	virtual size_t GetVariantCount() const override;
	virtual size_t GetVariantIndex() const override;
	virtual void GetVariantName(char* pBuffer, size_t nSize) const override;
	virtual bool SetVariant(size_t nIndex) override;
	virtual size_t GetPresetCount() const override;
	virtual size_t GetPresetIndex() const override;
	virtual void GetPresetName(char* pBuffer, size_t nSize) const override;
	virtual bool SetPreset(size_t nIndex) override;

private:
	// Sleduje banku (CC 0) a program change na kanálu 1 tak, jak je vyhodnotí AMY
	void TrackChannel1Message(u32 nMessage);

	CAmyCore* m_pCore;

	float m_nGain;
	float m_nVolume;
	unsigned int m_nSilentFrames;

	// Banka patche na kanálu 1 (0 = Juno-6, patche 0-127; 1 = DX7, 128-255) a
	// poslední CC 0 na kanálu 1 (-1 = zatím nepřišel, AMY pak zůstává v bance
	// aktuálního patche)
	volatile u8 m_nChannel1Bank;
	int m_nChannel1BankSelect;
};

#endif
