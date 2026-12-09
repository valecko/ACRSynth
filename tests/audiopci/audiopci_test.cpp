//
// audiopci_test.cpp
//
// ACRSynth: host test enginu AudioPCI (parser ECW + GM přehrávač) bez Circle.
//   audiopci_test <složka s bankami | -> <výstupní složka>
// 1) syntetická banka ECW (sinus 441 Hz, smyčka, bicí sada): parser, výška A4
//    (440 Hz, FFT), pitch bend, smyčka, uvolnění, exkluzivní skupina
// 2) skutečné banky (eapci*.ecw ve složce, jen čtení): parser, všech 128
//    programů zní, výška A4 vybraných programů (±20 centů, modulo oktáva), bicí sada, smyčky,
//    zátěž 32 hlasů; ukázka do <out>/audiopci/<banka>.wav
// Návratový kód: 0 = vše OK, 1 = chyba, 2 = bez skutečných bank (syntetika OK).
//
// This file is part of ACRSynth (mt32-pi fork), GPLv3+.
//

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <dirent.h>
#include <string>
#include <strings.h>
#include <sys/stat.h>
#include <vector>

#include "synth/audiopci/audiopcicore.h"
#include "synth/audiopci/ecwbank.h"

namespace
{
	constexpr unsigned Rate = 48000;
	int g_nFailures = 0;

	void Check(bool bOk, const char* pWhat)
	{
		printf("  [%s] %s\n", bOk ? "OK" : "FAIL", pWhat);
		if (!bOk)
			++g_nFailures;
	}

	uint32_t Msg(uint8_t nStatus, uint8_t nData1, uint8_t nData2 = 0)
	{
		return nStatus | (nData1 << 8) | (nData2 << 16);
	}

	// Vyrenderuje nFrames, vrátí prokládané stereo
	std::vector<float> RenderFrames(CAudioPCICore& Core, size_t nFrames)
	{
		std::vector<float> Out(nFrames * 2);
		for (size_t i = 0; i < nFrames; i += 256)
		{
			const size_t n = nFrames - i < 256 ? nFrames - i : 256;
			Core.Render(&Out[i * 2], n);
		}
		return Out;
	}

	float Peak(const std::vector<float>& Buffer, size_t nFrom = 0)
	{
		float nPeak = 0.0f;
		for (size_t i = nFrom * 2; i < Buffer.size(); ++i)
			nPeak = std::fmax(nPeak, std::fabs(Buffer[i]));
		return nPeak;
	}

	bool AllFinite(const std::vector<float>& Buffer)
	{
		for (float n : Buffer)
			if (!std::isfinite(n))
				return false;
		return true;
	}

	// Základní frekvence (levý kanál od nFrom, 8192 vzorků): autokorelace přes
	// DFT nahrazená přímým výpočtem (krátké okno stačí), parabolická interpolace
	double Fundamental(const std::vector<float>& Buffer, size_t nFrom, double nMinHz = 60.0, double nMaxHz = 2000.0)
	{
		const size_t N = 8192;
		std::vector<double> x(N);
		double nMean = 0.0;
		for (size_t i = 0; i < N; ++i)
			nMean += x[i] = Buffer[(nFrom + i) * 2] + Buffer[(nFrom + i) * 2 + 1];
		nMean /= N;
		for (double& v : x)
			v -= nMean;

		const size_t nMinLag = static_cast<size_t>(Rate / nMaxHz), nMaxLag = static_cast<size_t>(Rate / nMinHz);
		std::vector<double> ac(nMaxLag + 2, 0.0);
		for (size_t nLag = 0; nLag <= nMaxLag + 1; ++nLag)
		{
			double s = 0.0;
			for (size_t i = 0; i + nLag < N; ++i)
				s += x[i] * x[i + nLag];
			ac[nLag] = s / (N - nLag);
		}
		// první maximum nad 80 % hlavního za prvním průchodem nulou
		size_t nLag = nMinLag;
		while (nLag < nMaxLag && ac[nLag] > 0.0)
			++nLag;
		double nBest = 0.0;
		size_t nBestLag = 0;
		for (; nLag <= nMaxLag; ++nLag)
			if (ac[nLag] > ac[nLag - 1] && ac[nLag] >= ac[nLag + 1] && ac[nLag] > 0.8 * ac[0])
			{
				nBest = ac[nLag];
				nBestLag = nLag;
				break;
			}
		if (!nBestLag)
			for (nLag = nMinLag; nLag <= nMaxLag; ++nLag)
				if (ac[nLag] > nBest)
					nBest = ac[nBestLag = nLag];
		if (!nBestLag)
			return 0.0;
		const double a = ac[nBestLag - 1], b = ac[nBestLag], c = ac[nBestLag + 1];
		const double d = 0.5 * (a - c) / (a - 2 * b + c);
		return Rate / (nBestLag + d);
	}

