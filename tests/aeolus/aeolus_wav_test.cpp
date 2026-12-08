//
// aeolus_wav_test.cpp
//
// Host test for CAeolusCore (Aeolus pipe organ): init time and memory of the
// generated pipe waves, per registration a chord with a pedal note (peak, NaN),
// tuning of a held 8' A4 (Goertzel scan), render time per 1 s of audio with a
// full chord on the full organ, pipes free after release, sustain pedal, stop
// CC, pedal coupler, swell and tremulant; writes one WAV.
//
// Usage: aeolus_wav_test out.wav [temperament]
//        aeolus_wav_test levels          (peaks of all registrations, no checks)
//        aeolus_wav_test dump out.raw    (all registrations as raw floats, for diff)
//        aeolus_wav_test diff a.raw b.raw (largest difference of two dumps)
//

#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <new>
#include <string>
#include <vector>

#include "synth/aeolus/aeoluscore.h"

// Bytes allocated with new while counting (pipe waves at init). GCC 11 warns about
// free() in the replaced operator delete when it inlines std::allocator.
#pragma GCC diagnostic ignored "-Wmismatched-new-delete"
static size_t nAllocated = 0;
static bool bCounting = false;

void* operator new(size_t nSize)
{
	if (bCounting)
		nAllocated += nSize;
	void* p = malloc(nSize ? nSize : 1);
	if (!p)
		throw std::bad_alloc();
	return p;
}
void* operator new[](size_t nSize) { return operator new(nSize); }
void operator delete(void* p) noexcept { free(p); }
void operator delete[](void* p) noexcept { free(p); }
void operator delete(void* p, size_t) noexcept { free(p); }
void operator delete[](void* p, size_t) noexcept { free(p); }

namespace
{
	constexpr unsigned Rate = 48000;
	using TKeyboard = CAeolusCore::TKeyboard;

	void WriteWav(const char* pPath, const std::vector<float>& Samples)
	{
		FILE* f = fopen(pPath, "wb");
		if (!f)
			return;
		const uint32_t nData = static_cast<uint32_t>(Samples.size() * 2), nRiff = 36 + nData;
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

	double TuningCents(const std::vector<float>& Mono, double nExpected)
	{
		double nBest = 0, nBestCents = 0;
		for (int c = -500; c <= 500; ++c)
		{
			const double e = Goertzel(Mono, nExpected * pow(2.0, c / 12000.0));
			if (e > nBest)
			{
				nBest = e;
				nBestCents = c / 10.0;
			}
		}
		return nBestCents;
	}

	double nRenderSeconds = 0;
	size_t nRenderedFrames = 0;

	float Run(CAeolusCore& Core, float nSeconds, std::vector<float>& Out, std::vector<float>* pMono = nullptr)
	{
		float nPeak = 0;
		std::vector<float> Buffer(256 * 2);
		for (size_t n = 0; n < static_cast<size_t>(nSeconds * Rate); n += 256)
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
					printf("NaN/Inf!\n");
					exit(1);
				}
				Out.push_back(l);
				Out.push_back(r);
				nPeak = std::max(nPeak, std::max(fabsf(l), fabsf(r)));
				if (pMono)
					pMono->push_back(0.5f * (l + r));
			}
		}
		return nPeak;
	}

	double LoadMs() { return 1000.0 * nRenderSeconds * Rate / nRenderedFrames; }
	void ResetLoad() { nRenderSeconds = 0; nRenderedFrames = 0; }

	void Send(CAeolusCore& Core, uint8_t a, uint8_t b, uint8_t c, TKeyboard Keyboard = TKeyboard::Manual)
	{
		Core.ShortMessage(a | (b << 8) | (c << 16), Keyboard);
	}

	void OnlyStop(CAeolusCore& Core, unsigned nStop)
	{
		for (unsigned s = 0; s < CAeolusCore::Stops; ++s)
			Send(Core, 0xB0, CAeolusCore::FirstStopCC + s, s == nStop ? 127 : 0);
	}

	// Chord C4 E4 G4 C5 on the manual and C2 on the pedal
	const uint8_t Chord[] = {60, 64, 67, 72};

	float PlayChord(CAeolusCore& Core, std::vector<float>& Out, float nHold)
	{
		for (uint8_t n : Chord)
			Send(Core, 0x90, n, 100);
		Send(Core, 0x90, 36, 100, TKeyboard::Pedal);
		const float nPeak = Run(Core, nHold, Out);
		for (uint8_t n : Chord)
			Send(Core, 0x80, n, 0);
		Send(Core, 0x80, 36, 0, TKeyboard::Pedal);
		return std::max(nPeak, Run(Core, 0.5f, Out));
	}
}

