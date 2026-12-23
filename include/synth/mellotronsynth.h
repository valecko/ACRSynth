//
// mellotronsynth.h
//
// mt32-pi - A baremetal MIDI synthesizer for Raspberry Pi
// Copyright (C) 2020-2023 Dale Whinham <daleyo@gmail.com>
//
// ACRSynth: Mellotron instrument of the Pico engine – the PicoFaceMT tape
// replay engine (Michi71, GPLv3+): looped tape recordings on three tracks
// A / B / C with a selector between them, one capstan with wow and flutter,
// tape saturation and a tone filter, mono. The tapes (Mellotron M400S
// recordings by Taijiguy, CC BY 4.0) are read from the same WAV sets as the
// Tape engine uses: tape/<tape>/<note>.wav with the loop in the smpl chunk.
// No variants; presets = tape on track A.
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

#ifndef _mellotronsynth_h
#define _mellotronsynth_h

#include <circle/types.h>

#include "synth/synthbase.h"

namespace mello
{
	class Engine;
	struct Instrument;
	struct Zone;
}

class CMellotronSynth : public CSynthBase
{
public:
	CMellotronSynth(unsigned nSampleRate);
	virtual ~CMellotronSynth() override;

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

	// CSynthBase: bez variant, preset = pásek na stopě A
	virtual size_t GetVariantCount() const override { return 0; }
	virtual size_t GetVariantIndex() const override { return 0; }
	virtual void GetVariantName(char* pBuffer, size_t nSize) const override;
	virtual bool SetVariant(size_t nIndex) override { return nIndex == 0; }

	virtual size_t GetPresetCount() const override { return m_nTapes; }
	virtual size_t GetPresetIndex() const override { return m_nPreset; }
	virtual void GetPresetName(char* pBuffer, size_t nSize) const override;
	virtual bool SetPreset(size_t nIndex) override;

	// Pro testy
	unsigned GetActiveVoices() const;
	static unsigned GetVoices();
	const mello::Instrument* GetTape(size_t nIndex) const;
	int GetTrackTape(int nTrack) const;

	static constexpr unsigned MaxTapes = 10;

private:
	bool LoadTape(const char* pDirectory, unsigned nTape);
	void SelectTape(int nTrack, size_t nTape);

	mello::Engine* m_pEngine;

	// Banka pásek načtená z SD karty (kBank enginu ukazuje sem)
	mello::Instrument* m_pTapes;
	mello::Zone* m_pZones;
	s16* m_pPCM[MaxTapes];
	size_t m_nTapes;

	size_t m_nPreset;
	float m_nGain;
	float m_nVolume;
	unsigned int m_nSilentFrames;
};

#endif
