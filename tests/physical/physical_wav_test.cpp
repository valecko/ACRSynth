//
// physical_wav_test.cpp
//
// Host test for CPhysicalCore (Elements, Rings, Warps, Tides): renders every
// model (a held note, then a 4-note chord), writes one WAV of all models plus one
// WAV per model (out_NN.wav), and reports per model the peak, the tuning of the
// held note (Goertzel scan around the expected fundamental) and the render time
// per second of audio. Then: tuning of the pure Warps carrier and Tides
// oscillator over 5 octaves, every Warps algorithm, and the render time with all
// Warps / Tides voices playing.
//
// Usage: physical_wav_test out.wav [elements_voices] [rings_polyphony] [warps_voices] [tides_voices]
//

#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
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

	double Rms(const std::vector<float>& Mono)
	{
		double nSum = 0;
		for (float x : Mono)
			nSum += x * x;
		return Mono.empty() ? 0 : sqrt(nSum / Mono.size());
	}

	// Tuning of a held note over 5 octaves (the model and its CC are already set)
	int CheckTuning(CPhysicalCore& Core, const char* pName, std::vector<float>& Out)
	{
		int nFailures = 0;
		printf("%s tuning:", pName);
		for (uint8_t nNote : {33, 45, 57, 69, 81})
		{
			std::vector<float> Mono;
			Send(Core, 0x90, nNote, 100);
			Run(Core, 0.2f, Out, nullptr, nullptr);
			Run(Core, 0.5f, Out, nullptr, &Mono);
			Send(Core, 0x80, nNote, 0);
			Run(Core, 0.3f, Out, nullptr, nullptr);
			const double nCents = TuningCents(Mono, 440.0 * pow(2.0, (nNote - 69) / 12.0));
			const bool bOK = fabs(nCents) <= 5.0;
			nFailures += !bOK;
			printf(" %u:%+.0fc%s", nNote, nCents, bOK ? "" : "(!)");
		}
		printf("\n");
		return nFailures;
	}

	// Render time with nNotes held notes for 1 s
	double FullLoad(CPhysicalCore& Core, unsigned nModel, unsigned nNotes, std::vector<float>& Out, float* pPeak)
	{
		Send(Core, 0xC0, nModel, 0);
		for (unsigned i = 0; i < nNotes; ++i)
			Send(Core, 0x90, 48 + 5 * i, 100);
		Run(Core, 0.2f, Out, pPeak, nullptr);
		nRenderSeconds = 0;
		nRenderedFrames = 0;
		Run(Core, 1.0f, Out, pPeak, nullptr);
		const double nLoad = 1000.0 * nRenderSeconds * Rate / nRenderedFrames;
		for (unsigned i = 0; i < nNotes; ++i)
			Send(Core, 0x80, 48 + 5 * i, 0);
		Run(Core, 0.5f, Out, pPeak, nullptr);
		return nLoad;
	}
}

