//
// faust_test.cpp
//
// ACRSynth: host test jádra enginu Faust (CFaustCore + generované nástroje) – bez
// Circle, v kontejneru mt32pi-build (tests/faust/build_faust_test.sh).
//
//   faust_test <out dir> [--levels]
//
// - ladění: A4 (nebo A podle transpozice presetu) u laděných presetů, odchylka v centech
//   (autokorelace); zvony a trubicové zvony: spektrální vrchol na hrané notě
// - rozsah: smyčce, flétna, klarinet, kytary od nejnižší noty presetu (kontrabas E1,
//   violoncello C2, kytara E2) – ladění ±20 centů
// - každá varianta × každý preset: akord / tón zní (RMS), bez NaN, špička < 1,5, po
//   uvolnění hlasy doběhnou do ticha
// - legato (mono): druhá nota bez nového náběhu, výška se změní; pitch bend +2 půltóny
// - velocity 40 tišší než 120 (paličky), sustain drží, CC 120 ticho
// - zátěž: µs na 1 s výstupu s polyfonií presetu (+ dozvuk); --levels vypíše RMS pro
//   srovnání nLevel
// - demo <out dir>/faust_demo.wav (každý preset krátká fráze)
//
// Návratový kód 0 = vše OK, 1 = některá kontrola selhala.
//

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#include "synth/faust/faustcore.h"

namespace
{
	constexpr unsigned SampleRate = 48000;
	constexpr double Pi = 3.14159265358979;
	int nFailures = 0;

	void Check(bool bCondition, const char* pFormat, ...) __attribute__((format(printf, 2, 3)));
	void Check(bool bCondition, const char* pFormat, ...)
	{
		char Text[256];
		va_list Args;
		va_start(Args, pFormat);
		vsnprintf(Text, sizeof(Text), pFormat, Args);
		va_end(Args);
		printf("  [%s] %s\n", bCondition ? "OK" : "FAIL", Text);
		if (!bCondition)
			++nFailures;
	}

	uint32_t Msg(uint8_t nStatus, uint8_t nData1, uint8_t nData2 = 0) { return nStatus | (nData1 << 8) | (nData2 << 16); }

	std::vector<float> Render(CFaustCore& Core, double nSeconds)
	{
		std::vector<float> S(static_cast<size_t>(nSeconds * SampleRate) * 2);
		// po nerovnoměrných blocích (jako zvukový ovladač)
		size_t i = 0;
		const size_t Blocks[] = {256, 128, 37, 512};
		for (unsigned b = 0; i < S.size() / 2; ++b)
		{
			const size_t n = std::min(Blocks[b % 4], S.size() / 2 - i);
			Core.Render(&S[i * 2], n);
			i += n;
		}
		return S;
	}

	std::vector<float> Left(const std::vector<float>& S, double nFrom = 0, double nTo = 1e9)
	{
		std::vector<float> L;
		const size_t a = static_cast<size_t>(nFrom * SampleRate), b = std::min(S.size() / 2, static_cast<size_t>(nTo * SampleRate));
		for (size_t i = a; i < b; ++i)
			L.push_back(S[i * 2]);
		return L;
	}

	double Rms(const std::vector<float>& S)
	{
		double n = 0;
		for (float x : S)
			n += x * x;
		return S.empty() ? 0 : std::sqrt(n / S.size());
	}

	double Peak(const std::vector<float>& S, bool* pNaN = nullptr)
	{
		double n = 0;
		for (float x : S)
		{
			if (!std::isfinite(x) && pNaN)
				*pNaN = true;
			n = std::max(n, static_cast<double>(std::fabs(x)));
		}
		return n;
	}

