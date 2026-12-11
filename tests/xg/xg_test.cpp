//
// xg_test.cpp
//
// ACRSynth: host test jádra enginu XG (CXGCore + port H8/3002, H8/3003 a SWP00
// z MAME) – bez Circle, v kontejneru mt32pi-build (tests/xg/build_xg_test.sh).
//
//   xg_test <složka s ROM (archive/roms/xg)> <out dir> [db50xg|mu10|mu50]
//   xg_test --norom
//
// Kontroly pro každý model (DB50XG, MU10, MU50; bez třetího argumentu všechny):
// - bez ROM: Start() odmítne chybějící ROM i špatnou velikost (obal pak hlásí
//   "Missing XG ROMs")
// - ROM: velikost a CRC32 jako MAME
// - náběh firmwaru do příjmu MIDI, ticho bez not, XG System On
// - ladění: A4 (nota 69) Square Lead a Flute = 440 Hz Goertzelem (±1,5 Hz)
// - GM program change: Acoustic Grand a Trumpet na stejné notě mají jiné spektrum
// - bicí na kanálu 10: nota 38 (snare) je šumová (víc vysokých kmitočtů než
//   stejná nota na kanálu 1)
// - pan CC 10, polyfonie: akord 16 not zapne alespoň 16 hlasů, po note off ticho
// - zátěž: CPU na 1 s výstupu 48 kHz bez not a se 16 notami (nejlepší ze 3 běhů)
// - demo WAV <out dir>/xg_demo_<model>.wav
//
// Návratový kód 0 = vše OK, 1 = některá kontrola selhala.
//

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#include "synth/xg/xgcore.h"

namespace
{
	constexpr unsigned SampleRate = 48000;
	constexpr double Pi = 3.14159265358979323846;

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

	// Render nSeconds do bufferu (stereo), volitelně doba výpočtu
	void Render(CXGCore& Core, std::vector<float>& Out, double nSeconds, double* pMicros = nullptr)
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

	// Podíl energie první diference (vysoké kmitočty) k energii signálu, levý kanál
	double Brightness(const std::vector<float>& Buffer, size_t nFrom = 0)
	{
		double nSignal = 0.0, nDiff = 0.0;
		for (size_t f = nFrom + 1; f < Buffer.size() / 2; ++f)
		{
			const double x = Buffer[f * 2], d = x - Buffer[(f - 1) * 2];
			nSignal += x * x;
			nDiff += d * d;
		}
		return nSignal > 0.0 ? nDiff / nSignal : 0.0;
	}

	// Výkon Goertzelem na kmitočtu f (levý kanál od nFrom, Hannovo okno)
	double Goertzel(const std::vector<float>& Buffer, size_t nFrom, double f)
	{
		const size_t nCount = Buffer.size() / 2 - nFrom;
		const double w = 2.0 * Pi * f / SampleRate, c = 2.0 * std::cos(w);
		double s1 = 0.0, s2 = 0.0;
		for (size_t n = 0; n < nCount; ++n)
		{
			const double nWin = 0.5 - 0.5 * std::cos(2.0 * Pi * n / (nCount - 1));
			const double s0 = Buffer[(nFrom + n) * 2] * nWin + c * s1 - s2;
			s2 = s1;
			s1 = s0;
		}
		return s1 * s1 + s2 * s2 - c * s1 * s2;
	}

	// Nejsilnější kmitočet Goertzelem v okolí f0 (krok 0,05 Hz)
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

	// Relativní síla harmonických 1..8 (spektrální „otisk“ tónu)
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

	std::vector<uint8_t> LoadFile(const char* pPath)
	{
		std::vector<uint8_t> Data;
		FILE* pFile = fopen(pPath, "rb");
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
		CXGCore Core(SampleRate);
		Check(!Core.Start(CXGCore::TModel::DB50XG, nullptr, 0, nullptr, 0), "missing ROM rejected");
		std::vector<uint8_t> Fw(CXGCore::FirmwareSize, 0), Small(0x200000, 0);
		Check(!Core.Start(CXGCore::TModel::MU10, Fw.data(), Fw.size(), Small.data(), Small.size()),
		      "2 MB wave ROM rejected (size)");
		Check(!Core.IsRunning(), "core not running");
		std::vector<float> Out;
		Render(Core, Out, 0.1);
		Check(Peak(Out) == 0.0, "render without ROM = silence");
	}

