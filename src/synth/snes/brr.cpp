//
// brr.cpp
//
// ACRSynth: engine SNES – kodér a dekodér BRR, viz brr.h.
//
// This file is part of ACRSynth (mt32-pi fork), GPLv3+.
//

#include "synth/snes/brr.h"

#include <climits>

namespace
{
	// Jeden vzorek přesně jako SPC_DSP::decode_brr: nNibble -8..7, nP1 a nP2 jsou
	// poslední dva dekódované vzorky (zdvojené hodnoty z bufferu čipu)
	inline int DecodeSample(int nNibble, int nShift, int nFilter, int nP1, int nP2)
	{
		int s = (nNibble << nShift) >> 1;
		if (nShift >= 13)
			s = nNibble < 0 ? -0x800 : 0;

		const int p1 = nP1;
		const int p2 = nP2 >> 1;
		switch (nFilter)
		{
			case 1:
				s += p1 >> 1;
				s += (-p1) >> 5;
				break;
			case 2:
				s += p1;
				s -= p2;
				s += p2 >> 4;
				s += (p1 * -3) >> 6;
				break;
			case 3:
				s += p1;
				s -= p2;
				s += (p1 * -13) >> 7;
				s += (p2 * 3) >> 4;
				break;
			default: break;
		}

		if (s < -32768)
			s = -32768;
		else if (s > 32767)
			s = 32767;
		return static_cast<int16_t>(s * 2);
	}

	// Zkusí jeden filtr a posun pro blok, vrací kvadratickou chybu (přeruší se
	// nad nLimit). pNibbles a pHistory se vyplní jen při úplném průchodu.
	long long TryBlock(const int16_t* pPcm, int nShift, int nFilter, const int* pHistoryIn, long long nLimit, int8_t* pNibbles,
	                   int* pHistoryOut)
	{
		int p1 = pHistoryIn[0], p2 = pHistoryIn[1];
		long long nError = 0;
		for (size_t i = 0; i < SnesBrr::BlockSamples; ++i)
		{
			const int nTarget = pPcm[i];
			// Výstup s nibble 0 = předpověď; nibble přispívá (n << shift) >> 1, ve výstupu zdvojeně
			const int nBase = DecodeSample(0, nShift, nFilter, p1, p2);
			const int nStep = nShift ? (1 << nShift) : 1; // výstupní změna na jednotku nibble
			int nGuess = (nTarget - nBase) / nStep;
			int nBest = 0, nBestOut = 0;
			long long nBestError = LLONG_MAX;
			for (int n = nGuess - 1; n <= nGuess + 1; ++n)
			{
				const int nNibble = n < -8 ? -8 : n > 7 ? 7 : n;
				const int nOut = DecodeSample(nNibble, nShift, nFilter, p1, p2);
				const long long nDiff = nOut - nTarget;
				if (nDiff * nDiff < nBestError)
				{
					nBestError = nDiff * nDiff;
					nBest = nNibble;
					nBestOut = nOut;
				}
			}
			nError += nBestError;
			if (nError >= nLimit)
				return nError;
			pNibbles[i] = static_cast<int8_t>(nBest);
			p2 = p1;
			p1 = nBestOut;
		}
		pHistoryOut[0] = p1;
		pHistoryOut[1] = p2;
		return nError;
	}
}

size_t SnesBrr::Encode(const int16_t* pPcm, size_t nSamples, long nLoopSample, uint8_t* pOut)
{
	const size_t nBlocks = nSamples / BlockSamples;
	const long nLoopBlock = nLoopSample >= 0 ? nLoopSample / static_cast<long>(BlockSamples) : -1;
	int History[2] = {0, 0};

	for (size_t b = 0; b < nBlocks; ++b)
	{
		const int16_t* pBlock = pPcm + b * BlockSamples;
		const bool bFilter0 = b == 0 || static_cast<long>(b) == nLoopBlock;

		long long nBestError = LLONG_MAX;
		int nBestShift = 0, nBestFilter = 0;
		int8_t BestNibbles[BlockSamples] = {};
		int BestHistory[2] = {History[0], History[1]};

		for (int nFilter = 0; nFilter < (bFilter0 ? 1 : 4); ++nFilter)
			for (int nShift = 0; nShift <= 12; ++nShift)
			{
				int8_t Nibbles[BlockSamples];
				int NewHistory[2];
				const long long nError = TryBlock(pBlock, nShift, nFilter, History, nBestError, Nibbles, NewHistory);
				if (nError < nBestError)
				{
					nBestError = nError;
					nBestShift = nShift;
					nBestFilter = nFilter;
					for (size_t i = 0; i < BlockSamples; ++i)
						BestNibbles[i] = Nibbles[i];
					BestHistory[0] = NewHistory[0];
					BestHistory[1] = NewHistory[1];
				}
			}

		uint8_t* p = pOut + b * BlockBytes;
		uint8_t nHeader = static_cast<uint8_t>((nBestShift << 4) | (nBestFilter << 2));
		if (b + 1 == nBlocks)
			nHeader |= nLoopBlock >= 0 ? 0x03 : 0x01;
		p[0] = nHeader;
		for (size_t i = 0; i < BlockSamples; i += 2)
			p[1 + i / 2] = static_cast<uint8_t>(((BestNibbles[i] & 0x0F) << 4) | (BestNibbles[i + 1] & 0x0F));
		History[0] = BestHistory[0];
		History[1] = BestHistory[1];
	}

	return nBlocks * BlockBytes;
}

void SnesBrr::Decode(const uint8_t* pBrr, size_t nBlocks, int16_t* pOut, int* pHistory)
{
	for (size_t b = 0; b < nBlocks; ++b)
	{
		const uint8_t* p = pBrr + b * BlockBytes;
		const int nShift = p[0] >> 4;
		const int nFilter = (p[0] >> 2) & 3;
		for (size_t i = 0; i < BlockSamples; ++i)
		{
			const uint8_t nByte = p[1 + i / 2];
			int nNibble = (i & 1) ? (nByte & 0x0F) : (nByte >> 4);
			if (nNibble >= 8)
				nNibble -= 16;
			const int nOut = DecodeSample(nNibble, nShift, nFilter, pHistory[0], pHistory[1]);
			pHistory[1] = pHistory[0];
			pHistory[0] = nOut;
			*pOut++ = static_cast<int16_t>(nOut);
		}
	}
}
