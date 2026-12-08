//
// epiano_wav_test.cpp
//
// Host test for CEPianoCore (mda ePiano): per program a held A4 (tuning by a
// Goertzel scan), a chord and a fast run (polyphony / voice stealing); checks the
// velocity layers, sustain pedal, pitch bend; writes one WAV and reports the
// peak and the render time per second of audio.
//
// Usage: epiano_wav_test out.wav
//

#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <vector>

#include "synth/epiano/epianocore.h"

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

	float Run(CEPianoCore& Core, float nSeconds, std::vector<float>& Out, std::vector<float>* pMono = nullptr)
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

	void Send(CEPianoCore& Core, uint8_t a, uint8_t b, uint8_t c) { Core.ShortMessage(a | (b << 8) | (c << 16)); }
}

int main(int argc, char** argv)
{
	const char* pOut = argc > 1 ? argv[1] : "epiano_test.wav";
	CEPianoCore Core(Rate);
	Core.SetPolyphony(16);

	std::vector<float> Out;
	int nFailures = 0;

	for (unsigned p = 0; p < CEPianoCore::Programs; ++p)
	{
		Send(Core, 0xC0, p, 0);
		nRenderSeconds = 0;
		nRenderedFrames = 0;

		std::vector<float> Mono;
		Send(Core, 0x90, 69, 90);
		float nPeak = Run(Core, 0.1f, Out);
		nPeak = std::max(nPeak, Run(Core, 0.9f, Out, &Mono));
		Send(Core, 0x80, 69, 0);
		nPeak = std::max(nPeak, Run(Core, 0.4f, Out));
		const double nCents = TuningCents(Mono, 440.0);

		const uint8_t Chord[] = {48, 55, 60, 64, 67, 71};
		for (uint8_t n : Chord)
			Send(Core, 0x90, n, 100);
		nPeak = std::max(nPeak, Run(Core, 1.2f, Out));
		for (uint8_t n : Chord)
			Send(Core, 0x80, n, 0);
		nPeak = std::max(nPeak, Run(Core, 0.6f, Out));
		const unsigned nAfterRelease = Core.GetActiveVoices();

		const double nLoad = 1000.0 * nRenderSeconds * Rate / nRenderedFrames;
		const bool bOK = nPeak > 0.05f && nPeak < 1.0f && fabs(nCents) <= 10;
		nFailures += !bOK;
		printf("%u %-10s peak %.3f  A4 %+4.0f cents  render %4.1f ms per 1 s  voices after release %u  %s\n", p + 1,
		       CEPianoCore::GetProgramName(p), nPeak, nCents, nLoad, nAfterRelease, bOK ? "OK" : "FAIL");
	}

	// Velocity layers: soft / medium / hard C4
	Send(Core, 0xC0, 0, 0);
	float Peaks[3];
	const uint8_t Velocities[3] = {30, 64, 120};
	for (int i = 0; i < 3; ++i)
	{
		Send(Core, 0x90, 60, Velocities[i]);
		Peaks[i] = Run(Core, 0.5f, Out);
		Send(Core, 0x80, 60, 0);
		Run(Core, 0.3f, Out);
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
	std::vector<float> Tail;
	const float nHeld = Run(Core, 0.2f, Out, &Tail);
	Send(Core, 0xB0, 64, 0);
	Run(Core, 1.5f, Out);
	const float nAfterPedal = Run(Core, 0.2f, Out);
	const bool bSustain = nHeld > 0.02f && nAfterPedal < nHeld * 0.05f;
	nFailures += !bSustain;
	printf("sustain: held %.3f, after pedal up %.4f  %s\n", nHeld, nAfterPedal, bSustain ? "OK" : "FAIL");

	// Pitch bend +2 semitones on A4 -> B4 (493.9 Hz)
	Send(Core, 0xE0, 0x7F, 0x7F);
	Send(Core, 0x90, 69, 90);
	std::vector<float> Bent;
	Run(Core, 0.1f, Out);
	Run(Core, 0.6f, Out, &Bent);
	Send(Core, 0x80, 69, 0);
	Send(Core, 0xE0, 0x00, 0x40);
	Run(Core, 0.5f, Out);
	const double nBendCents = TuningCents(Bent, 493.88);
	const bool bBend = fabs(nBendCents) <= 10;
	nFailures += !bBend;
	printf("pitch bend +2: %+0.f cents from B4  %s\n", nBendCents, bBend ? "OK" : "FAIL");

	// 40 fast notes with 16 voices: voice stealing, no clicks to NaN
	for (int i = 0; i < 40; ++i)
	{
		Send(Core, 0x90, 40 + i, 100);
		Run(Core, 0.03f, Out);
	}
	printf("40 notes: %u voices busy (max 16)\n", Core.GetActiveVoices());
	Send(Core, 0xB0, 123, 0);
	Run(Core, 1.0f, Out);

	WriteWav(pOut, Out);
	printf("%s: %.1f s, %d failures\n", pOut, Out.size() / 2.0 / Rate, nFailures);
	return nFailures ? 1 : 0;
}
