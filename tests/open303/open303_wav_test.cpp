//
// open303_wav_test.cpp
//
// ACRSynth host test for the Open303 engine core (src/synth/open303/open303core.cpp
// + unchanged Open303 DSP code): plays a 303 bass line with every built-in preset,
// accents and slides, and writes open303_test.wav (48 kHz).
//
// Checks:
//   1. every preset is audible without clipping; silence after release
//   2. accent (velocity >= 100) is louder than a normal note
//   3. slide: legato note an octave up reaches ~2x the frequency without a new attack
//   4. pitch bend +2 semitones (zero-crossing ratio ~1.122)
//   5. CC 74 cutoff changes brightness
//   6. render time per second of audio (host, reference)
//
// Build: tests/open303/build_open303_test.sh
//

#include <chrono>
#include <cmath>
#include <cstdio>
#include <vector>

#include "synth/open303/open303core.h"

static constexpr unsigned SampleRate = 48000;
static std::vector<int16_t> Wav;
static int Failures = 0;
static double CPUSeconds = 0, AudioSeconds = 0;

struct TStats
{
	float Peak = 0;
	double SumSq = 0, DiffSq = 0;
	size_t Frames = 0, ZeroCrossings = 0;
};

static TStats Render(COpen303Core& Synth, float nSeconds)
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
		const float s = Buffer[i * 2];
		S.Peak = std::fmax(S.Peak, std::fabs(s));
		S.SumSq += s * s;
		S.DiffSq += (s - nPrev) * (s - nPrev);
		if ((s >= 0) != (nPrev >= 0))
			++S.ZeroCrossings;
		nPrev = s;
		const float c = s > 1 ? 1 : (s < -1 ? -1 : s);
		Wav.push_back(static_cast<int16_t>(c * 32767));
		Wav.push_back(static_cast<int16_t>(c * 32767));
	}
	S.Frames = nFrames;
	return S;
}

static uint32_t Msg(uint8_t s, uint8_t d1, uint8_t d2 = 0) { return s | (d1 << 8) | (d2 << 16); }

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
	const char* pOut = argc > 1 ? argv[1] : "open303_test.wav";
	COpen303Core Synth(SampleRate);

	// 16th notes at 125 BPM = 120 ms per step
	const uint8_t Line[] = {36, 36, 48, 36, 39, 36, 43, 41};
	const uint8_t Accent[] = {1, 0, 0, 1, 0, 0, 1, 0};

	printf("1. presets\n");
	for (unsigned nPreset = 0; nPreset < COpen303Core::PresetCount; ++nPreset)
	{
		Synth.ShortMessage(Msg(0xC0, nPreset));
		float nPeak = 0;
		for (int nBar = 0; nBar < 2; ++nBar)
		{
			for (unsigned i = 0; i < sizeof(Line); ++i)
			{
				Synth.ShortMessage(Msg(0x90, Line[i], Accent[i] ? 127 : 80));
				nPeak = std::fmax(nPeak, Render(Synth, 0.06f).Peak);
				Synth.ShortMessage(Msg(0x80, Line[i]));
				nPeak = std::fmax(nPeak, Render(Synth, 0.06f).Peak);
			}
		}
		TStats Tail = (Render(Synth, 1.0f), Render(Synth, 0.3f));
		printf("   %u '%s': peak %.3f, tail %.5f\n", nPreset, Synth.GetPresetName(), nPeak, Tail.Peak);
		Check(nPeak > 0.05f && nPeak < 1.0f, "  audible, no clipping");
		Check(Tail.Peak < 0.001f && !Synth.IsPlaying(), "  silent after release");
	}

	printf("2. accent\n");
	Synth.ShortMessage(Msg(0xC0, 0));
	Synth.ShortMessage(Msg(0x90, 40, 80));
	TStats Normal = Render(Synth, 0.15f);
	Synth.ShortMessage(Msg(0x80, 40));
	Render(Synth, 0.5f);
	Synth.ShortMessage(Msg(0x90, 40, 127));
	TStats Accented = Render(Synth, 0.15f);
	Synth.ShortMessage(Msg(0x80, 40));
	Render(Synth, 0.5f);
	printf("   rms normal %.4f, accent %.4f\n", std::sqrt(Normal.SumSq / Normal.Frames), std::sqrt(Accented.SumSq / Accented.Frames));
	Check(Accented.SumSq > Normal.SumSq * 1.2, "accent louder");

	printf("3. slide\n");
	Synth.ShortMessage(Msg(0xC0, 3)); // soft saw: clean zero crossings
	Synth.ShortMessage(Msg(0x90, 45, 80));
	Render(Synth, 0.1f);
	TStats Low = Render(Synth, 0.2f);
	Synth.ShortMessage(Msg(0x90, 57, 80)); // legato: slide up an octave
	Render(Synth, 0.3f);
	TStats High = Render(Synth, 0.2f);
	Synth.ShortMessage(Msg(0x80, 45));
	Synth.ShortMessage(Msg(0x80, 57));
	Render(Synth, 0.8f);
	const double nSlide = static_cast<double>(High.ZeroCrossings) / Low.ZeroCrossings;
	printf("   zero crossings %zu -> %zu (ratio %.3f, expected ~2)\n", Low.ZeroCrossings, High.ZeroCrossings, nSlide);
	Check(nSlide > 1.85 && nSlide < 2.15, "slide reaches the octave");

	printf("4. pitch bend\n");
	Synth.ShortMessage(Msg(0x90, 45, 80));
	Render(Synth, 0.1f);
	TStats NoBend = Render(Synth, 0.2f);
	Synth.ShortMessage(Msg(0xE0, 0x7F, 0x7F));
	Render(Synth, 0.1f);
	TStats Bend = Render(Synth, 0.2f);
	Synth.ShortMessage(Msg(0xE0, 0x00, 0x40));
	Synth.ShortMessage(Msg(0x80, 45));
	Render(Synth, 0.8f);
	const double nBend = static_cast<double>(Bend.ZeroCrossings) / NoBend.ZeroCrossings;
	printf("   ratio %.3f (expected ~1.122)\n", nBend);
	Check(nBend > 1.08 && nBend < 1.17, "bend +2 semitones");

	printf("5. cutoff (CC 74)\n");
	Synth.ShortMessage(Msg(0xC0, 0));
	Synth.ShortMessage(Msg(0xB0, 1, 0)); // no envelope modulation
	Synth.ShortMessage(Msg(0xB0, 74, 0));
	Synth.ShortMessage(Msg(0x90, 36, 80));
	TStats Dark = Render(Synth, 0.15f);
	Synth.ShortMessage(Msg(0xB0, 74, 127));
	TStats Bright = Render(Synth, 0.15f);
	Synth.ShortMessage(Msg(0x80, 36));
	Render(Synth, 0.8f);
	printf("   high-frequency share %.5f -> %.5f\n", Dark.DiffSq / Dark.SumSq, Bright.DiffSq / Bright.SumSq);
	Check(Bright.DiffSq / Bright.SumSq > 1.5 * Dark.DiffSq / Dark.SumSq, "brighter with higher cutoff");

	printf("6. speed: %.4f s CPU per s of audio (host)\n", CPUSeconds / AudioSeconds);

	if (!WriteWav(pOut))
		return 2;
	printf("Wrote %s (%.1f s)\n%s (%d failures)\n", pOut, Wav.size() / 2.0 / SampleRate, Failures ? "CHYBA" : "OK", Failures);
	return Failures ? 1 : 0;
}
