//
// piano_wav_test.cpp
//
// Host test for CPianoCore (mda Piano): per program a held A4 and a loud chord
// (peak, release, render time); A4-relative tuning in cents over the whole
// keyboard (Goertzel scan); velocity; damper pedal incl. repeated strikes under
// the pedal; sostenuto; pitch bend and master tuning; voice stealing; render
// time with 64 voices. Writes one WAV.
//
// Usage: piano_wav_test out.wav
//

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <vector>

#include "synth/piano/pianocore.h"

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

	double Goertzel(const std::vector<float>& Mono, size_t nStart, double nFreq)
	{
		const double w = 2.0 * M_PI * nFreq / Rate, c = 2.0 * cos(w);
		double s1 = 0, s2 = 0;
		for (size_t i = nStart; i < Mono.size(); ++i)
		{
			// Hann window against leakage from the neighbouring partials
			const double h = 0.5 - 0.5 * cos(2.0 * M_PI * (i - nStart) / (Mono.size() - nStart));
			const double s0 = Mono[i] * h + c * s1 - s2;
			s2 = s1;
			s1 = s0;
		}
		return s1 * s1 + s2 * s2 - c * s1 * s2;
	}

	// Strongest frequency within +-100 cents of the expected one, in cents
	// (1 cent grid, then 0.1 cent around the best)
	double TuningCents(const std::vector<float>& Mono, size_t nStart, double nExpected)
	{
		double nBest = 0, nBestCents = 0;
		for (int c = -100; c <= 100; ++c)
		{
			const double e = Goertzel(Mono, nStart, nExpected * pow(2.0, c / 1200.0));
			if (e > nBest)
			{
				nBest = e;
				nBestCents = c;
			}
		}
		const double nCoarse = nBestCents;
		for (int c = -10; c <= 10; ++c)
		{
			const double nCents = nCoarse + c / 10.0;
			const double e = Goertzel(Mono, nStart, nExpected * pow(2.0, nCents / 1200.0));
			if (e > nBest)
			{
				nBest = e;
				nBestCents = nCents;
			}
		}
		return nBestCents;
	}

	double NoteHz(int nNote) { return 440.0 * pow(2.0, (nNote - 69) / 12.0); }

	double nRenderSeconds = 0;
	size_t nRenderedFrames = 0;

	float Run(CPianoCore& Core, float nSeconds, std::vector<float>* pOut, std::vector<float>* pMono = nullptr)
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
				if (pOut)
				{
					pOut->push_back(l);
					pOut->push_back(r);
				}
				nPeak = std::max(nPeak, std::max(fabsf(l), fabsf(r)));
				if (pMono)
					pMono->push_back(0.5f * (l + r));
			}
		}
		return nPeak;
	}

	void Send(CPianoCore& Core, uint8_t a, uint8_t b, uint8_t c) { Core.ShortMessage(a | (b << 8) | (c << 16)); }
	void Silence(CPianoCore& Core)
	{
		Send(Core, 0xB0, 120, 0);
		Run(Core, 0.1f, nullptr);
	}

	int nFailures = 0;
	void Check(bool bOK, const char* pWhat)
	{
		if (!bOK)
		{
			printf("  FAIL: %s\n", pWhat);
			++nFailures;
		}
	}
}

