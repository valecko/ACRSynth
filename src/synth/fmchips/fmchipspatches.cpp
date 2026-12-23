//
// fmchipspatches.cpp
//
// ACRSynth: engine FM Chips – nástroje a bicí (popis formátu ve fmchipspatches.h).
// Patche jsou napsané pro tento engine ve stylu her z konce 80. a začátku 90. let
// (Mega Drive, arkády, PC-88 / PC-98, MSX); žádná převzatá banka.
//
// This file is part of ACRSynth (mt32-pi fork), GPLv3+.
//

#include "synth/fmchips/fmchipspatches.h"

namespace
{
	// ---- 4op (OPN2, OPM, OPN, OPNA) ----------------------------------------------
	//                AR  DR  SR  RR  SL  TL  KS MUL DT AM
	const TFMPatch4 BassMD = {0, 6, 0,
		{{31, 14,  0, 15,  6, 30, 1,  5, 3, 0},
		 {31, 10,  0, 15,  4, 34, 1,  1, 0, 0},
		 {31, 12,  4, 15,  5, 26, 1,  1, 0, 0},
		 {31,  6,  4, 10,  2,  0, 1,  1, 0, 0}}};

	const TFMPatch4 SlapBass = {4, 7, 0,
		{{31, 18,  0, 15, 15, 24, 2,  3, 0, 0},
		 {31, 14,  6, 12,  8, 10, 1,  1, 3, 0},
		 {31,  8,  0, 15,  3, 38, 1,  1, 0, 0},
		 {31,  5,  3, 10,  2,  6, 1,  1, 0, 0}}};

	const TFMPatch4 SynthBass = {4, 6, 0,
		{{31,  8,  0, 15,  4, 22, 0,  1, 0, 0},
		 {31,  4,  0, 12,  1,  6, 0,  1, 3, 0},
		 {31, 10,  0, 15,  6, 30, 0,  2, 0, 0},
		 {31,  4,  0, 12,  1,  6, 0,  1, 7, 0}}};

	const TFMPatch4 Brass = {4, 5, 0,
		{{18,  6,  0, 15,  3, 26, 1,  1, 0, 0},
		 {22,  4,  0,  8,  1,  8, 1,  1, 3, 0},
		 {18,  6,  0, 15,  3, 30, 1,  1, 0, 0},
		 {22,  4,  0,  8,  1,  8, 1,  1, 7, 0}}};

	const TFMPatch4 EPiano = {4, 3, 0,
		{{31, 14,  4, 15, 10, 42, 2, 14, 0, 0},
		 {31,  8,  3,  8,  4,  8, 2,  1, 3, 0},
		 {31, 10,  2, 15,  6, 32, 1,  1, 0, 0},
		 {31,  6,  2,  8,  3,  8, 1,  1, 7, 0}}};

	const TFMPatch4 Strings = {4, 4, 0,
		{{16,  4,  0,  8,  2, 30, 0,  1, 3, 0},
		 {14,  2,  0,  6,  1, 10, 0,  1, 3, 0},
		 {16,  4,  0,  8,  2, 32, 0,  1, 7, 0},
		 {14,  2,  0,  6,  1, 10, 0,  1, 7, 0}}};

	const TFMPatch4 SawLead = {4, 6, 0,
		{{31,  0,  0, 15,  0, 20, 0,  1, 0, 0},
		 {31,  2,  0, 10,  1,  6, 0,  1, 3, 0},
		 {31,  0,  0, 15,  0, 28, 0,  1, 0, 0},
		 {31,  2,  0, 10,  1,  8, 0,  1, 7, 0}}};

	const TFMPatch4 PulseLead = {4, 2, 0,
		{{31,  0,  0, 15,  0, 24, 0,  2, 0, 0},
		 {31,  2,  0, 10,  1,  6, 0,  1, 0, 0},
		 {31,  0,  0, 15,  0, 34, 0,  3, 0, 0},
		 {31,  2,  0, 10,  1, 10, 0,  1, 3, 0}}};

