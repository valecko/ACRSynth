//
// prophet5_wav_test.cpp
//
// Host test enginu Prophet-5 / Six-Trak (CProphet5Core) bez Circle:
//   1. ladění VCO (Prophet-5 osc A / osc B, Six-Trak) – frekvence nul průchodů
//   2. filtr: cutoff mění jas, samooscilace při maximální rezonanci
//   3. obálky: doba náběhu, ticho a uvolnění hlasu po note off
//   4. polyfonie a unison: počet hlasů 5 / 6, kradení hlasu
//   5. presety obou modelů do WAV (bez NaN, rozumná úroveň)
//   6. zátěž CPU: 5 / 6 hlasů, převzorkování 1x a 2x
// Výstup: <out>/*.wav, výsledek na stdout, návratový kód = počet chyb.
//
// This file is part of ACRSynth (mt32-pi fork), GPLv3+.
//

#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#include "synth/prophet5/prophet5core.h"

namespace
{
	constexpr unsigned Rate = 48000;
	int g_nErrors = 0;
	std::string g_OutDir;

	void Check(bool bOk, const char* pText)
	{
		printf("  [%s] %s\n", bOk ? "OK" : "CHYBA", pText);
		if (!bOk)
			++g_nErrors;
	}

	void WriteWav(const char* pName, const std::vector<float>& Mono)
	{
		const std::string Path = g_OutDir + "/" + pName;
		FILE* f = fopen(Path.c_str(), "wb");
		if (!f)
			return;
		const uint32_t nData = static_cast<uint32_t>(Mono.size() * 2);
		const uint32_t nRiff = 36 + nData;
		const uint16_t fmt[] = {1, 1};
		const uint32_t nRate = Rate, nByteRate = Rate * 2;
		const uint16_t nAlign = 2, nBits = 16;
		const uint32_t nFmtSize = 16;
		fwrite("RIFF", 1, 4, f); fwrite(&nRiff, 4, 1, f); fwrite("WAVEfmt ", 1, 8, f);
		fwrite(&nFmtSize, 4, 1, f); fwrite(fmt, 2, 2, f); fwrite(&nRate, 4, 1, f); fwrite(&nByteRate, 4, 1, f);
		fwrite(&nAlign, 2, 1, f); fwrite(&nBits, 2, 1, f); fwrite("data", 1, 4, f); fwrite(&nData, 4, 1, f);
		for (float s : Mono)
		{
			float c = s < -1.0f ? -1.0f : (s > 1.0f ? 1.0f : s);
			const int16_t v = static_cast<int16_t>(c * 32767.0f);
			fwrite(&v, 2, 1, f);
		}
		fclose(f);
	}

	uint32_t Msg(uint8_t s, uint8_t d1, uint8_t d2) { return s | (d1 << 8) | (d2 << 16); }

	void Render(CProphet5Core& Core, std::vector<float>& Out, float nSeconds)
	{
		const size_t n = static_cast<size_t>(nSeconds * Rate);
		std::vector<float> Buf(256 * 2);
		size_t nDone = 0;
		while (nDone < n)
		{
			const size_t c = n - nDone < 256 ? n - nDone : 256;
			Core.Render(Buf.data(), c);
			for (size_t i = 0; i < c; ++i)
				Out.push_back(Buf[2 * i]);
			nDone += c;
		}
	}

	float Rms(const std::vector<float>& x, size_t a, size_t b)
	{
		double s = 0;
		for (size_t i = a; i < b && i < x.size(); ++i)
			s += x[i] * x[i];
		return b > a ? static_cast<float>(std::sqrt(s / (b - a))) : 0.0f;
	}

	float Peak(const std::vector<float>& x)
	{
		float p = 0;
		for (float s : x)
			p = std::fmax(p, std::fabs(s));
		return p;
	}

	bool Finite(const std::vector<float>& x)
	{
		for (float s : x)
			if (!std::isfinite(s))
				return false;
		return true;
	}

