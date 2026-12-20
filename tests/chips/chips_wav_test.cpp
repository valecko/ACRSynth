//
// chips_wav_test.cpp
//
// ACRSynth: host test jádra enginu Chips (CChipsCore + čipy z ACRComp) – bez
// Circle, v kontejneru mt32pi-build (tests/chips/build_chips_test.sh).
//
//   chips_wav_test <out dir>
//
// Pro každý čip (variantu):
// - ticho na začátku, každý preset zní (A4, akord), ladění A4 (autokorelace,
//   +-2 %) u presetů bez arpeggia a sweepu, uvolnění do ticha
// - presety s obálkou čipu (HW Pluck / Stutter / Swell): tvar hlasitosti v čase
// - bicí na kanálu 10 (kopák, malý buben, hi-hat) zní
// - pitch bend +2 půltóny (poměr kmitočtů)
// - akord 4 not velocity 127 + bicí: špička < 1 (před limiterem obalu)
// - AllSoundOff -> ticho
// - zátěž: CPU na 1 s výstupu 48 kHz (akord + bicí)
// - RMS akordu C dur (porovnání hlasitosti čipů, CChipsCore Chips[].nGain)
// - demo WAV <out dir>/chips_<čip>.wav (melodie přes presety, bicí, arpeggio)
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

