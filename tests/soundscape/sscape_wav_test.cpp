//
// sscape_wav_test.cpp
//
// ACRSynth: host test of the SoundScape engine core (CSoundScapeCore, 86Box board
// emulation) – no Circle, runs in the mt32pi-build container
// (tests/soundscape/build_soundscape_test.sh).
//
//   sscape_wav_test <rom dir> <out dir>
//
// - always: Start() fails cleanly without ROM / code, and with a ROM of the wrong size
// - with ensoniq.2m + sndscape.co? (sndscape.cod) in <rom dir>: firmware upload and
//   boot, MPU-401 ready, A4 tuning (program 81 Square Lead), drums on channel 10,
//   a short GM demo into <out dir>/soundscape_demo.wav, CPU time per second of
//   48 kHz output; a second Start() of the same instance boots the same again
//
// The ROM and firmware are only read (mounted read-only), nothing is copied.
// Exit code: 0 = all OK, 1 = a check failed, 2 = no ROM (only the no-ROM checks ran).
//

#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

#include "synth/soundscape/sscapecore.h"

namespace
{
	constexpr unsigned SampleRate = 48000;
	using TResult = CSoundScapeCore::TStartResult;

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

	// Malá i velká písmena (soubory z disket ovladače bývají velkými)
	bool ReadAnyCase(const std::string& Dir, const char* pName, std::vector<uint8_t>& Data)
	{
		std::string Upper = pName;
		for (char& c : Upper)
			c = static_cast<char>(toupper(c));
		return ReadFile(Dir + "/" + pName, Data) || ReadFile(Dir + "/" + Upper, Data);
	}

	struct TFirmware
	{
		std::vector<uint8_t> Rom, Boot, Codes[CSoundScapeCore::CodeFileCount];
		const uint8_t* pCodes[CSoundScapeCore::CodeFileCount] = {};
		size_t nCodeSizes[CSoundScapeCore::CodeFileCount] = {};
		bool bAnyCode = false;
	};

	const char* const CodeNames[CSoundScapeCore::CodeFileCount] = {"sndscape.co0", "sndscape.co1", "sndscape.co2",
	                                                               "sndscape.co3", "sndscape.co4", "sndscape.cod"};

	void LoadFirmware(const std::string& Dir, TFirmware& F)
	{
		ReadAnyCase(Dir, "ensoniq.2m", F.Rom);
		ReadAnyCase(Dir, "scope.cod", F.Boot);
		for (size_t i = 0; i < CSoundScapeCore::CodeFileCount; ++i)
			if (ReadAnyCase(Dir, CodeNames[i], F.Codes[i]) && !F.Codes[i].empty())
			{
				F.pCodes[i] = F.Codes[i].data();
				F.nCodeSizes[i] = F.Codes[i].size();
				F.bAnyCode = true;
			}
	}

	TResult StartCore(CSoundScapeCore& Core, const TFirmware& F)
	{
		return Core.Start(F.Rom.empty() ? nullptr : F.Rom.data(), F.Rom.size(), F.Boot.empty() ? nullptr : F.Boot.data(),
		                  F.Boot.size(), F.pCodes, F.nCodeSizes);
	}

	void Render(CSoundScapeCore& Core, float nSeconds, std::vector<float>* pOut, float* pPeak = nullptr)
	{
		const size_t nFrames = static_cast<size_t>(nSeconds * SampleRate);
		std::vector<float> Buffer(256 * 2);
		for (size_t nDone = 0; nDone < nFrames;)
		{
			const size_t n = std::min<size_t>(256, nFrames - nDone);
			Core.Render(Buffer.data(), n);
			for (size_t i = 0; i < n * 2; ++i)
			{
				if (pPeak)
					*pPeak = std::max(*pPeak, std::fabs(Buffer[i]));
				if (pOut)
					pOut->push_back(Buffer[i]);
			}
			nDone += n;
		}
	}

	// Frekvence z průchodů nulou (levý kanál, po náběhu)
	double MeasureFrequency(const std::vector<float>& Samples)
	{
		int nFirst = -1, nLast = -1, nCrossings = 0;
		for (size_t i = 1; i < Samples.size() / 2; ++i)
			if (Samples[(i - 1) * 2] < 0.0f && Samples[i * 2] >= 0.0f)
			{
				if (nFirst < 0)
					nFirst = static_cast<int>(i);
				nLast = static_cast<int>(i);
				++nCrossings;
			}
		if (nCrossings < 2)
			return 0.0;
		return (nCrossings - 1) * static_cast<double>(SampleRate) / (nLast - nFirst);
	}

