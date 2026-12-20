//
// modbank.cpp
//
// ACRSynth: banka vzorků z modulů MOD, popis v modbank.h.
//
// This file is part of ACRSynth (mt32-pi fork), GPLv3+.
//

#include "synth/paula/modbank.h"

#include <cstdio>
#include <cstring>

namespace
{
	uint16_t BE16(const uint8_t* p) { return static_cast<uint16_t>((p[0] << 8) | p[1]); }

	char Lower(char c) { return (c >= 'A' && c <= 'Z') ? static_cast<char>(c + 32) : c; }

	bool EqualNoCase(const char* a, const char* b, size_t n)
	{
		for (size_t i = 0; i < n; ++i)
			if (Lower(a[i]) != Lower(b[i]))
				return false;
		return true;
	}

	bool IsDigit(uint8_t c) { return c >= '0' && c <= '9'; }

	// Počet kanálů podle značky na 1080 (0 = neznámá značka)
	unsigned TagChannels(const uint8_t* t)
	{
		static const char* const Four[] = {"M.K.", "M!K!", "FLT4", "4CHN"};
		for (const char* pTag : Four)
			if (!memcmp(t, pTag, 4))
				return 4;
		if (!memcmp(t, "OKTA", 4) || !memcmp(t, "OCTA", 4) || !memcmp(t, "CD81", 4))
			return 8;
		// xCHN (FastTracker 2, 6CHN, 8CHN) a xxCH (10CH ... 32CH)
		if (IsDigit(t[0]) && !memcmp(t + 1, "CHN", 3))
			return t[0] - '0';
		if (IsDigit(t[0]) && IsDigit(t[1]) && t[2] == 'C' && t[3] == 'H')
			return (t[0] - '0') * 10 + (t[1] - '0');
		return 0;
	}

	uint32_t Fnv1a(const uint8_t* pData, uint32_t nLength)
	{
		uint32_t nHash = 2166136261u;
		for (uint32_t i = 0; i < nLength; ++i)
			nHash = (nHash ^ pData[i]) * 16777619u;
		return nHash;
	}

	// Název vzorku: tisknutelné znaky, bez mezer na okrajích
	void CleanName(const uint8_t* p, size_t n, char* pOut, size_t nOut)
	{
		size_t nLength = 0;
		for (size_t i = 0; i < n && p[i] && nLength + 1 < nOut; ++i)
		{
			const char c = (p[i] >= 32 && p[i] < 127) ? static_cast<char>(p[i]) : ' ';
			if (c == ' ' && nLength == 0)
				continue;
			pOut[nLength++] = c;
		}
		while (nLength && pOut[nLength - 1] == ' ')
			--nLength;
		pOut[nLength] = '\0';
	}
}

CModBank::CModBank()
	: m_Ram(4, 0),
	  m_nModules(0)
{
}

bool CModBank::IsModuleFile(const char* pFileName)
{
	const size_t nLength = strlen(pFileName);
	return (nLength > 4 && EqualNoCase(pFileName + nLength - 4, ".mod", 4)) ||
	       (nLength > 4 && EqualNoCase(pFileName, "mod.", 4));
}

void CModBank::ModuleName(const char* pFileName, char* pBuffer, size_t nSize)
{
	if (!nSize)
		return;
	size_t nLength = strlen(pFileName);
	if (nLength > 4 && EqualNoCase(pFileName + nLength - 4, ".mod", 4))
		nLength -= 4;
	else if (nLength > 4 && EqualNoCase(pFileName, "mod.", 4))
	{
		pFileName += 4;
		nLength -= 4;
	}
	if (nLength >= nSize)
		nLength = nSize - 1;
	memcpy(pBuffer, pFileName, nLength);
	pBuffer[nLength] = '\0';
}

uint32_t CModBank::FindDuplicate(const uint8_t* pData, uint32_t nLength, uint32_t nHash) const
{
	for (size_t i = 0; i < m_Samples.size(); ++i)
		if (m_Hashes[i] == nHash && m_Samples[i].nLength == nLength &&
		    !memcmp(m_Ram.data() + m_Samples[i].nAddress, pData, nLength))
			return static_cast<uint32_t>(i);
	return UINT32_MAX;
}

