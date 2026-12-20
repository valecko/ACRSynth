//
// snes_wav_test.cpp – host test enginu SNES (CSnesCore, CSnesBank, BRR) bez Circle
//
// Ověří:
//  - kodér BRR: sinus zakódovaný a dekódovaný (SNR), smyčka na hranici bloku
//    (příznaky v hlavičce posledního bloku), dekódování bit-exaktně jako čip
//  - vestavěnou sadu: ladění A4 = 440 Hz přes skutečný S-DSP, 8 hlasů
//    a kradení, uvolnění hlasů, echo (CC 91), bicí na kanálu 10
//  - převod SoundFontů (složka /sf2, argumenty = vybrané soubory): sada GM se vejde do 64 KB i s echem,
//    čas převodu, ukázka do WAV
//  - výstup bez NaN a bez přebuzení, zátěž na PC → odhad pro Pi 3
//
// Výstup: WAV do složky z argumentu 1 (výchozí /out/snes).
//
// This file is part of ACRSynth (mt32-pi fork), GPLv3+.
//

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#include <dirent.h>

#include "synth/snes/brr.h"
#include "synth/snes/snesbank.h"
#include "synth/snes/snescore.h"

namespace
{
	constexpr unsigned Rate = 48000;
	int g_nErrors = 0;

	void Check(bool bOk, const char* pText)
	{
		printf("  %s %s\n", bOk ? "OK  " : "FAIL", pText);
		if (!bOk)
			++g_nErrors;
	}

	uint32_t Msg(uint8_t nStatus, uint8_t nData1, uint8_t nData2 = 0)
	{
		return nStatus | (nData1 << 8) | (nData2 << 16);
	}

	std::vector<float> Render(CSnesCore& Core, size_t nFrames)
	{
		std::vector<float> Out(nFrames * 2);
		for (size_t n = 0; n < nFrames; n += 256)
			Core.Render(Out.data() + n * 2, std::min<size_t>(256, nFrames - n));
		return Out;
	}

	void Append(std::vector<float>& To, const std::vector<float>& From) { To.insert(To.end(), From.begin(), From.end()); }

	bool Finite(const std::vector<float>& Buffer, float& nPeak)
	{
		nPeak = 0.0f;
		for (float x : Buffer)
		{
			if (!std::isfinite(x))
				return false;
			nPeak = std::max(nPeak, std::fabs(x));
		}
		return true;
	}

	double Rms(const std::vector<float>& Buffer, size_t nFrom = 0, size_t nTo = ~size_t(0))
	{
		nTo = std::min(nTo, Buffer.size() / 2);
		double nSum = 0.0;
		for (size_t i = nFrom; i < nTo; ++i)
			nSum += Buffer[i * 2] * Buffer[i * 2];
		return nTo > nFrom ? std::sqrt(nSum / (nTo - nFrom)) : 0.0;
	}

	// Kmitočet z průchodů nulou (vzestupných) levého kanálu, s lineární interpolací
	double Frequency(const std::vector<float>& Buffer, size_t nFrom, size_t nTo)
	{
		double nFirst = -1.0, nLast = -1.0;
		unsigned nCount = 0;
		for (size_t i = nFrom + 1; i < nTo; ++i)
		{
			const float a = Buffer[(i - 1) * 2], b = Buffer[i * 2];
			if (a < 0.0f && b >= 0.0f)
			{
				const double t = (i - 1) + a / (a - b);
				if (nFirst < 0.0)
					nFirst = t;
				else
					++nCount;
				nLast = t;
			}
		}
		return nCount ? nCount * Rate / (nLast - nFirst) : 0.0;
	}

	// WAV se sestaví v paměti a zapíše jedním fwrite (zápis po vzorcích do
	// sdílené složky Dockeru je velmi pomalý)
	void WriteWav(const std::string& Path, const std::vector<float>& Buffer)
	{
		const uint32_t nData = static_cast<uint32_t>(Buffer.size() * 2);
		std::vector<uint8_t> File;
		File.reserve(44 + nData);
		auto Bytes = [&File](const char* p, size_t n) { File.insert(File.end(), p, p + n); };
		auto U32 = [&File](uint32_t v) { for (int i = 0; i < 4; ++i) File.push_back(static_cast<uint8_t>(v >> (8 * i))); };
		auto U16 = [&File](uint16_t v) { File.push_back(static_cast<uint8_t>(v)); File.push_back(static_cast<uint8_t>(v >> 8)); };
		Bytes("RIFF", 4);
		U32(36 + nData);
		Bytes("WAVEfmt ", 8);
		U32(16);
		U16(1);
		U16(2);
		U32(Rate);
		U32(Rate * 4);
		U16(4);
		U16(16);
		Bytes("data", 4);
		U32(nData);
		for (float x : Buffer)
		{
			const float c = x > 1.0f ? 1.0f : x < -1.0f ? -1.0f : x;
			U16(static_cast<uint16_t>(static_cast<int16_t>(lround(c * 32767.0f))));
		}
		FILE* f = fopen(Path.c_str(), "wb");
		if (!f)
			return;
		fwrite(File.data(), 1, File.size(), f);
		fclose(f);
		printf("  -> %s\n", Path.c_str());
	}