	double Cents(double nHz, double nRef) { return 1200.0 * std::log2(nHz / nRef); }

	void WriteWav(const std::string& Path, const std::vector<float>& Buffer)
	{
		FILE* f = fopen(Path.c_str(), "wb");
		if (!f)
			return;
		const uint32_t nData = static_cast<uint32_t>(Buffer.size() * 2);
		const uint32_t nRiff = 36 + nData, nFmt = 16, nRate = Rate, nByteRate = Rate * 4;
		const uint16_t nPcm = 1, nCh = 2, nAlign = 4, nBits = 16;
		fwrite("RIFF", 1, 4, f);
		fwrite(&nRiff, 4, 1, f);
		fwrite("WAVEfmt ", 1, 8, f);
		fwrite(&nFmt, 4, 1, f);
		fwrite(&nPcm, 2, 1, f);
		fwrite(&nCh, 2, 1, f);
		fwrite(&nRate, 4, 1, f);
		fwrite(&nByteRate, 4, 1, f);
		fwrite(&nAlign, 2, 1, f);
		fwrite(&nBits, 2, 1, f);
		fwrite("data", 1, 4, f);
		fwrite(&nData, 4, 1, f);
		for (float n : Buffer)
		{
			const float v = n * 0.5f; // stejná rezerva jako obal (Headroom)
			const int16_t s = static_cast<int16_t>(std::fmax(-1.0f, std::fmin(1.0f, v)) * 32767.0f);
			fwrite(&s, 2, 1, f);
		}
		fclose(f);
	}

	// ---- syntetická banka ----------------------------------------------------

	void Put16(std::vector<uint8_t>& b, size_t o, uint16_t v)
	{
		b[o] = v & 0xFF;
		b[o + 1] = v >> 8;
	}
	void Put32(std::vector<uint8_t>& b, size_t o, uint32_t v)
	{
		for (int i = 0; i < 4; ++i)
			b[o + i] = (v >> (8 * i)) & 0xFF;
	}

