//
// solina_wav_test.cpp
//
// ACRSynth: host test of the Solina engine (CSolinaCore + PicoFaceSM DSP),
// without Circle. Měří ladění A4, polyfonii, crescendo / sustain, pohyb spektra
// ensemble v čase, šíři sterea variant, úrovně presetů, NaN / clipping a zátěž;
// zapisuje ukázkové WAVy.
//   solina_wav_test <výstupní složka>
//
// This file is part of ACRSynth (mt32-pi fork), GPLv3+.
//

#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#include "synth/solina/solinacore.h"

namespace
{
	constexpr unsigned Rate = 48000;
	int Failures = 0;

	void Check(bool bOk, const char* pWhat)
	{
		printf("  [%s] %s\n", bOk ? "OK" : "FAIL", pWhat);
		if (!bOk)
			++Failures;
	}

	uint32_t Msg(uint8_t s, uint8_t d1, uint8_t d2 = 0) { return s | (d1 << 8) | (d2 << 16); }
	void NoteOn(CSolinaCore& c, uint8_t n) { c.ShortMessage(Msg(0x90, n, 100)); }
	void NoteOff(CSolinaCore& c, uint8_t n) { c.ShortMessage(Msg(0x80, n, 0)); }
	void CC(CSolinaCore& c, uint8_t n, uint8_t v) { c.ShortMessage(Msg(0xB0, n, v)); }

	std::vector<float> Render(CSolinaCore& c, double nSeconds)
	{
		std::vector<float> Buf(static_cast<size_t>(nSeconds * Rate) * 2);
		c.Render(Buf.data(), Buf.size() / 2);
		return Buf;
	}

	void WriteWav(const std::string& Path, const std::vector<float>& Buf)
	{
		FILE* f = fopen(Path.c_str(), "wb");
		if (!f)
			return;
		const uint32_t nData = Buf.size() * 2, nRate = Rate, nByteRate = Rate * 4;
		const uint16_t nFmt = 1, nCh = 2, nAlign = 4, nBits = 16;
		const uint32_t nRiff = 36 + nData, nFmtLen = 16;
		fwrite("RIFF", 1, 4, f); fwrite(&nRiff, 4, 1, f); fwrite("WAVEfmt ", 1, 8, f);
		fwrite(&nFmtLen, 4, 1, f); fwrite(&nFmt, 2, 1, f); fwrite(&nCh, 2, 1, f);
		fwrite(&nRate, 4, 1, f); fwrite(&nByteRate, 4, 1, f); fwrite(&nAlign, 2, 1, f);
		fwrite(&nBits, 2, 1, f); fwrite("data", 1, 4, f); fwrite(&nData, 4, 1, f);
		for (float x : Buf)
		{
			x = x > 1.0f ? 1.0f : (x < -1.0f ? -1.0f : x);
			const int16_t s = static_cast<int16_t>(x * 32767.0f);
			fwrite(&s, 2, 1, f);
		}
		fclose(f);
	}

	struct TStats { float Peak; double RmsDb; bool bFinite; };

	TStats Stats(const std::vector<float>& Buf, size_t nFrom = 0, size_t nTo = 0)
	{
		if (!nTo) nTo = Buf.size() / 2;
		TStats S = {0.0f, 0.0, true};
		double nSum = 0.0;
		for (size_t i = nFrom * 2; i < nTo * 2; ++i)
		{
			if (!std::isfinite(Buf[i])) S.bFinite = false;
			S.Peak = std::fmax(S.Peak, std::fabs(Buf[i]));
			nSum += Buf[i] * Buf[i];
		}
		S.RmsDb = 10.0 * std::log10(nSum / ((nTo - nFrom) * 2) + 1e-20);
		return S;
	}

	// Mono (L+R)/2 úseku
	std::vector<double> Mono(const std::vector<float>& Buf, size_t nFrom, size_t nTo)
	{
		std::vector<double> M;
		for (size_t i = nFrom; i < nTo; ++i)
			M.push_back(0.5 * (Buf[i * 2] + Buf[i * 2 + 1]));
		return M;
	}

