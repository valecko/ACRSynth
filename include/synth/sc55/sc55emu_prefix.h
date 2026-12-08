//
// sc55emu_prefix.h
//
// ACRSynth: common prefix of the translation units that compile the Nuked-SC55
// emulator (https://github.com/nukeykt/Nuked-SC55, GPL-2.0-or-later) inside
// namespace NukedSC55 (src/synth/sc55/sc55emu_*.cpp).
//
// The upstream sources keep the whole emulator state in global variables with
// generic names (mcu, pcm, sm, timer, rom1, ram, ...). Each sc55emu_*.cpp includes
// one unchanged upstream .cpp inside namespace NukedSC55, so none of these names
// can clash with Mini-JV880 (JV-880 engine), Circle or other engines. The system
// headers used by upstream are included here first, outside the namespace (their
// include guards then skip them inside the namespace).
//
// This file is part of ACRSynth (mt32-pi fork).
//

#ifndef _sc55emu_prefix_h
#define _sc55emu_prefix_h

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

namespace NukedSC55
{
	// The emulator prints unknown register accesses from the audio path; inside the
	// namespace this shadows ::printf for the upstream code (no output, no cost)
	inline int printf(const char*, ...) { return 0; }
}

#endif