	// Jeden vzorek: sinus 441 Hz (100 vzorků na periodu, smyčka 1 perioda),
	// patch 0 = melodický (sustain), patch 1 = bicí bez uvolnění; nástroj 0
	// = patch 0, nástroj 1 = patch 1 se skupinou 7. Lichý offset oblasti vzorků
	// ověří zarovnání.
	std::vector<uint8_t> MakeSyntheticBank()
	{
		const uint32_t nBankMap = 1932, nKitMap = nBankMap + 256, nPatchMap = nKitMap + 256, nDrumMap = nPatchMap + 256;
		const uint32_t nInst = nDrumMap + 256, nPatch = nInst + 2 * 23, nArr1 = nPatch + 2 * 76, nArr2 = nArr1 + 2,
		               nArr3 = nArr2 + 2, nSmp = nArr3 + 2;
		const uint32_t nWave = nSmp + 16 + 1; // lichý offset
		const uint32_t nSamples = 4410;
		std::vector<uint8_t> b(nWave + nSamples * 2 + 1, 0); // +1: rezerva pro zarovnání

		memcpy(&b[0], "ECLW", 4);
		memcpy(&b[0x60], "Synthetic test bank", 19);
		const uint32_t Header[] = {nBankMap, 256, 1, nKitMap, 256, 1, nPatchMap, 256, 1, nDrumMap, 256, 1, nInst, 46, 2, nPatch, 152, 2};
		for (unsigned i = 0; i < 18; ++i)
			Put32(b, 0x704 + 4 * i, Header[i]);
		const uint32_t Header2[] = {nArr1, 2, 1, nArr2, 2, 1, nArr3, 2, 1, nSmp, 16, 1};
		for (unsigned i = 0; i < 12; ++i)
			Put32(b, 0x750 + 4 * i, Header2[i]);
		Put32(b, 0x784, nWave);
		Put32(b, 0x788, nSamples * 2);

		// mapy: všechny programy -> nástroj 0, všechny bicí noty -> nástroj 1
		for (unsigned i = 0; i < 128; ++i)
		{
			Put16(b, nPatchMap + 2 * i, 0);
			Put16(b, nDrumMap + 2 * i, 1);
		}
		// nástroje: typ 2, režim 0, vrstva 1 = patch 0 / 1
		b[nInst] = 2;
		Put16(b, nInst + 3, 0);
		b[nInst + 23] = 2;
		Put16(b, nInst + 23 + 3, 1);
		b[nInst + 23 + 12] = 7; // exkluzivní skupina

		// patch 0: amplituda init 127 -> 127 -> 127 -> sustain 127, release 20
		for (unsigned p = 0; p < 2; ++p)
		{
			const uint32_t o = nPatch + 76 * p;
			Put16(b, o + 0x0B, 0);
			uint8_t* e = &b[o + 0x39];
			e[2] = 127;                            // init
			e[3] = 1, e[4] = 127;                  // attack
			e[5] = 1, e[6] = 127;                  // decay
			e[7] = p ? 40 : 1, e[8] = p ? 0 : 127; // sustain segment
			e[9] = 20;                             // release
			e[13] = p;                             // bicí: bez uvolnění
		}
		b[nPatch + 76 + 0x02] = 1; // bicí: pevná výška

		// root: nota 69 = 441 Hz při 1:1 -> P/256 - 128 = 134.81 - 69 - 12·log2(441/440)
		const double nRoot = 134.81 - 69.0 - 12.0 * std::log2(441.0 / 440.0);
		const uint16_t P = static_cast<uint16_t>(std::lround((nRoot + 128.0) * 256.0));
		b[nSmp] = 127;
		b[nSmp + 1] = 2; // smyčka
		Put16(b, nSmp + 2, P);
		Put32(b, nSmp + 4, 0);
		Put32(b, nSmp + 8, (nSamples - 100) * 16);
		Put32(b, nSmp + 12, nSamples * 16);

		for (unsigned i = 0; i < nSamples; ++i)
		{
			const int16_t s = static_cast<int16_t>(std::lround(16000.0 * std::sin(2.0 * M_PI * i / 100.0)));
			b[nWave + 2 * i] = s & 0xFF;
			b[nWave + 2 * i + 1] = (s >> 8) & 0xFF;
		}
		return b;
	}

