//
// brr.h
//
// ACRSynth: engine SNES – kodér a dekodér BRR (Bit Rate Reduction), formátu
// vzorků zvukového čipu S-DSP Super Nintenda.
//
// Blok BRR má 9 bajtů: hlavička (bity 7-4 posun 0-12, bity 3-2 filtr 0-3,
// bit 1 smyčka, bit 0 konec) a 8 bajtů = 16 čtyřbitových vzorků. Filtry 1-3
// předpovídají vzorek z předchozích dvou dekódovaných vzorků. Dekodér je
// bitově shodný s SPC_DSP::decode_brr (blargg snes_spc 0.9.0), takže kodér
// vybírá filtr a posun podle skutečného výstupu čipu.
//
// This file is part of ACRSynth (mt32-pi fork), GPLv3+.
//

#ifndef _snes_brr_h
#define _snes_brr_h

#include <cstddef>
#include <cstdint>

namespace SnesBrr
{
	constexpr size_t BlockBytes = 9;
	constexpr size_t BlockSamples = 16;

	// Velikost BRR pro nSamples vzorků (zaokrouhleno nahoru na bloky)
	constexpr size_t EncodedSize(size_t nSamples) { return (nSamples + BlockSamples - 1) / BlockSamples * BlockBytes; }

	// Zakóduje nSamples vzorků (násobek 16) do pOut (EncodedSize bajtů).
	// nLoopSample = začátek smyčky (násobek 16), nebo < 0 bez smyčky. Poslední
	// blok má příznak konce (a smyčky). První blok a blok začátku smyčky
	// používají filtr 0, aby nezávisely na historii (čistý skok smyčky).
	// Vrací počet zapsaných bajtů.
	size_t Encode(const int16_t* pPcm, size_t nSamples, long nLoopSample, uint8_t* pOut);

	// Dekóduje nBlocks bloků za sebou (příznaky konce a smyčky se ignorují)
	// stejně jako S-DSP. pHistory = dva předchozí dekódované vzorky
	// ([0] = poslední), mění se. Pro testy.
	void Decode(const uint8_t* pBrr, size_t nBlocks, int16_t* pOut, int* pHistory);
}

#endif
