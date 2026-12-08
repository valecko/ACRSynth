//
// jx10_wav_test.cpp
//
// Host test for CJX10Core (mda JX10): per program a held A4 (tuning by a
// Goertzel scan around the A of the program's octave) and a 6-note chord (peak,
// release); then velocity, sustain pedal, pitch bend, voice stealing and the
// render time of 8 voices; writes one WAV.
//
// Usage: jx10_wav_test out.wav
//

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>

#include "synth/jx10/jx10core.h"

namespace
{
	constexpr unsigned Rate = 48000;

	// Effect programs without a stable pitch (noise, extreme filter / LFO sweeps):
	// tuning is reported but not checked
	// (Squelchy Frog starts each note 3 octaves low and glides up slowly)
	const char* const UntunedPrograms[] = {"Helicopter", "Arctic Wind", "Synth Tom", "Thip", "Car Horn", "Squelchy Frog"};

	bool IsUntuned(const char* pName)
	{
		for (const char* p : UntunedPrograms)
			if (!strcmp(p, pName))
				return true;
		return false;
	}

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

	// The programs play A4 in different octaves: the A with the most energy
	double ProgramA(const std::vector<float>& Mono)
	{
		double nBest = 0, nFreq = 440.0;
		for (int o = -3; o <= 2; ++o)
		{
			const double f = 440.0 * pow(2.0, o);
			double e = 0;
			for (int c = -30; c <= 30; c += 10)
				e = std::max(e, Goertzel(Mono, f * pow(2.0, c / 1200.0)));
			if (e > nBest)
			{
				nBest = e;
				nFreq = f;
			}
		}
		return nFreq;
	}

	double nRenderSeconds = 0;
	size_t nRenderedFrames = 0;

	float Run(CJX10Core& Core, float nSeconds, std::vector<float>& Out, std::vector<float>* pMono = nullptr)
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

	void Send(CJX10Core& Core, uint8_t a, uint8_t b, uint8_t c) { Core.ShortMessage(a | (b << 8) | (c << 16)); }
}