	void TestSynthetic()
	{
		printf("Synthetic ECW bank\n");
		std::vector<uint8_t> Data = MakeSyntheticBank();
		uint8_t* pFile = new uint8_t[Data.size()];
		memcpy(pFile, Data.data(), Data.size());
		CEcwBank Bank;
		const char* pError = Bank.Load(pFile, Data.size() - 1);
		Check(!pError, "parser accepts the synthetic bank");
		if (pError)
			return;
		Check(reinterpret_cast<uintptr_t>(Bank.GetWave()) % 2 == 0, "waveform aligned to 16 bits");
		Check(Bank.GetWave()[25] > 15900, "sample data intact after alignment (sine peak)");

		CAudioPCICore Core(Rate);
		Core.SetBank(&Bank);
		Core.ShortMessage(Msg(0x90, 69, 127));
		std::vector<float> Out = RenderFrames(Core, Rate);
		const double nHz = Fundamental(Out, Rate / 2);
		char Text[128];
		snprintf(Text, sizeof(Text), "A4 = %.2f Hz (%.1f cents)", nHz, Cents(nHz, 440.0));
		Check(std::fabs(Cents(nHz, 440.0)) < 3.0, Text);
		Check(Peak(Out, Rate - 4800) > 0.1f, "looped sample still sounding after 1 s");

		Core.ShortMessage(Msg(0xE0, 0x7F, 0x7F));
		Out = RenderFrames(Core, Rate / 2);
		const double nBend = Fundamental(Out, 2400);
		snprintf(Text, sizeof(Text), "pitch bend +2 = %.2f Hz (expected 493.88)", nBend);
		Check(std::fabs(Cents(nBend, 493.883)) < 3.0, Text);
		Core.ShortMessage(Msg(0xE0, 0x00, 0x40));

		Core.ShortMessage(Msg(0x80, 69, 0));
		Out = RenderFrames(Core, Rate);
		Check(Core.GetActiveVoices() == 0, "voice ends after note off + release");

		// Bicí: exkluzivní skupina – druhá nota ztlumí první, bez note off doznívá obálka
		Core.ShortMessage(Msg(0x99, 42, 100));
		RenderFrames(Core, 480);
		Core.ShortMessage(Msg(0x99, 46, 100));
		RenderFrames(Core, 480);
		Check(Core.GetActiveVoices() == 1, "exclusive group: second hi-hat cuts the first");
		Core.ShortMessage(Msg(0x89, 46, 0));
		RenderFrames(Core, Rate * 2);
		Check(Core.GetActiveVoices() == 0, "drum envelope (no release) finishes by itself");

		// 32 hlasů, krádež
		for (unsigned n = 0; n < 40; ++n)
			Core.ShortMessage(Msg(0x90, 30 + n, 100));
		RenderFrames(Core, 256);
		Check(Core.GetActiveVoices() == CAudioPCICore::Voices, "polyphony limited to 32 voices (stealing)");
		Core.AllSoundOff();

		// Zarovnání: neplatná hlavička
		uint8_t* pBad = new uint8_t[100]();
		CEcwBank Bad;
		Check(Bad.Load(pBad, 99) != nullptr, "short file rejected");
	}

	// ---- skutečné banky --------------------------------------------------------

	bool LoadFile(const std::string& Path, CEcwBank& Bank)
	{
		FILE* f = fopen(Path.c_str(), "rb");
		if (!f)
			return false;
		fseek(f, 0, SEEK_END);
		const size_t nSize = static_cast<size_t>(ftell(f));
		fseek(f, 0, SEEK_SET);
		uint8_t* pData = new uint8_t[nSize + 1];
		const bool bOk = fread(pData, 1, nSize, f) == nSize;
		fclose(f);
		if (!bOk)
		{
			delete[] pData;
			return false;
		}
		const char* pError = Bank.Load(pData, nSize);
		if (pError)
			printf("  %s: %s\n", Path.c_str(), pError);
		return !pError;
	}