	void WriteWav(const std::string& Path, const std::vector<float>& Samples)
	{
		FILE* f = fopen(Path.c_str(), "wb");
		if (!f)
			return;
		const uint32_t nData = static_cast<uint32_t>(Samples.size() * 2), nRiff = 36 + nData, nFmt = 16,
		               nRate = SampleRate, nByteRate = SampleRate * 4;
		const uint16_t nPcm = 1, nCh = 2, nAlign = 4, nBits = 16;
		fwrite("RIFF", 1, 4, f); fwrite(&nRiff, 4, 1, f); fwrite("WAVEfmt ", 1, 8, f);
		fwrite(&nFmt, 4, 1, f); fwrite(&nPcm, 2, 1, f); fwrite(&nCh, 2, 1, f); fwrite(&nRate, 4, 1, f);
		fwrite(&nByteRate, 4, 1, f); fwrite(&nAlign, 2, 1, f); fwrite(&nBits, 2, 1, f);
		fwrite("data", 1, 4, f); fwrite(&nData, 4, 1, f);
		for (float s : Samples)
		{
			const int16_t v = static_cast<int16_t>(std::max(-1.0f, std::min(1.0f, s)) * 32767.0f);
			fwrite(&v, 2, 1, f);
		}
		fclose(f);
	}

	uint32_t Msg(uint8_t nStatus, uint8_t nData1, uint8_t nData2 = 0)
	{
		return nStatus | (nData1 << 8) | (nData2 << 16);
	}

	void NoRomChecks(const TFirmware& F)
	{
		printf("== Without ROM / code\n");
		CSoundScapeCore Core(SampleRate);
		const size_t nNoSizes[CSoundScapeCore::CodeFileCount] = {};
		const uint8_t* const pNoCodes[CSoundScapeCore::CodeFileCount] = {};

		Check(Core.Start(nullptr, 0, nullptr, 0, pNoCodes, nNoSizes) == TResult::BadRom, "no ROM -> BadRom");
		std::vector<uint8_t> Small(1024, 0);
		Check(Core.Start(Small.data(), Small.size(), nullptr, 0, pNoCodes, nNoSizes) == TResult::BadRom, "1 kB ROM -> BadRom");
		std::vector<uint8_t> Blank(CSoundScapeCore::RomSize, 0xff);
		Check(Core.Start(Blank.data(), Blank.size(), nullptr, 0, pNoCodes, nNoSizes) == TResult::NoCode, "no code -> NoCode");
		Check(!Core.IsRunning(), "not running");

		// Kód, který procesor nespustí (samé 0xFF) -> žádné potvrzení, žádný pád
		std::vector<uint8_t> Junk(4096, 0xff);
		const uint8_t* pJunk[CSoundScapeCore::CodeFileCount] = {nullptr, nullptr, nullptr, nullptr, nullptr, Junk.data()};
		const size_t nJunk[CSoundScapeCore::CodeFileCount] = {0, 0, 0, 0, 0, Junk.size()};
		const TResult Result = Core.Start(Blank.data(), Blank.size(), nullptr, 0, pJunk, nJunk);
		printf("  junk code -> %s\n", CSoundScapeCore::GetStartError(Result));
		Check(Result == TResult::NoBootAck, "junk code -> NoBootAck");
		float nPeak = 0.0f;
		Render(Core, 0.1f, nullptr, &nPeak);
		Check(nPeak == 0.0f, "not running -> silence");

		(void)F;
	}

