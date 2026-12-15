//
// combo_test.cpp
//
// Host test jádra Combo (tranzistorové combo varhany) bez Circle:
//  - ladění A4 = 440 Hz u všech modelů, poměry oktáv (děliče = přesně 2:1)
//  - filtry: číslicový návrh proti analogovému přenosu (bilineární transformace)
//    a analogový přenos proti ngspice (pokud jsou výsledky v <out>/combo/spice)
//  - kmitočet vibrata (RC fázový oscilátor) změřený z výstupu
//  - plná polyfonie 61 kláves, zátěž CPU (ms na 1 s zvuku)
//  - demo WAV pro každý model do <out>/combo/
//
// Použití: combo_test <out> [--netlists]
//   --netlists jen zapíše netlisty pro ngspice do <out>/combo/spice/
//

#include "synth/combo/combocore.h"

#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

using namespace Combo;

namespace
{
	constexpr unsigned Fs = 48000;
	constexpr double Pi = 3.14159265358979323846;
	int g_nFailures = 0;

	void Check(bool bOK, const char* pWhat, double nValue)
	{
		printf("  [%s] %s (%.4f)\n", bOK ? " OK " : "FAIL", pWhat, nValue);
		if (!bOK)
			++g_nFailures;
	}

	void Msg(CComboCore& C, uint8_t a, uint8_t b, uint8_t c) { C.ShortMessage(a | (b << 8) | (c << 16)); }

	std::vector<float> RenderMono(CComboCore& C, unsigned nFrames)
	{
		std::vector<float> Stereo(2 * nFrames), Mono(nFrames);
		C.Render(Stereo.data(), nFrames);
		for (unsigned i = 0; i < nFrames; ++i)
			Mono[i] = 0.5f * (Stereo[2 * i] + Stereo[2 * i + 1]);
		return Mono;
	}

	// Amplituda složky f (Hannovo okno)
	double Goertzel(const std::vector<float>& x, size_t nStart, size_t nLen, double f)
	{
		const double w = 2.0 * Pi * f / Fs, c = 2.0 * std::cos(w);
		double s1 = 0.0, s2 = 0.0;
		for (size_t i = 0; i < nLen; ++i)
		{
			const double win = 0.5 - 0.5 * std::cos(2.0 * Pi * i / nLen);
			const double s0 = x[nStart + i] * win + c * s1 - s2;
			s2 = s1;
			s1 = s0;
		}
		return std::sqrt(s1 * s1 + s2 * s2 - c * s1 * s2) / nLen;
	}

	// Nejsilnější složka v pásmu <f0, f1> s krokem df a parabolickým zpřesněním
	double PeakFrequency(const std::vector<float>& x, size_t nStart, size_t nLen, double f0, double f1, double df)
	{
		double nBest = 0.0, fBest = f0;
		std::vector<double> M;
		for (double f = f0; f <= f1; f += df)
			M.push_back(Goertzel(x, nStart, nLen, f));
		size_t k = 0;
		for (size_t i = 0; i < M.size(); ++i)
			if (M[i] > nBest)
			{
				nBest = M[i];
				k = i;
			}
		fBest = f0 + k * df;
		if (k > 0 && k + 1 < M.size())
		{
			const double a = M[k - 1], b = M[k], c = M[k + 1];
			const double d = a - 2.0 * b + c;
			if (d < 0.0)
				fBest += 0.5 * (a - c) / d * df;
		}
		return fBest;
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
		auto U32 = [&](uint32_t v) { fwrite(&v, 4, 1, f); };
		auto U16 = [&](uint16_t v) { fwrite(&v, 2, 1, f); };
		fwrite("RIFF", 1, 4, f);
		U32(36 + nData);
		fwrite("WAVEfmt ", 1, 8, f);
		U32(16);
		U16(1);
		U16(2);
		U32(Fs);
		U32(Fs * 4);
		U16(4);
		U16(16);
		fwrite("data", 1, 4, f);
		U32(nData);
		for (float s : Stereo)
		{
			float v = s * 32767.0f;
			v = v > 32767.0f ? 32767.0f : v < -32768.0f ? -32768.0f : v;
			const int16_t n = static_cast<int16_t>(v);
			fwrite(&n, 2, 1, f);
		}
		fclose(f);
		printf("  wrote %s\n", Path.c_str());
	}

