//
// opl4_wav_test.cpp
//
// ACRSynth: host test of the OPL4 engine core (COPL4Core = 86Box GM player +
// ymfm YMF278B) – no Circle, runs in the mt32pi-build container
// (tests/opl4/build_opl4_test.sh).
//
//   opl4_wav_test <rom dir> <out dir>
//
// - always: Start() fails cleanly without ROM and with a ROM of the wrong size
// - always: synthetic 2 MB ROM (every tone header -> one looping 8-bit sine of
//   64 samples, no copyrighted data): silence at start, notes sound, pitch bend
//   +2 semitones, note off releases, drums on channel 10, all 128 programs and
//   drum keys 27-87 without crash, voice limit 24, CC 7 = 0 and GM master volume
//   0 mute, GM reset, AllSoundOff, CPU time per second of 48 kHz output
// - with yrw801.rom in <rom dir>: A4 tuning (program 81 Square Lead), drums,
//   a short GM demo into <out dir>/opl4_demo.wav, CPU time
//
// The ROM is only read (mounted read-only), nothing is copied.
// Exit code: 0 = all OK, 1 = a check failed, 2 = no ROM (only the synthetic checks ran).
//

#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#include "synth/opl4/opl4core.h"

namespace
{
	constexpr unsigned SampleRate = 48000;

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

	uint32_t Msg(uint8_t nStatus, uint8_t nData1, uint8_t nData2 = 0)
	{
		return nStatus | (nData1 << 8) | (nData2 << 16);
	}

	std::vector<float> Render(COPL4Core& Core, float nSeconds, double* pMicros = nullptr)
	{
		std::vector<float> Out(static_cast<size_t>(nSeconds * SampleRate) * 2);
		const auto Start = std::chrono::steady_clock::now();
		// po blocích 256 vzorků jako v mt32-pi
		for (size_t i = 0; i < Out.size() / 2; i += 256)
			Core.Render(&Out[i * 2], std::min<size_t>(256, Out.size() / 2 - i));
		if (pMicros)
			*pMicros = std::chrono::duration<double, std::micro>(std::chrono::steady_clock::now() - Start).count();
		return Out;
	}

	float Rms(const std::vector<float>& S, size_t nFrom = 0)
	{
		double nSum = 0;
		size_t n = 0;
		for (size_t i = nFrom * 2; i < S.size(); i += 2, ++n)
			nSum += S[i] * S[i];
		return n ? static_cast<float>(std::sqrt(nSum / n)) : 0.0f;
	}

	// Základní kmitočet levého kanálu autokorelací (60-2000 Hz)
	float Pitch(const std::vector<float>& S, size_t nFrom)
	{
		const size_t nLen = 8192;
		if (S.size() / 2 < nFrom + nLen + SampleRate / 60)
			return 0;
		std::vector<float> X(nLen + SampleRate / 60);
		for (size_t i = 0; i < X.size(); ++i)
			X[i] = S[(nFrom + i) * 2];

		const unsigned nMinLag = SampleRate / 2000, nMaxLag = SampleRate / 60;
		std::vector<double> R(nMaxLag + 2, 0.0);
		for (unsigned nLag = nMinLag; nLag <= nMaxLag + 1; ++nLag)
			for (size_t i = 0; i < nLen; ++i)
				R[nLag] += X[i] * X[i + nLag];

		// první výrazné maximum (>= 85 % globálního), parabolická interpolace
		double nMax = 0;
		for (unsigned nLag = nMinLag; nLag <= nMaxLag; ++nLag)
			nMax = std::max(nMax, R[nLag]);
		for (unsigned nLag = nMinLag + 1; nLag <= nMaxLag; ++nLag)
			if (R[nLag] >= 0.85 * nMax && R[nLag] >= R[nLag - 1] && R[nLag] >= R[nLag + 1])
			{
				const double a = R[nLag - 1], b = R[nLag], c = R[nLag + 1];
				const double nDen = a - 2 * b + c;
				const double nShift = nDen != 0 ? 0.5 * (a - c) / nDen : 0;
				return static_cast<float>(SampleRate / (nLag + nShift));
			}
		return 0;
	}

