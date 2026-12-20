//
// m1rom.h
//
// ACRSynth: M1 engine – loads m1rom.bin (written by tools/m1_extract/m1_make_sd.py
// from the user's Korg M1 ROM set) into the tables of the PicoFaceM1 engine.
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

#ifndef _m1rom_h
#define _m1rom_h

#include <cstddef>
#include <cstdint>

#include "m1_engine/m1_engine.h"

// Obsah souboru m1rom.bin v paměti. Soubor je jeden blok (PCM 4 MB + tabulky);
// pole s pevnou délkou se kopírují do zarovnaných polí, PCM a proměnné seznamy
// se čtou po polích (soubor je little-endian bez zarovnání).
class CM1Rom
{
public:
	static constexpr uint32_t PcmWords = 0x200000;
	static constexpr size_t GlobalSize = 21;
	static constexpr size_t KitsSize = 4 * 210;
	static constexpr size_t CombisSize = 100 * 124;
	static constexpr size_t ProgramsSize = 100 * 143;
	// Tovární paměť M1 v pořadí ALL DATA (global, kity, kombinace, programy)
	static constexpr size_t MemorySize = GlobalSize + KitsSize + CombisSize + ProgramsSize;

	CM1Rom();
	~CM1Rom();

	// pData = celý soubor; nullptr při úspěchu, jinak krátký důvod (anglicky)
	const char* Load(const uint8_t* pData, size_t nSize);

	// Tabulky pro m1::Engine (ukazatele programs/combis/kits/global doplní
	// volající – paměť M1 patří jádru, ne ROM)
	m1::RomTables GetTables() const;

	// Tovární paměť (preload z ALL DATA dumpu, MemorySize bajtů)
	const uint8_t* GetFactoryMemory() const { return m_FactoryMemory; }

	const char* GetMultisoundName(unsigned nIndex) const { return nIndex < 100 ? m_Multisounds[nIndex].name : ""; }
	unsigned GetSplitCount() const { return m_nSplits; }
	unsigned GetDrumCount() const { return m_nDrums; }
	// Počet skalárů efektových tabulek (kontrola rozložení v host testu)
	unsigned GetFxValueCount() const { return m_nFxValues; }
	const m1::FxTables& GetFx() const { return *m_pFx; }
	size_t GetRamSize() const;

private:
	void Free();

	int16_t* m_pPcm;
	m1::Multisound m_Multisounds[100];
	m1::Split* m_pSplits;
	unsigned m_nSplits;
	m1::DrumSound* m_pDrums; // m_nDrums + 1 položek, 0 = prázdná
	unsigned m_nDrums;
	uint8_t m_Kernel[0x8000];
	uint16_t m_Vdf1k[4096], m_Vdf2k[4096];
	int16_t m_Vdf1t0[4096], m_Vdf2t0[4096];
	uint16_t m_EgRise[256], m_EgFall[256], m_VelCurve[256];
	uint16_t m_MgFreq[100], m_MgDelay[100], m_MgIntP[100], m_MgIntF[100];
	uint16_t m_PitchS[153], m_PitchF[128], m_PanReg[14], m_Pan101[101], m_DelayStart[100];
	int8_t m_Scale[12];
	m1::FxTables* m_pFx;
	unsigned m_nFxValues;
	uint8_t m_FactoryMemory[MemorySize];
};

#endif