	// Jedna nota: render nSeconds od note on, note off, krátký dozvuk
	std::vector<float> PlayNote(CXGCore& Core, uint8_t nChannel, uint8_t nProgram, uint8_t nNote, double nSeconds)
	{
		std::vector<float> Out;
		if (nChannel != 9)
			Core.ShortMessage(Msg(0xC0 | nChannel, nProgram));
		Render(Core, Out, 0.05);
		Out.clear();
		Core.ShortMessage(Msg(0x90 | nChannel, nNote, 100));
		Render(Core, Out, nSeconds);
		Core.ShortMessage(Msg(0x80 | nChannel, nNote, 64));
		std::vector<float> Tail;
		Render(Core, Tail, 1.0);
		return Out;
	}

	struct TRomSet
	{
		const char* pName;
		CXGCore::TModel Model;
		const char* pFirmware;
		uint32_t nFirmwareCRC;
		const char* pWave[2];
		uint32_t nWaveCRC[2];
	};

	const TRomSet RomSets[] = {
		{"db50xg", CXGCore::TModel::DB50XG, "db50xg_extracted/xr253a0.ic7", 0x6c2a2c49,
		 {"db50xg_extracted/xq730b0.ic9", "db50xg_extracted/xq731b0.ic10"}, {0xd4adbc7e, 0x7b68f475}},
		{"mu10", CXGCore::TModel::MU10, "mu10_extracted/xs289a0.ic07", 0x6438c5a7,
		 {"mu10_extracted/xr709a0.ic11", nullptr}, {0x4261c0bc, 0}},
		{"mu50", CXGCore::TModel::MU50, "mu50_extracted/xr174c0.ic7", 0x902520a4,
		 {"mu50_extracted/xq057c0.ic18", "mu50_extracted/xq058c0.ic19"}, {0xd4adbc7e, 0x7b68f475}},
	};

	bool TestWithRom(const TRomSet& Set, const std::string& RomDir, const std::string& OutDir)
	{
		printf("Model %s\n", Set.pName);
		const std::vector<uint8_t> Fw = LoadFile((RomDir + "/" + Set.pFirmware).c_str());
		const uint32_t nFwCRC = CXGCore::CRC32(Fw.data(), Fw.size());
		Check(Fw.size() == CXGCore::FirmwareSize && nFwCRC == Set.nFirmwareCRC, "firmware %s: %u B, CRC32 %08x",
		      Set.pFirmware, static_cast<unsigned>(Fw.size()), nFwCRC);
		std::vector<uint8_t> Wave;
		for (int i = 0; i < 2; ++i)
		{
			if (!Set.pWave[i])
				continue;
			const std::vector<uint8_t> Part = LoadFile((RomDir + "/" + Set.pWave[i]).c_str());
			const uint32_t nCRC = CXGCore::CRC32(Part.data(), Part.size());
			Check(nCRC == Set.nWaveCRC[i], "wave ROM %s: %u B, CRC32 %08x", Set.pWave[i], static_cast<unsigned>(Part.size()), nCRC);
			Wave.insert(Wave.end(), Part.begin(), Part.end());
		}
		if (Fw.size() != CXGCore::FirmwareSize || Wave.size() != CXGCore::WaveSize)
			return false;

		CXGCore Core(SampleRate);
		const auto BootStart = std::chrono::steady_clock::now();
		const bool bStarted = Core.Start(Set.Model, Fw.data(), Fw.size(), Wave.data(), Wave.size());
		const double nBootWall = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - BootStart).count();
		Check(bStarted, "firmware boot to MIDI receive: %u ms emulated, %.0f ms host", Core.GetBootMillis(), nBootWall);
		if (!bStarted)
			return false;

		// po zapnutí příjmu firmware ještě dokončí inicializaci
		{
			std::vector<float> Warm;
			Render(Core, Warm, 1.0);
		}

		// ticho
		std::vector<float> Silence;
		Render(Core, Silence, 1.0);
		const double nSilencePeak = Peak(Silence);
		Check(nSilencePeak < 1e-3, "silence without notes (peak %.6f)", nSilencePeak);

