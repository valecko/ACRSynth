//
// fmchipspatches.h
//
// ACRSynth: engine FM Chips – nástroje (presety) a bicí. Patche jsou napsané pro
// tento engine (žádná převzatá banka), ROM nástroje YM2413 jsou v čipu (ymfm).
//
// This file is part of ACRSynth (mt32-pi fork), GPLv3+.
//

#ifndef _fmchipspatches_h
#define _fmchipspatches_h

#include <stdint.h>

// Operátor 4op čipů (OPN, OPN2, OPNA, OPM) ve významu registrů OPN:
// AR 0-31, DR (D1R) 0-31, SR (D2R) 0-31, RR 0-15, SL (D1L) 0-15, TL 0-127 (0,75 dB),
// KS 0-3, MUL 0-15 (0 = 1/2), DT (DT1) 0-7, AM 0/1
struct TFMOp4
{
	uint8_t AR, DR, SR, RR, SL, TL, KS, MUL, DT, AM;
};

// 4op patch, operátory v pořadí algoritmu S1..S4 (OPM: M1, C1, M2, C2)
struct TFMPatch4
{
	uint8_t ALG, FB, AMS;
	TFMOp4 Op[4];
};

// Operátor OPL (Y8950, YM3526): AM, VIB, EG (1 = drží), KSR 0/1, MUL 0-15, KSL 0-3,
// TL 0-63 (0,75 dB), AR, DR, SL, RR 0-15
struct TOPLOp
{
	uint8_t AM, VIB, EG, KSR, MUL, KSL, TL, AR, DR, SL, RR;
};

// 2op patch OPL: Op[0] = modulátor, Op[1] = nosič
struct TOPLPatch
{
	uint8_t FB, CON;
	TOPLOp Op[2];
};

// Tón SSG (YM2203 / YM2608 / YM2610): softwarová obálka
struct TSSGPatch
{
	float nAttackMs, nDecayMs, nSustain, nReleaseMs;
};

enum TFMPresetKind : uint8_t
{
	KindFM4,   // 4op patch (OPN2, OPM, OPN, OPNA, OPNB)
	KindOPL,   // 2op patch (Y8950, YM3526; jen sinus, OPL nemá výběr vln)
	KindOPLL,  // ROM nástroj YM2413 (nInstrument 1-15)
	KindSSG,   // čtverec SSG (OPN, OPNA, OPNB)
	KindDrums  // sada bicích na libovolném MIDI kanálu
};

struct TFMChipsPreset
{
	const char* pName;
	TFMPresetKind Kind;
	int8_t nTranspose;
	uint8_t nInstrument;
	const TFMPatch4* pFM4;
	const TOPLPatch* pOPL;
	const TSSGPatch* pSSG;
};

// Bicí podle GM (kanál 10 nebo preset Drums)
enum TFMDrumType : uint8_t
{
	DrumKick,
	DrumSnare,
	DrumTom,
	DrumHat,
	DrumCymbal
};

struct TFMDrum
{
	TFMDrumType Type;
	uint8_t nRhythmBit;   // YM2413 0x0E / Y8950, YM3526 0xBD: BD 0x10, SD 0x08, TOM 0x04, CY 0x02, HH 0x01
	uint8_t nPatch;       // index do FMDrumPatches4 (kopák, tom a u OPN2 / OPM vše)
	float nNote;          // základní výška (MIDI nota)
	float nSweep;         // pokles výšky na začátku (půltóny)
	uint16_t nLengthMs;   // po této době se klíč pustí (FM) / doznění (SSG)
	uint8_t nNoise;       // SSG: perioda šumu (snare, činely)
	uint16_t nToneHz;     // SSG: tón přimíchaný k šumu (0 = jen šum)
	uint8_t nAdpcm;       // YM2608 s ROM rytmu, YM2610 se sadou: nástroj ADPCM-A (0 BD, 1 SD, 2 TOP, 3 HH, 4 TOM, 5 RIM)
};

extern const TFMChipsPreset FMBank4[];
extern const unsigned FMBank4Size;
extern const TFMChipsPreset FMBankSSG[];
extern const unsigned FMBankSSGSize;
extern const TFMChipsPreset FMBankOPLL[];
extern const unsigned FMBankOPLLSize;
extern const TFMChipsPreset FMBankOPL[];
extern const unsigned FMBankOPLSize;
extern const TFMChipsPreset FMDrumKit;

extern const TFMPatch4 FMDrumPatches4[];
// Rytmus Y8950: kanál 6 (BD), 7 (HH modulátor, SD nosič), 8 (TOM modulátor, CY nosič)
extern const TOPLPatch FMRhythmOPL[3];

// Bicí pro GM notu, nullptr = nota nemá zvuk
const TFMDrum* FMChipsDrumFor(uint8_t nNote);

#endif
