//
// jv880_wav_test.cpp
//
// ACRSynth host test for the JV-880 engine core (src/synth/jv880/jv880core.cpp +
// unchanged Mini-JV880 emulator) with the user's Roland ROMs. Writes
// jv880_test.wav (48 kHz, resampled from 32 kHz).
//
// Checks:
//   1. ROMs load, the firmware boots (text on the emulated LCD)
//   2. patches 1-8 of the internal bank are audible (program change 0-7, channel 1)
//   3. silence after release
//   4. tuning: A4 has its strongest line at 440 Hz (+-1 %) after resampling
//   5. emulation speed: CPU seconds per second of audio (host, reference; the
//      Pi 3 is several times slower)
//
// Usage: jv880_wav_test <rom dir> <out.wav>
// Build: tests/jv880/build_jv880_test.sh
//

#include <chrono>
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

#include "synth/jv880/jv880core.h"

static constexpr unsigned SampleRate = 48000;
static std::vector<int16_t> Wav;
static int Failures = 0;
static double CPUSeconds = 0, AudioSeconds = 0;

struct TStats
{
	float Peak = 0;
	std::vector<float> Mono;
};

static TStats Render(CJV880Core& Synth, float nSeconds)
{
	TStats S;
	const size_t nFrames = static_cast<size_t>(nSeconds * SampleRate);
	std::vector<float> Buffer(nFrames * 2);
	const auto t0 = std::chrono::steady_clock::now();
	Synth.Render(Buffer.data(), nFrames);
	CPUSeconds += std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
	AudioSeconds += nSeconds;
	for (size_t i = 0; i < nFrames; ++i)
	{
		const float l = Buffer[i * 2], r = Buffer[i * 2 + 1];
		S.Peak = std::fmax(S.Peak, std::fmax(std::fabs(l), std::fabs(r)));
		S.Mono.push_back(0.5f * (l + r));
		for (float s : {l, r})
		{
			const float c = s > 1 ? 1 : (s < -1 ? -1 : s);
			Wav.push_back(static_cast<int16_t>(c * 32767));
		}
	}
	return S;
}

static uint32_t Msg(uint8_t s, uint8_t d1, uint8_t d2 = 0) { return s | (d1 << 8) | (d2 << 16); }

static void Check(bool bOk, const char* pWhat)
{
	printf("   %s: %s\n", pWhat, bOk ? "ok" : "FAIL");
	if (!bOk)
		++Failures;
}

static bool Load(const std::string& Path, std::vector<uint8_t>& Data, size_t nSize)
{
	FILE* f = fopen(Path.c_str(), "rb");
	if (!f)
		return false;
	Data.resize(nSize);
	const size_t nRead = fread(Data.data(), 1, nSize, f);
	fclose(f);
	return nRead == nSize;
}

// Strongest spectral line in 300-600 Hz (Goertzel, 0.5 Hz steps, Hann window)
static double Fundamental(const std::vector<float>& x)
{
	const size_t n = x.size();
	double nBest = -1.0, nBestFrequency = 0.0;
	for (double f = 300.0; f <= 600.0; f += 0.5)
	{
		const double w = 2.0 * M_PI * f / SampleRate, c = 2.0 * std::cos(w);
		double s1 = 0.0, s2 = 0.0;
		for (size_t i = 0; i < n; ++i)
		{
			const double s0 = x[i] * (0.5 - 0.5 * std::cos(2.0 * M_PI * i / (n - 1))) + c * s1 - s2;
			s2 = s1;
			s1 = s0;
		}
		const double nPower = s1 * s1 + s2 * s2 - c * s1 * s2;
		if (nPower > nBest)
		{
			nBest = nPower;
			nBestFrequency = f;
		}
	}
	return nBestFrequency;
}

static bool WriteWav(const char* pPath)
{
	FILE* f = fopen(pPath, "wb");
	if (!f)
		return false;
	const uint32_t nData = static_cast<uint32_t>(Wav.size() * 2), nRiff = 36 + nData, nFmt = 16, nRate = SampleRate, nByteRate = SampleRate * 4;
	const uint16_t nPcm = 1, nCh = 2, nAlign = 4, nBits = 16;
	fwrite("RIFF", 1, 4, f); fwrite(&nRiff, 4, 1, f); fwrite("WAVEfmt ", 1, 8, f);
	fwrite(&nFmt, 4, 1, f); fwrite(&nPcm, 2, 1, f); fwrite(&nCh, 2, 1, f); fwrite(&nRate, 4, 1, f);
	fwrite(&nByteRate, 4, 1, f); fwrite(&nAlign, 2, 1, f); fwrite(&nBits, 2, 1, f);
	fwrite("data", 1, 4, f); fwrite(&nData, 4, 1, f);
	fwrite(Wav.data(), 2, Wav.size(), f);
	fclose(f);
	return true;
}

