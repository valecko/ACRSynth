//
// physical_wav_test.cpp
//
// Host test for CPhysicalCore (Elements + Rings): renders every model (a held
// note, then a 4-note chord), writes one WAV, and reports per model the peak,
// the tuning of the held note (Goertzel scan around the expected fundamental)
// and the render time per second of audio.
//
// Usage: physical_wav_test out.wav [elements_voices] [rings_polyphony]
//

#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>

#include "synth/physical/physicalcore.h"

namespace
{
	constexpr unsigned Rate = CPhysicalCore::SampleRate;

	void WriteWav(const char* pPath, const std::vector<float>& Samples)
	{
		FILE* f = fopen(pPath, "wb");
		if (!f)
			return;
		const uint32_t nData = static_cast<uint32_t>(Samples.size() * 2);
		const uint32_t nRiff = 36 + nData;
		const uint16_t nFormat = 1, nChannels = 2, nBits = 16, nAlign = 4;
		const uint32_t nRate = Rate, nBytes = Rate * 4, nFmt = 16;
		fwrite("RIFF", 1, 4, f); fwrite(&nRiff, 4, 1, f); fwrite("WAVEfmt ", 1, 8, f);
		fwrite(&nFmt, 4, 1, f); fwrite(&nFormat, 2, 1, f); fwrite(&nChannels, 2, 1, f);
		fwrite(&nRate, 4, 1, f); fwrite(&nBytes, 4, 1, f); fwrite(&nAlign, 2, 1, f); fwrite(&nBits, 2, 1, f);
		fwrite("data", 1, 4, f); fwrite(&nData, 4, 1, f);
		for (float s : Samples)
		{
			s = s > 1.0f ? 1.0f : (s < -1.0f ? -1.0f : s);
			const int16_t v = static_cast<int16_t>(s * 32767.0f);
			fwrite(&v, 2, 1, f);
		}
		fclose(f);
	}

	double Goertzel(const std::vector<float>& Mono, double nFreq)
	{
		const double w = 2.0 * M_PI * nFreq / Rate, c = 2.0 * cos(w);
		double s1 = 0, s2 = 0;
		for (float x : Mono)
		{
			const double s0 = x + c * s1 - s2;
			s2 = s1;
			s1 = s0;
		}
		return s1 * s1 + s2 * s2 - c * s1 * s2;
	}

	// Strongest frequency within +-100 cents of nExpected, in cents
	double TuningCents(const std::vector<float>& Mono, double nExpected)
	{
		double nBest = 0, nBestCents = 0;
		for (int nCents = -100; nCents <= 100; ++nCents)
		{
			const double e = Goertzel(Mono, nExpected * pow(2.0, nCents / 1200.0));
			if (e > nBest)
			{
				nBest = e;
				nBestCents = nCents;
			}
		}
		return nBestCents;
	}

	double nRenderSeconds = 0;
	size_t nRenderedFrames = 0;

	void Run(CPhysicalCore& Core, float nSeconds, std::vector<float>& Out, float* pPeak, std::vector<float>* pMono)
	{
		const size_t nFrames = static_cast<size_t>(nSeconds * Rate);
		std::vector<float> Buffer(256 * 2);
		for (size_t n = 0; n < nFrames; n += 256)
		{
			const auto Start = std::chrono::steady_clock::now();
			Core.Render(Buffer.data(), 256);
			nRenderSeconds += std::chrono::duration<double>(std::chrono::steady_clock::now() - Start).count();
			nRenderedFrames += 256;
			for (size_t i = 0; i < 256; ++i)
			{
				const float l = Buffer[i * 2], r = Buffer[i * 2 + 1];
				if (!std::isfinite(l) || !std::isfinite(r))
				{
					printf("  NaN/Inf!\n");
					exit(1);
				}
				Out.push_back(l);
				Out.push_back(r);
				if (pPeak)
					*pPeak = std::max(*pPeak, std::max(fabsf(l), fabsf(r)));
				if (pMono)
					pMono->push_back(0.5f * (l + r));
			}
		}
	}

	void Send(CPhysicalCore& Core, uint8_t a, uint8_t b, uint8_t c) { Core.ShortMessage(a | (b << 8) | (c << 16)); }
}

int main(int argc, char** argv)
{
	const char* pOut = argc > 1 ? argv[1] : "physical_test.wav";
	const unsigned nVoices = argc > 2 ? atoi(argv[2]) : 4;
	const unsigned nRings = argc > 3 ? atoi(argv[3]) : 4;

	CPhysicalCore Core;
	if (!Core.Initialize(nVoices, nRings))
	{
		printf("Initialize failed\n");
		return 1;
	}

	std::vector<float> Out;
	int nFailures = 0;
	for (unsigned nModel = 0; nModel < CPhysicalCore::Models; ++nModel)
	{
		Send(Core, 0xC0, nModel, 0);
		nRenderSeconds = 0;
		nRenderedFrames = 0;

		// Held A3 (220 Hz): tuning
		float nPeak = 0;
		std::vector<float> Mono;
		Send(Core, 0x90, 57, 100);
		Run(Core, 0.3f, Out, &nPeak, nullptr); // attack
		Run(Core, 0.8f, Out, &nPeak, &Mono);
		Send(Core, 0x80, 57, 0);
		Run(Core, 0.6f, Out, &nPeak, nullptr);
		const double nCents = TuningCents(Mono, 220.0);

		// Chord C4 E4 G4 C5 (all voices in use)
		const uint8_t Chord[] = {60, 64, 67, 72};
		for (uint8_t n : Chord)
			Send(Core, 0x90, n, 100);
		Run(Core, 1.2f, Out, &nPeak, nullptr);
		for (uint8_t n : Chord)
			Send(Core, 0x80, n, 0);
		Run(Core, 1.2f, Out, &nPeak, nullptr);

		const double nLoad = 1000.0 * nRenderSeconds * Rate / nRenderedFrames;
		const bool bOK = nPeak > 0.01f;
		nFailures += !bOK;
		printf("%2u %-12s peak %.3f %s  tuning %+4.0f cents  render %5.1f ms per 1 s, voices after release %u\n", nModel + 1,
		       CPhysicalCore::GetModelName(nModel), nPeak, bOK ? "OK" : "TICHO", nCents, nLoad, Core.GetActiveVoices());
	}

	WriteWav(pOut, Out);
	printf("%s: %.1f s, %d failures\n", pOut, Out.size() / 2.0 / Rate, nFailures);
	return nFailures ? 1 : 0;
}