	// Ticho na výchozí stav: vibrato, Leslie i dozvuk vypnuté
	void Dry(CComboCore& C)
	{
		Msg(C, 0xB0, 77, 0);
		Msg(C, 0xB0, 91, 0);
		Msg(C, 0xB0, 92, 0);
	}

	// ---------------------------------------------------------------------
	void TestTuning()
	{
		printf("Tuning A4 = 440 Hz and octave ratios\n");
		for (unsigned m = 0; m < Models; ++m)
		{
			CComboCore C(Fs);
			C.SetModel(m);
			C.SetPreset(0);
			// jen 16', 8', 4' (bez kvintových řad: temperovaná kvinta dává se
			// saturací intermodulační složky blízko 440 Hz) a bez saturace
			static const uint8_t Footage[Models][4] = {{0, 1, 2, 4}, {0, 1, 2, 1}, {0, 1, 2, 1}, {0, 1, 3, 1}};
			for (unsigned s = 0; s < Stops; ++s)
				Msg(C, 0xB0, static_cast<uint8_t>(102 + s), 0);
			for (unsigned s = 0; s < 4; ++s)
				Msg(C, 0xB0, static_cast<uint8_t>(102 + Footage[m][s]), 127);
			Dry(C);
			Msg(C, 0xB0, 19, 0);
			Msg(C, 0x90, 69, 100);
			RenderMono(C, Fs / 4);
			const std::vector<float> x = RenderMono(C, 2 * Fs);
			const double f8 = PeakFrequency(x, 0, x.size(), 437.0, 443.0, 0.02);
			const double f16 = PeakFrequency(x, 0, x.size(), 218.5, 221.5, 0.01);
			const double f4 = PeakFrequency(x, 0, x.size(), 874.0, 886.0, 0.04);
			char Text[128];
			snprintf(Text, sizeof(Text), "%s: A4 8' = %.3f Hz", CComboCore::GetModelName(m), f8);
			Check(std::fabs(f8 - 440.0) < 0.05, Text, f8);
			snprintf(Text, sizeof(Text), "%s: 8'/16' ratio", CComboCore::GetModelName(m));
			Check(std::fabs(f8 / f16 - 2.0) < 2e-4, Text, f8 / f16);
			snprintf(Text, sizeof(Text), "%s: 4'/8' ratio", CComboCore::GetModelName(m));
			Check(std::fabs(f4 / f8 - 2.0) < 2e-4, Text, f4 / f8);
		}
		// Tabulka temperovaného ladění
		Check(std::fabs(CComboCore::NoteFrequency(69) - 440.0) < 1e-9, "NoteFrequency(69)", CComboCore::NoteFrequency(69));
		Check(std::fabs(CComboCore::NoteFrequency(81) / CComboCore::NoteFrequency(69) - 2.0) < 1e-12, "NoteFrequency octave",
		      CComboCore::NoteFrequency(81) / CComboCore::NoteFrequency(69));
	}

	// ---------------------------------------------------------------------
	// Výsledek ngspice: řádky "f m" (wrdata, wr_singlescale)
	bool ReadSpice(const std::string& Path, std::vector<double>& F, std::vector<double>& M)
	{
		FILE* f = fopen(Path.c_str(), "r");
		if (!f)
			return false;
		double a, b;
		char Line[256];
		while (fgets(Line, sizeof(Line), f))
			if (sscanf(Line, "%lf %lf", &a, &b) == 2)
			{
				F.push_back(a);
				M.push_back(b);
			}
		fclose(f);
		return !F.empty();
	}

