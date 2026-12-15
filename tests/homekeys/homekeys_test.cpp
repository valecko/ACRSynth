//
// homekeys_test.cpp
//
// ACRSynth: host test jádra enginu Home Keys (CHomeKeysCore + port GT913 z MAME) –
// bez Circle, v kontejneru mt32pi-build (tests/homekeys/build_homekeys_test.sh).
//
//   homekeys_test <složka s ROM> <out dir> [model]
//   homekeys_test --norom
//
// Kontroly:
// - bez ROM: Start() odmítne chybějící ROM i špatnou velikost (obal pak hlásí
//   "No ROM <model>")
// - pro každý model, jehož ROM (název jako v MAME) je ve složce:
//   - velikost a CRC32 jako v MAME
//   - náběh firmwaru do příjmu MIDI, ticho bez not
//   - ladění: A4 (nota 69) na několika hlasech, nejlepší do ±1,5 Hz Goertzelem
//   - program change 0 -> 10: jiné spektrum
//   - polyfonie: akord 8 not zapne alespoň 8 hlasů čipu, po note off utichne
//   - zátěž: CPU na 1 s výstupu 48 kHz bez not a s 8 notami (nejlepší ze 3 běhů)
//   - demo WAV <out dir>/homekeys_<model>.wav (stupnice a hlasy)
//
// Návratový kód 0 = vše OK, 1 = některá kontrola selhala.
//

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdarg>
#include <cstdint>
#include <cstdlib>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#include "synth/homekeys/homekeyscore.h"

