//
// rdpicosynth.h
//
// mt32-pi - A baremetal MIDI synthesizer for Raspberry Pi
// Copyright (C) 2020-2023 Dale Whinham <daleyo@gmail.com>
//
// ACRSynth: RD instrument of the Pico engine – the PicoFaceRD descriptor
// replay of the Roland MKS-20 / MK-80 SA piano (Michi71, GPLv3+): ten parts a
// voice with the chip's envelope arithmetic, played from per-note descriptors
// (.rdp packs) and the packed wave ROMs, plus the vintage effects (DAC stage,
// bass / treble, BBD chorus, phaser, tremolo). The data is built at run time
// from the user's ROMs in the folder of the MKS-20 engine (rdpicodata.h).
// Patches run at their native 20 / 32 kHz and are resampled to the output.
// No variants; presets = the patches of the models found (8 or 16).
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

#ifndef _rdpicosynth_h
#define _rdpicosynth_h

#include <circle/types.h>

#include <vector>

#include "synth/rdpicodata.h"
#include "synth/synthbase.h"

class RdNewEngine;
class RD_VintageFX;

class CRDPicoSynth : public CSynthBase
{
public:
	CRDPicoSynth(unsigned nSampleRate);
	virtual ~CRDPicoSynth() override;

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

	// CSynthBase: bez variant, preset = patch MKS-20 / MK-80
	virtual size_t GetVariantCount() const override { return 0; }
	virtual size_t GetVariantIndex() const override { return 0; }
	virtual void GetVariantName(char* pBuffer, size_t nSize) const override;
	virtual bool SetVariant(size_t nIndex) override { return nIndex == 0; }

	virtual size_t GetPresetCount() const override { return m_nPatches; }
	virtual size_t GetPresetIndex() const override { return m_nPreset; }
	virtual void GetPresetName(char* pBuffer, size_t nSize) const override;
	virtual bool SetPreset(size_t nIndex) override;

	// Pro testy
	unsigned GetActiveVoices() const;
	unsigned GetVoiceLimit() const { return m_nVoiceLimit; }
	unsigned GetPatch() const { return m_nPreset < m_nPatches ? m_Patches[m_nPreset] : 0; }
	unsigned GetEngineRate() const { return CRDPicoData::GetSampleRate(GetPatch()); }
	const CRDPicoData& GetData() const { return m_Data; }
	bool IsNoteDeferred(u8 nNote) const { return nNote < 128 && (m_DeferredOff[nNote >> 5] & (1u << (nNote & 31))); }

private:
	bool SelectPatch(size_t nPreset);
	void SetFxParam(u8 nParam, float nValue);
	void PullEngineFrame();
	static u8 FoldNote(u8 nNote);

	CRDPicoData m_Data;
	RdNewEngine* m_pEngine;
	RD_VintageFX* m_pFX;
	std::vector<u8> m_Pack;

	u8 m_Patches[CRDPicoData::PatchCount];
	size_t m_nPatches;
	size_t m_nPreset;
	unsigned m_nVoiceLimit;

	// Pedál: noty puštěné při stisknutém pedálu (RD_Synth_Bridge)
	bool m_bPedal;
	u32 m_DeferredOff[4];

	// Převzorkování z 20 / 32 kHz na výstup (Hermite, 4 body)
	float m_nStep;
	float m_nPhase;
	float m_HistoryL[4];
	float m_HistoryR[4];
	s32 m_Block[64];
	float m_BlockL[64];
	float m_BlockR[64];
	unsigned m_nBlockPos;
	unsigned m_nBlockLen;

	float m_nGain;
	float m_nVolume;
	unsigned int m_nSilentFrames;
};

#endif
