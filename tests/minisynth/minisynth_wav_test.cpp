//
// minisynth_wav_test.cpp
//
// ACRSynth host test for the MiniSynth engine core (src/synth/minisynth/
// minisynthcore.cpp + unchanged MiniSynth Pi modules): loads the example patches
// from external/minisynth/config, plays them and writes minisynth_test.wav.
//
// Checks:
//   1. example patches load (patch0, 2-6) and have names
//   2. every example patch produces sound for a chord, without clipping
//   3. after release (and reverb tail) the output becomes silent, voices go idle
//   4. CC 74 (cutoff) changes the brightness (high-frequency share)
//   5. sustain pedal holds notes; voice stealing keeps the voice count <= voices
//   6. render time per second of audio with all voices busy (host, reference)
//
// Build: tests/minisynth/build_minisynth_test.sh
//

#include <chrono>
#include <cmath>
#include <cstdio>
#include <vector>

#include "synth/minisynth/minisynthcore.h"

static constexpr unsigned SampleRate = CMiniSynthCore::SampleRate;
static std::vector<int16_t> Wav;
static int Failures = 0;
static double CPUSeconds = 0, AudioSeconds = 0;

struct TStats
{
	float Peak = 0;
	double SumSq = 0, DiffSq = 0;
	size_t Frames = 0;
};

static TStats Render(CMiniSynthCore& Synth, float nSeconds)
{
	TStats S;
	const size_t nFrames = static_cast<size_t>(nSeconds * SampleRate);
	std::vector<float> Buffer(nFrames * 2);

	const auto t0 = std::chrono::steady_clock::now();
	Synth.Render(Buffer.data(), nFrames);
	CPUSeconds += std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
	AudioSeconds += nSeconds;

	float nPrev = 0;
	for (size_t i = 0; i < nFrames; ++i)
	{
		const float l = Buffer[i * 2], r = Buffer[i * 2 + 1];
		S.Peak = std::fmax(S.Peak, std::fmax(std::fabs(l), std::fabs(r)));
		S.SumSq += l * l;
		S.DiffSq += (l - nPrev) * (l - nPrev); // first difference: high-frequency energy
		nPrev = l;
		for (float s : {l, r})
		{
			const float c = s > 1 ? 1 : (s < -1 ? -1 : s);
			Wav.push_back(static_cast<int16_t>(c * 32767));
		}
	}
	S.Frames = nFrames;
	return S;
}

static void Check(bool bOk, const char* pWhat)
{
	printf("   %s: %s\n", pWhat, bOk ? "ok" : "FAIL");
	if (!bOk)
		++Failures;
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
	const char* pPatchDir = argc > 1 ? argv[1] : "config";
	const char* pOut = argc > 2 ? argv[2] : "minisynth_test.wav";
	constexpr unsigned Voices = 16;

	CMiniSynthCore Synth;
	unsigned nFound = 0;
	printf("1. patches\n");
	Check(Synth.Initialize(Voices, pPatchDir, &nFound), "initialize");
	printf("   %u patch files found\n", nFound);
	Check(nFound == 6, "6 example patches");

	printf("2./3. example patches\n");
	for (uint8_t nPatch : {0, 2, 3, 4, 5, 6})
	{
		Synth.ProgramChange(nPatch);
		for (uint8_t n : {48, 55, 60, 64})
			Synth.NoteOn(n, 100);
		TStats On = Render(Synth, 1.5f);
		for (uint8_t n : {48, 55, 60, 64})
			Synth.NoteOff(n);
		Render(Synth, 4.0f); // release + reverb tail
		TStats Tail = Render(Synth, 0.5f);
		printf("   patch %u '%s': peak %.3f, rms %.4f, tail %.5f, voices after %u\n", nPatch, Synth.GetPatchName(), On.Peak,
		       std::sqrt(On.SumSq / On.Frames), Tail.Peak, Synth.GetActiveVoices());
		Check(On.Peak > 0.02f && On.Peak < 1.0f, "  audible, no clipping");
		Check(Tail.Peak < 0.001f && Synth.GetActiveVoices() == 0, "  silent and idle after release");
	}

	printf("4. cutoff (CC 74)\n");
	Synth.ProgramChange(2);
	Synth.ControlChange(74, 20);
	Synth.NoteOn(48, 100);
	TStats Dark = Render(Synth, 0.5f);
	Synth.ControlChange(74, 120);
	TStats Bright = Render(Synth, 0.5f);
	const double nDark = Dark.DiffSq / Dark.SumSq, nBright = Bright.DiffSq / Bright.SumSq;
	printf("   high-frequency share %.5f (cutoff 20) -> %.5f (cutoff 120)\n", nDark, nBright);
	Check(nBright > nDark * 1.5, "brighter with higher cutoff");
	Synth.AllNotesOff();
	Render(Synth, 3.0f);

	printf("5. sustain and stealing\n");
	Synth.ProgramChange(0);
	Synth.ControlChange(64, 127);
	Synth.NoteOn(60, 100);
	Synth.NoteOff(60);
	Render(Synth, 0.3f);
	Check(Synth.GetActiveVoices() == 1, "note held by sustain pedal");
	Synth.ControlChange(64, 0);
	for (uint8_t n = 36; n < 66; ++n)
		Synth.NoteOn(n, 90);
	const auto t0 = CPUSeconds;
	const auto a0 = AudioSeconds;
	TStats Many = Render(Synth, 1.0f);
	const double nLoad = (CPUSeconds - t0) / (AudioSeconds - a0);
	printf("   30 notes: voices %u, peak %.3f\n", Synth.GetActiveVoices(), Many.Peak);
	Check(Synth.GetActiveVoices() <= Voices, "at most 16 voices");
	Synth.AllNotesOff();
	Render(Synth, 3.0f);

	printf("6. speed: %.3f s CPU per s of audio with %u voices busy (host)\n", nLoad, Voices);

	if (!WriteWav(pOut))
		return 2;
	printf("Wrote %s (%.1f s)\n%s (%d failures)\n", pOut, Wav.size() / 2.0 / SampleRate, Failures ? "CHYBA" : "OK", Failures);
	return Failures ? 1 : 0;
}