	// Frekvence z kladných průchodů nulou (lineární interpolace) po odečtení DC
	float Pitch(const std::vector<float>& x, size_t a, size_t b)
	{
		double m = 0;
		for (size_t i = a; i < b; ++i)
			m += x[i];
		m /= (b - a);
		double first = -1, last = -1;
		int n = 0;
		for (size_t i = a + 1; i < b; ++i)
		{
			const double p = x[i - 1] - m, q = x[i] - m;
			if (p < 0 && q >= 0)
			{
				const double t = (i - 1) + p / (p - q);
				if (first < 0)
					first = t;
				last = t;
				++n;
			}
		}
		return n > 1 ? static_cast<float>((n - 1) * Rate / (last - first)) : 0.0f;
	}

	// Výška autokorelací v okolí očekávané frekvence (±20 %), parabolická interpolace
	float PitchAC(const std::vector<float>& x, size_t a, size_t b, float fExpect)
	{
		auto Ac = [&](int l)
		{
			double s = 0;
			for (size_t i = a; i + l < b; ++i)
				s += x[i] * x[i + l];
			return s;
		};
		const int l0 = static_cast<int>(Rate / fExpect);
		int nBest = l0;
		double nMax = -1e30;
		for (int l = l0 * 8 / 10; l <= l0 * 12 / 10 + 1; ++l)
		{
			const double v = Ac(l);
			if (v > nMax)
			{
				nMax = v;
				nBest = l;
			}
		}
		const double p = Ac(nBest - 1), q = Ac(nBest), r = Ac(nBest + 1);
		const double den = p - 2 * q + r;
		const double d = den != 0 ? 0.5 * (p - r) / den : 0;
		return static_cast<float>(Rate / (nBest + d));
	}

	float Cents(float f, float ref) { return 1200.0f * std::log2(f / ref); }

	// Jas: podíl energie první diference (horní pásmo) k energii signálu
	float Brightness(const std::vector<float>& x, size_t a, size_t b)
	{
		double e = 0, d = 0;
		for (size_t i = a + 1; i < b; ++i)
		{
			e += x[i] * x[i];
			d += (x[i] - x[i - 1]) * (x[i] - x[i - 1]);
		}
		return e > 0 ? static_cast<float>(d / e) : 0.0f;
	}

	// Jednoduchý patch Prophet-5 pro měření: jen osc A pila, otevřený filtr, varhanní obálka
	void PlainP5(CProphet5Core& Core, bool bSawA, bool bOscB)
	{
		Core.SetModel(CProphet5Core::ModelProphet5);
		Core.SetPreset(0);
		CProphet5Core::TP5Patch& P = Core.P5Patch();
		P.ASaw = bSawA; P.APulse = false; P.ASync = false; P.OscAFreq = 0;
		P.BSaw = bOscB; P.BTri = false; P.BPulse = false; P.OscBFreq = 0; P.OscBFine = 0; P.BKbd = true; P.BLoFreq = false;
		P.MixA = bSawA ? 0.8f : 0.0f; P.MixB = bOscB ? 0.8f : 0.0f; P.MixNoise = 0;
		P.PmodEnv = P.PmodOscB = 0;
		P.Cutoff = 1.0f; P.Res = 0; P.FEnvAmt = 0; P.FKbd = true;
		P.AA = 0; P.AD = 0.5f; P.AS = 1.0f; P.AR = 0.1f;
		P.FA = 0; P.FD = 0.5f; P.FS = 1.0f; P.FR = 0.1f;
		P.Glide = 0; P.Unison = false;
		Core.ApplyPatch();
	}

	void PlainST(CProphet5Core& Core)
	{
		Core.SetModel(CProphet5Core::ModelSixTrak);
		Core.SetPreset(0);
		CProphet5Core::TSTPatch& P = Core.STPatch();
		P.OscFreq = 0; P.Tri = false; P.Saw = true; P.Pulse = false; P.Noise = 0;
		P.Cutoff = 1.0f; P.Res = 0; P.FEnvAmt = 0; P.Kbd = 0; P.FMod = 0;
		P.AA = 0; P.AD = 0.5f; P.AS = 1.0f; P.AR = 0.1f;
		P.LfoAmt = 0; P.LfoPitch = P.LfoFilter = P.LfoPW = false;
		P.Glide = 0; P.Unison = false;
		Core.ApplyPatch();
	}

