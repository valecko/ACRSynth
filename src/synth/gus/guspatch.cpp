//
// guspatch.cpp
//
// ACRSynth: engine GUS – načtení patchů .pat a tabulky programů, viz guspatch.h.
//
// Výklad polí patche a úpravy při načtení (smyčka u bicích, odhad obálky,
// otočený vzorek, normalizace hlasitosti bez amp=) jsou podle TiMidity 0.2i
// (instrum.c), které patche GUS hraje stejně jako ovladač Gravis.
//
// This file is part of ACRSynth (mt32-pi fork), GPLv3+.
//

#include "synth/gus/guspatch.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <new>
#include <strings.h>

namespace
{
	constexpr size_t HeaderSize = 129;
	constexpr size_t InstrumentSize = 63;
	constexpr size_t LayerSize = 47;
	constexpr size_t SampleHeaderSize = 96;

	inline uint16_t U16(const uint8_t* p) { return static_cast<uint16_t>(p[0] | (p[1] << 8)); }
	inline uint32_t U32(const uint8_t* p)
	{
		return static_cast<uint32_t>(p[0] | (p[1] << 8) | (p[2] << 16)) | (static_cast<uint32_t>(p[3]) << 24);
	}

	char* SkipSpace(char* p)
	{
		while (*p == ' ' || *p == '\t')
			++p;
		return p;
	}

	// Konec slova (mezera, tabulátor, konec řádku); slovo se ukončí nulou
	char* NextWord(char*& p)
	{
		p = SkipSpace(p);
		if (!*p)
			return nullptr;
		char* pWord = p;
		while (*p && *p != ' ' && *p != '\t')
			++p;
		if (*p)
			*p++ = '\0';
		return pWord;
	}

	// Další řádek textu (ukončí se nulou); nullptr = konec
	char* NextLine(char*& p)
	{
		while (*p == '\r' || *p == '\n')
			++p;
		if (!*p)
			return nullptr;
		char* pLine = p;
		while (*p && *p != '\r' && *p != '\n')
			++p;
		if (*p)
			*p++ = '\0';
		return pLine;
	}

	// Obsahuje text slovo (bez ohledu na velikost písmen)?
	bool ContainsNoCase(const char* pText, const char* pWord)
	{
		const size_t nLength = strlen(pWord);
		for (; *pText; ++pText)
			if (!strncasecmp(pText, pWord, nLength))
				return true;
		return false;
	}

	bool IsNumber(const char* p)
	{
		if (!*p)
			return false;
		for (; *p; ++p)
			if (!isdigit(static_cast<unsigned char>(*p)))
				return false;
		return true;
	}
}

CGusPatchSet::CGusPatchSet()
	: m_pRead(nullptr),
	  m_Directory{},
	  m_Dirs{},
	  m_nDirs(0),
	  m_bTimidity(false),
	  m_pMelodic{},
	  m_pDrums{},
	  m_nPatches(0),
	  m_nMissing(0),
	  m_nDataBytes(0)
{
}

CGusPatchSet::~CGusPatchSet()
{
	Clear();
}

void CGusPatchSet::Clear()
{
	for (unsigned i = 0; i < Programs; ++i)
	{
		FreePatch(m_pMelodic[i]);
		FreePatch(m_pDrums[i]);
		m_pMelodic[i] = m_pDrums[i] = nullptr;
	}
	m_nPatches = m_nMissing = 0;
	m_nDataBytes = 0;
	m_nDirs = 0;
}

void CGusPatchSet::FreePatch(TGusPatch* pPatch)
{
	if (!pPatch)
		return;
	delete[] pPatch->pSamples;
	delete[] pPatch->pData;
	delete pPatch;
}

