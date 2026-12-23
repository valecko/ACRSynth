//
// rdpicodata.h
//
// ACRSynth: data of the Pico RD instrument (PicoFaceRD) built at run time from
// the user's MKS-20 / MK-80 ROM set – the same files as the MKS-20 engine (54)
// reads from mks20/. Replaces the offline tools of PicoVintageSynthCollection
// (tools/rd_extract: rd_make_rom.py and rd_make_packs.py, kept in
// tools/rd_extract/ as the reference): sample banks packed into 32 bits, the
// chip's two tables and the .rdp pack of a patch. Nothing derived from the ROMs
// is written anywhere. Without Circle (host test tests/pico/pico_rd_test.cpp).
//
// This file is part of ACRSynth (mt32-pi fork), GPLv3+.
//

#ifndef _rdpicodata_h
#define _rdpicodata_h

#include <cstddef>
#include <cstdint>
#include <vector>

class CRDPicoData
{
public:
	// Přečte celý soubor pName přesně o velikosti nSize (false = chybí nebo jiná velikost)
	typedef bool (*TReadFile)(const char* pName, uint8_t* pBuffer, size_t nSize, void* pContext);

	static constexpr unsigned PatchCount = 16;    // 0-7 MKS-20, 8-15 MK-80
	static constexpr unsigned PatchesPerModel = 8;
	static constexpr size_t BankSize = 0x20000;   // vzorků v bance
	static constexpr size_t PhaseExpSize = 0x10000;
	static constexpr size_t SamplesExpSize = 0x8000;

	CRDPicoData();
	~CRDPicoData();

	// Načte ROM obou modelů, které jsou celé; false = žádný (GetMissing)
	bool Load(TReadFile pReadFile, void* pContext);
	bool HasModel(unsigned nModel) const { return nModel < 2 && m_pParams[nModel]; }
	bool HasPatch(unsigned nPatch) const { return nPatch < PatchCount && HasModel(nPatch / PatchesPerModel); }
	// První chybějící soubor MKS-20 po neúspěšném Load()
	const char* GetMissing() const { return m_pMissing; }

	// Balíček .rdp (RDP3) patche jako tools/rd_extract/rd_make_packs.py; false = ROM
	// nedává smysl (stejné případy, kde skript skončí chybou)
	bool MakePack(unsigned nPatch, std::vector<uint8_t>& Pack) const;

	const uint32_t* GetPhaseExpTable() const { return m_pPhaseExp; }
	const uint16_t* GetSamplesExpTable() const { return m_pSamplesExp; }
	// Banka 0 = MKS-20 sada A, 1 = MKS-20 sada B, 2 = MK-80 (nullptr = model chybí)
	const uint32_t* GetBank(unsigned nBank) const { return nBank < 3 ? m_pBanks[nBank] : nullptr; }
	size_t GetMemoryBytes() const;

	static const char* GetPatchName(unsigned nPatch);
	static unsigned GetSampleRate(unsigned nPatch);

private:
	void Free();
	bool BuildBanks(const uint8_t* const* pWave, unsigned nBank, bool bTables);

	uint8_t* m_pProgram;      // RD200_B.bin rozházený zpět (8 KB)
	uint8_t* m_pParams[2];    // IC18 MKS-20 / MK-80 rozházený zpět (128 KB)
	uint32_t* m_pBanks[3];
	uint32_t* m_pPhaseExp;
	uint16_t* m_pSamplesExp;
	const char* m_pMissing;
};

#endif
