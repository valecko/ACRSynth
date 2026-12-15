//
// guitar_test.cpp
//
// Host test enginu Guitar (CGuitarCore bez Circle):
//  - ladění všech strun (prázdná struna a 7. pražec) u všech kytar, ohyb +2 půltóny
//  - úroveň (špička, RMS), síla úderu (úroveň a jas), ticho po note off
//  - tlumení dlaní, nová nota na téže struně utlumí předchozí, přidělení strun
//    akordu, strum (časy úderů)
//  - zátěž (ms CPU na 1 s zvuku) a demo WAV pro každou kytaru
//  - CSV s analytickou odezvou těl a snímačů pro tests/guitar/analyze_response.py
//
// Použití: guitar_test <výstupní složka> [--quick]
//

#include "synth/guitar/guitarcore.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <complex>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

using namespace Guitar;

namespace
{
	constexpr unsigned Rate = 48000;
	int nErrors = 0;

#define CHECK(cond, ...)                         \
	do                                           \
	{                                            \
		if (!(cond))                             \
		{                                        \
			printf("  FAIL: " __VA_ARGS__);      \
			printf("\n");                        \
			++nErrors;                           \
		}                                        \
	} while (0)

	std::vector<float> Render(CGuitarCore& Core, float nSeconds)
	{
		const unsigned nFrames = static_cast<unsigned>(nSeconds * Rate);
		std::vector<float> Out(nFrames * 2);
		unsigned nDone = 0;
		while (nDone < nFrames)
		{
			const unsigned n = std::min(256u, nFrames - nDone);
			Core.Render(&Out[nDone * 2], n);
			nDone += n;
		}
		return Out;
	}

	std::vector<float> Mono(const std::vector<float>& Stereo, float nFrom = 0.0f, float nTo = 1e9f)
	{
		std::vector<float> M;
		const size_t a = static_cast<size_t>(nFrom * Rate), b = std::min(Stereo.size() / 2, static_cast<size_t>(nTo * Rate));
		for (size_t i = a; i < b; ++i)
			M.push_back(0.5f * (Stereo[i * 2] + Stereo[i * 2 + 1]));
		return M;
	}

	float Peak(const std::vector<float>& x)
	{
		float p = 0.0f;
		for (float v : x)
			p = std::max(p, std::fabs(v));
		return p;
	}

	float Rms(const std::vector<float>& x)
	{
		double s = 0.0;
		for (float v : x)
			s += static_cast<double>(v) * v;
		return x.empty() ? 0.0f : static_cast<float>(std::sqrt(s / x.size()));
	}

	// Hannovo okno + Goertzel, jemné hledání maxima okolo očekávané frekvence
	double Power(const std::vector<float>& x, double f)
	{
		const double w = 2.0 * M_PI * f / Rate;
		const double c = 2.0 * std::cos(w);
		double s1 = 0.0, s2 = 0.0;
		const size_t N = x.size();
		for (size_t i = 0; i < N; ++i)
		{
			const double h = 0.5 - 0.5 * std::cos(2.0 * M_PI * i / (N - 1));
			const double s0 = x[i] * h + c * s1 - s2;
			s2 = s1;
			s1 = s0;
		}
		return s1 * s1 + s2 * s2 - c * s1 * s2;
	}

	double MeasureFreq(const std::vector<float>& x, double fExpected)
	{
		double best = fExpected, bestP = -1.0;
		for (double cents = -60.0; cents <= 60.0; cents += 2.0)
		{
			const double f = fExpected * std::pow(2.0, cents / 1200.0);
			const double p = Power(x, f);
			if (p > bestP)
				bestP = p, best = f;
		}
		const double center = best;
		for (double cents = -2.0; cents <= 2.0; cents += 0.05)
		{
			const double f = center * std::pow(2.0, cents / 1200.0);
			const double p = Power(x, f);
			if (p > bestP)
				bestP = p, best = f;
		}
		return best;
	}

	double Cents(double f, double fRef) { return 1200.0 * std::log2(f / fRef); }
	double NoteFreq(int nNote) { return 440.0 * std::pow(2.0, (nNote - 69) / 12.0); }

	// Spektrální těžiště (jas) přes DFT na 64 pásmech
	double Centroid(const std::vector<float>& x)
	{
		double num = 0.0, den = 0.0;
		for (double f = 100.0; f < 12000.0; f *= 1.06)
		{
			const double p = std::sqrt(Power(x, f));
			num += p * f;
			den += p;
		}
		return den > 0.0 ? num / den : 0.0;
	}

