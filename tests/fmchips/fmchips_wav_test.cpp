//
// fmchips_wav_test.cpp
//
// ACRSynth: host test jádra enginu FM Chips (CFMChipsCore + ymfm) – bez Circle,
// v kontejneru mt32pi-build (tests/fmchips/build_fmchips_test.sh).
//
//   fmchips_wav_test <out dir>
//
// Pro každý čip (variantu):
// - ticho na začátku, každý preset zní (A4 a akord), ladění A4 (autokorelace,
//   ±2 %, oktáva nerozhoduje – basy a zvony jsou transponované), uvolnění do ticha
// - bicí na kanálu 10 (kopák, snare, hi-hat, open hat, činel, tom) zní
// - pitch bend +2 půltóny (poměr kmitočtů), velocity 40 tišší než 120
// - knob CC 74 (modulační index) mění barvu (počet průchodů nulou)
// - polyfonie: akord 6 not velocity 127 + snare: špička < 1 (před limiterem)
// - AllSoundOff -> ticho
// - zátěž: CPU na 1 s výstupu 48 kHz (akord + bicí); na konci benchmark všech
//   čipů (všechny kanály, nejlepší ze 3 běhů)
// - RMS akordu C dur (porovnání hlasitosti čipů, Chips[].nGain ve fmchipscore.cpp)
// - demo WAV <out dir>/fmchips_<čip>.wav (melodie přes presety, bicí)
//
// Návratový kód 0 = vše OK, 1 = některá kontrola selhala.
//

