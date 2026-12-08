//
// hammondsynth.h
//
// mt32-pi - A baremetal MIDI synthesizer for Raspberry Pi
// Copyright (C) 2020-2023 Dale Whinham <daleyo@gmail.com>
//
// Tonewheel organ engine based on setBfree (https://github.com/pantherb/setBfree),
// which is derived from Beatrix by Fredrik Kilander.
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

#ifndef _hammondsynth_h
#define _hammondsynth_h

#include <circle/types.h>

#include "synth/synthbase.h"

struct b_instance;

class CHammondSynth : public CSynthBase
{
public:
	CHammondSynth(unsigned nSampleRate);
	virtual ~CHammondSynth() override;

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

	// ACRSynth: výběr presetu tlačítky hatu (viz CSynthBase); varianty nemá
	virtual size_t GetPresetCount() const override;
	virtual size_t GetPresetIndex() const override;
	virtual void GetPresetName(char* pBuffer, size_t nSize) const override;
	virtual bool SetPreset(size_t nIndex) override;

private:
	// setBfree processes audio in fixed blocks of this many frames (BUFFER_SIZE_SAMPLES)
	static constexpr size_t BlockFrames = 128;

	void RenderBlock();
	void SendMIDI(u8 nStatus, u8 nData1, u8 nData2);

	b_instance* m_pInstance;

	float m_BufferA[BlockFrames];
	float m_BufferB[BlockFrames];
	float m_BufferC[BlockFrames];
	float m_DrumBuffer[2][BlockFrames];
	float m_OutBuffer[2][BlockFrames];
	size_t m_nBlockOffset;

	float m_nGain;
	float m_nVolume;
	unsigned int m_nSilentBlocks;
	u8 m_nProgram;

	// Výběr presetu: kanál horního manuálu (0-15) a počet programů do posledního
	// použitého v tabulce setBfree (default.pgm / vestavěné)
	u8 m_nUpperChannel;
	size_t m_nProgramCount;
};

#endif
