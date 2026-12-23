//
// refacedx_wav_test.cpp
//
// Host test nástroje reface DX (CRefaceDXCore + PicoFaceDX) bez Circle:
//   1. tovární banka: 32 hlasů s názvy, program change
//   2. ladění f0 (sinus OP1 přes vlastní .syx): A4, C4, hrubé ladění CC 16, převzorkování
//   3. zpětná vazba ± (CC 12): pila = sudé i liché harmonické, obdélník = liché
//   4. algoritmy 1-12 (CC 80): zvuk, bez NaN, různé barvy
//   5. všechny tovární hlasy: akord, špička, RMS, NaN, doznění po note off
//   6. banky .syx: několik hlasů v souboru, neplatná data
//   7. zátěž: 8 hlasů po 1 s pro každý tovární hlas
// WAVy do <out>: refacedx_presets.wav, refacedx_feedback.wav, refacedx_algorithms.wav
//
// This file is part of ACRSynth (mt32-pi fork), GPLv3+.
//

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#include "dx_engine/RDX_Synth.h"
#include "synth/refacedx/refacedxcore.h"

namespace
{
	constexpr unsigned Rate = 48000;
	int g_nFailures = 0;

	#define CHECK(cond, ...)                                       \
		do                                                         \
		{                                                          \
			if (cond)                                              \
				printf("  ok    ");                                \
			else                                                   \
			{                                                      \
				printf("  FAIL  ");                                \
				++g_nFailures;                                     \
			}                                                      \
			printf(__VA_ARGS__);                                   \
			printf("\n");                                          \
		} while (0)

	uint32_t Note(uint8_t nNote, uint8_t nVel) { return 0x90 | (nNote << 8) | (nVel << 16); }
	uint32_t NoteOff(uint8_t nNote) { return 0x80 | (nNote << 8); }
	uint32_t CC(uint8_t nCC, uint8_t nValue) { return 0xB0 | (nCC << 8) | (nValue << 16); }

	std::vector<float> Render(CRefaceDXCore& Core, float nSeconds)
	{
		std::vector<float> Buffer(static_cast<size_t>(nSeconds * Rate) * 2);
		// Po blocích 100 snímků (jiná délka než blok enginu 64)
		for (size_t nPos = 0; nPos < Buffer.size() / 2; nPos += 100)
			Core.Render(&Buffer[nPos * 2], std::min<size_t>(100, Buffer.size() / 2 - nPos));
		return Buffer;
	}

	float Peak(const std::vector<float>& B)
	{
		float n = 0.0f;
		for (float v : B)
			n = std::max(n, std::fabs(v));
		return n;
	}

	float Rms(const std::vector<float>& B)
	{
		double n = 0.0;
		for (float v : B)
			n += double(v) * v;
		return B.empty() ? 0.0f : float(std::sqrt(n / B.size()));
	}

	bool HasNaN(const std::vector<float>& B)
	{
		for (float v : B)
			if (!std::isfinite(v))
				return true;
		return false;
	}

	// Frekvence levého kanálu z průchodů nulou (s lineární interpolací)
	double Frequency(const std::vector<float>& B, size_t nSkipFrames)
	{
		double nFirst = -1.0, nLast = 0.0;
		int nCount = 0;
		for (size_t i = nSkipFrames + 1; i < B.size() / 2; ++i)
		{
			const float a = B[(i - 1) * 2], b = B[i * 2];
			if (a < 0.0f && b >= 0.0f)
			{
				const double t = (i - 1) + a / double(a - b);
				if (nFirst < 0.0)
					nFirst = t;
				else
					++nCount;
				nLast = t;
			}
		}
		return nCount > 0 ? Rate * nCount / (nLast - nFirst) : 0.0;
	}

	// Amplituda harmonické (Goertzel, levý kanál od nSkip snímků)
	double Harmonic(const std::vector<float>& B, size_t nSkip, double nHz)
	{
		const double w = 2.0 * M_PI * nHz / Rate;
		double s1 = 0.0, s2 = 0.0;
		size_t n = 0;
		for (size_t i = nSkip; i < B.size() / 2; ++i, ++n)
		{
			const double s = B[i * 2] + 2.0 * std::cos(w) * s1 - s2;
			s2 = s1;
			s1 = s;
		}
		return n ? std::sqrt(std::max(0.0, s1 * s1 + s2 * s2 - 2.0 * std::cos(w) * s1 * s2)) * 2.0 / n : 0.0;
	}

