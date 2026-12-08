//
// stkrawwaves.cpp
//
// ACRSynth: the STK rawwaves used by the STK engine instruments, embedded with
// the assembler directive .incbin directly from the STK clone (no generated
// source file). STK_RAWWAVES_DIR (with a trailing slash) is defined by the
// makefile, e.g. -DSTK_RAWWAVES_DIR=\"/work/hammond/external/stk/rawwaves/\".
//
// This file is part of ACRSynth (mt32-pi fork), GPLv3+.
//

#include "synth/stk/stkrawwaves.h"

#ifndef STK_RAWWAVES_DIR
#error "STK_RAWWAVES_DIR must be defined (directory of the STK rawwaves)"
#endif

// .previous is ELF only: the PE/COFF (MinGW) build returns to .text
#if defined(_WIN32)
#define STK_RODATA_SECTION ".section .rdata,\"dr\"\n"
#define STK_PREVIOUS_SECTION ".text\n"
#else
#define STK_RODATA_SECTION ".section .rodata\n"
#define STK_PREVIOUS_SECTION ".previous\n"
#endif

// Rawwaves opened by the instruments of CStkCore (FM: sinewave, fwavblnk;
// Mandolin: mand1-12; ModalBar: marmstk1; Moog: mandpluk, impuls20)
#define STK_RAWWAVE_LIST(X) \
	X(sinewave) X(fwavblnk) X(marmstk1) X(mandpluk) X(impuls20) \
	X(mand1) X(mand2) X(mand3) X(mand4) X(mand5) X(mand6) \
	X(mand7) X(mand8) X(mand9) X(mand10) X(mand11) X(mand12)

#define STK_INCBIN(name)                                          \
	asm(STK_RODATA_SECTION                                        \
	    ".balign 4\n"                                             \
	    ".global acr_stk_" #name "\n"                             \
	    "acr_stk_" #name ":\n"                                    \
	    ".incbin \"" STK_RAWWAVES_DIR #name ".raw\"\n"            \
	    ".global acr_stk_" #name "_end\n"                         \
	    "acr_stk_" #name "_end:\n"                                \
	    STK_PREVIOUS_SECTION);                                    \
	extern "C" const unsigned char acr_stk_##name[], acr_stk_##name##_end[];

STK_RAWWAVE_LIST(STK_INCBIN)

#define STK_ENTRY(name) {#name ".raw", acr_stk_##name, acr_stk_##name##_end},

const TStkRawwave StkRawwaves[] = {STK_RAWWAVE_LIST(STK_ENTRY)};
const unsigned StkRawwaveCount = sizeof(StkRawwaves) / sizeof(StkRawwaves[0]);