	float SoftLimit(float s)
	{
		const float a = std::fabs(s);
		if (a <= 0.75f)
			return s;
		const float o = 0.75f + 0.25f * std::tanh((a - 0.75f) / 0.25f);
		return s < 0.0f ? -o : o;
	}

	void WriteWav(const std::string& Path, const std::vector<float>& Stereo)
	{
		FILE* f = fopen(Path.c_str(), "wb");
		if (!f)
		{
			printf("  cannot write %s\n", Path.c_str());
			return;
		}
		const uint32_t nData = static_cast<uint32_t>(Stereo.size() * 2);
		auto U32 = [f](uint32_t v) { fwrite(&v, 4, 1, f); };
		auto U16 = [f](uint16_t v) { fwrite(&v, 2, 1, f); };
		fwrite("RIFF", 1, 4, f);
		U32(36 + nData);
		fwrite("WAVEfmt ", 1, 8, f);
		U32(16);
		U16(1);
		U16(2);
		U32(Rate);
		U32(Rate * 4);
		U16(4);
		U16(16);
		fwrite("data", 1, 4, f);
		U32(nData);
		for (float s : Stereo)
		{
			const int16_t v = static_cast<int16_t>(std::lrint(SoftLimit(s) * 32767.0f));
			fwrite(&v, 2, 1, f);
		}
		fclose(f);
	}

	void Msg(CGuitarCore& Core, uint8_t nStatus, uint8_t d1, uint8_t d2 = 0)
	{
		Core.ShortMessage(nStatus | (d1 << 8) | (d2 << 16));
	}

	// Najde kytaru (typ, index v typu) podle pořadí v tabulce
	void Select(CGuitarCore& Core, unsigned nGuitar)
	{
		const TType T = Guitars[nGuitar].Type;
		unsigned nIndex = 0;
		for (unsigned i = 0; i < nGuitar; ++i)
			if (Guitars[i].Type == T)
				++nIndex;
		Core.SetType(static_cast<unsigned>(T));
		Core.SetPreset(nIndex);
		Core.AllSoundOff();
	}

	std::string FileName(unsigned nGuitar)
	{
		char Buf[64];
		snprintf(Buf, sizeof(Buf), "guitar_%02u_", nGuitar + 1);
		std::string s = Buf;
		for (const char* p = Guitars[nGuitar].pName; *p; ++p)
			s += (*p == ' ' || *p == '+') ? '_' : (*p >= 'A' && *p <= 'Z') ? static_cast<char>(*p + 32) : *p;
		return s;
	}

	// Demo: tón, akord, strum, ohyb, tlumení dlaní (12 s)
	std::vector<float> Demo(CGuitarCore& Core, const TStringSet& S)
	{
		std::vector<float> Out;
		auto Add = [&](float nSec) {
			const std::vector<float> v = Render(Core, nSec);
			Out.insert(Out.end(), v.begin(), v.end());
		};
		const bool bBass = S.nStrings == 4;
		const int nShift = bBass ? -12 : 0;

		Msg(Core, 0x90, static_cast<uint8_t>(52 + nShift), 100);
		Add(1.6f);
		Msg(Core, 0x80, static_cast<uint8_t>(52 + nShift));
		Add(0.4f);

		// Akord C dur (basa: kvinta)
		const int ChordC[] = {48, 52, 55, 60, 64};
		const int BassC[] = {36, 43, 48};
		const int* pC = bBass ? BassC : ChordC;
		const unsigned nC = bBass ? 3 : 5;
		for (unsigned i = 0; i < nC; ++i)
			Msg(Core, 0x90, static_cast<uint8_t>(pC[i]), 90);
		Add(2.0f);
		for (unsigned i = 0; i < nC; ++i)
			Msg(Core, 0x80, static_cast<uint8_t>(pC[i]));
		Add(0.5f);

		// Strum G dur dvakrát (dolů, nahoru)
		const int ChordG[] = {43, 47, 50, 55, 59, 67};
		const int BassG[] = {31, 38, 43};
		const int* pG = bBass ? BassG : ChordG;
		const unsigned nG = bBass ? 3 : 6;
		Msg(Core, 0xB0, 107, 40);
		for (int r = 0; r < 2; ++r)
		{
			for (unsigned i = 0; i < nG; ++i)
				Msg(Core, 0x90, static_cast<uint8_t>(pG[i]), r ? 80 : 105);
			Add(0.3f);
			for (unsigned i = 0; i < nG; ++i)
				Msg(Core, 0x80, static_cast<uint8_t>(pG[i]));
		}
		Add(1.4f);
		Msg(Core, 0xB0, 107, 0);

		// Ohyb o 2 půltóny
		Msg(Core, 0x90, static_cast<uint8_t>(57 + nShift), 100);
		Add(0.3f);
		for (int k = 0; k <= 20; ++k)
		{
			const int nBend = 8192 + k * 8191 / 20;
			Msg(Core, 0xE0, nBend & 0x7F, nBend >> 7);
			Add(0.025f);
		}
		Add(0.5f);
		Msg(Core, 0xE0, 0, 64);
		Add(0.3f);
		Msg(Core, 0x80, static_cast<uint8_t>(57 + nShift));
		Add(0.2f);

		// Tlumení dlaní: osminy na nejhlubší struně
		Msg(Core, 0xB0, 105, 110);
		for (int k = 0; k < 8; ++k)
		{
			Msg(Core, 0x90, S.Open[0], 110);
			Add(0.15f);
			Msg(Core, 0x80, S.Open[0]);
		}
		Msg(Core, 0xB0, 105, 0);
		Add(1.0f);
		return Out;
	}