	// Jas: podíl energie první diference (strmost) proti signálu
	float Brightness(const std::vector<float>& B)
	{
		double e = 0.0, d = 0.0;
		for (size_t i = 2; i < B.size(); i += 2)
		{
			e += double(B[i]) * B[i];
			const double x = B[i] - B[i - 2];
			d += x * x;
		}
		return e > 0.0 ? float(std::sqrt(d / e)) : 0.0f;
	}

	void Append(std::vector<float>& Out, const std::vector<float>& B) { Out.insert(Out.end(), B.begin(), B.end()); }

	bool WriteWav(const std::string& Path, const std::vector<float>& B)
	{
		FILE* f = fopen(Path.c_str(), "wb");
		if (!f)
			return false;
		const uint32_t nData = static_cast<uint32_t>(B.size() * 2);
		auto U32 = [&](uint32_t v) { fwrite(&v, 4, 1, f); };
		auto U16 = [&](uint16_t v) { fwrite(&v, 2, 1, f); };
		fwrite("RIFF", 1, 4, f); U32(36 + nData); fwrite("WAVEfmt ", 1, 8, f);
		U32(16); U16(1); U16(2); U32(Rate); U32(Rate * 4); U16(4); U16(16);
		fwrite("data", 1, 4, f); U32(nData);
		for (float v : B)
		{
			const float c = v > 1.0f ? 1.0f : (v < -1.0f ? -1.0f : v);
			U16(static_cast<uint16_t>(static_cast<int16_t>(c * 32767.0f)));
		}
		fclose(f);
		return true;
	}

	// Testovací hlas: OP1 sinus (algoritmus 1, ostatní operátory vypnuté nebo potichu)
	RDX_Patch SinePatch(const char* pName, uint8_t nAlgorithm, bool bAllOps)
	{
		RDX_Patch p;
		memset(&p, 0, sizeof(p));
		memset(p.common.voiceName, ' ', 10);
		memcpy(p.common.voiceName, pName, std::min<size_t>(strlen(pName), 10));
		p.common.transpose = 64;
		p.common.monoPoly = RDX_MODE_POLY;
		p.common.pbRange = 66;
		p.common.algorithm = nAlgorithm;
		p.common.lfoSpeed = 64;
		for (int i = 0; i < 4; ++i)
		{
			p.common.pegRate[i] = 64;
			p.common.pegLevel[i] = 64;
		}
		for (int i = 0; i < 4; ++i)
		{
			RDX_OpParams& o = p.ops[i];
			o.enable = (i == 0 || bAllOps) ? 1 : 0;
			const uint8_t Rates[4] = {127, 64, 64, 80};
			const uint8_t Levels[4] = {127, 127, 127, 0};
			memcpy(o.egRate, Rates, 4);
			memcpy(o.egLevel, Levels, 4);
			o.outLevel = i == 0 ? 127 : (bAllOps ? 100 : 0);
			o.freqCoarse = static_cast<uint8_t>(i + 1);
			o.freqDetune = 64;
		}
		return p;
	}

	std::vector<uint8_t> ToSyx(std::vector<RDX_Patch> Patches)
	{
		std::vector<uint8_t> Out;
		for (RDX_Patch& p : Patches)
		{
			uint8_t Buffer[512];
			uint32_t nLen = 0;
			patchToSyx(p, Buffer, nLen);
			Out.insert(Out.end(), Buffer, Buffer + nLen);
		}
		return Out;
	}

	std::vector<float> PlayNote(CRefaceDXCore& Core, uint8_t nNote, float nSeconds)
	{
		Core.ShortMessage(Note(nNote, 100));
		std::vector<float> B = Render(Core, nSeconds);
		Core.ShortMessage(NoteOff(nNote));
		Render(Core, 0.3f);
		return B;
	}
}