	// ---------------------------------------------------------------- BRR

	void TestBrr()
	{
		printf("BRR encoder\n");
		constexpr size_t Count = 4096;
		std::vector<int16_t> Pcm(Count), Decoded(Count);
		for (size_t i = 0; i < Count; ++i)
			Pcm[i] = static_cast<int16_t>(20000.0 * std::sin(2.0 * M_PI * 440.0 * i / 32000.0));

		std::vector<uint8_t> Brr(SnesBrr::EncodedSize(Count));
		const size_t nBytes = SnesBrr::Encode(Pcm.data(), Count, -1, Brr.data());
		Check(nBytes == Count / 16 * 9, "9 bytes per 16 samples");
		int History[2] = {0, 0};
		SnesBrr::Decode(Brr.data(), Count / 16, Decoded.data(), History);

		double nSignal = 0.0, nNoise = 0.0;
		for (size_t i = 0; i < Count; ++i)
		{
			nSignal += double(Pcm[i]) * Pcm[i];
			const double d = double(Pcm[i]) - Decoded[i];
			nNoise += d * d;
		}
		const double nSnr = 10.0 * std::log10(nSignal / std::max(nNoise, 1.0));
		printf("  sine 440 Hz: SNR %.1f dB\n", nSnr);
		Check(nSnr > 40.0, "sine SNR > 40 dB");
		Check((Brr[0] >> 2 & 3) == 0, "first block uses filter 0");
		Check((Brr[nBytes - 9] & 3) == 1, "one-shot: end flag without loop in the last block");

		// Smyčka od vzorku 1024: blok smyčky má filtr 0, poslední blok konec + smyčka
		const size_t nLoopBlock = 1024 / 16;
		SnesBrr::Encode(Pcm.data(), Count, 1024, Brr.data());
		Check((Brr[nLoopBlock * 9] >> 2 & 3) == 0, "loop block uses filter 0");
		Check((Brr[nBytes - 9] & 3) == 3, "looped: end + loop flags in the last block");

		// Šum (náročný signál): SNR pořád rozumné
		uint32_t nSeed = 1;
		for (size_t i = 0; i < Count; ++i)
		{
			nSeed = nSeed * 1103515245u + 12345u;
			Pcm[i] = static_cast<int16_t>((nSeed >> 16 & 0x7FFF) - 0x4000);
		}
		SnesBrr::Encode(Pcm.data(), Count, -1, Brr.data());
		History[0] = History[1] = 0;
		SnesBrr::Decode(Brr.data(), Count / 16, Decoded.data(), History);
		nSignal = nNoise = 0.0;
		for (size_t i = 0; i < Count; ++i)
		{
			nSignal += double(Pcm[i]) * Pcm[i];
			const double d = double(Pcm[i]) - Decoded[i];
			nNoise += d * d;
		}
		const double nNoiseSnr = 10.0 * std::log10(nSignal / std::max(nNoise, 1.0));
		printf("  white noise: SNR %.1f dB\n", nNoiseSnr);
		Check(nNoiseSnr > 15.0, "noise SNR > 15 dB");
	}

	// ---------------------------------------------------------------- vestavěná sada