int main(int argc, char** argv)
{
	if (argc < 3)
	{
		printf("Usage: jv880_wav_test <rom dir> <out.wav>\n");
		return 2;
	}
	const std::string Dir = argv[1];

	printf("1. ROMs and boot\n");
	std::vector<uint8_t> Rom1, Rom2, Wave1, Wave2;
	Check(Load(Dir + "/jv880_rom1.bin", Rom1, CJV880Core::Rom1Size) && Load(Dir + "/jv880_rom2.bin", Rom2, CJV880Core::Rom2Size) &&
	          Load(Dir + "/jv880_waverom1.bin", Wave1, CJV880Core::WaveRomSize) &&
	          Load(Dir + "/jv880_waverom2.bin", Wave2, CJV880Core::WaveRomSize),
	      "ROM files");
	if (Failures)
		return 1;

	CJV880Core Synth(SampleRate);
	const auto t0 = std::chrono::steady_clock::now();
	Check(Synth.Initialize(Rom1.data(), Rom2.data(), Wave1.data(), Wave2.data(), nullptr),
	      "emulator start without NVRAM + Utility/Factory preset");
	printf("   init took %.1f s (host)\n", std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count());
	printf("   LCD |%s|%s|\n", Synth.GetLCDLine(0), Synth.GetLCDLine(1));
	Check(std::string(Synth.GetLCDLine(0)).find("Perf") != std::string::npos, "performance mode after the factory preset");

	FILE* f = fopen((std::string(argv[2]) + ".nvram.bin").c_str(), "wb");
	if (f)
	{
		fwrite(Synth.GetNVRam(), 1, CJV880Core::NVRamSize, f);
		fclose(f);
	}

	printf("2./3. patches 1-8 (program change 0-7, channel 1)\n");
	for (uint8_t nPatch = 0; nPatch < 8; ++nPatch)
	{
		Synth.ShortMessage(Msg(0xC0, nPatch));
		Render(Synth, 0.3f);
		for (uint8_t n : {48, 60, 64, 67})
			Synth.ShortMessage(Msg(0x90, n, 100));
		TStats On = Render(Synth, 1.2f);
		const std::string Name = Synth.GetLCDLine(0);
		for (uint8_t n : {48, 60, 64, 67})
			Synth.ShortMessage(Msg(0x80, n, 0));
		Render(Synth, 3.0f);
		TStats Tail = Render(Synth, 0.3f);
		printf("   patch %d |%s| peak %.3f, tail %.5f\n", nPatch + 1, Name.c_str(), On.Peak, Tail.Peak);
		Check(On.Peak > 0.02f && On.Peak < 1.0f, "  audible, no clipping");
		Check(Tail.Peak < 0.005f, "  silent after release");
	}

	printf("4. tuning (patch 1, A4)\n");
	Synth.ShortMessage(Msg(0xC0, 0));
	Render(Synth, 0.3f);
	Synth.ShortMessage(Msg(0x90, 69, 100));
	Render(Synth, 0.2f);
	TStats A4 = Render(Synth, 0.5f);
	Synth.ShortMessage(Msg(0x80, 69, 0));
	Render(Synth, 2.0f);
	const double nF0 = Fundamental(A4.Mono);
	printf("   A4 strongest line %.1f Hz (peak %.3f)\n", nF0, A4.Peak);
	Check(std::fabs(nF0 - 440.0) < 4.4, "440 Hz +-1 %");

	printf("5. speed: %.3f s CPU per s of audio (host)\n", CPUSeconds / AudioSeconds);

	if (!WriteWav(argv[2]))
		return 2;
	printf("Wrote %s (%.1f s)\n%s (%d failures)\n", argv[2], Wav.size() / 2.0 / SampleRate, Failures ? "CHYBA" : "OK", Failures);
	return Failures ? 1 : 0;
}
