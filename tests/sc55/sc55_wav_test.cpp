//
// sc55_wav_test.cpp
//
// ACRSynth: host test of the SC-55 engine core (CNukedSC55Core, Nuked-SC55) – no
// Circle, runs in the mt32pi-build container (tests/sc55/build_sc55_test.sh).
//
//   sc55_wav_test <rom dir> <out dir>
//
// - without ROMs: Start() must fail cleanly (also with a second instance running)
// - every model whose ROMs are complete in <rom dir>: boot, LCD text, GS reset,
//   A4 tuning (program 81 Square Wave, JV-880 patch I01), program names on the LCD,
//   a short demo (chord, bass, drums) into <out dir>/sc55_<model>.wav, CPU time per
//   second of 48 kHz output
// - after all models the first one again: same tuning (the emulator state is reset)
//
// The ROMs are only read (mounted read-only), nothing is copied.
//

#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

#include "synth/sc55/sc55core.h"

namespace
{
	constexpr unsigned SampleRate = 48000;
	using TModel = CNukedSC55Core::TModel;

	int nFailures = 0;

	void Check(bool bCondition, const char* pText)
	{
		printf("  [%s] %s\n", bCondition ? "OK" : "FAIL", pText);
		if (!bCondition)
			++nFailures;
	}

	bool ReadFile(const std::string& Path, std::vector<uint8_t>& Data)
	{
		FILE* pFile = fopen(Path.c_str(), "rb");
		if (!pFile)
			return false;
		fseek(pFile, 0, SEEK_END);
		const long nSize = ftell(pFile);
		fseek(pFile, 0, SEEK_SET);
		Data.resize(static_cast<size_t>(nSize));
		const bool bOk = fread(Data.data(), 1, Data.size(), pFile) == Data.size();
		fclose(pFile);
		return bOk;
	}

	struct TRomSet
	{
		std::vector<uint8_t> Files[CNukedSC55Core::RomFileCount];
		const uint8_t* pData[CNukedSC55Core::RomFileCount] = {};
		size_t nSize[CNukedSC55Core::RomFileCount] = {};
	};

	bool LoadRomSet(const std::string& Dir, TModel Model, TRomSet& Set)
	{
		for (size_t i = 0; i < CNukedSC55Core::RomFileCount; ++i)
		{
			bool bRequired = false;
			const char* pName = CNukedSC55Core::GetRomFileName(Model, i, &bRequired);
			if (!*pName)
				continue;
			if (ReadFile(Dir + "/" + pName, Set.Files[i]))
			{
				Set.pData[i] = Set.Files[i].data();
				Set.nSize[i] = Set.Files[i].size();
			}
			else if (bRequired)
				return false;
		}
		return true;
	}

	void WriteWav(const std::string& Path, const std::vector<float>& Samples)
	{
		FILE* pFile = fopen(Path.c_str(), "wb");
		if (!pFile)
			return;
		const uint32_t nDataSize = static_cast<uint32_t>(Samples.size() * 2);
		auto Put32 = [pFile](uint32_t n) { fwrite(&n, 4, 1, pFile); };
		auto Put16 = [pFile](uint16_t n) { fwrite(&n, 2, 1, pFile); };
		fwrite("RIFF", 1, 4, pFile);
		Put32(36 + nDataSize);
		fwrite("WAVEfmt ", 1, 8, pFile);
		Put32(16);
		Put16(1);
		Put16(2);
		Put32(SampleRate);
		Put32(SampleRate * 4);
		Put16(4);
		Put16(16);
		fwrite("data", 1, 4, pFile);
		Put32(nDataSize);
		for (float nSample : Samples)
		{
			const float n = std::fmax(-1.0f, std::fmin(1.0f, nSample));
			Put16(static_cast<uint16_t>(static_cast<int16_t>(n * 32767.0f)));
		}
		fclose(pFile);
	}

