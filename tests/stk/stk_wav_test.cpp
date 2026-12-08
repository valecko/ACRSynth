//
// stk_wav_test.cpp
//
// Host test for CStkCore (STK instruments): per program a held A4 (tuning by a
// Goertzel scan for the harmonic instruments), a chord (polyphony) and its
// release (voices must be free afterwards); then mapped CC sweeps, pitch bend,
// sustain pedal, all sound off and voice stealing. Writes one WAV and reports
// the peak and the render time per second of audio (8-voice chord).
//
// Usage: stk_wav_test out.wav [polyphony]
//

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

#include "synth/stk/stkcore.h"

namespace
{
	constexpr unsigned Rate = 48000;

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
		for (int c = -100; c <= 100; ++c)
		{
			const double e = Goertzel(Mono, nExpected * pow(2.0, c / 1200.0));
			if (e > nBest)
			{
				nBest = e;
				nBestCents = c;
			}
		}
		return nBestCents;
	}

	double nRenderSeconds = 0;
	size_t nRenderedFrames = 0;

	float Run(CStkCore& Core, float nSeconds, std::vector<float>& Out, std::vector<float>* pMono = nullptr, bool bTime = false)
	{
		float nPeak = 0;
		std::vector<float> Buffer(256 * 2);
		for (size_t n = 0; n < static_cast<size_t>(nSeconds * Rate); n += 256)
		{
			const auto Start = std::chrono::steady_clock::now();
			Core.Render(Buffer.data(), 256);
			if (bTime)
			{
				nRenderSeconds += std::chrono::duration<double>(std::chrono::steady_clock::now() - Start).count();
				nRenderedFrames += 256;
			}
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

	void Send(CStkCore& Core, uint8_t a, uint8_t b, uint8_t c) { Core.ShortMessage(a | (b << 8) | (c << 16)); }

	uint8_t ProgramNumber(const char* pName)
	{
		for (unsigned p = 0; p < CStkCore::GetProgramCount(); ++p)
			if (std::string(CStkCore::GetProgramName(p)) == pName)
				return p;
		printf("program %s not found\n", pName);
		exit(1);
	}
}

// Diagnostic mode "tuning": per program the tuning at A2..A5 (scan +-300 cents),
// the peak of a single A4 and the voices left 1 / 3 s after the release
int Diagnose()
{
	for (unsigned p = 0; p < CStkCore::GetProgramCount(); ++p)
	{
		CStkCore Core(Rate);
		Core.SetPolyphony(8);
		Send(Core, 0xC0, p, 0);
		printf("%2u %-13s", p + 1, CStkCore::GetProgramName(p));
		for (int nNote = 45; nNote <= 81; nNote += 12)
		{
			std::vector<float> Out, Mono;
			const double nFreq = 440.0 * pow(2.0, (nNote - 69) / 12.0);
			Send(Core, 0x90, nNote, 100);
			const float nPeak = std::max(Run(Core, 0.3f, Out), Run(Core, 0.7f, Out, &Mono));
			Send(Core, 0x80, nNote, 0);
			Run(Core, 1.0f, Out);
			const unsigned n1 = Core.GetActiveVoices();
			Run(Core, 2.0f, Out);
			double nBest = 0, nCents = 0;
			for (int c = -300; c <= 300; ++c)
			{
				const double e = Goertzel(Mono, nFreq * pow(2.0, c / 1200.0));
				if (e > nBest)
					nBest = e, nCents = c;
			}
			printf("  n%d %+4.0fc pk %.2f v %u/%u", nNote, nCents, nPeak, n1, Core.GetActiveVoices());
		}
		printf("\n");
	}
	return 0;
}

int main(int argc, char** argv)
{
	if (argc > 1 && std::string(argv[1]) == "tuning")
		return Diagnose();

	const char* pOut = argc > 1 ? argv[1] : "stk_test.wav";
	const unsigned nPolyphony = argc > 2 ? atoi(argv[2]) : 8;
	CStkCore Core(Rate);
	Core.SetPolyphony(nPolyphony);

	std::vector<float> Out;
	int nFailures = 0;

	for (unsigned p = 0; p < CStkCore::GetProgramCount(); ++p)
	{
		Send(Core, 0xC0, p, 0);
		nRenderSeconds = 0;
		nRenderedFrames = 0;

		// Held A4
		std::vector<float> Mono;
		Send(Core, 0x90, 69, 100);
		float nPeak = Run(Core, 0.3f, Out);
		nPeak = std::max(nPeak, Run(Core, 0.7f, Out, &Mono));
		Send(Core, 0x80, 69, 0);
		nPeak = std::max(nPeak, Run(Core, 0.5f, Out));
		const bool bHarmonic = CStkCore::IsHarmonic(p);
		const double nCents = bHarmonic ? TuningCents(Mono, 440.0) : 0.0;

		// Chord with all voices (render time measured here)
		const uint8_t Chord[] = {48, 55, 60, 64, 67, 71, 74, 79};
		const unsigned nChord = std::min<unsigned>(nPolyphony, sizeof(Chord));
		for (unsigned i = 0; i < nChord; ++i)
			Send(Core, 0x90, Chord[i], 100);
		nPeak = std::max(nPeak, Run(Core, 1.0f, Out, nullptr, true));
		for (unsigned i = 0; i < nChord; ++i)
			Send(Core, 0x80, Chord[i], 0);
		nPeak = std::max(nPeak, Run(Core, 3.0f, Out));
		const unsigned nAfterRelease = Core.GetActiveVoices();

		const double nLoad = 1000.0 * nRenderSeconds * Rate / nRenderedFrames;
		const bool bOK = nPeak > 0.05f && nPeak < 1.0f && fabs(nCents) <= 10 && nAfterRelease == 0;
		nFailures += !bOK;
		char Cents[16];
		snprintf(Cents, sizeof(Cents), bHarmonic ? "%+4.0f" : "   -", nCents);
		printf("%2u %-13s peak %.3f  A4 %s cents  render %5.1f ms per 1 s (%u voices)  voices after release %u  %s\n", p + 1,
		       CStkCore::GetProgramName(p), nPeak, Cents, nLoad, nChord, nAfterRelease, bOK ? "OK" : "FAIL");
	}

	// Mapped controllers on every program: sweep each CC while a note sounds
	for (unsigned p = 0; p < CStkCore::GetProgramCount(); ++p)
	{
		Send(Core, 0xC0, p, 0);
		Send(Core, 0x90, 64, 100);
		const uint8_t CCs[] = {1, 2, 70, 71, 72, 73};
		for (uint8_t cc : CCs)
			for (int v = 0; v <= 127; v += 32)
			{
				Send(Core, 0xB0, cc, v);
				Run(Core, 0.02f, Out);
			}
		Send(Core, 0xD0, 100, 0);
		Run(Core, 0.05f, Out);
		Send(Core, 0x80, 64, 0);
		Send(Core, 0xB0, 121, 0);
		Send(Core, 0xB0, 120, 0);
	}
	printf("CC 1/2/70-73 and channel pressure sweeps on all programs: no NaN\n");

	// Pitch bend +2 semitones on a Clarinet A4 -> B4 (493.9 Hz), fresh controllers
	CStkCore Bend(Rate);
	Bend.SetPolyphony(nPolyphony);
	Send(Bend, 0xE0, 0x7F, 0x7F);
	Send(Bend, 0x90, 69, 100);
	std::vector<float> Bent;
	Run(Bend, 0.3f, Out);
	Run(Bend, 0.7f, Out, &Bent);
	Send(Bend, 0x80, 69, 0);
	Send(Bend, 0xE0, 0x00, 0x40);
	Run(Bend, 0.5f, Out);
	const double nBendCents = TuningCents(Bent, 493.88);
	const bool bBend = fabs(nBendCents) <= 10;
	nFailures += !bBend;
	printf("pitch bend +2: %+0.f cents from B4  %s\n", nBendCents, bBend ? "OK" : "FAIL");

	// Sustain pedal on the Mandolin: released note keeps sounding
	Send(Bend, 0xC0, ProgramNumber("Mandolin"), 0);
	Send(Bend, 0xB0, 64, 127);
	Send(Bend, 0x90, 64, 100);
	Run(Bend, 0.2f, Out);
	Send(Bend, 0x80, 64, 0);
	Run(Bend, 0.3f, Out);
	const unsigned nHeldVoices = Bend.GetActiveVoices();
	Send(Bend, 0xB0, 64, 0);
	Run(Bend, 3.0f, Out);
	const unsigned nAfterPedal = Bend.GetActiveVoices();
	const bool bSustain = nHeldVoices == 1 && nAfterPedal == 0;
	nFailures += !bSustain;
	printf("sustain: %u voice under pedal, %u after pedal up  %s\n", nHeldVoices, nAfterPedal, bSustain ? "OK" : "FAIL");

	// All sound off (CC 120) cuts a held clarinet chord immediately
	Send(Bend, 0xC0, 0, 0);
	for (uint8_t n : {60, 64, 67})
		Send(Bend, 0x90, n, 100);
	Run(Bend, 0.3f, Out);
	Send(Bend, 0xB0, 120, 0);
	const float nAfterOff = Run(Bend, 0.1f, Out);
	const bool bOff = nAfterOff < 1e-3f && Bend.GetActiveVoices() == 0;
	nFailures += !bOff;
	printf("all sound off: peak after %.5f, %u voices  %s\n", nAfterOff, Bend.GetActiveVoices(), bOff ? "OK" : "FAIL");

	// 40 fast notes: voice stealing without NaN
	Send(Bend, 0xC0, ProgramNumber("Rhodes"), 0);
	for (int i = 0; i < 40; ++i)
	{
		Send(Bend, 0x90, 40 + i, 100);
		Run(Bend, 0.03f, Out);
	}
	printf("40 notes: %u voices busy (max %u)\n", Bend.GetActiveVoices(), nPolyphony);
	Send(Bend, 0xB0, 123, 0);
	Run(Bend, 1.0f, Out);

	const unsigned nErrors = CStkCore::GetErrorCount();
	nFailures += nErrors != 0;
	printf("STK errors: %u  %s\n", nErrors, nErrors ? "FAIL" : "OK");

	WriteWav(pOut, Out);
	printf("%s: %.1f s, %d failures\n", pOut, Out.size() / 2.0 / Rate, nFailures);
	return nFailures ? 1 : 0;
}
