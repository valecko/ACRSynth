//
// obxdsynth.h
//
// mt32-pi - A baremetal MIDI synthesizer for Raspberry Pi
// Copyright (C) 2020-2023 Dale Whinham <daleyo@gmail.com>
//
// ACRSynth: Oberheim OB-X / OB-Xa polysynth engine on the OB-Xd 2.10 DSP
// (Filatov Vadim "2DaT", discoDSP, GPLv3).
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

#ifndef _obxdsynth_h
#define _obxdsynth_h

#include <circle/types.h>

#include "synth/synthbase.h"

class CObxdCore;

class CObxdSynth : public CSynthBase
{
public:
	CObxdSynth(unsigned nSampleRate);
	virtual ~CObxdSynth() override;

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

	// Select next program (front panel button)
	void NextProgram();

private:
	CObxdCore* m_pCore;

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