int main(int argc, char** argv)
{
	if (argc > 3 && std::string(argv[1]) == "diff")
	{
		FILE* a = fopen(argv[2], "rb");
		FILE* b = fopen(argv[3], "rb");
		if (!a || !b)
			return 1;
		float x, y, nPeak = 0, nDiff = 0;
		size_t n = 0;
		while (fread(&x, 4, 1, a) == 1 && fread(&y, 4, 1, b) == 1)
		{
			nPeak = std::max(nPeak, fabsf(x));
			nDiff = std::max(nDiff, fabsf(x - y));
			++n;
		}
		printf("diff: %zu samples, peak %.3f, largest difference %.2e (%.1f dB below peak)\n", n, nPeak, nDiff,
		       20 * log10(nPeak / std::max(nDiff, 1e-30f)));
		return 0;
	}

	const bool bDump = argc > 2 && std::string(argv[1]) == "dump";
	const bool bLevels = argc > 1 && std::string(argv[1]) == "levels";
	const char* pOut = argc > 1 && !bLevels ? argv[1] : "aeolus_test.wav";
	const unsigned nTemperament = argc > 2 && !bDump ? atoi(argv[2]) : CAeolusCore::DefaultTemperament;

	CAeolusCore Core(Rate);
	bCounting = true;
	const auto Start = std::chrono::steady_clock::now();
	const bool bInit = Core.Initialize(nTemperament);
	const double nInit = std::chrono::duration<double>(std::chrono::steady_clock::now() - Start).count();
	bCounting = false;
	printf("init %s: %.2f s, %.1f MB allocated, temperament %s\n", bInit ? "OK" : "FAILED", nInit,
	       nAllocated / 1048576.0, CAeolusCore::GetTemperamentName(nTemperament));
	if (!bInit)
		return 1;

	std::vector<float> Out;
	int nFailures = 0;

	if (bDump)
	{
		std::vector<float> Dump;
		for (unsigned r = 0; r < CAeolusCore::Registrations; ++r)
		{
			Send(Core, 0xC0, r, 0);
			PlayChord(Core, Dump, 1.0f);
		}
		FILE* f = fopen(argv[2], "wb");
		if (!f)
			return 1;
		fwrite(Dump.data(), sizeof(float), Dump.size(), f);
		fclose(f);
		return 0;
	}

	if (bLevels)
	{
		for (unsigned r = 0; r < CAeolusCore::Registrations; ++r)
		{
			Send(Core, 0xC0, r, 0);
			std::vector<float> Scratch;
			printf("%2u %-18s peak %.3f\n", r + 1, CAeolusCore::GetRegistrationName(r), PlayChord(Core, Scratch, 1.5f));
			Run(Core, 2.0f, Scratch);
		}
		return 0;
	}

	// Registrations: chord with pedal, peak, pipes free after release
	for (unsigned r = 0; r < CAeolusCore::Registrations; ++r)
	{
		Send(Core, 0xC0, r, 0);
		ResetLoad();
		const float nPeak = PlayChord(Core, Out, 1.5f);
		const unsigned nPipes = Core.GetActivePipes();
		Run(Core, 1.0f, Out);
		const bool bFree = nPipes == 0 && !Core.IsSounding();
		Run(Core, 1.0f, Out); // reverb tail
		const bool bOK = nPeak >= 0.3f && nPeak <= 0.8f && bFree;
		nFailures += !bOK;
		printf("%2u %-18s %2u stops  peak %.3f  render %5.1f ms per 1 s  pipes after release %u%s  %s\n", r + 1,
		       CAeolusCore::GetRegistrationName(r), Core.GetActiveStops(), nPeak, LoadMs(), nPipes,
		       Core.IsSounding() ? " (sounding)" : "", bOK ? "OK" : "FAIL");
	}

	// Tuning: Principal 8 alone, held A4, without reverb
	Send(Core, 0xB0, 91, 0);
	OnlyStop(Core, 0);
	{
		std::vector<float> Mono;
		Send(Core, 0x90, 69, 100);
		Run(Core, 0.5f, Out);
		Run(Core, 1.5f, Out, &Mono);
		Send(Core, 0x80, 69, 0);
		Run(Core, 1.0f, Out);
		const double nCents = TuningCents(Mono, 440.0);
		const bool bOK = fabs(nCents) <= 10.0;
		nFailures += !bOK;
		printf("tuning Principal 8 A4: %+.1f cents  %s\n", nCents, bOK ? "OK" : "FAIL");
	}
	// Tuning of every 8' manual stop on A4 and C4 (diagnostic: 4' and mutations sound higher)
	const unsigned EightFoot[] = {0, 1, 2, 3, 11, 12, 13};
	for (unsigned s : EightFoot)
	{
		OnlyStop(Core, s);
		std::vector<float> Mono;
		Send(Core, 0x90, 69, 100);
		Run(Core, 0.5f, Out);
		Run(Core, 1.0f, Out, &Mono);
		Send(Core, 0x80, 69, 0);
		Run(Core, 0.5f, Out);
		const double nCents = TuningCents(Mono, 440.0);
		const bool bOK = fabs(nCents) <= 10.0;
		nFailures += !bOK;
		printf("  %-14s A4 %+5.1f cents  %s\n", CAeolusCore::GetStopName(s), nCents, bOK ? "OK" : "FAIL");
	}
	Send(Core, 0xB0, 91, 41);

	// Full organ, full chord (10 keys + 2 pedal keys + coupler): render time
	Send(Core, 0xC0, CAeolusCore::Registrations - 1, 0);
	Send(Core, 0xB0, 90, 127);
	{
		const uint8_t Big[] = {48, 52, 55, 60, 64, 67, 72, 76, 79, 84};
		for (uint8_t n : Big)
			Send(Core, 0x90, n, 100);
		Send(Core, 0x90, 36, 100, TKeyboard::Pedal);
		Send(Core, 0x90, 43, 100, TKeyboard::Pedal);
		const unsigned nPipes = Core.GetActivePipes();
		ResetLoad();
		const float nPeak = Run(Core, 2.0f, Out);
		printf("full organ, 10 keys + 2 pedal keys + coupler: %u pipes, peak %.3f, render %.1f ms per 1 s\n", nPipes,
		       nPeak, LoadMs());
		Send(Core, 0xB0, 123, 0);
		Run(Core, 1.0f, Out);
		const bool bFree = Core.GetActivePipes() == 0 && !Core.IsSounding();
		nFailures += !bFree;
		printf("all notes off: pipes %u, sounding %d  %s\n", Core.GetActivePipes(), Core.IsSounding(), bFree ? "OK" : "FAIL");
		Run(Core, 2.0f, Out);
	}
	Send(Core, 0xB0, 90, 0);

	// Sustain pedal: released key keeps sounding until the pedal is up
	Send(Core, 0xC0, 0, 0);
	{
		Send(Core, 0xB0, 64, 127);
		Send(Core, 0x90, 60, 100);
		Run(Core, 0.3f, Out);
		Send(Core, 0x80, 60, 0);
		Run(Core, 0.5f, Out);
		const bool bHeld = Core.IsSounding() && Core.GetActivePipes() > 0;
		Send(Core, 0xB0, 64, 0);
		Run(Core, 0.5f, Out);
		const bool bReleased = !Core.IsSounding();
		const bool bOK = bHeld && bReleased;
		nFailures += !bOK;
		printf("sustain: held %d, released after pedal up %d  %s\n", bHeld, bReleased, bOK ? "OK" : "FAIL");
		Run(Core, 1.0f, Out);
	}

	// Stop CC and coupler: pedal key alone sounds manual stops only with the coupler
	{
		OnlyStop(Core, 0); // manual Principal 8 only, pedal stops off
		Send(Core, 0x90, 48, 100, TKeyboard::Pedal);
		Run(Core, 0.3f, Out);
		const bool bSilent = !Core.IsSounding();
		Send(Core, 0xB0, 90, 127);
		Run(Core, 0.3f, Out);
		const bool bCoupled = Core.IsSounding();
		Send(Core, 0xB0, 90, 0);
		Send(Core, 0x80, 48, 0, TKeyboard::Pedal);
		Run(Core, 1.0f, Out);
		const bool bOK = bSilent && bCoupled && Core.GetActiveStops() == 1;
		nFailures += !bOK;
		printf("stop CC / coupler: pedal key silent %d, with coupler %d  %s\n", bSilent, bCoupled, bOK ? "OK" : "FAIL");
	}

	// Swell: CC 11 = 0 lowers the level (Aeolus: gain 0.2)
	Send(Core, 0xC0, 4, 0);
	{
		Send(Core, 0x90, 60, 100);
		Run(Core, 0.5f, Out);
		const float nOpen = Run(Core, 0.5f, Out);
		Send(Core, 0xB0, 11, 0);
		Run(Core, 1.0f, Out);
		const float nClosed = Run(Core, 0.5f, Out);
		Send(Core, 0xB0, 11, 127);
		// Tremulant
		Send(Core, 0xB0, 1, 127);
		const float nTrem = Run(Core, 1.5f, Out);
		Send(Core, 0xB0, 1, 0);
		Send(Core, 0x80, 60, 0);
		Run(Core, 2.0f, Out);
		const bool bOK = nClosed < nOpen * 0.5f && nTrem > 0.0f;
		nFailures += !bOK;
		printf("swell: open %.3f, closed %.3f; tremulant peak %.3f  %s\n", nOpen, nClosed, nTrem, bOK ? "OK" : "FAIL");
	}

	WriteWav(pOut, Out);
	printf("%s: %.1f s, %d failures\n", pOut, Out.size() / 2.0 / Rate, nFailures);
	return nFailures ? 1 : 0;
}
