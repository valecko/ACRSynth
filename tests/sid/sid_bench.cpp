//
// sid_bench.cpp
//
// ACRSynth: měření reSIDfp (libresidfp 1.3.0 v src/synth/sid/residfp) na PC –
// doba výpočtu tabulek filtru (6581 / 8580) a CPU na 1 s zvuku podle modelu a
// metody převzorkování. Podle výsledku se volí metoda a počet čipů enginu SID.
//
// This file is part of ACRSynth (mt32-pi fork), GPLv3+.
//

#include <chrono>
#include <algorithm>
#include <cstdio>
#include <vector>

#include "SID.h"

using Clock = std::chrono::steady_clock;

static double Ms(Clock::time_point a, Clock::time_point b)
{
	return std::chrono::duration<double, std::milli>(b - a).count();
}

// Tři hlasy hrají akord přes filtr (nejnáročnější cesta: všechny hlasy ve filtru)
static void Setup(reSIDfp::SID& Sid, unsigned char nRouting)
{
	const unsigned Freq[3] = {0x1167, 0x15ED, 0x1A13}; // C4 E4 G4 (PAL)
	for (int v = 0; v < 3; ++v)
	{
		const int r = v * 7;
		Sid.write(r + 0, Freq[v] & 0xFF);
		Sid.write(r + 1, Freq[v] >> 8);
		Sid.write(r + 2, 0x00);
		Sid.write(r + 3, 0x08);
		Sid.write(r + 5, 0x09);
		Sid.write(r + 6, 0xF8);
		Sid.write(r + 4, v == 0 ? 0x41 : v == 1 ? 0x21 : 0x11);
	}
	Sid.write(0x15, 0x00);
	Sid.write(0x16, 0x40);
	Sid.write(0x17, 0xF0 | nRouting);
	Sid.write(0x18, 0x1F);
}

int main()
{
	const double ClockHz = 985248.0, Rate = 48000.0;
	const int Seconds = 2;
	std::vector<short> Buffer(256);

	for (int Model = 0; Model < 2; ++Model)
	{
		const auto t0 = Clock::now();
		reSIDfp::SID Sid;
		Sid.setChipModel(Model == 0 ? reSIDfp::MOS6581 : reSIDfp::CSG8580);
		const auto t1 = Clock::now();
		printf("%s: init (tables) %.1f ms\n", Model == 0 ? "6581" : "8580", Ms(t0, t1));

		// Metoda převzorkování × směrování hlasů do filtru (vše / nic / filtr vypnutý)
		for (int Case = 0; Case < 6; ++Case)
		{
			const int Method = Case % 2, Routing = Case / 2;
			Sid.setSamplingParameters(ClockHz, Method == 0 ? reSIDfp::DECIMATE : reSIDfp::RESAMPLE, Rate);
			Sid.enableFilter(Routing != 2);
			Sid.reset();
			Setup(Sid, Routing == 0 ? 0x07 : 0x00);
			long nPeak = 0;
			const auto s0 = Clock::now();
			for (int n = 0; n < Seconds * 48000 / 256; ++n)
			{
				Sid.clock(Buffer.data(), 256);
				for (short x : Buffer)
					nPeak = std::max<long>(nPeak, x < 0 ? -x : x);
			}
			const auto s1 = Clock::now();
			printf("  %-8s %.1f ms CPU / 1 s, peak %ld\n", Method == 0 ? "DECIMATE" : "RESAMPLE", Ms(s0, s1) / Seconds, nPeak);
		}
	}
	return 0;
}
