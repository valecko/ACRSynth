//
// rdpicodata.cpp
//
// ACRSynth: data of the Pico RD instrument (PicoFaceRD), see rdpicodata.h.
//
// Převod podle tools/rd_extract (PicoVintageSynthCollection, Michi71, GPLv3+):
// - rozházení adres a dat programové ROM a IC18 = rd_descramble.py (tabulky
//   linek podle rdpiano, Giulio Zausa),
// - banky vzorků = rd_make_rom.py; vlny dekóduje SoundChip enginu MKS-20
//   (rdpiano, totéž, s čím rd_descramble.py ověřoval) a tabulky phase_exp a
//   samples_exp jsou z jeho konstruktoru (rd_chip_tables.bin.xz jsou tytéž
//   konstanty),
// - balíček .rdp = rd_make_packs.py + rd_parse.py (část, kterou balíček potřebuje).
// Host test tests/pico/pico_rd_test.cpp porovnává výsledek bajt po bajtu se
// skripty na syntetické sadě ROM.
//
// This file is part of ACRSynth (mt32-pi fork), GPLv3+.
//

#include "synth/rdpicodata.h"

#include <cstring>
#include <new>

#include "synth/mks20/mks20core.h"
#include "synth/mks20/sound_chip.h"

namespace
{
	// rd_descramble.py: zdrojový bit pro každý výstupní bit, od nejvyššího (bitswap MAME)
	const uint8_t AddrCpuB[] = {13, 12, 11, 8, 9, 10, 7, 6, 5, 4, 3, 2, 1, 0};
	const uint8_t AddrParams[] = {16, 15, 13, 12, 14, 11, 8, 9, 10, 7, 6, 5, 4, 3, 2, 1, 0};
	const uint8_t DataCpuB[] = {7, 0, 6, 1, 5, 2, 4, 3};

	template <size_t N> uint32_t BitSwap(uint32_t nValue, const uint8_t (&Order)[N])
	{
		uint32_t nOut = 0;
		for (size_t nShift = 0; nShift < N; ++nShift)
			nOut |= ((nValue >> Order[N - 1 - nShift]) & 1) << nShift;
		return nOut;
	}

	template <size_t N> void Descramble(const uint8_t* pRaw, uint8_t* pOut, size_t nSize, const uint8_t (&Order)[N])
	{
		for (size_t i = 0; i < nSize; ++i)
			pOut[i] = static_cast<uint8_t>(BitSwap(pRaw[BitSwap(static_cast<uint32_t>(i), Order)], DataCpuB));
	}

	// rd_make_packs.py / README PicoFaceRD: začátky patchů v IC18 (tabulky patchů
	// z ROM: MKS-20 v programové ROM na $e82b, MK-80 na začátku IC18)
	const uint32_t PatchOffsets[CRDPicoData::PatchCount] = {
		0x000000, 0x008000, 0x010000, 0x018000, 0x003c20, 0x00ab50, 0x014260, 0x01bef0,
		0x000020, 0x008000, 0x010000, 0x018000, 0x002c00, 0x00b1f0, 0x012910, 0x0199f0,
	};
	// Sada vzorků patche (patchToRomSet emulátoru): 0 = MKS-20 A, 1 = MKS-20 B, 2 = MK-80
	const uint8_t SampleSet[CRDPicoData::PatchCount] = {0, 0, 0, 1, 1, 1, 1, 1, 2, 2, 2, 2, 2, 2, 2, 2};

	// RD_Synth_Bridge_v2.cpp: kmitočet a názvy patchů
	const unsigned SampleRates[CRDPicoData::PatchCount] = {
		20000, 20000, 20000, 32000, 32000, 20000, 20000, 32000,
		20000, 20000, 20000, 32000, 20000, 20000, 32000, 20000,
	};
	const char* const PatchNames[CRDPicoData::PatchCount] = {
		"MKS-20 Piano 1", "MKS-20 Piano 2",  "MKS-20 Piano 3",  "MKS-20 Harpsichord",
		"MKS-20 Clavi",   "MKS-20 Vibraphone", "MKS-20 E-Piano 1", "MKS-20 E-Piano 2",
		"MK-80 Classic",  "MK-80 Special",   "MK-80 Blend",     "MK-80 Contemporary",
		"MK-80 A.Piano 1", "MK-80 A.Piano 2", "MK-80 Clavi",     "MK-80 Vibraphone",
	};

	// rd_parse.py
	constexpr uint32_t ProgBase = 0xE000;
	constexpr uint32_t CurveTable = 0xED9D;
	constexpr unsigned FirstNote = 21, LastNote = 108;