	const TFMPatch4 Organ = {7, 2, 0,
		{{31,  0,  0, 10,  0, 18, 0,  1, 0, 0},
		 {31,  0,  0, 10,  0, 24, 0,  2, 0, 0},
		 {31,  0,  0, 10,  0, 28, 0,  4, 0, 0},
		 {31,  0,  0, 10,  0, 20, 0,  0, 0, 0}}};

	const TFMPatch4 Bell = {4, 0, 0,
		{{31,  6,  3,  6,  6, 30, 1,  7, 3, 0},
		 {31,  6,  3,  5,  8,  8, 1,  2, 0, 0},
		 {31,  5,  2,  5,  6, 34, 1, 13, 0, 0},
		 {31,  5,  2,  5,  8,  8, 1,  4, 0, 0}}};

	const TFMPatch4 Marimba = {4, 0, 0,
		{{31, 18,  0, 15, 15, 36, 1,  4, 0, 0},
		 {31, 10,  0, 10, 15,  6, 1,  1, 0, 0},
		 {31, 20,  0, 15, 15, 40, 1, 10, 0, 0},
		 {31, 13,  0, 10, 15, 10, 1,  1, 0, 0}}};

	const TFMPatch4 Guitar = {2, 5, 0,
		{{31, 12,  4, 15,  8, 30, 1,  3, 0, 0},
		 {31, 14,  6, 15,  8, 40, 1,  1, 0, 0},
		 {31, 10,  4, 15,  8, 30, 1,  1, 0, 0},
		 {31,  6,  5,  8,  6,  4, 1,  1, 0, 0}}};

	const TFMPatch4 Pad = {5, 2, 0,
		{{10,  2,  0,  7,  1, 34, 0,  1, 0, 0},
		 {10,  2,  0,  7,  1, 14, 0,  1, 3, 0},
		 {10,  2,  0,  7,  1, 18, 0,  2, 7, 0},
		 {10,  2,  0,  7,  1, 14, 0,  1, 7, 0}}};

	// ---- 2op OPL (Y8950) ----------------------------------------------------------
	//               AM VIB EG KSR MUL KSL TL  AR  DR  SL  RR
	const TOPLPatch OplPiano = {3, 0, {{0, 0, 0, 1, 1, 1, 28, 15, 5, 5, 5}, {0, 0, 0, 1, 1, 0, 0, 15, 3, 6, 5}}};
	const TOPLPatch OplEPiano = {1, 0, {{0, 0, 0, 1, 7, 1, 34, 15, 6, 8, 6}, {0, 0, 0, 1, 1, 0, 0, 15, 2, 6, 4}}};
	const TOPLPatch OplOrgan = {3, 1, {{0, 0, 1, 0, 2, 0, 8, 15, 0, 0, 6}, {0, 0, 1, 0, 1, 0, 0, 15, 0, 0, 6}}};
	const TOPLPatch OplBass = {5, 0, {{0, 0, 0, 0, 1, 0, 24, 15, 4, 6, 8}, {0, 0, 0, 0, 1, 0, 0, 15, 3, 8, 8}}};
	const TOPLPatch OplSynthBass = {6, 0, {{0, 0, 1, 0, 1, 0, 20, 15, 5, 3, 15}, {0, 0, 1, 0, 1, 0, 0, 15, 1, 1, 8}}};
	const TOPLPatch OplBrass = {6, 0, {{0, 1, 1, 0, 1, 0, 22, 8, 2, 2, 8}, {0, 1, 1, 0, 1, 0, 0, 11, 1, 1, 8}}};
	const TOPLPatch OplStrings = {4, 0, {{0, 1, 1, 0, 1, 0, 26, 6, 1, 2, 6}, {0, 1, 1, 0, 1, 0, 0, 6, 0, 1, 5}}};
	const TOPLPatch OplFlute = {2, 0, {{0, 1, 1, 0, 1, 0, 40, 7, 0, 0, 8}, {0, 1, 1, 0, 1, 0, 0, 7, 0, 0, 8}}};
	const TOPLPatch OplClarinet = {5, 0, {{0, 1, 1, 0, 2, 0, 24, 12, 0, 0, 8}, {0, 1, 1, 0, 1, 0, 0, 12, 0, 0, 8}}};
	const TOPLPatch OplLead = {6, 0, {{0, 1, 1, 0, 2, 0, 18, 15, 0, 0, 8}, {0, 1, 1, 0, 1, 0, 0, 15, 0, 0, 8}}};
	const TOPLPatch OplBell = {3, 0, {{0, 0, 0, 0, 7, 0, 24, 15, 3, 6, 5}, {0, 0, 0, 0, 1, 0, 0, 15, 2, 6, 5}}};
	const TOPLPatch OplVibes = {1, 0, {{0, 0, 0, 0, 4, 0, 34, 15, 4, 8, 4}, {1, 0, 0, 0, 1, 0, 0, 15, 2, 6, 4}}};
	const TOPLPatch OplGuitar = {4, 0, {{0, 0, 0, 0, 3, 0, 28, 15, 6, 6, 6}, {0, 0, 0, 0, 1, 0, 0, 15, 3, 6, 5}}};

