//
// obxd_juce.h
//
// ACRSynth: minimal stand-in for the few JUCE facilities the OB-Xd 2.10 engine
// headers (Source/Engine) use, so that they compile unchanged without JUCE.
// Include before <SynthEngine.h>; only src/synth/obxd/obxdcore.cpp does.
//
// This file is part of mt32-pi (GPLv3 or later), see obxdcore.h.
//

#ifndef _obxd_juce_h
#define _obxd_juce_h

#include <climits>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <math.h>

// Engine/SynthEngine.h includes "../PluginProcessor.h" (the JUCE plug-in class):
// its include guard makes it empty
#define PLUGINPROCESSOR_H_INCLUDED

namespace juce
{
	typedef int64_t int64;
	typedef uint32_t uint32;

	// Params.h (ObxdParams::name), not used by the engine
	typedef const char* String;

	constexpr float float_Pi = 3.14159265358979323846f;

	template <typename T> inline T jmin(T a, T b) { return b < a ? b : a; }
	template <typename T> inline T jmax(T a, T b) { return a < b ? b : a; }
	template <typename T> inline T jlimit(T nLower, T nUpper, T nValue)
	{
		return nValue < nLower ? nLower : (nUpper < nValue ? nUpper : nValue);
	}

	// As JUCE: the double's low word after adding 1.5 * 2^52 (round half to even)
	inline int roundToInt(double nValue)
	{
		const double nShifted = nValue + 6755399441055744.0;
		int64_t nBits;
		std::memcpy(&nBits, &nShifted, sizeof(nBits));
		return static_cast<int>(static_cast<int32_t>(nBits & 0xffffffff));
	}

	inline void zeromem(void* pMemory, size_t nBytes) { std::memset(pMemory, 0, nBytes); }

	// juce::Random: same 48-bit linear congruential generator. The "system"
	// generator has a fixed seed (JUCE seeds it from the clock), so the per-voice
	// random detune is reproducible.
	class Random
	{
	public:
		Random() : m_nSeed(1) {}
		explicit Random(int64 nSeed) : m_nSeed(nSeed) {}

		int nextInt()
		{
			m_nSeed = static_cast<int64>((static_cast<uint64_t>(m_nSeed) * 0x5deece66dULL + 11) & 0xffffffffffffULL);
			return static_cast<int>(m_nSeed >> 16);
		}

		int64 nextInt64()
		{
			const uint64_t nHigh = static_cast<uint32>(nextInt());
			return static_cast<int64>((nHigh << 32) | static_cast<uint32>(nextInt()));
		}

		float nextFloat()
		{
			const float nResult = static_cast<float>(static_cast<uint32>(nextInt())) / 4294967296.0f;
			return nResult < 1.0f ? nResult : 0.99999994f;
		}

		static Random& getSystemRandom()
		{
			static Random SystemRandom(0x0b5d);
			return SystemRandom;
		}

	private:
		int64 m_nSeed;
	};
}

using namespace juce;

#endif
