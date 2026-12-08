//
// stkrawwaves.h
//
// ACRSynth: STK rawwaves (16-bit big-endian mono, from external/stk/rawwaves)
// embedded in the program, used by the replacement FileRead
// (src/synth/stk/stkfileread.cpp) instead of files on the SD card.
//
// This file is part of ACRSynth (mt32-pi fork), GPLv3+.
//

#ifndef _stkrawwaves_h
#define _stkrawwaves_h

struct TStkRawwave
{
	const char* Name; // file name without path, e.g. "sinewave.raw"
	const unsigned char* Begin;
	const unsigned char* End;
};

extern const TStkRawwave StkRawwaves[];
extern const unsigned StkRawwaveCount;

#endif
