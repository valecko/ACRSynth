//
// ecwbank.cpp
//
// ACRSynth: engine AudioPCI – parser banky ECW, viz ecwbank.h.
//
// Rozložení souboru (little endian) podle ".ECW file specification 1.5"
// (J. N. Engelmann, public domain): hlavička 1932 B se seznamem oblastí, mapa
// bank (128 × u16 -> mapa programů), mapa bicích sad (128 × u16 -> mapa not),
// mapy programů / not (128 × u16 -> nástroj), nástroje (23 B), patche (76 B),
// pole 1 a 3 (patch -> první hlavička vzorku), hlavičky vzorků (16 B) a oblast
// 16bitových vzorků. Odchylky od specifikace podle měření skutečných bank:
// - fine tune vzorku je bez znaménka: coarse a fine tvoří u16 v 1/256 půltónu
// - pozice vzorků jsou v 1/16 vzorku (smyčky mohou mít zlomkovou délku)
// - flag >= 129: za koncem smyčky následuje (flag - 128) dalších rámců stejné
//   délky (postupně tmavší); smyčka hraje poslední z nich
//
// This file is part of ACRSynth (mt32-pi fork), GPLv3+.
//

#include "synth/audiopci/ecwbank.h"

#include <cstring>
#include <new>

namespace
{
	inline uint16_t U16(const uint8_t* p) { return static_cast<uint16_t>(p[0] | (p[1] << 8)); }
	inline uint32_t U32(const uint8_t* p)
	{
		return static_cast<uint32_t>(p[0]) | (static_cast<uint32_t>(p[1]) << 8) | (static_cast<uint32_t>(p[2]) << 16) |
		       (static_cast<uint32_t>(p[3]) << 24);
	}

	// Oblast souboru: offset a velikost musí ležet v souboru
	bool InFile(uint32_t nOffset, uint64_t nBytes, size_t nFileSize)
	{
		return nOffset <= nFileSize && nBytes <= nFileSize - nOffset;
	}

	void ParseEnvelope(const uint8_t* p, TEcwEnvelope& Env)
	{
		Env.nReleaseLevel = p[0];
		Env.nDelay = p[1];
		Env.nInitLevel = p[2];
		Env.nAttackTime = p[3];
		Env.nAttackLevel = p[4];
		Env.nDecayTime = p[5];
		Env.nDecayLevel = p[6];
		Env.nSustainTime = p[7];
		Env.nSustainLevel = p[8];
		Env.nReleaseTime = p[9];
		Env.nVelocity = p[10];
		// p[11] neznámý
		Env.nKeyScaling = p[12];
		Env.bNoRelease = p[13] != 0;
	}

	void ParseLayer(const uint8_t* p, TEcwLayer& Layer)
	{
		Layer.nPatch = U16(p);
		Layer.nLevel = static_cast<int8_t>(p[2]);
		Layer.nPan = static_cast<int8_t>(p[3]);
		Layer.nCoarse = static_cast<int8_t>(p[4]);
		Layer.nFine = static_cast<int8_t>(p[5]);
		Layer.nDelay = U16(p + 6);
		// p[8] neznámý (tremolo smyčce, bicí)
		Layer.nExclusiveGroup = p[9];
	}
}

CEcwBank::CEcwBank()
	: m_pFile(nullptr),
	  m_pWave(nullptr),
	  m_nWaveSamples(0),
	  m_BankMap{},
	  m_KitMap{},
	  m_pPatchMaps(nullptr),
	  m_nPatchMaps(0),
	  m_pDrumMaps(nullptr),
	  m_nDrumMaps(0),
	  m_pInstruments(nullptr),
	  m_nInstruments(0),
	  m_pPatches(nullptr),
	  m_nPatches(0),
	  m_pSamples(nullptr),
	  m_nSamples(0),
	  m_Name{}
{
}

CEcwBank::~CEcwBank()
{
	Free();
}

void CEcwBank::Free()
{
	delete[] m_pFile;
	delete[] m_pInstruments;
	delete[] m_pPatches;
	delete[] m_pSamples;
	m_pFile = nullptr;
	m_pInstruments = nullptr;
	m_pPatches = nullptr;
	m_pSamples = nullptr;
	m_pWave = nullptr;
	m_nWaveSamples = m_nInstruments = m_nPatches = m_nSamples = m_nPatchMaps = m_nDrumMaps = 0;
}