	struct TRom
	{
		const uint8_t* pProg;
		const uint8_t* pPrm;
		uint32_t a5, a7, a9, nBank;

		// Bajt IC18 na offsetu (false = mimo ROM)
		bool Prm(int64_t nOffset, uint8_t& nValue) const
		{
			if (nOffset < 0 || nOffset >= static_cast<int64_t>(CMKS20Core::ParamsRomSize))
				return false;
			nValue = pPrm[nOffset];
			return true;
		}

		// rom.curve(which, index); false tam, kde rd_parse.py končí chybou
		bool Curve(unsigned nWhich, unsigned nIndex, uint8_t& nValue) const
		{
			const uint32_t nAt = CurveTable - ProgBase + 2 * nWhich;
			if (nAt + 1 >= CMKS20Core::ProgramRomSize)
				return false;
			const int32_t nOff = static_cast<int32_t>((pProg[nAt] << 8) | pProg[nAt + 1]) - static_cast<int32_t>(ProgBase) +
			                     static_cast<int32_t>(nIndex);
			if (nOff < 0 || nOff >= static_cast<int32_t>(CMKS20Core::ProgramRomSize))
				return false;
			nValue = pProg[nOff];
			return true;
		}
	};

	unsigned ZoneOf(unsigned nNote)
	{
		int z = static_cast<int>(nNote) - 0x0F;
		while (z < 0)
			z += 12;
		while (z > 0x62)
			z -= 12;
		return static_cast<unsigned>(z);
	}

	void Put16(std::vector<uint8_t>& Out, unsigned nValue)
	{
		Out.push_back(static_cast<uint8_t>(nValue));
		Out.push_back(static_cast<uint8_t>(nValue >> 8));
	}

	struct TReadContext
	{
		CRDPicoData::TReadFile pReadFile;
		void* pContext;
	};
	bool ReadRomFile(const char* pName, uint8_t* pBuffer, size_t nSize, void* pContext)
	{
		const TReadContext* pRead = static_cast<const TReadContext*>(pContext);
		return pRead->pReadFile(pName, pBuffer, nSize, pRead->pContext);
	}
}

CRDPicoData::CRDPicoData()
	: m_pProgram(nullptr),
	  m_pParams{},
	  m_pBanks{},
	  m_pPhaseExp(nullptr),
	  m_pSamplesExp(nullptr),
	  m_pMissing(nullptr)
{
}

CRDPicoData::~CRDPicoData()
{
	Free();
}

void CRDPicoData::Free()
{
	delete[] m_pProgram;
	m_pProgram = nullptr;
	for (uint8_t*& pParams : m_pParams)
	{
		delete[] pParams;
		pParams = nullptr;
	}
	for (uint32_t*& pBank : m_pBanks)
	{
		delete[] pBank;
		pBank = nullptr;
	}
	delete[] m_pPhaseExp;
	m_pPhaseExp = nullptr;
	delete[] m_pSamplesExp;
	m_pSamplesExp = nullptr;
}

size_t CRDPicoData::GetMemoryBytes() const
{
	size_t nBytes = m_pProgram ? CMKS20Core::ProgramRomSize : 0;
	for (const uint8_t* pParams : m_pParams)
		nBytes += pParams ? CMKS20Core::ParamsRomSize : 0;
	for (const uint32_t* pBank : m_pBanks)
		nBytes += pBank ? BankSize * 4 : 0;
	nBytes += m_pPhaseExp ? PhaseExpSize * 4 : 0;
	nBytes += m_pSamplesExp ? SamplesExpSize * 2 : 0;
	return nBytes;
}

const char* CRDPicoData::GetPatchName(unsigned nPatch)
{
	return nPatch < PatchCount ? PatchNames[nPatch] : "";
}

unsigned CRDPicoData::GetSampleRate(unsigned nPatch)
{
	return nPatch < PatchCount ? SampleRates[nPatch] : SampleRates[0];
}