TGusPatch* CGusPatchSet::ParsePatch(const uint8_t* pData, size_t nSize, bool bPercussion, const TOptions& Options,
                                    const char*& pError)
{
	pError = nullptr;
	if (nSize < HeaderSize + InstrumentSize + LayerSize ||
	    (memcmp(pData, "GF1PATCH110", 12) != 0 && memcmp(pData, "GF1PATCH100", 12) != 0))
	{
		pError = "not a GUS patch";
		return nullptr;
	}
	if (pData[82] > 1 || pData[HeaderSize + 22] > 1)
	{
		// Víc nástrojů nebo vrstev v jednom souboru neuměl ani ovladač Gravis
		pError = "more than one instrument or layer";
		return nullptr;
	}

	const unsigned nSamples = pData[HeaderSize + InstrumentSize + 6];
	if (nSamples == 0)
	{
		pError = "no samples";
		return nullptr;
	}

	// 1. průchod: hlavičky a velikost dat v RAM čipu
	TGusPatch* pPatch = new (std::nothrow) TGusPatch{};
	if (pPatch)
		pPatch->pSamples = new (std::nothrow) TGusSample[nSamples]{};
	if (!pPatch || !pPatch->pSamples)
	{
		FreePatch(pPatch);
		pError = "out of memory";
		return nullptr;
	}
	pPatch->nSamples = nSamples;
	pPatch->nPan = Options.nPan;
	pPatch->nNote = Options.nNote;
	memcpy(pPatch->Name, pData + HeaderSize + 2, 16);
	pPatch->Name[16] = '\0';

	// Bicí: smyčka a obálka se odstraní, pokud je konfigurace nenechá (TiMidity)
	const int nStripLoop = Options.nKeepLoop == 1 ? 0 : Options.nKeepLoop == 0 ? 1 : bPercussion ? 1 : -1;
	const int nStripEnv = Options.nKeepEnv == 1 ? 0 : Options.nKeepEnv == 0 ? 1 : bPercussion ? 1 : -1;

	size_t nOffset = HeaderSize + InstrumentSize + LayerSize;
	const size_t nFirstSample = nOffset;
	uint32_t nTotal = 0;
	for (unsigned i = 0; i < nSamples; ++i)
	{
		if (nOffset + SampleHeaderSize > nSize)
		{
			FreePatch(pPatch);
			pError = "truncated";
			return nullptr;
		}
		const uint8_t* p = pData + nOffset;
		TGusSample& Sample = pPatch->pSamples[i];
		const uint32_t nDataBytes = U32(p + 8);
		Sample.nModes = p[55];
		const unsigned nShift = (Sample.nModes & GusMode16Bit) ? 1 : 0;
		Sample.nLength = nDataBytes >> nShift;
		Sample.nLoopStart = U32(p + 12) >> nShift;
		Sample.nLoopEnd = U32(p + 16) >> nShift;
		Sample.nLoopStartFrac = p[7] & 0x0F;
		Sample.nLoopEndFrac = p[7] >> 4;
		Sample.nSampleRate = U16(p + 20);
		Sample.nLowFreq = U32(p + 22);
		Sample.nHighFreq = U32(p + 26);
		Sample.nRootFreq = U32(p + 30);
		Sample.nBalance = p[36] & 0x0F;
		memcpy(Sample.EnvRate, p + 37, 6);
		memcpy(Sample.EnvOffset, p + 43, 6);
		Sample.nTremoloSweep = p[49];
		Sample.nTremoloRate = p[50];
		Sample.nTremoloDepth = p[51];
		Sample.nVibratoSweep = p[52];
		Sample.nVibratoRate = p[53];
		Sample.nVibratoDepth = p[54];
		Sample.nScaleFreq = U16(p + 56);
		Sample.nScaleFactor = U16(p + 58);

		nOffset += SampleHeaderSize + nDataBytes;
		if (nOffset > nSize || Sample.nLength == 0 || Sample.nSampleRate == 0 || Sample.nRootFreq == 0)
		{
			FreePatch(pPatch);
			pError = nOffset > nSize ? "truncated" : "bad sample header";
			return nullptr;
		}

		// TiMidity: smyčka bez Sustain (seashore.pat) dostane Sustain
		if (Sample.nModes & GusModeLoop)
			Sample.nModes |= GusModeSustain;
		if (Sample.nLoopEnd > Sample.nLength || Sample.nLoopStart >= Sample.nLoopEnd)
			Sample.nModes &= ~(GusModeLoop | GusModePingPong);

		if (nStripLoop == 1)
			Sample.nModes &= ~(GusModeSustain | GusModeLoop | GusModePingPong | GusModeReverse);
		if (nStripEnv == 1)
			Sample.nModes &= ~(GusModeSustain | GusModeEnvelope);
		else if (nStripEnv != 0)
		{
			// Odhad TiMidity: bez smyčky není co držet; samé maximální
			// rychlosti nebo vysoký konec uvolnění = podivná obálka
			if (!(Sample.nModes & (GusModeLoop | GusModePingPong | GusModeReverse)))
				Sample.nModes &= ~(GusModeSustain | GusModeEnvelope);
			else if (memcmp(Sample.EnvRate, "??????", 6) == 0 || Sample.EnvOffset[5] >= 100)
				Sample.nModes &= ~GusModeEnvelope;
		}

		// 16bitový vzorek nesmí přes hranici banky 256 kB: delší se převede na 8 bitů
		if (nShift && Sample.GetBytes() > MaxSampleBytes16)
			Sample.nModes &= ~GusMode16Bit; // data převede 2. průchod

		nTotal += (Sample.GetBytes() + 31) & ~31u;
	}

	pPatch->pData = new (std::nothrow) uint8_t[nTotal ? nTotal : 1];
	if (!pPatch->pData)
	{
		FreePatch(pPatch);
		pError = "out of memory";
		return nullptr;
	}
	memset(pPatch->pData, 0, nTotal);
	pPatch->nBytes = nTotal;

	// 2. průchod: data se znaménkem, otočení, vzorek navíc, normalizace
	nOffset = nFirstSample;
	uint32_t nDest = 0;
	for (unsigned i = 0; i < nSamples; ++i)
	{
		const uint8_t* p = pData + nOffset;
		TGusSample& Sample = pPatch->pSamples[i];
		const bool bSource16 = (p[55] & GusMode16Bit) != 0;
		const bool bUnsigned = (p[55] & GusModeUnsigned) != 0;
		const uint8_t* pSource = p + SampleHeaderSize;
		uint8_t* pOut = pPatch->pData + nDest;
		const uint32_t nLength = Sample.nLength;
		int nPeak = 1;

		for (uint32_t n = 0; n < nLength; ++n)
		{
			int nValue;
			if (bSource16)
			{
				nValue = static_cast<int16_t>(U16(pSource + 2 * n) ^ (bUnsigned ? 0x8000 : 0));
			}
			else
				nValue = static_cast<int8_t>(pSource[n] ^ (bUnsigned ? 0x80 : 0)) * 256;
			nPeak = std::max(nPeak, std::abs(nValue));

			if (Sample.Is16Bit())
			{
				pOut[2 * n] = static_cast<uint8_t>(nValue & 0xFF);
				pOut[2 * n + 1] = static_cast<uint8_t>((nValue >> 8) & 0xFF);
			}
			else
				pOut[n] = static_cast<uint8_t>((nValue >> 8) & 0xFF);
		}

		if (Sample.nModes & GusModeReverse)
		{
			const unsigned nWidth = Sample.Is16Bit() ? 2 : 1;
			for (uint32_t a = 0, b = nLength - 1; a < b; ++a, --b)
				for (unsigned k = 0; k < nWidth; ++k)
				{
					const uint8_t t = pOut[a * nWidth + k];
					pOut[a * nWidth + k] = pOut[b * nWidth + k];
					pOut[b * nWidth + k] = t;
				}
			const uint32_t nStart = Sample.nLoopStart;
			Sample.nLoopStart = nLength - Sample.nLoopEnd;
			Sample.nLoopEnd = nLength - nStart;
			Sample.nModes = static_cast<uint8_t>((Sample.nModes & ~GusModeReverse) | GusModeLoop);
		}

		// Vzorek navíc za koncem (interpolace čipu čte o vzorek dál)
		const unsigned nWidth = Sample.Is16Bit() ? 2 : 1;
		memcpy(pOut + nLength * nWidth, pOut + (nLength - 1) * nWidth, nWidth);

		Sample.pData = pOut;
		if (Options.nAmp >= 0)
			Sample.nGainDB = Options.nAmp > 0 ? 20.0f * std::log10(Options.nAmp / 100.0f) : -96.0f;
		else if (Options.bNormalize)
			Sample.nGainDB = 20.0f * std::log10(32768.0f / nPeak);
		else
			Sample.nGainDB = 0.0f;

		nOffset += SampleHeaderSize + (bSource16 ? nLength * 2 : nLength);
		nDest += (Sample.GetBytes() + 31) & ~31u;
	}

	return pPatch;
}