	void TestGuitar(CGuitarCore& Core, unsigned g, const std::string& OutDir, bool bQuick, double& nWorstMs)
	{
		const TGuitar& G = Guitars[g];
		const TStringSet& S = StringSets[G.nStrings];
		printf("[%2u] %-20s %-8s body %-11s strings %-9s pickups %-8s amp %s\n", g + 1, G.pName, TypeName(G.Type),
		       Bodies[G.nBody].pName, S.pName, PickupSets[G.nPickups].pName, G.nAmp == NoAmp ? "-" : Amps[G.nAmp].pName);

		// 1) Ladění: prázdná struna a 7. pražec, každá struna zvlášť
		double nMaxErr = 0.0;
		for (unsigned s = 0; s < S.nStrings; ++s)
			for (int nFret : {0, 7})
			{
				Select(Core, g);
				Core.SetAmpEnabled(false);
				const int nNote = S.Open[s] + nFret;
				Core.PluckString(s, nNote, 100);
				const std::vector<float> x = Mono(Render(Core, 1.2f), 0.2f);
				const double f = MeasureFreq(x, NoteFreq(nNote));
				const double e = Cents(f, NoteFreq(nNote));
				nMaxErr = std::max(nMaxErr, std::fabs(e));
				// Unisono dvojice (12strunná) je záměrně rozladěná: tolerance o rozladění
				const double nTol = 1.0 + (S.CourseOffset[s] == 0 ? S.nCourseDetune : 0.0);
				CHECK(std::fabs(e) < nTol, "%s string %u note %d: %.3f Hz (%+.2f cents)", G.pName, s + 1, nNote, f, e);
			}
		printf("     tuning: max error %.3f cents (%u strings, open + fret 7)\n", nMaxErr, S.nStrings);

		// 2) Ohyb +2 půltóny (rozsah 2)
		{
			Select(Core, g);
			Core.SetAmpEnabled(false);
			const int nNote = S.Open[S.nStrings / 2];
			Core.PluckString(S.nStrings / 2, nNote, 100);
			Msg(Core, 0xE0, 0x7F, 0x7F);
			const std::vector<float> x = Mono(Render(Core, 1.2f), 0.2f);
			Msg(Core, 0xE0, 0, 64);
			const double fRef = NoteFreq(nNote) * std::pow(2.0, 8191.0 / 8192.0 * 2.0 / 12.0);
			const double e = Cents(MeasureFreq(x, fRef), fRef);
			CHECK(std::fabs(e) < 1.0, "%s bend: %+.2f cents", G.pName, e);
			printf("     bend +2 semitones: %+.3f cents\n", e);
		}

		// 3) Úroveň a síla úderu (tón uprostřed hmatníku)
		const int nMid = S.Open[S.nStrings / 2] + 5;
		float nPeakHard = 0.0f, nPeakSoft = 0.0f, nRms = 0.0f;
		double nCentHard = 0.0, nCentSoft = 0.0;
		for (int nVel : {120, 30})
		{
			// Bez zesilovače: zkreslení dynamiku záměrně stlačuje
			Select(Core, g);
			Core.SetAmpEnabled(false);
			Msg(Core, 0x90, static_cast<uint8_t>(nMid), static_cast<uint8_t>(nVel));
			const std::vector<float> x = Mono(Render(Core, 1.0f));
			const std::vector<float> a(x.begin(), x.begin() + Rate / 5);
			if (nVel == 120)
				nPeakHard = Peak(x), nRms = Rms(x), nCentHard = Centroid(a);
			else
				nPeakSoft = Peak(x), nCentSoft = Centroid(a);
		}
		Core.SetAmpEnabled(true);
		printf("     level: peak %.3f, RMS %.3f (vel 120); peak %.3f (vel 30); centroid %.0f / %.0f Hz\n", nPeakHard, nRms,
		       nPeakSoft, nCentHard, nCentSoft);
		// Výstupní úroveň (se zesilovačem, jak hraje engine)
		{
			Select(Core, g);
			Msg(Core, 0x90, static_cast<uint8_t>(nMid), 120);
			const float nOut = Peak(Mono(Render(Core, 1.0f)));
			printf("     output peak %.3f (amp %s)\n", nOut, G.nAmp == NoAmp ? "none" : "on");
			CHECK(nOut > 0.05f && nOut < 1.0f, "%s output level out of range (peak %.3f)", G.pName, nOut);
			CHECK(nPeakHard < 1.6f, "%s level without amp too hot (peak %.3f)", G.pName, nPeakHard);
		}
		CHECK(nPeakHard > 2.0f * nPeakSoft, "%s velocity does not change level", G.pName);
		CHECK(nCentHard > nCentSoft, "%s velocity does not change brightness", G.pName);

		// 4) Ticho po note off (bez dozvuku)
		{
			Select(Core, g);
			Msg(Core, 0x90, static_cast<uint8_t>(nMid), 127);
			Render(Core, 1.0f);
			Msg(Core, 0x80, static_cast<uint8_t>(nMid));
			const std::vector<float> x = Mono(Render(Core, 1.0f), 0.5f);
			const float r = Rms(x);
			CHECK(r < 1e-5f, "%s not silent after note off (RMS %.2e)", G.pName, r);
			CHECK(!Core.IsSounding(), "%s still sounding 1 s after note off", G.pName);
			printf("     after note off: RMS %.1f dB, sounding %d\n", 20.0 * std::log10(std::max(r, 1e-12f)), Core.IsSounding());
		}

		// 5) Tlumení dlaní: energie 0,4-0,6 s
		{
			float e[2];
			for (int pm = 0; pm < 2; ++pm)
			{
				Select(Core, g);
				Msg(Core, 0xB0, 105, pm ? 127 : 0);
				Msg(Core, 0x90, S.Open[0], 110);
				e[pm] = Rms(Mono(Render(Core, 0.6f), 0.4f));
				Msg(Core, 0xB0, 105, 0);
			}
			const double d = 20.0 * std::log10(std::max(e[1], 1e-12f) / std::max(e[0], 1e-12f));
			CHECK(d < -30.0, "%s palm mute only %.1f dB", G.pName, d);
			printf("     palm mute: %.1f dB at 0.5 s\n", d);
		}

		if (bQuick)
			return;

		// 6) Demo WAV a zátěž
		{
			Select(Core, g);
			Msg(Core, 0xB0, 91, 30);
			const auto t0 = std::chrono::steady_clock::now();
			const std::vector<float> Out = Demo(Core, S);
			const auto t1 = std::chrono::steady_clock::now();
			Msg(Core, 0xB0, 91, 0);
			const double nSec = Out.size() / 2.0 / Rate;
			const double ms = std::chrono::duration<double, std::milli>(t1 - t0).count() / nSec;
			nWorstMs = std::max(nWorstMs, ms);
			const float p = Peak(Out);
			printf("     demo: %.1f s, peak %.3f, RMS %.3f, CPU %.2f ms per 1 s\n", nSec, p, Rms(Out), ms);
			CHECK(p < 1.2f, "%s demo too loud (peak %.3f)", G.pName, p);
			for (float v : Out)
				if (!std::isfinite(v))
				{
					CHECK(false, "%s demo not finite", G.pName);
					break;
				}
			WriteWav(OutDir + "/" + FileName(g) + ".wav", Out);
		}
	}