	// Renders nSeconds into Out (appends) and adds the CPU time
	void Render(CNukedSC55Core& Core, float nSeconds, std::vector<float>& Out, double& nCPUSeconds)
	{
		const size_t nFrames = static_cast<size_t>(nSeconds * SampleRate);
		const size_t nStart = Out.size();
		Out.resize(nStart + nFrames * 2);
		const auto Begin = std::chrono::steady_clock::now();
		for (size_t nDone = 0; nDone < nFrames;)
		{
			const size_t nCount = std::min<size_t>(256, nFrames - nDone);
			Core.Render(Out.data() + nStart + nDone * 2, nCount);
			nDone += nCount;
		}
		nCPUSeconds += std::chrono::duration<double>(std::chrono::steady_clock::now() - Begin).count();
	}

	// Frequency of the strongest spectral peak between 415 and 466 Hz (A4 +-1
	// semitone) in the left channel: Goertzel with a Hann window in 0.5 cent steps,
	// parabolic interpolation. Robust against octave errors of period detectors
	// (layered / detuned patches such as JV Strings).
	double MeasurePitch(const float* pStereo, size_t nFrames)
	{
		const double Pi = 3.14159265358979;
		std::vector<double> x(nFrames);
		for (size_t i = 0; i < nFrames; ++i)
			x[i] = pStereo[i * 2] * (0.5 - 0.5 * std::cos(2.0 * Pi * i / (nFrames - 1)));

		const int nSteps = 400; // -100 ... +100 cent
		std::vector<double> Power(nSteps + 1);
		int nBest = 0;
		for (int k = 0; k <= nSteps; ++k)
		{
			const double nFreq = 440.0 * std::pow(2.0, (k * 0.5 - 100.0) / 1200.0);
			const double nCoeff = 2.0 * std::cos(2.0 * Pi * nFreq / SampleRate);
			double s1 = 0.0, s2 = 0.0;
			for (size_t i = 0; i < nFrames; ++i)
			{
				const double s0 = x[i] + nCoeff * s1 - s2;
				s2 = s1;
				s1 = s0;
			}
			Power[k] = s1 * s1 + s2 * s2 - nCoeff * s1 * s2;
			if (Power[k] > Power[nBest])
				nBest = k;
		}

		double nOffset = 0.0;
		if (nBest > 0 && nBest < nSteps)
		{
			const double a = Power[nBest - 1], b = Power[nBest], c = Power[nBest + 1];
			const double nDenominator = a - 2.0 * b + c;
			nOffset = nDenominator != 0.0 ? 0.5 * (a - c) / nDenominator : 0.0;
		}
		return 440.0 * std::pow(2.0, ((nBest + nOffset) * 0.5 - 100.0) / 1200.0);
	}

	float Peak(const float* pStereo, size_t nFrames)
	{
		float nPeak = 0.0f;
		for (size_t i = 0; i < nFrames * 2; ++i)
			nPeak = std::fmax(nPeak, std::fabs(pStereo[i]));
		return nPeak;
	}

	uint32_t Msg(uint8_t nStatus, uint8_t nData1, uint8_t nData2 = 0)
	{
		return nStatus | (nData1 << 8) | (nData2 << 16);
	}

	// One model: returns the measured A4 deviation in cents (NAN on failure)
	double TestModel(CNukedSC55Core& Core, const std::string& RomDir, const std::string& OutDir, TModel Model)
	{
		const char* pName = CNukedSC55Core::GetModelName(Model);
		printf("== %s\n", pName);

		TRomSet Set;
		if (!LoadRomSet(RomDir, Model, Set))
		{
			printf("  ROMs incomplete, skipped\n");
			return NAN;
		}

		const auto Begin = std::chrono::steady_clock::now();
		const bool bStarted = Core.Start(Model, Set.pData, Set.nSize, nullptr);
		const double nBootSeconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - Begin).count();
		Check(bStarted, "Start()");
		if (!bStarted)
			return NAN;
		printf("  native rate %u Hz, boot %.2f s emulated in %.2f s CPU%s\n", Core.GetNativeSampleRate(),
		       Core.GetEmulatedSeconds(), nBootSeconds, Core.WasFactoryPresetRun() ? " (incl. factory preset)" : "");
		printf("  LCD after boot: '%s' / '%s'\n", Core.GetLCDLine(0), Core.GetLCDLine(1));

		const bool bJV880 = Model == TModel::JV880;
		std::vector<float> Out;
		double nCPU = 0.0;

