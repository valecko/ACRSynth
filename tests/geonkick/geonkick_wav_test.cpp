//
// geonkick_wav_test.cpp
//
// Host test enginu Geonkick (CGeonkickCore) bez Circle:
//   1. render každého nástroje (percussion) z presetů: délka, ne-ticho, špička,
//      bez NaN, deterministický (dva rendery stejné)
//   2. render celých kitů: doba renderu (odhad pro Pi 3), paměť
//   3. přehrávání kitu z MIDI: noty GM, kanál 10, velocity, dušení hi-hatu
//   4. knoby a táhla: ladění, decay, tón, úroveň, skupiny, výběr nástroje
//   5. zátěž přehrávání: plný kit (32 hlasů) na 1 s zvuku
// Výstup: <out>/*.wav (každý kit jako sled nástrojů), výsledek na stdout,
// návratový kód = počet chyb.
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

#include "synth/geonkick/geonkickcore.h"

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

	void WriteWav(const std::string& Name, const std::vector<float>& Stereo)
	{
		const std::string Path = g_OutDir + "/" + Name;
		FILE* f = fopen(Path.c_str(), "wb");
		if (!f)
			return;
		const uint32_t nData = static_cast<uint32_t>(Stereo.size() * 2);
		const uint32_t nRiff = 36 + nData;
		const uint16_t fmt[] = {1, 2};
		const uint32_t nRate = Rate, nByteRate = Rate * 4;
		const uint16_t nAlign = 4, nBits = 16;
		const uint32_t nFmtSize = 16;
		fwrite("RIFF", 1, 4, f); fwrite(&nRiff, 4, 1, f); fwrite("WAVEfmt ", 1, 8, f);
		fwrite(&nFmtSize, 4, 1, f); fwrite(fmt, 2, 2, f); fwrite(&nRate, 4, 1, f); fwrite(&nByteRate, 4, 1, f);
		fwrite(&nAlign, 2, 1, f); fwrite(&nBits, 2, 1, f); fwrite("data", 1, 4, f); fwrite(&nData, 4, 1, f);
		for (float s : Stereo)
		{
			const float c = s < -1.0f ? -1.0f : (s > 1.0f ? 1.0f : s);
			const int16_t v = static_cast<int16_t>(c * 32767.0f);
			fwrite(&v, 2, 1, f);
		}
		fclose(f);
	}

	uint32_t Msg(uint8_t s, uint8_t d1, uint8_t d2) { return s | (d1 << 8) | (d2 << 16); }

	// Render jádra do stereo bufferu (bloky 256 rámců)
	void Render(CGeonkickCore& Core, std::vector<float>& Out, float nSeconds)
	{
		const size_t n = static_cast<size_t>(nSeconds * Rate);
		float Buf[256 * 2];
		size_t nDone = 0;
		while (nDone < n)
		{
			const size_t c = n - nDone < 256 ? n - nDone : 256;
			Core.Render(Buf, c);
			Out.insert(Out.end(), Buf, Buf + c * 2);
			nDone += c;
		}
	}

	float Peak(const std::vector<float>& x, size_t a = 0, size_t b = SIZE_MAX)
	{
		float p = 0.0f;
		for (size_t i = a; i < x.size() && i < b; ++i)
			p = std::max(p, std::fabs(x[i]));
		return p;
	}

	float Rms(const std::vector<float>& x, size_t a = 0, size_t b = SIZE_MAX)
	{
		double s = 0.0;
		size_t n = 0;
		for (size_t i = a; i < x.size() && i < b; ++i, ++n)
			s += static_cast<double>(x[i]) * x[i];
		return n ? static_cast<float>(std::sqrt(s / n)) : 0.0f;
	}

	// Energie rozdílu sousedních vzorků (hrubá míra výšek)
	float Hf(const std::vector<float>& x, size_t a, size_t b)
	{
		double s = 0.0;
		for (size_t i = a + 2; i < x.size() && i < b; i += 2)
		{
			const double d = x[i] - x[i - 2];
			s += d * d;
		}
		return static_cast<float>(std::sqrt(s));
	}

	// Poslední vzorek nad prahem (délka znějícího zvuku v rámcích, levý kanál)
	size_t Tail(const std::vector<float>& x, float nThreshold)
	{
		for (size_t i = x.size(); i >= 2; i -= 2)
			if (std::fabs(x[i - 2]) > nThreshold)
				return i / 2;
		return 0;
	}

	int FindSlot(const CGeonkickCore& Core, uint8_t nNote)
	{
		for (unsigned s = 0; s < Core.GetSlotCount(); ++s)
			if (Core.GetSlot(s)->nNote == nNote)
				return static_cast<int>(s);
		return -1;
	}

	bool InstallKit(CGeonkickCore& Core, unsigned nKit, double* pMillis = nullptr)
	{
		const auto t0 = std::chrono::steady_clock::now();
		CGeonkickCore::TBank* pBank = Core.RenderKit(nKit);
		const auto t1 = std::chrono::steady_clock::now();
		if (pMillis)
			*pMillis = std::chrono::duration<double, std::milli>(t1 - t0).count();
		if (!pBank)
			return false;
		CGeonkickCore::FreeBank(Core.InstallKit(pBank));
		return true;
	}

	// Jedna nota na kanálu 10 a render
	std::vector<float> Hit(CGeonkickCore& Core, uint8_t nNote, uint8_t nVelocity, float nSeconds)
	{
		std::vector<float> Out;
		Core.AllSoundOff();
		Core.ShortMessage(Msg(0x99, nNote, nVelocity));
		Render(Core, Out, nSeconds);
		return Out;
	}
}

