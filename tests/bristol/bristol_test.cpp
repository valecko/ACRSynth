//
// bristol_test.cpp
//
// ACRSynth: host test jádra enginu Bristol (CBristolCore) – bez Circle, v kontejneru
// mt32pi-build (tests/bristol/build_bristol_test.sh).
//
//   bristol_test <out dir> [hlasy]
//
// - start: 6 emulací, paměti z Bristolu, po Initialize už žádná alokace
// - každá varianta × každý preset: nota A4 zní (RMS), bez NaN, po uvolnění ticho,
//   výška (YIN, glide 0, detune 0) vůči A = 440 Hz v rámci oktáv (presety mají různé
//   transpozice): nejlepší preset < 5 centů, medián < 100 centů
// - pitch bend +2 půltóny (Minimoog), knob cutoff mění spektrum, CC 7 hlasitost
// - úroveň akordu (vyrovnání zisku variant) a zátěž: CPU µs na 1 s zvuku se všemi
//   hlasy (polyfonní varianty) / 1 hlasem (mono)
// - WAV každé varianty <out dir>/bristol_<varianta>.wav (prvních 8 presetů)
//
// Návratový kód 0 = vše OK, 1 = některá kontrola selhala.
//

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

#include "synth/bristol/bristolcore.h"

namespace
{
	constexpr unsigned SampleRate = 48000;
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

	void Render(CBristolCore& Core, double nSeconds, std::vector<float>& Stereo)
	{
		const size_t nFrames = static_cast<size_t>(nSeconds * SampleRate);
		const size_t nOld = Stereo.size();
		Stereo.resize(nOld + nFrames * 2);
		// Po kouscích různé délky jako audio ovladač
		size_t nDone = 0;
		while (nDone < nFrames)
		{
			const size_t nCount = std::min<size_t>(nFrames - nDone, 100 + (nDone % 7) * 37);
			Core.Render(&Stereo[nOld + nDone * 2], nCount);
			nDone += nCount;
		}
	}

	std::vector<float> Left(const std::vector<float>& Stereo, size_t nStart, size_t nEnd)
	{
		std::vector<float> S;
		for (size_t i = nStart; i < nEnd && i * 2 < Stereo.size(); ++i)
			S.push_back(Stereo[i * 2]);
		return S;
	}

	double Rms(const std::vector<float>& S)
	{
		double n = 0;
		for (float x : S)
			n += x * x;
		return S.empty() ? 0.0 : std::sqrt(n / S.size());
	}

	double Peak(const std::vector<float>& S)
	{
		double n = 0;
		for (float x : S)
			n = std::max(n, static_cast<double>(std::fabs(x)));
		return n;
	}

	bool HasNaN(const std::vector<float>& S)
	{
		for (float x : S)
			if (!std::isfinite(x))
				return true;
		return false;
	}

	double Db(double nRatio) { return 20.0 * std::log10(std::max(nRatio, 1e-12)); }

	// Základní frekvence (YIN, de Cheveigné & Kawahara), 0 = nenalezena
	double Yin(const std::vector<float>& S, double nMinHz = 40.0, double nMaxHz = 2500.0)
	{
		const size_t nMaxLag = static_cast<size_t>(SampleRate / nMinHz);
		const size_t nMinLag = static_cast<size_t>(SampleRate / nMaxHz);
		const size_t nWindow = 2048;
		if (S.size() < nWindow + nMaxLag + 2)
			return 0.0;
		std::vector<double> d(nMaxLag + 2, 0.0), dn(nMaxLag + 2, 1.0);
		for (size_t tau = 1; tau <= nMaxLag + 1; ++tau)
		{
			double n = 0;
			for (size_t i = 0; i < nWindow; ++i)
			{
				const double x = S[i] - S[i + tau];
				n += x * x;
			}
			d[tau] = n;
		}
		double nSum = 0;
		for (size_t tau = 1; tau <= nMaxLag + 1; ++tau)
		{
			nSum += d[tau];
			dn[tau] = nSum > 0 ? d[tau] * tau / nSum : 1.0;
		}
		for (size_t tau = std::max<size_t>(nMinLag, 2); tau <= nMaxLag; ++tau)
			if (dn[tau] < 0.15 && dn[tau] <= dn[tau + 1])
			{
				// parabolická interpolace minima
				const double a = dn[tau - 1], b = dn[tau], c = dn[tau + 1];
				const double nDen = a - 2 * b + c;
				const double nShift = nDen != 0 ? 0.5 * (a - c) / nDen : 0.0;
				return SampleRate / (tau + nShift);
			}
		return 0.0;
	}