	// Syntetický „firmware“ 68000 (ručně sestavený): potvrdí start 0xFF a 0xFE na
	// hostitelském portu, přepne port 0 do režimu MPU-401 a čte z něj bajty, na
	// příkazy odpoví ACK 0xFE. Ověří nahrání přes DMA (pořadí bajtů slova), reset
	// vektory, potvrzení startu a test MPU-401 v Start() bez originálního kódu.
	void SyntheticFirmwareCheck()
	{
		printf("== Synthetic 68000 code (no ROM needed)\n");
		const uint16_t Code[] = {
			0x0001, 0x0000, 0x0000, 0x0008,         // 00 SSP = 0x10000, PC = 0x08
			0x13FC, 0x00FF, 0x00A0, 0x0003,         // 08 move.b #$FF,$A00003 (host port data)
			0x0839, 0x0001, 0x00A0, 0x0002, 0x67F6, // 10 btst #1,$A00002 / beq 10 (host read it)
			0x13FC, 0x00FE, 0x00A0, 0x0003,         // 1A move.b #$FE,$A00003
			0x0839, 0x0001, 0x00A0, 0x0002, 0x67F6, // 22 btst / beq 22
			0x13FC, 0x0010, 0x00A0, 0x0000,         // 2C move.b #$10,$A00000 (port 0 = MPU-401)
			0x0839, 0x0000, 0x00A0, 0x0000, 0x67F6, // 34 btst #0,$A00000 / beq 34 (byte from host)
			0x1039, 0x00A0, 0x0001,                 // 3E move.b $A00001,d0
			0x0839, 0x0002, 0x00A0, 0x0000, 0x67E6, // 44 btst #2,$A00000 / beq 34 (command?)
			0x13FC, 0x00FE, 0x00A0, 0x0001,         // 4E move.b #$FE,$A00001 (ACK)
			0x60DC,                                 // 56 bra 34
		};
		// Slova v souboru little-endian (DMA ukládá první bajt do dolní poloviny slova)
		std::vector<uint8_t> File;
		for (uint16_t w : Code)
		{
			File.push_back(w & 0xff);
			File.push_back(w >> 8);
		}

		std::vector<uint8_t> Blank(CSoundScapeCore::RomSize, 0xff);
		const uint8_t* pCodes[CSoundScapeCore::CodeFileCount] = {nullptr, nullptr, nullptr, nullptr, nullptr, File.data()};
		const size_t nSizes[CSoundScapeCore::CodeFileCount] = {0, 0, 0, 0, 0, File.size()};
		CSoundScapeCore Core(SampleRate);
		const TResult Result = Core.Start(Blank.data(), Blank.size(), nullptr, 0, pCodes, nSizes);
		printf("  start: %s, %u voices, %u Hz\n", CSoundScapeCore::GetStartError(Result), Core.GetActiveVoices(),
		       Core.GetNativeSampleRate());
		Check(Result == TResult::OK, "synthetic code: upload, start acks, MPU-401 mode");
		Check(Core.GetCodeFile() == static_cast<int>(CSoundScapeCore::CodeFileCount) - 1, "sndscape.cod used without bootblock");

		// MIDI do fronty: kód je čte, výstup OTTO bez programu je tichý
		for (int i = 0; i < 200; ++i)
			Core.ShortMessage(Msg(0x90, 60, 100));
		float nPeak = 0.0f;
		const auto Start = std::chrono::steady_clock::now();
		Render(Core, 1.0f, nullptr, &nPeak);
		const double nMs = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - Start).count();
		printf("  1 s rendered in %.0f ms (68000 + idle OTTO), peak %.4f\n", nMs, nPeak);
		Check(Core.IsRunning(), "still running");
	}
}