const char* CEcwBank::Load(uint8_t* pFile, size_t nSize)
{
	Free();
	m_pFile = pFile;
	const uint8_t* p = pFile;

	if (nSize < HeaderSize || memcmp(p, "ECLW", 4) != 0)
		return "Not an ECW bank";

	memcpy(m_Name, p + 0x60, 80);
	m_Name[80] = '\0';

	const uint32_t nBankOfs = U32(p + 0x704), nKitOfs = U32(p + 0x710);
	const uint32_t nPatchMapOfs = U32(p + 0x71C), nPatchMaps = U32(p + 0x724);
	const uint32_t nDrumMapOfs = U32(p + 0x728), nDrumMaps = U32(p + 0x730);
	const uint32_t nInstOfs = U32(p + 0x734), nInsts = U32(p + 0x73C);
	const uint32_t nPatchOfs = U32(p + 0x740), nPatches = U32(p + 0x748);
	const uint32_t nArray1Ofs = U32(p + 0x750), nArray1 = U32(p + 0x758);
	const uint32_t nArray3Ofs = U32(p + 0x768), nArray3 = U32(p + 0x770);
	const uint32_t nSampleOfs = U32(p + 0x774), nSamples = U32(p + 0x77C);
	const uint32_t nWaveOfs = U32(p + 0x784), nWaveBytes = U32(p + 0x788);

	if (!InFile(nBankOfs, 256, nSize) || !InFile(nKitOfs, 256, nSize) || !nPatchMaps || !nDrumMaps ||
	    !InFile(nPatchMapOfs, 256ull * nPatchMaps, nSize) || !InFile(nDrumMapOfs, 256ull * nDrumMaps, nSize) ||
	    !InFile(nInstOfs, 23ull * nInsts, nSize) || !InFile(nPatchOfs, 76ull * nPatches, nSize) ||
	    !InFile(nArray1Ofs, 2ull * nArray1, nSize) || !InFile(nArray3Ofs, 2ull * nArray3, nSize) ||
	    !InFile(nSampleOfs, 16ull * nSamples, nSize) || !InFile(nWaveOfs, nWaveBytes, nSize) || !nSamples)
		return "ECW: bad header";

	m_nPatchMaps = nPatchMaps;
	m_nDrumMaps = nDrumMaps;
	for (unsigned i = 0; i < 128; ++i)
	{
		m_BankMap[i] = U16(p + nBankOfs + 2 * i);
		m_KitMap[i] = U16(p + nKitOfs + 2 * i);
		if (m_BankMap[i] >= nPatchMaps)
			m_BankMap[i] = 0;
		if (m_KitMap[i] >= nDrumMaps)
			m_KitMap[i] = 0;
	}

	m_pInstruments = new (std::nothrow) TInstrument[nInsts ? nInsts : 1];
	m_pPatches = new (std::nothrow) TEcwPatch[nPatches ? nPatches : 1];
	m_pSamples = new (std::nothrow) TEcwSample[nSamples];
	if (!m_pInstruments || !m_pPatches || !m_pSamples)
		return "Out of memory";

	// Vzorky: pozice relativně k oblasti vzorků, smyčky s rámci ověřené proti konci
	const uint64_t nWaveEnd = static_cast<uint64_t>(nWaveBytes / 2) * 16;
	for (unsigned i = 0; i < nSamples; ++i)
	{
		const uint8_t* s = p + nSampleOfs + 16 * i;
		TEcwSample& Sample = m_pSamples[i];
		Sample.nMaxNote = s[0];
		Sample.nFlags = s[1];
		Sample.nRoot = U16(s + 2);
		Sample.nStart = U32(s + 4);
		Sample.nLoopStart = U32(s + 8);
		Sample.nLoopEnd = U32(s + 12);

		if (Sample.nStart >= nWaveEnd)
			return "ECW: bad sample";
		if (Sample.nLoopEnd > nWaveEnd)
			Sample.nLoopEnd = static_cast<uint32_t>(nWaveEnd);
		if (Sample.nLoopEnd <= Sample.nStart)
			return "ECW: bad sample";
		if (Sample.nLoopStart < Sample.nStart || Sample.nLoopStart >= Sample.nLoopEnd)
			Sample.nLoopStart = Sample.nStart;

		// Rámce smyčky: posun smyčky o (flag - 128) délek, pokud se vejde do oblasti
		if (Sample.nFlags > 128)
		{
			const uint64_t nShift = static_cast<uint64_t>(Sample.nFlags - 128) * (Sample.nLoopEnd - Sample.nLoopStart);
			if (Sample.nLoopEnd + nShift <= nWaveEnd)
			{
				Sample.nLoopStart += static_cast<uint32_t>(nShift);
				Sample.nLoopEnd += static_cast<uint32_t>(nShift);
			}
		}
	}

	for (unsigned i = 0; i < nPatches; ++i)
	{
		const uint8_t* s = p + nPatchOfs + 76 * i;
		TEcwPatch& Patch = m_pPatches[i];
		Patch.nPitchEnvDepth = static_cast<int8_t>(s[0x00]);
		Patch.nModSensitivity = s[0x01];
		Patch.nScale = s[0x02];
		// Pole 1 s hodnotou 0xFFFF (banky 2M a 4M) = patch bez vzorku, hraje ticho
		const uint16_t nCubby = U16(s + 0x0B);
		const uint16_t nArray3Index = nCubby < nArray1 ? U16(p + nArray1Ofs + 2 * nCubby) : 0xFFFF;
		Patch.nFirstSample = nArray3Index < nArray3 ? U16(p + nArray3Ofs + 2 * nArray3Index) : NoSample;
		if (Patch.nFirstSample >= nSamples)
			Patch.nFirstSample = NoSample;
		Patch.nSplitShift = static_cast<int8_t>(s[0x10]);
		ParseEnvelope(s + 0x1B, Patch.PitchEnv);
		ParseEnvelope(s + 0x39, Patch.AmpEnv);
		Patch.nVibratoDepth = s[0x48];
		Patch.nVibratoSpeed = s[0x49];
		Patch.nVibratoDelay = s[0x4A];
	}

	for (unsigned i = 0; i < nInsts; ++i)
	{
		const uint8_t* s = p + nInstOfs + 23 * i;
		TInstrument& Inst = m_pInstruments[i];
		memset(&Inst, 0, sizeof(Inst));
		Inst.nType = s[0];
		if (Inst.nType == 2)
		{
			Inst.nMode = s[1];
			Inst.nSplit = s[2];
			ParseLayer(s + 3, Inst.Layers[0]);
			ParseLayer(s + 13, Inst.Layers[1]);
			for (const TEcwLayer& Layer : Inst.Layers)
				if (Layer.nPatch >= nPatches)
					return "ECW: bad instrument";
		}
		else if (Inst.nType == 255)
		{
			for (unsigned k = 0; k < 7; ++k)
			{
				Inst.Targets[k] = U16(s + 2 + 3 * k);
				Inst.Limits[k] = s[4 + 3 * k];
				Inst.nTargets = k + 1;
				if (Inst.Targets[k] >= nInsts)
					return "ECW: bad instrument";
				if (Inst.Limits[k] >= 127)
					break;
			}
		}
	}

	m_pPatchMaps = p + nPatchMapOfs;
	m_pDrumMaps = p + nDrumMapOfs;
	m_nInstruments = nInsts;
	m_nPatches = nPatches;
	m_nSamples = nSamples;

	// 16bitové vzorky musí být zarovnané: soubor je načtený do bufferu o 1 B
	// delším (viz Load v audiopcisynth.cpp a v testu), lichá oblast se posune
	if (nWaveOfs & 1)
	{
		memmove(pFile + nWaveOfs + 1, pFile + nWaveOfs, nWaveBytes);
		m_pWave = reinterpret_cast<const int16_t*>(pFile + nWaveOfs + 1);
	}
	else
		m_pWave = reinterpret_cast<const int16_t*>(pFile + nWaveOfs);
	m_nWaveSamples = nWaveBytes / 2;
	return nullptr;
}

