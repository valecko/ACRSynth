//
// minimoogsynth.h
//
// mt32-pi - A baremetal MIDI synthesizer for Raspberry Pi
// Copyright (C) 2020-2023 Dale Whinham <daleyo@gmail.com>
//
// ACRSynth: Minimoog instrument of the Pico engine – the PicoFaceMD emulation
// of the Moog Minimoog Model D (Michi71, GPLv3+): three polyBLEP oscillators,
// noise, the overdriven mixer with the feedback path, the Krajeski /
// Huovilainen transistor ladder, two contour generators, glide, the output
// stage and optional chorus / delay / reverb. Monophonic as the original
// (lowest note priority, single trigger). The engine runs at its native
// 44.1 kHz (delay lines are sized for it) and is resampled to the output.
// No variants; presets = the 25 factory panels of PicoFaceMD.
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

#ifndef _minimoogsynth_h
#define _minimoogsynth_h

#include <circle/types.h>

#include "synth/synthbase.h"

class Moog;

class CMinimoogSynth : public CSynthBase
{
public:
	CMinimoogSynth(unsigned nSampleRate);
	virtual ~CMinimoogSynth() override;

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

	// CSynthBase: bez variant, preset = panel z továrních presetů PicoFaceMD
	virtual size_t GetVariantCount() const override { return 0; }
	virtual size_t GetVariantIndex() const override { return 0; }
	virtual void GetVariantName(char* pBuffer, size_t nSize) const override;
	virtual bool SetVariant(size_t nIndex) override { return nIndex == 0; }

	virtual size_t GetPresetCount() const override;
	virtual size_t GetPresetIndex() const override;
	virtual void GetPresetName(char* pBuffer, size_t nSize) const override;
	virtual bool SetPreset(size_t nIndex) override;

	// Pro testy: hodnota parametru panelu 0..1 (MoogParam)
	float GetParameter(int nParam) const;
	static constexpr unsigned EngineRate = 44100;

private:
	void PullEngineFrame();

	Moog* m_pMoog;

	// Převzorkování ze 44,1 kHz na výstup (Hermite, 4 body)
	static constexpr unsigned BlockFrames = 64;
	float m_nStep;
	float m_nPhase;
	float m_History[4];
	float m_BlockL[BlockFrames];
	float m_BlockR[BlockFrames];
	float m_HistoryR[4];
	unsigned m_nBlockPos;

	float m_nGain;
	float m_nVolume;
	unsigned int m_nSilentFrames;
};

#endif
