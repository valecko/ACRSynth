//
// adpcmsynth.h
//
// mt32-pi - A baremetal MIDI synthesizer for Raspberry Pi
// Copyright (C) 2020-2023 Dale Whinham <daleyo@gmail.com>
//
// ACRSynth: ADPCM engine – an arcade lo-fi sampler on ADPCM / PCM sample chips
// ported from MAME (OKI MSM6295, NEC uPD7759, OKI MSM5205 / MSM6258, Yamaha
// YMZ280B, Konami K053260, Sega PCM). Variant = ROM set (subfolder of
// [adpcm] path), preset = note map. See include/synth/adpcm/adpcmcore.h.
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

#ifndef _adpcmsynth_h
#define _adpcmsynth_h

#include <circle/types.h>

#include <string>
#include <vector>

#include "synth/synthbase.h"

class CAdpcmCore;
class CAdpcmRomSet;

class CAdpcmSynth : public CSynthBase
{
public:
	CAdpcmSynth(unsigned nSampleRate);
	virtual ~CAdpcmSynth() override;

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

	// CSynthBase: varianta = sada ROM (podsložka [adpcm] path), preset = mapa not
	virtual size_t GetVariantCount() const override;
	virtual size_t GetVariantIndex() const override;
	virtual void GetVariantName(char* pBuffer, size_t nSize) const override;
	virtual bool SetVariant(size_t nIndex) override;

	virtual size_t GetPresetCount() const override;
	virtual size_t GetPresetIndex() const override;
	virtual void GetPresetName(char* pBuffer, size_t nSize) const override;
	virtual bool SetPreset(size_t nIndex) override;

private:
	bool LoadSet(size_t nIndex);

	CAdpcmCore* m_pCore;
	CAdpcmRomSet* m_pSet;
	std::string m_Directory;
	std::vector<std::string> m_Sets;
	size_t m_nVariant;

	float m_nGain;
	float m_nVolume;
	unsigned m_nSilentFrames;

	// Zátěž: doba Render() za 10 s hry, zapsaná do logu z UpdateLCD
	unsigned m_nLoadMicros;
	unsigned m_nLoadFrames;
	unsigned m_nMaxLoadPercent;
	volatile bool m_bLoadReport;
	unsigned m_nReportLoad;
	unsigned m_nReportMaxLoad;
};

#endif