	void TestTuning(unsigned nOS)
	{
		printf("1. Ladeni VCO (prevzorkovani %ux)\n", nOS);
		const int Notes[] = {33, 45, 57, 69, 81, 93};
		char Text[160];
		for (int m = 0; m < 3; ++m)
		{
			float nWorst = 0;
			for (int nNote : Notes)
			{
				CProphet5Core Core(Rate, nOS);
				if (m == 0)
					PlainP5(Core, true, false);
				else if (m == 1)
					PlainP5(Core, false, true);
				else
					PlainST(Core);
				std::vector<float> Out;
				Core.ShortMessage(Msg(0x90, nNote, 100));
				Render(Core, Out, 0.6f);
				const float ref = 440.0f * std::pow(2.0f, (nNote - 69) / 12.0f);
				const float f = PitchAC(Out, Rate / 5, Out.size(), ref);
				// hlas 0: chyba autotune Prophet-5 osc B +1,2 c, Six-Trak -1,47 c
				const float c = Cents(f, ref);
				nWorst = std::fmax(nWorst, std::fabs(c));
				if (nNote == 69 && nOS == 2)
				{
					const char* Names[] = {"p5_osca_a4.wav", "p5_oscb_a4.wav", "st_osc_a4.wav"};
					WriteWav(Names[m], Out);
				}
			}
			const char* Names[] = {"Prophet-5 osc A", "Prophet-5 osc B", "Six-Trak VCO"};
			snprintf(Text, sizeof(Text), "%s: A1-A7 max odchylka %.1f centu (< 4)", Names[m], nWorst);
			Check(nWorst < 4.0f, Text);
		}
	}

	void TestFilter()
	{
		printf("2. Filtr\n");
		char Text[160];
		for (int m = 0; m < 2; ++m)
		{
			float b[3];
			const float Cut[3] = {0.25f, 0.5f, 1.0f};
			for (int i = 0; i < 3; ++i)
			{
				CProphet5Core Core(Rate, 2);
				if (m == 0)
				{
					PlainP5(Core, true, false);
					Core.P5Patch().Cutoff = Cut[i];
					Core.P5Patch().FKbd = false;
				}
				else
				{
					PlainST(Core);
					Core.STPatch().Cutoff = Cut[i];
				}
				Core.ApplyPatch();
				std::vector<float> Out;
				Core.ShortMessage(Msg(0x90, 45, 100));
				Render(Core, Out, 0.5f);
				b[i] = Brightness(Out, Rate / 10, Out.size());
			}
			snprintf(Text, sizeof(Text), "%s: jas roste s cutoff (%.5f < %.5f < %.5f)", m ? "Six-Trak" : "Prophet-5", b[0], b[1], b[2]);
			Check(b[0] < b[1] && b[1] < b[2], Text);
		}

		// Samooscilace: bez oscilátorů, rezonance 1
		for (int m = 0; m < 2; ++m)
		{
			CProphet5Core Core(Rate, 2);
			if (m == 0)
			{
				PlainP5(Core, false, false);
				Core.P5Patch().Res = 1.0f;
				Core.P5Patch().Cutoff = 0.5f;
			}
			else
			{
				PlainST(Core);
				Core.STPatch().Saw = false;
				Core.STPatch().Res = 1.0f;
				Core.STPatch().Cutoff = 0.5f;
			}
			Core.ApplyPatch();
			std::vector<float> Out;
			Core.ShortMessage(Msg(0x90, 60, 100));
			Render(Core, Out, 1.5f);
			const float r = Rms(Out, Rate, Out.size());
			const float f = Pitch(Out, Rate, Out.size());
			snprintf(Text, sizeof(Text), "%s: samooscilace pri rezonanci 1 (RMS %.3f, %.0f Hz)", m ? "Six-Trak" : "Prophet-5", r, f);
			Check(r > 0.01f && f > 20.0f, Text);
			WriteWav(m ? "st_selfosc.wav" : "p5_selfosc.wav", Out);
		}
	}

