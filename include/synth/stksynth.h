//
// stksynth.h
//
// mt32-pi - A baremetal MIDI synthesizer for Raspberry Pi
// Copyright (C) 2020-2023 Dale Whinham <daleyo@gmail.com>
//
// ACRSynth: STK engine, instruments from the Synthesis ToolKit in C++ by
// Perry R. Cook and Gary P. Scavone (https://github.com/thestk/stk, MIT-like
// licence): wind, bowed and plucked physical models, modal bars, FM.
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

#ifndef _stksynth_h
#define _stksynth_h

#include <circle/types.h>

#include "synth/synthbase.h"

class CStkCore;

class CStkSynth : public CSynthBase
{
public:
	CStkSynth(unsigned nSampleRate);
	virtual ~CStkSynth() override;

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

	// CSynthBase: výběr presetu tlačítky hatu (varianty engine nemá)
	virtual size_t GetPresetCount() const override;
	virtual size_t GetPresetIndex() const override;
	virtual void GetPresetName(char* pBuffer, size_t nSize) const override;
	virtual bool SetPreset(size_t nIndex) override;

	// Select next instrument (front panel button)
	void NextProgram();

private:
	CStkCore* m_pCore;

	float m_nGain;
	float m_nVolume;
	unsigned int m_nSilentFrames;

	// Render time statistics, logged every few seconds while playing (CPU load on the board)
	unsigned m_nLoadMicros;
	unsigned m_nLoadFrames;
	unsigned m_nMaxLoadPercent;
	// Last complete measurement, logged from UpdateLCD (not from the audio core)
	volatile bool m_bLoadReport;
	unsigned m_nReportLoad, m_nReportMaxLoad, m_nReportProgram, m_nReportVoices;
};

#endif
