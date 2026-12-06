//
// amy_wav_test.cpp
//
// ACRSynth host test for the AMY engine core (src/synth/amy/amycore.cpp +
// amyglue.c + unchanged AMY, built with the kernel's defines): plays Juno-6
// patches on channel 1, DX7 patches on channel 2 and drums on channel 10 and
// writes amy_test.wav (48 kHz, resampled from AMY's 44.1 kHz).
//
// Checks:
//   1. Juno-6 patches 0, 10, 50 and DX7 patches 0, 10 are audible without clipping
//   2. silence after release
//   3. GM drums on channel 10
//   4. tuning after resampling: A4 on Juno patch 0 has its fundamental at 440 Hz
//      (autocorrelation over the 300-600 Hz range)
//   5. render time per second of audio with 6 Juno voices busy (host)
//
// Build: tests/amy/build_amy_test.sh
//

#include <chrono>
#include <cmath>
#include <cstdio>
#include <vector>

#include "synth/amy/amycore.h"

static constexpr unsigned SampleRate = 48000;
static std::vector<int16_t> Wav;
static int Failures = 0;

struct TStats
{
	float Peak = 0;
	std::vector<float> Mono;
	double CPU = 0;
};

static TStats Render(CAmyCore& Synth, float nSeconds)
{
	TStats S;
	const size_t nFrames = static_cast<size_t>(nSeconds * SampleRate);
	std::vector<float> Buffer(nFrames * 2);

	const auto t0 = std::chrono::steady_clock::now();
	Synth.Render(Buffer.data(), nFrames);
	S.CPU = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count() / nSeconds;

	for (size_t i = 0; i < nFrames; ++i)
	{
		const float l = Buffer[i * 2], r = Buffer[i * 2 + 1];
		S.Peak = std::fmax(S.Peak, std::fmax(std::fabs(l), std::fabs(r)));
		S.Mono.push_back(0.5f * (l + r));
		for (float s : {l, r})
		{
			const float c = s > 1 ? 1 : (s < -1 ? -1 : s);
			Wav.push_back(static_cast<int16_t>(c * 32767));
		}
	}
	return S;
}

static uint32_t Msg(uint8_t s, uint8_t d1, uint8_t d2 = 0) { return s | (d1 << 8) | (d2 << 16); }

static void Check(bool bOk, const char* pWhat)
{
	printf("   %s: %s\n", pWhat, bOk ? "ok" : "FAIL");
	if (!bOk)
		++Failures;
}

// Fundamental by autocorrelation (lag with maximum correlation in 300-600 Hz)
// Strongest spectral line in 300-600 Hz (Goertzel scan in 0.5 Hz steps, Hann window)
static double Fundamental(const std::vector<float>& x)
{
	const size_t n = x.size();
	double nBest = -1.0, nBestFrequency = 0.0;
	for (double f = 300.0; f <= 600.0; f += 0.5)
	{
		const double w = 2.0 * M_PI * f / SampleRate, c = 2.0 * std::cos(w);
		double s1 = 0.0, s2 = 0.0;
		for (size_t i = 0; i < n; ++i)
		{
			const double nWindow = 0.5 - 0.5 * std::cos(2.0 * M_PI * i / (n - 1));
			const double s0 = x[i] * nWindow + c * s1 - s2;
			s2 = s1;
			s1 = s0;
		}
		const double nPower = s1 * s1 + s2 * s2 - c * s1 * s2;
		if (nPower > nBest)
		{
			nBest = nPower;
			nBestFrequency = f;
		}
	}
	return nBestFrequency;
}

