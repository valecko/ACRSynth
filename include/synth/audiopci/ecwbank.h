//
// ecwbank.h
//
// ACRSynth: engine AudioPCI – banka ECW (Ensoniq Concert Wavetable) softwarového
// GM syntezátoru ovladače Ensoniq AudioPCI / Creative SB PCI64 / SB128.
// Vlastní parser podle specifikace ".ECW file specification 1.5" J. N. Engelmanna
// (projekt ecw2sfz, public domain, archive/src/ecw2sfz/), doplněný o vlastní
// měření skutečných bank (tests/audiopci/ecw_*.py): ladění vzorků, rámce smyček.
// Bez Circle (host test tests/audiopci).
//
// This file is part of ACRSynth (mt32-pi fork), GPLv3+.
//

#ifndef _ecwbank_h
#define _ecwbank_h

#include <cstddef>
#include <cstdint>

// Obálka patche (amplituda, výška tónu): úrovně 0..127, časy 0..127 (viz audiopcicore.cpp)
struct TEcwEnvelope
{
	uint8_t nReleaseLevel; // cíl uvolnění
	uint8_t nDelay;        // čekání na počáteční úrovni
	uint8_t nInitLevel;
	uint8_t nAttackTime, nAttackLevel;
	uint8_t nDecayTime, nDecayLevel;
	uint8_t nSustainTime, nSustainLevel;
	uint8_t nReleaseTime;
	uint8_t nVelocity;    // vliv velocity na úroveň
	uint8_t nKeyScaling;  // vliv noty na časy
	bool bNoRelease;      // note off se ignoruje (bicí, jednorázové zvuky)
};

// Patch (interní zvuk banky): vzorky, obálky, vibrato
struct TEcwPatch
{
	int8_t nPitchEnvDepth; // hloubka obálky výšky (se znaménkem)
	uint8_t nModSensitivity;
	uint8_t nScale;        // 0 = chromaticky, 1 = pevná výška (nota 60), 2 = čtvrttóny
	uint16_t nFirstSample; // první hlavička vzorku (rozdělení podle not), NoSample = ticho
	int8_t nSplitShift;    // posun noty při výběru vzorku
	TEcwEnvelope PitchEnv;
	TEcwEnvelope AmpEnv;
	uint8_t nVibratoDepth, nVibratoSpeed, nVibratoDelay;
};

constexpr uint16_t NoSample = 0xFFFF;

// Hlavička vzorku: pozice v 1/16 vzorku (16bitové mono) od začátku oblasti vzorků
struct TEcwSample
{
	uint8_t nMaxNote;  // nejvyšší nota tohoto vzorku
	uint8_t nFlags;    // 0/1 = bez smyčky, >= 2 smyčka, >= 129: (n - 128) dalších rámců smyčky
	uint16_t nRoot;    // ladění: (coarse << 8) | fine, v 1/256 půltónu
	uint32_t nStart;   // vše v 1/16 vzorku
	uint32_t nLoopStart;
	uint32_t nLoopEnd;
};

// Část nástroje (jeden hlas noty)
struct TEcwLayer
{
	uint16_t nPatch;
	int8_t nLevel;  // zesílení v krocích obálky
	int8_t nPan;    // -64 (vlevo) .. +63 (vpravo)
	int8_t nCoarse; // půltóny
	int8_t nFine;   // 1/256 půltónu
	uint16_t nDelay;
	uint8_t nExclusiveGroup;
};

// Výsledek vyhledání noty: 0 až 2 vrstvy
struct TEcwNote
{
	unsigned nLayers;
	TEcwLayer Layers[2];
};

class CEcwBank
{
public:
	static constexpr size_t HeaderSize = 1932;

	CEcwBank();
	~CEcwBank();

	CEcwBank(const CEcwBank&) = delete;
	CEcwBank& operator=(const CEcwBank&) = delete;

	// Převezme celý soubor (new[]; banka ho uvolní i při chybě). nullptr = OK,
	// jinak krátký důvod (max. 21 znaků, pro OLED).
	const char* Load(uint8_t* pFile, size_t nSize);

	const char* GetName() const { return m_Name; }

	// Nástroj pro melodický kanál (banka CC 0, program) a notu
	bool FindMelodic(uint8_t nBank, uint8_t nProgram, uint8_t nNote, TEcwNote& Note) const;
	// Bicí sada (program na bicím kanálu) a nota
	bool FindDrum(uint8_t nKit, uint8_t nNote, TEcwNote& Note) const;

	const TEcwPatch& GetPatch(unsigned nIndex) const { return m_pPatches[nIndex]; }
	// Vzorek pro notu (podle nMaxNote od prvního vzorku patche; patch nesmí mít NoSample)
	const TEcwSample& GetSample(const TEcwPatch& Patch, int nNote) const;

	// 16bitové vzorky (zarovnané)
	const int16_t* GetWave() const { return m_pWave; }
	uint32_t GetWaveSamples() const { return m_nWaveSamples; }

	unsigned GetPatchCount() const { return m_nPatches; }
	unsigned GetSampleCount() const { return m_nSamples; }
	unsigned GetInstrumentCount() const { return m_nInstruments; }
	unsigned GetPatchMapCount() const { return m_nPatchMaps; }
	unsigned GetDrumMapCount() const { return m_nDrumMaps; }

private:
	struct TInstrument
	{
		uint8_t nType;  // 2 = vrstvy, 255 = rozdělení klaviatury na jiné nástroje
		uint8_t nMode;  // typ 2: 0 = vrstva 1, 1 = obě, 2 = split, 3 = vrstva 2
		uint8_t nSplit; // typ 2, režim 2: nota, nad kterou hraje vrstva 2
		TEcwLayer Layers[2];
		uint16_t Targets[7]; // typ 255
		uint8_t Limits[7];
		uint8_t nTargets;
	};

	void Free();
	bool FindInstrument(unsigned nInstrument, uint8_t nNote, TEcwNote& Note) const;

	uint8_t* m_pFile;
	const int16_t* m_pWave;
	uint32_t m_nWaveSamples;

	uint16_t m_BankMap[128];
	uint16_t m_KitMap[128];
	const uint8_t* m_pPatchMaps;
	unsigned m_nPatchMaps;
	const uint8_t* m_pDrumMaps;
	unsigned m_nDrumMaps;

	TInstrument* m_pInstruments;
	unsigned m_nInstruments;
	TEcwPatch* m_pPatches;
	unsigned m_nPatches;
	TEcwSample* m_pSamples;
	unsigned m_nSamples;

	char m_Name[81];
};

#endif
