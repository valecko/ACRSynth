//
// cz101voice.h
//
// ACRSynth: engine CZ-101 – tón Casio CZ (CZ-101 / CZ-1000 / CZ-230S, i CZ-1) a čtení
// / zápis SysEx. Data tónu CZ jsou přímo hodnoty registrů čipu uPD933 (vlna MFW =
// registr 0x68, krok obálky = rychlost << 8 | úroveň), formát podle Edisyn
// (Sean Luke, CasioCZ.java, Apache-2.0):
//
//   F0 44 00 00 7n 20 pp <256 nibblů> F7   (264 B, zápis tónu pp do CZ)
//   F0 44 00 00 7n 30 <256 nibblů> F7      (263 B, odpověď CZ na požadavek)
//   CZ-1: 21 / 30 s 288 nibbly (navíc velocity a název tónu)
//
// Nibbly: nižší čtveřice bitů první. 128 bajtů tónu: PFLAG, PDS, PDETL, PDETH, PVK,
// vibrato (3 × 3 B), 2 linky × (MFW 2 B horní první, MAMD/MAMV, MWMD/MWMV, PMAL +
// 8 kroků DCA, PMWL + 8 kroků DCW, PMPL + 8 kroků DCO); CZ-1 + 16 B názvu.
//
// Banka = soubor .syx s libovolným počtem zpráv tónu (CZ-101: 16).
//
// This file is part of ACRSynth (mt32-pi fork), GPLv3+.
//

#ifndef _cz101voice_h
#define _cz101voice_h

#include <stddef.h>
#include <stdint.h>

// Obálka: 8 kroků, hodnoty čipu (rychlost 0–127, úroveň 0–127 bez příznaků)
struct TCZ101Env
{
	uint8_t nEnd;     // poslední krok 0–7
	uint8_t nSustain; // krok výdrže 0–7, 0xFF = bez výdrže
	uint8_t Rate[8];
	uint8_t Level[8];
};

struct TCZ101Line
{
	uint16_t nWave;        // MFW = registr vlny uPD933 (vlna 1, vlna 2, okno; u linky 1 i modulace)
	uint8_t nKeyFollowDCA; // 0–9
	uint8_t nKeyFollowDCW; // 0–9
	uint8_t nVelocityDCA;  // CZ-1: 0–15 (CZ-101 0)
	TCZ101Env DCA, DCW, DCO;
};

struct TCZ101Tone
{
	char Name[17];
	uint8_t nLineSelect; // 0 = 1, 1 = 2, 2 = 1+1', 3 = 1+2'
	int8_t nOctave;      // -1, 0, +1
	int8_t nDetune;      // půltóny linky 2: -47..47
	uint8_t nFine;       // jemné rozladění linky 2: 0–63 (1/64 půltónu, panel CZ 0–60)
	uint8_t nVibWave;    // 0 trojúhelník, 1 pila nahoru, 2 pila dolů, 3 obdélník
	uint8_t nVibDelay;   // 0–99
	uint8_t nVibRate;    // 0–99
	uint8_t nVibDepth;   // 0–99
	TCZ101Line Line[2];
};

namespace CZ101Tone
{
	constexpr size_t MaxTones = 64;   // CZ-1 má 64 tónů, CZ-101 16
	constexpr size_t ToneBytes = 128; // CZ-1: 144 (+ název)
	constexpr size_t MessageSize = 264;

	// Bity MFW (registr 0x68 uPD933)
	constexpr uint16_t ModRing = 0x20;
	constexpr uint16_t ModNoise = 0x18;
	constexpr uint16_t ModMask = 0x3C; // ring, modulace výšky, ztlumení linky 1

	// Vlna podle panelu CZ (1 pila, 2 obdélník, 3 puls, 4 dvojitý sinus, 5 pila-puls,
	// 6–8 rezonance s oknem pila / trojúhelník / lichoběžník) a druhá vlna (0 = žádná)
	uint16_t WaveBits(unsigned nWave1, unsigned nWave2 = 0);

	// Převody hodnot panelu 0–99 na hodnoty čipu (tabulky Edisyn)
	uint8_t DCARate(unsigned n);
	uint8_t DCALevel(unsigned n);
	uint8_t DCWRate(unsigned n);
	uint8_t DCWLevel(unsigned n);
	uint8_t DCORate(unsigned n);
	uint8_t DCOLevel(unsigned n);

	// Vibrato: 16bitové hodnoty firmwaru CZ pro hodnotu panelu 0–99 (Edisyn)
	uint16_t VibratoDelay(unsigned n);
	uint16_t VibratoRate(unsigned n);
	uint16_t VibratoDepth(unsigned n);

	// Jedna zpráva tónu (všechny 4 formáty); true = platná. pProgram = číslo pp
	// (0xFF u formátu bez čísla)
	bool ParseMessage(const uint8_t* pData, size_t nSize, TCZ101Tone& Tone, uint8_t* pProgram = nullptr);

	// Soubor / blok se zprávami za sebou; vrací počet tónů
	size_t Parse(const uint8_t* pData, size_t nSize, TCZ101Tone* pTones, size_t nMaxTones);

	// Zpráva 264 B (F0 44 00 00 70 20 pp … F7) – pro testy a export
	size_t Encode(const TCZ101Tone& Tone, uint8_t nProgram, uint8_t* pOut, size_t nOutSize);

	// Vestavěné vlastní tóny (engine hraje i bez SD karty)
	size_t GetBuiltinCount();
	void GetBuiltin(size_t nIndex, TCZ101Tone& Tone);
	void GetInit(TCZ101Tone& Tone); // jednoduchá pila (výchozí tón)
}

#endif
