//
// speech_wav_test.cpp
//
// Host test enginu Speech (CSpeechCore bez Circle): pro každý dostupný čip
//  - všechny presety v režimu speak → WAV, nenulový signál, délka, NaN, ořez
//  - zpěv: ladění not A2..A5 (autokorelace, odchylka v centech), pitch bend
//  - formanty: F1 samohlásek AA a IY (AA musí mít F1 výš)
//  - slabiky Daisy Bell po notách → WAV
//  - zátěž: doba výpočtu 10 s zpěvu → odhad pro Pi 3
// Použití: speech_wav_test <výstupní složka> [složka s ROM]
//
// This file is part of ACRSynth (mt32-pi fork), GPLv3+.
//

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <chrono>
#include <string>
#include <vector>

#include "synth/speech/speechcore.h"

static const unsigned Rate = 48000;
static int g_nFailures = 0;

static void Fail(const char* pFormat, const char* pChip, const char* pWhat)
{
	printf("  FAIL %s: ", pChip);
	printf(pFormat, pWhat);
	printf("\n");
	++g_nFailures;
}

static bool ReadFile(const std::string& Path, std::vector<uint8_t>& Data)
{
	FILE* f = fopen(Path.c_str(), "rb");
	if (!f)
		return false;
	uint8_t Buf[4096];
	size_t n;
	while ((n = fread(Buf, 1, sizeof(Buf), f)) > 0)
		Data.insert(Data.end(), Buf, Buf + n);
	fclose(f);
	return true;
}

static void WriteWav(const std::string& Path, const std::vector<float>& Mono)
{
	FILE* f = fopen(Path.c_str(), "wb");
	if (!f)
		return;
	const uint32_t nData = (uint32_t)Mono.size() * 2;
	auto U32 = [&](uint32_t v) { fwrite(&v, 4, 1, f); };
	auto U16 = [&](uint16_t v) { fwrite(&v, 2, 1, f); };
	fwrite("RIFF", 1, 4, f);
	U32(36 + nData);
	fwrite("WAVEfmt ", 1, 8, f);
	U32(16);
	U16(1);
	U16(1);
	U32(Rate);
	U32(Rate * 2);
	U16(2);
	U16(16);
	fwrite("data", 1, 4, f);
	U32(nData);
	// jeden zápis (bind mount Dockeru ve Windows je na malé zápisy pomalý)
	std::vector<int16_t> Pcm(Mono.size());
	for (size_t i = 0; i < Mono.size(); ++i)
	{
		const float c = Mono[i] > 1.0f ? 1.0f : (Mono[i] < -1.0f ? -1.0f : Mono[i]);
		Pcm[i] = (int16_t)lrintf(c * 32767.0f);
	}
	fwrite(Pcm.data(), 2, Pcm.size(), f);
	fclose(f);
}

static void Render(CSpeechCore& Core, std::vector<float>& Mono, size_t nFrames)
{
	float Buf[256 * 2];
	while (nFrames)
	{
		const size_t n = nFrames < 256 ? nFrames : 256;
		Core.Render(Buf, n);
		for (size_t i = 0; i < n; ++i)
			Mono.push_back(Buf[i * 2]);
		nFrames -= n;
	}
}

static uint32_t Msg(int s, int d1, int d2) { return (uint32_t)s | ((uint32_t)d1 << 8) | ((uint32_t)d2 << 16); }

struct TStats
{
	float nPeak = 0, nRms = 0;
	size_t nClip = 0, nNaN = 0;
	float nActive = 0;   // s nad prahem
};

static TStats Stats(const std::vector<float>& M, size_t nFrom = 0, size_t nTo = 0)
{
	TStats S;
	if (!nTo || nTo > M.size())
		nTo = M.size();
	double nSum = 0;
	size_t nActive = 0;
	for (size_t i = nFrom; i < nTo; ++i)
	{
		const float x = M[i];
		if (x != x)
		{
			++S.nNaN;
			continue;
		}
		const float a = fabsf(x);
		if (a > S.nPeak) S.nPeak = a;
		if (a >= 0.99f) ++S.nClip;
		if (a > 0.003f) ++nActive;
		nSum += (double)x * x;
	}
	S.nRms = nTo > nFrom ? (float)sqrt(nSum / (nTo - nFrom)) : 0.0f;
	S.nActive = (float)nActive / Rate;
	return S;
}