	// Odchylka v centech od nejbližšího A (440 · 2^k)
	double CentsFromA(double f)
	{
		const double c = 1200.0 * std::log2(f / 440.0);
		return c - 1200.0 * std::round(c / 1200.0);
	}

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

	double Median(std::vector<double> v)
	{
		if (v.empty())
			return 0.0;
		std::sort(v.begin(), v.end());
		return v[v.size() / 2];
	}
}

int main(int argc, char** argv)
{
	const std::string OutDir = argc > 1 ? argv[1] : ".";
	const unsigned nPolyVoices = argc > 2 ? static_cast<unsigned>(atoi(argv[2])) : 8;
	// BRISTOL_VERBOSE=1: úroveň a výška každého presetu
	const bool bVerbose = getenv("BRISTOL_VERBOSE") != nullptr;

	printf("Bristol host test (%u Hz, %u poly voices)\n", SampleRate, nPolyVoices);
	CBristolCore Core(SampleRate);
	const auto tInit = std::chrono::steady_clock::now();
	const bool bInit = Core.Initialize(nPolyVoices);
	const double nInitMs = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - tInit).count();
	Check(bInit, "Initialize (%.0f ms, %lu B allocated)", nInitMs, Core.GetAllocatedBytes());
	if (!bInit)
		return 1;
	const unsigned long nAllocated = Core.GetAllocatedBytes();
	// Přesné ladění pro měření výšky (výchozí drift Bristolu je náhodný)
	Core.SetDetune(0);

	for (unsigned v = 0; v < Core.GetVariantCount(); ++v)
	{
		const bool bVariant = Core.SetVariant(v);
		Check(bVariant, "variant %u %s: %u presets, %u voices", v, CBristolCore::GetVariantName(v), Core.GetPresetCount(),
		      Core.GetVoices(v));

		// Každý preset: A4 1 s, uvolnění 1,5 s
		std::vector<double> Cents, Levels;
		unsigned nSilent = 0, nNaN = 0, nTail = 0, nNoPitch = 0;
		double nMaxPeak = 0;
		std::string Silent, Tails;
		for (unsigned p = 0; p < Core.GetPresetCount(); ++p)
		{
			Core.SetPreset(p);
			char Name[32];
			Core.GetPresetName(Name, sizeof(Name));
			std::vector<float> S;
			// glide 0 (knob CC 5): výška bez portamenta z předchozí noty
			Core.ShortMessage(Msg(0xB0, 5, 0));
			Core.ShortMessage(Msg(0x90, 69, 100));
			Render(Core, 1.0, S);
			Core.ShortMessage(Msg(0x80, 69, 64));
			Render(Core, 1.5, S);
			Core.AllNotesOff();
			Render(Core, 0.3, S);

			const std::vector<float> Body = Left(S, 0, SampleRate);
			const std::vector<float> Tail = Left(S, SampleRate * 23 / 10, SampleRate * 25 / 10);
			const double nRms = Rms(Body);
			if (bVerbose)
				printf("    %-12s peak %6.1f dB RMS %6.1f dB f %.1f Hz\n", Name, Db(Peak(Body)), Db(nRms),
				       Yin(Left(S, SampleRate / 2, SampleRate / 2 + 4096)));
			nMaxPeak = std::max(nMaxPeak, Peak(S));
			if (HasNaN(S))
				++nNaN;
			// ticho = špička noty pod -80 dB (perkusivní presety mají krátkou notu)
			if (Peak(Body) < 1e-4)
			{
				++nSilent;
				Silent += std::string(" ") + Name;
				continue;
			}
			Levels.push_back(nRms);
			if (Rms(Tail) > 1e-3)
			{
				++nTail;
				Tails += std::string(" ") + Name;
			}
			// výška po doznění glide / náběhu (0,5 s), detune 0
			const double f = Yin(Left(S, SampleRate / 2, SampleRate / 2 + 4096));
			if (f > 0)
				Cents.push_back(std::fabs(CentsFromA(f)));
			else
				++nNoPitch;
		}
		Check(nNaN == 0, "%s: no NaN/inf", CBristolCore::GetVariantName(v));
		Check(nSilent * 5 <= Core.GetPresetCount(), "%s: %u silent presets (max 20 %%)%s", CBristolCore::GetVariantName(v), nSilent,
		      Silent.c_str());
		printf("    still sounding 1.3 s after note off (> -60 dB, long release):%s\n", nTail ? Tails.c_str() : " none");
		Check(nMaxPeak < 3.0, "%s: peak %.2f (before limiter, < 3)", CBristolCore::GetVariantName(v), nMaxPeak);
		// Ladění enginu: aspoň jeden preset přesně (knoby VCO v pamětech nejsou vždy na
		// středu – Odyssey, Voyager), medián presetů do 100 centů (hrubá kontrola: Odyssey
		// má jen 7 presetů a modulaci výšky S/H ze šumu, medián kolísá 33–88 centů)
		const double nMedianCents = Median(Cents);
		const double nBestCents = Cents.empty() ? 1e9 : *std::min_element(Cents.begin(), Cents.end());
		Check(!Cents.empty() && nBestCents < 5.0 && nMedianCents < 100.0,
		      "%s: A4 pitch best |%.1f|, median |%.1f| cents from A (%zu presets, %u without pitch)",
		      CBristolCore::GetVariantName(v), nBestCents, nMedianCents, Cents.size(), nNoPitch);
		printf("    note RMS: median %.1f dB, min %.1f dB, max %.1f dB\n", Db(Median(Levels)),
		       Levels.empty() ? 0.0 : Db(*std::min_element(Levels.begin(), Levels.end())),
		       Levels.empty() ? 0.0 : Db(*std::max_element(Levels.begin(), Levels.end())));

		// Akord (poly) / nota (mono) presetu 0: úroveň pro vyrovnání zisku variant
		Core.SetPreset(0);
		const unsigned nVoices = Core.GetVoices(v);
		const uint8_t Chord[] = {48, 55, 60, 64, 67, 72, 76, 79, 84, 88, 91, 96, 52, 59, 62, 71};
		std::vector<float> C;
		for (unsigned i = 0; i < std::min(nVoices, 4u); ++i)
			Core.ShortMessage(Msg(0x90, Chord[i], 110));
		Render(Core, 1.0, C);
		Core.AllNotesOff();
		Render(Core, 1.0, C);
		const std::vector<float> CL = Left(C, SampleRate / 5, SampleRate);
		printf("    chord (%u notes) preset 0: RMS %.1f dB, peak %.2f\n", std::min(nVoices, 4u), Db(Rms(CL)), Peak(C));

		// Zátěž: všechny hlasy, minimum ze 3 opakování
		double nBest = 1e9;
		for (unsigned r = 0; r < 3; ++r)
		{
			for (unsigned i = 0; i < nVoices; ++i)
				Core.ShortMessage(Msg(0x90, Chord[i % 16], 100));
			std::vector<float> L;
			L.reserve(SampleRate * 2);
			const auto t0 = std::chrono::steady_clock::now();
			Render(Core, 1.0, L);
			const double us = std::chrono::duration<double, std::micro>(std::chrono::steady_clock::now() - t0).count();
			nBest = std::min(nBest, us);
			Core.AllNotesOff();
			std::vector<float> R;
			Render(Core, 0.5, R);
		}
		printf("    LOAD %s: %u voices %.0f us per 1 s (%.1f us/voice)\n", CBristolCore::GetVariantName(v), nVoices, nBest,
		       nBest / nVoices);

		// WAV: prvních 8 presetů, každý fráze + akord
		std::vector<float> W;
		for (unsigned p = 0; p < std::min(8u, Core.GetPresetCount()); ++p)
		{
			Core.SetPreset(p);
			const uint8_t Phrase[] = {57, 60, 64, 69};
			for (uint8_t n : Phrase)
			{
				Core.ShortMessage(Msg(0x90, n, 100));
				Render(Core, 0.25, W);
				Core.ShortMessage(Msg(0x80, n, 64));
			}
			for (unsigned i = 0; i < std::min(nVoices, 3u); ++i)
				Core.ShortMessage(Msg(0x90, static_cast<uint8_t>(57 + i * 4), 100));
			Render(Core, 1.0, W);
			Core.AllNotesOff();
			Render(Core, 0.6, W);
		}
		std::string File = CBristolCore::GetVariantName(v);
		for (char& c : File)
			if (c == ' ' || c == '-')
				c = '_';
		WriteWav(OutDir + "/bristol_" + File + ".wav", W);
	}

	// Pitch bend +2 půltóny, cutoff knob a hlasitost (Minimoog, preset 1 = Mini 1)
	{
		Core.SetVariant(0);
		Core.SetPreset(1);
		std::vector<float> A, B;
		Core.ShortMessage(Msg(0x90, 69, 100));
		Render(Core, 0.5, A);
		const double f0 = Yin(Left(A, SampleRate / 4, SampleRate / 4 + 4096));
		Core.ShortMessage(Msg(0xE0, 0x7F, 0x7F));
		Render(Core, 0.5, B);
		const double f1 = Yin(Left(B, SampleRate / 4, SampleRate / 4 + 4096));
		Core.ShortMessage(Msg(0xE0, 0x00, 0x40));
		const double nBend = f0 > 0 && f1 > 0 ? 1200.0 * std::log2(f1 / f0) : 0.0;
		Check(std::fabs(nBend - 200.0) < 15.0, "pitch bend max = %+.1f cents (+200)", nBend);

		std::vector<float> Lo, Hi;
		Core.ShortMessage(Msg(0xB0, 74, 10));
		Render(Core, 0.5, Lo);
		Core.ShortMessage(Msg(0xB0, 74, 120));
		Render(Core, 0.5, Hi);
		const double nLo = Rms(Left(Lo, SampleRate / 4, SampleRate / 2));
		const double nHi = Rms(Left(Hi, SampleRate / 4, SampleRate / 2));
		Check(nHi > nLo * 1.2, "cutoff knob (CC 74) 10 -> 120: RMS %.1f -> %.1f dB", Db(nLo), Db(nHi));

		std::vector<float> Q;
		Core.ShortMessage(Msg(0xB0, 7, 32));
		Render(Core, 0.5, Q);
		const double nQuiet = Rms(Left(Q, SampleRate / 4, SampleRate / 2));
		Check(nQuiet < nHi * 0.5, "CC 7 = 32 quieter: %.1f dB vs %.1f dB", Db(nQuiet), Db(nHi));
		Core.ShortMessage(Msg(0xB0, 7, 100));
		Core.ShortMessage(Msg(0x80, 69, 64));
		Core.AllNotesOff();
		Core.SetPreset(0);
	}

	// Přepínání variant během hraní (zámek / seznamy hlasů)
	{
		std::vector<float> S;
		for (unsigned r = 0; r < 3 * Core.GetVariantCount(); ++r)
		{
			Core.ShortMessage(Msg(0x90, 60 + r, 100));
			Render(Core, 0.05, S);
			Core.SetVariant(r % Core.GetVariantCount());
			Render(Core, 0.05, S);
		}
		Check(!HasNaN(S), "variant switching while playing");
		Core.AllNotesOff();
	}

	Check(Core.GetAllocatedBytes() == nAllocated, "no allocation after Initialize (%lu -> %lu B)", nAllocated,
	      Core.GetAllocatedBytes());

	printf(nFailures ? "FAILED: %d\n" : "ALL OK\n", nFailures);
	return nFailures ? 1 : 0;
}