		// XG System On (firmware se resetuje do XG, pak dál přijímá)
		{
			const uint8_t XGOn[] = {0xF0, 0x43, 0x10, 0x4C, 0x00, 0x00, 0x7E, 0x00, 0xF7};
			Core.SysEx(XGOn, sizeof(XGOn));
			std::vector<float> Out;
			Render(Core, Out, 0.5);
			const std::vector<float> Note = PlayNote(Core, 0, 0, 60, 0.5);
			Check(Peak(Note) > 0.01 && Core.GetPendingMIDIBytes() == 0, "XG System On, then note plays (peak %.3f)", Peak(Note));
		}

		// ladění A4
		for (uint8_t nProgram : {80, 73})
		{
			const std::vector<float> Out = PlayNote(Core, 0, nProgram, 69, 1.5);
			const double f = GoertzelPeak(Out, SampleRate / 2, 440.0, 10.0);
			Check(std::fabs(f - 440.0) < 1.5 && Peak(Out) > 0.01, "A4 %s = %.2f Hz (peak %.3f)",
			      CXGCore::GetProgramName(nProgram), f, Peak(Out));
		}

		// GM program change: jiný nástroj = jiné spektrum
		{
			const std::vector<float> Piano = PlayNote(Core, 0, 0, 60, 1.0);
			const std::vector<float> Trumpet = PlayNote(Core, 0, 56, 60, 1.0);
			const double f0 = 261.63;
			const std::vector<double> A = Harmonics(Piano, SampleRate / 4, f0);
			const std::vector<double> B = Harmonics(Trumpet, SampleRate / 4, f0);
			double nDistance = 0.0;
			for (size_t h = 0; h < A.size(); ++h)
				nDistance += std::fabs(A[h] - B[h]);
			Check(Peak(Piano) > 0.01 && Peak(Trumpet) > 0.01 && nDistance > 0.2,
			      "program change Acoustic Grand -> Trumpet: spectra differ (L1 %.2f, peaks %.3f / %.3f)", nDistance,
			      Peak(Piano), Peak(Trumpet));
		}

		// bicí na kanálu 10
		{
			const std::vector<float> Drum = PlayNote(Core, 9, 0, 38, 0.5);
			const std::vector<float> Melodic = PlayNote(Core, 0, 0, 38, 0.5);
			const double nDrum = Brightness(Drum), nMelodic = Brightness(Melodic);
			Check(Peak(Drum) > 0.01 && nDrum > 3.0 * nMelodic,
			      "channel 10 note 38 = snare (peak %.3f, brightness %.4f vs %.4f on channel 1)", Peak(Drum), nDrum, nMelodic);
		}

		// pan (CC 10): knob profilu controllermap
		{
			auto Energy = [](const std::vector<float>& Buffer, int nSide)
			{
				double e = 0.0;
				for (size_t f = 0; f < Buffer.size() / 2; ++f)
					e += Buffer[f * 2 + nSide] * Buffer[f * 2 + nSide];
				return e;
			};
			// bez dozvuku a chorusu (XG výchozí reverb 40 by vracel signál do obou kanálů)
			Core.ShortMessage(Msg(0xB0, 91, 0));
			Core.ShortMessage(Msg(0xB0, 93, 0));
			Core.ShortMessage(Msg(0xB0, 10, 0));
			const std::vector<float> Left = PlayNote(Core, 0, 80, 69, 0.5);
			Core.ShortMessage(Msg(0xB0, 10, 64));
			Core.ShortMessage(Msg(0xB0, 91, 40));
			const double nL = Energy(Left, 0), nR = Energy(Left, 1);
			Check(nR < 0.1 * nL, "CC 10 pan = 0: left %.3f, right %.3f", nL, nR);

		}