#include <algorithm>
#include <chrono>
#include <cstdarg>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#include "synth/fmchips/fmchipscore.h"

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

	uint32_t Msg(uint8_t nStatus, uint8_t nData1, uint8_t nData2 = 0)
	{
		return nStatus | (nData1 << 8) | (nData2 << 16);
	}

	void Render(CFMChipsCore& Core, float nSeconds, std::vector<float>& Out, double* pMicros = nullptr)
	{
		const size_t nFrames = static_cast<size_t>(nSeconds * SampleRate);
		const size_t nStart = Out.size();
		Out.resize(nStart + nFrames * 2);
		const auto Start = std::chrono::steady_clock::now();
		// po blocích 256 vzorků jako v mt32-pi
		for (size_t i = 0; i < nFrames; i += 256)
			Core.Render(&Out[nStart + i * 2], std::min<size_t>(256, nFrames - i));
		if (pMicros)
			*pMicros = std::chrono::duration<double, std::micro>(std::chrono::steady_clock::now() - Start).count();
	}

	std::vector<float> Render(CFMChipsCore& Core, float nSeconds, double* pMicros = nullptr)
	{
		std::vector<float> Out;
		Render(Core, nSeconds, Out, pMicros);
		return Out;
	}

	float Rms(const std::vector<float>& S, size_t nFrom = 0)
	{
		double nSum = 0;
		size_t n = 0;
		for (size_t i = nFrom * 2; i < S.size(); ++i, ++n)
			nSum += S[i] * S[i];
		return n ? static_cast<float>(std::sqrt(nSum / n)) : 0.0f;
	}

	float Peak(const std::vector<float>& S)
	{
		float nPeak = 0;
		for (float x : S)
			nPeak = std::max(nPeak, std::fabs(x));
		return nPeak;
	}

	// Průchody nulou za sekundu (levý kanál) – hrubá míra jasu
	float ZeroCrossings(const std::vector<float>& S)
	{
		unsigned n = 0;
		for (size_t i = 2; i < S.size(); i += 2)
			if ((S[i] >= 0) != (S[i - 2] >= 0))
				++n;
		return n * static_cast<float>(SampleRate) / (S.size() / 2);
	}

	// Základní kmitočet autokorelací (mono, od nFrom, 0,25 s), 0 = nenalezen
	float Pitch(const std::vector<float>& S, size_t nFrom)
	{
		const size_t nLen = SampleRate / 4;
		if (S.size() < (nFrom + nLen + SampleRate / 40) * 2)
			return 0.0f;
		std::vector<float> M(nLen + SampleRate / 40);
		double nMean = 0;
		for (size_t i = 0; i < M.size(); ++i)
			nMean += M[i] = S[(nFrom + i) * 2] + S[(nFrom + i) * 2 + 1];
		nMean /= M.size();
		for (float& x : M)
			x -= static_cast<float>(nMean);

		auto Corr = [&](size_t nLag) {
			double nSum = 0, nA = 0, nB = 0;
			for (size_t i = 0; i < nLen; ++i)
			{
				nSum += M[i] * M[i + nLag];
				nA += M[i] * M[i];
				nB += M[i + nLag] * M[i + nLag];
			}
			return nA > 0 && nB > 0 ? nSum / std::sqrt(nA * nB) : 0.0;
		};

		const size_t nMinLag = SampleRate / 2000, nMaxLag = SampleRate / 50;
		std::vector<double> C(nMaxLag + 2);
		for (size_t nLag = nMinLag; nLag <= nMaxLag + 1; ++nLag)
			C[nLag] = Corr(nLag);
		// první lokální maximum nad 0,8 * globální maximum (ne násobek periody)
		double nBest = 0;
		for (size_t nLag = nMinLag; nLag <= nMaxLag; ++nLag)
			nBest = std::max(nBest, C[nLag]);
		for (size_t nLag = nMinLag + 1; nLag <= nMaxLag; ++nLag)
			if (C[nLag] >= 0.8 * nBest && C[nLag] >= C[nLag - 1] && C[nLag] >= C[nLag + 1])
			{
				const double a = C[nLag - 1], b = C[nLag], c = C[nLag + 1];
				const double nDenominator = a - 2 * b + c;
				const double nShift = nDenominator != 0 ? 0.5 * (a - c) / nDenominator : 0.0;
				return static_cast<float>(SampleRate / (nLag + nShift));
			}
		return 0.0f;
	}

	// Odchylka od A (440 Hz v libovolné oktávě) v poměru, 1 = nenalezeno
	float TuningError(float nHz)
	{
		if (nHz <= 0)
			return 1.0f;
		const float nOctaves = std::log2(nHz / 440.0f);
		return std::fabs(std::exp2(nOctaves - std::round(nOctaves)) - 1.0f);
	}

	void WriteWav(const std::string& Path, const std::vector<float>& S)
	{
		FILE* pFile = fopen(Path.c_str(), "wb");
		if (!pFile)
			return;
		const uint32_t nData = static_cast<uint32_t>(S.size() * 2);
		auto U32 = [&](uint32_t v) { fwrite(&v, 4, 1, pFile); };
		auto U16 = [&](uint16_t v) { fwrite(&v, 2, 1, pFile); };
		fwrite("RIFF", 1, 4, pFile);
		U32(36 + nData);
		fwrite("WAVEfmt ", 1, 8, pFile);
		U32(16);
		U16(1);
		U16(2);
		U32(SampleRate);
		U32(SampleRate * 4);
		U16(4);
		U16(16);
		fwrite("data", 1, 4, pFile);
		U32(nData);
		for (float x : S)
		{
			const float y = x > 1.0f ? 1.0f : (x < -1.0f ? -1.0f : x);
			const int16_t v = static_cast<int16_t>(y * 32767.0f);
			fwrite(&v, 2, 1, pFile);
		}
		fclose(pFile);
	}

	bool HasWord(const char* pName, const char* pWord) { return std::strstr(pName, pWord) != nullptr; }

	void TestChip(CFMChipsCore& Core, unsigned nChip, const std::string& OutDir)
	{
		printf("== %s\n", CFMChipsCore::GetChipName(nChip));
		Check(Core.SetChip(nChip), "SetChip(%u), %u channels", nChip, Core.GetChannelCount());
		Check(Rms(Render(Core, 0.2f)) < 1e-4f, "silence at start (rms %.6f)", Rms(Render(Core, 0.05f)));

		const unsigned nPresets = Core.GetPresetCount();
		Check(nPresets >= 8 && nPresets <= CFMChipsCore::MaxPresets, "%u presets", nPresets);

		for (unsigned p = 0; p < nPresets; ++p)
		{
			const char* pName = Core.GetPresetName(p);
			Core.ShortMessage(Msg(0xC0, static_cast<uint8_t>(p)));
			Check(Core.GetProgram(0) == p, "program change -> %s", pName);

			const bool bDrums = HasWord(pName, "Drums");
			const uint8_t nNote = bDrums ? 38 : 69;
			Core.ShortMessage(Msg(0x90, nNote, 110));
			std::vector<float> S = Render(Core, 0.45f);
			const float nPeak = Peak(S);
			// zvony a kovové nástroje nemají jasnou periodu
			if (!bDrums && !HasWord(pName, "Bell") && !HasWord(pName, "Vibraphone") && !HasWord(pName, "Blip"))
			{
				const float nPitch = Pitch(S, SampleRate / 10);
				Check(TuningError(nPitch) < 0.02f && nPeak > 0.02f, "%-15s A %.1f Hz, peak %.3f", pName, nPitch, nPeak);
			}
			else
				Check(nPeak > 0.02f, "%-15s sounds, peak %.3f", pName, nPeak);

			Core.ShortMessage(Msg(0x80, nNote));
			uint8_t Chord[] = {60, 64, 67};
			if (bDrums)
			{
				Chord[0] = 36;
				Chord[1] = 38;
				Chord[2] = 42;
			}
			for (uint8_t n : Chord)
				Core.ShortMessage(Msg(0x90, n, 100));
			S = Render(Core, 0.3f);
			const float nChordPeak = Peak(S);
			for (uint8_t n : Chord)
				Core.ShortMessage(Msg(0x80, n));
			Render(Core, 2.0f); // uvolnění
			S = Render(Core, 0.2f);
			Check(nChordPeak > 0.02f && Rms(S) < 1e-3f, "%-15s chord peak %.3f, release -> rms %.5f", pName, nChordPeak, Rms(S));
		}
		Core.ShortMessage(Msg(0xC0, 0));

		// bicí na kanálu 10
		const uint8_t DrumKeys[] = {36, 38, 42, 46, 49, 45};
		for (uint8_t n : DrumKeys)
		{
			Core.ShortMessage(Msg(0x99, n, 110));
			const float nPeak = Peak(Render(Core, 0.15f));
			Check(nPeak > 0.02f, "drum key %u, peak %.3f", n, nPeak);
			Core.ShortMessage(Msg(0x89, n));
			Render(Core, 1.6f);
		}

		// pitch bend +2 půltóny
		Core.ShortMessage(Msg(0x90, 57, 110));
		const float nBase = Pitch(Render(Core, 0.4f), SampleRate / 10);
		Core.ShortMessage(Msg(0xE0, 0x7F, 0x7F));
		const float nBent = Pitch(Render(Core, 0.4f), SampleRate / 10);
		Core.ShortMessage(Msg(0xE0, 0x00, 0x40));
		Core.ShortMessage(Msg(0x80, 57));
		Render(Core, 1.0f);
		const float nRatio = nBase > 0 ? nBent / nBase : 0.0f;
		Check(std::fabs(nRatio / 1.1224f - 1.0f) < 0.01f, "pitch bend ratio %.4f (expected 1.1224 = +2 semitones)", nRatio);

		// velocity
		Core.ShortMessage(Msg(0x90, 69, 120));
		const float nLoud = Rms(Render(Core, 0.3f));
		Core.ShortMessage(Msg(0x80, 69));
		Render(Core, 1.0f);
		Core.ShortMessage(Msg(0x90, 69, 40));
		const float nSoft = Rms(Render(Core, 0.3f));
		Core.ShortMessage(Msg(0x80, 69));
		Render(Core, 1.0f);
		Check(nSoft < nLoud * 0.6f && nSoft > 0.0f, "velocity 40 rms %.4f < velocity 120 rms %.4f", nSoft, nLoud);

		// knob K1 = CC 74 (modulační index); YM2413 má jen ROM nástroje
		if (nChip != CFMChipsCore::YM2413)
		{
			auto Brightness = [&](uint8_t nValue) {
				Core.ShortMessage(Msg(0xB0, 74, nValue));
				Core.ShortMessage(Msg(0x90, 45, 110));
				const float n = ZeroCrossings(Render(Core, 0.3f));
				Core.ShortMessage(Msg(0x80, 45));
				Render(Core, 1.0f);
				return n;
			};
			const float nDark = Brightness(0), nBright = Brightness(127);
			Core.ShortMessage(Msg(0xB0, 74, 64));
			Check(nBright > nDark * 1.2f, "CC 74 mod index: zero crossings %.0f/s (0) -> %.0f/s (127)", nDark, nBright);
		}

		// akord velocity 127 přes všechny hlasy + bicí: špička před limiterem, zátěž
		const uint8_t Big[] = {48, 55, 60, 64, 67, 72, 76, 79};
		for (unsigned i = 0; i < std::min<unsigned>(Core.GetChannelCount(), 8); ++i)
			Core.ShortMessage(Msg(0x90, Big[i], 127));
		Core.ShortMessage(Msg(0x99, 36, 127));
		Core.ShortMessage(Msg(0x99, 38, 127));
		double nMicros = 0;
		std::vector<float> Loud = Render(Core, 1.0f, &nMicros);
		Check(Peak(Loud) < 1.0f, "loud chord + drums peak %.3f < 1, %u active channels", Peak(Loud), Core.GetActiveChannels());
		printf("  load: %.2f ms CPU per 1 s of 48 kHz output\n", nMicros / 1000.0);

		Core.AllSoundOff();
		Render(Core, 0.1f);
		const float nOffRms = Rms(Render(Core, 0.2f));
		Check(nOffRms < 1e-4f, "AllSoundOff -> silence (rms %.6f)", nOffRms);

		// hlasitost: akord C dur velocity 100, preset 0
		const uint8_t Chord[] = {60, 64, 67};
		for (uint8_t n : Chord)
			Core.ShortMessage(Msg(0x90, n, 100));
		printf("  level: chord C major RMS %.3f\n", Rms(Render(Core, 0.5f), SampleRate / 10));
		for (uint8_t n : Chord)
			Core.ShortMessage(Msg(0x80, n));
		Render(Core, 1.0f);

		// demo: melodie přes presety + bicí + bas
		std::vector<float> Demo;
		const uint8_t Melody[] = {72, 74, 76, 79, 76, 74, 72, 67};
		Core.ShortMessage(Msg(0xC1, 0)); // bas na kanálu 2
		for (unsigned p = 0; p < nPresets; ++p)
		{
			Core.ShortMessage(Msg(0xC0, static_cast<uint8_t>(p)));
			for (unsigned i = 0; i < 8; ++i)
			{
				if (i % 2 == 0)
					Core.ShortMessage(Msg(0x99, i % 4 == 0 ? 36 : 38, 100));
				Core.ShortMessage(Msg(0x99, 42, 70));
				if (i % 4 == 0)
					Core.ShortMessage(Msg(0x91, static_cast<uint8_t>(i < 4 ? 48 : 43), 100));
				Core.ShortMessage(Msg(0x90, Melody[i], 100));
				Render(Core, 0.18f, Demo);
				Core.ShortMessage(Msg(0x80, Melody[i]));
				if (i % 4 == 3)
					Core.ShortMessage(Msg(0x81, static_cast<uint8_t>(i < 4 ? 48 : 43)));
				Render(Core, 0.04f, Demo);
			}
			Render(Core, 0.3f, Demo);
		}
		Core.AllSoundOff();
		Core.ShortMessage(Msg(0xC0, 0));
		WriteWav(OutDir + "/fmchips_" + CFMChipsCore::GetChipName(nChip) + ".wav", Demo);
	}
}