	// Přidělení strun, nová nota na téže struně, strum
	void TestAllocation(CGuitarCore& Core)
	{
		printf("[allocation]\n");
		Select(Core, 0); // Dreadnought steel

		// Akord C dur zahraný najednou v náhodném pořadí: pět různých strun
		const int Chord[] = {64, 48, 55, 60, 52};
		for (int n : Chord)
			Msg(Core, 0x90, static_cast<uint8_t>(n), 100);
		Render(Core, 0.1f);
		unsigned nMask = 0;
		printf("     C chord (random order):");
		for (unsigned s = 0; s < 6; ++s)
		{
			const int n = Core.GetStringNote(s);
			if (Core.GetStringFreq(s) > 0.0f)
			{
				printf(" s%u=%d", s + 1, n);
				for (int c : Chord)
					if (c == n)
						nMask |= 1u << s;
			}
		}
		printf("\n");
		unsigned nCount = 0;
		for (unsigned s = 0; s < 6; ++s)
			nCount += (nMask >> s) & 1;
		CHECK(nCount == 5, "C chord uses %u strings instead of 5", nCount);
		for (int n : Chord)
			Msg(Core, 0x80, static_cast<uint8_t>(n));
		Render(Core, 1.0f);

		// Nová nota na téže struně utlumí předchozí
		Select(Core, 0);
		Msg(Core, 0x90, 40, 100);
		Render(Core, 0.3f);
		Msg(Core, 0x90, 42, 100);
		Render(Core, 0.3f);
		CHECK(Core.GetStringNote(0) == 42 && Core.GetActiveStrings() == 1, "same string: note %d, %u strings",
		      Core.GetStringNote(0), Core.GetActiveStrings());
		printf("     E2 then F#2: string 1 plays %d, %u string(s) sounding\n", Core.GetStringNote(0), Core.GetActiveStrings());
		Msg(Core, 0x80, 40);
		Msg(Core, 0x80, 42);

		// Strum 30 ms: časy úderů strun po sobě
		for (int nDir = 0; nDir < 2; ++nDir)
		{
			Select(Core, 0);
			const uint8_t nCC = 4 + static_cast<uint8_t>((30.0f - 3.0f) * 123.0f / 57.0f + 0.5f);
			Msg(Core, 0xB0, 107, nCC);
			const int G[] = {43, 47, 50, 55, 59, 67};
			if (nDir)
			{
				// Úder nahoru: druhý akord do 350 ms po prvním
				for (int n : G)
					Msg(Core, 0x90, static_cast<uint8_t>(n), 100);
				Render(Core, 0.25f);
				for (int n : G)
					Msg(Core, 0x80, static_cast<uint8_t>(n));
			}
			for (int n : G)
				Msg(Core, 0x90, static_cast<uint8_t>(n), 100);
			float Onset[6];
			for (float& t : Onset)
				t = -1.0f;
			// Struny zahrané prvním akordem zní: sledovat změnu noty / začátek znění
			uint32_t Before[6];
			for (unsigned s = 0; s < 6; ++s)
				Before[s] = Core.GetPluckCount(s);
			const unsigned nStep = Rate / 2000;
			for (unsigned k = 0; k < 400; ++k)
			{
				Render(Core, static_cast<float>(nStep) / Rate);
				for (unsigned s = 0; s < 6; ++s)
					if (Onset[s] < 0.0f && Core.GetPluckCount(s) != Before[s])
						Onset[s] = (k + 1) * 0.5f;
			}
			printf("     strum %s (%.1f ms):", nDir ? "up" : "down", Core.GetStrumMs());
			for (unsigned s = 0; s < 6; ++s)
				printf(" %.1f", Onset[s]);
			printf(" ms\n");
			// Dolů: struna s+1 po struně s; nahoru: struna s po struně s+1
			for (unsigned s = 1; s < 6; ++s)
			{
				const float d = nDir ? Onset[s - 1] - Onset[s] : Onset[s] - Onset[s - 1];
				CHECK(std::fabs(d - Core.GetStrumMs()) < 1.5f, "strum %s: string %u after %.1f ms", nDir ? "up" : "down", s + 1, d);
			}
			for (int n : G)
				Msg(Core, 0x80, static_cast<uint8_t>(n));
			Msg(Core, 0xB0, 107, 0);
		}

		// Program change mimo rozsah: modulo počtu kytar typu
		Select(Core, 0);
		const unsigned nCount2 = Core.GetPresetCount();
		Msg(Core, 0xC0, static_cast<uint8_t>(nCount2 + 1));
		CHECK(Core.GetPreset() == 1, "program change %u -> preset %u", nCount2 + 1, Core.GetPreset());
		printf("     program change %u -> preset %u of %u\n", nCount2 + 1, Core.GetPreset(), nCount2);
	}

