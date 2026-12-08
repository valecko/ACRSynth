//
// obxd_wav_test.cpp
//
// Host test for CObxdCore (OB-Xd 2.10): per program a held A4 (tuning by a
// Goertzel scan around the A of the program's octave) and a 6-note chord (peak,
// render time, release to silence); then velocity, sustain pedal, pitch bend,
// voice stealing and the render time of 6 and 8 voices; writes one WAV.
//
// Usage: obxd_wav_test out.wav
//

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>

#include "synth/obxd/obxdcore.h"

namespace
{
	constexpr unsigned Rate = 48000;

	// OB-Xd parameter indices (Source/Engine/ParamsEnum.h)
	constexpr unsigned TUNE = 4, VAMPENV = 11, ASPLAYEDALLOCATION = 12, UNISON = 14, UDET = 15, OSC2_DET = 16,
	                   LFOOSC1 = 23, LFOOSC2 = 24, XMOD = 29, OSC1P = 30, OSC2P = 31, ENVPITCH = 39;

	// Programs without a single stable pitch (noise, sweeps, cross modulation,
	// oscillators a fifth apart) or detuned on purpose (master tune of the patch:
	// Diver +70, Tubular Bells +43 cents): tuning is reported but not checked
	const char* const UntunedPrograms[] = {"OBX Jet", "Electrons", "Psy Pow 1", "Bubbler", "Diver",
	                                       "Tubular Bells", "Celesta", "Halogenic"};

	// Detuned oscillators and vibrato move the strongest partial: tolerance for the
	// programs; the reference program (no detune, no modulation) must be within 5 cents
	constexpr double ProgramTolerance = 25.0, ReferenceTolerance = 5.0;

	// Chord peak the program levels aim at (program_levels.txt)
	constexpr float TargetPeak = 0.65f;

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

	float Run(CObxdCore& Core, float nSeconds, std::vector<float>* pOut, std::vector<float>* pMono = nullptr)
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

	double LoadMs() { return 1000.0 * nRenderSeconds * Rate / nRenderedFrames; }

	void Send(CObxdCore& Core, uint8_t a, uint8_t b, uint8_t c) { Core.ShortMessage(a | (b << 8) | (c << 16)); }

	// Program index of the first program matching the condition
	template <typename T> unsigned FindProgram(T Condition)
	{
		for (unsigned p = 0; p < CObxdCore::Programs; ++p)
			if (Condition(CObxdCore::GetProgramData(p)))
				return p;
		return 0;
	}
}

