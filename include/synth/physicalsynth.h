//
// physicalsynth.h
//
// mt32-pi - A baremetal MIDI synthesizer for Raspberry Pi
// Copyright (C) 2020-2023 Dale Whinham <daleyo@gmail.com>
//
// ACRSynth: physical modelling engine (bowed / blown / struck / plucked
// resonators) based on Elements and Rings by Mutable Instruments
// (https://github.com/pichenettes/eurorack, MIT licence), with the Warps
// meta-modulator and the Tides 2 slope generator as playable modules.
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

#ifndef _physicalsynth_h
#define _physicalsynth_h

#include <circle/types.h>

#include "synth/synthbase.h"

class CPhysicalCore;

class CPhysicalSynth : public CSynthBase
{
public:
	CPhysicalSynth(unsigned nSampleRate);
	virtual ~CPhysicalSynth() override;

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

	// ACRSynth: výběr varianty / presetu tlačítky hatu (viz CSynthBase);
	// varianta = modul (Elements, Rings, Warps, Tides), preset = model modulu
	virtual size_t GetVariantCount() const override;
	virtual size_t GetVariantIndex() const override;
	virtual void GetVariantName(char* pBuffer, size_t nSize) const override;
	virtual bool SetVariant(size_t nIndex) override;
	virtual size_t GetPresetCount() const override;
	virtual size_t GetPresetIndex() const override;
	virtual void GetPresetName(char* pBuffer, size_t nSize) const override;
	virtual bool SetPreset(size_t nIndex) override;

	// ACRSynth: profil knobů a táhel podle modulu (CControllerMap, CPhysicalCore::TModule)
	virtual int GetControllerProfile() const override;

	// Select next model (front panel button)
	void NextModel();

private:
	CPhysicalCore* m_pCore;

	float m_nGain;
	float m_nVolume;
	unsigned int m_nSilentFrames;

	// Render time statistics, logged every few seconds while playing (CPU load on the board)
	unsigned m_nLoadMicros;
	unsigned m_nLoadFrames;
	unsigned m_nMaxLoadPercent;
	// Last complete measurement, logged from UpdateLCD (not from the audio core)
	volatile bool m_bLoadReport;
	unsigned m_nReportLoad, m_nReportMaxLoad, m_nReportModel, m_nReportVoices;
};

#endif