CModBank::TResult CModBank::AddModule(const char* pModuleName, const uint8_t* pData, size_t nSize)
{
	TResult Result = {nullptr, {}, 0, 0, 0, 0};

	// Formát: značka na 1080 = 31 vzorků, jinak zkusit 15 vzorků (Soundtracker)
	unsigned nSamples = 31, nChannels = 0;
	size_t nHeader = 1084, nSongPos = 950;
	if (nSize >= 1084)
		nChannels = TagChannels(pData + 1080);
	if (nChannels)
		memcpy(Result.Format, pData + 1080, 4);
	else
	{
		nSamples = 15;
		nHeader = 600;
		nSongPos = 470;
		nChannels = 4;
		strcpy(Result.Format, "15 smp");
		if (nSize < 600)
		{
			Result.pError = "Not a MOD file";
			return Result;
		}
		// Bez značky to musí vypadat jako hlavička Soundtrackeru
		for (unsigned i = 0; i < nSamples; ++i)
		{
			const uint8_t* h = pData + 20 + i * 30;
			bool bName = true;
			for (unsigned j = 0; j < 22 && h[j]; ++j)
				bName &= h[j] >= 32 && h[j] < 127;
			if (!bName || h[25] > 64)
			{
				Result.pError = "Not a MOD file";
				return Result;
			}
		}
	}
	Result.nChannels = nChannels;
	if (nChannels > 32)
	{
		Result.pError = "Unsupported MOD format";
		return Result;
	}

	const unsigned nSongLength = pData[nSongPos];
	if (nSongLength < 1 || nSongLength > 128)
	{
		Result.pError = "Bad MOD song length";
		return Result;
	}
	// Vzory počítá ProTracker ze všech 128 položek pořadí
	unsigned nPatterns = 0;
	for (unsigned i = 0; i < 128; ++i)
	{
		const unsigned nPattern = pData[nSongPos + 2 + i];
		if (nSamples == 15 && nPattern >= 64)
		{
			Result.pError = "Not a MOD file";
			return Result;
		}
		if (nPattern + 1 > nPatterns)
			nPatterns = nPattern + 1;
	}
	size_t nOffset = nHeader + static_cast<size_t>(nPatterns) * 64 * nChannels * 4;
	if (nOffset > nSize)
	{
		Result.pError = "Truncated MOD patterns";
		return Result;
	}

	for (unsigned i = 0; i < nSamples; ++i)
	{
		const uint8_t* h = pData + 20 + i * 30;
		uint32_t nLength = BE16(h + 22) * 2u;
		const size_t nStart = nOffset;
		nOffset += nLength;
		// Useknutý soubor: vzorek zkrátit
		if (nStart + nLength > nSize)
			nLength = nStart < nSize ? static_cast<uint32_t>(nSize - nStart) & ~1u : 0;

		TSample Sample = {};
		Sample.nFinetune = static_cast<int8_t>((h[24] & 0x0F) >= 8 ? (h[24] & 0x0F) - 16 : (h[24] & 0x0F));
		Sample.nVolume = h[25] > 64 ? 64 : h[25];
		// Hlasitost 0 = skladba ji nastavuje efektem Cxx; jako nástroj by byl vzorek
		// tichý, takže hraje naplno
		if (!Sample.nVolume)
			Sample.nVolume = 64;
		// Soundtracker (15 vzorků) má začátek smyčky v bajtech
		Sample.nLoopStart = BE16(h + 26) * (nSamples == 15 ? 1u : 2u);
		Sample.nLoopLength = BE16(h + 28) * 2u;
		if (Sample.nLoopLength > 2 && Sample.nLoopStart < nLength)
		{
			Sample.nLoopStart &= ~1u;
			if (Sample.nLoopStart + Sample.nLoopLength > nLength)
				Sample.nLoopLength = nLength - Sample.nLoopStart;
			nLength = Sample.nLoopStart + Sample.nLoopLength; // za smyčkou se nehraje
		}
		else
			Sample.nLoopStart = Sample.nLoopLength = 0;
		Sample.nLength = nLength;

		// Prázdné (ProTracker: 1 slovo = nic) a tiché vzorky vynechat
		const uint8_t* pSample = pData + nStart;
		bool bSilent = true;
		for (uint32_t j = 0; j < nLength && bSilent; ++j)
			bSilent = pSample[j] == 0;
		if (nLength <= 2 || bSilent)
		{
			if (nLength > 2)
				++Result.nSkipped;
			continue;
		}

		if (m_Samples.size() >= MaxSamples)
		{
			++Result.nSkipped;
			continue;
		}

		const uint32_t nHash = Fnv1a(pSample, nLength);
		const uint32_t nDuplicate = FindDuplicate(pSample, nLength, nHash);
		if (nDuplicate != UINT32_MAX)
		{
			const TSample& Other = m_Samples[nDuplicate];
			if (Other.nLoopStart == Sample.nLoopStart && Other.nLoopLength == Sample.nLoopLength &&
			    Other.nFinetune == Sample.nFinetune && Other.nVolume == Sample.nVolume)
			{
				++Result.nMerged;
				continue;
			}
			// Stejná data, jiné parametry: sdílí RAM, ale je to vlastní preset
			Sample.nAddress = Other.nAddress;
		}
		else
		{
			if (m_Ram.size() + nLength > MaxRam)
			{
				++Result.nSkipped;
				continue;
			}
			Sample.nAddress = static_cast<uint32_t>(m_Ram.size());
			m_Ram.insert(m_Ram.end(), reinterpret_cast<const int8_t*>(pSample),
			             reinterpret_cast<const int8_t*>(pSample) + nLength);
		}
		char Name[24];
		CleanName(h, 22, Name, sizeof(Name));
		if (!Name[0])
			snprintf(Name, sizeof(Name), "#%02u", i + 1);
		snprintf(Sample.Name, sizeof(Sample.Name), "%s: %s", pModuleName, Name);

		m_Samples.push_back(Sample);
		m_Hashes.push_back(nHash);
		++Result.nAdded;
	}

	++m_nModules;
	return Result;
}
