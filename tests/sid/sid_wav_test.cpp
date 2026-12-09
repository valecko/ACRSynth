//
// sid_wav_test.cpp
//
// Host test pro CSidCore (SID přes reSIDfp): pro oba modely (6581, 8580) doba
// výpočtu tabulek, všechny programy (špička, ladění tónových programů, arpeggio,
// bicí), pitch bend, velocity, sustain pedál, polyfonie 3, release, okamžitý
// náběh připraveného hlasu (obejití "ADSR delay bug"), změna modelu za hry a
// zátěž (ms CPU na 1 s). Zapíše jeden WAV.
//
// Usage: sid_wav_test out.wav
//
// This file is part of ACRSynth (mt32-pi fork), GPLv3+.
//

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>

#include "synth/sid/sidcore.h"

namespace
{
	constexpr unsigned Rate = 48000;
	int nFailures = 0;
	std::vector<float> Out;

	using Clock = std::chrono::steady_clock;

	double Ms(Clock::time_point a, Clock::time_point b)
	{
		return std::chrono::duration<double, std::milli>(b - a).count();
	}

	void Check(bool bOk, const char* pWhat)
	{
		if (!bOk)
		{
			printf("  FAIL: %s\n", pWhat);
			++nFailures;
		}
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

	// Vyrenderuje nSeconds, připojí do WAV a vrátí mono kopii
	std::vector<float> Render(CSidCore& Sid, double nSeconds, bool bKeep = true)
	{
		const size_t nFrames = static_cast<size_t>(nSeconds * Rate);
		std::vector<float> Stereo(nFrames * 2);
		for (size_t n = 0; n < nFrames; n += 256)
			Sid.Render(&Stereo[n * 2], std::min<size_t>(256, nFrames - n));
		std::vector<float> Mono(nFrames);
		for (size_t i = 0; i < nFrames; ++i)
		{
			Mono[i] = Stereo[2 * i];
			if (!std::isfinite(Mono[i]))
			{
				Check(false, "NaN/Inf in output");
				Mono[i] = 0.0f;
			}
		}
		if (bKeep)
			Out.insert(Out.end(), Stereo.begin(), Stereo.end());
		return Mono;
	}

	float Peak(const std::vector<float>& Mono, size_t nFrom = 0, size_t nTo = ~size_t(0))
	{
		float nPeak = 0.0f;
		for (size_t i = nFrom; i < std::min(nTo, Mono.size()); ++i)
			nPeak = std::max(nPeak, std::fabs(Mono[i]));
		return nPeak;
	}

	float Rms(const std::vector<float>& Mono, size_t nFrom, size_t nTo)
	{
		double nSum = 0.0;
		nTo = std::min(nTo, Mono.size());
		for (size_t i = nFrom; i < nTo; ++i)
			nSum += Mono[i] * Mono[i];
		return nTo > nFrom ? static_cast<float>(std::sqrt(nSum / (nTo - nFrom))) : 0.0f;
	}

	double Goertzel(const std::vector<float>& Mono, size_t nFrom, size_t nTo, double nFreq)
	{
		const double w = 2.0 * M_PI * nFreq / Rate, c = 2.0 * cos(w);
		double s1 = 0, s2 = 0;
		for (size_t i = nFrom; i < std::min(nTo, Mono.size()); ++i)
		{
			const double s0 = Mono[i] + c * s1 - s2;
			s2 = s1;
			s1 = s0;
		}
		return s1 * s1 + s2 * s2 - c * s1 * s2;
	}

	// Odchylka základní frekvence od nExpected v centech (sken ±100 centů)
	double TuningCents(const std::vector<float>& Mono, size_t nFrom, size_t nTo, double nExpected)
	{
		double nBest = 0, nBestCents = 0;
		for (int c = -100; c <= 100; ++c)
		{
			const double e = Goertzel(Mono, nFrom, nTo, nExpected * pow(2.0, c / 1200.0));
			if (e > nBest)
			{
				nBest = e;
				nBestCents = c;
			}
		}
		return nBestCents;
	}

	double NoteHz(int nNote)
	{
		return 440.0 * pow(2.0, (nNote - 69) / 12.0);
	}

	uint32_t Msg(uint8_t nStatus, uint8_t nData1, uint8_t nData2 = 0)
	{
		return nStatus | (nData1 << 8) | (nData2 << 16);
	}

	// Doba od note on k prvnímu vzorku nad prahem (ms)
	double OnsetMs(const std::vector<float>& Mono)
	{
		for (size_t i = 0; i < Mono.size(); ++i)
			if (std::fabs(Mono[i]) > 0.02f)
				return i * 1000.0 / Rate;
		return 1e9;
	}

	void TestModel(CSidCore::TModel Model)
	{
		const char* pModel = Model == CSidCore::TModel::MOS6581 ? "6581" : "8580";
		printf("== %s ==\n", pModel);

		CSidCore Sid(Rate);
		const auto t0 = Clock::now();
		Check(Sid.Start(Model), "Start");
		const auto t1 = Clock::now();
		printf("start (filter tables) %.1f ms\n", Ms(t0, t1));
		Render(Sid, 0.1, false);

		// Programy
		for (unsigned p = 0; p < CSidCore::Programs; ++p)
		{
			Sid.ShortMessage(Msg(0xC0, p));
			Render(Sid, 0.1, false);
			const char* pName = CSidCore::GetProgramName(p);
			char Text[128];

			if (!strcmp(pName, "Drum Kit"))
			{
				// Kopák, virbl, hi-hat, tom, činel
				const uint8_t Notes[] = {36, 38, 42, 45, 49};
				float nMin = 1.0f;
				for (uint8_t n : Notes)
				{
					Sid.ShortMessage(Msg(0x90, n, 110));
					const std::vector<float> Hit = Render(Sid, 0.25);
					Sid.ShortMessage(Msg(0x80, n));
					nMin = std::min(nMin, Peak(Hit));
				}
				Render(Sid, 1.0);
				printf("%u %-12s drums 36/38/42/45/49: min peak %.3f, voices after 1 s %u\n", p + 1, pName, nMin,
				       Sid.GetActiveVoices());
				snprintf(Text, sizeof(Text), "%s: every drum audible", pName);
				Check(nMin > 0.05f, Text);
				continue;
			}

			if (!strcmp(pName, "Arp Chords"))
			{
				// C4 G4 C5 držené, arpeggio zpomalené (CC 78 = 0: 8 snímků na krok):
				// v oknech 50 ms se postupně objeví všechny tři noty
				const int Chord[3] = {60, 67, 72};
				Sid.ShortMessage(Msg(0xB0, 78, 0));
				for (int n : Chord)
					Sid.ShortMessage(Msg(0x90, n, 100));
				const std::vector<float> Mono = Render(Sid, 1.5);
				for (int n : Chord)
					Sid.ShortMessage(Msg(0x80, n));
				Sid.ShortMessage(Msg(0xB0, 78, 127));
				Render(Sid, 0.5);
				unsigned Seen[3] = {0, 0, 0};
				for (size_t w = 2400; w + 2400 <= Mono.size(); w += 2400)
				{
					double e[3];
					for (int i = 0; i < 3; ++i)
						e[i] = Goertzel(Mono, w, w + 2400, NoteHz(Chord[i]));
					++Seen[std::max_element(e, e + 3) - e];
				}
				printf("%u %-12s peak %.3f, 50 ms windows dominated by C4/G4/C5: %u %u %u, voices %u\n", p + 1, pName,
				       Peak(Mono), Seen[0], Seen[1], Seen[2], Sid.GetActiveVoices());
				snprintf(Text, sizeof(Text), "%s: all three notes in one voice", pName);
				Check(Seen[0] >= 3 && Seen[1] >= 3 && Seen[2] >= 3, Text);
				continue;
			}

			// A4 (u basy A2) držené 1 s, pak release
			const int nNote = !strcmp(pName, "Saw Bass") ? 45 : 69;
			Sid.ShortMessage(Msg(0x90, nNote, 100));
			const std::vector<float> Mono = Render(Sid, 1.0);
			Sid.ShortMessage(Msg(0x80, nNote));
			const std::vector<float> Tail = Render(Sid, 3.0);

			const float nPeak = Peak(Mono);
			const double nCents = TuningCents(Mono, 4800, Mono.size(), NoteHz(nNote));
			const bool bTuned = strcmp(pName, "Ring Bell") != 0; // kruhová modulace nemá základní tón
			printf("%u %-12s peak %.3f  %s%+4.0f cents  tail %.4f  voices after 3 s %u\n", p + 1, pName, nPeak,
			       bTuned ? "" : "(untuned) ", nCents, Peak(Tail, Tail.size() - 4800), Sid.GetActiveVoices());
			snprintf(Text, sizeof(Text), "%s: audible, no clipping", pName);
			Check(nPeak > 0.05f && nPeak < 1.0f, Text);
			if (bTuned)
			{
				snprintf(Text, sizeof(Text), "%s: tuning within 15 cents", pName);
				Check(std::fabs(nCents) <= 15.0, Text);
			}
			snprintf(Text, sizeof(Text), "%s: silent after release", pName);
			Check(Peak(Tail, Tail.size() - 4800) < 0.01f, Text);
		}

		// Ladění a pitch bend (Pulse Lead, okno před nástupem vibrata)
		Sid.ShortMessage(Msg(0xC0, 0));
		Render(Sid, 0.5, false);
		Sid.ShortMessage(Msg(0xE0, 0x7F, 0x7F));
		Sid.ShortMessage(Msg(0x90, 69, 100));
		std::vector<float> Bend = Render(Sid, 0.3);
		Sid.ShortMessage(Msg(0x80, 69));
		Sid.ShortMessage(Msg(0xE0, 0x00, 0x40));
		Render(Sid, 1.0);
		const double nBendCents = TuningCents(Bend, 2400, Bend.size(), NoteHz(71));
		printf("pitch bend max (range 2): %+.0f cents from B4\n", nBendCents);
		Check(std::fabs(nBendCents) <= 15.0, "pitch bend +2 semitones");

		// Polyfonie 3: pět not, nejvýš 3 hlasy
		for (int n = 60; n < 65; ++n)
			Sid.ShortMessage(Msg(0x90, n, 100));
		Render(Sid, 0.3);
		const unsigned nBusy = Sid.GetActiveVoices();
		for (int n = 60; n < 65; ++n)
			Sid.ShortMessage(Msg(0x80, n));
		Render(Sid, 1.0);
		printf("5 notes held: %u voices busy\n", nBusy);
		Check(nBusy == 3, "polyphony 3");

		// Velocity: úroveň sustain (Pulse Lead, S = 10)
		float Levels[2];
		const uint8_t Velocities[2] = {30, 127};
		for (int i = 0; i < 2; ++i)
		{
			Sid.ShortMessage(Msg(0x90, 69, Velocities[i]));
			const std::vector<float> Mono = Render(Sid, 1.5);
			Sid.ShortMessage(Msg(0x80, 69));
			Render(Sid, 1.0);
			Levels[i] = Rms(Mono, Mono.size() - 9600, Mono.size());
		}
		printf("velocity 30/127: sustain RMS %.3f %.3f\n", Levels[0], Levels[1]);
		Check(Levels[0] < 0.7f * Levels[1], "velocity scales sustain");

		// Sustain pedál
		Sid.ShortMessage(Msg(0xB0, 64, 127));
		Sid.ShortMessage(Msg(0x90, 69, 100));
		Render(Sid, 0.3);
		Sid.ShortMessage(Msg(0x80, 69));
		const std::vector<float> Held = Render(Sid, 1.0);
		Sid.ShortMessage(Msg(0xB0, 64, 0));
		const std::vector<float> Released = Render(Sid, 1.0);
		printf("sustain pedal: held %.3f, 1 s after pedal up %.4f\n", Rms(Held, 38400, 48000),
		       Peak(Released, 38400));
		Check(Rms(Held, 38400, 48000) > 0.02f && Peak(Released, 38400) < 0.01f, "sustain pedal");

		// Náběh: připravený hlas hned, znějící (ukradený) hlas s možným zpožděním
		Render(Sid, 1.0);
		Sid.ShortMessage(Msg(0x90, 69, 100));
		const double nReady = OnsetMs(Render(Sid, 0.1));
		Sid.ShortMessage(Msg(0x80, 69));
		Render(Sid, 0.05);
		Sid.ShortMessage(Msg(0x90, 69, 100));
		const std::vector<float> Retrigger = Render(Sid, 0.1);
		Sid.ShortMessage(Msg(0x80, 69));
		Render(Sid, 1.0);
		printf("onset: ready voice %.1f ms, retrigger after 50 ms release (same voice) peak %.3f\n", nReady, Peak(Retrigger));
		Check(nReady < 5.0, "ready voice starts without ADSR delay");

		// Rezerva: akord 3 hlasů Saw Brass (velocity 127) pod plným rozsahem
		Sid.ShortMessage(Msg(0xC0, 7));
		for (int n : {48, 55, 64})
			Sid.ShortMessage(Msg(0x90, n, 127));
		const std::vector<float> Chord = Render(Sid, 1.0);
		for (int n : {48, 55, 64})
			Sid.ShortMessage(Msg(0x80, n));
		Render(Sid, 1.0);
		printf("chord 3 voices (Saw Brass): peak %.3f\n", Peak(Chord));
		Check(Peak(Chord) < 1.0f, "3-voice chord without clipping");

		Sid.ShortMessage(Msg(0xC0, 4));
		Sid.ShortMessage(Msg(0xB0, 1, 127));
		for (int n : {60, 64, 67})
			Sid.ShortMessage(Msg(0x90, n, 100));
		Render(Sid, 0.5);

		// Zátěž: 3 hlasy Filter Pad
		const auto l0 = Clock::now();
		Render(Sid, 2.0, false);
		const auto l1 = Clock::now();
		printf("load: 3 voices (Filter Pad) %.1f ms per 1 s\n", Ms(l0, l1) / 2.0);

		// Změna modelu za hry (mod wheel stále 127)
		const auto m0 = Clock::now();
		Sid.SetModel(Model == CSidCore::TModel::MOS6581 ? CSidCore::TModel::CSG8580 : CSidCore::TModel::MOS6581);
		const auto m1 = Clock::now();
		Sid.ShortMessage(Msg(0x90, 60, 100));
		const std::vector<float> After = Render(Sid, 0.5);
		Sid.ShortMessage(Msg(0xB0, 123, 0));
		Sid.ShortMessage(Msg(0xB0, 1, 0));
		Render(Sid, 2.0);
		printf("model switch while playing: %.1f ms, then peak %.3f\n", Ms(m0, m1), Peak(After));
		Check(Peak(After) > 0.05f, "plays after model switch");

		// Šum nečinného čipu: po 5 s ticha (všechny programy prošly)
		for (unsigned p : {0u, 2u, 4u})
		{
			Sid.ShortMessage(Msg(0xC0, p));
			Sid.ShortMessage(Msg(0x90, 69, 100));
			Render(Sid, 0.5, false);
			Sid.ShortMessage(Msg(0x80, 69));
			const std::vector<float> Idle = Render(Sid, 6.0, false);
			double nMean = 0.0;
			for (size_t i = 283200; i < 288000; ++i)
				nMean += Idle[i] / 4800.0;
			printf("idle after %s: 1 s %.4f, 3 s %.4f, 6 s %.4f (peak in last 0.1 s), 6 s mean %+.4f RMS %.4f\n",
			       CSidCore::GetProgramName(p), Peak(Idle, 43200, 48000), Peak(Idle, 139200, 144000),
			       Peak(Idle, 283200, 288000), nMean, Rms(Idle, 283200, 288000));
		}
	}
}

int main(int argc, char** argv)
{
	const char* pOut = argc > 1 ? argv[1] : "sid_test.wav";
	TestModel(CSidCore::TModel::MOS6581);
	TestModel(CSidCore::TModel::CSG8580);
	WriteWav(pOut, Out);
	printf("%s: %.1f s, %d failures\n", pOut, Out.size() / 2.0 / Rate, nFailures);
	return nFailures ? 1 : 0;
}
