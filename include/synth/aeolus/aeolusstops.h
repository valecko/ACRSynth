//
// aeolusstops.h
//
// ACRSynth: Aeolus stop definitions (*.ae0 files of the "stops" data by Fons
// Adriaensen, GPLv2+) embedded in the program, so the Aeolus engine needs no
// files on the SD card. The pipe waves are generated from them at start.
//
// This file is part of ACRSynth (mt32-pi fork), GPLv3+.
//

#ifndef _aeolusstops_h
#define _aeolusstops_h

struct TAeolusStopFile
{
	const char* Name; // file name without path, e.g. "flute8.ae0"
	const unsigned char* Begin;
	const unsigned char* End;
};

extern const TAeolusStopFile AeolusStopFiles[];
extern const unsigned AeolusStopFileCount;

#endif