int main(int argc, char** argv)
{
	const std::string OutDir = argc > 1 ? argv[1] : ".";
	char Name[64];

	CRefaceDXCore Core(Rate);
	const char* pError = Core.Initialize();
	CHECK(!pError, "Initialize (%s)", pError ? pError : "OK");
	if (pError)
		return 1;

	printf("1. Tovární banka\n");
	CHECK(Core.GetPresetCount() == 32, "32 factory voices (%u)", Core.GetPresetCount());
	Core.GetPresetName(0, Name, sizeof(Name));
	CHECK(!strcmp(Name, "1-1 DigiChord"), "voice 0 = '%s'", Name);
	Core.GetPresetName(31, Name, sizeof(Name));
	CHECK(!strcmp(Name, "4-8 Chopper"), "voice 31 = '%s'", Name);
	unsigned nNamed = 0;
	for (unsigned i = 0; i < 32; ++i)
	{
		Core.GetPresetName(i, Name, sizeof(Name));
		nNamed += strlen(Name) > 4;
	}
	CHECK(nNamed == 32, "all voices have names (%u)", nNamed);
	Core.ShortMessage(0xC0 | (5 << 8));
	CHECK(Core.GetPreset() == 5, "program change 5 -> voice 5 (%u)", Core.GetPreset());
	Core.ShortMessage(0xC0 | (40 << 8));
	CHECK(Core.GetPreset() == 5, "program change 40 ignored (%u)", Core.GetPreset());

	printf("2. Ladění (sinus OP1, 44,1 kHz -> 48 kHz)\n");
	std::vector<uint8_t> Syx = ToSyx({SinePatch("TestSine", 0, false)});
	pError = Core.LoadBank(Syx.data(), Syx.size());
	CHECK(!pError && Core.GetPresetCount() == 1, "own .syx voice loaded (%u)", Core.GetPresetCount());
	std::vector<float> B = PlayNote(Core, 69, 1.0f);
	double f = Frequency(B, Rate / 5);
	CHECK(std::fabs(f - 440.0) < 0.5, "A4 = %.2f Hz", f);
	const double nH2 = Harmonic(B, Rate / 5, 880.0) / Harmonic(B, Rate / 5, 440.0);
	CHECK(nH2 < 0.01, "pure sine (H2/H1 %.4f)", nH2);
	CHECK(Peak(B) > 0.05f && Peak(B) < 1.0f, "sine peak %.3f", Peak(B));
	B = PlayNote(Core, 60, 1.0f);
	f = Frequency(B, Rate / 5);
	CHECK(std::fabs(f - 261.63) < 0.4, "C4 = %.2f Hz", f);
	Core.ShortMessage(CC(16, 8)); // OP1 coarse 2
	B = PlayNote(Core, 69, 1.0f);
	f = Frequency(B, Rate / 5);
	CHECK(std::fabs(f - 880.0) < 1.0, "CC 16 = 8 -> coarse 2: %.2f Hz", f);
	Core.ShortMessage(CC(16, 4));
	Core.ShortMessage(0xE0 | (0x7F << 8) | (0x7F << 16)); // pitch bend nahoru (rozsah 2)
	B = PlayNote(Core, 69, 1.0f);
	f = Frequency(B, Rate / 5);
	CHECK(std::fabs(f - 493.88) < 1.5, "pitch bend +2 semitones: %.2f Hz", f);
	Core.ShortMessage(0xE0 | (0x40 << 16));

	printf("3. Zpětná vazba ± (CC 12)\n");
	std::vector<float> FeedbackWav;
	B = PlayNote(Core, 57, 1.0f);
	Append(FeedbackWav, B);
	const float nSine = Brightness(B);
	Core.ShortMessage(CC(12, 127)); // pila
	B = PlayNote(Core, 57, 1.0f);
	Append(FeedbackWav, B);
	const float nSaw = Brightness(B);
	const double nSawH2 = Harmonic(B, Rate / 5, 440.0) / Harmonic(B, Rate / 5, 220.0);
	const double nSawH3 = Harmonic(B, Rate / 5, 660.0) / Harmonic(B, Rate / 5, 220.0);
	Core.ShortMessage(CC(12, 0)); // obdélník
	B = PlayNote(Core, 57, 1.0f);
	Append(FeedbackWav, B);
	const float nSquare = Brightness(B);
	const double nSqH2 = Harmonic(B, Rate / 5, 440.0) / Harmonic(B, Rate / 5, 220.0);
	const double nSqH3 = Harmonic(B, Rate / 5, 660.0) / Harmonic(B, Rate / 5, 220.0);
	printf("        brightness sine %.4f saw %.4f square %.4f\n", nSine, nSaw, nSquare);
	printf("        saw H2/H1 %.3f H3/H1 %.3f, square H2/H1 %.3f H3/H1 %.3f\n", nSawH2, nSawH3, nSqH2, nSqH3);
	CHECK(nSaw > 2.0f * nSine, "positive feedback brightens (saw)");
	CHECK(nSquare > 2.0f * nSine, "negative feedback brightens (square)");
	CHECK(nSawH2 > 0.2, "saw has even harmonics (H2/H1 %.3f)", nSawH2);
	CHECK(nSqH2 < 0.5 * nSawH2 && nSqH3 > 0.1, "square: odd harmonics dominate (H2 %.3f, H3 %.3f)", nSqH2, nSqH3);
	CHECK(!HasNaN(FeedbackWav), "no NaN");
	Core.ShortMessage(CC(12, 64));
	B = PlayNote(Core, 57, 1.0f);
	CHECK(std::fabs(Brightness(B) - nSine) < 0.1f * nSine, "CC 12 = 64 -> no feedback again");
	snprintf(Name, sizeof(Name), "%s/refacedx_feedback.wav", OutDir.c_str());
	WriteWav(Name, FeedbackWav);

	printf("4. Algoritmy (CC 80)\n");
	Syx = ToSyx({SinePatch("AllOps", 0, true)});
	Core.LoadBank(Syx.data(), Syx.size());
	std::vector<float> AlgoWav;
	float Bright[12];
	bool bAllOk = true;
	for (unsigned a = 0; a < 12; ++a)
	{
		Core.ShortMessage(CC(80, static_cast<uint8_t>(std::min(127u, (a * 128 + 127) / 12))));
		CHECK(Core.GetAlgorithm() == a, "CC 80 -> algorithm %u (%u)", a + 1, Core.GetAlgorithm());
		B = PlayNote(Core, 57, 0.6f);
		Append(AlgoWav, B);
		Bright[a] = Brightness(B);
		const bool bOk = !HasNaN(B) && Peak(B) > 0.02f && Peak(B) < 1.5f;
		bAllOk &= bOk;
		printf("        algorithm %2u: peak %.3f brightness %.3f%s\n", a + 1, Peak(B), Bright[a], bOk ? "" : "  <-- !");
	}
	CHECK(bAllOk, "all 12 algorithms sound, no NaN");
	CHECK(Bright[0] > 1.5f * Bright[11], "serial chain (1) brighter than all carriers (12): %.3f / %.3f", Bright[0], Bright[11]);
	snprintf(Name, sizeof(Name), "%s/refacedx_algorithms.wav", OutDir.c_str());
	WriteWav(Name, AlgoWav);

	printf("5. Tovární hlasy (akord 4 noty, 1,5 s + 2,5 s doznění)\n");
	Core.LoadFactory();
	std::vector<float> PresetWav;
	float nMaxPeak = 0.0f;
	bool bNaN = false, bSilent = false, bTail = false;
	for (unsigned i = 0; i < Core.GetPresetCount(); ++i)
	{
		Core.SelectPreset(i);
		const uint8_t Chord[4] = {48, 55, 60, 64};
		for (uint8_t n : Chord)
			Core.ShortMessage(Note(n, 100));
		B = Render(Core, 1.5f);
		for (uint8_t n : Chord)
			Core.ShortMessage(NoteOff(n));
		std::vector<float> Tail = Render(Core, 2.5f);
		Append(PresetWav, B);
		Append(PresetWav, std::vector<float>(Tail.begin(), Tail.begin() + Rate)); // 0,5 s doznění do WAV
		const std::vector<float> End(Tail.end() - Rate / 5, Tail.end());
		Core.GetPresetName(i, Name, sizeof(Name));
		printf("        %-16s peak %.3f rms %.3f, end rms %.5f, voices %u\n", Name, Peak(B), Rms(B), Rms(End),
		       Core.GetActiveVoices());
		nMaxPeak = std::max(nMaxPeak, Peak(B));
		bNaN |= HasNaN(B) || HasNaN(Tail);
		bSilent |= Peak(B) < 0.01f;
		bTail |= Rms(End) > 0.01f;
		Core.AllSoundOff();
		Render(Core, 0.5f);
	}
	CHECK(!bNaN, "no NaN in factory voices");
	CHECK(!bSilent, "every factory voice sounds");
	CHECK(!bTail, "every voice decays after note off (2.5 s)");
	CHECK(nMaxPeak < 1.5f, "max peak %.3f", nMaxPeak);
	snprintf(Name, sizeof(Name), "%s/refacedx_presets.wav", OutDir.c_str());
	WriteWav(Name, PresetWav);

	printf("6. Banky .syx\n");
	Syx = ToSyx({SinePatch("One", 0, false), SinePatch("Two", 4, true), SinePatch("Three", 11, true)});
	CHECK(CRefaceDXCore::CountVoices(Syx.data(), Syx.size()) == 3, "3 voices in one file");
	CHECK(!Core.LoadBank(Syx.data(), Syx.size()) && Core.GetPresetCount() == 3, "bank of 3 loaded");
	Core.GetPresetName(2, Name, sizeof(Name));
	CHECK(!strcmp(Name, "1-3 Three"), "voice 2 = '%s'", Name);
	std::vector<uint8_t> Bad(Syx.begin(), Syx.begin() + Syx.size() / 3 - 20); // bez patičky a operátoru
	CHECK(CRefaceDXCore::CountVoices(Bad.data(), Bad.size()) == 0, "incomplete voice rejected");
	CHECK(Core.LoadBank(Bad.data(), Bad.size()) != nullptr && Core.GetPresetCount() == 3, "invalid file keeps the bank");
	Syx[30] ^= 1; // chyba kontrolního součtu v common bloku prvního hlasu
	CHECK(CRefaceDXCore::CountVoices(Syx.data(), Syx.size()) == 2, "bad checksum drops the voice");

	printf("7. Zátěž (8 hlasů, 1 s výstupu)\n");
	Core.LoadFactory();
	double nMax = 0.0, nSum = 0.0;
	unsigned nWorst = 0;
	for (unsigned i = 0; i < Core.GetPresetCount(); ++i)
	{
		Core.SelectPreset(i);
		for (uint8_t n = 0; n < 8; ++n)
			Core.ShortMessage(Note(static_cast<uint8_t>(48 + n * 3), 100));
		Render(Core, 0.1f);
		const unsigned nVoices = Core.GetActiveVoices();
		const auto t0 = std::chrono::steady_clock::now();
		B = Render(Core, 1.0f);
		const double s = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
		if (s > nMax)
		{
			nMax = s;
			nWorst = i;
		}
		nSum += s;
		if (nVoices < 8 && Core.GetPresetCount())
		{
			Core.GetPresetName(i, Name, sizeof(Name));
			printf("        %s: %u voices (mono)\n", Name, nVoices);
		}
		Core.AllSoundOff();
		Render(Core, 0.3f);
	}
	Core.GetPresetName(nWorst, Name, sizeof(Name));
	printf("        CPU per 1 s: average %.4f s, max %.4f s (%s)\n", nSum / Core.GetPresetCount(), nMax, Name);
	{
		const auto t0 = std::chrono::steady_clock::now();
		Render(Core, 1.0f);
		printf("        after all sound off (release tails of %s): %.4f s\n", Name,
		       std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count());
		// Bez efektů (vlastní hlas, oba sloty Thru): jen převzorkování a prázdné hlasy
		Syx = ToSyx({SinePatch("NoFX", 0, true)});
		Core.LoadBank(Syx.data(), Syx.size());
		const auto t1 = std::chrono::steady_clock::now();
		Render(Core, 1.0f);
		printf("        idle (no voices, no effects): %.4f s\n", std::chrono::duration<double>(std::chrono::steady_clock::now() - t1).count());
		for (uint8_t n = 0; n < 8; ++n)
			Core.ShortMessage(Note(static_cast<uint8_t>(48 + n * 3), 100));
		const auto t2 = std::chrono::steady_clock::now();
		Render(Core, 1.0f);
		printf("        8 voices 4 operators, no effects: %.4f s\n", std::chrono::duration<double>(std::chrono::steady_clock::now() - t2).count());
	}
	{
		// Cena jednotlivých efektů (slot 1, bez hlasů)
		const char* const FxNames[8] = {"thru", "distortion", "touch wah", "chorus", "flanger", "phaser", "delay", "reverb"};
		printf("        effect in slot 1, no voices (s per 1 s):");
		for (uint8_t t = 1; t < 8; ++t)
		{
			RDX_Patch p = SinePatch("Fx", 0, false);
			p.common.effects[0][0] = t;
			p.common.effects[0][1] = 64;
			p.common.effects[0][2] = 64;
			Syx = ToSyx({p});
			Core.LoadBank(Syx.data(), Syx.size());
			Render(Core, 0.1f);
			const auto t3 = std::chrono::steady_clock::now();
			Render(Core, 1.0f);
			printf(" %s %.4f;", FxNames[t], std::chrono::duration<double>(std::chrono::steady_clock::now() - t3).count());
		}
		printf("\n");
	}
	CHECK(nMax < 0.2, "8 voices < 20 %% of real time on the PC");

	printf("%s (%d failures)\n", g_nFailures ? "FAILED" : "ALL OK", g_nFailures);
	return g_nFailures ? 1 : 0;
}
