//
// obxd_compare.cpp
//
// Accuracy of the fast math in the OB-Xd engine (include/obxdcompat/obxd_fastmath.h):
// built twice, with and without -DOBXD_EXACT_MATH. "render" writes the raw float
// output of a fixed sequence (every 8th program: a held chord and its release);
// "compare" prints the difference of two such files relative to the signal.
// The engine is deterministic (fixed random seeds), so both runs are comparable
// sample by sample.
//
// Usage: obxd_compare render out.raw
//        obxd_compare compare exact.raw fast.raw
//

#include <cmath>
#include <cstdio>
#include <cstring>
#include <vector>

#include "synth/obxd/obxdcore.h"

namespace
{
	int Render(const char* pPath)
	{
		CObxdCore Core(48000);
		Core.SetPolyphony(6);
		std::vector<float> Out, Buffer(256 * 2);
		const auto Run = [&](unsigned nBlocks) {
			for (unsigned i = 0; i < nBlocks; ++i)
			{
				Core.Render(Buffer.data(), 256);
				Out.insert(Out.end(), Buffer.begin(), Buffer.end());
			}
		};

		for (unsigned p = 0; p < CObxdCore::Programs; p += 8)
		{
			Core.ShortMessage(0xC0 | (p << 8));
			const unsigned Chord[] = {48, 55, 60, 64, 67, 71};
			for (unsigned n : Chord)
				Core.ShortMessage(0x90 | (n << 8) | (100 << 16));
			Run(188); // 1 s
			for (unsigned n : Chord)
				Core.ShortMessage(0x80 | (n << 8));
			Run(94);
			Core.ShortMessage(0xB0 | (120 << 8));
			Run(10);
		}

		FILE* f = fopen(pPath, "wb");
		if (!f)
			return 1;
		fwrite(Out.data(), sizeof(float), Out.size(), f);
		fclose(f);
		return 0;
	}

	std::vector<float> Load(const char* pPath)
	{
		std::vector<float> Data;
		FILE* f = fopen(pPath, "rb");
		if (!f)
			return Data;
		float Block[4096];
		size_t n;
		while ((n = fread(Block, sizeof(float), 4096, f)) > 0)
			Data.insert(Data.end(), Block, Block + n);
		fclose(f);
		return Data;
	}

	int Compare(const char* pExact, const char* pFast)
	{
		const std::vector<float> A = Load(pExact), B = Load(pFast);
		if (A.empty() || A.size() != B.size())
		{
			printf("compare: files differ in size\n");
			return 1;
		}
		double nSignal = 0, nError = 0, nMaxError = 0;
		for (size_t i = 0; i < A.size(); ++i)
		{
			const double d = static_cast<double>(A[i]) - B[i];
			nSignal += static_cast<double>(A[i]) * A[i];
			nError += d * d;
			nMaxError = std::fmax(nMaxError, std::fabs(d));
		}
		const double nDB = 10.0 * std::log10(nError / nSignal + 1e-30);
		// The filters and oscillators feed back, so tiny differences accumulate:
		// -40 dB (1 % of the signal) is far below anything audible in an analog-style synth
		const bool bOK = nDB < -40.0;
		printf("fast math vs libm: error %.1f dB relative to the signal, max |diff| %.4f  %s\n", nDB, nMaxError,
		       bOK ? "OK" : "FAIL");
		return bOK ? 0 : 1;
	}
}

int main(int argc, char** argv)
{
	if (argc == 3 && !strcmp(argv[1], "render"))
		return Render(argv[2]);
	if (argc == 4 && !strcmp(argv[1], "compare"))
		return Compare(argv[2], argv[3]);
	printf("usage: obxd_compare render out.raw | compare exact.raw fast.raw\n");
	return 2;
}