	// Kmitočet z autokorelace (nejlepší perioda v rozsahu, parabolické zpřesnění)
	double PitchHz(const std::vector<double>& x, double nMinHz, double nMaxHz)
	{
		const int nMinLag = static_cast<int>(Rate / nMaxHz), nMaxLag = static_cast<int>(Rate / nMinHz) + 1;
		const size_t n = x.size() - nMaxLag - 1;
		std::vector<double> r(nMaxLag + 2, 0.0);
		for (int lag = nMinLag - 1; lag <= nMaxLag + 1; ++lag)
		{
			double s = 0.0;
			for (size_t i = 0; i < n; ++i)
				s += x[i] * x[i + lag];
			r[lag] = s;
		}
		int nBest = nMinLag;
		for (int lag = nMinLag; lag <= nMaxLag; ++lag)
			if (r[lag] > r[nBest])
				nBest = lag;

		// Zpřesnění: maximum autokorelace kolem 20 period (chyba interpolace / 20)
		constexpr int Periods = 20;
		const int nCenter = nBest * Periods;
		const size_t m = x.size() - nCenter - Periods - 2;
		auto Corr = [&](int lag) {
			double s = 0.0;
			for (size_t i = 0; i < m; ++i)
				s += x[i] * x[i + lag];
			return s;
		};
		int nFine = nCenter;
		double nFineVal = Corr(nCenter);
		for (int lag = nCenter - Periods; lag <= nCenter + Periods; ++lag)
		{
			const double v = Corr(lag);
			if (v > nFineVal) { nFineVal = v; nFine = lag; }
		}
		const double a = Corr(nFine - 1), b = nFineVal, c = Corr(nFine + 1);
		const double d = 0.5 * (a - c) / (a - 2 * b + c);
		return Rate * Periods / (nFine + d);
	}

	// Okamžitý RMS (okno 10 ms) jako obálka
	std::vector<double> Envelope(const std::vector<float>& Buf)
	{
		const size_t nWin = Rate / 100;
		std::vector<double> E;
		for (size_t i = 0; i + nWin <= Buf.size() / 2; i += nWin)
		{
			double s = 0.0;
			for (size_t j = i; j < i + nWin; ++j)
				s += Buf[j * 2] * Buf[j * 2];
			E.push_back(std::sqrt(s / nWin));
		}
		return E;
	}

	// Energie pásma 1-4 kHz (Goertzel přes několik kmitočtů) v rámcích 50 ms;
	// vrací směrodatnou odchylku v dB (pohyb spektra v čase)
	double SpectralMotionDb(const std::vector<float>& Buf, size_t nFrom)
	{
		const size_t nFrame = Rate / 20;
		std::vector<double> Bands;
		for (size_t i = nFrom; i + nFrame <= Buf.size() / 2; i += nFrame)
		{
			double nEnergy = 0.0;
			for (double f = 1000.0; f <= 4000.0; f += 125.0)
			{
				const double w = 2.0 * M_PI * f / Rate, k = 2.0 * std::cos(w);
				double s1 = 0.0, s2 = 0.0;
				for (size_t j = i; j < i + nFrame; ++j)
				{
					const double s0 = Buf[j * 2] + k * s1 - s2;
					s2 = s1;
					s1 = s0;
				}
				nEnergy += s1 * s1 + s2 * s2 - k * s1 * s2;
			}
			Bands.push_back(10.0 * std::log10(nEnergy + 1e-20));
		}
		double nMean = 0.0, nVar = 0.0;
		for (double b : Bands) nMean += b;
		nMean /= Bands.size();
		for (double b : Bands) nVar += (b - nMean) * (b - nMean);
		return std::sqrt(nVar / Bands.size());
	}

	double Correlation(const std::vector<float>& Buf, size_t nFrom)
	{
		double lr = 0.0, ll = 0.0, rr = 0.0;
		for (size_t i = nFrom; i < Buf.size() / 2; ++i)
		{
			lr += Buf[i * 2] * Buf[i * 2 + 1];
			ll += Buf[i * 2] * Buf[i * 2];
			rr += Buf[i * 2 + 1] * Buf[i * 2 + 1];
		}
		return lr / std::sqrt(ll * rr + 1e-30);
	}

	const uint8_t Chord[] = {48, 55, 60, 64, 67, 72};
}

