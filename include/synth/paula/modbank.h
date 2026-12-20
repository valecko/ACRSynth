//
// modbank.h
//
// ACRSynth: engine Paula – banka vzorků z modulů MOD (ProTracker a příbuzné).
//
// Hlavička MOD (vzor: ACRComp src/sound/ModPlayer): 20 B název, 31 vzorků
// × 30 B (název 22 B, délka ve slovech, finetune, hlasitost, začátek a délka
// smyčky ve slovech), délka písně, restart, pořadí 128 B, značka na 1080
// ("M.K.", "M!K!", "FLT4", "4CHN", "xCHN", "xxCH", "OKTA", "CD81"), vzory
// 64 řádků × kanály × 4 B, pak vzorky (8 bitů se znaménkem). Staré moduly
// Soundtrackeru bez značky mají 15 vzorků (hlavička 600 B, začátek smyčky
// v bajtech). Ze skladby se čte jen tolik, aby se našel začátek vzorků.
//
// Vzorky všech modulů jedné varianty leží v jedné „chip RAM“: prvních 4 B
// jsou nuly (ticho, kam přehrávač po startu přesměruje vzorek bez smyčky),
// pak vzorky za sebou (sudé adresy). Prázdné a tiché vzorky se vynechají,
// stejné vzorky (data, smyčka, finetune, hlasitost) se sloučí.
//
// This file is part of ACRSynth (mt32-pi fork), GPLv3+.
//

#ifndef _modbank_h
#define _modbank_h

#include <cstddef>
#include <cstdint>
#include <vector>

class CModBank
{
public:
	// Historická chip RAM Amigy je 2 MB; na Pi dovolíme 16 MB na variantu
	// (celá složka modulů, adresa LC čipu má 24 bitů)
	static constexpr uint32_t MaxRam = 16u << 20;
	static constexpr size_t MaxSamples = 128 * 128; // bank select × program
	static constexpr size_t NameSize = 40;
	// Nuly na začátku RAM (ticho)
	static constexpr uint32_t SilenceAddress = 0;

	struct TSample
	{
		char Name[NameSize];  // "<modul>: <název vzorku>"
		uint32_t nAddress;    // v RAM (sudá)
		uint32_t nLength;     // bajty (u smyčky = konec smyčky)
		uint32_t nLoopStart;  // bajty od začátku vzorku
		uint32_t nLoopLength; // bajty, 0 = bez smyčky
		int8_t nFinetune;     // -8..7 (osminy půltónu)
		uint8_t nVolume;      // 1..64 (0 v modulu = 64)
	};

	struct TResult
	{
		const char* pError;    // nullptr = modul přečten
		char Format[8];        // značka ("M.K.", "8CHN") nebo "15 smp"
		unsigned nChannels;
		unsigned nAdded;       // nové vzorky
		unsigned nMerged;      // stejné jako už načtené
		unsigned nSkipped;     // prázdné, tiché, nad limit
	};

	CModBank();

	// Přidá vzorky modulu; pModuleName = název do jmen presetů (bez přípony)
	TResult AddModule(const char* pModuleName, const uint8_t* pData, size_t nSize);

	size_t GetSampleCount() const { return m_Samples.size(); }
	const TSample& GetSample(size_t nIndex) const { return m_Samples[nIndex]; }
	const int8_t* GetRam() const { return m_Ram.data(); }
	uint32_t GetRamSize() const { return static_cast<uint32_t>(m_Ram.size()); }
	unsigned GetModuleCount() const { return m_nModules; }

	// Název souboru je modul? (*.mod nebo amigovské mod.*)
	static bool IsModuleFile(const char* pFileName);
	// Název modulu ze jména souboru: bez přípony / předpony "mod.", max. nSize-1 znaků
	static void ModuleName(const char* pFileName, char* pBuffer, size_t nSize);

private:
	uint32_t FindDuplicate(const uint8_t* pData, uint32_t nLength, uint32_t nHash) const;

	std::vector<int8_t> m_Ram;
	std::vector<TSample> m_Samples;
	std::vector<uint32_t> m_Hashes; // FNV-1a dat vzorku (pro sloučení)
	unsigned m_nModules;
};

#endif