	// ---- SSG ---------------------------------------------------------------------
	const TSSGPatch SSGSquare = {2.0f, 300.0f, 0.7f, 120.0f};
	const TSSGPatch SSGBlip = {1.0f, 120.0f, 0.0f, 40.0f};

	// ---- bicí --------------------------------------------------------------------
	enum : uint8_t
	{
		PatchKick,
		PatchSnare,
		PatchTom,
		PatchHatClosed,
		PatchHatOpen,
		PatchCymbal
	};

	constexpr uint8_t BD = 0x10, SD = 0x08, TOM = 0x04, CY = 0x02, HH = 0x01;

	// Nástroje ROM rytmu YM2608 (ADPCM-A); tomy mají jednu výšku, hi-haty jeden vzorek
	enum : uint8_t
	{
		AdpcmBD,
		AdpcmSD,
		AdpcmTOP,
		AdpcmHH,
		AdpcmTOM,
		AdpcmRIM
	};

	//                         typ         rytmus  patch           nota  sweep  ms  šum  tón  ADPCM-A
	const TFMDrum GmKick = {DrumKick, BD, PatchKick, 31.0f, 24.0f, 400, 0, 0, AdpcmBD};
	const TFMDrum GmSnare = {DrumSnare, SD, PatchSnare, 55.0f, 7.0f, 300, 6, 190, AdpcmSD};
	const TFMDrum GmStick = {DrumSnare, SD, PatchSnare, 62.0f, 3.0f, 100, 2, 400, AdpcmRIM};
	const TFMDrum GmTomLow = {DrumTom, TOM, PatchTom, 43.0f, 7.0f, 500, 0, 0, AdpcmTOM};
	const TFMDrum GmTomMid = {DrumTom, TOM, PatchTom, 48.0f, 7.0f, 450, 0, 0, AdpcmTOM};
	const TFMDrum GmTomHigh = {DrumTom, TOM, PatchTom, 53.0f, 7.0f, 400, 0, 0, AdpcmTOM};
	const TFMDrum GmHatClosed = {DrumHat, HH, PatchHatClosed, 96.0f, 0.0f, 60, 1, 0, AdpcmHH};
	const TFMDrum GmHatOpen = {DrumHat, HH, PatchHatOpen, 96.0f, 0.0f, 350, 1, 0, AdpcmHH};
	const TFMDrum GmCrash = {DrumCymbal, CY, PatchCymbal, 90.0f, 0.0f, 1500, 2, 0, AdpcmTOP};
	const TFMDrum GmRide = {DrumCymbal, CY, PatchCymbal, 93.0f, 0.0f, 700, 1, 0, AdpcmTOP};

