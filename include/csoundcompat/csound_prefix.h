//
// csound_prefix.h
//
// ACRSynth: vkládá se (-include) před C++ zdroje knihovny Csound (opcody v
// Opcodes/*.cpp) v překladu pro Pi. Circle překládá s -ffreestanding a
// libstdc++ toolchainu aarch64-none-elf je postavená bez _GLIBCXX_USE_C99_MATH_TR1:
// <cmath> pak nemá v std:: funkce C99 (round, trunc, fmin, …), které opcody
// používají i jako ukazatele na funkci float(float) (arrayops.cpp). Doplní se
// z newlib s přetížením pro float a double. Host g++ a MinGW je mají, tam se
// hlavička nevkládá.
//
// This file is part of ACRSynth (mt32-pi fork), GPLv3+.
//

#ifndef _csound_prefix_h
#define _csound_prefix_h

#ifdef __cplusplus

#include <cmath>
#include <math.h>

namespace std
{
#define CSOUND_PREFIX_F1(name) \
	inline float name(float x) { return ::name##f(x); } \
	inline double name(double x) { return ::name(x); }
#define CSOUND_PREFIX_F2(name) \
	inline float name(float x, float y) { return ::name##f(x, y); } \
	inline double name(double x, double y) { return ::name(x, y); }

	CSOUND_PREFIX_F1(cbrt)
	CSOUND_PREFIX_F1(exp2)
	CSOUND_PREFIX_F1(log2)
	CSOUND_PREFIX_F1(round)
	CSOUND_PREFIX_F1(trunc)
	CSOUND_PREFIX_F2(fmin)
	CSOUND_PREFIX_F2(fmax)
	CSOUND_PREFIX_F2(hypot)

#undef CSOUND_PREFIX_F1
#undef CSOUND_PREFIX_F2
}

// <cmath> ruší makro isfinite z math.h, opcody (bformdec2.cpp) ho volají bez std::
using std::isfinite;

#endif

#endif