	// Základní frekvence autokorelací (normovanou) v rozsahu fMin..fMax, parabolická interpolace
	double Pitch(const std::vector<float>& S, double fMin, double fMax)
	{
		const int nMinLag = static_cast<int>(SampleRate / fMax), nMaxLag = static_cast<int>(SampleRate / fMin) + 2;
		const int n = static_cast<int>(S.size()) - nMaxLag;
		if (n < 1000)
			return 0;
		std::vector<double> R(nMaxLag + 2, 0.0);
		for (int lag = nMinLag - 1; lag <= nMaxLag + 1; ++lag)
		{
			double a = 0, e0 = 0, e1 = 0;
			for (int i = 0; i < n; ++i)
			{
				a += S[i] * S[i + lag];
				e0 += S[i] * S[i];
				e1 += S[i + lag] * S[i + lag];
			}
			R[lag] = a / std::sqrt(e0 * e1 + 1e-30);
		}
		// první lokální maximum nad 0,9 * globálního (potlačí oktávové chyby)
		double nBest = -1;
		for (int lag = nMinLag; lag <= nMaxLag; ++lag)
			nBest = std::max(nBest, R[lag]);
		for (int lag = nMinLag; lag <= nMaxLag; ++lag)
			if (R[lag] >= 0.9 * nBest && R[lag] >= R[lag - 1] && R[lag] >= R[lag + 1])
			{
				const double y0 = R[lag - 1], y1 = R[lag], y2 = R[lag + 1];
				const double d = (y0 - 2 * y1 + y2) != 0 ? 0.5 * (y0 - y2) / (y0 - 2 * y1 + y2) : 0;
				return SampleRate / (lag + d);
			}
		return 0;
	}

	// Výkon na frekvenci f (Goertzel s Hannovým oknem)
	double Power(const std::vector<float>& S, double f)
	{
		const double w = 2 * Pi * f / SampleRate, c = 2 * std::cos(w);
		double s1 = 0, s2 = 0;
		for (size_t i = 0; i < S.size(); ++i)
		{
			const double win = 0.5 - 0.5 * std::cos(2 * Pi * i / S.size());
			const double s0 = S[i] * win + c * s1 - s2;
			s2 = s1;
			s1 = s0;
		}
		return s1 * s1 + s2 * s2 - c * s1 * s2;
	}

	double Cents(double f, double fRef) { return 1200.0 * std::log2(f / fRef); }

	void WriteWav(const std::string& Path, const std::vector<float>& S)
	{
		FILE* f = fopen(Path.c_str(), "wb");
		if (!f)
			return;
		auto Put32 = [f](uint32_t n) { fwrite(&n, 4, 1, f); };
		auto Put16 = [f](uint16_t n) { fwrite(&n, 2, 1, f); };
		const uint32_t nData = static_cast<uint32_t>(S.size() * 2);
		fwrite("RIFF", 1, 4, f);
		Put32(36 + nData);
		fwrite("WAVEfmt ", 1, 8, f);
		Put32(16);
		Put16(1);
		Put16(2);
		Put32(SampleRate);
		Put32(SampleRate * 4);
		Put16(4);
		Put16(16);
		fwrite("data", 1, 4, f);
		Put32(nData);
		for (float x : S)
		{
			const int16_t n = static_cast<int16_t>(std::max(-1.0f, std::min(x, 1.0f)) * 32767.0f);
			fwrite(&n, 2, 1, f);
		}
		fclose(f);
	}

	bool IsMono(const CFaustCore::TPreset& P) { return P.nPolyphony <= 1; }
	bool IsBell(const CFaustCore::TPreset& P)
	{
		// zvony a nesoudělné alikvoty (zvonkohra): autokorelace by ladění zkreslila
		return P.Model == CFaustCore::TModel::Bells || !strcmp(P.pName, "Tubular bells") || !strcmp(P.pName, "Glockenspiel");
	}

	// Nejnižší nota presetu pro test rozsahu (0 = netestovat)
	int LowNote(const char* pName)
	{
		struct
		{
			const char* pName;
			int nNote;
		} const Low[] = {
			{"Violin solo", 55}, {"Viola", 48}, {"Cello", 36}, {"Double bass", 28}, {"Flute", 59}, {"Flute mellow", 59},
			{"Clarinet", 50}, {"Bass clarinet", 34}, {"Trumpet", 54}, {"Trombone", 40}, {"French horn", 34},
			{"Nylon guitar", 40}, {"Steel guitar", 40}, {"Harp", 24}, {"Marimba", 45},
		};
		for (const auto& L : Low)
			if (!strcmp(L.pName, pName))
				return L.nNote;
		return 0;
	}
}