		// SC55_TRACE=1: display changes during the next 3 s (rest of the start-up)
		std::string Last = Core.GetLCDLine(0);
		for (int i = 0; getenv("SC55_TRACE") && i < 30; ++i)
		{
			Render(Core, 0.1f, Out, nCPU);
			if (Last != Core.GetLCDLine(0))
			{
				Last = Core.GetLCDLine(0);
				printf("  LCD at %.1f s: '%s' / '%s'\n", Core.GetEmulatedSeconds(), Core.GetLCDLine(0), Core.GetLCDLine(1));
			}
		}
		Out.clear();
		nCPU = 0.0;

		if (!bJV880)
		{
			Core.GSReset();
			// The output offset may change with the reset (DC blocker settles in ~0.2 s)
			Render(Core, 0.5f, Out, nCPU);
			const float nPeak = Peak(Out.data() + Out.size() - SampleRate / 5 * 2, SampleRate / 5);
			printf("  peak after GS reset %.5f\n", nPeak);
			Check(nPeak < 1e-3f, "silence after GS reset");
		}
		else
			Check(!Core.IsPerformMode(), "JV-880 in patch mode");

		// Tuning: Square Wave (program 81) or JV-880 patch I01, A4 for 1 s
		Core.ShortMessage(Msg(0xC0, bJV880 ? 0 : 80));
		Render(Core, 0.2f, Out, nCPU);
		Core.ShortMessage(Msg(0x90, 69, 100));
		const size_t nToneStart = Out.size() / 2;
		Render(Core, 1.0f, Out, nCPU);
		Core.ShortMessage(Msg(0x80, 69, 0));
		const size_t nSkip = SampleRate / 4;
		const double nFreq = MeasurePitch(Out.data() + (nToneStart + nSkip) * 2, SampleRate / 2);
		const double nCents = 1200.0 * std::log2(nFreq / 440.0);
		const float nTonePeak = Peak(Out.data() + nToneStart * 2, SampleRate);
		printf("  A4: %.2f Hz (%+.1f cent), peak %.3f\n", nFreq, nCents, nTonePeak);
		Check(nTonePeak > 0.01f, "A4 audible");
		Render(Core, 0.5f, Out, nCPU);

		// The SC-55mk2 shows its power-up animation until ~4.5 s of emulated time
		printf("  LCD after program change: '%s' / '%s'\n", Core.GetLCDLine(0), Core.GetLCDLine(1));
		if (Core.HasLCD() && !bJV880)
			Check(strstr(Core.GetLCDLine(0), "Square Wave") != nullptr, "LCD shows the program name");

		// Demo: piano chord, bass line, drums (channel 10), CPU time over it
		const size_t nDemoStart = Out.size() / 2;
		const double nDemoCPUStart = nCPU;
		Core.ShortMessage(Msg(0xC0, 0));
		Core.ShortMessage(Msg(0xC1, 33));
		Core.ShortMessage(Msg(0xB0, 91, 64));
		const uint8_t Chord[] = {60, 64, 67, 72};
		for (int nBar = 0; nBar < 2; ++nBar)
		{
			for (uint8_t nNote : Chord)
				Core.ShortMessage(Msg(0x90, nNote, 90));
			for (int nBeat = 0; nBeat < 4; ++nBeat)
			{
				Core.ShortMessage(Msg(0x91, nBeat % 2 ? 43 : 36, 100));
				Core.ShortMessage(Msg(0x99, nBeat % 2 ? 38 : 36, 110));
				Core.ShortMessage(Msg(0x99, 42, 80));
				Render(Core, 0.25f, Out, nCPU);
				Core.ShortMessage(Msg(0x81, nBeat % 2 ? 43 : 36, 0));
				Core.ShortMessage(Msg(0x89, nBeat % 2 ? 38 : 36, 0));
				Core.ShortMessage(Msg(0x89, 42, 0));
				Render(Core, 0.25f, Out, nCPU);
			}
			for (uint8_t nNote : Chord)
				Core.ShortMessage(Msg(0x80, nNote, 0));
		}
		Render(Core, 1.0f, Out, nCPU);
		const double nDemoSeconds = static_cast<double>(Out.size() / 2 - nDemoStart) / SampleRate;
		const float nDemoPeak = Peak(Out.data() + nDemoStart * 2, Out.size() / 2 - nDemoStart);
		printf("  demo peak %.3f, CPU %.0f ms per 1 s of output (whole test %.0f ms/s)\n", nDemoPeak,
		       (nCPU - nDemoCPUStart) * 1000.0 / nDemoSeconds, nCPU * 1000.0 / (Out.size() / 2.0 / SampleRate));
		Check(nDemoPeak > 0.01f && nDemoPeak <= 1.0f, "demo audible, not clipped");

