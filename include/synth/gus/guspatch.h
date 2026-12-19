//
// guspatch.h
//
// ACRSynth: engine GUS – sada patchů Gravis UltraSound pro GM přehrávač.
//
// Patch GUS (.pat, hlavička GF1PATCH110 / GF1PATCH100) obsahuje jeden nástroj
// s jednou vrstvou a několika vzorky (každý pro rozsah kmitočtů): data 8 nebo
// 16 bitů, smyčka (i obousměrná) se zlomky vzorku, obálka 6 bodů ve formátu
// hlasitostních ramp čipu GF1 (rychlost + cílová úroveň), tremolo a vibrato.
// Ovladač Gravis je nahrával do RAM karty podle tabulky GM program → patch.
//
// Tabulka se čte ze dvou formátů:
//  - TiMidity .cfg (freepats.cfg, gravis.cfg): "dir", "source", "bank 0",
//    "drumset 0", řádky "<číslo> <soubor> [amp= pan= note= keep= strip=]"
//  - ultrasnd.ini ovladače Gravis: sekce [Melodic Patches] a [Drum Patches]
//    s řádky "<číslo>=<název patche>"
// Použije se jen GM banka 0 a sada bicích 0.
//
// Data patchů se drží v paměti (Pi 3 má dost), do 1 MB RAM čipu je kopíruje
// CGusCore podle potřeby.
//
// This file is part of ACRSynth (mt32-pi fork), GPLv3+.
//

#ifndef _guspatch_h
#define _guspatch_h

#include <cstddef>
#include <cstdint>

// Režimy vzorku (bajt "modes" v patchi, jako v TiMidity)
enum TGusSampleMode : uint8_t
{
	GusMode16Bit = 0x01,
	GusModeUnsigned = 0x02,
	GusModeLoop = 0x04,
	GusModePingPong = 0x08,
	GusModeReverse = 0x10,
	GusModeSustain = 0x20,
	GusModeEnvelope = 0x40,
	GusModeClamped = 0x80,
};

struct TGusSample
{
	// Data se znaménkem (8 bitů, nebo 16 bitů little endian), na konci jeden
	// vzorek navíc pro interpolaci čipu (kopie posledního nebo začátku smyčky)
	const uint8_t* pData;
	uint32_t nLength;      // ve vzorcích (bez vzorku navíc)
	uint32_t nLoopStart;   // ve vzorcích
	uint32_t nLoopEnd;     // ve vzorcích
	uint8_t nLoopStartFrac; // 1/16 vzorku
	uint8_t nLoopEndFrac;
	uint32_t nSampleRate;
	uint32_t nLowFreq;     // rozsah kmitočtů v mHz
	uint32_t nHighFreq;
	uint32_t nRootFreq;
	uint8_t nBalance;      // 0..15 (7 = střed)
	uint8_t EnvRate[6];    // rychlost rampy GF1 (bity 7-6 měřítko, 5-0 krok)
	uint8_t EnvOffset[6];  // cílová hlasitost (horních 8 bitů hlasitosti GF1)
	uint8_t nTremoloSweep, nTremoloRate, nTremoloDepth;
	uint8_t nVibratoSweep, nVibratoRate, nVibratoDepth;
	uint8_t nModes;        // TGusSampleMode
	uint16_t nScaleFreq;   // nota, od které platí nScaleFactor
	uint16_t nScaleFactor; // 1024 = půltón na notu, 0 = stálá výška
	float nGainDB;         // amp= z konfigurace, nebo normalizace TiMidity

	bool Is16Bit() const { return nModes & GusMode16Bit; }
	uint32_t GetBytes() const { return (nLength + 1) << (Is16Bit() ? 1 : 0); }
};

struct TGusPatch
{
	TGusSample* pSamples;
	unsigned nSamples;
	uint8_t* pData;        // všechna data vzorků
	uint32_t nBytes;       // velikost dat v RAM čipu (se vzorky navíc)
	int nPan;              // -1 = podle vzorku, jinak 0..127
	int nNote;             // -1 = podle noty / kořene (bicí), jinak pevná nota
	char Name[24];
};

class CGusPatchSet
{
public:
	static constexpr unsigned Programs = 128;
	static constexpr size_t MaxSampleBytes16 = 0x40000; // 16bitový vzorek se vejde do banky 256 kB

	// Celý soubor do paměti (new[]); nullptr = chyba
	using TReadFile = uint8_t* (*)(const char* pPath, size_t& nSize);

	CGusPatchSet();
	~CGusPatchSet();

	CGusPatchSet(const CGusPatchSet&) = delete;
	CGusPatchSet& operator=(const CGusPatchSet&) = delete;

	// Načte tabulku a všechny patche GM banky 0 a sady bicích 0. pDirectory =
	// složka sady (s ní se skládají relativní cesty). nullptr = OK (alespoň
	// jeden patch), jinak krátký důvod.
	const char* Load(const char* pDirectory, const char* pConfigFile, TReadFile pRead);

	// Volby řádku konfigurace (-1 = neuvedeno)
	struct TOptions
	{
		int nAmp = -1;       // amp= v %
		int nPan = -1;       // pan= 0..127
		int nNote = -1;      // note=
		int nKeepLoop = -1;  // keep=loop (1) / strip=loop (0)
		int nKeepEnv = -1;   // keep=env (1) / strip=env (0)
		bool bNormalize = false; // bez amp= normalizovat špičku (TiMidity)
	};

	// Rozbor jednoho .pat; nullptr = chyba (pError = důvod)
	static TGusPatch* ParsePatch(const uint8_t* pData, size_t nSize, bool bPercussion, const TOptions& Options,
	                             const char*& pError);
	static void FreePatch(TGusPatch* pPatch);

	const TGusPatch* GetMelodic(unsigned nProgram) const { return nProgram < Programs ? m_pMelodic[nProgram] : nullptr; }
	const TGusPatch* GetDrum(unsigned nNote) const { return nNote < Programs ? m_pDrums[nNote] : nullptr; }

	unsigned GetPatchCount() const { return m_nPatches; }
	unsigned GetMissingCount() const { return m_nMissing; }
	size_t GetDataBytes() const { return m_nDataBytes; }

private:
	static constexpr unsigned MaxDirs = 8;
	static constexpr unsigned MaxDepth = 4;

	bool ParseConfig(const char* pPath, unsigned nDepth);
	void ParseIni(char* pText);
	void ParseTimidity(char* pText, unsigned nDepth);
	void AddPatch(bool bDrum, unsigned nNumber, const char* pName, const TOptions& Options);
	uint8_t* ReadPatchFile(const char* pName, size_t& nSize);
	void Clear();

	TReadFile m_pRead;
	char m_Directory[96];
	char m_Dirs[MaxDirs][128];
	unsigned m_nDirs;
	bool m_bTimidity;

	TGusPatch* m_pMelodic[Programs];
	TGusPatch* m_pDrums[Programs];
	unsigned m_nPatches;
	unsigned m_nMissing;
	size_t m_nDataBytes;
};

#endif