int main(int argc, char** argv)
{
	setvbuf(stdout, nullptr, _IONBF, 0);
	const char* pOut = argc > 1 ? argv[1] : "physical_test.wav";
	const unsigned nVoices = argc > 2 ? atoi(argv[2]) : 4;
	const unsigned nRings = argc > 3 ? atoi(argv[3]) : 4;
	const unsigned nWarps = argc > 4 ? atoi(argv[4]) : 4;
	const unsigned nTides = argc > 5 ? atoi(argv[5]) : 6;

	CPhysicalCore Core;
	if (!Core.Initialize(nVoices, nRings, nWarps, nTides))
	{
		printf("Initialize failed\n");
		return 1;
	}

	std::vector<float> Out;
	int nFailures = 0;
	for (unsigned nModel = 0; nModel < CPhysicalCore::Models; ++nModel)
	{
		const size_t nModelStart = Out.size();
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
		printf("%2u %-8s %-12s peak %.3f %s  tuning %+4.0f cents  render %5.1f ms per 1 s, voices after release %u\n", nModel + 1,
		       CPhysicalCore::GetModuleName(CPhysicalCore::GetModule(nModel)), CPhysicalCore::GetModelName(nModel), nPeak,
		       bOK ? "OK" : "TICHO", nCents, nLoad, Core.GetActiveVoices());

		// One WAV per model: out_NN.wav
		std::string Path(pOut);
		const size_t nDot = Path.rfind(".wav");
		char Suffix[16];
		snprintf(Suffix, sizeof(Suffix), "_%02u.wav", nModel + 1);
		Path = Path.substr(0, nDot == std::string::npos ? Path.size() : nDot) + Suffix;
		WriteWav(Path.c_str(), std::vector<float>(Out.begin() + nModelStart, Out.end()));
	}

	// Warps: pure carrier (xfade, timbre 0 = carrier only), internal sine
	std::vector<float> Extra;
	Send(Core, 0xC0, CPhysicalCore::FirstWarpsModel, 0);
	Send(Core, 0xB0, 102, 0);
	Send(Core, 0xB0, 103, 0);
	Send(Core, 0xB0, 108, 40); // carrier: internal sine
	Send(Core, 0xB0, 110, 127); // sustain
	nFailures += CheckTuning(Core, "Warps carrier", Extra);

	// Tides: gates output, triangle (slope 0.5), AR envelope
	Send(Core, 0xC0, CPhysicalCore::FirstTidesModel + 1, 0);
	Send(Core, 0xB0, 104, 64); // no low-pass / folding
	nFailures += CheckTuning(Core, "Tides oscillator", Extra);

	// Every Warps algorithm (CC 102), a held chord: RMS and peak
	printf("Warps algorithms (Ring Bell, internal triangle carrier, vocoder: pulse):\n");
	const char* const Algorithms[] = {"xfade", "fold", "analog ring", "digital ring", "xor", "comparator", "vocoder", "vocoder long"};
	const uint8_t AlgorithmCC[] = {0, 16, 32, 48, 64, 80, 100, 127};
	for (unsigned a = 0; a < 8; ++a)
	{
		Send(Core, 0xC0, CPhysicalCore::FirstWarpsModel + 2, 0);
		Send(Core, 0xB0, 108, 80);  // internal triangle / vocoder pulse
		Send(Core, 0xB0, 102, AlgorithmCC[a]);
		Send(Core, 0xB0, 110, 100);
		float nPeak = 0;
		std::vector<float> Mono;
		Send(Core, 0x90, 48, 100);
		Send(Core, 0x90, 55, 100);
		Run(Core, 0.2f, Extra, &nPeak, nullptr);
		Run(Core, 0.6f, Extra, &nPeak, &Mono);
		Send(Core, 0x80, 48, 0);
		Send(Core, 0x80, 55, 0);
		Run(Core, 0.4f, Extra, &nPeak, nullptr);
		const bool bOK = nPeak > 0.01f && nPeak < 4.0f;
		nFailures += !bOK;
		printf("  %-13s CC %3u  rms %.3f  peak %.3f %s\n", Algorithms[a], AlgorithmCC[a], Rms(Mono), nPeak, bOK ? "OK" : "FAIL");
	}

	// Carrier shape change on sounding voices (saw -> triangle) and the internal
	// triangle with full FM into the wavefolder: the triangle integrator must not
	// run away (debug build of modulator.cc prints CAR / FOLD otherwise)
	{
		Send(Core, 0xC0, CPhysicalCore::FirstWarpsModel + 0, 0); // Xfade Pad, saw
		Send(Core, 0x90, 48, 100);
		Send(Core, 0x90, 55, 100);
		Run(Core, 0.3f, Extra, nullptr, nullptr);
		Send(Core, 0xC0, CPhysicalCore::FirstWarpsModel + 1, 0); // Wavefolder, triangle
		Send(Core, 0xB0, 104, 127);                              // level 1 = FM depth
		float nPeak = 0;
		Run(Core, 1.0f, Extra, &nPeak, nullptr);
		Send(Core, 0x80, 48, 0);
		Send(Core, 0x80, 55, 0);
		Run(Core, 0.4f, Extra, &nPeak, nullptr);
		const bool bOK = nPeak > 0.01f && nPeak < 4.0f;
		nFailures += !bOK;
		printf("Warps shape change + triangle FM fold: peak %.3f %s\n", nPeak, bOK ? "OK" : "FAIL");
	}

	// Render time with all voices playing (vocoder and phase modes are the heaviest)
	printf("Full polyphony, ms per 1 s of audio:\n");
	for (unsigned nModel : {CPhysicalCore::FirstWarpsModel + 0, CPhysicalCore::FirstWarpsModel + 2, CPhysicalCore::FirstWarpsModel + 7,
	                        CPhysicalCore::FirstTidesModel + 0, CPhysicalCore::FirstTidesModel + 3, CPhysicalCore::FirstTidesModel + 4})
	{
		const unsigned nNotes = nModel >= CPhysicalCore::FirstTidesModel ? nTides : nWarps;
		float nPeak = 0;
		const double nLoad = FullLoad(Core, nModel, nNotes, Extra, &nPeak);
		printf("  %2u %-12s %u voices: %5.1f ms (peak %.2f)\n", nModel + 1, CPhysicalCore::GetModelName(nModel), nNotes, nLoad, nPeak);
	}
	Out.insert(Out.end(), Extra.begin(), Extra.end());

	WriteWav(pOut, Out);
	printf("%s: %.1f s, %d failures\n", pOut, Out.size() / 2.0 / Rate, nFailures);
	return nFailures ? 1 : 0;
}
