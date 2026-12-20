//
// mks20synth.h
//
// mt32-pi - A baremetal MIDI synthesizer for Raspberry Pi
// Copyright (C) 2020-2023 Dale Whinham <daleyo@gmail.com>
//
// ACRSynth: MKS-20 engine – Roland MKS-20 / RD-1000 and Rhodes MK-80 SA piano
// emulated by librdpiano (giulioz/rdpiano) from the original ROMs. Variant =
// model whose ROMs are in [mks20] path, preset = tone (8 per model).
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

#ifndef _mks20synth_h
#define _mks20synth_h

#include <circle/types.h>

#include <string>

#include "synth/mks20/mks20core.h"
#include "synth/synthbase.h"

class CMKS20Synth : public CSynthBase
{
public:
	CMKS20Synth(unsigned nSampleRate);
	virtual ~CMKS20Synth() override;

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

	// CSynthBase: varianta = model (podle ROM na SD kartě), preset = zvuk
	virtual size_t GetVariantCount() const override;
	virtual size_t GetVariantIndex() const override;
	virtual void GetVariantName(char* pBuffer, size_t nSize) const override;
	virtual bool SetVariant(size_t nIndex) override;

	virtual size_t GetPresetCount() const override;
	virtual size_t GetPresetIndex() const override;
	virtual void GetPresetName(char* pBuffer, size_t nSize) const override;
	virtual bool SetPreset(size_t nIndex) override;

private:
	static bool ReadRom(const char* pName, uint8_t* pBuffer, size_t nSize, void* pContext);

	CMKS20Core* m_pCore;
	// Sady ROM nalezených modelů (nullptr = model nemá ROM)
	CMKS20RomSet* m_pRomSets[CMKS20Core::ModelCount];
	CMKS20Core::TModel m_Models[CMKS20Core::ModelCount];
	size_t m_nModels;
	size_t m_nModel;

	std::string m_Directory;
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