	void TestFilter(const TNetwork& N, const std::string& SpiceDir, bool bNormalize, unsigned& nSpice)
	{
		CVoicingFilter F;
		const bool bOK = F.Design(N, static_cast<float>(Fs), bNormalize);
		char Text[160];
		snprintf(Text, sizeof(Text), "%s: design (%u poles, %u sections)", N.pName, F.GetPoleCount(), F.GetSectionCount());
		Check(bOK, Text, F.GetPoleCount());
		if (!bOK)
			return;

		// Číslicový proti analogovému přenosu do 5 kHz: tolerance 1 dB (bilineární
		// transformace stlačuje kmitočty u Nyquista). Normovaný návrh má maximum
		// analogové odezvy (stejná mřížka jako v Design) rovno 1.
		double nPeak = 0.0;
		for (unsigned i = 0; i <= 200; ++i)
			nPeak = std::max(nPeak, static_cast<double>(F.AnalogMagnitude(20.0 * std::pow(1000.0, i / 200.0))));
		const double nNorm = bNormalize ? 1.0 / nPeak : 1.0;
		double nWorst = 0.0;
		for (double f = 30.0; f <= 5000.0; f *= 1.1)
		{
			const double a = F.AnalogMagnitude(static_cast<float>(f)) * nNorm;
			const double d = F.DigitalMagnitude(static_cast<float>(f));
			if (a < nPeak * nNorm * 1e-3) // pod -60 dB pod maximem nehodnotit
				continue;
			nWorst = std::max(nWorst, std::fabs(20.0 * std::log10(d / a)));
		}
		snprintf(Text, sizeof(Text), "%s: digital vs analog <= 1 dB (30 Hz-5 kHz)", N.pName);
		Check(nWorst <= 1.0, Text, nWorst);

		// Analogový přenos proti ngspice (tolerance 0,1 dB)
		std::vector<double> SF, SM;
		if (!ReadSpice(SpiceDir + "/" + N.pName + ".txt", SF, SM))
			return;
		++nSpice;
		double nSpiceWorst = 0.0;
		for (size_t i = 0; i < SF.size(); ++i)
		{
			const double a = F.AnalogMagnitude(static_cast<float>(SF[i]));
			if (SM[i] < nPeak * 1e-3)
				continue;
			nSpiceWorst = std::max(nSpiceWorst, std::fabs(20.0 * std::log10(a / SM[i])));
		}
		snprintf(Text, sizeof(Text), "%s: analog vs ngspice <= 0.1 dB", N.pName);
		Check(nSpiceWorst <= 0.1, Text, nSpiceWorst);
	}

	void TestFilters(const std::string& Out)
	{
		printf("Voicing filters (bilinear) and ngspice\n");
		const std::string SpiceDir = Out + "/combo/spice";
		unsigned nSpice = 0, nTotal = 0;
		// Seznam obsahuje i 21 filtrů karet generátorů Vox (navržené bez normování)
		for (unsigned i = 0; i < GetNetworkCount(); ++i, ++nTotal)
		{
			const TNetwork& N = GetNetwork(i);
			TestFilter(N, SpiceDir, strncmp(N.pName, "vox_gen_", 8) != 0, nSpice);
		}
		printf("  ngspice results compared: %u of %u\n", nSpice, nTotal);
	}

	void WriteNetlists(const std::string& Out)
	{
		const std::string Dir = Out + "/combo/spice";
		std::vector<const TNetwork*> All;
		for (unsigned i = 0; i < GetNetworkCount(); ++i)
			All.push_back(&GetNetwork(i));
		static char Buffer[8192];
		for (const TNetwork* N : All)
		{
			const size_t n = WriteSpiceNetlist(*N, Buffer, sizeof(Buffer));
			const std::string Path = Dir + "/" + N->pName + ".cir";
			FILE* f = fopen(Path.c_str(), "wb");
			if (!f || !n)
			{
				printf("  cannot write %s\n", Path.c_str());
				++g_nFailures;
				if (f)
					fclose(f);
				continue;
			}
			fwrite(Buffer, 1, n, f);
			fclose(f);
		}
		printf("  wrote %zu netlists to %s\n", All.size(), Dir.c_str());
	}