	// GM noty 35-59
	const TFMDrum* const DrumMap[] = {
		&GmKick,      // 35 Acoustic Bass Drum
		&GmKick,      // 36 Bass Drum 1
		&GmStick,     // 37 Side Stick
		&GmSnare,     // 38 Acoustic Snare
		&GmSnare,     // 39 Hand Clap
		&GmSnare,     // 40 Electric Snare
		&GmTomLow,    // 41 Low Floor Tom
		&GmHatClosed, // 42 Closed Hi-Hat
		&GmTomLow,    // 43 High Floor Tom
		&GmHatClosed, // 44 Pedal Hi-Hat
		&GmTomMid,    // 45 Low Tom
		&GmHatOpen,   // 46 Open Hi-Hat
		&GmTomMid,    // 47 Low-Mid Tom
		&GmTomHigh,   // 48 Hi-Mid Tom
		&GmCrash,     // 49 Crash Cymbal 1
		&GmTomHigh,   // 50 High Tom
		&GmRide,      // 51 Ride Cymbal 1
		&GmCrash,     // 52 Chinese Cymbal
		&GmRide,      // 53 Ride Bell
		&GmHatClosed, // 54 Tambourine
		&GmCrash,     // 55 Splash Cymbal
		&GmStick,     // 56 Cowbell
		&GmCrash,     // 57 Crash Cymbal 2
		nullptr,        // 58 Vibraslap
		&GmRide,      // 59 Ride Cymbal 2
	};
}

const TFMChipsPreset FMBank4[] = {
	{"MD Bass", KindFM4, -12, 0, &BassMD, nullptr, nullptr},
	{"Slap Bass", KindFM4, -12, 0, &SlapBass, nullptr, nullptr},
	{"Synth Bass", KindFM4, -12, 0, &SynthBass, nullptr, nullptr},
	{"Brass", KindFM4, 0, 0, &Brass, nullptr, nullptr},
	{"E.Piano", KindFM4, 0, 0, &EPiano, nullptr, nullptr},
	{"Strings", KindFM4, 0, 0, &Strings, nullptr, nullptr},
	{"Saw Lead", KindFM4, 0, 0, &SawLead, nullptr, nullptr},
	{"Pulse Lead", KindFM4, 0, 0, &PulseLead, nullptr, nullptr},
	{"Organ", KindFM4, 0, 0, &Organ, nullptr, nullptr},
	{"Bell", KindFM4, 12, 0, &Bell, nullptr, nullptr},
	{"Marimba", KindFM4, 0, 0, &Marimba, nullptr, nullptr},
	{"Guitar", KindFM4, 0, 0, &Guitar, nullptr, nullptr},
	{"Soft Pad", KindFM4, 0, 0, &Pad, nullptr, nullptr},
};
const unsigned FMBank4Size = sizeof(FMBank4) / sizeof(FMBank4[0]);

const TFMChipsPreset FMBankSSG[] = {
	{"SSG Square", KindSSG, 0, 0, nullptr, nullptr, &SSGSquare},
	{"SSG Blip", KindSSG, 12, 0, nullptr, nullptr, &SSGBlip},
};
const unsigned FMBankSSGSize = sizeof(FMBankSSG) / sizeof(FMBankSSG[0]);