	void TestBuiltin(const std::string& OutDir)
	{
		printf("Built-in set\n");
		CSnesBank Bank;
		Check(Bank.BuildBuiltin(4), "built-in bank builds");
		printf("  %u samples, %u of %u bytes, echo at 0x%04X\n", Bank.GetSourceCount(), Bank.GetSampleBytes(),
		       Bank.GetSampleSpace(), Bank.GetEchoAddress());
		Check(Bank.GetEchoAddress() + Bank.GetEchoDelay() * 2048 <= CSnesBank::RamSize, "echo buffer inside ARAM");

		// A4 na flétně (program 74 = index 73): 440 Hz přes skutečný čip
		CSnesCore Core(Rate);
		Check(Core.IsReady(), "core ready");
		Core.SetBank(&Bank);
		Core.ShortMessage(Msg(0xB0, 91, 0));
		Core.ShortMessage(Msg(0xC0, 73));
		Core.ShortMessage(Msg(0x90, 69, 100));
		std::vector<float> Out = Render(Core, Rate);
		const double nFreq = Frequency(Out, Rate / 4, Rate);
		printf("  A4: %.2f Hz\n", nFreq);
		Check(std::fabs(nFreq - 440.0) < 440.0 * 0.003, "A4 = 440 Hz (+-5 cents)");
		Core.ShortMessage(Msg(0x80, 69));
		Out = Render(Core, Rate);
		Check(Core.GetActiveVoices() == 0, "voice freed after release");

		// Pitch bend +2 půltóny → B4
		Core.ShortMessage(Msg(0xE0, 0x7F, 0x7F));
		Core.ShortMessage(Msg(0x90, 69, 100));
		Out = Render(Core, Rate / 2);
		const double nBend = Frequency(Out, Rate / 8, Rate / 2);
		printf("  A4 + bend 2: %.2f Hz\n", nBend);
		Check(std::fabs(nBend - 493.88) < 493.88 * 0.004, "pitch bend +2 semitones");
		Core.ShortMessage(Msg(0xE0, 0x00, 0x40));
		Core.ShortMessage(Msg(0x80, 69));
		Render(Core, Rate);

		// 10 not na varhanách (program 17 = index 16): 8 hlasů, další kradou
		Core.ShortMessage(Msg(0xC0, 16));
		for (unsigned i = 0; i < 10; ++i)
			Core.ShortMessage(Msg(0x90, static_cast<uint8_t>(48 + i * 2), 100));
		Out = Render(Core, Rate / 2);
		float nPeak = 0.0f;
		Check(Core.GetActiveVoices() == 8, "10 notes -> 8 voices (stealing)");
		Check(Finite(Out, nPeak) && nPeak < 0.98f, "8 voices: no NaN, no clipping (peak < 0.98)");
		printf("  8 voices peak %.3f\n", nPeak);
		for (unsigned i = 0; i < 10; ++i)
			Core.ShortMessage(Msg(0x80, static_cast<uint8_t>(48 + i * 2)));
		Render(Core, Rate);
		Check(Core.GetActiveVoices() == 0, "all voices freed after note off");

		// Echo: krátká nota (woodblock, program 116 = index 115), energie 0,3-0,6 s po úderu
		auto EchoTail = [&](uint8_t nSend) {
			CSnesCore Echo(Rate);
			Echo.SetBank(&Bank);
			Echo.ShortMessage(Msg(0xB0, 91, nSend));
			Echo.ShortMessage(Msg(0xC0, 115)); // woodblock (perkusní, krátké)
			Echo.ShortMessage(Msg(0x90, 72, 120));
			Echo.ShortMessage(Msg(0x80, 72));
			const std::vector<float> Tail = Render(Echo, Rate);
			return Rms(Tail, Rate * 3 / 10, Rate * 6 / 10);
		};
		const double nDry = EchoTail(0), nWet = EchoTail(127);
		printf("  echo tail RMS: send 0 %.5f, send 127 %.5f\n", nDry, nWet);
		Check(nWet > nDry * 4.0 + 1e-4, "CC 91 sends to the echo");

		// Bicí: kopák, snare, hi-hat zavřený / otevřený (exkluzivní skupina)
		CSnesCore Drums(Rate);
		Drums.SetBank(&Bank);
		Drums.ShortMessage(Msg(0x99, 46, 100));
		Render(Drums, Rate / 20);
		Drums.ShortMessage(Msg(0x99, 42, 100));
		Render(Drums, Rate / 50);
		Check(Drums.GetActiveVoices() == 1, "closed hi-hat cuts the open one");
		Drums.ShortMessage(Msg(0x99, 36, 120));
		Drums.ShortMessage(Msg(0x89, 36));
		Out = Render(Drums, Rate / 10);
		Check(Rms(Out) > 0.01, "drums play on after note off");

		// Ukázka: stupnice několika rodin GM + bicí
		std::vector<float> Demo;
		CSnesCore Song(Rate);
		Song.SetBank(&Bank);
		Song.ShortMessage(Msg(0xB0, 91, 50));
		const uint8_t Programs[] = {0, 16, 24, 32, 40, 48, 56, 64, 73, 80, 88, 104};
		for (uint8_t nProgram : Programs)
		{
			Song.ShortMessage(Msg(0xC0, nProgram));
			for (uint8_t nNote : {60, 64, 67, 72})
			{
				Song.ShortMessage(Msg(0x90, nNote, 100));
				if (nNote == 60)
					Song.ShortMessage(Msg(0x99, 36, 110));
				else
					Song.ShortMessage(Msg(0x99, 42, 90));
				Append(Demo, Render(Song, Rate / 6));
				Song.ShortMessage(Msg(0x80, nNote));
			}
		}
		Append(Demo, Render(Song, Rate));
		Check(Finite(Demo, nPeak) && nPeak < 1.0f, "built-in demo: no NaN, no clipping");
		printf("  demo peak %.3f\n", nPeak);
		WriteWav(OutDir + "/snes_builtin.wav", Demo);
	}