	// Odezva těl a snímačů (komplexní součet rezonátorů) do CSV
	void DumpResponses(const std::string& OutDir)
	{
		const std::string Path = OutDir + "/guitar_response.csv";
		FILE* f = fopen(Path.c_str(), "w");
		if (!f)
			return;
		fprintf(f, "kind,name,freq,db\n");
		auto H = [](const TBiquad& B, double fr) {
			const std::complex<double> z1 = std::polar(1.0, -2.0 * M_PI * fr / Rate), z2 = z1 * z1;
			const double b0 = B.b0, b1 = B.b1, b2 = B.b2, a1 = B.a1, a2 = B.a2;
			return (b0 + b1 * z1 + b2 * z2) / (1.0 + a1 * z1 + a2 * z2);
		};
		for (unsigned b = 0; b < BodyCount; ++b)
		{
			const TBody& Body = Bodies[b];
			TBiquad F[MaxBodyModes];
			for (unsigned k = 0; k < Body.nModes; ++k)
				F[k].SetBandPass(Body.pModes[k].nFreq, Body.pModes[k].nQ, Rate);
			for (double fr = 20.0; fr < 20000.0; fr *= 1.01)
			{
				std::complex<double> h = 0.0;
				for (unsigned k = 0; k < Body.nModes; ++k)
					h += std::pow(10.0, Body.pModes[k].nGainDb / 20.0) * H(F[k], fr);
				fprintf(f, "body,%s,%.3f,%.4f\n", Body.pName, fr, 20.0 * std::log10(std::abs(h) + 1e-12));
			}
		}
		for (unsigned p = 0; p < PickupModelCount; ++p)
		{
			TBiquad F;
			F.SetLowPass(PickupModels[p].nResFreq, PickupModels[p].nResQ, Rate);
			for (double fr = 20.0; fr < 20000.0; fr *= 1.01)
				fprintf(f, "pickup,%s,%.3f,%.4f\n", PickupModels[p].pName, fr, 20.0 * std::log10(F.Magnitude(static_cast<float>(fr), Rate)));
		}
		fclose(f);
		printf("[response] %s\n", Path.c_str());
	}

