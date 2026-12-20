// Host test enginu Paula (CModBank + CPaulaCore + CPaulaChip, bez Circle).
//
//   paula_wav_test <výstupní složka> [<složka s moduly MOD>]
//
// Část 1: syntetické moduly v paměti – formáty (M.K., 15 vzorků, 8CHN, neznámý
//         soubor), počet vzorků, vynechání prázdných a tichých, sloučení stejných,
//         názvy presetů.
// Část 2: ladění – A4 ≈ 440 Hz (vzorek se smyčkou laděný na C4 při periodě 428),
//         oktáva, finetune, pitch bend; smyčka hraje dál, vzorek bez smyčky
//         skončí a uvolní hlas.
// Část 3: hlasy – 4 hlasy a krádež nejstaršího, strana podle CC 10, 16 hlasů,
//         bicí na kanálu 10, bank select, filtr LED, NaN / přebuzení, zátěž.
// Část 4 (jen se složkou modulů): načtení všech vzorků všech modulů, výpis
//         názvů, ukázka paula_demo.wav (každý vzorek krátce).
//
// Návratový kód: 0 = vše prošlo, 1 = chyba.

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <dirent.h>
#include <string>
#include <vector>

#include "synth/paula/modbank.h"
#include "synth/paula/paulacore.h"

namespace
{
	constexpr unsigned Rate = 48000;
	int g_nErrors = 0;

	void Check(bool bOk, const char* pWhat)
	{
		printf("  [%s] %s\n", bOk ? "OK" : "FAIL", pWhat);
		if (!bOk)
			++g_nErrors;
	}

	// Vzorek syntetického modulu
	struct TSpec
	{
		const char* pName;
		std::vector<int8_t> Data;
		unsigned nLoopStart; // bajty
		unsigned nLoopLength; // bajty (0 = bez smyčky)
		int nFinetune;
		unsigned nVolume;
	};

	void Put16(std::vector<uint8_t>& Out, size_t nPos, unsigned nValue)
	{
		Out[nPos] = static_cast<uint8_t>(nValue >> 8);
		Out[nPos + 1] = static_cast<uint8_t>(nValue);
	}

	// Modul MOD: nSamples = 31 (se značkou pTag, nChannels) nebo 15 (Soundtracker)
	std::vector<uint8_t> BuildMod(const std::vector<TSpec>& Specs, unsigned nSamples = 31, const char* pTag = "M.K.",
	                              unsigned nChannels = 4)
	{
		const size_t nHeader = nSamples == 31 ? 1084 : 600;
		const size_t nSongPos = nSamples == 31 ? 950 : 470;
		std::vector<uint8_t> Out(nHeader, 0);
		memcpy(Out.data(), "synthetic", 9);
		for (size_t i = 0; i < Specs.size() && i < nSamples; ++i)
		{
			const TSpec& s = Specs[i];
			const size_t h = 20 + i * 30;
			strncpy(reinterpret_cast<char*>(&Out[h]), s.pName, 22);
			Put16(Out, h + 22, static_cast<unsigned>(s.Data.size() / 2));
			Out[h + 24] = static_cast<uint8_t>(s.nFinetune & 15);
			Out[h + 25] = static_cast<uint8_t>(s.nVolume);
			Put16(Out, h + 26, nSamples == 31 ? s.nLoopStart / 2 : s.nLoopStart);
			Put16(Out, h + 28, s.nLoopLength ? s.nLoopLength / 2 : 1);
		}
		Out[nSongPos] = 1; // délka písně
		Out[nSongPos + 1] = 0x7F;
		if (nSamples == 31)
			memcpy(&Out[1080], pTag, 4);
		Out.resize(Out.size() + 64 * nChannels * 4, 0); // jeden prázdný vzor
		for (const TSpec& s : Specs)
			for (int8_t b : s.Data)
				Out.push_back(static_cast<uint8_t>(b));
		return Out;
	}

	// Sinus: nCycles period v nLength bajtech (celé periody = plynulá smyčka)
	std::vector<int8_t> Sine(size_t nLength, unsigned nCycles, double nAmplitude = 120.0)
	{
		std::vector<int8_t> Data(nLength);
		for (size_t i = 0; i < nLength; ++i)
			Data[i] = static_cast<int8_t>(lround(nAmplitude * sin(2.0 * M_PI * nCycles * i / nLength)));
		return Data;
	}