	void TestRealBank(const std::string& Path, const std::string& Name, const std::string& OutDir)
	{
		printf("Bank %s\n", Name.c_str());
		CEcwBank Bank;
		const bool bLoaded = LoadFile(Path, Bank);
		Check(bLoaded, "parser loads the bank");
		if (!bLoaded)
			return;
		printf("  '%s': %u patch maps, %u drum maps, %u instruments, %u patches, %u samples, %u KB samples\n",
		       Bank.GetName(), Bank.GetPatchMapCount(), Bank.GetDrumMapCount(), Bank.GetInstrumentCount(),
		       Bank.GetPatchCount(), Bank.GetSampleCount(), Bank.GetWaveSamples() / 512);

		CAudioPCICore Core(Rate);
		Core.SetBank(&Bank);
		char Text[160];

		// Všech 128 programů: nota 60 zní, bez NaN
		unsigned nSilent = 0, nBad = 0;
		float nMaxPeak = 0.0f;
		for (unsigned p = 0; p < 128; ++p)
		{
			Core.ShortMessage(Msg(0xC0, p));
			Core.ShortMessage(Msg(0x90, 60, 100));
			std::vector<float> Out = RenderFrames(Core, Rate / 2);
			Core.ShortMessage(Msg(0x80, 60, 0));
			Core.AllSoundOff();
			const float nPeak = Peak(Out);
			nMaxPeak = std::fmax(nMaxPeak, nPeak);
			if (nPeak < 0.003f)
			{
				++nSilent;
				printf("    program %u (%s) silent (peak %.4f)\n", p + 1, CAudioPCICore::GetProgramName(p), nPeak);
			}
			if (!AllFinite(Out))
				++nBad;
		}
		snprintf(Text, sizeof(Text), "all 128 programs sound (silent %u, max peak %.2f)", nSilent, nMaxPeak);
		Check(nSilent == 0 && nBad == 0, Text);

		// Výška A4: programy s jasnou periodou
		const unsigned Pitched[] = {0, 19, 40, 48, 56, 68, 71, 73, 80, 81};
		for (unsigned p : Pitched)
		{
			Core.ShortMessage(Msg(0xC0, p));
			Core.ShortMessage(Msg(0x90, 69, 100));
			std::vector<float> Out = RenderFrames(Core, Rate);
			Core.ShortMessage(Msg(0x80, 69, 0));
			Core.AllSoundOff();
			const double nHz = Fundamental(Out, Rate / 4);
			snprintf(Text, sizeof(Text), "A4 program %u %s = %.2f Hz (%+.1f cents)", p + 1, CAudioPCICore::GetProgramName(p), nHz,
			         Cents(nHz, 440.0));
			// modulo oktáva: varhany bank 2M / 4M mají rejstřík 16' (perioda o oktávu delší)
			Check(nHz > 0.0 && std::fabs(std::remainder(Cents(nHz, 440.0), 1200.0)) < 20.0, Text);
		}
		Core.ShortMessage(Msg(0xC0, 0));

		// Bicí sada (GM noty 35-81): každá zní a doznívá sama (bez note off)
		unsigned nDrumSilent = 0;
		for (unsigned n = 35; n <= 81; ++n)
		{
			Core.ShortMessage(Msg(0x99, n, 110));
			std::vector<float> Out = RenderFrames(Core, Rate / 4);
			if (Peak(Out) < 0.003f)
			{
				++nDrumSilent;
				printf("    drum note %u silent\n", n);
			}
			Core.ShortMessage(Msg(0x89, n, 0));
			Core.AllSoundOff();
		}
		snprintf(Text, sizeof(Text), "drum kit notes 35-81 sound (silent %u)", nDrumSilent);
		Check(nDrumSilent == 0, Text);
		Core.ShortMessage(Msg(0x99, 42, 110)); // closed hi-hat
		RenderFrames(Core, Rate);
		Check(Core.GetActiveVoices() == 0, "closed hi-hat ends within 1 s without note off");

		// Smyčka: smyčce drží 5 s, po uvolnění dozní
		Core.ShortMessage(Msg(0xC0, 48));
		Core.ShortMessage(Msg(0x90, 60, 100));
		std::vector<float> Out = RenderFrames(Core, Rate * 5);
		snprintf(Text, sizeof(Text), "String Ens. 1 sustains 5 s (loop), last 0.1 s peak %.3f", Peak(Out, Rate * 5 - 4800));
		Check(Peak(Out, Rate * 5 - 4800) > 0.02f, Text);
		Core.ShortMessage(Msg(0x80, 60, 0));
		RenderFrames(Core, Rate * 3);
		Check(Core.GetActiveVoices() == 0, "String Ens. 1 releases after note off");

		// Zátěž: 32 hlasů (2 nástroje se smyčkou, akordy) po dobu 4 s
		Core.ShortMessage(Msg(0xC0, 48));
		Core.ShortMessage(Msg(0xC1, 19));
		for (unsigned n = 0; n < 16; ++n)
		{
			Core.ShortMessage(Msg(0x90, 40 + 2 * n, 100));
			Core.ShortMessage(Msg(0x91, 41 + 2 * n, 100));
		}
		RenderFrames(Core, 4800);
		const unsigned nVoices = Core.GetActiveVoices();
		const auto Start = std::chrono::steady_clock::now();
		RenderFrames(Core, Rate * 4);
		const double nMs = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - Start).count() / 4.0;
		snprintf(Text, sizeof(Text), "load: %u voices, %.1f ms CPU per 1 s of audio (PC)", nVoices, nMs);
		Check(nVoices >= 30 && nMs < 200.0, Text);
		Core.ShortMessage(Msg(0xFF, 0));