int main(int argc, char** argv)
{
	const char* pOut = argc > 1 ? argv[1] : "obxd_test.wav";
	CObxdCore Core(Rate);
	Core.SetPolyphony(6);

	std::vector<float> Out;
	int nFailures = 0;
	std::vector<float> Levels;
	float nMaxPeak = 0, nMinPeak = 10;
	double nMaxLoad = 0;

	for (unsigned p = 0; p < CObxdCore::Programs; ++p)
	{
		Send(Core, 0xC0, p, 0);
		const char* pName = CObxdCore::GetProgramName(p);

		std::vector<float> Mono;
		Send(Core, 0x90, 69, 100);
		float nPeak = Run(Core, 0.3f, &Out);
		nPeak = std::max(nPeak, Run(Core, 0.8f, &Out, &Mono));
		Send(Core, 0x80, 69, 0);
		nPeak = std::max(nPeak, Run(Core, 0.5f, &Out));
		const double nA = ProgramA(Mono);
		const double nCents = TuningCents(Mono, nA);

		// 6-note chord, the render time is measured with these voices
		nRenderSeconds = 0;
		nRenderedFrames = 0;
		const uint8_t Chord[] = {48, 55, 60, 64, 67, 71};
		for (uint8_t n : Chord)
			Send(Core, 0x90, n, 100);
		nPeak = std::max(nPeak, Run(Core, 1.5f, &Out));
		const double nLoad = LoadMs();
		for (uint8_t n : Chord)
			Send(Core, 0x80, n, 0);
		nPeak = std::max(nPeak, Run(Core, 1.5f, &Out));
		// long releases: wait (not written to the WAV) until the output is silent
		float nRelease = 1.5f;
		while (Run(Core, 0.25f, nullptr) > 1e-4f && nRelease < 30.0f)
			nRelease += 0.25f;
		const bool bSilent = nRelease < 30.0f;
		Send(Core, 0xB0, 120, 0);

		const bool bUntuned = IsUntuned(pName);
		const bool bOK = nPeak > 0.4f && nPeak < 0.9f && (bUntuned || fabs(nCents) <= ProgramTolerance) && bSilent;
		const float nLevel = CObxdCore::GetProgramData(p).nLevel;
		Levels.push_back(std::min(4.0f, std::max(0.2f, nLevel * TargetPeak / std::max(nPeak, 1e-3f))));
		nFailures += !bOK;
		nMaxPeak = std::max(nMaxPeak, nPeak);
		nMinPeak = std::min(nMinPeak, nPeak);
		nMaxLoad = std::max(nMaxLoad, nLoad);
		printf("%2u %-24s v%-2u peak %.3f  A%-4.0f %+4.0f cents%s  chord %4.1f ms per 1 s  release %4.1f s  %s\n", p + 1,
		       pName, Core.GetVoices(), nPeak, nA, nCents, bUntuned ? " (not checked)" : "", nLoad, nRelease,
		       bOK ? "OK" : "FAIL");
	}
	printf("programs: peaks %.3f-%.3f, chord render up to %.1f ms per 1 s\n", nMinPeak, nMaxPeak, nMaxLoad);

	// Levels for tests/obxd/program_levels.txt (gen_programs.py puts them in the program table)
	if (FILE* f = fopen("/out/obxd_program_levels.txt", "w"))
	{
		for (unsigned p = 0; p < CObxdCore::Programs; ++p)
			fprintf(f, "%u %.3f  # %s\n", p + 1, Levels[p], CObxdCore::GetProgramName(p));
		fclose(f);
	}

	// Reference tuning: A4 on a program without detune or pitch modulation
	const unsigned nReference = FindProgram([](const CObxdCore::TProgram& P) {
		return P.Values[TUNE] == 0.5f && P.Values[OSC2_DET] < 0.01f && P.Values[LFOOSC1] < 0.5f &&
		       P.Values[LFOOSC2] < 0.5f && P.Values[XMOD] < 0.01f && P.Values[ENVPITCH] < 0.01f &&
		       P.Values[OSC1P] == P.Values[OSC2P] && P.Values[UNISON] < 0.5f && P.Values[UDET] < 0.3f;
	});
	{
		Send(Core, 0xC0, nReference, 0);
		std::vector<float> Mono;
		Send(Core, 0x90, 69, 100);
		Run(Core, 0.3f, &Out);
		Run(Core, 1.0f, &Out, &Mono);
		Send(Core, 0x80, 69, 0);
		Run(Core, 1.0f, &Out);
		const double nA = ProgramA(Mono);
		// finer scan (0.1 cent) around the best whole cent
		const double nCoarse = TuningCents(Mono, nA);
		double nBest = 0, nCents = nCoarse;
		for (double c = nCoarse - 1.0; c <= nCoarse + 1.0; c += 0.1)
		{
			const double e = Goertzel(Mono, nA * pow(2.0, c / 1200.0));
			if (e > nBest)
			{
				nBest = e;
				nCents = c;
			}
		}
		const bool bTuned = fabs(nCents) <= ReferenceTolerance;
		nFailures += !bTuned;
		printf("reference tuning (%s): A4 key plays A%.0f %+.1f cents  %s\n", CObxdCore::GetProgramName(nReference), nA,
		       nCents, bTuned ? "OK" : "FAIL");
	}

	// Velocity: soft / medium / hard C4 on a program whose level follows velocity
	const unsigned nVelocityProgram =
	    FindProgram([](const CObxdCore::TProgram& P) { return P.Values[VAMPENV] > 0.9f && P.Values[UNISON] < 0.5f; });
	Send(Core, 0xC0, nVelocityProgram, 0);
	float Peaks[3];
	const uint8_t Velocities[3] = {30, 64, 120};
	for (int i = 0; i < 3; ++i)
	{
		Send(Core, 0x90, 60, Velocities[i]);
		Peaks[i] = Run(Core, 0.5f, &Out);
		Send(Core, 0x80, 60, 0);
		Run(Core, 1.0f, &Out);
	}
	const bool bVelocity = Peaks[0] < Peaks[1] && Peaks[1] < Peaks[2];
	nFailures += !bVelocity;
	printf("velocity 30/64/120 (%s): peaks %.3f %.3f %.3f  %s\n", CObxdCore::GetProgramName(nVelocityProgram), Peaks[0],
	       Peaks[1], Peaks[2], bVelocity ? "OK" : "FAIL");

	// Sustain pedal (Obright Original): a note released under the pedal keeps sounding
	Send(Core, 0xC0, 0, 0);
	Send(Core, 0xB0, 64, 127);
	Send(Core, 0x90, 64, 100);
	Run(Core, 0.3f, &Out);
	Send(Core, 0x80, 64, 0);
	Run(Core, 0.5f, &Out);
	const float nHeld = Run(Core, 0.2f, &Out);
	Send(Core, 0xB0, 64, 0);
	Run(Core, 3.0f, &Out);
	const float nAfterPedal = Run(Core, 0.2f, &Out);
	const bool bSustain = nHeld > 0.02f && nAfterPedal < nHeld * 0.05f;
	nFailures += !bSustain;
	printf("sustain: held %.3f, after pedal up %.4f  %s\n", nHeld, nAfterPedal, bSustain ? "OK" : "FAIL");

	// Pitch bend +2 semitones on A4 -> B4 (493.9 Hz); with a range of 12 -> A5
	const double nProgramA = [&]() {
		std::vector<float> Mono;
		Send(Core, 0x90, 69, 100);
		Run(Core, 0.3f, &Out);
		Run(Core, 0.6f, &Out, &Mono);
		Send(Core, 0x80, 69, 0);
		Run(Core, 1.0f, &Out);
		return ProgramA(Mono);
	}();
	Send(Core, 0xE0, 0x7F, 0x7F);
	Send(Core, 0x90, 69, 100);
	std::vector<float> Bent;
	Run(Core, 0.3f, &Out);
	Run(Core, 0.6f, &Out, &Bent);
	Send(Core, 0x80, 69, 0);
	Send(Core, 0xE0, 0x00, 0x40);
	Run(Core, 1.0f, &Out);
	const double nBendCents = TuningCents(Bent, nProgramA * pow(2.0, 2 / 12.0));
	Core.SetPitchBendRange(12);
	Send(Core, 0xE0, 0x7F, 0x7F);
	Send(Core, 0x90, 69, 100);
	std::vector<float> Bent12;
	Run(Core, 0.3f, &Out);
	Run(Core, 0.6f, &Out, &Bent12);
	Send(Core, 0x80, 69, 0);
	Send(Core, 0xE0, 0x00, 0x40);
	Core.SetPitchBendRange(2);
	Run(Core, 1.0f, &Out);
	const double nBend12Cents = TuningCents(Bent12, nProgramA * 2.0);
	const bool bBend = fabs(nBendCents) <= 10 && fabs(nBend12Cents) <= 10;
	nFailures += !bBend;
	printf("pitch bend max: range 2 %+.0f cents from A+2, range 12 %+.0f cents from A+12  %s\n", nBendCents,
	       nBend12Cents, bBend ? "OK" : "FAIL");

	// Voice stealing (polyphony 6, program allocating "as played"): with 6 keys held
	// a 7th key takes the voice of the oldest one
	const unsigned nStealProgram = FindProgram([](const CObxdCore::TProgram& P) {
		return P.Values[ASPLAYEDALLOCATION] > 0.5f && P.Values[UNISON] < 0.5f && P.nVoices >= 6 && P.Values[VAMPENV] < 0.1f;
	});
	Send(Core, 0xC0, nStealProgram, 0);
	// octave of the program (A4 key -> A3 / A4 / A5)
	double nOctave = 1.0;
	{
		std::vector<float> Mono;
		Send(Core, 0x90, 69, 100);
		Run(Core, 0.3f, &Out);
		Run(Core, 0.5f, &Out, &Mono);
		Send(Core, 0x80, 69, 0);
		Run(Core, 3.0f, &Out);
		nOctave = ProgramA(Mono) / 440.0;
	}
	const uint8_t Held[6] = {48, 52, 55, 59, 62, 65};
	for (uint8_t n : Held)
	{
		Send(Core, 0x90, n, 100);
		Run(Core, 0.05f, &Out);
	}
	Run(Core, 0.5f, &Out);
	std::vector<float> Before, After;
	Run(Core, 0.5f, &Out, &Before);
	Send(Core, 0x90, 80, 100); // G#5: no partial of the held keys near it
	Run(Core, 0.3f, &Out);
	Run(Core, 0.5f, &Out, &After);
	const auto Freq = [&](uint8_t nNote) { return nOctave * 440.0 * pow(2.0, (nNote - 69) / 12.0); };
	// energy of the oldest key (C3) and of the new key (G#5) before / after
	const double nOldBefore = Goertzel(Before, Freq(48)), nOldAfter = Goertzel(After, Freq(48));
	const double nNewBefore = Goertzel(Before, Freq(80)), nNewAfter = Goertzel(After, Freq(80));
	const bool bSteal = Core.GetActiveVoices() == 6 && nOldAfter < nOldBefore * 0.1 && nNewAfter > nNewBefore * 10.0;
	nFailures += !bSteal;
	printf("7 keys on 6 voices (%s): C3 %.1f -> %.1f dB, G#5 %.1f -> %.1f dB  %s\n",
	       CObxdCore::GetProgramName(nStealProgram), 10 * log10(nOldBefore + 1e-12), 10 * log10(nOldAfter + 1e-12),
	       10 * log10(nNewBefore + 1e-12), 10 * log10(nNewAfter + 1e-12), bSteal ? "OK" : "FAIL");
	Send(Core, 0xB0, 123, 0);
	Run(Core, 2.0f, &Out);

	// Render time with 6 and 8 voices sounding (Obright Original: two oscillators, 4-pole filter)
	for (unsigned nVoices : {6u, 8u})
	{
		Core.SetPolyphony(nVoices);
		Send(Core, 0xC0, 0, 0);
		for (unsigned i = 0; i < nVoices; ++i)
			Send(Core, 0x90, 48 + 3 * i, 100);
		Run(Core, 0.5f, &Out);
		nRenderSeconds = 0;
		nRenderedFrames = 0;
		const float nPeakN = Run(Core, 2.0f, &Out);
		Send(Core, 0xB0, 123, 0);
		Run(Core, 2.0f, &Out);
		printf("%u voices (%s): %.1f ms per 1 s, peak %.3f\n", nVoices, CObxdCore::GetProgramName(0), LoadMs(), nPeakN);
	}

	WriteWav(pOut, Out);
	printf("%s: %.1f s, %d failures\n", pOut, Out.size() / 2.0 / Rate, nFailures);
	return nFailures ? 1 : 0;
}