	std::vector<int8_t> Noise(size_t nLength, uint32_t nSeed)
	{
		std::vector<int8_t> Data(nLength);
		for (size_t i = 0; i < nLength; ++i)
		{
			nSeed = nSeed * 1664525u + 1013904223u;
			Data[i] = static_cast<int8_t>(static_cast<int>(nSeed >> 24) - 128);
		}
		return Data;
	}

	uint32_t Msg(uint8_t nStatus, uint8_t nData1, uint8_t nData2 = 0)
	{
		return nStatus | (nData1 << 8) | (nData2 << 16);
	}

	std::vector<float> Render(CPaulaCore& Core, size_t nFrames)
	{
		std::vector<float> Out(nFrames * 2);
		for (size_t nDone = 0; nDone < nFrames;)
		{
			const size_t n = std::min<size_t>(256, nFrames - nDone);
			Core.Render(&Out[nDone * 2], n);
			nDone += n;
		}
		return Out;
	}

	// Kmitočet z průchodů nulou (vzestupných) kanálu nChannel, lineární interpolace
	double Frequency(const std::vector<float>& Buffer, unsigned nChannel)
	{
		const size_t nFrames = Buffer.size() / 2;
		double nFirst = -1.0, nLast = -1.0;
		unsigned nCrossings = 0;
		for (size_t i = 1; i < nFrames; ++i)
		{
			const float a = Buffer[2 * (i - 1) + nChannel], b = Buffer[2 * i + nChannel];
			if (a < 0.0f && b >= 0.0f)
			{
				const double t = (i - 1) + a / (a - b);
				if (nFirst < 0.0)
					nFirst = t;
				else
					++nCrossings;
				nLast = t;
			}
		}
		return nCrossings ? nCrossings * Rate / (nLast - nFirst) : 0.0;
	}

	double Rms(const std::vector<float>& Buffer, size_t nFrom = 0, size_t nTo = SIZE_MAX)
	{
		nTo = std::min(nTo, Buffer.size() / 2);
		double nSum = 0.0;
		for (size_t i = nFrom; i < nTo; ++i)
			nSum += Buffer[2 * i] * Buffer[2 * i] + Buffer[2 * i + 1] * Buffer[2 * i + 1];
		return nTo > nFrom ? sqrt(nSum / (2.0 * (nTo - nFrom))) : 0.0;
	}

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

	void WriteWav(const std::string& Path, const std::vector<float>& Buffer)
	{
		FILE* f = fopen(Path.c_str(), "wb");
		if (!f)
			return;
		const uint32_t nData = static_cast<uint32_t>(Buffer.size() * 2);
		auto U32 = [f](uint32_t v) { fwrite(&v, 4, 1, f); };
		auto U16 = [f](uint16_t v) { fwrite(&v, 2, 1, f); };
		fwrite("RIFF", 1, 4, f);
		U32(36 + nData);
		fwrite("WAVEfmt ", 1, 8, f);
		U32(16);
		U16(1);
		U16(2);
		U32(Rate);
		U32(Rate * 4);
		U16(4);
		U16(16);
		fwrite("data", 1, 4, f);
		U32(nData);
		for (float x : Buffer)
		{
			const float c = x > 1.0f ? 1.0f : x < -1.0f ? -1.0f : x;
			U16(static_cast<uint16_t>(static_cast<int16_t>(lround(c * 32767.0f))));
		}
		fclose(f);
		printf("  -> %s\n", Path.c_str());
	}

	// Vzorek laděný na C4 při periodě 428: 80 period sinu ve 2534 bajtech
	// (31,675 bajtu na periodu, 3 546 895 / 428 / 31,675 = 261,63 Hz)
	TSpec TunedSine() { return {"tuned sine", Sine(2534, 80), 0, 2534, 0, 64}; }
}