// rd_make_rom.py: banka = 4 bajty na vzorek (exp, znaménko, delta, znaménko);
// dekódování vln a tabulky čipu dělá SoundChip enginu MKS-20 (1,1 MB, jen dočasně)
bool CRDPicoData::BuildBanks(const uint8_t* const* pWave, unsigned nBank, bool bTables)
{
	SoundChip* pChip = new (std::nothrow) SoundChip(pWave[0], pWave[1], pWave[2]);
	uint32_t* pBank = new (std::nothrow) uint32_t[BankSize];
	if (!pChip || !pBank)
	{
		delete pChip;
		delete[] pBank;
		return false;
	}

	const uint16_t* pExp = pChip->get_samples_exp();
	const bool* pExpSign = pChip->get_samples_exp_sign();
	const uint16_t* pDelta = pChip->get_samples_delta();
	const bool* pDeltaSign = pChip->get_samples_delta_sign();
	for (size_t i = 0; i < BankSize; ++i)
		pBank[i] = (pExp[i] & 0x3FFFu) | (pExpSign[i] ? 1u << 14 : 0u) | ((pDelta[i] & 0x1FFu) << 15) |
		           (pDeltaSign[i] ? 1u << 24 : 0u);
	m_pBanks[nBank] = pBank;

	bool bOk = true;
	if (bTables)
	{
		m_pPhaseExp = new (std::nothrow) uint32_t[PhaseExpSize];
		m_pSamplesExp = new (std::nothrow) uint16_t[SamplesExpSize];
		bOk = m_pPhaseExp && m_pSamplesExp;
		if (bOk)
		{
			memcpy(m_pPhaseExp, pChip->get_phase_exp_table(), PhaseExpSize * 4);
			memcpy(m_pSamplesExp, pChip->get_samples_exp_table(), SamplesExpSize * 2);
		}
	}

	// Sada B MKS-20: stejný čip, jen jiné vlny
	if (bOk && nBank == 0 && pWave[3])
	{
		pChip->load_samples(pWave[3], pWave[4], pWave[5]);
		uint32_t* pBankB = new (std::nothrow) uint32_t[BankSize];
		bOk = pBankB != nullptr;
		if (bOk)
		{
			for (size_t i = 0; i < BankSize; ++i)
				pBankB[i] = (pExp[i] & 0x3FFFu) | (pExpSign[i] ? 1u << 14 : 0u) | ((pDelta[i] & 0x1FFu) << 15) |
				            (pDeltaSign[i] ? 1u << 24 : 0u);
			m_pBanks[1] = pBankB;
		}
	}

	delete pChip;
	return bOk;
}

bool CRDPicoData::Load(TReadFile pReadFile, void* pContext)
{
	Free();
	m_pMissing = nullptr;

	TReadContext Read = {pReadFile, pContext};
	bool bAny = false;
	for (unsigned nModel = 0; nModel < 2; ++nModel)
	{
		const CMKS20Core::TModel Model = nModel ? CMKS20Core::ModelMK80 : CMKS20Core::ModelMKS20;
		CMKS20RomSet Roms;
		if (!Roms.Load(Model, ReadRomFile, &Read))
		{
			if (nModel == 0)
				m_pMissing = Roms.GetMissing();
			continue;
		}

		const CMKS20Core::TRoms& R = Roms.GetRoms();
		if (!m_pProgram)
		{
			m_pProgram = new (std::nothrow) uint8_t[CMKS20Core::ProgramRomSize];
			if (!m_pProgram)
				break;
			Descramble(R.pProgram, m_pProgram, CMKS20Core::ProgramRomSize, AddrCpuB);
		}
		m_pParams[nModel] = new (std::nothrow) uint8_t[CMKS20Core::ParamsRomSize];
		if (!m_pParams[nModel])
			break;
		Descramble(R.pParams, m_pParams[nModel], CMKS20Core::ParamsRomSize, AddrParams);

		// MKS-20: banky 0 a 1 (sada B je v pWave[1]), MK-80: banka 2
		const uint8_t* Wave[6] = {R.pWave[0][0], R.pWave[0][1], R.pWave[0][2], nullptr, nullptr, nullptr};
		if (nModel == 0)
			for (unsigned c = 0; c < 3; ++c)
				Wave[3 + c] = R.pWave[1][c];
		if (!BuildBanks(Wave, nModel ? 2 : 0, !m_pPhaseExp))
		{
			delete[] m_pParams[nModel];
			m_pParams[nModel] = nullptr;
			break;
		}
		bAny = true;
	}

	if (!bAny)
		Free();
	return bAny;
}