		// Ukázka do WAV: piano, smyčce, bicí, bas
		std::vector<float> Demo;
		auto Play = [&](size_t nFrames) {
			std::vector<float> Part = RenderFrames(Core, nFrames);
			Demo.insert(Demo.end(), Part.begin(), Part.end());
		};
		const unsigned Programs[] = {0, 4, 24, 48, 56, 73, 80, 19};
		for (unsigned p : Programs)
		{
			Core.ShortMessage(Msg(0xC0, p));
			const unsigned Chord[] = {60, 64, 67, 72};
			for (unsigned n : Chord)
				Core.ShortMessage(Msg(0x90, n, 100));
			Play(Rate * 6 / 5);
			for (unsigned n : Chord)
				Core.ShortMessage(Msg(0x80, n, 0));
			Play(Rate * 3 / 10);
		}
		Core.ShortMessage(Msg(0xC1, 33));
		for (unsigned nBar = 0; nBar < 2; ++nBar)
			for (unsigned nStep = 0; nStep < 8; ++nStep)
			{
				if (nStep % 4 == 0)
					Core.ShortMessage(Msg(0x99, 36, 120));
				if (nStep % 4 == 2)
					Core.ShortMessage(Msg(0x99, 38, 110));
				Core.ShortMessage(Msg(0x99, nStep == 7 ? 46 : 42, 90));
				if (nStep % 2 == 0)
					Core.ShortMessage(Msg(0x91, nStep < 4 ? 36 : 43, 110));
				Play(Rate / 4);
				if (nStep % 2 == 0)
					Core.ShortMessage(Msg(0x81, nStep < 4 ? 36 : 43, 0));
			}
		Core.ShortMessage(Msg(0x99, 49, 120));
		Play(Rate * 2);
		Check(AllFinite(Demo) && Peak(Demo) < 4.0f, "demo renders without NaN / overload");
		WriteWav(OutDir + "/" + Name + ".wav", Demo);
		printf("  demo: %s/%s.wav (peak %.2f before headroom)\n", OutDir.c_str(), Name.c_str(), Peak(Demo));
	}
}

int main(int argc, char** argv)
{
	const std::string Banks = argc > 1 ? argv[1] : "-";
	const std::string OutDir = std::string(argc > 2 ? argv[2] : ".") + "/audiopci";
	mkdir(OutDir.c_str(), 0755);

	TestSynthetic();

	std::vector<std::string> Files;
	if (Banks != "-")
		if (DIR* pDir = opendir(Banks.c_str()))
		{
			while (dirent* pEntry = readdir(pDir))
			{
				const std::string Name = pEntry->d_name;
				if (Name.size() > 4 && strcasecmp(Name.c_str() + Name.size() - 4, ".ecw") == 0)
					Files.push_back(Name);
			}
			closedir(pDir);
		}
	std::sort(Files.begin(), Files.end(), [](const std::string& a, const std::string& b) { return strcasecmp(a.c_str(), b.c_str()) < 0; });

	for (const std::string& File : Files)
		TestRealBank(Banks + "/" + File, File.substr(0, File.size() - 4), OutDir);

	printf("%s (%d failures, %u real banks)\n", g_nFailures ? "FAILED" : "ALL OK", g_nFailures, static_cast<unsigned>(Files.size()));
	if (g_nFailures)
		return 1;
	return Files.empty() ? 2 : 0;
}