// ROM nástroje YM2413 (pořadí a názvy podle datasheetu)
const TFMChipsPreset FMBankOPLL[] = {
	{"Violin", KindOPLL, 0, 1, nullptr, nullptr, nullptr},
	{"Guitar", KindOPLL, 0, 2, nullptr, nullptr, nullptr},
	{"Piano", KindOPLL, 0, 3, nullptr, nullptr, nullptr},
	{"Flute", KindOPLL, 0, 4, nullptr, nullptr, nullptr},
	{"Clarinet", KindOPLL, 0, 5, nullptr, nullptr, nullptr},
	{"Oboe", KindOPLL, 0, 6, nullptr, nullptr, nullptr},
	{"Trumpet", KindOPLL, 0, 7, nullptr, nullptr, nullptr},
	{"Organ", KindOPLL, 0, 8, nullptr, nullptr, nullptr},
	{"Horn", KindOPLL, 0, 9, nullptr, nullptr, nullptr},
	{"Synthesizer", KindOPLL, 0, 10, nullptr, nullptr, nullptr},
	{"Harpsichord", KindOPLL, 0, 11, nullptr, nullptr, nullptr},
	{"Vibraphone", KindOPLL, 0, 12, nullptr, nullptr, nullptr},
	{"Synth Bass", KindOPLL, -12, 13, nullptr, nullptr, nullptr},
	{"Acoustic Bass", KindOPLL, -12, 14, nullptr, nullptr, nullptr},
	{"E.Guitar", KindOPLL, 0, 15, nullptr, nullptr, nullptr},
};
const unsigned FMBankOPLLSize = sizeof(FMBankOPLL) / sizeof(FMBankOPLL[0]);

const TFMChipsPreset FMBankOPL[] = {
	{"Piano", KindOPL, 0, 0, nullptr, &OplPiano, nullptr},
	{"E.Piano", KindOPL, 0, 0, nullptr, &OplEPiano, nullptr},
	{"Organ", KindOPL, 0, 0, nullptr, &OplOrgan, nullptr},
	{"Bass", KindOPL, -12, 0, nullptr, &OplBass, nullptr},
	{"Synth Bass", KindOPL, -12, 0, nullptr, &OplSynthBass, nullptr},
	{"Brass", KindOPL, 0, 0, nullptr, &OplBrass, nullptr},
	{"Strings", KindOPL, 0, 0, nullptr, &OplStrings, nullptr},
	{"Flute", KindOPL, 0, 0, nullptr, &OplFlute, nullptr},
	{"Clarinet", KindOPL, 0, 0, nullptr, &OplClarinet, nullptr},
	{"Square Lead", KindOPL, 0, 0, nullptr, &OplLead, nullptr},
	{"Bell", KindOPL, 12, 0, nullptr, &OplBell, nullptr},
	{"Vibraphone", KindOPL, 0, 0, nullptr, &OplVibes, nullptr},
	{"Guitar", KindOPL, 0, 0, nullptr, &OplGuitar, nullptr},
};
const unsigned FMBankOPLSize = sizeof(FMBankOPL) / sizeof(FMBankOPL[0]);

