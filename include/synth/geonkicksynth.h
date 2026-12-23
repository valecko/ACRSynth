//
// geonkicksynth.h
//
// mt32-pi - A baremetal MIDI synthesizer for Raspberry Pi
// Copyright (C) 2020-2023 Dale Whinham <daleyo@gmail.com>
//
// ACRSynth: Geonkick engine – percussion synthesis (kick, snare, hi-hat, toms,
// percussion) with the DSP of Geonkick (Iurie Nistor, GPLv3+), no ROMs.
// Variant = kit (built-in kits from the Geonkick presets), preset = percussion
// of the kit that the knobs edit. See include/synth/geonkick/geonkickcore.h.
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

#ifndef _geonkicksynth_h
#define _geonkicksynth_h

#include <circle/spinlock.h>
#include <circle/types.h>

#include "synth/geonkick/geonkickcore.h"
#include "synth/synthbase.h"

class CGeonkickSynth : public CSynthBase
{
public:
	CGeonkickSynth(unsigned nSampleRate);
	virtual ~CGeonkickSynth() override;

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

	// CSynthBase: varianta = kit, preset = nástroj kitu (na něj působí knoby)
	virtual size_t GetVariantCount() const override;
	virtual size_t GetVariantIndex() const override;
	virtual void GetVariantName(char* pBuffer, size_t nSize) const override;
	virtual bool SetVariant(size_t nIndex) override;

	virtual size_t GetPresetCount() const override;
	virtual size_t GetPresetIndex() const override;
	virtual void GetPresetName(char* pBuffer, size_t nSize) const override;
	virtual bool SetPreset(size_t nIndex) override;

private:
	// Render kitu (mimo audio zámek) a výměna banky; vyrenderované kity zůstávají v paměti
	bool LoadKit(unsigned nKit);

	CGeonkickCore* m_pCore;
	CSpinLock m_RenderLock;
	CGeonkickCore::TBank* m_pCache[16];
	unsigned m_nWantedKit;		// kit z konfigurace / poslední volba (render až při použití)
	volatile bool m_bRendering;

	float m_nGain;
	float m_nVolume;
	unsigned int m_nSilentFrames;

	// Zátěž: doba Render() za 10 s se znějícími hlasy, zapsaná do logu z UpdateLCD
	unsigned m_nLoadMicros;
	unsigned m_nLoadFrames;
	unsigned m_nMaxLoadPercent;
	volatile bool m_bLoadReport;
	unsigned m_nReportLoad;
	unsigned m_nReportMaxLoad;
	unsigned m_nLastRenderMillis;
	volatile bool m_bRenderReport;
};

#endif