bool CEcwBank::FindInstrument(unsigned nInstrument, uint8_t nNote, TEcwNote& Note) const
{
	Note.nLayers = 0;

	// Rozdělení klaviatury (typ 255) může odkazovat na další rozdělení
	for (unsigned nDepth = 0; nDepth < 8; ++nDepth)
	{
		if (nInstrument >= m_nInstruments)
			return false;
		const TInstrument& Inst = m_pInstruments[nInstrument];
		if (Inst.nType == 2)
		{
			switch (Inst.nMode)
			{
				case 0: Note.Layers[Note.nLayers++] = Inst.Layers[0]; break;
				case 1:
					Note.Layers[Note.nLayers++] = Inst.Layers[0];
					Note.Layers[Note.nLayers++] = Inst.Layers[1];
					break;
				case 2: Note.Layers[Note.nLayers++] = Inst.Layers[nNote > Inst.nSplit ? 1 : 0]; break;
				case 3: Note.Layers[Note.nLayers++] = Inst.Layers[1]; break;
				default: break;
			}
			return Note.nLayers > 0;
		}
		if (Inst.nType != 255 || !Inst.nTargets)
			return false;

		unsigned k = 0;
		while (k + 1 < Inst.nTargets && nNote > Inst.Limits[k])
			++k;
		nInstrument = Inst.Targets[k];
	}
	return false;
}

bool CEcwBank::FindMelodic(uint8_t nBank, uint8_t nProgram, uint8_t nNote, TEcwNote& Note) const
{
	if (!m_pFile)
		return false;
	const unsigned nMap = m_BankMap[nBank & 0x7F];
	const unsigned nInstrument = U16(m_pPatchMaps + 256 * nMap + 2 * (nProgram & 0x7F));
	return FindInstrument(nInstrument, nNote, Note);
}

bool CEcwBank::FindDrum(uint8_t nKit, uint8_t nNote, TEcwNote& Note) const
{
	if (!m_pFile)
		return false;
	const unsigned nMap = m_KitMap[nKit & 0x7F];
	const unsigned nInstrument = U16(m_pDrumMaps + 256 * nMap + 2 * (nNote & 0x7F));
	return FindInstrument(nInstrument, nNote, Note);
}

const TEcwSample& CEcwBank::GetSample(const TEcwPatch& Patch, int nNote) const
{
	unsigned i = Patch.nFirstSample;
	while (m_pSamples[i].nMaxNote < 127 && nNote > m_pSamples[i].nMaxNote && i + 1 < m_nSamples)
		++i;
	return m_pSamples[i];
}
