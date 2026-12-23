//
// refacecpsynth.h
//
// mt32-pi - A baremetal MIDI synthesizer for Raspberry Pi
// Copyright (C) 2020-2023 Dale Whinham <daleyo@gmail.com>
//
// ACRSynth: reface CP instrument of the Pico engine – Yamaha reface CP (2015)
// played by PicoFaceCP (Michi71, GPLv3+): the mda-EPiano sample engine with six
// piano types and the reface CP effect chain (drive, tremolo / wah, chorus /
// phaser, digital / analog delay, reverb). Rd I uses the mda-EPiano samples
// (mda-lv2); the other five sample sets are loaded from the SD card (refacecp/),
// a missing set plays Rd I. No variants; preset = piano type or effect combination.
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

#ifndef _refacecpsynth_h
#define _refacecpsynth_h

#include <circle/types.h>

#include "synth/synthbase.h"

class mdaEPiano;
namespace picofacecp { class RefaceCpChain; }

class CRefaceCPSynth : public CSynthBase
{
public:
	CRefaceCPSynth(unsigned nSampleRate);
	virtual ~CRefaceCPSynth() override;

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

	// CSynthBase: bez variant, preset = typ piana nebo kombinace efektů
	virtual size_t GetVariantCount() const override { return 0; }
	virtual size_t GetVariantIndex() const override { return 0; }
	virtual void GetVariantName(char* pBuffer, size_t nSize) const override;
	virtual bool SetVariant(size_t nIndex) override { return nIndex == 0; }

	virtual size_t GetPresetCount() const override;
	virtual size_t GetPresetIndex() const override { return m_nPreset; }
	virtual void GetPresetName(char* pBuffer, size_t nSize) const override;
	virtual bool SetPreset(size_t nIndex) override;

	// Pro testy a displej
	unsigned GetActiveVoices() const;
	unsigned GetVoices() const { return m_nVoices; }
	unsigned GetLoadedSets() const { return m_nLoadedSets; }
	const char* GetTypeName() const; // skutečně hraný typ piana (bez sady na kartě Rd I)

	static constexpr unsigned TypeCount = 6;
	static constexpr unsigned MaxVoices = 96;

private:
	void ApplyPreset(size_t nIndex);
	void RenderBlock();

	mdaEPiano* m_pPiano;
	picofacecp::RefaceCpChain* m_pEffects;

	// Sady vzorků z SD karty (Rd II, Wr, Clv, Pno, CP; index = typ - 1)
	s16* m_pSetData[TypeCount - 1];
	void* m_pSetKeygroups[TypeCount - 1];
	unsigned m_nLoadedSets;

	unsigned m_nVoices;
	size_t m_nPreset;
	bool m_bSoftPedal;

	float m_nGain;
	float m_nVolume;
	unsigned int m_nSilentFrames;

	// Engine počítá pevné bloky po 16 vzorcích (SAMPLES_PER_BUFFER)
	static constexpr unsigned BlockFrames = 16;
	float m_BlockL[BlockFrames];
	float m_BlockR[BlockFrames];
	unsigned m_nBlockPos;
};

#endif