int main(int argc, char** argv)
{
	const std::string OutDir = argc > 1 ? argv[1] : ".";
	const std::string ModDir = argc > 2 ? argv[2] : "";

	// -------------------------------------------------------------------------
	printf("Part 1: MOD parsing\n");
	CModBank Bank;
	{
		std::vector<TSpec> Specs;
		Specs.push_back(TunedSine());                                // 1: sinus se smyčkou
		Specs.push_back({"noise hit", Noise(4800, 1), 0, 0, 0, 0}); // 2: bez smyčky (0,58 s při 428), hlasitost 0
		Specs.push_back({"", {}, 0, 0, 0, 64});                      // 3: prázdný
		Specs.push_back(TunedSine());                                // 4: stejný jako 1 -> sloučí se
		Specs.push_back({"silence", std::vector<int8_t>(1000, 0), 0, 0, 0, 64}); // 5: tichý
		Specs.push_back({"", Sine(64, 2), 0, 64, 3, 40});            // 6: bez názvu, finetune +3, hlasitost 40
		Specs.push_back({"high saw", Noise(2, 0), 0, 0, 0, 64});     // 7: 1 slovo = prázdný
		const std::vector<uint8_t> Mod = BuildMod(Specs);
		const CModBank::TResult r = Bank.AddModule("synth", Mod.data(), Mod.size());
		printf("  M.K.: added %u merged %u skipped %u, format %s %u ch\n", r.nAdded, r.nMerged, r.nSkipped, r.Format,
		       r.nChannels);
		Check(!r.pError && !strcmp(r.Format, "M.K.") && r.nChannels == 4, "M.K. module recognized");
		Check(r.nAdded == 3 && r.nMerged == 1 && r.nSkipped == 1, "3 samples, 1 merged, 1 silent skipped");
		Check(Bank.GetSampleCount() == 3 && !strcmp(Bank.GetSample(0).Name, "synth: tuned sine") &&
		          !strcmp(Bank.GetSample(1).Name, "synth: noise hit") && !strcmp(Bank.GetSample(2).Name, "synth: #06"),
		      "names \"<module>: <sample>\" (#nn without a name)");
		Check(Bank.GetSample(0).nLoopLength == 2534 && Bank.GetSample(1).nLoopLength == 0 &&
		          Bank.GetSample(2).nFinetune == 3 && Bank.GetSample(2).nVolume == 40,
		      "loop, finetune and volume taken over");
		Check(Bank.GetSample(1).nVolume == 64, "volume 0 (set by Cxx in the song) plays as 64");

		// 15 vzorků (Soundtracker, začátek smyčky v bajtech) a 8 kanálů (FastTracker 8CHN)
		std::vector<TSpec> Old = {{"st loop", Sine(512, 4), 128, 256, 0, 64}};
		const std::vector<uint8_t> Mod15 = BuildMod(Old, 15);
		const CModBank::TResult r15 = Bank.AddModule("old", Mod15.data(), Mod15.size());
		Check(!r15.pError && r15.nAdded == 1 && Bank.GetSample(3).nLoopStart == 128 && Bank.GetSample(3).nLength == 384,
		      "15-sample module, loop start in bytes, end after the loop");
		std::vector<TSpec> Eight = {{"eight", Sine(256, 3), 0, 0, 0, 64}};
		const std::vector<uint8_t> Mod8 = BuildMod(Eight, 31, "8CHN", 8);
		const CModBank::TResult r8 = Bank.AddModule("ft2", Mod8.data(), Mod8.size());
		Check(!r8.pError && r8.nChannels == 8 && r8.nAdded == 1, "8CHN module (patterns 8 channels wide)");

		std::vector<uint8_t> Junk(5000, 0xFF);
		const CModBank::TResult rj = Bank.AddModule("junk", Junk.data(), Junk.size());
		Check(rj.pError != nullptr, "not a MOD -> error");
		Check(CModBank::IsModuleFile("song.MOD") && CModBank::IsModuleFile("mod.Song") && !CModBank::IsModuleFile("x.xm"),
		      "file names *.mod and mod.*");
		char Name[9];
		CModBank::ModuleName("mod.space_debris", Name, sizeof(Name));
		Check(!strcmp(Name, "space_de"), "module name shortened to 8 chars");
		Check(Bank.GetSampleCount() == 5 && Bank.GetModuleCount() == 3, "bank: 5 samples of 3 modules");
	}

	// -------------------------------------------------------------------------
	printf("Part 2: tuning and loops\n");
	{
		CPaulaCore Core(Rate);
		Core.SetBank(&Bank);
		Core.ShortMessage(Msg(0x90, 69, 127)); // A4, sample 0
		std::vector<float> Out = Render(Core, Rate * 2);
		const double nA4 = Frequency(std::vector<float>(Out.begin() + Rate, Out.end()), 0);
		const unsigned nPeriod = Core.GetVoicePeriod(0);
		printf("  A4: period %u, %.2f Hz (ideal 440.00, period rounding)\n", nPeriod, nA4);
		Check(nPeriod == 254 && fabs(nA4 - 440.0) < 2.5, "A4 = 440 Hz +-2.5 (period 254)");
		Check(Rms(Out, Rate * 19 / 10, Rate * 2) > 0.05, "looped sample still plays after 2 s");
		Check(Core.GetActiveVoices() == 1, "1 voice active");
		Core.ShortMessage(Msg(0x80, 69));
		Out = Render(Core, Rate / 10);
		Check(Core.GetActiveVoices() == 0 && Rms(Out, Rate / 20) < 1e-3, "note off stops the voice (Paula has no envelope)");

		Core.ShortMessage(Msg(0x90, 57, 127)); // A3
		Out = Render(Core, Rate);
		const double nA3 = Frequency(Out, 0);
		printf("  A3: period %u, %.2f Hz\n", Core.GetVoicePeriod(0), nA3);
		Check(fabs(nA3 * 2.0 / nA4 - 1.0) < 0.005, "octave = 2x frequency (+-0.5 %)");
		Core.ShortMessage(Msg(0xE0, 0, 127)); // bend +2 půltóny
		Render(Core, 64);
		// 0x3F80 - 8192 = +8064 z 8192 = +1,97 půltónu (rozsah 2)
		Check(Core.GetVoicePeriod(0) == static_cast<unsigned>(lround(428.0 * pow(2.0, -(57 - 60 + 2.0 * 8064 / 8192) / 12.0))),
		      "pitch bend up (range 2 semitones) changes the period");
		Core.ShortMessage(Msg(0xE0, 0, 64));
		Core.ShortMessage(Msg(0x80, 57));

		// Finetune +3 (vzorek 2): perioda 428 × 2^(-3/96) na C4
		Core.ShortMessage(Msg(0xC0, 2));
		Core.ShortMessage(Msg(0x90, 60, 100));
		Render(Core, 64);
		Check(Core.GetVoicePeriod(0) == static_cast<unsigned>(lround(428.0 * pow(2.0, -3.0 / 96.0))), "finetune +3 -> period 419");
		Core.ShortMessage(Msg(0x80, 60));

		// Bez smyčky: šum 4800 B při periodě 428 = 0,58 s, pak ticho a volný hlas
		Core.ShortMessage(Msg(0xC0, 1));
		Core.ShortMessage(Msg(0x90, 60, 127));
		Out = Render(Core, Rate);
		const double nTime = 4800.0 * 428 / CPaulaChip::PalClock;
		printf("  one-shot: %.3f s expected, RMS before %.3f, after %.5f\n", nTime, Rms(Out, 0, Rate / 2),
		       Rms(Out, static_cast<size_t>((nTime + 0.02) * Rate)));
		Check(Rms(Out, 0, Rate / 2) > 0.05 && Rms(Out, static_cast<size_t>((nTime + 0.02) * Rate)) < 1e-3,
		      "one-shot sample ends at its length (silence after)");
		Check(Core.GetActiveVoices() == 0, "one-shot voice freed while key still held");
	}

	// -------------------------------------------------------------------------
	printf("Part 3: voices, drums, filter\n");
	{
		CPaulaCore Core(Rate);
		Core.SetBank(&Bank);
		const uint8_t Notes[5] = {60, 62, 64, 65, 67};
		for (unsigned i = 0; i < 4; ++i)
		{
			Core.ShortMessage(Msg(0x90, Notes[i], 100));
			Render(Core, 480);
		}
		Check(Core.GetActiveVoices() == 4 && Core.GetVoices() == 4, "4 voices (one Paula)");
		Core.ShortMessage(Msg(0x90, Notes[4], 100));
		Render(Core, 64);
		const unsigned nExpected = static_cast<unsigned>(lround(428.0 * pow(2.0, -(67 - 60) / 12.0)));
		Check(Core.GetActiveVoices() == 4 && Core.GetVoicePeriod(0) == nExpected, "5th note steals the oldest voice (0)");
		float nPeak = 0.0f;
		std::vector<float> Out = Render(Core, Rate);
		Check(Finite(Out, nPeak) && nPeak <= 1.0f, "4 voices: no NaN, peak <= 1.0");
		printf("  4 voices peak %.3f RMS %.3f\n", nPeak, Rms(Out));
		Core.AllSoundOff();

		// Strana podle CC 10: vpravo = kanály 1 a 2, vlevo = 0 a 3
		CPaulaCore Side(Rate);
		Side.SetBank(&Bank);
		Side.ShortMessage(Msg(0xB0, 10, 127));
		Side.ShortMessage(Msg(0x90, 60, 100));
		Side.ShortMessage(Msg(0x90, 64, 100));
		Out = Render(Side, Rate / 10);
		Check(Side.GetVoicePeriod(1) && Side.GetVoicePeriod(2) && !Side.GetVoicePeriod(0) && Rms(Out) > 0.0 &&
		          Out[2 * 4000] == 0.0f && Out[2 * 4000 + 1] != 0.0f,
		      "CC 10 = 127 -> right channels 1+2 only");

		// 16 hlasů = 4 čipy
		CPaulaCore Big(Rate);
		Big.SetBank(&Bank);
		Big.SetChips(4);
		for (unsigned i = 0; i < 16; ++i)
			Big.ShortMessage(Msg(0x90 | (i & 7), static_cast<uint8_t>(48 + i), 100));
		const auto t0 = std::chrono::steady_clock::now();
		Out = Render(Big, Rate * 10);
		const double nSeconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
		Check(Big.GetActiveVoices() == 16 && Big.GetVoices() == 16, "16 voices (4 chips)");
		Check(Finite(Out, nPeak), "16 voices: no NaN");
		printf("  16 voices: peak %.3f (limiter of the engine above 0.75), render %.1f %% of real time\n", nPeak,
		       100.0 * nSeconds / 10.0);

		// Bicí: kanál 10 nota 36 = vzorek programu (0), 37 = vzorek 1 (šum bez smyčky)
		CPaulaCore Drums(Rate);
		Drums.SetBank(&Bank);
		Drums.ShortMessage(Msg(0x99, 37, 127));
		Drums.ShortMessage(Msg(0x89, 37));
		Out = Render(Drums, Rate / 4);
		Check(Drums.GetActiveVoices() == 1 && Rms(Out, Rate / 5) > 0.05, "drum one-shot plays on after note off");
		Check(Drums.GetVoicePeriod(0) == 428, "drums play at the sample's own rate (period 428)");
		Drums.ShortMessage(Msg(0x99, 35, 127)); // pod 36 nic
		Drums.ShortMessage(Msg(0x99, 36 + 60, 127)); // za koncem banky nic
		Render(Drums, 64);
		Check(Drums.GetActiveVoices() == 1, "drum keys outside the bank are silent");

		// Bank select: banka 1 program 0 = vzorek 128 (neexistuje)
		Drums.ShortMessage(Msg(0xB0, 0, 1));
		Drums.ShortMessage(Msg(0xC0, 0));
		Check(Drums.GetChannelSample(0) == 128, "bank select 1 + program 0 = sample 128");

		// Filtr LED: vysoký tón (sinus 4 bajty na periodu, perioda 124 = 7,15 kHz) se zeslabí
		CModBank HighBank;
		const std::vector<uint8_t> HighMod = BuildMod({{"high", Sine(16, 4), 0, 16, 0, 64}});
		HighBank.AddModule("high", HighMod.data(), HighMod.size());
		CPaulaCore Led(Rate);
		Led.SetBank(&HighBank);
		Led.ShortMessage(Msg(0x90, 96, 127));
		const double nOff = Rms(Render(Led, Rate / 2), Rate / 4);
		Led.ShortMessage(Msg(0xB0, CPaulaCore::LedFilterCC, 127));
		const double nOn = Rms(Render(Led, Rate / 2), Rate / 4);
		printf("  LED filter: period %u, RMS off %.4f on %.4f (%.1f dB)\n", Led.GetVoicePeriod(0), nOff, nOn,
		       20.0 * log10(nOn / nOff));
		Check(Led.GetLedFilter() && nOn < nOff * 0.8, "CC 80 = 127 switches the LED filter on (quieter highs)");

		// GM reset vrátí programy
		const uint8_t GmReset[] = {0xF0, 0x7E, 0x7F, 0x09, 0x01, 0xF7};
		Drums.SysEx(GmReset, sizeof(GmReset));
		Check(Drums.GetChannelSample(0) == 0 && Drums.GetActiveVoices() == 0, "GM reset: programs and voices reset");
	}

	// -------------------------------------------------------------------------
	if (!ModDir.empty())
	{
		printf("Part 4: MOD folder %s\n", ModDir.c_str());
		CModBank Real;
		std::vector<std::string> Files;
		if (DIR* pDir = opendir(ModDir.c_str()))
		{
			while (dirent* pEntry = readdir(pDir))
				if (CModBank::IsModuleFile(pEntry->d_name))
					Files.push_back(pEntry->d_name);
			closedir(pDir);
		}
		std::sort(Files.begin(), Files.end());
		unsigned nModules = 0;
		for (const std::string& File : Files)
		{
			FILE* f = fopen((ModDir + "/" + File).c_str(), "rb");
			if (!f)
				continue;
			std::vector<uint8_t> Data;
			uint8_t Buffer[65536];
			size_t n;
			while ((n = fread(Buffer, 1, sizeof(Buffer), f)) > 0)
				Data.insert(Data.end(), Buffer, Buffer + n);
			fclose(f);
			char Name[9];
			CModBank::ModuleName(File.c_str(), Name, sizeof(Name));
			const CModBank::TResult r = Real.AddModule(Name, Data.data(), Data.size());
			printf("  %-20s %s\n", File.c_str(), r.pError ? r.pError : "");
			if (!r.pError)
			{
				printf("    %s %u ch: %u samples, %u merged, %u skipped\n", r.Format, r.nChannels, r.nAdded, r.nMerged,
				       r.nSkipped);
				++nModules;
			}
		}
		printf("  total: %u modules, %zu samples, %u KB RAM\n", Real.GetModuleCount(), Real.GetSampleCount(),
		       Real.GetRamSize() >> 10);
		for (size_t i = 0; i < Real.GetSampleCount(); ++i)
		{
			const CModBank::TSample& s = Real.GetSample(i);
			printf("    %3zu %-32s %6u B loop %6u+%-6u ft %+d vol %u\n", i + 1, s.Name, s.nLength, s.nLoopStart,
			       s.nLoopLength, s.nFinetune, s.nVolume);
		}
		Check(nModules == Files.size() && nModules > 0 && Real.GetSampleCount() > 0, "all modules of the folder loaded");

		// Ukázka: každý vzorek 0,4 s na C4 (bicí cestou kanálu 10 = nativní výška)
		CPaulaCore Core(Rate);
		Core.SetBank(&Real);
		std::vector<float> Demo;
		for (size_t i = 0; i < Real.GetSampleCount(); ++i)
		{
			Core.ShortMessage(Msg(0xB0, 0, static_cast<uint8_t>(i / 128)));
			Core.ShortMessage(Msg(0xC0, static_cast<uint8_t>(i % 128)));
			Core.ShortMessage(Msg(0x90, 60, 100));
			const std::vector<float> Part = Render(Core, Rate * 2 / 5);
			Core.ShortMessage(Msg(0x80, 60));
			Demo.insert(Demo.end(), Part.begin(), Part.end());
		}
		float nPeak = 0.0f;
		Check(Finite(Demo, nPeak), "demo: no NaN");
		printf("  demo: %zu samples, peak %.3f, RMS %.4f\n", Real.GetSampleCount(), nPeak, Rms(Demo));
		WriteWav(OutDir + "/paula_demo.wav", Demo);
	}

	printf("%s (%d errors)\n", g_nErrors ? "FAILED" : "PASSED", g_nErrors);
	return g_nErrors ? 1 : 0;
}