const char* CGusPatchSet::Load(const char* pDirectory, const char* pConfigFile, TReadFile pRead)
{
	Clear();
	m_pRead = pRead;
	snprintf(m_Directory, sizeof(m_Directory), "%s", pDirectory);

	char Path[192];
	snprintf(Path, sizeof(Path), "%s/%s", m_Directory, pConfigFile);
	if (!ParseConfig(Path, 0))
		return "cannot read config";
	if (m_nPatches == 0)
		return m_nMissing ? "patch files missing" : "no patches in config";
	return nullptr;
}

bool CGusPatchSet::ParseConfig(const char* pPath, unsigned nDepth)
{
	if (nDepth > MaxDepth)
		return false;
	size_t nSize = 0;
	uint8_t* pFile = m_pRead(pPath, nSize);
	if (!pFile)
		return false;
	char* pText = new (std::nothrow) char[nSize + 1];
	if (!pText)
	{
		delete[] pFile;
		return false;
	}
	memcpy(pText, pFile, nSize);
	pText[nSize] = '\0';
	delete[] pFile;

	// Formát podle obsahu: ultrasnd.ini má sekce v hranatých závorkách
	bool bIni = false;
	for (const char* p = pText; *p; ++p)
	{
		if (*p == '[')
		{
			bIni = true;
			break;
		}
		if (!isspace(static_cast<unsigned char>(*p)))
		{
			// přeskočit řádek
			while (*p && *p != '\n')
				++p;
			if (!*p)
				break;
		}
	}

	if (bIni)
		ParseIni(pText);
	else
	{
		m_bTimidity = true;
		ParseTimidity(pText, nDepth);
	}
	delete[] pText;
	return true;
}

