//
// obxd_bench.cpp
//
// Render time of CObxdCore: per program a held 6-note chord at polyphony 6,
// the minimum of 8 runs of 0.25 s (render times in Docker on Windows vary by up
// to a factor of 2, the minimum is stable). Built with and without
// -DOBXD_EXACT_MATH by tests/obxd/bench_obxd.sh to compare the fast math.
//
// With "profile" only renders 1 s of program 1 (for callgrind).
//

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <vector>

#include "synth/obxd/obxdcore.h"

int main(int argc, char** argv)
{
	const bool bProfile = argc > 1 && !strcmp(argv[1], "profile");
	std::vector<float> Buffer(512);

	if (bProfile)
	{
		CObxdCore Core(48000);
		Core.SetPolyphony(6);
		for (unsigned i = 0; i < 6; ++i)
			Core.ShortMessage(0x90 | ((48 + 3 * i) << 8) | (100 << 16));
		for (unsigned i = 0; i < 188; ++i)
			Core.Render(Buffer.data(), 256);
		return 0;
	}

	// Brass, pad, strings, clavinet, basses, pluck and the mono bass
	const unsigned Programs[] = {0, 14, 20, 29, 47, 48, 49, 52, 45};
	double nTotal = 0;
	for (unsigned p : Programs)
	{
		CObxdCore Core(48000);
		Core.SetPolyphony(6);
		Core.ShortMessage(0xC0 | (p << 8));
		for (unsigned i = 0; i < 6; ++i)
			Core.ShortMessage(0x90 | ((48 + 3 * i) << 8) | (100 << 16));
		for (unsigned i = 0; i < 100; ++i)
			Core.Render(Buffer.data(), 256);

		double nBest = 1e9;
		for (unsigned r = 0; r < 8; ++r)
		{
			const auto Start = std::chrono::steady_clock::now();
			for (unsigned i = 0; i < 47; ++i)
				Core.Render(Buffer.data(), 256);
			const double nSeconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - Start).count();
			nBest = std::min(nBest, 1000.0 * nSeconds / (47 * 256 / 48000.0));
		}
		nTotal += nBest;
		printf("%2u %-22s v%u %6.1f ms per 1 s\n", p + 1, CObxdCore::GetProgramName(p), Core.GetVoices(), nBest);
	}
	printf("mean %.1f ms per 1 s\n", nTotal / (sizeof(Programs) / sizeof(Programs[0])));
	return 0;
}