	void TestEnvelopes()
	{
		printf("3. Obalky a ticho po note off\n");
		char Text[160];
		for (int m = 0; m < 2; ++m)
		{
			CProphet5Core Core(Rate, 2);
			if (m == 0)
			{
				PlainP5(Core, true, false);
				Core.P5Patch().AA = 0.5f;
				Core.P5Patch().AR = 0.5f;
			}
			else
			{
				PlainST(Core);
				Core.STPatch().AA = 0.5f;
				Core.STPatch().AR = 0.5f;
			}
			Core.ApplyPatch();
			std::vector<float> Out;
			Core.ShortMessage(Msg(0x90, 57, 100));
			Render(Core, Out, 1.5f);
			Core.ShortMessage(Msg(0x80, 57, 0));
			Render(Core, Out, 6.0f);

			// Doba náběhu na 90 % ustálené obálky (RMS v oknech 5 ms)
			const size_t W = Rate / 200;
			const float nFull = Rms(Out, Rate, Rate + Rate / 2);
			float tAttack = -1;
			for (size_t i = 0; i + W < Rate * 3 / 2; i += W)
				if (Rms(Out, i, i + W) >= 0.9f * nFull)
				{
					tAttack = static_cast<float>(i) / Rate;
					break;
				}
			float tRelease = -1;
			for (size_t i = Rate * 3 / 2; i + W < Out.size(); i += W)
				if (Rms(Out, i, i + W) < 0.001f * nFull)
				{
					tRelease = static_cast<float>(i) / Rate - 1.5f;
					break;
				}
			const float nTail = Rms(Out, Out.size() - Rate, Out.size());
			snprintf(Text, sizeof(Text), "%s: nabeh %.3f s, uvolneni na -60 dB %.3f s, konec RMS %.6f, aktivni hlasy %u",
			         m ? "Six-Trak" : "Prophet-5", tAttack, tRelease, nTail, Core.GetActiveVoices());
			Check(tAttack > 0.02f && tAttack < 1.5f && tRelease > 0.02f && nTail < 1e-4f && Core.GetActiveVoices() == 0, Text);
			WriteWav(m ? "st_envelope.wav" : "p5_envelope.wav", Out);
		}
	}

	void TestPolyphony()
	{
		printf("4. Polyfonie a unison\n");
		char Text[160];
		for (int m = 0; m < 2; ++m)
		{
			CProphet5Core Core(Rate, 2);
			if (m == 0)
				PlainP5(Core, true, false);
			else
				PlainST(Core);
			std::vector<float> Out;
			const int Notes[] = {48, 52, 55, 59, 62, 65, 69};
			for (int n : Notes)
			{
				Core.ShortMessage(Msg(0x90, n, 100));
				Render(Core, Out, 0.1f);
			}
			const unsigned nExpect = m ? 6 : 5;
			snprintf(Text, sizeof(Text), "%s: 7 not -> %u aktivnich hlasu (ocekavano %u)", m ? "Six-Trak" : "Prophet-5", Core.GetActiveVoices(), nExpect);
			Check(Core.GetActiveVoices() == nExpect, Text);

			// Unison: jedna nota obsadí všechny hlasy, po uvolnění ticho
			CProphet5Core U(Rate, 2);
			if (m == 0)
			{
				PlainP5(U, true, false);
				U.P5Patch().Unison = true;
			}
			else
			{
				PlainST(U);
				U.STPatch().Unison = true;
				U.STPatch().Detune = 0.5f;
			}
			U.ApplyPatch();
			std::vector<float> UOut;
			U.ShortMessage(Msg(0x90, 57, 100));
			U.ShortMessage(Msg(0x90, 60, 100));
			Render(U, UOut, 0.5f);
			const unsigned nU = U.GetActiveVoices();
			U.ShortMessage(Msg(0x80, 60, 0));
			Render(U, UOut, 0.3f);
			const float fBack = PitchAC(UOut, Rate / 2 + Rate / 10, UOut.size(), 220.0f);
			U.ShortMessage(Msg(0x80, 57, 0));
			Render(U, UOut, 1.5f);
			snprintf(Text, sizeof(Text), "%s unison: %u hlasu, legato zpet na A3 %.1f Hz, potom %u aktivnich",
			         m ? "Six-Trak" : "Prophet-5", nU, fBack, U.GetActiveVoices());
			Check(nU == nExpect && std::fabs(Cents(fBack, 220.0f)) < 15.0f && U.GetActiveVoices() == 0, Text);
			WriteWav(m ? "st_unison.wav" : "p5_unison.wav", UOut);
		}
	}

