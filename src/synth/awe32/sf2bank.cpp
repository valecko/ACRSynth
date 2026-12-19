//
// sf2bank.cpp
//
// ACRSynth: engine AWE32 – čtení SoundFontu 2, viz sf2bank.h.
//
// This file is part of ACRSynth (mt32-pi fork), GPLv3+.
//

#include "synth/awe32/sf2bank.h"

#include <cstring>

namespace
{
	constexpr size_t PhdrSize = 38;
	constexpr size_t BagSize = 4;
	constexpr size_t GenSize = 4;
	constexpr size_t InstSize = 22;
	constexpr size_t ShdrSize = 46;

	// Typ vzorku: bit 15 = vzorek v ROM
	constexpr uint16_t SampleTypeRom = 0x8000;

	inline uint16_t Get16(const uint8_t* p) { return static_cast<uint16_t>(p[0] | (p[1] << 8)); }
	inline uint32_t Get32(const uint8_t* p)
	{
		return static_cast<uint32_t>(p[0]) | (static_cast<uint32_t>(p[1]) << 8) | (static_cast<uint32_t>(p[2]) << 16) |
		       (static_cast<uint32_t>(p[3]) << 24);
	}

	struct TChunk
	{
		const uint8_t* pData;
		size_t nSize;
	};

	// Generátory platné jen v nástroji (v presetu se podle specifikace ignorují)
	bool IsInstrumentOnly(unsigned nGen)
	{
		switch (nGen)
		{
			case GenStartAddrsOffset:
			case GenEndAddrsOffset:
			case GenStartloopAddrsOffset:
			case GenEndloopAddrsOffset:
			case GenStartAddrsCoarseOffset:
			case GenEndAddrsCoarseOffset:
			case GenStartloopAddrsCoarseOffset:
			case GenKeynum:
			case GenVelocity:
			case GenEndloopAddrsCoarseOffset:
			case GenSampleModes:
			case GenExclusiveClass:
			case GenOverridingRootKey:
				return true;
			default:
				return false;
		}
	}

	void SetDefaults(int16_t* pGen)
	{
		memset(pGen, 0, sizeof(int16_t) * GenCount);
		pGen[GenInitialFilterFc] = 13500;
		for (unsigned nGen : {GenDelayModLFO, GenDelayVibLFO, GenDelayModEnv, GenAttackModEnv, GenHoldModEnv, GenDecayModEnv,
		                      GenReleaseModEnv, GenDelayVolEnv, GenAttackVolEnv, GenHoldVolEnv, GenDecayVolEnv, GenReleaseVolEnv})
			pGen[nGen] = -12000;
		pGen[GenKeynum] = -1;
		pGen[GenVelocity] = -1;
		pGen[GenScaleTuning] = 100;
		pGen[GenOverridingRootKey] = -1;
		pGen[GenKeyRange] = 127 << 8;
		pGen[GenVelRange] = 127 << 8;
	}

	inline int16_t Clamp16(int nValue)
	{
		return static_cast<int16_t>(nValue < -32768 ? -32768 : nValue > 32767 ? 32767 : nValue);
	}

	void CopyName(char* pDest, const uint8_t* pSource)
	{
		memcpy(pDest, pSource, 20);
		pDest[20] = '\0';
		// Mezery na konci (Vienna) pryč
		for (int i = 19; i >= 0 && (pDest[i] == ' ' || pDest[i] == '\0'); --i)
			pDest[i] = '\0';
	}
}

CSf2Bank::CSf2Bank()
	: m_Name{},
	  m_pSampleData(nullptr),
	  m_nSampleWords(0),
	  m_bUsesRom(false),
	  m_bUsesRam(false)
{
}

const TSf2Preset* CSf2Bank::FindPreset(uint16_t nBank, uint8_t nProgram) const
{
	for (const TSf2Preset& Preset : m_Presets)
		if (Preset.nBank == nBank && Preset.nProgram == nProgram)
			return &Preset;
	return nullptr;
}