int main(int argc, char** argv)
{
	const char* pOut = argc > 1 ? argv[1] : "piano_test.wav";
	CPianoCore Core(Rate);
	Core.SetPolyphony(CPianoCore::DefaultVoices);

	std::vector<float> Out;

	// 1. Programs: A4 tuning, loud 8-note chord, release
	printf("Programs (A4 v100 1.5 s, chord C2-E5 8 notes v120, release 2 s):\n");
	float nMaxChord = 0;
	for (unsigned p = 0; p < CPianoCore::Programs; ++p)
	{
		Send(Core, 0xC0, p, 0);
		nRenderSeconds = 0;
		nRenderedFrames = 0;

		std::vector<float> Mono;
		Send(Core, 0x90, 69, 100);
		const float nNotePeak = Run(Core, 1.5f, &Out, &Mono);
		Send(Core, 0x80, 69, 0);
		Run(Core, 0.5f, &Out);
		const double nCents = TuningCents(Mono, Rate / 10, 440.0);

		const uint8_t Chord[] = {36, 43, 48, 55, 60, 64, 67, 76};
		for (uint8_t n : Chord)
			Send(Core, 0x90, n, 120);
		const float nChordPeak = Run(Core, 2.0f, &Out);
		for (uint8_t n : Chord)
			Send(Core, 0x80, n, 0);
		// Release: time until all voices are free (at most 8 s)
		float nReleaseTime = 0.0f;
		while (Core.GetActiveVoices() > 0 && nReleaseTime < 8.0f)
		{
			Run(Core, 0.1f, nReleaseTime < 2.0f ? &Out : nullptr);
			nReleaseTime += 0.1f;
		}
		const unsigned nLeft = Core.GetActiveVoices();
		nMaxChord = std::max(nMaxChord, nChordPeak);

		const double nMs = 1000.0 * nRenderSeconds / (nRenderedFrames / static_cast<double>(Rate));
		printf("  %2u %-17s A4 peak %.3f %+6.1f ct  chord peak %.3f  silent %.1f s after release  %.2f ms CPU / 1 s\n",
		       p + 1, CPianoCore::GetProgramName(p), nNotePeak, nCents, nChordPeak, nReleaseTime, nMs);
		Check(nNotePeak > 0.02f, "A4 audible");
		Check(nChordPeak < 0.85f, "chord peak below 0.85");
		Check(nLeft == 0, "all voices released");
		Silence(Core);
	}

	// 2. Tuning over the keyboard (Plain Piano: no random / stretch / fine tuning)
	printf("Tuning, Plain Piano, v80, cents from 12-TET (A4 = 440 Hz):\n ");
	Send(Core, 0xC0, 1, 0);
	double nMaxAbs = 0;
	int nWorst = 0;
	for (int nNote = 21; nNote <= 108; ++nNote)
	{
		std::vector<float> Mono;
		Send(Core, 0x90, nNote, 80);
		// Long enough for a sharp peak in the bass, start after the hammer noise
		Run(Core, nNote < 48 ? 2.0f : 1.0f, nullptr, &Mono);
		Send(Core, 0x80, nNote, 0);
		Silence(Core);
		const double nCents = TuningCents(Mono, Rate / 10, NoteHz(nNote));
		printf(" %d:%+.1f", nNote, nCents);
		if ((nNote - 20) % 10 == 0)
			printf("\n ");
		if (fabs(nCents) > nMaxAbs)
		{
			nMaxAbs = fabs(nCents);
			nWorst = nNote;
		}
	}
	printf("\n  max |deviation| %.1f cents at note %d\n", nMaxAbs, nWorst);
	Check(nMaxAbs < 6.0, "tuning within 6 cents over the keyboard");

	// 3. Velocity
	printf("Velocity (C4, program 1):\n ");
	Send(Core, 0xC0, 0, 0);
	float nPrev = 0;
	for (uint8_t v : {20, 40, 64, 90, 110, 127})
	{
		Send(Core, 0x90, 60, v);
		const float nPeak = Run(Core, 0.5f, &Out);
		Send(Core, 0x80, 60, 0);
		Silence(Core);
		printf(" v%u %.3f", v, nPeak);
		Check(nPeak > nPrev, "velocity increases the level");
		nPrev = nPeak;
	}
	printf("\n");

	// 4. Damper pedal
	printf("Damper pedal:\n");
	{
		std::vector<float> Mono;
		Send(Core, 0xB0, 64, 127);
		Send(Core, 0x90, 60, 100);
		Run(Core, 0.2f, &Out);
		Send(Core, 0x80, 60, 0);
		Run(Core, 1.0f, &Out);
		const float nHeld = Run(Core, 0.2f, &Out);
		// The same key struck 10 times under the pedal
		for (int i = 0; i < 10; ++i)
		{
			Send(Core, 0x90, 60, 90);
			Run(Core, 0.1f, &Out);
			Send(Core, 0x80, 60, 0);
			Run(Core, 0.05f, &Out);
		}
		const unsigned nRestrike = Core.GetActiveVoices();
		const float nStillHeld = Run(Core, 0.3f, &Out);
		Send(Core, 0xB0, 64, 0);
		Run(Core, 1.5f, &Out);
		const float nAfter = Run(Core, 0.2f, &Out);
		printf("  key up under pedal after 1 s %.4f, 10 strikes under pedal -> %u voices, held %.4f, after pedal up %.5f "
		       "(%u voices)\n",
		       nHeld, nRestrike, nStillHeld, nAfter, Core.GetActiveVoices());
		Check(nHeld > 0.01f, "pedal holds the note");
		Check(nRestrike <= 2, "repeated strikes don't pile up voices");
		Check(nStillHeld > 0.01f, "last strike still held");
		Check(nAfter < 0.001f && Core.GetActiveVoices() == 0, "pedal up releases");
		Silence(Core);

		// Key still down when the pedal goes up keeps sounding
		Send(Core, 0xB0, 64, 127);
		Send(Core, 0x90, 62, 100);
		Run(Core, 0.3f, &Out);
		Send(Core, 0xB0, 64, 0);
		Run(Core, 1.0f, &Out);
		const float nKeyDown = Run(Core, 0.2f, &Out);
		Send(Core, 0x80, 62, 0);
		Run(Core, 1.5f, &Out);
		printf("  key held through pedal up %.4f, after key up %u voices\n", nKeyDown, Core.GetActiveVoices());
		Check(nKeyDown > 0.01f, "held key survives pedal up");
		Check(Core.GetActiveVoices() == 0, "key up releases");
		Silence(Core);
	}

	// 5. Sostenuto: holds only the keys down when pressed
	printf("Sostenuto:\n");
	{
		Send(Core, 0x90, 48, 100);
		Run(Core, 0.1f, &Out);
		Send(Core, 0xB0, 66, 127);
		Send(Core, 0x80, 48, 0);
		Send(Core, 0x90, 72, 100);
		Run(Core, 0.1f, &Out);
		Send(Core, 0x80, 72, 0);
		Run(Core, 1.5f, &Out);
		const unsigned nVoices = Core.GetActiveVoices();
		Send(Core, 0xB0, 66, 0);
		Run(Core, 1.5f, &Out);
		printf("  C3 held + C5 not held -> %u voice(s) after 1.5 s, after pedal up %u\n", nVoices, Core.GetActiveVoices());
		Check(nVoices == 1, "sostenuto holds just C3");
		Check(Core.GetActiveVoices() == 0, "sostenuto up releases");
		Silence(Core);
	}

	// 6. Pitch bend and master tuning (Plain Piano)
	printf("Pitch bend / tuning (A4, Plain Piano):\n");
	{
		Send(Core, 0xC0, 1, 0);
		Core.SetPitchBendRange(2);
		std::vector<float> Mono;
		Send(Core, 0xE0, 0x7F, 0x7F); // +2 semitones (8191)
		Send(Core, 0x90, 69, 100);
		Run(Core, 1.0f, &Out, &Mono);
		const double nBend = TuningCents(Mono, Rate / 10, NoteHz(71));
		Send(Core, 0xE0, 0x00, 0x40);
		Send(Core, 0x80, 69, 0);
		Silence(Core);

		Mono.clear();
		Send(Core, 0xB0, 77, 127); // master tune +49 cents
		Send(Core, 0x90, 69, 100);
		Run(Core, 1.0f, &Out, &Mono);
		const double nTune = TuningCents(Mono, Rate / 10, 440.0);
		Send(Core, 0xB0, 77, 64);
		Send(Core, 0x80, 69, 0);
		Silence(Core);
		printf("  bend +2: %+.1f ct from B4; CC 77 = 127: %+.1f ct from A4\n", nBend, nTune);
		Check(fabs(nBend) < 2.0, "pitch bend +2 semitones");
		Check(fabs(nTune - 49.2) < 2.0, "master tuning +49 cents");
	}

	// 7. Voice stealing: 100 notes under the pedal with 32 voices
	printf("Voice stealing:\n");
	{
		Send(Core, 0xC0, 0, 0);
		Send(Core, 0xB0, 64, 127);
		float nPeak = 0;
		for (int i = 0; i < 100; ++i)
		{
			Send(Core, 0x90, 36 + (i * 7) % 60, 100);
			nPeak = std::max(nPeak, Run(Core, 0.03f, &Out));
		}
		const unsigned nVoices = Core.GetActiveVoices();
		printf("  100 notes under pedal, polyphony %u -> %u voices, peak %.3f\n", Core.GetPolyphony(), nVoices, nPeak);
		Check(nVoices == CPianoCore::DefaultVoices, "voices limited to the polyphony");
		Send(Core, 0xB0, 64, 0);
		Silence(Core);
	}

	// 8. Render time with 64 voices
	printf("Load:\n");
	{
		Core.SetPolyphony(CPianoCore::MaxVoices);
		Send(Core, 0xB0, 64, 127);
		for (int i = 0; i < 64; ++i)
			Send(Core, 0x90, 30 + i, 100);
		nRenderSeconds = 0;
		nRenderedFrames = 0;
		const float nPeak = Run(Core, 1.0f, nullptr);
		const unsigned nVoices = Core.GetActiveVoices();
		const double nMs = 1000.0 * nRenderSeconds;
		printf("  64 voices (%u sounding after 1 s): %.2f ms CPU per 1 s, peak %.3f (cluster of 64 keys)\n", nVoices, nMs,
		       nPeak);
		Check(nVoices == 64, "64 voices sounding");
		Send(Core, 0xB0, 64, 0);
		Silence(Core);
	}

	WriteWav(pOut, Out);
	printf("Max chord peak %.3f; wrote %s (%.1f s)\n", nMaxChord, pOut, Out.size() / 2.0 / Rate);
	printf(nFailures ? "FAILED: %d\n" : "ALL OK\n", nFailures);
	return nFailures ? 1 : 0;
}