bool CRDPicoData::MakePack(unsigned nPatch, std::vector<uint8_t>& Pack) const
{
	Pack.clear();
	if (!HasPatch(nPatch))
		return false;

	TRom Rom;
	Rom.pProg = m_pProgram;
	Rom.pPrm = m_pParams[nPatch / PatchesPerModel];
	Rom.a5 = PatchOffsets[nPatch];
	Rom.a7 = Rom.a5 + 0x100;
	Rom.a9 = Rom.a7 + 0x81F;
	Rom.nBank = Rom.a5 >> 15;

	// Hlavička: "RDP3", verze 1, patch, sada vzorků, počet not; mapa velocity
	// (256 B z IC18) a 16 křivek po 64 B z programové ROM
	const uint8_t Magic[] = {'R', 'D', 'P', '3', 1, 0, 0, 0};
	Pack.assign(Magic, Magic + sizeof(Magic));
	Pack.push_back(static_cast<uint8_t>(nPatch));
	Pack.push_back(SampleSet[nPatch]);
	Put16(Pack, LastNote - FirstNote + 1);
	if (Rom.a5 + 256 > CMKS20Core::ParamsRomSize)
		return false;
	Pack.insert(Pack.end(), Rom.pPrm + Rom.a5, Rom.pPrm + Rom.a5 + 256);
	for (unsigned nWhich = 0; nWhich < 16; ++nWhich)
		for (unsigned i = 0; i < 64; ++i)
		{
			uint8_t nValue;
			if (!Rom.Curve(nWhich, i, nValue))
				return false;
			Pack.push_back(nValue);
		}

	// rd_parse.parse(rom, note, 127): vrstva a index křivky z mapy velocity
	uint8_t c0;
	if (!Rom.Prm(Rom.a5 + 127, c0))
		return false;
	const unsigned nLayer = (c0 & 0x80) ? 2 : 0;
	const unsigned c1 = ((c0 << 1) & 0xFF) >> 2;

	for (unsigned nNote = FirstNote; nNote <= LastNote; ++nNote)
	{
		const uint32_t nZoneBase = Rom.a7 + ZoneOf(nNote) * 21;
		uint8_t nBlockIndex;
		if (!Rom.Prm(nZoneBase, nBlockIndex))
			return false;
		const uint32_t nBlock = Rom.a9 + nBlockIndex * 70u;

		const size_t nNoteAt = Pack.size();
		Pack.push_back(static_cast<uint8_t>(nNote));
		Pack.push_back(0);
		unsigned nParts = 0;
		for (unsigned p = 0; p < 10; ++p)
		{
			const uint32_t nRec = nBlock + p * 7;
			uint8_t Rec[7], PitchHi, PitchLo;
			for (unsigned k = 0; k < 7; ++k)
				if (!Rom.Prm(nRec + k, Rec[k]))
					return false;
			if (!Rom.Prm(nZoneBase + 1 + p * 2, PitchHi) || !Rom.Prm(nZoneBase + 2 + p * 2, PitchLo))
				return false;
			const unsigned nPtr = (Rec[2] << 8) | Rec[3];
			if (nPtr == 0)
				continue; // část, kterou zóna nepoužívá

			// parse() čte křivku tvrdé (+4) nebo měkké (+5) vrstvy – jen kontrola jako ve skriptu
			uint8_t c3;
			if (!Rom.Curve(Rec[nLayer ? 4 : 5] >> 1, c1, c3))
				return false;

			// corner_chain: obě vrstvy do nulových rohů, delší z nich + 2 bajty
			if (nPtr < 0x4000)
				return false;
			const int64_t nBase = static_cast<int64_t>((nPtr - 0x4000) | (Rom.nBank << 15));
			unsigned nLongest = 0;
			for (unsigned nLayerAt : {0u, 2u})
			{
				int64_t nAt = nBase + nLayerAt;
				unsigned n = 0;
				while (n < 64)
				{
					uint8_t e0, e2;
					if (!Rom.Prm(nAt, e0) || !Rom.Prm(nAt + 2, e2))
						return false;
					++n;
					if (e0 == 0 && e2 == 0)
						break;
					nAt += 6;
				}
				if (n > nLongest)
					nLongest = n;
			}
			const int64_t nEnd = nBase + nLongest * 6 + 2;
			if (nEnd > static_cast<int64_t>(CMKS20Core::ParamsRomSize))
				return false;

			const unsigned nSelHard = Rec[4] >> 1, nSelSoft = Rec[5] >> 1;
			if (nSelSoft > 15)
				return false; // struct.pack("B") ve skriptu
			Pack.push_back(static_cast<uint8_t>(p));
			Pack.push_back(p < 9 ? 0 : 0xFF);
			Pack.push_back(0xFF); // ENV_OFFSET
			Put16(Pack, (PitchHi << 8) | PitchLo);
			Pack.push_back(Rec[0]); // wave >> 8
			Pack.push_back(Rec[1]); // wave & 0xFF
			Pack.push_back(Rec[6]); // release
			Pack.push_back(static_cast<uint8_t>((nSelHard & 0x0F) | (nSelSoft << 4)));
			Pack.push_back(static_cast<uint8_t>(nLongest));
			Pack.insert(Pack.end(), Rom.pPrm + nBase, Rom.pPrm + nEnd);
			++nParts;
		}
		Pack[nNoteAt + 1] = static_cast<uint8_t>(nParts);
	}
	return true;
}