	// ---------------------------------------------------------------- SoundFonty

	std::vector<uint8_t> ReadAll(const std::string& Path)
	{
		std::vector<uint8_t> Data;
		FILE* f = fopen(Path.c_str(), "rb");
		if (!f)
			return Data;
		fseek(f, 0, SEEK_END);
		Data.resize(static_cast<size_t>(ftell(f)));
		fseek(f, 0, SEEK_SET);
		if (fread(Data.data(), 1, Data.size(), f) != Data.size())
			Data.clear();
		fclose(f);
		return Data;
	}

	void FindSf2(const std::string& Dir, std::vector<std::string>& Files, unsigned nDepth)
	{
		DIR* pDir = opendir(Dir.c_str());
		if (!pDir)
			return;
		std::vector<std::string> Names;
		while (dirent* pEntry = readdir(pDir))
			if (pEntry->d_name[0] != '.')
				Names.push_back(pEntry->d_name);
		closedir(pDir);
		std::sort(Names.begin(), Names.end());
		for (const std::string& Name : Names)
		{
			const std::string Path = Dir + "/" + Name;
			if (Name.size() > 4 && (Name.compare(Name.size() - 4, 4, ".sf2") == 0 || Name.compare(Name.size() - 4, 4, ".SF2") == 0))
				Files.push_back(Path);
			else if (nDepth)
				FindSf2(Path, Files, nDepth - 1);
		}
	}

	void TestSoundFont(const std::string& Path, const std::string& OutDir, double& nLoadPercent)
	{
		const size_t nSlash = Path.find_last_of('/');
		const std::string Name = Path.substr(nSlash + 1, Path.size() - nSlash - 5);
		printf("SoundFont %s\n", Name.c_str());
		const std::vector<uint8_t> Data = ReadAll(Path);
		if (Data.empty())
		{
			Check(false, "file readable");
			return;
		}

		for (unsigned nEdl : {4u, 15u})
		{
			CSnesBank Bank;
			const auto t0 = std::chrono::steady_clock::now();
			const char* pError = Bank.BuildFromSf2(Data.data(), Data.size(), nEdl);
			const double nMs = 1000.0 * std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
			if (pError)
				printf("  error: %s\n", pError);
			char Text[160];
			snprintf(Text, sizeof(Text), "EDL %u: converted (%u samples, %u of %u bytes, max %u Hz, %.0f ms on PC)", nEdl,
			         Bank.GetSourceCount(), Bank.GetSampleBytes(), Bank.GetSampleSpace(), Bank.GetMaxRate(), nMs);
			Check(!pError && Bank.GetSampleBytes() <= Bank.GetSampleSpace(), Text);
			if (pError || nEdl != 4)
				continue;

			printf("  programs: %s, %s, %s, %s\n", Bank.GetProgramName(0), Bank.GetProgramName(24), Bank.GetProgramName(48),
			       Bank.GetProgramName(73));

			// Ukázka: několik programů GM s akordem, bicí, echo
			std::vector<float> Demo;
			CSnesCore Song(Rate);
			Song.SetBank(&Bank);
			Song.ShortMessage(Msg(0xB0, 91, 40));
			Song.ShortMessage(Msg(0xB1, 91, 40));
			Song.ShortMessage(Msg(0xC1, 33)); // bas
			double nRenderSeconds = 0.0;
			size_t nRenderFrames = 0;
			const uint8_t Programs[] = {0, 4, 16, 24, 40, 48, 56, 61, 65, 73, 80, 89};
			for (uint8_t nProgram : Programs)
			{
				Song.ShortMessage(Msg(0xC0, nProgram));
				for (uint8_t nNote : {60, 64, 67})
					Song.ShortMessage(Msg(0x90, nNote, 100));
				Song.ShortMessage(Msg(0x91, 36, 100));
				for (unsigned nBeat = 0; nBeat < 4; ++nBeat)
				{
					Song.ShortMessage(Msg(0x99, nBeat & 1 ? 38 : 36, 110));
					Song.ShortMessage(Msg(0x99, 42, 80));
					const auto t1 = std::chrono::steady_clock::now();
					Append(Demo, Render(Song, Rate / 4));
					nRenderSeconds += std::chrono::duration<double>(std::chrono::steady_clock::now() - t1).count();
					nRenderFrames += Rate / 4;
				}
				for (uint8_t nNote : {60, 64, 67})
					Song.ShortMessage(Msg(0x80, nNote));
				Song.ShortMessage(Msg(0x81, 36));
			}
			Append(Demo, Render(Song, Rate));
			float nPeak = 0.0f;
			Check(Finite(Demo, nPeak) && nPeak < 1.0f, "demo: no NaN, no clipping");
			nLoadPercent = std::max(nLoadPercent, 100.0 * nRenderSeconds * Rate / nRenderFrames);
			printf("  demo peak %.3f, render %.2f %% of real time\n", nPeak, 100.0 * nRenderSeconds * Rate / nRenderFrames);
			std::string File = Name;
			std::replace(File.begin(), File.end(), ' ', '_');
			WriteWav(OutDir + "/snes_" + File + ".wav", Demo);
		}
	}