int main(int argc, char** argv)
{
	const std::string Out = argc > 1 ? argv[1] : ".";

	// --- 1. Ladění: A4 na registru Viola (8'), ensemble vypnutý, mono ---
	printf("Tuning\n");
	{
		CSolinaCore c(Rate);
		c.SetVariant(3);
		c.SetPreset(1); // Viola+Violin
		CC(c, 105, 0);  // jen Viola 8'
		CC(c, 93, 0);   // ensemble vypnutý
		NoteOn(c, 69);
		auto Buf = Render(c, 1.5);
		const double nHz = PitchHz(Mono(Buf, Rate / 2, Rate * 3 / 2), 300.0, 600.0);
		printf("  A4 = %.3f Hz\n", nHz);
		Check(std::fabs(nHz - 440.0) < 0.05, "A4 = 440 Hz +-0.05");

		c.ShortMessage(Msg(0xE0, 0x7F, 0x7F)); // ohyb nahoru = +2 půltóny
		Buf = Render(c, 1.0);
		const double nBend = PitchHz(Mono(Buf, Rate / 4, Rate), 300.0, 600.0);
		printf("  A4 + bend max = %.3f Hz (B4 = 493.88)\n", nBend);
		Check(std::fabs(nBend - 493.88 * 16383.0 / 16384.0) < 0.6, "pitch bend +2 semitones");

		CSolinaCore v(Rate);
		v.SetVariant(3);
		v.SetPreset(0); // Violin = 4'
		CC(v, 93, 0);
		NoteOn(v, 69);
		Buf = Render(v, 1.5);
		const double nViolin = PitchHz(Mono(Buf, Rate / 2, Rate * 3 / 2), 600.0, 1200.0);
		printf("  Violin 4' A4 = %.3f Hz\n", nViolin);
		Check(std::fabs(nViolin - 880.0) < 0.1, "Violin 4' sounds an octave up (880 Hz)");
	}

	// --- 2. Polyfonie: všech 49 kláves C2-C6 ---
	printf("Polyphony\n");
	for (unsigned nVariant = 0; nVariant < CSolinaCore::Variants; ++nVariant)
	{
		CSolinaCore c(Rate);
		c.SetVariant(nVariant);
		c.SetPreset(2); // Full Strings
		for (uint8_t n = 36; n <= 84; ++n)
			NoteOn(c, n);
		auto Buf = Render(c, 2.0);
		const TStats S = Stats(Buf);
		printf("  %-15s 49 keys: active %u, peak %.3f, RMS %.1f dBFS\n", CSolinaCore::GetVariantName(nVariant),
		       c.GetActiveKeys(), S.Peak, S.RmsDb);
		Check(c.GetActiveKeys() == 49 && S.bFinite && S.Peak <= 1.0f, "49 keys sound, finite, peak <= 1");
		if (nVariant == 0)
			WriteWav(Out + "/solina_49keys.wav", Buf);
	}

	// --- 3. Crescendo (náběh) a Sustain (doznění) ---
	printf("Crescendo / sustain\n");
	{
		double nAttack[2], nRelease[2];
		for (int i = 0; i < 2; ++i)
		{
			CSolinaCore c(Rate);
			c.SetVariant(3);
			c.SetPreset(1);
			CC(c, 93, 0);
			CC(c, 73, i ? 127 : 0);  // crescendo krátké / dlouhé (5 ms / 1,5 s)
			CC(c, 72, i ? 100 : 0);  // sustain krátký / dlouhý
			NoteOn(c, 60);
			auto Buf = Render(c, 3.0);
			auto E = Envelope(Buf);
			const double nTop = E.back();
			size_t k = 0;
			while (k < E.size() && E[k] < 0.9 * nTop) ++k;
			nAttack[i] = k * 0.01;
			NoteOff(c, 60);
			Buf = Render(c, 4.0);
			E = Envelope(Buf);
			k = 0;
			while (k < E.size() && E[k] > nTop * 0.01) ++k; // -40 dB
			nRelease[i] = k * 0.01;
			Check(Stats(Buf).bFinite, "finite");
			if (i == 0)
				Check(c.GetActiveKeys() == 0, "keys retired after release");
		}
		printf("  attack 90%%: CC73=0 %.2f s, CC73=127 %.2f s\n", nAttack[0], nAttack[1]);
		printf("  release -40 dB: CC72=0 %.2f s, CC72=100 %.2f s\n", nRelease[0], nRelease[1]);
		Check(nAttack[0] < 0.05 && nAttack[1] > 0.5, "crescendo short < 50 ms, long > 0.5 s");
		Check(nRelease[0] < 0.15 && nRelease[1] > 0.8, "sustain short < 150 ms, long > 0.8 s");
	}

	// --- 4. Ensemble: pohyb spektra v čase a stereo ---
	printf("Ensemble\n");
	{
		double nMotion[2];
		for (int i = 0; i < 2; ++i)
		{
			CSolinaCore c(Rate);
			c.SetPreset(1);
			if (!i) CC(c, 93, 0);
			NoteOn(c, 60);
			auto Buf = Render(c, 4.0);
			nMotion[i] = SpectralMotionDb(Buf, Rate);
			if (i) WriteWav(Out + "/solina_ensemble_note.wav", Buf);
		}
		printf("  1-4 kHz band std over time: ensemble off %.2f dB, on %.2f dB\n", nMotion[0], nMotion[1]);
		Check(nMotion[1] > nMotion[0] + 1.0, "ensemble moves the spectrum in time");

		for (unsigned nVariant = 0; nVariant < CSolinaCore::Variants; ++nVariant)
		{
			CSolinaCore c(Rate);
			c.SetVariant(nVariant);
			c.SetPreset(1);
			for (uint8_t n : Chord) NoteOn(c, n);
			auto Buf = Render(c, 3.0);
			const double nCorr = Correlation(Buf, Rate);
			printf("  %-15s L/R correlation %.2f, motion %.2f dB\n", CSolinaCore::GetVariantName(nVariant), nCorr,
			       SpectralMotionDb(Buf, Rate));
			if (nVariant == 3)
				Check(nCorr > 0.999, "Mono 1974 is mono");
			else
				Check(nCorr < 0.9, "stereo ensemble");
			WriteWav(Out + "/solina_variant" + std::to_string(nVariant) + ".wav", Buf);
		}
	}

	// --- 5. Presety: úroveň akordu, NaN, clipping; knoby a táhla ---
	printf("Presets (chord C3-C5)\n");
	{
		for (unsigned p = 0; p < CSolinaCore::Presets; ++p)
		{
			CSolinaCore c(Rate);
			c.SetPreset(p);
			for (uint8_t n : Chord) NoteOn(c, n);
			auto Buf = Render(c, 2.5);
			const TStats S = Stats(Buf, Rate);
			printf("  %2u %-14s peak %.3f, RMS %6.1f dBFS\n", p + 1, CSolinaCore::GetPresetName(p), S.Peak, S.RmsDb);
			Check(S.bFinite && S.Peak < 1.0f && S.RmsDb > -40.0, "audible, finite, no clipping");
		}

		// Všechny knoby a táhla na maximu (nejhorší případ), 49 kláves
		CSolinaCore c(Rate);
		c.SetPreset(2);
		const uint8_t Ccs[] = {73, 72, 93, 76, 92, 77, 94, 74, 95, 102, 103, 104, 105, 106, 107, 108, 11, 7};
		for (uint8_t n : Ccs) CC(c, n, 127);
		for (uint8_t n = 36; n <= 84; ++n) NoteOn(c, n);
		auto Buf = Render(c, 2.0);
		const TStats S = Stats(Buf);
		printf("  all controls max, 49 keys: peak %.3f, RMS %.1f dBFS\n", S.Peak, S.RmsDb);
		Check(S.bFinite && S.Peak <= 1.0f, "worst case finite, <= 1");

		// Program change vybere preset, CC 120 / AllSoundOff ztiší
		c.ShortMessage(Msg(0xC0, 4));
		Check(c.GetPreset() == 4, "program change 5 -> Brass");
		c.AllSoundOff();
		Buf = Render(c, 0.2);
		Check(Stats(Buf, Rate / 10).Peak < 1e-3f, "AllSoundOff silences");
	}

	// --- 6. Ukázka: Full Strings, akordy ---
	{
		CSolinaCore c(Rate);
		c.SetPreset(2);
		std::vector<float> All;
		const uint8_t Prog[4][4] = {{48, 60, 64, 67}, {45, 57, 60, 64}, {41, 57, 60, 65}, {43, 55, 59, 62}};
		for (const auto& Ch : Prog)
		{
			for (uint8_t n : Ch) NoteOn(c, n);
			auto B = Render(c, 1.6);
			All.insert(All.end(), B.begin(), B.end());
			for (uint8_t n : Ch) NoteOff(c, n);
		}
		auto B = Render(c, 2.0);
		All.insert(All.end(), B.begin(), B.end());
		WriteWav(Out + "/solina_demo_strings.wav", All);
	}

	// --- 7. Zátěž ---
	printf("Load\n");
	for (unsigned nKeys : {10u, 49u})
	{
		CSolinaCore c(Rate);
		c.SetVariant(2); // s phaserem = nejdražší
		c.SetPreset(5);  // Strings+Brass: 3 registry
		CC(c, 102, 127); CC(c, 103, 127); CC(c, 107, 127); // + bas a horn = všech 6
		for (unsigned i = 0; i < nKeys; ++i) NoteOn(c, 36 + i);
		std::vector<float> Buf(256 * 2);
		const double nSeconds = 20.0;
		const size_t nBlocks = static_cast<size_t>(nSeconds * Rate / 256);
		const auto t0 = std::chrono::steady_clock::now();
		for (size_t b = 0; b < nBlocks; ++b)
			c.Render(Buf.data(), 256);
		const double nCpu = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
		printf("  %2u keys, 6 registers, phaser: %.1fx realtime (%.2f %% of one PC core)\n", nKeys, nSeconds / nCpu,
		       100.0 * nCpu / nSeconds);
	}

	printf(Failures ? "FAILED: %d\n" : "ALL OK\n", Failures);
	return Failures ? 1 : 0;
}
