//
// prophetvssynth.h
//
// mt32-pi - A baremetal MIDI synthesizer for Raspberry Pi
// Copyright (C) 2020-2023 Dale Whinham <daleyo@gmail.com>
//
// ACRSynth: Prophet VS – instrument of the Pico engine (CPicoSynth): Sequential
// Prophet VS (1986, vector synthesis: four wavetable oscillators mixed by a
// joystick and a five-point envelope, CEM3379 low-pass, chorus), native engine
// PicoFaceVS by Michi71 driven by CProphetVSCore. Needs no ROM. Variant = bank
// (own programs or a VS .syx dump in prophetvs/), preset = program.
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

#ifndef _prophetvssynth_h
#define _prophetvssynth_h

#include <circle/types.h>

#include <string>
#include <vector>

#include "synth/synthbase.h"

class CProphetVSCore;

class CProphetVSSynth : public CSynthBase
{
public:
	CProphetVSSynth(unsigned nSampleRate);
	virtual ~CProphetVSSynth() override;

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

	// CSynthBase: varianta = banka (vlastní / .syx), preset = program VS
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

	CProphetVSCore* m_pCore;

	std::string m_Directory;
	// Banky: 0 = vlastní programy ACRSynth, dál soubory .syx ze složky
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