// ---- 4op YMF271 (OPX) ---------------------------------------------------------------
// Sloty S1..S4 (banky 0-3). Nejčastější algoritmus 6 = dvě dvojice S1>S3 a S2>S4 (nosiče
// S3, S4; jako OPN alg. 4 s prohozeným S2/S3), 10 = S1>S3 + S2 + S4, 15 = 4 nosiče.
// Specialita OPX: vlnové tvary WS (půlsinus, |sin|, sin², „velbloud“), hloubka modulace
// ML a akumulátor ACC (Fuzz Bass), LFO s vlastním tvarem na každém patchi.
// Index = TFMChipsPreset::nInstrument v FMBankOPX.
//                 AR  DR  SR  RR  SL  TL  KS MUL DT  WS ML AM ACC
const TOPXPatch FMPatchesOPX[] = {
	// 0 OPX Bass: druhý modulátor půlsinus (tvrdší útok)
	{6, 5, 0, 0, 0, 0,
	 {{31, 14,  0, 15,  6, 28,  2,  1, 0,  0, 0, 0, 0},
	  {31, 12,  2, 15,  5, 30,  2,  2, 0,  3, 0, 0, 0},
	  {31,  8,  3, 10,  2,  2,  2,  1, 3,  0, 0, 0, 0},
	  {31,  6,  4, 10,  2,  4,  2,  1, 7,  0, 0, 0, 0}}},
	// 1 Fuzz Bass: S1 s akumulátorem = obdélník, moduluje S3 hloubkou π (±90° = kruhová
	// modulace znaménkem), S2>S4 dodá sinusové tělo
	{6, 0, 0, 0, 0, 0,
	 {{31,  0,  0, 15,  0,  0,  2,  1, 0,  0, 0, 0, 1},
	  {31, 10,  0, 15,  4, 32,  2,  1, 0,  0, 0, 0, 0},
	  {31,  4,  2, 10,  1,  8,  2,  1, 0,  0, 4, 0, 0},
	  {31,  6,  3, 10,  2,  8,  2,  1, 3,  0, 0, 0, 0}}},
	// 2 Synth Bass: modulátory sin²
	{6, 6, 0, 0, 0, 0,
	 {{31,  8,  0, 15,  4, 22,  0,  1, 0,  1, 0, 0, 0},
	  {31, 10,  0, 15,  6, 30,  0,  2, 0,  1, 0, 0, 0},
	  {31,  4,  0, 12,  1,  6,  0,  1, 3,  0, 0, 0, 0},
	  {31,  4,  0, 12,  1,  6,  0,  1, 7,  0, 0, 0, 0}}},
	// 3 Brass: modulátor |sin|, jemné vibrato LFO (trojúhelník ~5,4 Hz)
	{6, 5, 0xD0, 3, 2, 0,
	 {{18,  6,  0, 15,  3, 26,  2,  1, 0,  0, 0, 0, 0},
	  {18,  6,  0, 15,  3, 30,  2,  1, 0,  2, 0, 0, 0},
	  {22,  4,  0,  8,  1,  8,  2,  1, 3,  0, 0, 0, 0},
	  {22,  4,  0,  8,  1,  8,  2,  1, 7,  0, 0, 0, 0}}},
	// 4 E.Piano: kovový „tine“ (MUL 14) a |sin| pro štěkavý útok
	{6, 3, 0, 0, 0, 0,
	 {{31, 14,  4, 15, 10, 42,  3, 14, 0,  0, 0, 0, 0},
	  {31, 10,  2, 15,  6, 34,  2,  1, 0,  2, 0, 0, 0},
	  {31,  8,  3,  8,  4,  8,  3,  1, 3,  0, 0, 0, 0},
	  {31,  6,  2,  8,  3,  8,  2,  1, 7,  0, 0, 0, 0}}},
	// 5 Strings: rozladěné dvojice, modulátory sin², vibrato
	{6, 4, 0xD0, 3, 3, 0,
	 {{16,  4,  0,  8,  2, 30,  0,  1, 3,  1, 0, 0, 0},
	  {16,  4,  0,  8,  2, 32,  0,  1, 7,  1, 0, 0, 0},
	  {14,  2,  0,  6,  1, 10,  0,  1, 3,  0, 0, 0, 0},
	  {14,  2,  0,  6,  1, 10,  0,  1, 7,  0, 0, 0, 0}}},
	// 6 Saw Lead: zpětná vazba 6
	{6, 6, 0, 0, 0, 0,
	 {{31,  0,  0, 15,  0, 20,  0,  1, 0,  0, 0, 0, 0},
	  {31,  0,  0, 15,  0, 28,  0,  1, 0,  0, 0, 0, 0},
	  {31,  2,  0, 10,  1,  6,  0,  1, 3,  0, 0, 0, 0},
	  {31,  2,  0, 10,  1,  8,  0,  1, 7,  0, 0, 0, 0}}},
	// 7 Pulse Lead: nosič půlsinus, modulátor sin 2ωt v první půlce
	{6, 2, 0, 0, 0, 0,
	 {{31,  0,  0, 15,  0, 24,  0,  2, 0,  4, 0, 0, 0},
	  {31,  0,  0, 15,  0, 34,  0,  3, 0,  0, 0, 0, 0},
	  {31,  2,  0, 10,  1,  6,  0,  1, 0,  3, 0, 0, 0},
	  {31,  2,  0, 10,  1, 10,  0,  1, 3,  0, 0, 0, 0}}},
	// 8 Organ: 4 nosiče (16', 8', 4' půlsinus, 2' |sin|)
	{15, 2, 0, 0, 0, 0,
	 {{31,  0,  0, 10,  0, 18,  0,  1, 0,  0, 0, 0, 0},
	  {31,  0,  0, 10,  0, 22,  0,  2, 0,  3, 0, 0, 0},
	  {31,  0,  0, 10,  0, 26,  0,  4, 0,  2, 0, 0, 0},
	  {31,  0,  0, 10,  0, 20,  0,  0, 0,  0, 0, 0, 0}}},
	// 9 Bell
	{6, 0, 0, 0, 0, 0,
	 {{31,  6,  3,  6,  6, 30,  2,  7, 3,  0, 0, 0, 0},
	  {31,  5,  2,  5,  6, 34,  2, 13, 0,  1, 0, 0, 0},
	  {31,  6,  3,  5,  8,  8,  2,  2, 0,  0, 0, 0, 0},
	  {31,  5,  2,  5,  8,  8,  2,  4, 0,  0, 0, 0, 0}}},
	// 10 Marimba
	{6, 0, 0, 0, 0, 0,
	 {{31, 18,  0, 15, 15, 36,  2,  4, 0,  0, 0, 0, 0},
	  {31, 20,  0, 15, 15, 40,  2, 10, 0,  0, 0, 0, 0},
	  {31, 10,  0, 10, 15,  6,  2,  1, 0,  0, 0, 0, 0},
	  {31, 13,  0, 10, 15, 10,  2,  1, 0,  0, 0, 0, 0}}},
	// 11 Clav: nosiče sin 2ωt a |sin 2ωt| v první půlce periody
	{6, 4, 0, 0, 0, 0,
	 {{31, 16,  0, 15, 15, 30,  3,  3, 0,  0, 0, 0, 0},
	  {31, 14,  0, 15, 15, 34,  3,  1, 0,  0, 0, 0, 0},
	  {31, 10,  6, 12,  6,  8,  3,  1, 0,  4, 0, 0, 0},
	  {31, 10,  6, 12,  6, 10,  3,  1, 3,  5, 0, 0, 0}}},
	// 12 Choir Pad: alg. 10 (S1>S3, S2, S4), nosiče sin², tremolo a vibrato ~3,6 Hz
	{10, 0, 0xC8, 3, 2, 1,
	 {{10,  2,  0,  7,  1, 34,  0,  1, 0,  0, 0, 0, 0},
	  {10,  2,  0,  7,  1, 14,  0,  1, 3,  1, 0, 1, 0},
	  {10,  2,  0,  7,  1, 14,  0,  2, 7,  1, 0, 0, 0},
	  {10,  2,  0,  7,  1, 14,  0,  1, 7,  1, 0, 1, 0}}},
};