		// polyfonie (bez dozvuku, aby šlo po note off ověřit ticho)
		{
			Core.ShortMessage(Msg(0xB0, 91, 0));
			Core.ShortMessage(Msg(0xC0, 48));
			std::vector<float> Out;
			for (uint8_t n = 0; n < 16; ++n)
				Core.ShortMessage(Msg(0x90, static_cast<uint8_t>(48 + 2 * n), 90));
			Render(Core, Out, 0.5);
			const unsigned nVoices = Core.GetActiveVoices();
			for (uint8_t n = 0; n < 16; ++n)
				Core.ShortMessage(Msg(0x80, static_cast<uint8_t>(48 + 2 * n), 64));
			Out.clear();
			Render(Core, Out, 4.0);
			const unsigned nAfter = Core.GetActiveVoices();
			std::vector<float> Last(Out.end() - SampleRate / 5 * 2, Out.end());
			Core.ShortMessage(Msg(0xB0, 91, 40));
			Check(nVoices >= 16 && Peak(Last) < 1e-3, "16 notes: %u chip voices, after note off %u voices, tail peak %.6f",
			      nVoices, nAfter, Peak(Last));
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
			Core.ShortMessage(Msg(0xC0, 48));
			for (uint8_t n = 0; n < 16; ++n)
				Core.ShortMessage(Msg(0x90, static_cast<uint8_t>(48 + 2 * n), 90));
			for (int r = 0; r < 3; ++r)
			{
				std::vector<float> Out;
				double nMicros;
				Render(Core, Out, 1.0, &nMicros);
				nBusy = std::min(nBusy, nMicros);
			}
			for (uint8_t n = 0; n < 16; ++n)
				Core.ShortMessage(Msg(0x80, static_cast<uint8_t>(48 + 2 * n), 64));
			std::vector<float> Out;
			Render(Core, Out, 2.0);
			printf("  [MEASURE] load per 1 s of 48 kHz output: %.0f ms idle, %.0f ms with 16 notes\n", nIdle / 1000.0,
			       nBusy / 1000.0);
		}

		Check(!Core.HasCrashed() && Core.GetMIDIOverruns() == 0, "no illegal instruction, %u MIDI bytes pending, %u lost (SCI overrun)",
		      Core.GetPendingMIDIBytes(), Core.GetMIDIOverruns());
		printf("  unmapped accesses %u (last %06x), DMA register writes %u\n", Core.GetUnmappedAccesses(),
		       Core.GetLastUnmappedAddress(), Core.GetDMAWrites());
		if (Set.Model == CXGCore::TModel::MU50)
			printf("  LCD [%s] [%s]\n", Core.GetLCDLine(0), Core.GetLCDLine(1));

		// demo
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
			for (uint8_t nProgram : {4, 16, 24, 33, 40, 48, 56, 65, 73, 80, 88, 104})
			{
				Core.ShortMessage(Msg(0xC0, nProgram));
				Render(Core, Demo, 0.02);
				for (uint8_t n : {60, 64, 67})
					Core.ShortMessage(Msg(0x90, n, 100));
				Render(Core, Demo, 0.8);
				for (uint8_t n : {60, 64, 67})
					Core.ShortMessage(Msg(0x80, n, 64));
				Render(Core, Demo, 0.3);
			}
			for (int nBar = 0; nBar < 2; ++nBar)
				for (int nStep = 0; nStep < 8; ++nStep)
				{
					Core.ShortMessage(Msg(0x99, 42, 90));
					if (nStep % 4 == 0)
						Core.ShortMessage(Msg(0x99, 36, 110));
					if (nStep % 4 == 2)
						Core.ShortMessage(Msg(0x99, 38, 110));
					Render(Core, Demo, 0.15);
				}
			Render(Core, Demo, 1.0);
			printf("  demo peak %.3f\n", Peak(Demo));
			WriteWav(OutDir + "/xg_demo_" + Set.pName + ".wav", Demo);
		}
		return true;
	}
}

int main(int argc, char** argv)
{
	TestNoRom();
	if (argc >= 3)
	{
		for (const TRomSet& Set : RomSets)
			if (argc < 4 || strcmp(argv[3], Set.pName) == 0)
				TestWithRom(Set, argv[1], argv[2]);
	}
	else if (argc < 2 || strcmp(argv[1], "--norom") != 0)
	{
		printf("usage: xg_test <rom dir> <out dir> [db50xg|mu10|mu50] | --norom\n");
		return 1;
	}

	printf(nFailures ? "FAILED: %d\n" : "ALL OK\n", nFailures);
	return nFailures ? 1 : 0;
}