		// All notes off: silence again
		Core.AllNotesOff();
		Render(Core, 1.5f, Out, nCPU);
		const size_t nTail = SampleRate / 4;
		const float nTailPeak = Peak(Out.data() + Out.size() - nTail * 2, nTail);
		printf("  peak 1.25 s after AllNotesOff %.5f\n", nTailPeak);
		Check(nTailPeak < 2e-3f, "silent after AllNotesOff");

		std::string FileName = pName;
		for (char& ch : FileName)
			if (ch == '/' || ch == ' ')
				ch = '_';
		WriteWav(OutDir + "/sc55_" + FileName + ".wav", Out);
		return nCents;
	}
}

int main(int argc, char** argv)
{
	if (argc < 3)
	{
		fprintf(stderr, "usage: %s <rom dir> <out dir>\n", argv[0]);
		return 2;
	}
	const std::string RomDir = argv[1], OutDir = argv[2];

	printf("== no ROMs\n");
	{
		CNukedSC55Core Core(SampleRate);
		const uint8_t* pNone[CNukedSC55Core::RomFileCount] = {};
		const size_t nNone[CNukedSC55Core::RomFileCount] = {};
		Check(!Core.Start(TModel::SC55mk2, pNone, nNone, nullptr), "Start() without ROMs fails");
		Check(!Core.IsRunning() && Core.GetLCDLine(0)[0] == '\0', "not running, empty LCD");
		float Buffer[64];
		Core.Render(Buffer, 32);
		Check(Peak(Buffer, 32) == 0.0f, "Render() outputs silence");

		const uint8_t Short[16] = {};
		const uint8_t* pShort[CNukedSC55Core::RomFileCount] = {Short, Short, Short, Short, Short, nullptr};
		const size_t nShort[CNukedSC55Core::RomFileCount] = {16, 16, 16, 16, 16, 0};
		Check(!Core.Start(TModel::SC55mk2, pShort, nShort, nullptr), "Start() with wrongly sized ROMs fails");
	}

	CNukedSC55Core Core(SampleRate);
	double FirstCents = NAN;
	TModel FirstModel = TModel::Count;
	int nModels = 0;
	// SC55_ONLY=<model name> (e.g. JV-880) tests one model
	const char* pOnly = getenv("SC55_ONLY");
	for (int i = 0; i < static_cast<int>(TModel::Count); ++i)
	{
		const TModel Model = static_cast<TModel>(i);
		if (pOnly && strcmp(pOnly, CNukedSC55Core::GetModelName(Model)) != 0)
			continue;
		const double nCents = TestModel(Core, RomDir, OutDir, Model);
		if (std::isnan(nCents))
			continue;
		++nModels;
		Check(std::fabs(nCents) < 10.0, "A4 within 10 cent");
		if (FirstModel == TModel::Count)
		{
			FirstModel = Model;
			FirstCents = nCents;

			// Second instance while this one runs: the global emulator allows only one
			CNukedSC55Core Second(SampleRate);
			TRomSet Set;
			LoadRomSet(RomDir, Model, Set);
			Check(!Second.Start(Model, Set.pData, Set.nSize, nullptr), "second running instance refused");
		}
	}

	if (FirstModel != TModel::Count)
	{
		printf("== restart of %s\n", CNukedSC55Core::GetModelName(FirstModel));
		const double nCents = TestModel(Core, RomDir, OutDir, FirstModel);
		Check(std::fabs(nCents - FirstCents) < 1.0, "same tuning after the other models");
	}
	Core.Stop();

	printf("\n%d model(s) tested, %d failure(s)\n", nModels, nFailures);
	return nFailures == 0 && nModels > 0 ? 0 : 1;
}
