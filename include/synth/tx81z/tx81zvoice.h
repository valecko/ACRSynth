//
// tx81zvoice.h
//
// ACRSynth: engine TX81Z – hlasy 4-operátorových FM syntezátorů Yamaha a čtení
// jejich bank SysEx:
//   - TX81Z / DX11 / DX21 / DX27 / DX100: banka VMEM (32 hlasů, 4104 B), jeden hlas
//     VCED (101 B) a k němu rozšíření TX81Z ACED (41 B); bajty 73+ hlasu VMEM nesou
//     ACED (vlny, pevná frekvence, jemné ladění, EG shift, reverb), u DX21/27/100 jsou
//     nulové = výchozí hodnoty
//   - FB-01: banka (48 hlasů, nibbly, 6363 / 6360 B) a jeden hlas (139 B)
// Rozložení podle editoru Edisyn (Sean Luke, Apache-2.0): Yamaha4Op.java,
// YamahaFB01.java – převzaty jen offsety, ne kód.
//
// Hlas je uložený v podobě blízké registrům čipu (OPZ YM2414 / OPP YM2164); operátory
// jsou v pořadí slotů čipu M1, M2, C1, C2 (registry +0, +8, +16, +24), tj. DX/TX
// OP4, OP2, OP3, OP1 = pořadí bloků v bance VMEM.
//
// Nezávisí na Circle (host test tests/tx81z).
//
// This file is part of ACRSynth (mt32-pi fork), GPLv3+.
//

#ifndef _tx81zvoice_h
#define _tx81zvoice_h

#include <stddef.h>
#include <stdint.h>

struct TTX81ZOperator
{
	uint8_t nAR;         // 0-31
	uint8_t nD1R;        // 0-31
	uint8_t nD2R;        // 0-31
	uint8_t nRR;         // 0-15
	uint8_t nSL;         // 0-15, hodnota čipu (0 = bez útlumu)
	uint8_t nTL;         // 0-127, útlum čipu při plné velocity (0 = nejhlasitější)
	uint8_t nKSR;        // 0-3
	uint8_t nMul;        // 0-15 (0 = 0,5)
	uint8_t nDT1;        // 0-7, hodnota registru (4-7 = záporné)
	uint8_t nDT2;        // 0-3
	uint8_t nAME;        // 0/1
	uint8_t nVelSens;    // 0-7 citlivost úrovně na velocity
	uint8_t nLevelScale; // 0-99 útlum k vyšším tónům
	// jen OPZ (TX81Z)
	uint8_t nFix;        // 0/1 pevná frekvence
	uint8_t nFixRange;   // 0-7
	uint8_t nFixFreq;    // 0-15 (hrubá pevná frekvence, kroky 16 Hz × 2^range)
	uint8_t nFine;       // 0-15
	uint8_t nWave;       // 0-7 (W1-W8)
	uint8_t nEGShift;    // 0-3
};

struct TTX81ZVoice
{
	char Name[11];
	uint8_t nAlgorithm;  // 0-7
	uint8_t nFeedback;   // 0-7
	uint8_t nLFOSpeed;   // 0-255 registr čipu
	uint8_t nLFOWave;    // 0 pila, 1 obdélník, 2 trojúhelník, 3 S/H
	uint8_t nLFOSync;    // 0/1
	uint8_t nPMD;        // 0-127
	uint8_t nAMD;        // 0-127
	uint8_t nPMS;        // 0-7
	uint8_t nAMS;        // 0-3
	int8_t nTranspose;   // půltóny
	uint8_t nPBRange;    // 0-12 půltónů
	uint8_t nMono;       // 0/1
	uint8_t nMWPitch;    // 0-127 hloubka PM kolečkem
	uint8_t nMWAmp;      // 0-127 hloubka AM kolečkem
	uint8_t nReverb;     // 0-7 (OPZ)
	TTX81ZOperator Op[4]; // sloty M1, M2, C1, C2
};

// Druh banky = čip, na kterém hraje
enum class TTX81ZChip : uint8_t
{
	OPZ, // YM2414: TX81Z, DX11 (a DX21/27/100 – bez ACED)
	OPP  // YM2164: FB-01
};

namespace TX81ZBank
{
	constexpr size_t VMEMSize = 4104;
	constexpr size_t VMEMVoices = 32;
	constexpr size_t VMEMVoiceSize = 128;
	constexpr size_t FB01Voices = 48;
	constexpr size_t FB01VoiceSize = 64;
	constexpr size_t MaxVoices = 48;

	// Nosiče algoritmu (bit = slot M1, M2, C1, C2)
	uint8_t CarrierMask(uint8_t nAlgorithm);

	// Jeden hlas VMEM (128 B) → hlas
	void ParseVMEMVoice(const uint8_t* pData, TTX81ZVoice& Voice);
	// Opačný převod (jen pro vestavěné hlasy a testy): pole parametrů TX81Z → VMEM
	struct TTXParams
	{
		const char* pName;
		uint8_t nAlg, nFB, nLFS, nLFD, nPMD, nAMD, nSync, nLFW, nPMS, nAMS, nTRPS, nPBR, nMono, nMWP, nMWA, nRev;
		// OP1, OP2, OP3, OP4 (číslování TX81Z; OP4 má feedback), hodnoty jako na displeji
		// (ALG 0-7 = 1-8): AR D1R D2R RR D1L LS RS KVS AME OL CRS DET FIX FIXRG FINE WAVE SHIFT
		uint8_t Op[4][17];
	};
	void PackVMEMVoice(const TTXParams& Params, uint8_t* pData);

	// Jeden hlas FB-01 (64 B, už složený z nibblů) → hlas
	void ParseFB01Voice(const uint8_t* pData, TTX81ZVoice& Voice);

	// Rozpozná SysEx (celou zprávu F0 … F7) a načte hlasy. Vrací počet hlasů
	// (0 = neznámý formát nebo chyba). VCED (jeden hlas) bez ACED: pVoices[0];
	// ACED samotné se aplikuje na pVoices[0] (vrací 0, bAced = true).
	size_t Parse(const uint8_t* pData, size_t nSize, TTX81ZVoice* pVoices, size_t nMaxVoices, TTX81ZChip& Chip,
	             bool* pAced = nullptr);
	// Přenese parametry ACED (vlny, pevná frekvence, jemné ladění, EG shift, reverb)
	void CopyAced(const TTX81ZVoice& From, TTX81ZVoice& To);

	// Vestavěné hlasy (vlastní, bez továrních bank Yamaha)
	size_t GetBuiltinCount(TTX81ZChip Chip);
	void GetBuiltin(TTX81ZChip Chip, size_t nIndex, TTX81ZVoice& Voice);
}

#endif
