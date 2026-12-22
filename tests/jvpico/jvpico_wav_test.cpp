// Host test jádra JV-880 enginu Pico (CJVPicoCore + PicoFaceJV) s ROM uživatele:
// chybná rom2, názvy 192 patchů, WAV několika patchů na 48 kHz, knoby, sustain,
// paměť a výkon (CPU na 1 s zvuku, 1 a 24 hlasů). Viz build_jvpico_test.sh.
//   jvpico_wav_test <složka ROM> <výstupní složka>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

#include "jv_engine/jv_engine.h"
#include "synth/jvpico/jvpicocore.h"

namespace
{
	constexpr unsigned SampleRate = 48000;
	int g_nErrors = 0;

	void Check(bool bOk, const char* pWhat)
	{
		printf("%s %s\n", bOk ? "OK   " : "ERROR", pWhat);
		if (!bOk)
			++g_nErrors;
	}

	bool ReadFile(const std::string& Path, std::vector<uint8_t>& Data, size_t nSize)
	{
		FILE* f = fopen(Path.c_str(), "rb");
		if (!f)
			return false;
		Data.resize(nSize);
		const size_t nRead = fread(Data.data(), 1, nSize, f);
		fclose(f);
		return nRead == nSize;
	}

	void WriteWav(const std::string& Path, const std::vector<float>& Samples)
	{
		FILE* f = fopen(Path.c_str(), "wb");
		if (!f)
			return;
		const uint32_t nData = static_cast<uint32_t>(Samples.size() * 2), nRiff = 36 + nData;
		const uint32_t nRate = SampleRate, nByteRate = SampleRate * 4, nFmt = 16;
		const uint16_t nPcm = 1, nCh = 2, nAlign = 4, nBits = 16;
		fwrite("RIFF", 1, 4, f); fwrite(&nRiff, 4, 1, f); fwrite("WAVEfmt ", 1, 8, f);
		fwrite(&nFmt, 4, 1, f); fwrite(&nPcm, 2, 1, f); fwrite(&nCh, 2, 1, f);
		fwrite(&nRate, 4, 1, f); fwrite(&nByteRate, 4, 1, f); fwrite(&nAlign, 2, 1, f); fwrite(&nBits, 2, 1, f);
		fwrite("data", 1, 4, f); fwrite(&nData, 4, 1, f);
		for (float x : Samples)
		{
			const long v = lrintf(x * 32767.0f);
			const int16_t s = static_cast<int16_t>(v > 32767 ? 32767 : v < -32768 ? -32768 : v);
			fwrite(&s, 2, 1, f);
		}
		fclose(f);
	}

	void Msg(CJVPicoCore& Core, uint8_t a, uint8_t b, uint8_t c = 0)
	{
		Core.ShortMessage(a | (b << 8) | (c << 16));
	}

	// Vyrenderuje nSeconds a připojí k Out; vrací špičku
	float RenderTo(CJVPicoCore& Core, float nSeconds, std::vector<float>& Out)
	{
		const size_t nFrames = static_cast<size_t>(nSeconds * SampleRate);
		std::vector<float> Buffer(256 * 2);
		float nPeak = 0.0f;
		for (size_t nDone = 0; nDone < nFrames; nDone += 256)
		{
			Core.Render(Buffer.data(), 256);
			for (float x : Buffer)
			{
				if (!std::isfinite(x))
					return -1.0f;
				nPeak = std::max(nPeak, std::fabs(x));
				Out.push_back(x);
			}
		}
		return nPeak;
	}

	// Energie první diference = míra jasu
	float Brightness(const std::vector<float>& x, size_t nFrom, size_t nTo)
	{
		double nDiff = 0.0, nSum = 0.0;
		for (size_t i = nFrom + 2; i < nTo && i < x.size(); i += 2)
		{
			const double d = x[i] - x[i - 2];
			nDiff += d * d;
			nSum += x[i] * x[i];
		}
		return nSum > 0.0 ? static_cast<float>(std::sqrt(nDiff / nSum)) : 0.0f;
	}