static bool WriteWav(const char* pPath)
{
	FILE* f = fopen(pPath, "wb");
	if (!f)
		return false;
	const uint32_t nData = static_cast<uint32_t>(Wav.size() * 2), nRiff = 36 + nData, nFmt = 16, nRate = SampleRate, nByteRate = SampleRate * 4;
	const uint16_t nPcm = 1, nCh = 2, nAlign = 4, nBits = 16;
	fwrite("RIFF", 1, 4, f); fwrite(&nRiff, 4, 1, f); fwrite("WAVEfmt ", 1, 8, f);
	fwrite(&nFmt, 4, 1, f); fwrite(&nPcm, 2, 1, f); fwrite(&nCh, 2, 1, f); fwrite(&nRate, 4, 1, f);
	fwrite(&nByteRate, 4, 1, f); fwrite(&nAlign, 2, 1, f); fwrite(&nBits, 2, 1, f);
	fwrite("data", 1, 4, f); fwrite(&nData, 4, 1, f);
	fwrite(Wav.data(), 2, Wav.size(), f);
	fclose(f);
	return true;
}

int main(int argc, char** argv)
{
	const char* pOut = argc > 1 ? argv[1] : "amy_test.wav";
	CAmyCore Synth(SampleRate);
	Check(Synth.Initialize(6, 6), "initialize");
	Render(Synth, 0.2f);

	printf("1./2. patches\n");
	struct TCase { uint8_t Channel, Program; const char* Name; } Cases[] = {
		{0, 0, "Juno 0"}, {0, 10, "Juno 10"}, {0, 50, "Juno 50"}, {1, 0, "DX7 0"}, {1, 10, "DX7 10"},
	};
	for (const TCase& Case : Cases)
	{
		Synth.ShortMessage(Msg(0xC0 | Case.Channel, Case.Program));
		Render(Synth, 0.05f);
		for (uint8_t n : {48, 55, 60, 64})
			Synth.ShortMessage(Msg(0x90 | Case.Channel, n, 100));
		TStats On = Render(Synth, 1.0f);
		for (uint8_t n : {48, 55, 60, 64})
			Synth.ShortMessage(Msg(0x80 | Case.Channel, n, 0));
		Render(Synth, 3.0f);
		TStats Tail = Render(Synth, 0.3f);
		printf("   %-8s peak %.3f, tail %.5f\n", Case.Name, On.Peak, Tail.Peak);
		Check(On.Peak > 0.02f && On.Peak < 1.0f, "  audible, no clipping");
		Check(Tail.Peak < 0.002f, "  silent after release");
	}

	printf("3. drums (channel 10)\n");
	float nDrums = 0;
	for (uint8_t nNote : {36, 38, 42, 46})
	{
		Synth.ShortMessage(Msg(0x99, nNote, 110));
		nDrums = std::fmax(nDrums, Render(Synth, 0.25f).Peak);
		Synth.ShortMessage(Msg(0x89, nNote, 0));
	}
	Render(Synth, 1.0f);
	printf("   peak %.3f\n", nDrums);
	Check(nDrums > 0.02f && nDrums < 1.0f, "drums audible, no clipping");

	printf("4. tuning\n");
	Synth.ShortMessage(Msg(0xC0, 0));
	Render(Synth, 0.1f); // a note right after a program change is lost while AMY loads the patch
	Synth.ShortMessage(Msg(0x90, 69, 100));
	Render(Synth, 0.3f);
	TStats A4 = Render(Synth, 0.5f);
	printf("   A4 peak %.3f\n", A4.Peak);
	Synth.ShortMessage(Msg(0x80, 69, 0));
	Render(Synth, 2.0f);
	const double nF0 = Fundamental(A4.Mono);
	printf("   A4 fundamental %.1f Hz\n", nF0);
	Check(std::fabs(nF0 - 440.0) < 4.4, "440 Hz +-1 %");

	printf("5. load\n");
	for (uint8_t n : {48, 52, 55, 60, 64, 67})
		Synth.ShortMessage(Msg(0x90, n, 100));
	TStats Load = Render(Synth, 1.0f);
	Synth.AllNotesOff();
	Render(Synth, 2.0f);
	printf("   6 Juno voices: %.3f s CPU per s of audio (host)\n", Load.CPU);

	if (!WriteWav(pOut))
		return 2;
	printf("Wrote %s (%.1f s)\n%s (%d failures)\n", pOut, Wav.size() / 2.0 / SampleRate, Failures ? "CHYBA" : "OK", Failures);
	return Failures ? 1 : 0;
}