int main(int argc, char** argv)
{
	const std::string OutDir = argc > 1 ? argv[1] : ".";
	const bool bLevels = argc > 2 && !strcmp(argv[2], "--levels");

	CFaustCore Core(SampleRate);
	if (!Core.Initialize(CFaustCore::MaxVoices))
	{
		printf("Initialize failed\n");
		return 1;
	}
	printf("Faust engine: %u variants\n", CFaustCore::GetVariantCount());

	// --sweep: ladění dechových / žesťových modelů podle noty a tlaku (výběr rozsahů presetů)
	if (argc > 2 && !strcmp(argv[2], "--sweep"))
	{
		const unsigned Variants[] = {1, 3}; // Flute, Brass
		for (unsigned v : Variants)
		{
			Core.SetVariant(v);
			CFaustCore::TPreset P = Core.GetPreset();
			printf("\n%s: cents (0 = nezní) pro tlak 0.0 .. 1.0\n", P.pName);
			for (int nNote = 43; nNote <= 84; nNote += 3)
			{
				printf("  note %2d:", nNote);
				for (int p = 0; p <= 10; p += 2)
				{
					P.Params[CFaustCore::Pressure] = p / 10.0f;
					Core.SetCustomPreset(P);
					Core.ShortMessage(Msg(0x90, static_cast<uint8_t>(nNote), 100));
					auto S = Render(Core, 1.4);
					const double fExp = 440.0 * std::pow(2.0, (nNote - 69) / 12.0);
					const auto L = Left(S, 0.8, 1.4);
					const double f = Rms(L) > 0.002 ? Pitch(L, fExp / 1.6, fExp * 1.6) : 0;
					printf(" %6.0f", f > 0 ? Cents(f, fExp) : 0.0);
					Core.ShortMessage(Msg(0xB0, 120, 0));
				}
				printf("\n");
			}
		}
		return 0;
	}

	// --- Každý preset: ladění, zvuk, ticho po uvolnění, zátěž
	std::vector<float> Demo;
	for (unsigned v = 0; v < CFaustCore::GetVariantCount(); ++v)
	{
		const CFaustCore::TVariant& Variant = CFaustCore::GetVariant(v);
		printf("\n== Variant %u: %s (%u presets)\n", v, Variant.pName, Variant.nPresets);
		for (unsigned p = 0; p < Variant.nPresets; ++p)
		{
			Core.SetVariant(v);
			Core.SetPreset(p);
			const CFaustCore::TPreset& P = Core.GetPreset();
			printf("-- %s\n", P.pName);

			// Ladění: A4 (nota 69), očekávaná výška podle transpozice
			const double fExpected = 440.0 * std::pow(2.0, P.nTranspose / 12.0);
			Core.ShortMessage(Msg(0x90, 69, 100));
			std::vector<float> S = Render(Core, 1.5);
			Core.ShortMessage(Msg(0x80, 69, 0));
			const std::vector<float> Steady = Left(S, IsMono(P) ? 0.7 : 0.15, IsMono(P) ? 1.4 : 0.6);
			if (IsBell(P))
			{
				const double nAt = Power(Steady, fExpected), nBelow = Power(Steady, fExpected * 0.96), nAbove = Power(Steady, fExpected * 1.04);
				if (!strcmp(P.pName, "Tubular bells"))
				{
					// výšku určují módy 4..6: 2f, 3f, 4f (asi)
					const double n2 = Power(Steady, 880.0), n3 = Power(Steady, 1315.0), nOff = Power(Steady, 1100.0);
					Check(n2 > nOff * 10 && n3 > nOff * 10, "%s: partials at 880 and 1315 Hz (2f, 3f of A4)", P.pName);
				}
				else
					Check(nAt > nBelow * 3 && nAt > nAbove * 3, "%s: spectral peak at %.1f Hz (x%.1f vs +-4 %%)", P.pName, fExpected,
					      nAt / std::max(nBelow, nAbove));
			}
			else
			{
				const double f = Pitch(Steady, fExpected / 1.6, fExpected * 1.6);
				const double c = f > 0 ? Cents(f, fExpected) : 9999;
				Check(std::fabs(c) < 20, "%s: A4 -> %.2f Hz (expected %.2f, %+.1f cents)", P.pName, f, fExpected, c);
			}

			// Rozsah: nejnižší nota
			if (const int nLow = LowNote(P.pName))
			{
				Core.SetPreset(p);
				const double fLow = 440.0 * std::pow(2.0, (nLow - 69 + P.nTranspose) / 12.0);
				Core.ShortMessage(Msg(0x90, nLow, 100));
				std::vector<float> L = Render(Core, 1.6);
				Core.ShortMessage(Msg(0x80, nLow, 0));
				const double f = Pitch(Left(L, IsMono(P) ? 0.8 : 0.15, IsMono(P) ? 1.5 : 0.8), fLow / 1.6, fLow * 1.6);
				const double c = f > 0 ? Cents(f, fLow) : 9999;
				Check(std::fabs(c) < 20, "%s: low note %d -> %.2f Hz (expected %.2f, %+.1f cents)", P.pName, nLow, f, fLow, c);
			}

			// Akord / tón: zvuk, NaN, špička, ticho po uvolnění
			Core.SetPreset(p);
			const uint8_t Chord[] = {60, 64, 67};
			const unsigned nNotes = IsMono(P) ? 1 : 3;
			for (unsigned i = 0; i < nNotes; ++i)
				Core.ShortMessage(Msg(0x90, Chord[i], 100));
			std::vector<float> A = Render(Core, 1.0);
			for (unsigned i = 0; i < nNotes; ++i)
				Core.ShortMessage(Msg(0x80, Chord[i], 0));
			std::vector<float> R = Render(Core, 9.0);
			bool bNaN = false;
			const double nRms = Rms(Left(A, 0.1, 1.0)), nPeak = std::max(Peak(A, &bNaN), Peak(R, &bNaN));
			Check(nRms > 0.01 && !bNaN && nPeak < 1.5, "%s: sounds (RMS %.3f, peak %.2f%s)", P.pName, nRms, nPeak, bNaN ? ", NaN" : "");
			Check(Core.GetActiveVoices() == 0, "%s: voices free 9 s after release (%u active)", P.pName, Core.GetActiveVoices());
			if (bLevels)
				printf("  LEVEL %-20s rms %.4f\n", P.pName, nRms);

			// Zátěž: polyfonie presetu (mono = 1 hlas), 1 s výstupu, nejhorší ze 3 běhů
			Core.SetPreset(p);
			const unsigned nPoly = std::min<unsigned>(P.nPolyphony, CFaustCore::MaxVoices);
			for (unsigned i = 0; i < nPoly; ++i)
				Core.ShortMessage(Msg(0x90, static_cast<uint8_t>(48 + i * 5), 100));
			double nMicros = 0;
			for (int run = 0; run < 3; ++run)
			{
				std::vector<float> B(SampleRate * 2);
				const auto t0 = std::chrono::steady_clock::now();
				for (size_t i = 0; i < SampleRate; i += 256)
					Core.Render(&B[i * 2], std::min<size_t>(256, SampleRate - i));
				nMicros = std::max(nMicros, std::chrono::duration<double, std::micro>(std::chrono::steady_clock::now() - t0).count());
			}
			printf("  LOAD %-20s %u voices: %.0f us per 1 s (%.2f %% of one core here)\n", P.pName, nPoly, nMicros, nMicros / 1e4);
			Core.ShortMessage(Msg(0xB0, 120, 0));

			// Demo: krátká fráze (mono: legato C-E-G, poly: arpeggio a akord)
			Core.SetPreset(p);
			if (IsMono(P))
			{
				const uint8_t Notes[] = {60, 64, 67, 72};
				for (unsigned i = 0; i < 4; ++i)
				{
					Core.ShortMessage(Msg(0x90, Notes[i], 100));
					if (i)
						Core.ShortMessage(Msg(0x80, Notes[i - 1], 0));
					auto D = Render(Core, 0.4);
					Demo.insert(Demo.end(), D.begin(), D.end());
				}
				Core.ShortMessage(Msg(0x80, 72, 0));
			}
			else
			{
				const uint8_t Notes[] = {60, 64, 67, 72};
				for (unsigned i = 0; i < 4; ++i)
				{
					Core.ShortMessage(Msg(0x90, Notes[i], 100));
					auto D = Render(Core, 0.2);
					Demo.insert(Demo.end(), D.begin(), D.end());
				}
				for (unsigned i = 0; i < 4; ++i)
					Core.ShortMessage(Msg(0x80, Notes[i], 0));
			}
			auto D = Render(Core, 0.6);
			Demo.insert(Demo.end(), D.begin(), D.end());
			Core.ShortMessage(Msg(0xB0, 120, 0));
		}
	}

	// --- Legato a pitch bend (Violin solo)
	printf("\n== Legato, pitch bend\n");
	Core.SetVariant(0);
	Core.SetPreset(0);
	Core.ShortMessage(Msg(0x90, 69, 100));
	Render(Core, 0.8);
	Core.ShortMessage(Msg(0x90, 72, 100)); // druhá nota přes první
	auto Legato = Render(Core, 1.0);
	const double fLegato = Pitch(Left(Legato, 0.4, 0.9), 400, 700);
	Check(std::fabs(Cents(fLegato, 523.25)) < 20 && Core.GetActiveVoices() == 1, "legato C5 -> %.1f Hz, %u voice", fLegato,
	      Core.GetActiveVoices());
	Core.ShortMessage(Msg(0x80, 72, 0)); // zpět na A4 (držená)
	auto Back = Render(Core, 1.0);
	const double fBack = Pitch(Left(Back, 0.4, 0.9), 300, 600);
	Check(std::fabs(Cents(fBack, 440.0)) < 20, "legato back to held A4 -> %.1f Hz", fBack);
	Core.ShortMessage(Msg(0xE0, 0x7F, 0x7F)); // bend +2 (rozsah 2)
	auto Bend = Render(Core, 1.0);
	const double fBend = Pitch(Left(Bend, 0.4, 0.9), 350, 650);
	Check(std::fabs(Cents(fBend, 493.88)) < 20, "pitch bend +2 -> %.1f Hz (expected 493.9)", fBend);
	Core.ShortMessage(Msg(0xE0, 0x00, 0x40));
	Core.ShortMessage(Msg(0x80, 69, 0));
	Render(Core, 2.0);

	// --- Velocity, sustain, CC 120 (Marimba)
	printf("\n== Velocity, sustain, all sound off\n");
	Core.SetVariant(5);
	Core.SetPreset(4);
	Core.ShortMessage(Msg(0x90, 60, 40));
	const double nSoft = Rms(Left(Render(Core, 0.5)));
	Core.ShortMessage(Msg(0x80, 60, 0));
	Render(Core, 3.0);
	Core.ShortMessage(Msg(0x90, 60, 120));
	const double nLoud = Rms(Left(Render(Core, 0.5)));
	Core.ShortMessage(Msg(0x80, 60, 0));
	Check(nSoft < nLoud * 0.6, "velocity 40 quieter than 120 (RMS %.4f vs %.4f)", nSoft, nLoud);
	Render(Core, 3.0);

	Core.SetVariant(6); // Nylon guitar: sustain drží, bez pedálu tlumí
	Core.SetPreset(0);
	Core.ShortMessage(Msg(0xB0, 64, 127));
	Core.ShortMessage(Msg(0x90, 52, 100));
	Render(Core, 0.2);
	Core.ShortMessage(Msg(0x80, 52, 0));
	const double nHeld = Rms(Left(Render(Core, 1.0), 0.5, 1.0));
	Core.ShortMessage(Msg(0xB0, 64, 0));
	const double nDamped = Rms(Left(Render(Core, 1.5), 1.0, 1.5));
	Check(nHeld > 0.005 && nDamped < nHeld * 0.1, "sustain holds (RMS %.4f), pedal up damps (%.5f)", nHeld, nDamped);
	Core.ShortMessage(Msg(0x90, 52, 100));
	Render(Core, 0.3);
	Core.ShortMessage(Msg(0xB0, 120, 0));
	const double nOff = Peak(Render(Core, 0.1));
	Check(nOff < 1e-4 && Core.GetActiveVoices() == 0, "CC 120 silences at once (peak %.6f)", nOff);

	// --- Celková zátěž: 8 hlasů nejdražšího modelu (Carillon)
	WriteWav(OutDir + "/faust_demo.wav", Demo);
	printf("\nDemo %s/faust_demo.wav (%.0f s)\n", OutDir.c_str(), Demo.size() / 2.0 / SampleRate);
	printf("\n%s: %d failure(s)\n", nFailures ? "FAILED" : "PASSED", nFailures);
	return nFailures ? 1 : 0;
}
