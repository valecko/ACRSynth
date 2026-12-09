//
// sid_prefix.h
//
// ACRSynth: vkládá se (-include) před reSIDfp a sidcore.cpp v překladu kernelu.
// Circle má vlastní <assert.h>, který načte <circle/macros.h> s makry WEAK
// (__attribute__((weak))) a likely / unlikely. reSIDfp používá WEAK jako hodnotu
// enumu CombinedWaveforms a likely / unlikely si definuje sám (siddefs-fp.h).
// Hlavička macros.h se tu načte dopředu a kolidující makra se zruší; další
// vložení macros.h už nic nedefinuje (strážné makro).
// Circle překládá s -ffreestanding: <cmath> libstdc++ pak nemá std::log1p
// (FilterModelConfig6581.cpp), doplní se z newlib.
//
// This file is part of ACRSynth (mt32-pi fork), GPLv3+.
//

#ifndef _sid_prefix_h
#define _sid_prefix_h

#include <assert.h>

#undef WEAK

// Stejné jako v siddefs-fp.h (shodná redefinice nevyvolá varování); assert
// Circle je dál používá
#undef likely
#undef unlikely
#define likely(x)      __builtin_expect(!!(x), 1)
#define unlikely(x)    __builtin_expect(!!(x), 0)

#include <cmath>
#include <math.h>

namespace std
{
	using ::log1p;
}

#endif