// Zpřesnění odhadu: autokorelace při periodě ~54 vzorků a silném F1 ujede až
// o 30 centů. Hledá se maximum DFT (Hannovo okno) u harmonické h ≈ 800 Hz
// v okolí ±3 % a dělí se h – vyšší harmonická dá lepší relativní rozlišení.
static float RefinePitch(const std::vector<float>& M, size_t nFrom, size_t nLen, float f0)
{
	const int h = f0 >= 800.0f ? 1 : (int)(800.0f / f0 + 0.5f);
	const double fc = (double)f0 * h;
	double nBest = 0, fBest = fc;
	for (double f = fc * 0.97; f <= fc * 1.03; f += fc * 0.0001)
	{
		double re = 0, im = 0;
		const double w = 2.0 * M_PI * f / Rate;
		for (size_t i = 0; i < nLen; ++i)
		{
			const double win = 0.5 - 0.5 * cos(2.0 * M_PI * i / nLen);
			re += win * M[nFrom + i] * cos(w * i);
			im += win * M[nFrom + i] * sin(w * i);
		}
		if (re * re + im * im > nBest)
		{
			nBest = re * re + im * im;
			fBest = f;
		}
	}
	return (float)(fBest / h);
}

// Základní frekvence (normalizovaná autokorelace, nejmenší perioda nad 0,9 maxima)
static float DetectPitch(const std::vector<float>& M, size_t nFrom, size_t nLen)
{
	const int nMinLag = Rate / 1100, nMaxLag = Rate / 50;
	std::vector<float> R(nMaxLag + 2, 0.0f);
	float nMax = 0;
	for (int lag = nMinLag; lag <= nMaxLag + 1; ++lag)
	{
		double s = 0, e0 = 0, e1 = 0;
		for (size_t i = nFrom; i < nFrom + nLen; ++i)
		{
			s += (double)M[i] * M[i + lag];
			e0 += (double)M[i] * M[i];
			e1 += (double)M[i + lag] * M[i + lag];
		}
		R[lag] = (e0 > 0 && e1 > 0) ? (float)(s / sqrt(e0 * e1)) : 0.0f;
		if (lag <= nMaxLag && R[lag] > nMax) nMax = R[lag];
	}
	for (int lag = nMinLag + 1; lag <= nMaxLag; ++lag)
	{
		if (R[lag] >= 0.9f * nMax && R[lag] >= R[lag - 1] && R[lag] >= R[lag + 1])
		{
			const float a = R[lag - 1], b = R[lag], c = R[lag + 1];
			const float d = a - 2 * b + c;
			const float off = d != 0 ? 0.5f * (a - c) / d : 0.0f;
			return RefinePitch(M, nFrom, nLen, Rate / (lag + off));
		}
	}
	return 0.0f;
}

// Nejsilnější harmonická v pásmu F1 (200–1000 Hz) při nízké notě
static float DetectF1(const std::vector<float>& M, size_t nFrom, size_t nLen)
{
	float nBest = 0, nBestF = 0;
	for (float f = 200; f <= 1000; f += 10)
	{
		double re = 0, im = 0;
		for (size_t i = 0; i < nLen; ++i)
		{
			const double w = 0.5 - 0.5 * cos(2 * M_PI * i / nLen);
			const double ph = 2 * M_PI * f * i / Rate;
			re += w * M[nFrom + i] * cos(ph);
			im += w * M[nFrom + i] * sin(ph);
		}
		const float m = (float)sqrt(re * re + im * im);
		if (m > nBest)
		{
			nBest = m;
			nBestF = f;
		}
	}
	return nBestF;
}

static float Cents(float f, float ref) { return f > 0 ? 1200.0f * log2f(f / ref) : 9999.0f; }