	void WriteWav(const std::string& Path, const std::vector<float>& S)
	{
		FILE* pFile = fopen(Path.c_str(), "wb");
		if (!pFile)
			return;
		const uint32_t nData = static_cast<uint32_t>(S.size() * 2);
		auto U32 = [&](uint32_t v) { fwrite(&v, 4, 1, pFile); };
		auto U16 = [&](uint16_t v) { fwrite(&v, 2, 1, pFile); };
		fwrite("RIFF", 1, 4, pFile); U32(36 + nData); fwrite("WAVEfmt ", 1, 8, pFile);
		U32(16); U16(1); U16(2); U32(SampleRate); U32(SampleRate * 4); U16(4); U16(16);
		fwrite("data", 1, 4, pFile); U32(nData);
		for (float v : S)
		{
			const float c = std::max(-1.0f, std::min(1.0f, v));
			const int16_t s = static_cast<int16_t>(c * 32767.0f);
			fwrite(&s, 2, 1, pFile);
		}
		fclose(pFile);
	}

	// Syntetická ROM: 384 hlaviček tónů -> jedna smyčka sinu 64 vzorků (8 bitů) na 0x100000
	std::vector<uint8_t> SyntheticRom()
	{
		std::vector<uint8_t> Rom(COPL4Core::RomSize, 0);
		constexpr uint32_t WaveAddr = 0x100000, Length = 64;
		for (uint32_t i = 0; i < Length; ++i)
			Rom[WaveAddr + i] = static_cast<uint8_t>(static_cast<int8_t>(std::lround(100 * std::sin(2 * M_PI * i / Length))));
		for (uint32_t t = 0; t < 384; ++t)
		{
			uint8_t* h = &Rom[t * 12];
			h[0] = static_cast<uint8_t>((WaveAddr >> 16) & 0x3F); // formát 0 = 8 bitů
			h[1] = (WaveAddr >> 8) & 0xFF;
			h[2] = WaveAddr & 0xFF;
			h[3] = 0; h[4] = 0;                                  // smyčka od 0
			const uint32_t nEnd = 0x10000 - Length;               // konec záporně
			h[5] = (nEnd >> 8) & 0xFF; h[6] = nEnd & 0xFF;
			h[7] = 0; h[8] = 0xF0; h[9] = 0x00; h[10] = 0x0F; h[11] = 0;
		}
		return Rom;
	}

	void TestStartFailures()
	{
		printf("Start failures\n");
		COPL4Core Core(SampleRate);
		Check(!Core.Start(nullptr, 0), "no ROM -> Start() false");
		std::vector<uint8_t> Small(1024 * 1024, 0);
		Check(!Core.Start(Small.data(), Small.size()), "1 MB ROM -> Start() false");
	}