	// Zátěž: nejhorší případ - 12strunná s dozvukem a zesilovačem, akordy každých 250 ms
	void TestLoad()
	{
		CGuitarCore Core(Rate);
		Select(Core, 3); // 12-string
		Msg(Core, 0xB0, 91, 40);
		Msg(Core, 0xB0, 112, 127); // zesilovač Clean i u akustické
		Msg(Core, 0xB0, 107, 30);
		const int G[] = {43, 47, 50, 55, 59, 67};
		std::vector<float> Buf(256 * 2);
		double ms = 0.0;
		for (int r = 0; r < 40; ++r)
		{
			for (int n : G)
				Msg(Core, 0x90, static_cast<uint8_t>(n), 100);
			const auto t0 = std::chrono::steady_clock::now();
			for (unsigned k = 0; k < Rate / 4 / 256; ++k)
				Core.Render(Buf.data(), 256);
			ms += std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
			for (int n : G)
				Msg(Core, 0x80, static_cast<uint8_t>(n));
		}
		printf("[load] 12-string + amp + reverb, chords every 250 ms: %.2f ms CPU per 1 s (%.2f %% of one PC core)\n",
		       ms / 10.0, ms / 100.0);
	}
}

int main(int argc, char** argv)
{
	const std::string OutDir = argc > 1 ? argv[1] : ".";
	const bool bQuick = argc > 2 && !strcmp(argv[2], "--quick");

	CGuitarCore Core(Rate);
	if (!Core.IsValid())
	{
		printf("core not valid\n");
		return 1;
	}
	Core.SetPitchBendRange(2);

	double nWorstMs = 0.0;
	for (unsigned g = 0; g < GuitarCount; ++g)
		TestGuitar(Core, g, OutDir, bQuick, nWorstMs);
	TestAllocation(Core);
	DumpResponses(OutDir);
	TestLoad();
	if (!bQuick)
		printf("[demo] worst CPU %.2f ms per 1 s\n", nWorstMs);

	printf(nErrors ? "GUITAR TEST: %d error(s)\n" : "GUITAR TEST: ALL OK\n", nErrors);
	return nErrors ? 1 : 0;
}
