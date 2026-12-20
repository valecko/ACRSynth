//
// m1core.h
//
// ACRSynth: M1 engine – Korg M1 (PicoFaceM1 engine by Michi71) driven from MIDI:
// memory with 100 programs and 100 combinations (factory preload or a bank from
// a .syx dump), MIDI dispatch, Korg SysEx dumps and resampling 31 250 Hz to the
// output rate.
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

#ifndef _m1core_h
#define _m1core_h

#include <cstddef>
#include <cstdint>

#include "m1_engine/m1_engine.h"
#include "synth/m1/m1rom.h"

class CM1Core
{
public:
	static constexpr unsigned Programs = 100;
	static constexpr unsigned Combis = 100;
	// Preset 0–99 = programy, 100–199 = kombinace
	static constexpr unsigned Presets = Programs + Combis;
	static constexpr unsigned NativeRate = m1::kSampleRate;

	// pRom musí žít déle než jádro
	CM1Core(const CM1Rom* pRom, unsigned nSampleRate);
	~CM1Core();

	bool Initialize();

	// Banka: tovární paměť, nebo SysEx dump M1 (ALL DATA 50h, ALL PROGRAM 4Ch,
	// ALL COMBINATION 4Dh, i několik zpráv za sebou v jednom souboru). Chybějící
	// části zůstanou z tovární paměti. nullptr = OK, jinak krátký důvod.
	void LoadFactory();
	const char* LoadBank(const uint8_t* pData, size_t nSize);

	// Kanály: všechny (omni) hrají globální kanál M1. CC 1 / 2 joystick +Y / -Y,
	// 7 hlasitost, 64 damper, 65 rotary pomalu / rychle, 0 = 1 kombinace + program
	// change; knoby (jen v režimu programu, posun kolem hodnoty programu, 64 = beze
	// změny): 74 cutoff, 71 VDF EG intensity, 73 VDA attack, 72 VDA release.
	void ShortMessage(uint32_t nMessage);
	// SysEx M1 (F0 42 3n 19 ...): dump programu / kombinace do editačního
	// bufferu (hraje se hned), banky do paměti. true = zpráva pro M1.
	bool SysEx(const uint8_t* pData, size_t nSize);
	void AllSoundOff();

	void SelectPreset(unsigned nPreset);
	unsigned GetPreset() const { return m_nPreset; }
	// "P00 Piano" / "C00 Combi" (podle paměti, nebo editačního bufferu ze SysEx)
	void GetPresetName(unsigned nPreset, char* pBuffer, size_t nSize) const;
	// Název toho, co právě hraje (i editační buffer ze SysEx)
	void GetCurrentName(char* pBuffer, size_t nSize) const;

	void SetVoices(unsigned nVoices);
	unsigned GetVoices() const;
	unsigned GetActiveVoices() const;

	// Stereo float (L, P prokládaně) na výstupním kmitočtu, přepíše buffer
	void Render(float* pOut, size_t nFrames);

	// Přímý přístup pro host test
	m1::Engine& GetEngine() { return *m_pEngine; }

private:
	static constexpr unsigned Taps = 32;
	static constexpr unsigned Phases = 256;
	static constexpr unsigned NativeBlock = 64;
	// vstup: historie H-1 + nejvýš 32 + H nespotřebovaných vzorků + rezerva
	static constexpr unsigned InCap = 128;

	void PlayCurrent();
	void EditKnob(unsigned nOffset, uint8_t nValue);
	void ApplyGlobal();
	void InitResampler();
	void RenderNative();

	const CM1Rom* m_pRom;
	unsigned m_nSampleRate;
	m1::Engine* m_pEngine;
	int16_t* m_pFxMem;

	// Paměť M1 v pořadí ALL DATA (global, kity, kombinace, programy) a
	// editační buffery pro dumpy jednoho programu / kombinace ze SysEx
	uint8_t m_Memory[CM1Rom::MemorySize];
	// Program se hraje z kopie (m_ProgramEdit), aby knoby (CC 71–74) mohly měnit
	// parametry za běhu; m_ProgramOrig = stav před knoby (posun je relativní)
	uint8_t m_ProgramEdit[m1::kProgLen];
	uint8_t m_ProgramOrig[m1::kProgLen];
	uint8_t m_CombiEdit[m1::kCombiLen];
	bool m_bEditBuffer; // editační buffer ze SysEx dumpu

	unsigned m_nPreset;
	unsigned m_nBankSelect; // CC 0: 0 = programy, 1 = kombinace
	int m_nKeyTranspose;
	float m_nMidiVolume;

	// Převzorkování 31 250 Hz -> výstup (okno Kaiser, jako engine CZ-101)
	float m_Coef[Phases + 1][Taps];
	float m_InL[InCap], m_InR[InCap];
	unsigned m_nFill;
	uint64_t m_nPos;  // pozice výstupu ve vstupních vzorcích, 32.32
	uint64_t m_nStep; // vstupní vzorky na výstupní, 32.32
	float m_NativeL[NativeBlock], m_NativeR[NativeBlock];
	unsigned m_nNativePos;
};

#endif