	// ---------------------------------------------------------------------
	// Vibrato: okamžitý kmitočet tónu A4 po krocích, pak kmitočet jeho modulace
	void TestVibrato()
	{
		printf("Vibrato rate\n");
		for (unsigned m = 0; m < Models; ++m)
		{
			CComboCore C(Fs);
			C.SetModel(m);
			C.SetPreset(0);
			for (unsigned s = 0; s < Stops; ++s)
				Msg(C, 0xB0, static_cast<uint8_t>(102 + s), s == 1 ? 127 : 0);
			if (m == 0)
				Msg(C, 0xB0, 106, 127); // Vox: flétnový tón musí být otevřený
			Dry(C);
			Msg(C, 0xB0, 77, 127);
			Msg(C, 0x90, 69, 100);
			RenderMono(C, Fs / 4);
			const std::vector<float> x = RenderMono(C, 3 * Fs);
			const size_t nWin = 2400, nHop = 240;
			std::vector<double> Pitch;
			for (size_t p = 0; p + nWin <= x.size(); p += nHop)
				Pitch.push_back(PeakFrequency(x, p, nWin, 415.0, 465.0, 1.0));
			double nMean = 0.0;
			for (double v : Pitch)
				nMean += v;
			nMean /= Pitch.size();
			// průchody nulou (vzestupné) křivky výšky
			std::vector<double> Cross;
			for (size_t i = 1; i < Pitch.size(); ++i)
				if (Pitch[i - 1] < nMean && Pitch[i] >= nMean)
					Cross.push_back((i - 1 + (nMean - Pitch[i - 1]) / (Pitch[i] - Pitch[i - 1])) * nHop / Fs);
			double nHz = 0.0;
			if (Cross.size() >= 2)
				nHz = (Cross.size() - 1) / (Cross.back() - Cross.front());
			const double nExpected = C.GetVibratoHz();
			char Text[128];
			snprintf(Text, sizeof(Text), "%s: vibrato %.2f Hz (model %.2f Hz)", CComboCore::GetModelName(m), nHz, nExpected);
			Check(std::fabs(nHz - nExpected) < 0.1 * nExpected, Text, nHz);
		}
		Check(std::fabs(PhaseShiftOscillatorHz(5600.0f, 2.0e-6f) - 5.80f) < 0.05f, "Vox RC phase shift 5.6k / 2 uF",
		      PhaseShiftOscillatorHz(5600.0f, 2.0e-6f));
	}

	// ---------------------------------------------------------------------
	void TestPolyphony()
	{
		printf("Full polyphony (61 keys) and CPU load\n");
		for (unsigned m = 0; m < Models; ++m)
		{
			CComboCore C(Fs);
			C.SetModel(m);
			const unsigned nPresets = C.GetPresetCount();
			unsigned nAll = 0; // registrace s nejvíce táhly
			unsigned nBest = 0;
			for (unsigned p = 0; p < nPresets; ++p)
			{
				C.SetPreset(p);
				unsigned n = 0;
				for (unsigned s = 0; s < Stops; ++s)
					n += C.GetStop(s) > 0;
				if (n > nBest)
				{
					nBest = n;
					nAll = p;
				}
			}
			C.SetPreset(nAll);
			Msg(C, 0xB0, 92, 127);
			Msg(C, 0xB0, 91, 64);
			for (uint8_t n = 36; n <= 96; ++n)
				Msg(C, 0x90, n, 100);

			std::vector<float> Buf(2 * Fs);
			const auto t0 = std::chrono::steady_clock::now();
			C.Render(Buf.data(), Fs);
			const auto t1 = std::chrono::steady_clock::now();
			const double nMs = std::chrono::duration<double, std::milli>(t1 - t0).count();

			double nPeak = 0.0;
			bool bFinite = true;
			for (float v : Buf)
			{
				bFinite = bFinite && std::isfinite(v);
				nPeak = std::max(nPeak, static_cast<double>(std::fabs(v)));
			}
			char Text[160];
			snprintf(Text, sizeof(Text), "%s (%s): 61 keys active", CComboCore::GetModelName(m), C.GetPresetName(nAll));
			Check(C.GetActiveKeys() == 61, Text, C.GetActiveKeys());
			snprintf(Text, sizeof(Text), "%s: finite output, peak %.2f, %u generators", CComboCore::GetModelName(m), nPeak,
			         C.GetActiveGenerators());
			Check(bFinite && nPeak > 0.01 && nPeak < 4.0, Text, nPeak);
			printf("  CPU %s: %.1f ms per 1 s of audio (61 keys, Leslie + reverb)\n", CComboCore::GetModelName(m), nMs);

			// uvolnění: klávesy musí doznít
			for (uint8_t n = 36; n <= 96; ++n)
				Msg(C, 0x80, n, 0);
			C.Render(Buf.data(), Fs / 2);
			snprintf(Text, sizeof(Text), "%s: all keys released", CComboCore::GetModelName(m));
			Check(C.GetActiveKeys() == 0, Text, C.GetActiveKeys());
		}
	}