	void TestSynthetic()
	{
		printf("Synthetic ROM (sine)\n");
		const std::vector<uint8_t> Rom = SyntheticRom();
		COPL4Core Core(SampleRate);
		Check(Core.Start(Rom.data(), Rom.size()), "Start() with 2 MB ROM");

		Check(Rms(Render(Core, 0.2f)) < 1e-6f, "silence before any note");

		Core.ShortMessage(Msg(0x90, 69, 100));
		std::vector<float> S = Render(Core, 0.5f);
		const float nRmsOn = Rms(S, SampleRate / 10);
		const float nPitch1 = Pitch(S, SampleRate / 10);
		Check(nRmsOn > 0.01f, "note on channel 1 sounds");
		Check(Core.GetActiveVoices() >= 1, "active voice counted");

		Core.ShortMessage(Msg(0xE0, 0x7F, 0x7F)); // bend +2 půltóny (rozsah 2)
		S = Render(Core, 0.5f);
		const float nPitch2 = Pitch(S, SampleRate / 10);
		const float nRatio = nPitch1 > 0 ? nPitch2 / nPitch1 : 0;
		printf("    pitch %.1f Hz -> %.1f Hz after bend (ratio %.4f, expected 1.1225)\n", nPitch1, nPitch2, nRatio);
		Check(std::fabs(nRatio - 1.1225f) < 0.01f, "pitch bend +2 semitones");
		Core.ShortMessage(Msg(0xE0, 0x00, 0x40));

		Core.ShortMessage(Msg(0x80, 69, 0));
		S = Render(Core, 2.0f);
		printf("    RMS on %.4f, last 0.2 s after note off %.6f\n", nRmsOn, Rms(S, SampleRate * 18 / 10));
		Check(Rms(S, SampleRate * 18 / 10) < nRmsOn * 0.01f, "note off releases");
		Check(Core.GetActiveVoices() == 0, "no active voice after note off");

		Core.ShortMessage(Msg(0x99, 38, 110));
		S = Render(Core, 0.3f);
		// bicí mají v přehrávači útlum +18 (0,375 dB): práh jako u kláves 27-87
		printf("    drum key 38 RMS %.4f\n", Rms(S));
		Check(Rms(S) > 0.001f, "drum key 38 on channel 10 sounds");
		Core.ShortMessage(Msg(0x89, 38, 0));
		Render(Core, 1.0f);

		// Všechny programy a klávesy bicích
		bool bAllSound = true;
		for (unsigned p = 0; p < 128; ++p)
		{
			Core.ShortMessage(Msg(0xC0, static_cast<uint8_t>(p)));
			Core.ShortMessage(Msg(0x90, 60, 100));
			if (Rms(Render(Core, 0.05f)) < 0.001f)
			{
				printf("    program %u silent\n", p + 1);
				bAllSound = false;
			}
			Core.ShortMessage(Msg(0x80, 60, 0));
		}
		Check(bAllSound, "all 128 programs sound (key 60)");
		unsigned nDrums = 0;
		for (unsigned k = 27; k <= 87; ++k)
		{
			Core.ShortMessage(Msg(0x99, static_cast<uint8_t>(k), 100));
			nDrums += Rms(Render(Core, 0.02f)) > 0.001f;
			Core.ShortMessage(Msg(0x89, static_cast<uint8_t>(k), 0));
		}
		printf("    %u of 61 drum keys 27-87 sound\n", nDrums);
		Check(nDrums >= 40, "drum kit mapped (>= 40 keys)");
		Core.AllSoundOff();
		Render(Core, 0.5f);

		// Limit hlasů
		Core.ShortMessage(Msg(0xC0, 0));
		for (unsigned k = 0; k < 40; ++k)
			Core.ShortMessage(Msg(0x90, static_cast<uint8_t>(40 + k), 100));
		Render(Core, 0.1f);
		Check(Core.GetActiveVoices() <= COPL4Core::Voices, "at most 24 voices");

		Core.AllSoundOff();
		S = Render(Core, 0.2f);
		Check(Rms(S, SampleRate / 10) < 1e-4f && Core.GetActiveVoices() == 0, "AllSoundOff silences at once");

		// CC 7 = 0 a GM master volume 0 ztlumí
		Core.ShortMessage(Msg(0x90, 69, 100));
		Render(Core, 0.1f);
		Core.ShortMessage(Msg(0xB0, 7, 0));
		Check(Rms(Render(Core, 0.1f), SampleRate / 20) < 1e-4f, "CC 7 = 0 mutes");
		Core.ShortMessage(Msg(0xB0, 7, 100));
		Check(Rms(Render(Core, 0.1f), SampleRate / 20) > 0.005f, "CC 7 = 100 sounds again");
		const uint8_t MasterOff[] = {0xF0, 0x7F, 0x7F, 0x04, 0x01, 0x00, 0x00, 0xF7};
		Core.SysEx(MasterOff, sizeof(MasterOff));
		Check(Rms(Render(Core, 0.1f), SampleRate / 20) < 1e-4f, "GM master volume 0 mutes");

		const uint8_t GMReset[] = {0xF0, 0x7E, 0x7F, 0x09, 0x01, 0xF7};
		Core.ShortMessage(Msg(0xC0, 40));
		Core.SysEx(GMReset, sizeof(GMReset));
		Check(Core.GetProgram(0) == 0 && Core.GetActiveVoices() == 0, "GM reset: program 1, no voices");
		Core.ShortMessage(Msg(0x90, 69, 100));
		Check(Rms(Render(Core, 0.1f), SampleRate / 20) > 0.005f, "GM reset restores master volume");
		Core.AllSoundOff();

		// Zátěž: 16 not (8 dvouvrstvých by vyčerpalo 24 hlasů)
		for (unsigned k = 0; k < 16; ++k)
			Core.ShortMessage(Msg(0x90, static_cast<uint8_t>(48 + k), 100));
		double nMicros = 0;
		Render(Core, 2.0f, &nMicros);
		printf("    render %.1f ms per 1 s of 48 kHz output (16 notes)\n", nMicros / 2000.0);
	}