const char* CSf2Bank::Load(const uint8_t* pData, size_t nSize)
{
	m_Presets.clear();
	m_Regions.clear();
	m_Samples.clear();
	m_pSampleData = nullptr;
	m_nSampleWords = 0;
	m_bUsesRom = m_bUsesRam = false;
	strcpy(m_Name, "");

	if (nSize < 12 || memcmp(pData, "RIFF", 4) || memcmp(pData + 8, "sfbk", 4))
		return "not a SoundFont";

	TChunk Phdr{}, Pbag{}, Pgen{}, Inst{}, Ibag{}, Igen{}, Shdr{}, Smpl{};
	uint16_t nVersion = 0;

	// Bloky LIST INFO / sdta / pdta
	const size_t nEnd = Get32(pData + 4) + 8 < nSize ? Get32(pData + 4) + 8 : nSize;
	for (size_t nPos = 12; nPos + 8 <= nEnd;)
	{
		const size_t nChunk = Get32(pData + nPos + 4);
		if (nPos + 8 + nChunk > nEnd)
			return "truncated file";
		if (!memcmp(pData + nPos, "LIST", 4) && nChunk >= 4)
		{
			const size_t nListEnd = nPos + 8 + nChunk;
			for (size_t nSub = nPos + 12; nSub + 8 <= nListEnd;)
			{
				const uint8_t* pId = pData + nSub;
				const size_t nSubSize = Get32(pData + nSub + 4);
				if (nSub + 8 + nSubSize > nListEnd)
					return "truncated chunk";
				const TChunk Chunk{pData + nSub + 8, nSubSize};
				if (!memcmp(pId, "ifil", 4) && nSubSize >= 4)
					nVersion = Get16(Chunk.pData);
				else if (!memcmp(pId, "INAM", 4))
				{
					const size_t nCopy = nSubSize < sizeof(m_Name) - 1 ? nSubSize : sizeof(m_Name) - 1;
					memcpy(m_Name, Chunk.pData, nCopy);
					m_Name[nCopy] = '\0';
				}
				else if (!memcmp(pId, "smpl", 4)) Smpl = Chunk;
				else if (!memcmp(pId, "phdr", 4)) Phdr = Chunk;
				else if (!memcmp(pId, "pbag", 4)) Pbag = Chunk;
				else if (!memcmp(pId, "pgen", 4)) Pgen = Chunk;
				else if (!memcmp(pId, "inst", 4)) Inst = Chunk;
				else if (!memcmp(pId, "ibag", 4)) Ibag = Chunk;
				else if (!memcmp(pId, "igen", 4)) Igen = Chunk;
				else if (!memcmp(pId, "shdr", 4)) Shdr = Chunk;
				nSub += 8 + nSubSize + (nSubSize & 1);
			}
		}
		nPos += 8 + nChunk + (nChunk & 1);
	}

	if (nVersion == 1)
		return "SoundFont 1 (SBK) not supported";
	if (Phdr.nSize < 2 * PhdrSize || Pbag.nSize < BagSize || Pgen.nSize < GenSize || Inst.nSize < 2 * InstSize ||
	    Ibag.nSize < BagSize || Igen.nSize < GenSize || Shdr.nSize < 2 * ShdrSize)
		return "missing preset data";

	const size_t nPresets = Phdr.nSize / PhdrSize - 1; // bez koncového EOP
	const size_t nPbags = Pbag.nSize / BagSize;
	const size_t nPgens = Pgen.nSize / GenSize;
	const size_t nInsts = Inst.nSize / InstSize - 1;
	const size_t nIbags = Ibag.nSize / BagSize;
	const size_t nIgens = Igen.nSize / GenSize;
	const size_t nSamples = Shdr.nSize / ShdrSize - 1;

	m_pSampleData = Smpl.pData;
	m_nSampleWords = Smpl.nSize / 2;

	// Vzorky
	m_Samples.resize(nSamples);
	for (size_t i = 0; i < nSamples; ++i)
	{
		const uint8_t* p = Shdr.pData + i * ShdrSize;
		TSf2Sample& Sample = m_Samples[i];
		CopyName(Sample.Name, p);
		Sample.nStart = Get32(p + 20);
		Sample.nEnd = Get32(p + 24);
		Sample.nLoopStart = Get32(p + 28);
		Sample.nLoopEnd = Get32(p + 32);
		Sample.nSampleRate = Get32(p + 36);
		Sample.nOriginalPitch = p[40];
		Sample.nPitchCorrection = static_cast<int8_t>(p[41]);
		Sample.bRom = (Get16(p + 44) & SampleTypeRom) != 0;
		if (!Sample.bRom && (Sample.nEnd > m_nSampleWords || Sample.nStart > Sample.nEnd))
			return "sample outside smpl";
	}

	// Generátory jedné zóny (bag) do pole; vrací poslední generátor zóny
	auto ReadZone = [](const TChunk& Bags, const TChunk& Gens, size_t nGens, size_t nBag, int16_t* pGen) -> int {
		const size_t nFirst = Get16(Bags.pData + nBag * BagSize);
		const size_t nLast = Get16(Bags.pData + (nBag + 1) * BagSize);
		int nLastGen = -1;
		for (size_t g = nFirst; g < nLast && g < nGens; ++g)
		{
			const uint8_t* p = Gens.pData + g * GenSize;
			const unsigned nOper = Get16(p);
			if (nOper >= GenCount)
				continue;
			pGen[nOper] = static_cast<int16_t>(Get16(p + 2));
			nLastGen = static_cast<int>(nOper);
		}
		return nLastGen;
	};

	for (size_t p = 0; p < nPresets; ++p)
	{
		const uint8_t* pHdr = Phdr.pData + p * PhdrSize;
		TSf2Preset Preset;
		CopyName(Preset.Name, pHdr);
		Preset.nProgram = Get16(pHdr + 20);
		Preset.nBank = Get16(pHdr + 22);
		Preset.nFirstRegion = static_cast<uint32_t>(m_Regions.size());

		const size_t nBagFirst = Get16(pHdr + 24);
		const size_t nBagLast = Get16(pHdr + PhdrSize + 24);
		if (nBagLast > nPbags - 1 || nBagFirst > nBagLast)
			return "bad preset zones";

		// Globální zóna presetu: relativní hodnoty (výchozí 0), rozsahy 0-127
		int16_t GlobalGen[GenCount] = {};
		GlobalGen[GenKeyRange] = 127 << 8;
		GlobalGen[GenVelRange] = 127 << 8;

		for (size_t b = nBagFirst; b < nBagLast; ++b)
		{
			int16_t PresetGen[GenCount];
			memcpy(PresetGen, GlobalGen, sizeof(PresetGen));
			const int nLast = ReadZone(Pbag, Pgen, nPgens, b, PresetGen);
			if (nLast != GenInstrument)
			{
				// Bez nástroje: globální zóna jen jako první
				if (b == nBagFirst)
					memcpy(GlobalGen, PresetGen, sizeof(GlobalGen));
				continue;
			}

			const size_t nInst = static_cast<uint16_t>(PresetGen[GenInstrument]);
			if (nInst >= nInsts)
				continue;
			const uint8_t* pInst = Inst.pData + nInst * InstSize;
			const size_t nIbagFirst = Get16(pInst + 20);
			const size_t nIbagLast = Get16(pInst + InstSize + 20);
			if (nIbagLast > nIbags - 1 || nIbagFirst > nIbagLast)
				return "bad instrument zones";

			int16_t InstGlobal[GenCount];
			SetDefaults(InstGlobal);
			for (size_t ib = nIbagFirst; ib < nIbagLast; ++ib)
			{
				int16_t Gen[GenCount];
				memcpy(Gen, InstGlobal, sizeof(Gen));
				const int nLastInst = ReadZone(Ibag, Igen, nIgens, ib, Gen);
				if (nLastInst != GenSampleID)
				{
					if (ib == nIbagFirst)
						memcpy(InstGlobal, Gen, sizeof(InstGlobal));
					continue;
				}

				const size_t nSample = static_cast<uint16_t>(Gen[GenSampleID]);
				if (nSample >= nSamples)
					continue;

				// Průnik rozsahů nástroje a presetu
				TSf2Region Region;
				const auto Lo = [](int16_t n) { return static_cast<uint8_t>(n & 0xFF); };
				const auto Hi = [](int16_t n) { return static_cast<uint8_t>((n >> 8) & 0xFF); };
				Region.nKeyLo = Lo(Gen[GenKeyRange]) > Lo(PresetGen[GenKeyRange]) ? Lo(Gen[GenKeyRange]) : Lo(PresetGen[GenKeyRange]);
				Region.nKeyHi = Hi(Gen[GenKeyRange]) < Hi(PresetGen[GenKeyRange]) ? Hi(Gen[GenKeyRange]) : Hi(PresetGen[GenKeyRange]);
				Region.nVelLo = Lo(Gen[GenVelRange]) > Lo(PresetGen[GenVelRange]) ? Lo(Gen[GenVelRange]) : Lo(PresetGen[GenVelRange]);
				Region.nVelHi = Hi(Gen[GenVelRange]) < Hi(PresetGen[GenVelRange]) ? Hi(Gen[GenVelRange]) : Hi(PresetGen[GenVelRange]);
				if (Region.nKeyLo > Region.nKeyHi || Region.nVelLo > Region.nVelHi)
					continue;

				// Generátory presetu se přičtou (kromě rozsahů, odkazů a generátorů jen pro nástroj)
				for (unsigned g = 0; g < GenCount; ++g)
				{
					if (g == GenKeyRange || g == GenVelRange || g == GenInstrument || g == GenSampleID || IsInstrumentOnly(g))
						continue;
					Gen[g] = Clamp16(Gen[g] + PresetGen[g]);
				}

				Region.nSample = static_cast<uint16_t>(nSample);
				memcpy(Region.Gen, Gen, sizeof(Region.Gen));
				m_Regions.push_back(Region);
				if (m_Samples[nSample].bRom)
					m_bUsesRom = true;
				else
					m_bUsesRam = true;
			}
		}

		Preset.nRegions = static_cast<uint32_t>(m_Regions.size()) - Preset.nFirstRegion;
		m_Presets.push_back(Preset);
	}

	if (m_Presets.empty() || m_Regions.empty())
		return "no playable presets";
	return nullptr;
}