	void TestPresets()
	{
		printf("5. Presety\n");
		char Text[200];
		for (unsigned m = 0; m < CProphet5Core::NumModels; ++m)
		{
			CProphet5Core Core(Rate, 2);
			Core.SetModel(m);
			std::vector<float> All;
			for (unsigned p = 0; p < Core.GetPresetCount(); ++p)
			{
				Core.SetPreset(p);
				std::vector<float> Out;
				// akord C dur + melodie
				const int Chord[] = {48, 55, 60, 64};
				for (int n : Chord)
					Core.ShortMessage(Msg(0x90, n, 100));
				Render(Core, Out, 1.2f);
				for (int n : Chord)
					Core.ShortMessage(Msg(0x80, n, 0));
				Render(Core, Out, 0.3f);
				const int Mel[] = {67, 69, 72, 76};
				for (int n : Mel)
				{
					Core.ShortMessage(Msg(0x90, n, 100));
					Render(Core, Out, 0.25f);
					Core.ShortMessage(Msg(0x80, n, 0));
				}
				Render(Core, Out, 1.5f);
				Core.ShortMessage(Msg(0xB0, 120, 0));
				const float nPeak = Peak(Out);
				const float nRms = Rms(Out, 0, Rate * 3 / 2);
				snprintf(Text, sizeof(Text), "%s %2u %-14s peak %.2f RMS %.3f", CProphet5Core::GetModelName(m), p,
				         Core.GetPresetName(p), nPeak, nRms);
				Check(Finite(Out) && nRms > 0.003f && nPeak < 2.0f, Text);
				All.insert(All.end(), Out.begin(), Out.end());
			}
			WriteWav(m ? "st_presets.wav" : "p5_presets.wav", All);
		}
	}

	void TestLoad()
	{
		printf("6. Zatez CPU (host, jedno jadro)\n");
		char Text[160];
		for (unsigned m = 0; m < CProphet5Core::NumModels; ++m)
			for (unsigned nOS = 1; nOS <= 2; ++nOS)
			{
				CProphet5Core Core(Rate, nOS);
				Core.SetModel(m);
				Core.SetPreset(m ? 2 : 1);  // Strings: dlouhé obálky
				const int Notes[] = {48, 52, 55, 59, 62, 65};
				for (int n : Notes)
					Core.ShortMessage(Msg(0x90, n, 100));
				std::vector<float> Buf(256 * 2);
				const unsigned nBlocks = 10 * Rate / 256;
				const auto t0 = std::chrono::steady_clock::now();
				for (unsigned b = 0; b < nBlocks; ++b)
					Core.Render(Buf.data(), 256);
				const double s = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
				const double nPercent = 100.0 * s / (nBlocks * 256.0 / Rate);
				snprintf(Text, sizeof(Text), "%s, %u hlasu, prevzorkovani %ux: %.2f %% realneho casu pri 48 kHz",
				         CProphet5Core::GetModelName(m), Core.GetActiveVoices(), nOS, nPercent);
				Check(nPercent < 50.0, Text);
			}
	}
}

int main(int argc, char** argv)
{
	g_OutDir = argc > 1 ? argv[1] : ".";
	TestTuning(1);
	TestTuning(2);
	TestFilter();
	TestEnvelopes();
	TestPolyphony();
	TestPresets();
	TestLoad();
	printf("%s: %d chyb\n", g_nErrors ? "CHYBA" : "OK", g_nErrors);
	return g_nErrors;
}