	double SecondsPerSecond(CJVPicoCore& Core, float nSeconds)
	{
		std::vector<float> Buffer(256 * 2);
		const size_t nFrames = static_cast<size_t>(nSeconds * SampleRate);
		const auto t0 = std::chrono::steady_clock::now();
		for (size_t nDone = 0; nDone < nFrames; nDone += 256)
			Core.Render(Buffer.data(), 256);
		const auto t1 = std::chrono::steady_clock::now();
		return std::chrono::duration<double>(t1 - t0).count() / nSeconds;
	}
}

int main(int argc, char** argv)
{
	if (argc < 3)
	{
		fprintf(stderr, "usage: jvpico_wav_test <romdir> <outdir>\n");
		return 2;
	}
	const std::string RomDir = argv[1], OutDir = argv[2];

	// 1) chybná rom2 (nuly) -> chyba, žádná alokace ROM
	{
		std::vector<uint8_t> Zero(CJVPicoCore::Rom2Size, 0);
		CJVPicoCore Core(SampleRate);
		const char* pError = Core.Initialize(Zero.data());
		printf("      invalid rom2: %s\n", pError ? pError : "(null)");
		Check(pError && strlen(pError) <= 21, "invalid rom2 refused with a short reason");
	}

	std::vector<uint8_t> Rom2, Wave1, Wave2;
	if (!ReadFile(RomDir + "/jv880_rom2.bin", Rom2, CJVPicoCore::Rom2Size) ||
	    !ReadFile(RomDir + "/jv880_waverom1.bin", Wave1, CJVPicoCore::WaveRomSize) ||
	    !ReadFile(RomDir + "/jv880_waverom2.bin", Wave2, CJVPicoCore::WaveRomSize))
	{
		printf("ROMs not found in %s: skipping the ROM tests\n", RomDir.c_str());
		return g_nErrors ? 1 : 0;
	}

	// rom2 1.0.1 (jiný firmware) – tabulky na stejném místě?
	{
		std::vector<uint8_t> Rom101;
		if (ReadFile(RomDir + "/jv880_rom2_1.0.1.bin", Rom101, CJVPicoCore::Rom2Size))
		{
			CJVPicoCore Core(SampleRate);
			const char* pError = Core.Initialize(Rom101.data());
			char Name[32];
			Core.GetPatchName(0, 0, Name, sizeof(Name));
			printf("      rom2 1.0.1: %s, A11 = '%s'\n", pError ? pError : "OK", Name);
		}
	}

	CJVPicoCore Core(SampleRate);
	const auto t0 = std::chrono::steady_clock::now();
	const char* pError = Core.Initialize(Rom2.data());
	Check(!pError, "Initialize with jv880_rom2.bin");
	if (pError)
		return 1;
	Check(Core.LoadWaveRom(0, Wave1.data()) && Core.LoadWaveRom(1, Wave2.data()), "LoadWaveRom 1 + 2");
	const double nInitMs = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
	printf("      init + descramble: %.1f ms\n", nInitMs);
	printf("      memory: engine %u B + rom2 %u B + wave %u B + core %u B\n", static_cast<unsigned>(sizeof(jv::Engine)),
	       static_cast<unsigned>(CJVPicoCore::Rom2Size), static_cast<unsigned>(2 * CJVPicoCore::WaveRomSize),
	       static_cast<unsigned>(sizeof(CJVPicoCore)));

	// 2) názvy
	char Name[32];
	for (unsigned b = 0; b < CJVPicoCore::Banks; ++b)
	{
		Core.GetPatchName(b, 0, Name, sizeof(Name));
		printf("      %-8s: %s", CJVPicoCore::GetBankName(b), Name);
		Core.GetPatchName(b, 63, Name, sizeof(Name));
		printf(" ... %s\n", Name);
	}
	Core.GetPatchName(0, 0, Name, sizeof(Name));
	Check(!strncmp(Name, "A11 ", 4) && strlen(Name) > 4, "patch name format 'A11 <name>'");
	Core.GetPatchName(2, 63, Name, sizeof(Name));
	Check(!strncmp(Name, "I88 ", 4), "internal bank last patch 'I88'");

	// 3) WAV: akord C dur 2 s + 2 s doznění pro několik patchů
	struct TPatch { unsigned nBank, nPatch; const char* pFile; };
	const TPatch Patches[] = {{0, 0, "a11"}, {0, 9, "a22"}, {1, 18, "b33"}, {1, 40, "b61"}, {2, 0, "i11"}, {2, 27, "i44"}};
	for (const TPatch& P : Patches)
	{
		// doznění předchozího patche (dozvuk, delay) nechat odeznít
		std::vector<float> Silence;
		Core.AllSoundOff();
		RenderTo(Core, 5.0f, Silence);
		Silence.clear();
		Core.SelectPatch(P.nBank, P.nPatch);
		Core.GetPatchName(P.nBank, P.nPatch, Name, sizeof(Name));
		std::vector<float> Out;
		const float nSilent = RenderTo(Core, 0.1f, Silence);
		for (uint8_t n : {48, 60, 64, 67})
			Msg(Core, 0x90, n, 100);
		float nPeak = RenderTo(Core, 2.0f, Out);
		for (uint8_t n : {48, 60, 64, 67})
			Msg(Core, 0x80, n, 0);
		nPeak = std::max(nPeak, RenderTo(Core, 2.0f, Out));
		const std::string Path = OutDir + "/jvpico_" + P.pFile + ".wav";
		WriteWav(Path, Out);
		char What[96];
		snprintf(What, sizeof(What), "%-18s peak %.3f, silence before %.5f -> %s", Name, nPeak, nSilent, Path.c_str());
		Check(nPeak > 0.02f && nPeak < 4.0f && nSilent < 1e-4f, What);
	}

	// 4) knob CC 74 (cutoff): 10 musí být tmavší než 127 – první patch banky A,
	// jehož zapnuté tóny mají všechny LPF (bajt tónu +55, bity 3-4 = 8)
	{
		unsigned nLpf = 0;
		for (unsigned p = 0; p < CJVPicoCore::Patches && !nLpf; ++p)
		{
			const uint8_t* pPatch = Rom2.data() + 0x010CE0 + p * 362;
			bool bAll = true;
			for (unsigned t = 0; t < 4; ++t)
			{
				const uint8_t* pTone = pPatch + 26 + t * 84;
				if ((pTone[0] & 0x80) && (pTone[55] & 0x18) != 8)
					bAll = false;
			}
			if (bAll)
				nLpf = p;
		}
		Core.GetPatchName(0, nLpf, Name, sizeof(Name));
		printf("      knob test patch: %s\n", Name);
		float nBright[2];
		const uint8_t Values[2] = {10, 127};
		for (int k = 0; k < 2; ++k)
		{
			Core.SelectPatch(0, nLpf);
			Msg(Core, 0xB0, 74, Values[k]);
			std::vector<float> Out;
			Msg(Core, 0x90, 60, 100);
			RenderTo(Core, 0.6f, Out);
			Msg(Core, 0x80, 60, 0);
			RenderTo(Core, 1.5f, Out);
			nBright[k] = Brightness(Out, 9600, 0.6f * SampleRate * 2);
		}
		Msg(Core, 0xB0, 74, 64);
		printf("      CC74 10 / 127 brightness %.4f / %.4f\n", nBright[0], nBright[1]);
		Check(nBright[0] < nBright[1] * 0.8f, "CC 74 cutoff knob darkens the patch");
	}

	// 4b) úroveň: špička akordu (4 noty, vel. 100, 1 s) všech 192 patchů
	{
		std::vector<float> Peaks;
		float nMax = 0.0f;
		char MaxName[32] = "";
		for (unsigned b = 0; b < CJVPicoCore::Banks; ++b)
			for (unsigned p = 0; p < CJVPicoCore::Patches; ++p)
			{
				Core.AllSoundOff();
				std::vector<float> Out;
				RenderTo(Core, 3.0f, Out);
				Out.clear();
				Core.SelectPatch(b, p);
				for (uint8_t n : {48, 60, 64, 67})
					Msg(Core, 0x90, n, 100);
				const float nPeak = RenderTo(Core, 1.0f, Out);
				for (uint8_t n : {48, 60, 64, 67})
					Msg(Core, 0x80, n, 0);
				Peaks.push_back(nPeak);
				if (nPeak > nMax)
				{
					nMax = nPeak;
					Core.GetPatchName(b, p, MaxName, sizeof(MaxName));
				}
			}
		std::vector<float> Sorted = Peaks;
		std::sort(Sorted.begin(), Sorted.end());
		printf("      chord peaks of 192 patches: min %.3f, median %.3f, 90 %% %.3f, max %.3f (%s)\n", Sorted[0],
		       Sorted[96], Sorted[172], Sorted[191], MaxName);
		Check(Sorted[0] > 0.0f, "every patch sounds");
	}

	// 5) sustain: nota drží i po note-off, pustí ji až CC 64 = 0
	{
		Core.SelectPatch(0, 0);
		std::vector<float> Out;
		Msg(Core, 0xB0, 64, 127);
		Msg(Core, 0x90, 60, 100);
		RenderTo(Core, 0.3f, Out);
		Msg(Core, 0x80, 60, 0);
		RenderTo(Core, 0.5f, Out);
		const unsigned nHeld = Core.GetActiveVoices();
		Msg(Core, 0xB0, 64, 0);
		RenderTo(Core, 4.0f, Out);
		printf("      sustain: %u voices held, %u after pedal up + 4 s\n", nHeld, Core.GetActiveVoices());
		Check(nHeld > 0 && Core.GetActiveVoices() == 0, "sustain pedal holds and releases");
	}

	// 6) program change: CC 0 = 80 -> Internal, jinak 64-127 = Preset B
	Msg(Core, 0xC0, 70);
	Check(Core.GetBank() == 1 && Core.GetPatch() == 6, "program change 70 -> Preset B #6");
	Msg(Core, 0xB0, 0, 80);
	Msg(Core, 0xC0, 5);
	Check(Core.GetBank() == 2 && Core.GetPatch() == 5, "CC0 80 + program 5 -> Internal #5");
	Msg(Core, 0xB0, 0, 0);

	// 7) výkon: B33 Arasian Morn, plná polyfonie (28 hlasů), a jedna nota
	{
		Core.SelectPatch(1, 18);
		Core.AllSoundOff();
		std::vector<float> Tail;
		RenderTo(Core, 3.0f, Tail);
		Msg(Core, 0x90, 60, 100);
		const double nOne = SecondsPerSecond(Core, 2.0f);
		const unsigned nOneVoices = Core.GetActiveVoices();
		for (uint8_t n = 36; n < 36 + 40; n += 1)
			Msg(Core, 0x90, n, 100);
		const unsigned nVoices = Core.GetActiveVoices();
		const double nFull = SecondsPerSecond(Core, 4.0f);
		Core.AllSoundOff();
		RenderTo(Core, 3.0f, Tail);
		const double nIdle = SecondsPerSecond(Core, 2.0f);
		printf("      CPU (48 kHz out): idle %.4f, %u voice(s) %.4f, %u voices %.4f s per 1 s audio\n", nIdle, nOneVoices,
		       nOne, nVoices, nFull);
		printf("      per voice ~%.5f s/s, fixed ~%.5f s/s\n", (nFull - nIdle) / nVoices, nIdle);
		Check(nVoices == CJVPicoCore::MaxVoices, "full polyphony reached (28 voices)");
	}

	printf(g_nErrors ? "FAILED (%d errors)\n" : "ALL OK\n", g_nErrors);
	return g_nErrors ? 1 : 0;
}