const TFMChipsPreset FMBankOPX[] = {
	{"OPX Bass", KindOPX, -12, 0, nullptr, nullptr, nullptr},
	{"Fuzz Bass", KindOPX, -12, 1, nullptr, nullptr, nullptr},
	{"Synth Bass", KindOPX, -12, 2, nullptr, nullptr, nullptr},
	{"Brass", KindOPX, 0, 3, nullptr, nullptr, nullptr},
	{"E.Piano", KindOPX, 0, 4, nullptr, nullptr, nullptr},
	{"Strings", KindOPX, 0, 5, nullptr, nullptr, nullptr},
	{"Saw Lead", KindOPX, 0, 6, nullptr, nullptr, nullptr},
	{"Pulse Lead", KindOPX, 0, 7, nullptr, nullptr, nullptr},
	{"Organ", KindOPX, 0, 8, nullptr, nullptr, nullptr},
	{"Bell", KindOPX, 12, 9, nullptr, nullptr, nullptr},
	{"Marimba", KindOPX, 0, 10, nullptr, nullptr, nullptr},
	{"Clav", KindOPX, 0, 11, nullptr, nullptr, nullptr},
	{"Choir Pad", KindOPX, 0, 12, nullptr, nullptr, nullptr},
};
const unsigned FMBankOPXSize = sizeof(FMBankOPX) / sizeof(FMBankOPX[0]);

