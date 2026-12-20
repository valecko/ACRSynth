//
// snesbank.h
//
// ACRSynth: engine SNES – obsah 64 KB ARAM zvukového čipu S-DSP: adresář
// vzorků, vzorky BRR a vyhrazená oblast pro echo, plus nástroje (vzorek,
// ADSR, ladění) pro 128 programů General MIDI a bicí sadu.
//
// Zdroj vzorků je SoundFont 2 (.sf2) nebo vestavěná syntetická sada.
// Strategie 64 KB (SNES má jen 64 KB pro vzorky i echo):
//  - jeden vzorek na skupinu 8 programů GM (16 skupin, zástupce skupiny viz
//    snesbank.cpp), programy skupiny sdílejí vzorek a mají vlastní obálku,
//    hlasitost a název ze SoundFontu,
//  - 11 skupin bicích (kopák, virbl, rimshot, tlesk, tom, hi-hat zavřený
//    a otevřený, crash, ride, tamburína, kravský zvonec),
//  - všechny vzorky se převzorkují na společný nejvyšší kmitočet (32 kHz,
//    snižuje se po krocích až na 4 kHz) a zkrátí na nejvyšší délku, dokud se
//    nevejdou; smyčka musí mít délku násobku 16 vzorků (blok BRR), proto se
//    kmitočet vzorku jemně upraví; dlouhá část před smyčkou se zkrátí a smyčka
//    se vytvoří znovu (celý počet period základního tónu, prolnutí).
//
// Kód je nezávislý na Circle (host testy v tests/snes).
//
// This file is part of ACRSynth (mt32-pi fork), GPLv3+.
//

#ifndef _snes_snesbank_h
#define _snes_snesbank_h

#include <cstddef>
#include <cstdint>
#include <vector>

class CSf2Bank;

struct TSnesInstrument
{
	uint8_t nSource;      // SRCN (číslo vzorku v adresáři), NoSource = nehraje
	uint8_t nAdsr1;       // registr 5: 0x80 | DR << 4 | AR
	uint8_t nAdsr2;       // registr 6: SL << 5 | SR
	uint8_t nReleaseGain; // GAIN pro uvolnění (exponenciální pokles), 0 = KOFF (rychlé, 8 ms)
	uint8_t nPlayNote;    // bicí: nota, kterou hrát (výška), 0xFF = podle klávesy
	uint8_t nExclusive;   // bicí: skupina, ve které nový úder umlčí předchozí (0 = žádná)
	bool bNoise;          // hraje šumový generátor čipu místo vzorku
	float nBaseNote;      // nota (MIDI, desetinná), při které je výška 0x1000 (32 kHz)
	float nGain;          // hlasitost nástroje 0-1
	float nPan;           // posun panoramy -0.5..0.5 (bicí)
};

class CSnesBank
{
public:
	static constexpr unsigned RamSize = 0x10000;
	static constexpr unsigned DirAddress = 0x0100; // adresář vzorků (DIR = 1), 64 položek
	static constexpr unsigned MaxSources = 64;
	static constexpr unsigned SampleAddress = 0x0200;
	static constexpr unsigned MaxEchoDelay = 15; // EDL: 16 ms a 2 KB na jednotku
	static constexpr uint8_t NoSource = 0xFF;
	static constexpr unsigned ProgramCount = 128;
	static constexpr unsigned FamilyCount = 16;
	static constexpr unsigned DrumGroupCount = 11;

	CSnesBank();
	~CSnesBank();

	// Vestavěná sada syntetických vzorků. nEchoDelay = vyhrazená délka echa (EDL 0-15).
	bool BuildBuiltin(unsigned nEchoDelay);

	// Převod SoundFontu (celý soubor v paměti, stačí po dobu volání).
	// nullptr = OK, jinak důvod chyby.
	const char* BuildFromSf2(const uint8_t* pData, size_t nSize, unsigned nEchoDelay);

	const uint8_t* GetRam() const { return m_pRam; }
	unsigned GetEchoAddress() const { return m_nEchoAddress; }
	unsigned GetEchoDelay() const { return m_nEchoDelay; }

	const TSnesInstrument& GetProgram(unsigned nProgram) const { return m_Programs[nProgram & 0x7F]; }
	const TSnesInstrument& GetDrum(unsigned nNote) const { return m_Drums[nNote & 0x7F]; }
	const char* GetProgramName(unsigned nProgram) const;

	// Statistika převodu
	unsigned GetSourceCount() const { return m_nSources; }
	unsigned GetSampleBytes() const { return m_nSampleBytes; }
	unsigned GetSampleSpace() const { return m_nEchoAddress - SampleAddress; }
	unsigned GetMaxRate() const { return m_nMaxRate; }
	const char* GetName() const { return m_Name; }

	// Zdroj PCM jednoho vzorku před převodem (veřejné kvůli testům)
	struct TSource
	{
		std::vector<int16_t> Pcm;
		double nRate;       // vzorkovací kmitočet
		double nRootFreq;   // kmitočet základního tónu (pro novou smyčku), 0 = neznámý
		long nLoopStart;    // ve vzorcích, < 0 = bez smyčky
		long nLoopEnd;
		bool bDrum;
	};

	// Výsledek přípravy: PCM zarovnané na bloky BRR
	struct TPrepared
	{
		std::vector<int16_t> Pcm; // násobek 16 vzorků
		long nLoopStart;          // násobek 16, < 0 = bez smyčky
		double nRate;             // skutečný kmitočet (po úpravě délky smyčky)
	};

	struct TLimits
	{
		double nMaxRate;    // nejvyšší kmitočet vzorků
		double nMaxPreLoop; // s, nejdelší část před smyčkou
		double nMaxLoop;    // s, nejdelší původní smyčka
		double nMaxOneShot; // s, nejdelší vzorek bez smyčky
	};

	// Délka (vzorky) a kmitočet vzorku pro dané limity, bez výpočtu PCM
	static size_t PlanSource(const TSource& Source, const TLimits& Limits, double* pRate = nullptr);
	// Převzorkování, zkrácení a smyčka
	static void PrepareSource(const TSource& Source, const TLimits& Limits, TPrepared& Out);

private:
	struct TPending
	{
		TSource Source;
		double nRootNote; // nota (desetinná), při které vzorek hraje původní výšku
	};

	// Rozmístí vzorky do RAM (limity se zmenšují, dokud se nevejdou) a doplní
	// nBaseNote nástrojů. Nástroje mají v nSource index do Pending.
	bool Layout(std::vector<TPending>& Pending);
	void Reset(unsigned nEchoDelay);

	uint8_t* m_pRam;
	unsigned m_nEchoAddress;
	unsigned m_nEchoDelay;
	TSnesInstrument m_Programs[ProgramCount];
	TSnesInstrument m_Drums[ProgramCount];
	// Ladění nástroje relativně k vzorku (půltóny), převede se v Layout na nBaseNote
	float m_ProgramOffset[ProgramCount];
	float m_DrumOffset[ProgramCount];
	char m_ProgramNames[ProgramCount][21];
	bool m_bNames;
	unsigned m_nSources;
	unsigned m_nSampleBytes;
	unsigned m_nMaxRate;
	char m_Name[32];
};

#endif