int main(int argc, char** argv)
{
	g_OutDir = argc > 1 ? argv[1] : ".";
	CGeonkickCore Core(Rate);
	Check(Core.IsReady(), "jádro vytvořeno (objekty DSP)");
	if (!Core.IsReady())
		return 1;

	// 1. Každý nástroj
	printf("1. Render nástrojů (%u)\n", CGeonkickCore::GetPercussionCount());
	{
		unsigned nBad = 0, nSilent = 0, nNaN = 0, nLen = 0, nDiff = 0;
		double nTotalMs = 0.0, nTotalSec = 0.0, nWorst = 0.0;
		const char* pWorst = "";
		std::vector<float> A(Rate * 4 + 1), B(Rate * 4 + 1);
		for (unsigned p = 0; p < CGeonkickCore::GetPercussionCount(); ++p)
		{
			const TGeonkickPercussion& Perc = CGeonkickCore::GetPercussion(p);
			const auto t0 = std::chrono::steady_clock::now();
			const size_t n = Core.RenderPercussion(Perc, A.data(), A.size());
			const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
			Core.RenderPercussion(Perc, B.data(), B.size());

			nTotalMs += ms;
			nTotalSec += static_cast<double>(n) / Rate;
			if (ms / (static_cast<double>(n) / Rate) > nWorst)
			{
				nWorst = ms / (static_cast<double>(n) / Rate);
				pWorst = Perc.pName;
			}

			const size_t nExpect = static_cast<size_t>(Perc.nLength * Rate);
			float nPeak = 0.0f;
			bool bNaN = false;
			for (size_t i = 0; i < n; ++i)
			{
				bNaN |= std::isnan(A[i]);
				nPeak = std::max(nPeak, std::fabs(A[i]));
			}
			const bool bSame = !memcmp(A.data(), B.data(), n * sizeof(float));
			if (n != nExpect) ++nLen;
			if (bNaN) ++nNaN;
			if (nPeak < 1e-3f) ++nSilent;
			if (!bSame) ++nDiff;
			if (n != nExpect || bNaN || nPeak < 1e-3f || nPeak > 1.0f || !bSame)
			{
				++nBad;
				printf("     %-24s len %zu/%zu peak %.4f nan %d same %d\n", Perc.pName, n, nExpect, nPeak, bNaN, bSame);
			}
		}
		char Text[160];
		snprintf(Text, sizeof(Text), "všechny nástroje: délka, ne-ticho, špička <= 1, bez NaN, deterministické (chyb %u: ticho %u, NaN %u, délka %u, rozdíl %u)",
		         nBad, nSilent, nNaN, nLen, nDiff);
		Check(nBad == 0, Text);
		printf("     render: %.0f ms na %.1f s zvuku = %.2f ms/s (nejhorší %s %.1f ms/s)\n",
		       nTotalMs, nTotalSec, nTotalMs / nTotalSec, pWorst, nWorst);
	}

	// 2. Kity: doba renderu a WAV (sled nástrojů po 0,6 s)
	printf("2. Render kitů (%u)\n", CGeonkickCore::GetKitCount());
	for (unsigned k = 0; k < CGeonkickCore::GetKitCount(); ++k)
	{
		double ms = 0.0;
		const bool bOk = InstallKit(Core, k, &ms);
		size_t nBytes = 0;
		std::vector<float> Out;
		for (unsigned s = 0; s < Core.GetSlotCount(); ++s)
		{
			Core.ShortMessage(Msg(0x99, Core.GetSlot(s)->nNote, 110));
			Render(Core, Out, 0.6f);
		}
		Render(Core, Out, 1.0f);
		const TGeonkickKit& Kit = CGeonkickCore::GetKit(k);
		for (unsigned s = 0; s < Kit.nSlots; ++s)
			nBytes += static_cast<size_t>(CGeonkickCore::GetPercussion(Kit.pSlots[s].nPercussion).nLength * Rate) * 4;
		char Name[64];
		snprintf(Name, sizeof(Name), "kit%u_%s.wav", k, CGeonkickCore::GetKitName(k));
		for (char* p = Name; *p; ++p)
			if (*p == ' ')
				*p = '_';
		WriteWav(Name, Out);
		char Text[160];
		snprintf(Text, sizeof(Text), "kit %u %-14s %2u nástrojů, render %6.1f ms, tabulky <= %.1f MB, špička %.2f",
		         k, CGeonkickCore::GetKitName(k), Core.GetSlotCount(), ms, nBytes / 1048576.0, Peak(Out));
		Check(bOk && Peak(Out) > 0.05f && Core.GetSlotCount() == Kit.nSlots, Text);
	}

	// 3. Přehrávání GM kitu z MIDI
	printf("3. Přehrávání (GM Kit)\n");
	InstallKit(Core, 0);
	{
		std::vector<float> Kick = Hit(Core, 36, 127, 0.5f);
		Check(Peak(Kick) > 0.1f, "kopák (36) na kanálu 10 zní");

		std::vector<float> Soft = Hit(Core, 36, 32, 0.5f);
		Check(std::fabs(Peak(Soft) / Peak(Kick) - 32.0f / 127.0f) < 0.02f, "velocity 32 -> úroveň 32/127 (lineárně jako Geonkick)");

		std::vector<float> Other;
		Core.AllSoundOff();
		Core.ShortMessage(Msg(0x90, 36, 127));
		Render(Core, Other, 0.2f);
		Check(Peak(Other) == 0.0f, "nota na kanálu 1 se ignoruje (kanál bicích 10)");

		Core.SetChannel(0);
		Other.clear();
		Core.ShortMessage(Msg(0x90, 36, 127));
		Render(Core, Other, 0.2f);
		Check(Peak(Other) > 0.1f, "kanál 0 = všechny kanály");
		Core.SetChannel(10);

		std::vector<float> Empty = Hit(Core, 100, 127, 0.2f);
		Check(Peak(Empty) == 0.0f, "nota bez nástroje (100) nehraje");

		// Dušení: otevřený hi-hat (46) zakončí zavřený (42)
		std::vector<float> Open = Hit(Core, 46, 127, 0.8f);
		std::vector<float> Choked;
		Core.AllSoundOff();
		Core.ShortMessage(Msg(0x99, 46, 127));
		Render(Core, Choked, 0.1f);
		Core.ShortMessage(Msg(0x99, 42, 1));
		const size_t nAt = Choked.size();
		Render(Core, Choked, 0.7f);
		const float nOpenLate = Rms(Open, nAt + Rate / 5, nAt + Rate);
		const float nChokedLate = Rms(Choked, nAt + Rate / 5, nAt + Rate);
		char Text[160];
		snprintf(Text, sizeof(Text), "dušení hi-hatu: otevřený po zavřeném utichne (RMS %.4f -> %.5f)", nOpenLate, nChokedLate);
		Check(nOpenLate > 0.001f && nChokedLate < nOpenLate * 0.05f, Text);

		// Groove 2 takty do WAV
		std::vector<float> Groove;
		Core.AllSoundOff();
		const uint8_t Pattern[16][3] = {{36, 42, 0}, {42, 0, 0}, {38, 42, 0}, {42, 0, 0}, {36, 42, 0}, {36, 42, 0}, {38, 42, 0}, {46, 0, 0},
		                                {36, 42, 49}, {42, 0, 0}, {38, 42, 0}, {42, 39, 0}, {36, 42, 0}, {45, 42, 0}, {48, 43, 0}, {41, 46, 0}};
		for (unsigned bar = 0; bar < 2; ++bar)
			for (unsigned step = 0; step < 16; ++step)
			{
				for (uint8_t nNote : Pattern[step])
					if (nNote)
						Core.ShortMessage(Msg(0x99, nNote, step % 4 == 0 ? 120 : 90));
				Render(Core, Groove, 0.125f);
			}
		Render(Core, Groove, 1.5f);
		WriteWav("groove_gm.wav", Groove);
		snprintf(Text, sizeof(Text), "groove GM kitu (2 takty, 120 BPM) do WAV, špička %.2f", Peak(Groove));
		Check(Peak(Groove) > 0.2f, Text);
	}

	// 4. Knoby a táhla
	printf("4. Knoby a táhla\n");
	{
		const int nSnare = FindSlot(Core, 38);
		Core.ResetControllers();
		std::vector<float> Base = Hit(Core, 38, 127, 1.0f);
		const size_t nBaseTail = Tail(Base, 1e-3f);

		// Výběr nástroje: CC 109 (K8) podle počtu slotů
		Core.ShortMessage(Msg(0xB0, 109, static_cast<uint8_t>((nSnare * 128 + 64) / Core.GetSlotCount())));
		char Text[160];
		snprintf(Text, sizeof(Text), "CC 109 vybere nástroj (virbl = slot %d, vybrán %u)", nSnare, Core.GetSelectedSlot());
		Check(static_cast<int>(Core.GetSelectedSlot()) == nSnare, Text);

		Core.ShortMessage(Msg(0xB0, 102, 127));	// +12 půltónů (téměř)
		std::vector<float> Up = Hit(Core, 38, 127, 1.0f);
		const size_t nUpTail = Tail(Up, 1e-3f);
		snprintf(Text, sizeof(Text), "ladění K1 nahoru: zvuk kratší (%zu -> %zu rámců)", nBaseTail, nUpTail);
		Check(nUpTail < nBaseTail * 0.6f, Text);
		Core.ShortMessage(Msg(0xB0, 102, 64));

		Core.ShortMessage(Msg(0xB0, 103, 20));	// krátký decay
		std::vector<float> Short = Hit(Core, 38, 127, 1.0f);
		snprintf(Text, sizeof(Text), "decay K2: zvuk dozní dřív (%zu -> %zu rámců)", nBaseTail, Tail(Short, 1e-3f));
		Check(Tail(Short, 1e-3f) < nBaseTail * 0.7f, Text);
		Core.ShortMessage(Msg(0xB0, 103, 127));

		Core.ShortMessage(Msg(0xB0, 104, 0));	// dolní propust
		std::vector<float> Dark = Hit(Core, 38, 127, 1.0f);
		snprintf(Text, sizeof(Text), "tón K3 dolů: méně výšek (%.3f -> %.3f)", Hf(Base, 0, Base.size()), Hf(Dark, 0, Dark.size()));
		Check(Hf(Dark, 0, Dark.size()) < Hf(Base, 0, Base.size()) * 0.5f, Text);
		Core.ShortMessage(Msg(0xB0, 104, 64));

		Core.ShortMessage(Msg(0xB0, 106, 50));	// úroveň (50/100)^2 = 0.25
		std::vector<float> Quiet = Hit(Core, 38, 127, 1.0f);
		snprintf(Text, sizeof(Text), "úroveň K5 = 50: 0,25x (%.3f)", Peak(Quiet) / Peak(Base));
		Check(std::fabs(Peak(Quiet) / Peak(Base) - 0.25f) < 0.01f, Text);
		Core.ShortMessage(Msg(0xB0, 106, 100));

		Core.ShortMessage(Msg(0xB0, 107, 0));	// panoráma vlevo
		std::vector<float> Left = Hit(Core, 38, 127, 0.5f);
		float nR = 0.0f;
		for (size_t i = 1; i < Left.size(); i += 2)
			nR = std::max(nR, std::fabs(Left[i]));
		Check(nR == 0.0f && Peak(Left) > 0.1f, "panoráma K6 vlevo: pravý kanál ticho");
		Core.ShortMessage(Msg(0xB0, 107, 64));

		Core.ShortMessage(Msg(0xB0, 105, 127));	// drive
		std::vector<float> Driven = Hit(Core, 38, 127, 1.0f);
		snprintf(Text, sizeof(Text), "drive K4: vyšší RMS (%.3f -> %.3f)", Rms(Base), Rms(Driven));
		Check(Rms(Driven) > Rms(Base) * 1.2f, Text);
		Core.ShortMessage(Msg(0xB0, 105, 0));

		// Táhla: skupina kopáku F1 = 0 utiší kopák, ne virbl; F9 master
		Core.ShortMessage(Msg(0xB0, 110, 0));
		Check(Peak(Hit(Core, 36, 127, 0.3f)) == 0.0f && Peak(Hit(Core, 38, 127, 0.3f)) > 0.1f, "táhlo F1 (kopáky) = 0 utiší jen kopák");
		Core.ShortMessage(Msg(0xB0, 110, 127));
		Core.ShortMessage(Msg(0xB0, 118, 0));
		Check(Peak(Hit(Core, 38, 127, 0.3f)) == 0.0f, "táhlo F9 (master) = 0 utiší vše");
		Core.ShortMessage(Msg(0xB0, 118, 127));

		std::vector<float> Again = Hit(Core, 38, 127, 1.0f);
		Check(Peak(Again) == Peak(Base), "po vrácení knobů stejný zvuk");
	}

	// 5. Zátěž přehrávání: všechny nástroje GM kitu najednou + opakované údery
	printf("5. Zátěž přehrávání\n");
	{
		Core.AllSoundOff();
		Core.ShortMessage(Msg(0xB0, 104, 20));	// i s tónem a drive
		Core.ShortMessage(Msg(0xB0, 105, 60));
		const unsigned nSlots = Core.GetSlotCount();
		std::vector<float> Out;
		Out.reserve(Rate * 2 * 2);
		const auto t0 = std::chrono::steady_clock::now();
		unsigned nMaxVoices = 0;
		for (unsigned b = 0; b < Rate / 256; ++b)
		{
			if (b % 12 == 0)
				for (unsigned s = 0; s < nSlots; ++s)
					Core.ShortMessage(Msg(0x99, Core.GetSlot(s)->nNote, 100));
			Render(Core, Out, 256.0f / Rate);
			nMaxVoices = std::max(nMaxVoices, Core.GetActiveVoices());
		}
		const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
		char Text[160];
		snprintf(Text, sizeof(Text), "plný kit %u hlasů: %.2f ms na 1 s zvuku = zátěž PC %.2f %% (bez NaN)", nMaxVoices, ms, ms / 10.0);
		bool bNaN = false;
		for (float x : Out)
			bNaN |= std::isnan(x);
		Check(!bNaN && nMaxVoices >= 24, Text);
	}

	printf("\n%s: %d chyb\n", g_nErrors ? "CHYBA" : "OK", g_nErrors);
	return g_nErrors;
}
