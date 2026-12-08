//
// sc55synth.h
//
// mt32-pi - A baremetal MIDI synthesizer for Raspberry Pi
// Copyright (C) 2020-2023 Dale Whinham <daleyo@gmail.com>
//
// ACRSynth: Roland SC-55 family engine (Nuked-SC55 emulator, GPL-2.0-or-later,
// user-provided ROMs): SC-55mk2, SC-55st, SC-55, CM-300/SCC-1, SC-155(mk2),
// SCB-55, RLP-3237 and JV-880.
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

#ifndef _sc55synth_h
#define _sc55synth_h

#include <circle/types.h>

#include "synth/sc55/sc55core.h"
#include "synth/synthbase.h"

class CSC55Synth : public CSynthBase
{
public:
	CSC55Synth(unsigned nSampleRate);
	virtual ~CSC55Synth() override;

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

	// CSynthBase: varianta = model (jen modely s kompletní sadou ROM), preset =
	// program na kanálu 1 (128 GS programů), u JV-880 vnitřní patch (64)
	virtual size_t GetVariantCount() const override;
	virtual size_t GetVariantIndex() const override;
	virtual void GetVariantName(char* pBuffer, size_t nSize) const override;
	virtual bool SetVariant(size_t nIndex) override;
	virtual size_t GetPresetCount() const override;
	virtual size_t GetPresetIndex() const override;
	virtual void GetPresetName(char* pBuffer, size_t nSize) const override;
	virtual bool SetPreset(size_t nIndex) override;

private:
	using TModel = CNukedSC55Core::TModel;
	static constexpr size_t ModelCount = static_cast<size_t>(TModel::Count);

	// Složka s ROM modelu (rom_path, u JV-880 i "SD:jv880"), nebo null
	const char* FindRomDirectory(TModel Model) const;
	bool StartModel(TModel Model);
	bool IsJV880() const { return m_Models[m_nModelIndex] == TModel::JV880; }

	CNukedSC55Core* m_pCore;

	float m_nGain;
	float m_nVolume;
	unsigned int m_nSilentFrames;

	char m_RomPath[64];

	// Modely s kompletními ROM (varianty) a vybraný model
	TModel m_Models[ModelCount];
	size_t m_nModels;
	volatile size_t m_nModelIndex;

	// Program na kanálu 1 (sledovaný z MIDI, jádro ho neumí přečíst)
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