void CGusPatchSet::ParseIni(char* pText)
{
	// 0 = jiná sekce, 1 = melodické, 2 = bicí
	int nSection = 0;
	for (char *pNext = pText, *pLine = NextLine(pNext); pLine; pLine = NextLine(pNext))
	{
		pLine = SkipSpace(pLine);
		if (*pLine == ';' || *pLine == '#' || !*pLine)
			continue;
		if (*pLine == '[')
		{
			nSection = ContainsNoCase(pLine, "drum") ? 2 : ContainsNoCase(pLine, "melodic") ? 1 : 0;
			continue;
		}
		char* pEqual = strchr(pLine, '=');
		if (!nSection || !pEqual)
			continue;
		*pEqual = '\0';
		char* pName = SkipSpace(pEqual + 1);
		for (char* p = pName; *p; ++p)
			if (*p == ';' || *p == ' ' || *p == '\t')
			{
				*p = '\0';
				break;
			}
		char* pNumber = pLine;
		for (char* p = pNumber; *p; ++p)
			if (*p == ' ' || *p == '\t')
				*p = '\0';
		if (!IsNumber(pNumber) || !*pName)
			continue;
		AddPatch(nSection == 2, static_cast<unsigned>(atoi(pNumber)), pName, TOptions());
	}
}