	// ---------------------------------------------------------------- zátěž

	double TestLoad()
	{
		printf("Load (8 voices, echo EDL 15, vibrato)\n");
		CSnesBank Bank;
		Bank.BuildBuiltin(15);
		CSnesCore Core(Rate);
		Core.SetBank(&Bank);
		Core.ShortMessage(Msg(0xB0, 80, 127));
		Core.ShortMessage(Msg(0xB0, 91, 100));
		Core.ShortMessage(Msg(0xB0, 1, 100));
		Core.ShortMessage(Msg(0xC0, 48));
		for (unsigned i = 0; i < 8; ++i)
			Core.ShortMessage(Msg(0x90, static_cast<uint8_t>(48 + i * 3), 100));
		const auto t0 = std::chrono::steady_clock::now();
		const std::vector<float> Out = Render(Core, Rate * 10);
		const double nSeconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
		float nPeak = 0.0f;
		Check(Core.GetActiveVoices() == 8 && Finite(Out, nPeak) && nPeak < 0.98f, "8 voices for 10 s: no NaN, no clipping (peak < 0.98)");
		const double nPercent = 100.0 * nSeconds / 10.0;
		printf("  render %.2f %% of real time on PC, peak %.3f\n", nPercent, nPeak);
		return nPercent;
	}
}

int main(int argc, char** argv)
{
	setvbuf(stdout, nullptr, _IOLBF, 0);
	const std::string OutDir = argc > 1 ? argv[1] : "/out/snes";
	const std::string Sf2Dir = argc > 2 ? argv[2] : "/sf2";

	TestBrr();
	TestBuiltin(OutDir);
	double nLoad = TestLoad();

	// Argumenty 3+: SoundFonty (relativně k Sf2Dir), jinak všechny ve složce (2 úrovně)
	std::vector<std::string> Files;
	for (int i = 3; i < argc; ++i)
		Files.push_back(Sf2Dir + "/" + argv[i]);
	if (argc <= 3)
		FindSf2(Sf2Dir, Files, 2);
	for (const std::string& File : Files)
		TestSoundFont(File, OutDir, nLoad);

	// Pi 3 (Cortex-A53, 1,2 GHz) je pro tento typ kódu zhruba 10-15x pomalejší než PC
	printf("Max render load on PC %.2f %% -> Pi 3 estimate about %.0f-%.0f %% of one core\n", nLoad, nLoad * 10.0,
	       nLoad * 15.0);

	printf(g_nErrors ? "%d test(s) FAILED\n" : "All tests passed\n", g_nErrors);
	return g_nErrors ? 1 : 0;
}
