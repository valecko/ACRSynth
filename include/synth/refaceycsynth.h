//
// refaceycsynth.h
//
// mt32-pi - A baremetal MIDI synthesizer for Raspberry Pi
// Copyright (C) 2020-2023 Dale Whinham <daleyo@gmail.com>
//
// ACRSynth: reface YC instrument of the Pico engine – Yamaha reface YC combo
// organ played by PicoFaceYC (Michi71, GPLv3+): footage (drawbar) organ with
// five wave types (H, V, F, A, Y), percussion, vibrato/chorus, distortion,
// rotary speaker and reverb. No ROM. The engine runs at its own 44.1 kHz and is
// resampled to the output rate. No variants; presets = ACRSynth registrations
// (the reface YC itself has no presets).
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

#ifndef _refaceycsynth_h
#define _refaceycsynth_h

#include <circle/types.h>

#include "synth/synthbase.h"

class CRefaceYCSynth : public CSynthBase
{
public:
	CRefaceYCSynth(unsigned nSampleRate);
	virtual ~CRefaceYCSynth() override;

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

	// CSynthBase: bez variant, preset = registrace ACRSynth (reface YC presety nemá)
	virtual size_t GetVariantCount() const override { return 0; }
	virtual size_t GetVariantIndex() const override { return 0; }
	virtual void GetVariantName(char* pBuffer, size_t nSize) const override;
	virtual bool SetVariant(size_t nIndex) override { return nIndex == 0; }

	virtual size_t GetPresetCount() const override;
	virtual size_t GetPresetIndex() const override { return m_nPreset; }
	virtual void GetPresetName(char* pBuffer, size_t nSize) const override;
	virtual bool SetPreset(size_t nIndex) override;

	// Pro testy
	unsigned GetActiveVoices() const;
	static unsigned GetVoices();
	unsigned GetWave() const;
	unsigned GetFootage(unsigned nIndex) const;
	unsigned GetRotarySpeed() const;
	static constexpr unsigned EngineSampleRate = 44100;

private:
	struct TEngine;

	void ApplyPreset(size_t nIndex);
	void PullEngineFrame();

	TEngine* m_pEngine;

	size_t m_nPreset;
	float m_nGain;
	float m_nVolume;
	unsigned int m_nSilentFrames;

	// Převzorkování 44,1 kHz -> výstup (Hermite, 4 vzorky na kanál)
	float m_nStep;
	float m_nPhase;
	float m_HistoryL[4];
	float m_HistoryR[4];
};

#endif