int main(int argc, char** argv)
{
	const std::string OutDir = argc > 1 ? argv[1] : ".";

	CFMChipsCore Core(SampleRate);
	Check(CFMChipsCore::FindChip("ym2413") == CFMChipsCore::YM2413 && CFMChipsCore::FindChip("xyz") < 0, "FindChip");

	double nWorstMs = 0;
	for (unsigned nChip = 0; nChip < CFMChipsCore::ChipCount; ++nChip)
		TestChip(Core, nChip, OutDir);

	// Zátěž: všechny kanály drží akord (preset 0), nejlepší ze 3 běhů po 1 s
	printf("== load benchmark (all channels sounding, best of 3 x 1 s)\n");
	for (unsigned nChip = 0; nChip < CFMChipsCore::ChipCount; ++nChip)
	{
		Core.SetChip(nChip);
		const uint8_t Notes[] = {48, 55, 60, 64, 67, 72, 76, 79};
		for (uint8_t n : Notes)
			Core.ShortMessage(Msg(0x90, n, 100));
		double nBest = 1e9;
		for (unsigned r = 0; r < 3; ++r)
		{
			double nMicros = 0;
			Render(Core, 1.0f, &nMicros);
			nBest = std::min(nBest, nMicros / 1000.0);
		}
		printf("  %-7s %.2f ms CPU per 1 s of 48 kHz output\n", CFMChipsCore::GetChipName(nChip), nBest);
		nWorstMs = std::max(nWorstMs, nBest);
		Core.AllSoundOff();
	}

	printf("worst load: %.2f ms CPU per 1 s\n", nWorstMs);
	printf("%s (%d failures)\n", nFailures ? "FAILED" : "ALL OK", nFailures);
	return nFailures ? 1 : 0;
}
