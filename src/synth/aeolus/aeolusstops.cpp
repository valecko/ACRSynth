//
// aeolusstops.cpp
//
// ACRSynth: the Aeolus stop definitions used by the Aeolus engine, embedded with
// the assembler directive .incbin directly from the unpacked "stops" data (no
// generated source file). AEOLUS_STOPS_DIR (with a trailing slash) is defined by
// the makefile, e.g. -DAEOLUS_STOPS_DIR=\"/work/hammond/external/aeolus/stops/\".
//
// This file is part of ACRSynth (mt32-pi fork), GPLv3+.
//

#include "synth/aeolus/aeolusstops.h"

#ifndef AEOLUS_STOPS_DIR
#error "AEOLUS_STOPS_DIR must be defined (directory of the Aeolus *.ae0 files)"
#endif

// .previous is ELF only: the PE/COFF (MinGW) build returns to .text
#if defined(_WIN32)
#define AEOLUS_RODATA_SECTION ".section .rdata,\"dr\"\n"
#define AEOLUS_PREVIOUS_SECTION ".text\n"
#else
#define AEOLUS_RODATA_SECTION ".section .rodata\n"
#define AEOLUS_PREVIOUS_SECTION ".previous\n"
#endif

// Stops of the ACRSynth organ (see the stop table in aeoluscore.cpp)
#define AEOLUS_STOP_LIST(X) \
	X(I_principal_8) X(rohrflute8) X(gemshorn8) X(harmflute8) X(I_principal_4) X(flute4) \
	X(I_quinte_223) X(I_octave_2) X(tertia) X(I_mixtur5fach) X(I_cymbel) X(I_trumpet) \
	X(new_oboe_fa) X(cromhorne) \
	X(bourdon16) X(P_principal_16) X(P_principal_8) X(trombone)

#define AEOLUS_INCBIN(name)                                       \
	asm(AEOLUS_RODATA_SECTION                                     \
	    ".balign 4\n"                                             \
	    ".global acr_aeolus_" #name "\n"                          \
	    "acr_aeolus_" #name ":\n"                                 \
	    ".incbin \"" AEOLUS_STOPS_DIR #name ".ae0\"\n"            \
	    ".global acr_aeolus_" #name "_end\n"                      \
	    "acr_aeolus_" #name "_end:\n"                             \
	    AEOLUS_PREVIOUS_SECTION);                                 \
	extern "C" const unsigned char acr_aeolus_##name[], acr_aeolus_##name##_end[];

AEOLUS_STOP_LIST(AEOLUS_INCBIN)

#define AEOLUS_ENTRY(name) {#name ".ae0", acr_aeolus_##name, acr_aeolus_##name##_end},

const TAeolusStopFile AeolusStopFiles[] = {AEOLUS_STOP_LIST(AEOLUS_ENTRY)};
const unsigned AeolusStopFileCount = sizeof(AeolusStopFiles) / sizeof(AeolusStopFiles[0]);
