//
// stk_explore.cpp
//
// Diagnostic tool for choosing the STK engine settings (not a regression test):
// plays STK instruments directly (without CStkCore) and prints pitch, peak and
// decay. Used for Brass (velocity range), BandedWG (presets, bowing / striking),
// the Flute release and the PercFlut pitch. Build: tests/stk/build_stk_test.sh explore
//

#include <cmath>
#include <cstdio>
#include <memory>
#include <vector>

#include "BandedWG.h"
#include "Brass.h"
#include "Flute.h"
#include "PercFlut.h"

using namespace stk;

namespace
{
	constexpr double Rate = 48000;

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

	// Strongest component between nFrom and nTo cents around nFreq
	double Pitch(const std::vector<float>& Mono, double nFreq, int nFrom, int nTo)
	{
		double nBest = 0, nCents = 0;
		for (int c = nFrom; c <= nTo; c += 2)
		{
			const double e = Goertzel(Mono, nFreq * pow(2.0, c / 1200.0));
			if (e > nBest)
				nBest = e, nCents = c;
		}
		return nCents;
	}

	float Play(Instrmnt& I, double nSeconds, std::vector<float>* pMono = nullptr)
	{
		float nPeak = 0;
		for (int i = 0; i < nSeconds * Rate; ++i)
		{
			const float s = static_cast<float>(I.tick());
			nPeak = std::fmax(nPeak, std::fabs(s));
			if (pMono)
				pMono->push_back(s);
		}
		return nPeak;
	}
}

int main()
{
	Stk::setSampleRate(Rate);
	Stk::showWarnings(false);

	printf("Brass: cents / peak per note and velocity\n");
	for (int nNote = 45; nNote <= 81; nNote += 6)
	{
		printf("  n%d", nNote);
		for (double nAmp : {0.3, 0.5, 0.7, 0.9})
		{
			Brass B(20.0);
			std::vector<float> Mono;
			const double f = 440.0 * pow(2.0, (nNote - 69) / 12.0);
			B.noteOn(f, nAmp);
			Play(B, 0.3);
			const float nPeak = Play(B, 0.7, &Mono);
			printf("  a%.1f %+5.0fc %.2f", nAmp, Pitch(Mono, f, -600, 600), nPeak);
		}
		printf("\n");
	}

	printf("Brass: cents / peak per note and lip tension (CC 2), amplitude 0.8\n");
	for (int nNote = 45; nNote <= 81; nNote += 6)
	{
		printf("  n%d", nNote);
		for (int nLip : {40, 52, 58, 64, 70, 76, 88})
		{
			Brass B(20.0);
			std::vector<float> Mono;
			const double f = 440.0 * pow(2.0, (nNote - 69) / 12.0);
			B.noteOn(f, 0.8);
			B.controlChange(2, nLip);
			Play(B, 0.3);
			const float nPeak = Play(B, 0.7, &Mono);
			printf("  L%d %+5.0fc %.2f", nLip, Pitch(Mono, f, -600, 600), nPeak);
		}
		printf("\n");
	}

	printf("BandedWG: peak in 1 s / 3 s (A4, amplitude 0.8)\n");
	for (int nPreset = 0; nPreset < 4; ++nPreset)
		for (int nBow : {0, 32, 64, 100, 127})
		{
			BandedWG B;
			B.setPreset(nPreset);
			if (nBow)
				B.controlChange(2, nBow);
			std::vector<float> Mono;
			B.noteOn(440.0, 0.8);
			const float p1 = Play(B, 1.0, &Mono);
			const float p3 = Play(B, 2.0);
			B.noteOff(0.5);
			const float pr = Play(B, 1.0);
			printf("  preset %d bow %3d: %.3f %.3f  %+4.0fc  after release %.4f\n", nPreset, nBow, p1, p3,
			       Pitch(Mono, 440.0, -300, 300), pr);
		}

	printf("Flute A2 release: peak per 0.5 s after noteOff\n  ");
	{
		Flute F(20.0);
		F.noteOn(110.0, 0.8);
		Play(F, 1.0);
		F.noteOff(0.5);
		for (int i = 0; i < 6; ++i)
			printf(" %.5f", Play(F, 0.5));
		printf("\n");
	}

	printf("PercFlut A4: strongest component from -1 to +2 octaves\n");
	{
		PercFlut P;
		std::vector<float> Mono;
		P.noteOn(440.0, 0.8);
		Play(P, 0.2);
		Play(P, 0.5, &Mono);
		printf("  %+.0f cents\n", Pitch(Mono, 440.0, -1200, 2400));
	}
	return 0;
}