	bool TestRom(const std::string& RomDir, const std::string& OutDir)
	{
		std::vector<uint8_t> Rom;
		if (!ReadFile(RomDir + "/yrw801.rom", Rom) && !ReadFile(RomDir + "/YRW801.ROM", Rom))
		{
			printf("YRW801 ROM: not found in %s (skipped)\n", RomDir.c_str());
			return false;
		}
		printf("YRW801 ROM (%zu bytes)\n", Rom.size());
		COPL4Core Core(SampleRate);
		Check(Core.Start(Rom.data(), Rom.size()), "Start() with yrw801.rom");
		if (Rom.size() != COPL4Core::RomSize)
			return true;

		Core.ShortMessage(Msg(0xC0, 80)); // 81 Square Lead
		Core.ShortMessage(Msg(0x90, 69, 100));
		std::vector<float> S = Render(Core, 0.6f);
		const float nPitch = Pitch(S, SampleRate / 5);
		printf("    Square Lead A4: %.1f Hz\n", nPitch);
		Check(std::fabs(nPitch - 440.0f) < 440.0f * 0.02f, "A4 = 440 Hz (+-2 %)");
		Core.AllSoundOff();

		Core.ShortMessage(Msg(0x99, 36, 110));
		Check(Rms(Render(Core, 0.3f)) > 0.005f, "bass drum (key 36, channel 10)");
		Core.AllSoundOff();
		Render(Core, 0.2f);

		// Krátké GM demo: piano akordy, smyčce, basa, bicí
		std::vector<float> Demo;
		auto Append = [&](float nSec) { std::vector<float> P = Render(Core, nSec); Demo.insert(Demo.end(), P.begin(), P.end()); };
		Core.ShortMessage(Msg(0xC0, 0));
		Core.ShortMessage(Msg(0xC1, 48));
		Core.ShortMessage(Msg(0xC2, 33));
		const uint8_t Chords[4][3] = {{60, 64, 67}, {57, 60, 64}, {53, 57, 60}, {55, 59, 62}};
		double nMicros = 0, nTotal = 0;
		for (int c = 0; c < 4; ++c)
		{
			for (uint8_t n : Chords[c])
			{
				Core.ShortMessage(Msg(0x90, n, 90));
				Core.ShortMessage(Msg(0x91, n, 70));
			}
			Core.ShortMessage(Msg(0x92, static_cast<uint8_t>(Chords[c][0] - 24), 100));
			for (int b = 0; b < 4; ++b)
			{
				Core.ShortMessage(Msg(0x99, b % 2 ? 38 : 36, 100));
				Core.ShortMessage(Msg(0x99, 42, 80));
				std::vector<float> P = Render(Core, 0.4f, &nMicros);
				nTotal += nMicros;
				Demo.insert(Demo.end(), P.begin(), P.end());
				Core.ShortMessage(Msg(0x89, b % 2 ? 38 : 36, 0));
				Core.ShortMessage(Msg(0x89, 42, 0));
			}
			for (uint8_t n : Chords[c])
			{
				Core.ShortMessage(Msg(0x80, n, 0));
				Core.ShortMessage(Msg(0x81, n, 0));
			}
			Core.ShortMessage(Msg(0x82, static_cast<uint8_t>(Chords[c][0] - 24), 0));
		}
		Append(1.5f);
		float nPeak = 0;
		for (float v : Demo)
			nPeak = std::max(nPeak, std::fabs(v));
		printf("    demo peak %.3f, render %.1f ms per 1 s of 48 kHz output\n", nPeak, nTotal / 6400.0);
		Check(nPeak > 0.05f && nPeak < 1.0f, "demo audible, below full scale");
		WriteWav(OutDir + "/opl4_demo.wav", Demo);
		printf("    wrote %s/opl4_demo.wav\n", OutDir.c_str());
		return true;
	}
}

int main(int argc, char** argv)
{
	const std::string RomDir = argc > 1 ? argv[1] : ".";
	const std::string OutDir = argc > 2 ? argv[2] : ".";

	TestStartFailures();
	TestSynthetic();
	const bool bRom = TestRom(RomDir, OutDir);

	printf("%s: %d failure(s)\n", nFailures ? "FAILED" : "PASSED", nFailures);
	if (nFailures)
		return 1;
	return bRom ? 0 : 2;
}