#include "synth/chips/chipscore.h"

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

	void Render(CChipsCore& Core, float nSeconds, std::vector<float>& Out, double* pMicros = nullptr)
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

	std::vector<float> Render(CChipsCore& Core, float nSeconds, double* pMicros = nullptr)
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
		{
			if (!std::isfinite(x))
				return 1e9f; // NaN / nekonečno = chyba (kontroly špičky selžou)
			nPeak = std::max(nPeak, std::fabs(x));
		}
		return nPeak;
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

	// RMS stereo signálu v okně (sekundy)
	float WindowRms(const std::vector<float>& S, float nFrom, float nTo)
	{
		const size_t a = static_cast<size_t>(nFrom * SampleRate) * 2, b = static_cast<size_t>(nTo * SampleRate) * 2;
		double nSum = 0;
		for (size_t i = a; i < b && i < S.size(); ++i)
			nSum += S[i] * S[i];
		return b > a ? static_cast<float>(std::sqrt(nSum / (b - a))) : 0.0f;
	}

	// Presety s hardwarovou obálkou: hlasitost musí v čase měnit čip
	void TestHwEnvelopes(CChipsCore& Core)
	{
		for (unsigned p = 0; p < Core.GetPresetCount(); ++p)
		{
			const char* pName = Core.GetPresetName(p);
			if (!HasWord(pName, "HW "))
				continue;
			Core.ShortMessage(Msg(0xC0, static_cast<uint8_t>(p)));
			Core.ShortMessage(Msg(0x90, 69, 110));
			const std::vector<float> S = Render(Core, 0.6f);
			Core.ShortMessage(Msg(0x80, 69));
			Render(Core, 0.5f);
			if (HasWord(pName, "Pluck"))
			{
				const float a = WindowRms(S, 0.01f, 0.05f), b = WindowRms(S, 0.17f, 0.21f);
				Check(a > 0.02f && b < a * 0.5f, "%-17s decays: rms %.3f -> %.3f", pName, a, b);
			}
			else if (HasWord(pName, "Stutter"))
			{
				// opakovaný pokles 125 ms: okna 10 ms mezi 0,1 a 0,6 s kolísají
				float nMin = 1.0f, nMax = 0.0f;
				for (float t = 0.1f; t < 0.59f; t += 0.01f)
				{
					const float r = WindowRms(S, t, t + 0.01f);
					nMin = std::min(nMin, r);
					nMax = std::max(nMax, r);
				}
				Check(nMax > 0.02f && nMin < nMax * 0.35f, "%-17s repeats: rms min %.3f, max %.3f", pName, nMin, nMax);
			}
			else
			{
				const float a = WindowRms(S, 0.01f, 0.05f), b = WindowRms(S, 0.52f, 0.58f);
				Check(b > 0.02f && a < b * 0.5f, "%-17s swells: rms %.3f -> %.3f", pName, a, b);
			}
		}
		Core.ShortMessage(Msg(0xC0, 0));
	}

	void TestChip(CChipsCore& Core, unsigned nChip, const std::string& OutDir, double& nWorstMs)
	{
		printf("== %s\n", CChipsCore::GetChipName(nChip));
		Check(Core.SetChip(nChip), "SetChip(%u)", nChip);
		Check(Rms(Render(Core, 0.2f)) < 1e-4f, "silence at start");

		const unsigned nPresets = Core.GetPresetCount();
		Check(nPresets >= 8 && nPresets <= CChipsCore::MaxPresets, "%u presets", nPresets);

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
			if (!bDrums && !HasWord(pName, "Arp") && !HasWord(pName, "Laser") && !HasWord(pName, "Pluck"))
			{
				const float nPitch = Pitch(S, SampleRate / 10);
				Check(std::fabs(nPitch / 440.0f - 1.0f) < 0.02f, "%-17s A4 %.1f Hz, peak %.3f", pName, nPitch, nPeak);
			}
			else
				Check(nPeak > 0.02f, "%-17s sounds, peak %.3f", pName, nPeak);

			Core.ShortMessage(Msg(0x80, nNote));
			const uint8_t Chord[] = {60, 64, 67};
			for (uint8_t n : Chord)
				Core.ShortMessage(Msg(0x90, n, 100));
			S = Render(Core, 0.3f);
			const float nChordPeak = Peak(S);
			for (uint8_t n : Chord)
				Core.ShortMessage(Msg(0x80, n));
			Render(Core, 1.2f); // uvolnění + echo
			S = Render(Core, 0.2f);
			Check(nChordPeak > 0.02f && Rms(S) < 1e-3f, "%-17s chord peak %.3f, release -> rms %.5f", pName, nChordPeak, Rms(S));
		}
		Core.ShortMessage(Msg(0xC0, 0));
		TestHwEnvelopes(Core);

		// bicí na kanálu 10
		const uint8_t DrumKeys[] = {36, 38, 42, 46, 49, 45};
		for (uint8_t n : DrumKeys)
		{
			Core.ShortMessage(Msg(0x99, n, 110));
			const float nPeak = Peak(Render(Core, 0.15f));
			Check(nPeak > 0.02f, "drum key %u, peak %.3f", n, nPeak);
			Render(Core, 0.8f);
		}

		// pitch bend +2 půltóny
		Core.ShortMessage(Msg(0x90, 57, 110));
		const float nBase = Pitch(Render(Core, 0.4f), SampleRate / 10);
		Core.ShortMessage(Msg(0xE0, 0x7F, 0x7F));
		const float nBent = Pitch(Render(Core, 0.4f), SampleRate / 10);
		Core.ShortMessage(Msg(0xE0, 0x00, 0x40));
		Core.ShortMessage(Msg(0x80, 57));
		Render(Core, 0.5f);
		const float nRatio = nBase > 0 ? nBent / nBase : 0.0f;
		Check(std::fabs(nRatio / 1.1224f - 1.0f) < 0.01f, "pitch bend ratio %.4f (expected 1.1224 = +2 semitones)", nRatio);

		// unisono A4 na všech kanálech čipu (každý MIDI kanál = vlastní hlas, preset 0):
		// ladění i kanálů, které jednotlivá nota nepoužije (rozšiřující čipy za APU)
		for (uint8_t c = 0, n = 0; n < Core.GetChannelCount() && c < 16; ++c)
			if (c != 9)
			{
				Core.ShortMessage(Msg(0x90 | c, 69, 100));
				++n;
			}
		const unsigned nUnison = Core.GetActiveChannels();
		const float nUnisonPitch = Pitch(Render(Core, 0.4f), SampleRate / 10);
		Check(std::fabs(nUnisonPitch / 440.0f - 1.0f) < 0.02f, "unison A4 on %u channels %.1f Hz", nUnison, nUnisonPitch);
		Core.AllSoundOff();
		Render(Core, 0.2f);

		// akord velocity 127 + bicí: špička před limiterem, zátěž
		const uint8_t Big[] = {48, 60, 64, 67, 72, 76};
		for (uint8_t n : Big)
			Core.ShortMessage(Msg(0x90, n, 127));
		Core.ShortMessage(Msg(0x99, 38, 127));
		double nMicros = 0;
		std::vector<float> Loud = Render(Core, 1.0f, &nMicros);
		Check(Peak(Loud) < 1.0f, "loud chord + snare peak %.3f < 1", Peak(Loud));
		printf("  load: %.2f ms CPU per 1 s of 48 kHz output\n", nMicros / 1000.0);
		nWorstMs = std::max(nWorstMs, nMicros / 1000.0);

		Core.AllSoundOff();
		Render(Core, 0.1f);
		Check(Rms(Render(Core, 0.2f)) < 1e-4f, "AllSoundOff -> silence");

		// hlasitost: akord C dur velocity 100, preset 0
		const uint8_t Chord[] = {60, 64, 67};
		for (uint8_t n : Chord)
			Core.ShortMessage(Msg(0x90, n, 100));
		printf("  level: chord C major RMS %.3f\n", Rms(Render(Core, 0.5f), SampleRate / 10));
		for (uint8_t n : Chord)
			Core.ShortMessage(Msg(0x80, n));
		Render(Core, 0.5f);

		// demo: melodie přes presety + bicí + bas
		std::vector<float> Demo;
		const uint8_t Melody[] = {72, 74, 76, 79, 76, 74, 72, 67};
		for (unsigned p = 0; p < nPresets; ++p)
		{
			Core.ShortMessage(Msg(0xC0, static_cast<uint8_t>(p)));
			const bool bChord = HasWord(Core.GetPresetName(p), "Chord");
			for (unsigned i = 0; i < 8; ++i)
			{
				if (i % 2 == 0)
					Core.ShortMessage(Msg(0x99, i % 4 == 0 ? 36 : 38, 100));
				Core.ShortMessage(Msg(0x99, 42, 70));
				if (bChord)
				{
					for (uint8_t n : {60, 64, 67})
						Core.ShortMessage(Msg(0x90, static_cast<uint8_t>(n + (i / 4) * 5), 100));
					Render(Core, 0.18f, Demo);
					for (uint8_t n : {60, 64, 67})
						Core.ShortMessage(Msg(0x80, static_cast<uint8_t>(n + (i / 4) * 5)));
				}
				else
				{
					Core.ShortMessage(Msg(0x90, Melody[i], 100));
					Render(Core, 0.18f, Demo);
					Core.ShortMessage(Msg(0x80, Melody[i]));
				}
				Render(Core, 0.04f, Demo);
			}
			Render(Core, 0.3f, Demo);
		}
		Core.ShortMessage(Msg(0xC0, 0));
		std::string Name = CChipsCore::GetChipName(nChip);
		for (char& c : Name)
			if (c == ' ' || c == '-')
				c = '_';
		WriteWav(OutDir + "/chips_" + Name + ".wav", Demo);
	}
}

int main(int argc, char** argv)
{
	const std::string OutDir = argc > 1 ? argv[1] : ".";

	CChipsCore Core(SampleRate);
	Check(CChipsCore::FindChip("nes") == CChipsCore::NesApu && CChipsCore::FindChip("xyz") < 0, "FindChip");

	double nWorstMs = 0;
	for (unsigned nChip = 0; nChip < CChipsCore::ChipCount; ++nChip)
		TestChip(Core, nChip, OutDir, nWorstMs);

	printf("worst load: %.2f ms CPU per 1 s\n", nWorstMs);
	printf("%s (%d failures)\n", nFailures ? "FAILED" : "ALL OK", nFailures);
	return nFailures ? 1 : 0;
}