int main(int argc, char** argv)
{
	const char* pOut = argc > 1 ? argv[1] : "jx10_test.wav";
	CJX10Core Core(Rate);
	Core.SetPolyphony(8);

	std::vector<float> Out;
	int nFailures = 0;
	float nMaxPeak = 0, nMinPeak = 10;
	double nMaxLoad = 0;

	for (unsigned p = 0; p < CJX10Core::Programs; ++p)
	{
		Send(Core, 0xC0, p, 0);
		const char* pName = CJX10Core::GetProgramName(p);

		std::vector<float> Mono;
		Send(Core, 0x90, 69, 100);
		float nPeak = Run(Core, 0.2f, Out);
		nPeak = std::max(nPeak, Run(Core, 0.8f, Out, &Mono));
		Send(Core, 0x80, 69, 0);
		nPeak = std::max(nPeak, Run(Core, 0.5f, Out));
		const double nA = ProgramA(Mono);
		const double nCents = TuningCents(Mono, nA);

		// 6-note chord, the render time is measured with these voices
		nRenderSeconds = 0;
		nRenderedFrames = 0;
		const uint8_t Chord[] = {48, 55, 60, 64, 67, 71};
		for (uint8_t n : Chord)
			Send(Core, 0x90, n, 100);
		nPeak = std::max(nPeak, Run(Core, 1.2f, Out));
		const double nLoad = 1000.0 * nRenderSeconds * Rate / nRenderedFrames;
		for (uint8_t n : Chord)
			Send(Core, 0x80, n, 0);
		nPeak = std::max(nPeak, Run(Core, 2.0f, Out));
		// long pad releases: wait (not written to the WAV) until all voices are choked
		float nRelease = 2.0f;
		std::vector<float> Discard;
		while (Core.GetActiveVoices() > 0 && nRelease < 30.0f)
		{
			Discard.clear();
			Run(Core, 0.25f, Discard);
			nRelease += 0.25f;
		}
		const unsigned nAfterRelease = Core.GetActiveVoices();
		Send(Core, 0xB0, 123, 0);

		const bool bUntuned = IsUntuned(pName);
		const bool bOK = nPeak > 0.02f && nPeak < 0.85f && (bUntuned || fabs(nCents) <= 10) && nAfterRelease == 0;
		nFailures += !bOK;
		nMaxPeak = std::max(nMaxPeak, nPeak);
		nMinPeak = std::min(nMinPeak, nPeak);
		nMaxLoad = std::max(nMaxLoad, nLoad);
		printf("%2u %-22s peak %.3f  A%-4.0f %+4.0f cents%s  chord %4.1f ms per 1 s  release %4.1f s  %s\n", p + 1, pName,
		       nPeak, nA, nCents, bUntuned ? " (not checked)" : "", nLoad, nAfterRelease ? 99.0f : nRelease, bOK ? "OK" : "FAIL");
	}
	printf("programs: peaks %.3f-%.3f, chord render up to %.1f ms per 1 s\n", nMinPeak, nMaxPeak, nMaxLoad);

	// Velocity: soft / medium / hard C4 (Solid Backing: level and filter follow velocity)
	Send(Core, 0xC0, 3, 0);
	float Peaks[3];
	const uint8_t Velocities[3] = {30, 64, 120};
	for (int i = 0; i < 3; ++i)
	{
		Send(Core, 0x90, 60, Velocities[i]);
		Peaks[i] = Run(Core, 0.5f, Out);
		Send(Core, 0x80, 60, 0);
		Run(Core, 0.5f, Out);
	}
	const bool bVelocity = Peaks[0] < Peaks[1] && Peaks[1] < Peaks[2];
	nFailures += !bVelocity;
	printf("velocity 30/64/120: peaks %.3f %.3f %.3f  %s\n", Peaks[0], Peaks[1], Peaks[2], bVelocity ? "OK" : "FAIL");

	// Sustain pedal: note released under the pedal keeps sounding until the pedal is up
	Send(Core, 0xB0, 64, 127);
	Send(Core, 0x90, 64, 100);
	Run(Core, 0.2f, Out);
	Send(Core, 0x80, 64, 0);
	Run(Core, 0.5f, Out);
	const float nHeld = Run(Core, 0.2f, Out);
	Send(Core, 0xB0, 64, 0);
	Run(Core, 1.5f, Out);
	const float nAfterPedal = Run(Core, 0.2f, Out);
	const bool bSustain = nHeld > 0.02f && nAfterPedal < nHeld * 0.05f;
	nFailures += !bSustain;
	printf("sustain: held %.3f, after pedal up %.4f  %s\n", nHeld, nAfterPedal, bSustain ? "OK" : "FAIL");

	// Pitch bend +2 semitones on A4 -> B4 (493.9 Hz)
	Send(Core, 0xE0, 0x7F, 0x7F);
	Send(Core, 0x90, 69, 100);
	std::vector<float> Bent;
	Run(Core, 0.1f, Out);
	Run(Core, 0.6f, Out, &Bent);
	Send(Core, 0x80, 69, 0);
	Send(Core, 0xE0, 0x00, 0x40);
	Run(Core, 0.5f, Out);
	const double nBendCents = TuningCents(Bent, 493.88);
	// with a range of 12 the same bend gives A5
	Core.SetPitchBendRange(12);
	Send(Core, 0xE0, 0x7F, 0x7F);
	Send(Core, 0x90, 69, 100);
	std::vector<float> Bent12;
	Run(Core, 0.1f, Out);
	Run(Core, 0.6f, Out, &Bent12);
	Send(Core, 0x80, 69, 0);
	Send(Core, 0xE0, 0x00, 0x40);
	Core.SetPitchBendRange(2);
	Run(Core, 0.5f, Out);
	const double nBend12Cents = TuningCents(Bent12, 880.0);
	const bool bBend = fabs(nBendCents) <= 10 && fabs(nBend12Cents) <= 10;
	nFailures += !bBend;
	printf("pitch bend max: range 2 %+.0f cents from B4, range 12 %+.0f cents from A5  %s\n", nBendCents, nBend12Cents,
	       bBend ? "OK" : "FAIL");

	// 20 fast notes with 8 voices: voice stealing
	unsigned nMaxBusy = 0;
	for (int i = 0; i < 20; ++i)
	{
		Send(Core, 0x90, 48 + i, 100);
		Run(Core, 0.05f, Out);
		nMaxBusy = std::max(nMaxBusy, Core.GetActiveVoices());
	}
	const bool bSteal = nMaxBusy == 8;
	nFailures += !bSteal;
	printf("20 notes held: max %u voices busy (polyphony 8)  %s\n", nMaxBusy, bSteal ? "OK" : "FAIL");
	Send(Core, 0xB0, 123, 0);
	Run(Core, 0.5f, Out);

	// Render time with all 8 voices sounding (Synth Strings, two oscillators)
	Send(Core, 0xC0, 29, 0);
	for (int i = 0; i < 8; ++i)
		Send(Core, 0x90, 48 + 3 * i, 100);
	Run(Core, 0.5f, Out);
	nRenderSeconds = 0;
	nRenderedFrames = 0;
	const float nPeak8 = Run(Core, 2.0f, Out);
	const double nLoad8 = 1000.0 * nRenderSeconds * Rate / nRenderedFrames;
	Send(Core, 0xB0, 123, 0);
	Run(Core, 0.5f, Out);
	printf("8 voices (%s): %.1f ms per 1 s, peak %.3f\n", CJX10Core::GetProgramName(29), nLoad8, nPeak8);

	WriteWav(pOut, Out);
	printf("%s: %.1f s, %d failures\n", pOut, Out.size() / 2.0 / Rate, nFailures);
	return nFailures ? 1 : 0;
}