int main(int argc, char** argv)
{
	const std::string Out = argc > 1 ? argv[1] : ".";
	const std::string Roms = argc > 2 ? argv[2] : "";

	std::vector<uint8_t> Sp, Vtx;
	if (!Roms.empty())
	{
		ReadFile(Roms + "/sp0256-al2.bin", Sp);
		ReadFile(Roms + "/sc01a.bin", Vtx);
	}

	// Presety se musí rozložit na fonémy (nezávisle na čipu)
	{
		CSpeechCore Core(Rate);
		Core.SetRom(CSpeechCore::ChipSP0256, Sp.data(), Sp.size());
		Core.SetRom(CSpeechCore::ChipVotrax, Vtx.data(), Vtx.size());
		Core.SetChip(CSpeechCore::ChipTMS5220);
		for (size_t p = 0; p < CSpeechCore::GetPresetCount(); ++p)
		{
			Core.SetPreset(p);
			printf("preset %2u %-14s %2u syllables  \"%s\"\n", (unsigned)p, CSpeechCore::GetPresetName(p),
			       (unsigned)Core.GetSyllableCount(), Core.GetText());
			if (!Core.GetSyllableCount())
				Fail("preset %s has no syllables", "all", CSpeechCore::GetPresetName(p));
		}
		if (Core.SetText("HEH-LOW XQZ"))
			Fail("%s", "all", "invalid SysEx text accepted");
		if (!Core.SetText("/HAY DHEHR") || Core.GetPreset() != CSpeechCore::GetPresetCount() - 1 || Core.GetSyllableCount() != 2)
			Fail("%s", "all", "SysEx text not set");
	}

	for (int c = 0; c < CSpeechCore::ChipCount; ++c)
	{
		const CSpeechCore::TChip Chip = (CSpeechCore::TChip)c;
		const char* pName = CSpeechCore::GetChipName(Chip);
		std::string Tag = pName;
		for (char& ch : Tag)
			if (ch == ' ' || ch == '-') ch = '_';

		CSpeechCore Core(Rate);
		Core.SetRom(CSpeechCore::ChipSP0256, Sp.data(), Sp.size());
		Core.SetRom(CSpeechCore::ChipVotrax, Vtx.data(), Vtx.size());
		if (!Core.IsChipAvailable(Chip))
		{
			printf("\n== %s: ROM missing, skipped\n", pName);
			continue;
		}
		Core.SetChip(Chip);
		printf("\n== %s\n", pName);

		// 1) všechny presety, režim speak
		for (size_t p = 0; p + 1 < CSpeechCore::GetPresetCount(); ++p)
		{
			Core.AllSoundOff();
			Core.SetPreset(p);
			Core.ShortMessage(Msg(0xB0, 102, 127));
			Core.ShortMessage(Msg(0x90, 57, 110));
			std::vector<float> M;
			size_t nGuard = 0;
			do
			{
				Render(Core, M, Rate / 10);
				if (nGuard++ == 2)
					Core.ShortMessage(Msg(0x80, 57, 0));
			} while (Core.IsSounding() && M.size() < 30 * Rate);
			Render(Core, M, Rate / 5);
			const TStats S = Stats(M);
			printf("  speak %-14s %5.2f s  active %5.2f s  peak %.3f  rms %.3f  clip %u\n",
			       CSpeechCore::GetPresetName(p), (double)M.size() / Rate, S.nActive, S.nPeak, S.nRms, (unsigned)S.nClip);
			if (S.nNaN) Fail("NaN in %s", pName, CSpeechCore::GetPresetName(p));
			if (S.nActive < (Core.GetSyllableCount() > 1 ? 0.15f : 0.05f)) Fail("too short / silent: %s", pName, CSpeechCore::GetPresetName(p));
			if (S.nClip > M.size() / 1000) Fail("clipping: %s", pName, CSpeechCore::GetPresetName(p));
			if (M.size() >= 30 * Rate) Fail("does not stop: %s", pName, CSpeechCore::GetPresetName(p));
			char File[256];
			snprintf(File, sizeof(File), "%s/%s_speak_%02u.wav", Out.c_str(), Tag.c_str(), (unsigned)p);
			WriteWav(File, M);
		}
		Core.ShortMessage(Msg(0xB0, 102, 0));

		// 2) ladění: Aah, noty A2..A5 držené 1,2 s
		Core.SetPreset(0);
		std::vector<float> Tune;
		float nWorst = 0;
		const int Notes[] = {45, 57, 69, 81};
		for (int n : Notes)
		{
			Core.AllSoundOff();
			const size_t nStart = Tune.size();
			Core.ShortMessage(Msg(0x90, n, 100));
			Render(Core, Tune, Rate * 6 / 5);
			Core.ShortMessage(Msg(0x80, n, 0));
			Render(Core, Tune, Rate * 3 / 10);
			const float ref = 440.0f * powf(2.0f, (n - 69) / 12.0f);
			const float f = DetectPitch(Tune, nStart + Rate / 2, Rate / 5);
			const float ct = Cents(f, ref);
			const TStats S = Stats(Tune, nStart + Rate / 2, nStart + Rate);
			printf("  note %d: %.2f Hz (ref %.2f) %+.1f cents  rms %.3f\n", n, f, ref, ct, S.nRms);
			if (fabsf(ct) > nWorst) nWorst = fabsf(ct);
			if (fabsf(ct) > 10.0f) Fail("pitch of note off by more than 10 cents%s", pName, "");
			if (S.nRms < 0.01f) Fail("held vowel too quiet%s", pName, "");
		}

		// 3) pitch bend +2 půltóny na A4
		{
			Core.AllSoundOff();
			const size_t nStart = Tune.size();
			Core.ShortMessage(Msg(0xE0, 0x7F, 0x7F));
			Core.ShortMessage(Msg(0x90, 69, 100));
			Render(Core, Tune, Rate);
			Core.ShortMessage(Msg(0x80, 69, 0));
			Core.ShortMessage(Msg(0xE0, 0x00, 0x40));
			Render(Core, Tune, Rate * 3 / 10);
			const float ref = 440.0f * powf(2.0f, 8191.0f / 8192.0f * 2.0f / 12.0f);
			const float f = DetectPitch(Tune, nStart + Rate / 2, Rate / 5);
			printf("  bend +2: %.2f Hz (ref %.2f) %+.1f cents\n", f, ref, Cents(f, ref));
			if (fabsf(Cents(f, ref)) > 10.0f) Fail("pitch bend off%s", pName, "");
		}
		char File[256];
		snprintf(File, sizeof(File), "%s/%s_tune.wav", Out.c_str(), Tag.c_str());
		WriteWav(File, Tune);

		// 4) formanty: AA a IY na A2
		{
			float F1[2] = {0, 0};
			const char* Vowels[2] = {"AA", "IY"};
			for (int v = 0; v < 2; ++v)
			{
				Core.AllSoundOff();
				Core.SetText(Vowels[v]);
				std::vector<float> M;
				Core.ShortMessage(Msg(0x90, 45, 100));
				Render(Core, M, Rate);
				Core.ShortMessage(Msg(0x80, 45, 0));
				F1[v] = DetectF1(M, Rate / 2, Rate / 4);
			}
			printf("  F1: AA %.0f Hz, IY %.0f Hz\n", F1[0], F1[1]);
			if (F1[0] < F1[1] + 150.0f) Fail("vowel formants wrong%s", pName, "");
		}

		// 5) Daisy Bell po slabikách
		{
			Core.AllSoundOff();
			Core.SetPreset(7);
			Core.ShortMessage(Msg(0xB0, 103, 127));
			const int Melody[] = {74, 71, 67, 62, 64, 66, 67, 64, 67, 62};
			std::vector<float> M;
			for (int n : Melody)
			{
				Core.ShortMessage(Msg(0x90, n, 100));
				Render(Core, M, Rate * 45 / 100);
				Core.ShortMessage(Msg(0x80, n, 0));
				Render(Core, M, Rate * 15 / 100);
			}
			Render(Core, M, Rate / 2);
			const TStats S = Stats(M);
			printf("  sing Daisy Bell: active %.2f s  peak %.3f  clip %u\n", S.nActive, S.nPeak, (unsigned)S.nClip);
			if (S.nNaN || S.nActive < 2.0f) Fail("singing silent / NaN%s", pName, "");
			snprintf(File, sizeof(File), "%s/%s_sing_daisy.wav", Out.c_str(), Tag.c_str());
			WriteWav(File, M);
		}

		// 6) zátěž: 10 s zpěvu s vibratem
		{
			Core.AllSoundOff();
			Core.SetPreset(3);
			Core.ShortMessage(Msg(0xB0, 1, 64));
			std::vector<float> M;
			M.reserve(Rate * 11);
			const auto t0 = std::chrono::steady_clock::now();
			for (int i = 0; i < 20; ++i)
			{
				Core.ShortMessage(Msg(0x90, 60 + (i % 8), 100));
				Render(Core, M, Rate * 4 / 10);
				Core.ShortMessage(Msg(0x80, 60 + (i % 8), 0));
				Render(Core, M, Rate / 10);
			}
			const double us = std::chrono::duration<double, std::micro>(std::chrono::steady_clock::now() - t0).count();
			const double nLoad = 100.0 * us / (1e6 * M.size() / Rate);
			printf("  load: %.2f %% of one PC core (Pi 3 estimate x15: %.0f %%)\n", nLoad, nLoad * 15.0);
			Core.ShortMessage(Msg(0xB0, 1, 0));
		}
	}

	printf("\n%s (%d failures)\n", g_nFailures ? "SPEECH TEST FAILED" : "SPEECH TEST OK", g_nFailures);
	return g_nFailures ? 1 : 0;
}
