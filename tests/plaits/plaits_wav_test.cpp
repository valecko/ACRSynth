//
// plaits_wav_test.cpp
//
// ACRSynth host test for the Plaits engine core (src/synth/plaits/plaitscore.cpp
// + unchanged Plaits / stmlib, built with -DTEST like the kernel): plays a chord
// on every one of the 24 Plaits models and writes plaits_test.wav (48 kHz).
//
// Checks:
//   1. every model is audible, does not clip (sum of 3 voices) and goes silent
//      after release; voices become free again
//   2. tuning: A4 (note 69) on the virtual analog model is 440 Hz (+-1 %)
//   3. drum models respond to velocity (accent)
//   4. voice stealing keeps the number of busy voices <= polyphony
//   5. CPU time per model for 4 voices (host, reference)
//
// Build: tests/plaits/build_plaits_test.sh
//

#include <chrono>
#include <cmath>
#include <cstdio>
#include <vector>

#include "synth/plaits/plaitscore.h"

static constexpr unsigned SampleRate = CPlaitsCore::SampleRate;
static std::vector<int16_t> Wav;
static int Failures = 0;

struct TStats
{
	float Peak = 0;
	double SumSq = 0;
	size_t Frames = 0, ZeroCrossings = 0;
	double CPU = 0;
};

static TStats Render(CPlaitsCore& Synth, float nSeconds, bool bKeep = true)
{
	TStats S;
	const size_t nFrames = static_cast<size_t>(nSeconds * SampleRate);
	std::vector<float> Buffer(nFrames * 2);

	const auto t0 = std::chrono::steady_clock::now();
	Synth.Render(Buffer.data(), nFrames);
	S.CPU = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count() / nSeconds;

	float nPrev = 0;
	for (size_t i = 0; i < nFrames; ++i)
	{
		const float s = Buffer[i * 2];
		S.Peak = std::fmax(S.Peak, std::fabs(s));
		S.SumSq += s * s;
		if ((s >= 0) != (nPrev >= 0))
			++S.ZeroCrossings;
		nPrev = s;
		if (bKeep)
		{
			const float c = s > 1 ? 1 : (s < -1 ? -1 : s);
			Wav.push_back(static_cast<int16_t>(c * 32767));
			Wav.push_back(static_cast<int16_t>(c * 32767));
		}
	}
	S.Frames = nFrames;
	return S;
}

static uint32_t Msg(uint8_t s, uint8_t d1, uint8_t d2 = 0) { return s | (d1 << 8) | (d2 << 16); }

static void Check(bool bOk, const char* pWhat)
{
	if (!bOk)
	{
		printf("   %s: FAIL\n", pWhat);
		++Failures;
	}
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
	const char* pOut = argc > 1 ? argv[1] : "plaits_test.wav";
	constexpr unsigned Voices = 4;

	CPlaitsCore Synth;
	if (!Synth.Initialize(Voices))
	{
		printf("Initialize failed\nCHYBA\n");
		return 1;
	}

	printf("1./5. models: peak (3-note chord), tail, CPU for 4 voices\n");
	double nMaxCPU = 0;
	for (unsigned nEngine = 0; nEngine < CPlaitsCore::Engines; ++nEngine)
	{
		Synth.ShortMessage(Msg(0xC0, nEngine));
		for (uint8_t n : {48, 55, 60})
			Synth.ShortMessage(Msg(0x90, n, 100));
		TStats On = Render(Synth, 0.8f);
		for (uint8_t n : {48, 55, 60})
			Synth.ShortMessage(Msg(0x80, n));
		Render(Synth, 6.0f, false); // release tails (strings, modal, six-op pads) are not stored
		TStats Tail = Render(Synth, 0.2f, false);

		// CPU with all 4 voices busy (sustained notes)
		for (uint8_t n : {48, 52, 55, 60})
			Synth.ShortMessage(Msg(0x90, n, 100));
		TStats Load = Render(Synth, 0.5f, false);
		Synth.ShortMessage(Msg(0xB0, 123, 0));
		Render(Synth, 3.0f, false);
		nMaxCPU = std::fmax(nMaxCPU, Load.CPU);

		printf("   %2u %-13s peak %.3f  tail %.5f  free %u  CPU %.3f\n", nEngine, CPlaitsCore::GetEngineName(nEngine), On.Peak,
		       Tail.Peak, Voices - Synth.GetActiveVoices(), Load.CPU);
		Check(On.Peak > 0.01f, "  audible");
		Check(On.Peak < 1.0f, "  no clipping");
		// Some factory six-op patches have releases longer than 6 s: require a 40 dB decay
		Check(Tail.Peak < 0.001f || Tail.Peak < 0.01f * On.Peak, "  decays after release");
	}
	Render(Synth, 3.0f, false);
	Check(Synth.GetActiveVoices() == 0, "all voices free at the end");

	printf("2. tuning (additive model, fundamental only, A4)\n");
	Synth.ShortMessage(Msg(0xC0, 12));
	Synth.ShortMessage(Msg(0xB0, 70, 0));   // harmonics: narrowest spectrum
	Synth.ShortMessage(Msg(0xB0, 74, 0));   // timbre: centred on the fundamental
	Synth.ShortMessage(Msg(0xB0, 1, 0));
	Synth.ShortMessage(Msg(0x90, 69, 100));
	Render(Synth, 0.2f);
	TStats A4 = Render(Synth, 1.0f);
	Synth.ShortMessage(Msg(0x80, 69));
	Render(Synth, 1.0f);
	const double nFrequency = A4.ZeroCrossings / 2.0 / 1.0;
	printf("   %.1f Hz (zero crossings)\n", nFrequency);
	Check(std::fabs(nFrequency - 440.0) < 4.4, "A4 = 440 Hz +-1 %");

	printf("3. drum accent (bass drum, velocity 40 / 127)\n");
	Synth.ShortMessage(Msg(0xC0, 21));
	Synth.ShortMessage(Msg(0x90, 36, 40));
	TStats Soft = Render(Synth, 0.3f);
	Synth.ShortMessage(Msg(0x80, 36));
	Render(Synth, 1.0f);
	Synth.ShortMessage(Msg(0x90, 36, 127));
	TStats Hard = Render(Synth, 0.3f);
	Synth.ShortMessage(Msg(0x80, 36));
	Render(Synth, 1.0f);
	printf("   peak %.3f -> %.3f\n", Soft.Peak, Hard.Peak);
	Check(Hard.Peak > Soft.Peak * 1.2f, "louder with higher velocity");

	printf("4. stealing\n");
	Synth.ShortMessage(Msg(0xC0, 8));
	for (uint8_t n = 40; n < 52; ++n)
		Synth.ShortMessage(Msg(0x90, n, 90));
	Render(Synth, 0.3f);
	printf("   12 notes -> %u busy voices\n", Synth.GetActiveVoices());
	Check(Synth.GetActiveVoices() <= Voices, "at most 4 voices");
	Synth.AllNotesOff();
	Render(Synth, 1.0f);

	printf("5. max CPU %.3f s per s of audio (4 voices, host)\n", nMaxCPU);

	if (!WriteWav(pOut))
		return 2;
	printf("Wrote %s (%.1f s)\n%s (%d failures)\n", pOut, Wav.size() / 2.0 / SampleRate, Failures ? "CHYBA" : "OK", Failures);
	return Failures ? 1 : 0;
}
