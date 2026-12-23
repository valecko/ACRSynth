//
// juno60synth.h
//
// mt32-pi - A baremetal MIDI synthesizer for Raspberry Pi
// Copyright (C) 2020-2023 Dale Whinham <daleyo@gmail.com>
//
// ACRSynth: Juno-60 instrument of the Pico engine – Roland Juno-60 (1982),
// the Juno-6 with patch memory, played by PicoFaceJ6 (Michi71, GPLv3+; patch
// table and parameter scaling after junox, GPLv3). No ROM. Six voices as on
// the original, no variants, preset = one of the 56 factory patches.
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

#ifndef _juno60synth_h
#define _juno60synth_h

#include <circle/types.h>

#include "synth/synthbase.h"

class Juno;

class CJuno60Synth : public CSynthBase
{
public:
	CJuno60Synth(unsigned nSampleRate);
	virtual ~CJuno60Synth() override;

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

	// CSynthBase: bez variant, preset = tovární patch 11-78 (banka 1-7, číslo 1-8)
	virtual size_t GetVariantCount() const override { return 0; }
	virtual size_t GetVariantIndex() const override { return 0; }
	virtual void GetVariantName(char* pBuffer, size_t nSize) const override;
	virtual bool SetVariant(size_t nIndex) override { return nIndex == 0; }

	virtual size_t GetPresetCount() const override;
	virtual size_t GetPresetIndex() const override;
	virtual void GetPresetName(char* pBuffer, size_t nSize) const override;
	virtual bool SetPreset(size_t nIndex) override;

	// Pro testy
	unsigned GetActiveVoices() const;
	static constexpr unsigned Voices = 6;

private:
	Juno* m_pJuno;

	float m_nGain;
	float m_nVolume;
	float m_nExpression;
	unsigned int m_nSilentFrames;
};

#endif