void CGusPatchSet::ParseTimidity(char* pText, unsigned nDepth)
{
	// Aktuální tabulka: 0 = jiná banka / sada, 1 = banka 0, 2 = sada bicích 0
	int nTable = 0;
	for (char *pNext = pText, *pLine = NextLine(pNext); pLine; pLine = NextLine(pNext))
	{
		char* pComment = strchr(pLine, '#');
		if (pComment)
			*pComment = '\0';
		char* p = pLine;
		const char* pWord = NextWord(p);
		if (!pWord)
			continue;

		if (!strcmp(pWord, "dir"))
		{
			const char* pDir = NextWord(p);
			if (pDir && m_nDirs < MaxDirs)
			{
				if (strchr(pDir, ':'))
					snprintf(m_Dirs[m_nDirs++], sizeof(m_Dirs[0]), "%s", pDir);
				else
					snprintf(m_Dirs[m_nDirs++], sizeof(m_Dirs[0]), "%s/%s", m_Directory, pDir[0] == '/' ? pDir + 1 : pDir);
			}
		}
		else if (!strcmp(pWord, "source"))
		{
			const char* pFile = NextWord(p);
			if (pFile)
			{
				char Path[192];
				snprintf(Path, sizeof(Path), "%s/%s", m_Directory, pFile);
				ParseConfig(Path, nDepth + 1);
			}
		}
		else if (!strcmp(pWord, "bank") || !strcmp(pWord, "drumset"))
		{
			const char* pNumber = NextWord(p);
			const bool bZero = pNumber && atoi(pNumber) == 0;
			nTable = !bZero ? 0 : pWord[0] == 'b' ? 1 : 2;
		}
		else if (IsNumber(pWord) && nTable)
		{
			const unsigned nNumber = static_cast<unsigned>(atoi(pWord));
			const char* pName = NextWord(p);
			if (!pName || nNumber >= Programs)
				continue;

			TOptions Options;
			Options.bNormalize = true;
			while (const char* pOption = NextWord(p))
			{
				const char* pValue = strchr(pOption, '=');
				if (!pValue)
					continue;
				++pValue;
				if (!strncmp(pOption, "amp=", 4))
					Options.nAmp = atoi(pValue);
				else if (!strncmp(pOption, "note=", 5))
					Options.nNote = atoi(pValue) & 0x7F;
				else if (!strncmp(pOption, "pan=", 4))
				{
					// left / right / center, nebo -100..100 (TiMidity)
					if (!strcmp(pValue, "center"))
						Options.nPan = 64;
					else if (!strcmp(pValue, "left"))
						Options.nPan = 0;
					else if (!strcmp(pValue, "right"))
						Options.nPan = 127;
					else
					{
						const int nPan = atoi(pValue);
						Options.nPan = nPan < -100 ? 0 : nPan > 100 ? 127 : (nPan + 100) * 127 / 200;
					}
				}
				else if (!strncmp(pOption, "keep=", 5) || !strncmp(pOption, "strip=", 6))
				{
					const int nKeep = pOption[0] == 'k' ? 1 : 0;
					if (!strcmp(pValue, "loop"))
						Options.nKeepLoop = nKeep;
					else if (!strcmp(pValue, "env"))
						Options.nKeepEnv = nKeep;
				}
			}
			AddPatch(nTable == 2, nNumber, pName, Options);
		}
	}
}

uint8_t* CGusPatchSet::ReadPatchFile(const char* pName, size_t& nSize)
{
	char Path[192];
	const bool bHasExtension = strlen(pName) > 4 && !strcasecmp(pName + strlen(pName) - 4, ".pat");

	// Složky z "dir" (poslední má přednost), pak složka sady; ultrasnd.ini
	// ovladače Gravis má patche ve stejné složce (nebo v podsložce midi)
	for (int i = static_cast<int>(m_nDirs); i >= -1; --i)
	{
		const char* pDir = i == static_cast<int>(m_nDirs) ? nullptr : i >= 0 ? m_Dirs[i] : m_Directory;
		if (i == static_cast<int>(m_nDirs))
		{
			if (!strchr(pName, ':'))
				continue;
			snprintf(Path, sizeof(Path), "%s%s", pName, bHasExtension ? "" : ".pat");
		}
		else
			snprintf(Path, sizeof(Path), "%s/%s%s", pDir, pName, bHasExtension ? "" : ".pat");
		if (uint8_t* pData = m_pRead(Path, nSize))
			return pData;
	}
	if (!m_bTimidity)
	{
		snprintf(Path, sizeof(Path), "%s/midi/%s%s", m_Directory, pName, bHasExtension ? "" : ".pat");
		return m_pRead(Path, nSize);
	}
	return nullptr;
}

void CGusPatchSet::AddPatch(bool bDrum, unsigned nNumber, const char* pName, const TOptions& Options)
{
	if (nNumber >= Programs)
		return;
	size_t nSize = 0;
	uint8_t* pData = ReadPatchFile(pName, nSize);
	if (!pData)
	{
		++m_nMissing;
		return;
	}
	const char* pError = nullptr;
	TGusPatch* pPatch = ParsePatch(pData, nSize, bDrum, Options, pError);
	delete[] pData;
	if (!pPatch)
	{
		++m_nMissing;
		return;
	}

	TGusPatch*& pSlot = bDrum ? m_pDrums[nNumber] : m_pMelodic[nNumber];
	if (pSlot)
	{
		m_nDataBytes -= pSlot->nBytes;
		FreePatch(pSlot);
		--m_nPatches;
	}
	// Název patche (bez cesty a přípony) pro výpisy
	const char* pBase = strrchr(pName, '/');
	pBase = pBase ? pBase + 1 : pName;
	snprintf(pPatch->Name, sizeof(pPatch->Name), "%s", pBase);
	char* pDot = strrchr(pPatch->Name, '.');
	if (pDot)
		*pDot = '\0';
	pSlot = pPatch;
	++m_nPatches;
	m_nDataBytes += pPatch->nBytes;
}