namespace
{
	constexpr unsigned SampleRate = 48000;
	constexpr double Pi = 3.14159265358979323846;
	using TModel = CHomeKeysCore::TModel;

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
		return nStatus | (static_cast<uint32_t>(nData1) << 8) | (static_cast<uint32_t>(nData2) << 16);
	}

	void Render(CHomeKeysCore& Core, std::vector<float>& Out, double nSeconds, double* pMicros = nullptr)
	{
		const size_t nFrames = static_cast<size_t>(nSeconds * SampleRate);
		const size_t nBase = Out.size();
		Out.resize(nBase + nFrames * 2);
		const auto Start = std::chrono::steady_clock::now();
		for (size_t f = 0; f < nFrames; f += 256)
			Core.Render(&Out[nBase + f * 2], std::min<size_t>(256, nFrames - f));
		if (pMicros)
			*pMicros = std::chrono::duration<double, std::micro>(std::chrono::steady_clock::now() - Start).count();
	}

	double Peak(const std::vector<float>& Buffer, size_t nFrom = 0)
	{
		double nPeak = 0.0;
		for (size_t i = nFrom * 2; i < Buffer.size(); ++i)
			nPeak = std::max(nPeak, static_cast<double>(std::fabs(Buffer[i])));
		return nPeak;
	}

	double Goertzel(const std::vector<float>& Buffer, size_t nFrom, double f)
	{
		const size_t nCount = Buffer.size() / 2 - nFrom;
		const double w = 2.0 * Pi * f / SampleRate, c = 2.0 * std::cos(w);
		double s1 = 0.0, s2 = 0.0;
		for (size_t n = 0; n < nCount; ++n)
		{
			const double nWin = 0.5 - 0.5 * std::cos(2.0 * Pi * n / (nCount - 1));
			const double s0 = (Buffer[(nFrom + n) * 2] + Buffer[(nFrom + n) * 2 + 1]) * nWin + c * s1 - s2;
			s2 = s1;
			s1 = s0;
		}
		return s1 * s1 + s2 * s2 - c * s1 * s2;
	}

	double GoertzelPeak(const std::vector<float>& Buffer, size_t nFrom, double f0, double nSpan)
	{
		double nBest = f0, nBestPower = -1.0;
		for (double f = f0 - nSpan; f <= f0 + nSpan; f += 0.05)
		{
			const double nPower = Goertzel(Buffer, nFrom, f);
			if (nPower > nBestPower)
			{
				nBestPower = nPower;
				nBest = f;
			}
		}
		return nBest;
	}

	std::vector<double> Harmonics(const std::vector<float>& Buffer, size_t nFrom, double f0)
	{
		std::vector<double> H;
		double nSum = 0.0;
		for (int h = 1; h <= 8; ++h)
		{
			H.push_back(std::sqrt(Goertzel(Buffer, nFrom, f0 * h)));
			nSum += H.back();
		}
		for (double& x : H)
			x = nSum > 0.0 ? x / nSum : 0.0;
		return H;
	}

	void WriteWav(const std::string& Path, const std::vector<float>& Buffer)
	{
		FILE* pFile = fopen(Path.c_str(), "wb");
		if (!pFile)
			return;
		const uint32_t nData = static_cast<uint32_t>(Buffer.size() * 2);
		auto Put32 = [&](uint32_t v) { fwrite(&v, 4, 1, pFile); };
		auto Put16 = [&](uint16_t v) { fwrite(&v, 2, 1, pFile); };
		fwrite("RIFF", 1, 4, pFile);
		Put32(36 + nData);
		fwrite("WAVEfmt ", 1, 8, pFile);
		Put32(16);
		Put16(1);
		Put16(2);
		Put32(SampleRate);
		Put32(SampleRate * 4);
		Put16(4);
		Put16(16);
		fwrite("data", 1, 4, pFile);
		Put32(nData);
		for (float s : Buffer)
		{
			const int n = static_cast<int>(std::max(-1.0f, std::min(1.0f, s)) * 32767.0f);
			Put16(static_cast<uint16_t>(static_cast<int16_t>(n)));
		}
		fclose(pFile);
	}

	std::vector<uint8_t> LoadFile(const std::string& Path)
	{
		std::vector<uint8_t> Data;
		FILE* pFile = fopen(Path.c_str(), "rb");
		if (!pFile)
			return Data;
		uint8_t Buffer[65536];
		size_t n;
		while ((n = fread(Buffer, 1, sizeof(Buffer), pFile)) > 0)
			Data.insert(Data.end(), Buffer, Buffer + n);
		fclose(pFile);
		return Data;
	}

	void TestNoRom()
	{
		printf("No ROM\n");
		CHomeKeysCore Core(SampleRate);
		Check(!Core.Start(TModel::CTK551, nullptr, 0), "missing ROM rejected");
		std::vector<uint8_t> Wrong(0x200000, 0);
		Check(!Core.Start(TModel::CTK551, Wrong.data(), Wrong.size()), "2 MB file for CTK-551 rejected (size)");
		Check(!Core.IsRunning(), "core not running");
		std::vector<float> Out;
		Render(Core, Out, 0.1);
		Check(Peak(Out) == 0.0, "render without ROM = silence");
		for (size_t m = 0; m < CHomeKeysCore::ModelCount; ++m)
		{
			const CHomeKeysCore::TModelInfo& Info = CHomeKeysCore::GetModelInfo(static_cast<TModel>(m));
			Check(strlen(Info.pName) <= 8 && Info.nPresets > 0 && *CHomeKeysCore::GetPresetName(static_cast<TModel>(m), Info.nPresets) == 0,
			      "%s: %u presets, preset 0 '%s'", Info.pName, Info.nPresets, CHomeKeysCore::GetPresetName(static_cast<TModel>(m), 0));
		}
	}

	std::vector<float> PlayNote(CHomeKeysCore& Core, uint8_t nProgram, uint8_t nNote, double nSeconds)
	{
		std::vector<float> Out;
		Core.ShortMessage(Msg(0xC0, nProgram));
		Render(Core, Out, 0.1);
		Out.clear();
		Core.ShortMessage(Msg(0x90, nNote, 100));
		Render(Core, Out, nSeconds);
		Core.ShortMessage(Msg(0x80, nNote, 64));
		std::vector<float> Tail;
		Render(Core, Tail, 1.5);
		return Out;
	}

	void TestModel(TModel Model, const std::string& RomDir, const std::string& OutDir)
	{
		const CHomeKeysCore::TModelInfo& Info = CHomeKeysCore::GetModelInfo(Model);
		std::string Path = RomDir + "/" + Info.pRomFile;
		std::vector<uint8_t> Rom = LoadFile(Path);
		if (Rom.empty())
		{
			// starší název v sadách MAME (0.264)
			Path = RomDir + "/" + Info.pRomFileOld;
			Rom = LoadFile(Path);
		}
		if (Rom.empty())
		{
			printf("%s: no ROM %s (skipped)\n", Info.pName, Path.c_str());
			return;
		}
		printf("%s: ROM %s\n", Info.pName, Path.c_str());
		Check(Rom.size() == Info.nRomSize, "ROM size %u B", static_cast<unsigned>(Rom.size()));
		if (Rom.size() != Info.nRomSize)
			return;
		const uint32_t nCRC = CHomeKeysCore::CRC32(Rom.data(), Rom.size());
		Check(nCRC == Info.nRomCRC32, "ROM CRC32 %08x", nCRC);

		CHomeKeysCore Core(SampleRate);
		const auto BootStart = std::chrono::steady_clock::now();
		const bool bStarted = Core.Start(Model, Rom.data(), Rom.size());
		const double nBootWall = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - BootStart).count();
		Check(bStarted, "firmware boot to MIDI receive: %u ms emulated, %.0f ms host", Core.GetBootMillis(), nBootWall);
		if (!bStarted)
			return;

		std::vector<float> Silence;
		Render(Core, Silence, 1.0);
		Check(Peak(Silence) < 1e-3, "silence without notes (peak %.6f)", Peak(Silence));

		// HOMEKEYS_PROBE=1: program change 0–127 na kanálu 1, podpis spektra A4 –
		// kolik hlasů firmware přes MIDI přijímá (stejný podpis = PC ignorován
		// nebo stejný hlas); jen diagnostika, ne test
		if (getenv("HOMEKEYS_PROBE"))
		{
			std::vector<double> Prev;
			for (unsigned nProgram = 0; nProgram < 128; ++nProgram)
			{
				const std::vector<float> Out = PlayNote(Core, static_cast<uint8_t>(nProgram), 69, 0.4);
				const std::vector<double> H = Harmonics(Out, SampleRate / 10, 440.0);
				double nDiff = 0.0;
				for (size_t h = 0; h < H.size() && !Prev.empty(); ++h)
					nDiff += std::fabs(H[h] - Prev[h]);
				printf("    probe PC %3u: peak %.3f, diff to previous %.3f\n", nProgram, Peak(Out), nDiff);
				Prev = H;
			}
			Core.ShortMessage(Msg(0xC0, 0));
		}

		// ladění A4 na několika hlasech (piano s rozladěním apod. nemusí sedět)
		{
			double nBestError = 1e9, nBestF = 0.0, nBestPeak = 0.0;
			unsigned nBestProgram = 0;
			for (uint8_t nProgram : {0, 10, 20, 30, 40, 50, 60, 70})
			{
				if (nProgram >= Info.nPresets)
					continue;
				const std::vector<float> Out = PlayNote(Core, nProgram, 69, 1.0);
				const double f = GoertzelPeak(Out, SampleRate / 4, 440.0, 15.0);
				printf("    program %3u: A4 %.2f Hz, peak %.3f\n", nProgram, f, Peak(Out));
				if (Peak(Out) > 0.01 && std::fabs(f - 440.0) < nBestError)
				{
					nBestError = std::fabs(f - 440.0);
					nBestF = f;
					nBestPeak = Peak(Out);
					nBestProgram = nProgram;
				}
			}
			Check(nBestError < 1.5, "A4 = %.2f Hz (program %u, peak %.3f)", nBestF, nBestProgram, nBestPeak);
		}

		// program change: jiný hlas = jiné spektrum
		{
			const std::vector<float> A = PlayNote(Core, 0, 60, 1.0);
			const uint8_t nOther = static_cast<uint8_t>(Info.nPresets > 10 ? 10 : Info.nPresets - 1);
			const std::vector<float> B = PlayNote(Core, nOther, 60, 1.0);
			const std::vector<double> HA = Harmonics(A, SampleRate / 4, 261.63);
			const std::vector<double> HB = Harmonics(B, SampleRate / 4, 261.63);
			double nDistance = 0.0;
			for (size_t h = 0; h < HA.size(); ++h)
				nDistance += std::fabs(HA[h] - HB[h]);
			Check(Peak(A) > 0.01 && Peak(B) > 0.01 && nDistance > 0.2,
			      "program change 0 -> %u: spectra differ (L1 %.2f, peaks %.3f / %.3f)", nOther, nDistance, Peak(A), Peak(B));
		}

		// polyfonie
		{
			Core.ShortMessage(Msg(0xC0, 0));
			std::vector<float> Out;
			for (uint8_t n = 0; n < 8; ++n)
				Core.ShortMessage(Msg(0x90, static_cast<uint8_t>(48 + 3 * n), 90));
			Render(Core, Out, 0.5);
			const unsigned nVoices = Core.GetActiveVoices();
			for (uint8_t n = 0; n < 8; ++n)
				Core.ShortMessage(Msg(0x80, static_cast<uint8_t>(48 + 3 * n), 64));
			Out.clear();
			Render(Core, Out, 4.0);
			std::vector<float> Last(Out.end() - SampleRate / 5 * 2, Out.end());
			Check(nVoices >= 8 && Peak(Last) < 1e-3, "8 notes: %u chip voices, after note off %u voices, tail peak %.6f",
			      nVoices, Core.GetActiveVoices(), Peak(Last));
		}

		// zátěž
		{
			double nIdle = 1e30, nBusy = 1e30;
			for (int r = 0; r < 3; ++r)
			{
				std::vector<float> Out;
				double nMicros;
				Render(Core, Out, 1.0, &nMicros);
				nIdle = std::min(nIdle, nMicros);
			}
			for (uint8_t n = 0; n < 8; ++n)
				Core.ShortMessage(Msg(0x90, static_cast<uint8_t>(48 + 3 * n), 90));
			for (int r = 0; r < 3; ++r)
			{
				std::vector<float> Out;
				double nMicros;
				Render(Core, Out, 1.0, &nMicros);
				nBusy = std::min(nBusy, nMicros);
			}
			for (uint8_t n = 0; n < 8; ++n)
				Core.ShortMessage(Msg(0x80, static_cast<uint8_t>(48 + 3 * n), 64));
			std::vector<float> Out;
			Render(Core, Out, 3.0);
			printf("  [MEASURE] load per 1 s of 48 kHz output: %.0f ms idle, %.0f ms with 8 notes\n", nIdle / 1000.0,
			       nBusy / 1000.0);
		}

		Check(!Core.HasCrashed(), "no illegal instruction, %u MIDI bytes pending", Core.GetPendingMIDIBytes());

		// demo: stupnice na hlasu 0, pak akordy na deseti hlasech
		{
			std::vector<float> Demo;
			Core.ShortMessage(Msg(0xC0, 0));
			for (uint8_t n : {60, 62, 64, 65, 67, 69, 71, 72})
			{
				Core.ShortMessage(Msg(0x90, n, 100));
				Render(Core, Demo, 0.25);
				Core.ShortMessage(Msg(0x80, n, 64));
			}
			Render(Core, Demo, 0.5);
			for (unsigned i = 1; i <= 10; ++i)
			{
				const uint8_t nProgram = static_cast<uint8_t>(i * Info.nPresets / 11);
				Core.ShortMessage(Msg(0xC0, nProgram));
				Render(Core, Demo, 0.05);
				for (uint8_t n : {60, 64, 67})
					Core.ShortMessage(Msg(0x90, n, 100));
				Render(Core, Demo, 0.8);
				for (uint8_t n : {60, 64, 67})
					Core.ShortMessage(Msg(0x80, n, 64));
				Render(Core, Demo, 0.3);
			}
			Render(Core, Demo, 1.0);
			printf("  demo peak %.3f\n", Peak(Demo));
			WriteWav(OutDir + "/homekeys_" + Info.pKey + ".wav", Demo);
		}
	}
}

int main(int argc, char** argv)
{
	TestNoRom();
	if (argc >= 3)
	{
		for (size_t m = 0; m < CHomeKeysCore::ModelCount; ++m)
		{
			const TModel Model = static_cast<TModel>(m);
			if (argc < 4 || strcmp(argv[3], CHomeKeysCore::GetModelInfo(Model).pKey) == 0)
				TestModel(Model, argv[1], argv[2]);
		}
	}
	else if (argc < 2 || strcmp(argv[1], "--norom") != 0)
	{
		printf("usage: homekeys_test <ROM dir> <out dir> [model] | --norom\n");
		return 1;
	}

	printf(nFailures ? "FAILED: %d\n" : "ALL OK\n", nFailures);
	return nFailures ? 1 : 0;
}
