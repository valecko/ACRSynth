//
// bristolmemories.h
//
// ACRSynth: engine Bristol – paměti (presety) emulací z distribuce Bristolu
// (memory/<algo>/<algo><n>.mem, hodnoty ovladačů panelu GUI). Tabulku generuje
// tests/bristol/gen_memories.py do src/synth/bristol/bristolmemories.c.
//
// This file is part of ACRSynth (mt32-pi fork), GPLv3+.
//

#ifndef _bristolmemories_h
#define _bristolmemories_h

#ifdef __cplusplus
extern "C" {
#endif

typedef struct
{
	const char* pAlgo;    // název algoritmu v souboru paměti ("mini", "prophet"…)
	int nLocation;        // číslo paměti (<algo><n>.mem)
	int nCount;           // počet hodnot
	const float* pParams; // hodnoty ovladačů panelu
} TBristolMemory;

extern const TBristolMemory BristolMemories[];
extern const int BristolMemoryCount;

#ifdef __cplusplus
}
#endif

#endif