	// ---------------------------------------------------------------------
	// Demo: akordy a melodie přes několik registrací každého modelu
	void Demo(const std::string& Out)
	{
		printf("Demo WAVs\n");
		static const char* Files[Models] = {"combo_vox.wav", "combo_farfisa.wav", "combo_acetone.wav", "combo_yamaha.wav"};
		static const uint8_t Chords[4][4] = {{57, 60, 64, 69}, {53, 57, 60, 65}, {55, 59, 62, 67}, {52, 56, 59, 64}};
		static const uint8_t Melody[16] = {76, 74, 72, 74, 76, 76, 76, 0, 74, 74, 74, 0, 76, 79, 79, 0};
		for (unsigned m = 0; m < Models; ++m)
		{
			CComboCore C(Fs);
			C.SetModel(m);
			std::vector<float> Wav;
			auto Play = [&](float nSeconds) {
				const size_t n = static_cast<size_t>(nSeconds * Fs);
				const size_t nOld = Wav.size();
				Wav.resize(nOld + 2 * n);
				C.Render(Wav.data() + nOld, static_cast<unsigned>(n));
			};
			const unsigned nPresets = C.GetPresetCount() < 4 ? C.GetPresetCount() : 4;
			for (unsigned p = 0; p < nPresets; ++p)
			{
				Msg(C, 0xC0, static_cast<uint8_t>(p), 0);
				Msg(C, 0xB0, 91, p >= 2 ? 50 : 20);
				Msg(C, 0xB0, 92, p == 3 ? 110 : 0);
				Msg(C, 0xB0, 1, p == 3 ? 127 : 0);
				// melodie s akordy
				for (unsigned b = 0; b < 4; ++b)
				{
					for (unsigned k = 0; k < 4; ++k)
						Msg(C, 0x90, Chords[b][k], 100);
					for (unsigned q = 0; q < 4; ++q)
					{
						const uint8_t n = Melody[b * 4 + q];
						if (n)
							Msg(C, 0x90, n, 100);
						Play(0.22f);
						if (n)
							Msg(C, 0x80, n, 0);
						Play(0.03f);
					}
					for (unsigned k = 0; k < 4; ++k)
						Msg(C, 0x80, Chords[b][k], 0);
				}
				Play(0.6f);
			}
			WriteWav(Out + "/combo/" + Files[m], Wav);
		}
	}
}

int main(int argc, char** argv)
{
	const std::string Out = argc > 1 ? argv[1] : ".";
	if (argc > 2 && !strcmp(argv[2], "--netlists"))
	{
		WriteNetlists(Out);
		return g_nFailures ? 1 : 0;
	}

	CComboCore Probe(Fs);
	Check(Probe.IsValid(), "core initialized", 1.0);
	for (unsigned m = 0; m < Models; ++m)
		printf("  model %u %s: %u presets\n", m + 1, CComboCore::GetModelName(m), (Probe.SetModel(m), Probe.GetPresetCount()));

	TestTuning();
	TestFilters(Out);
	TestVibrato();
	TestPolyphony();
	Demo(Out);

	printf("%s: %d failure(s)\n", g_nFailures ? "FAILED" : "PASSED", g_nFailures);
	return g_nFailures ? 1 : 0;
}
