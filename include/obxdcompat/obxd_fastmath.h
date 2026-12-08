//
// obxd_fastmath.h
//
// ACRSynth: fast float approximations of the libm functions that the OB-Xd
// engine calls for every voice and sample (filter cutoff tan, pitch exp, 24 dB
// filter damping atan). Included by src/synth/obxd/obxdcore.cpp right before
// <SynthEngine.h>: the macros below redirect the calls in the (unchanged) engine
// headers; obxd_fastmath_end.h removes them again. With OBXD_EXACT_MATH defined
// the engine keeps libm (tests/obxd compares both).
//
// Accuracy (checked with numpy against double precision):
//   tan   Pade 7/6 on [0, pi/2 - 6.5e-4]   relative error 4e-6 (float: ~1e-4 next to pi/2)
//   exp   2^n * 5th order polynomial       relative error 2.3e-7
//   atan  odd 11th order polynomial        absolute error 1.7e-6 rad
//
// This file is part of mt32-pi (GPLv3 or later), see obxdcore.h.
//

#ifndef _obxd_fastmath_h
#define _obxd_fastmath_h

#include <cstdint>
#include <cstring>

namespace ObxdFastMath
{
	// tan(x) for 0 <= x < pi/2 (cutoff / brightness pre-warping, x = pi * f / fs)
	inline float Tan(float x)
	{
		const float x2 = x * x;
		return x * (135135.0f + x2 * (-17325.0f + x2 * (378.0f - x2))) /
		       (135135.0f + x2 * (-62370.0f + x2 * (3150.0f - 28.0f * x2)));
	}

	inline float Exp(float x)
	{
		// e^x = 2^y, y = n + f, 0 <= f < 1
		float y = x * 1.44269504f;
		if (y < -126.0f)
			return 0.0f;
		if (y > 127.0f)
			y = 127.0f;
		const float n = static_cast<float>(static_cast<int>(y + 127.0f)) - 127.0f; // floor
		const float f = y - n;
		const float p = 0.99999977f + f * (0.69315678f + f * (0.24013168f + f * (0.05587657f + f * (0.00894058f + f * 0.00189438f))));
		const uint32_t nBits = static_cast<uint32_t>(static_cast<int>(n) + 127) << 23;
		float nScale;
		memcpy(&nScale, &nBits, sizeof(nScale));
		return p * nScale;
	}

	inline float Atan(float x)
	{
		const float a = x < 0.0f ? -x : x;
		const bool bInvert = a > 1.0f;
		const float t = bInvert ? 1.0f / a : a;
		const float t2 = t * t;
		float r = t * (0.99997726f + t2 * (-0.33262347f + t2 * (0.19354346f + t2 * (-0.11643287f + t2 * (0.05265332f + t2 * -0.01172120f)))));
		if (bInvert)
			r = 1.57079633f - r;
		return x < 0.0f ? -r : r;
	}
}

#ifndef OBXD_EXACT_MATH
#define tan ObxdFastMath::Tan
#define tanf ObxdFastMath::Tan
#define atan ObxdFastMath::Atan
#define expf ObxdFastMath::Exp
#endif

#endif