int main(int argc, char** argv)
{
	if (argc < 3)
	{
		fprintf(stderr, "usage: %s <rom dir> <out dir>\n", argv[0]);
		return 1;
	}
	const std::string RomDir = argv[1], OutDir = argv[2];

	TFirmware F;
	LoadFirmware(RomDir, F);
	NoRomChecks(F);
	SyntheticFirmwareCheck();

	// Originální firmware bez vzorkové ROM (ROM = 0xFF): start, verze kódu, MPU-401
	// a zátěž 68000 s firmwarem (OTTO hraje „prázdnou“ paměť)
	if (F.bAnyCode && F.Rom.size() != CSoundScapeCore::RomSize)
	{
		printf("== Original firmware with a blank sample ROM (scope.cod %s)\n", F.Boot.empty() ? "missing" : "present");
		TFirmware Blank = F;
		Blank.Rom.assign(CSoundScapeCore::RomSize, 0xff);
		// scope.cod určuje verzi kódu podle bajtu ROM 0x12 (0xFD -> 0, 0x0F -> 1,
		// 0x19 -> 2, 0x00 -> 3 / 4 podle ODIE; jinak 15 = neplatná)
		Blank.Rom[0x12] = 0x00;
		CSoundScapeCore Core(SampleRate);
		const TResult Result = StartCore(Core, Blank);
		printf("  start: %s, code %s (version %d), %u voices, %u Hz, emulated %.2f s\n",
		       CSoundScapeCore::GetStartError(Result), Core.GetCodeFile() >= 0 ? CodeNames[Core.GetCodeFile()] : "-",
		       Core.GetCodeVersion(), Core.GetActiveVoices(), Core.GetNativeSampleRate(), Core.GetEmulatedSeconds());
		Check(Result == TResult::OK, "original firmware boots, MPU-401 ready");
		Check(Core.HostCommandsAccepted(), "host commands (MIDI volume) accepted");
		Check(Core.MPUAcknowledged(), "MPU-401 reset / UART acknowledged");
		if (Result == TResult::OK)
		{
			Render(Core, 0.2f, nullptr);
			const unsigned nIdle = Core.GetPlayingVoices();
			const auto Start = std::chrono::steady_clock::now();
			Core.ShortMessage(Msg(0xC0, 0));
			for (uint8_t n : {60, 64, 67})
				Core.ShortMessage(Msg(0x90, n, 100));
			Render(Core, 0.1f, nullptr);
			const unsigned nPlaying = Core.GetPlayingVoices();
			Render(Core, 1.9f, nullptr);
			const double nMs = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - Start).count();
			printf("  playing OTTO voices: %u idle, %u after a 3-note chord\n", nIdle, nPlaying);
			Check(nPlaying >= nIdle + 3, "MIDI note on starts OTTO voices");
			printf("  CPU %.0f ms per 1 s of output (firmware playing a chord from the blank ROM)\n", nMs / 2.0);
			Check(Core.IsRunning(), "still running");
		}
	}

	if (F.Rom.size() != CSoundScapeCore::RomSize || !F.bAnyCode)
	{
		printf("== No ensoniq.2m (2 MB) + sndscape.co? in %s: ROM checks skipped\n", RomDir.c_str());
		printf("%s\n", nFailures ? "FAILED" : "OK (without ROM)");
		return nFailures ? 1 : 2;
	}

	printf("== SoundScape with ROM (scope.cod %s)\n", F.Boot.empty() ? "missing" : "present");
	CSoundScapeCore Core(SampleRate);
	auto Start = std::chrono::steady_clock::now();
	const TResult Result = StartCore(Core, F);
	const double nBootMs = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - Start).count();
	printf("  start: %s, code %s (version %d), %u voices, %u Hz, emulated %.2f s, host %.0f ms\n",
	       CSoundScapeCore::GetStartError(Result), Core.GetCodeFile() >= 0 ? CodeNames[Core.GetCodeFile()] : "-",
	       Core.GetCodeVersion(), Core.GetActiveVoices(), Core.GetNativeSampleRate(), Core.GetEmulatedSeconds(), nBootMs);
	Check(Result == TResult::OK, "firmware boots, MPU-401 ready");
	Check(Core.HostCommandsAccepted(), "host commands (MIDI volume) accepted");
	Check(Core.MPUAcknowledged(), "MPU-401 reset / UART acknowledged");
	if (Result != TResult::OK)
	{
		printf("FAILED\n");
		return 1;
	}

	// Second instance must not start while the first runs (Musashi globals)
	{
		CSoundScapeCore Other(SampleRate);
		Check(StartCore(Other, F) == TResult::Busy, "second instance -> Busy");
	}

	Render(Core, 0.3f, nullptr);

	// A4 tuning: program 81 (Square Lead) on channel 1
	Core.ShortMessage(Msg(0xC0, 80));
	Core.ShortMessage(Msg(0x90, 69, 100));
	std::vector<float> Tone;
	Render(Core, 0.3f, nullptr);
	Render(Core, 1.0f, &Tone);
	Core.ShortMessage(Msg(0x80, 69, 0));
	const double nFreq = MeasureFrequency(Tone);
	const double nCents = nFreq > 0 ? 1200.0 * std::log2(nFreq / 440.0) : 9999.0;
	printf("  A4: %.2f Hz (%+.1f cent)\n", nFreq, nCents);
	Check(std::fabs(nCents) < 15.0, "A4 within 15 cent");

	float nPeak = 0.0f;
	for (float s : Tone)
		nPeak = std::max(nPeak, std::fabs(s));
	printf("  A4 peak %.3f\n", nPeak);
	Check(nPeak > 0.01f, "tone audible");
	Render(Core, 0.5f, nullptr);

	// Drums on channel 10
	float nDrumPeak = 0.0f;
	Core.ShortMessage(Msg(0x99, 38, 110));
	Render(Core, 0.4f, nullptr, &nDrumPeak);
	Core.ShortMessage(Msg(0x89, 38, 0));
	printf("  snare peak %.3f\n", nDrumPeak);
	Check(nDrumPeak > 0.01f, "drums on channel 10");

	// Demo: piano chord, strings, bass, drums; CPU time
	std::vector<float> Demo;
	const unsigned char GMReset[] = {0xF0, 0x7E, 0x7F, 0x09, 0x01, 0xF7};
	Core.SysEx(GMReset, sizeof(GMReset));
	Render(Core, 0.2f, &Demo);
	Core.ShortMessage(Msg(0xC0, 0));
	Core.ShortMessage(Msg(0xC1, 48));
	Core.ShortMessage(Msg(0xC2, 33));
	const auto CpuStart = std::chrono::steady_clock::now();
	size_t nDemoFrames = Demo.size() / 2;
	const uint8_t Chords[4][3] = {{60, 64, 67}, {57, 60, 64}, {53, 57, 60}, {55, 59, 62}};
	for (int nBar = 0; nBar < 4; ++nBar)
	{
		for (uint8_t n : Chords[nBar])
		{
			Core.ShortMessage(Msg(0x90, n, 90));
			Core.ShortMessage(Msg(0x91, n + 12, 70));
		}
		Core.ShortMessage(Msg(0x92, Chords[nBar][0] - 24, 110));
		for (int nBeat = 0; nBeat < 4; ++nBeat)
		{
			Core.ShortMessage(Msg(0x99, nBeat % 2 ? 38 : 36, 110));
			Core.ShortMessage(Msg(0x99, 42, 80));
			Render(Core, 0.25f, &Demo);
		}
		for (uint8_t n : Chords[nBar])
		{
			Core.ShortMessage(Msg(0x80, n, 0));
			Core.ShortMessage(Msg(0x81, n + 12, 0));
		}
		Core.ShortMessage(Msg(0x82, Chords[nBar][0] - 24, 0));
	}
	Render(Core, 1.0f, &Demo);
	const double nCpu = std::chrono::duration<double>(std::chrono::steady_clock::now() - CpuStart).count();
	const double nDemoSeconds = static_cast<double>(Demo.size() / 2 - nDemoFrames) / SampleRate;
	printf("  CPU %.0f ms per 1 s of output\n", 1000.0 * nCpu / nDemoSeconds);
	float nDemoPeak = 0.0f;
	for (float s : Demo)
		nDemoPeak = std::max(nDemoPeak, std::fabs(s));
	printf("  demo peak %.3f\n", nDemoPeak);
	Check(nDemoPeak > 0.05f && nDemoPeak < 1.5f, "demo level plausible");
	WriteWav(OutDir + "/soundscape_demo.wav", Demo);

	// AllNotesOff -> ticho
	Core.ShortMessage(Msg(0x90, 60, 100));
	Render(Core, 0.2f, nullptr);
	Core.AllNotesOff();
	Render(Core, 1.5f, nullptr);
	float nTail = 0.0f;
	Render(Core, 0.2f, nullptr, &nTail);
	printf("  after AllNotesOff peak %.4f\n", nTail);
	Check(nTail < 0.005f, "AllNotesOff silences");

	// Restart the same instance: same tuning
	Check(StartCore(Core, F) == TResult::OK, "restart boots again");
	Render(Core, 0.3f, nullptr);
	Core.ShortMessage(Msg(0xC0, 80));
	Core.ShortMessage(Msg(0x90, 69, 100));
	std::vector<float> Tone2;
	Render(Core, 0.3f, nullptr);
	Render(Core, 1.0f, &Tone2);
	const double nFreq2 = MeasureFrequency(Tone2);
	printf("  A4 after restart: %.2f Hz\n", nFreq2);
	Check(std::fabs(nFreq2 - nFreq) < 0.5, "same tuning after restart");

	printf("%s\n", nFailures ? "FAILED" : "OK");
	return nFailures ? 1 : 0;
}