const TFMChipsPreset FMDrumKit = {"FM Drums", KindDrums, 0, 0, nullptr, nullptr, nullptr};

// Bicí 4op (pořadí podle Patch… výše)
const TFMPatch4 FMDrumPatches4[] = {
	// kopák: sinus S4 s pokleslou výškou, S3 dodá úder
	{4, 0, 0,
	 {{31,  0,  0, 15, 15,127, 0,  1, 0, 0},
	  {31,  0,  0, 15, 15,127, 0,  1, 0, 0},
	  {31, 24,  0, 15, 15, 28, 0,  2, 0, 0},
	  {31, 12,  6, 15, 15,  0, 0,  1, 0, 0}}},
	// snare: S1 se zpětnou vazbou 7 (šum) moduluje S2, S4 = tělo
	{4, 7, 0,
	 {{31, 14,  0, 15, 15,  0, 0, 15, 0, 0},
	  {31, 13,  8, 15, 15,  4, 0,  1, 0, 0},
	  {31, 20,  0, 15, 15, 40, 0,  1, 0, 0},
	  {31, 16,  0, 15, 15,  8, 0,  1, 0, 0}}},
	// tom
	{4, 0, 0,
	 {{31,  0,  0, 15, 15,127, 0,  1, 0, 0},
	  {31,  0,  0, 15, 15,127, 0,  1, 0, 0},
	  {31, 20,  0, 15, 15, 36, 0,  1, 0, 0},
	  {31,  9,  4, 15, 15,  2, 0,  1, 0, 0}}},
	// zavřený hi-hat: nesouměrné násobky + zpětná vazba = kovový šum
	{4, 7, 0,
	 {{31, 20,  0, 15, 15,  0, 0, 15, 3, 0},
	  {31, 22,  0, 15, 15,  6, 0, 11, 0, 0},
	  {31, 20,  0, 15, 15, 10, 0, 13, 5, 0},
	  {31, 22,  0, 15, 15,  8, 0,  9, 0, 0}}},
	// otevřený hi-hat
	{4, 7, 0,
	 {{31, 12,  0, 10, 15,  0, 0, 15, 3, 0},
	  {31, 14,  0, 10, 15,  6, 0, 11, 0, 0},
	  {31, 12,  0, 10, 15, 10, 0, 13, 5, 0},
	  {31, 14,  0, 10, 15,  8, 0,  9, 0, 0}}},
	// činel
	{4, 7, 0,
	 {{31,  8,  0,  6, 15,  0, 0, 15, 3, 0},
	  {31,  9,  0,  6, 15,  8, 0, 11, 0, 0},
	  {31,  8,  0,  6, 15,  6, 0,  7, 5, 0},
	  {31,  9,  0,  6, 15, 10, 0,  5, 0, 0}}},
};

// Rytmus Y8950 (perkusivní obálky, EG = 0)
const TOPLPatch FMRhythmOPL[3] = {
	// kanál 6: BD
	{3, 0, {{0, 0, 0, 0, 1, 0, 14, 15, 8, 4, 6}, {0, 0, 0, 0, 1, 0, 0, 15, 6, 4, 6}}},
	// kanál 7: HH (modulátor), SD (nosič)
	{0, 0, {{0, 0, 0, 0, 1, 0, 0, 15, 8, 15, 8}, {0, 0, 0, 0, 1, 0, 0, 15, 7, 15, 7}}},
	// kanál 8: TOM (modulátor), CY (nosič)
	{0, 0, {{0, 0, 0, 0, 1, 0, 0, 15, 6, 15, 6}, {0, 0, 0, 0, 1, 0, 0, 15, 4, 15, 4}}},
};

const TFMDrum* FMChipsDrumFor(uint8_t nNote)
{
	if (nNote < 35 || nNote >= 35 + sizeof(DrumMap) / sizeof(DrumMap[0]))
		return nullptr;
	return DrumMap[nNote - 35];
}
