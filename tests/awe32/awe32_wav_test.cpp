//
// awe32_wav_test.cpp
//
// Host test enginu AWE32 (CAwe32Core + CSf2Bank + EMU8000 z 86Boxu) bez Circle.
//
//   awe32_wav_test <rom_dir> <bank_dir> <out_dir>
//
// 1. Syntetický SoundFont se vzorky v RAM čipu (sinus se smyčkou, A4 = 440 Hz):
//    signál nenulový, bez NaN a přebuzení, kmitočet 440 Hz, po uvolnění ticho
//    a volné hlasy; 32 hlasů najednou (měření času renderu).
// 2. Syntetická ROM (pila na adrese 0x1000) + SoundFont se vzorkem typu ROM.
// 3. Skutečná ROM <rom_dir>/AWE32.RAW (není v gitu): načtení a podpis, s bankou
//    ROM (*.sf2 v <rom_dir>) ukázka do WAV.
// 4. Skutečná banka <bank_dir>/Creative_1mgm.sf2 (GM banka AWE32 s vlastními
//    vzorky): ukázka do WAV, ladění A4 (flétna), zátěž 32 hlasů.
//
// Návratový kód: 0 = vše proběhlo, 2 = chybí ROM (proběhly ostatní části),
// 1 = chyba.
//

#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#include "synth/awe32/awe32core.h"
#include "synth/awe32/sf2bank.h"

namespace
{
	constexpr unsigned SampleRate = 48000;
	int g_nFailures = 0;

	void Check(bool bOk, const char* pWhat)
	{
		std::printf("  %s %s\n", bOk ? "OK  " : "FAIL", pWhat);
		if (!bOk)
			++g_nFailures;
	}

	// --- Stavba SoundFontu v paměti ---------------------------------------

	struct TBytes : std::vector<uint8_t>
	{
		void U8(unsigned n) { push_back(static_cast<uint8_t>(n)); }
		void U16(unsigned n) { U8(n); U8(n >> 8); }
		void U32(uint32_t n) { U16(n & 0xFFFF); U16(n >> 16); }
		void Id(const char* p) { insert(end(), p, p + 4); }
		void Name(const char* p, size_t n)
		{
			for (size_t i = 0; i < n; ++i)
				U8(i < std::strlen(p) ? p[i] : 0);
		}
		void Append(const TBytes& Other) { insert(end(), Other.begin(), Other.end()); }
	};

	TBytes Chunk(const char* pId, const TBytes& Data)
	{
		TBytes Out;
		Out.Id(pId);
		Out.U32(static_cast<uint32_t>(Data.size()));
		Out.Append(Data);
		if (Data.size() & 1)
			Out.U8(0);
		return Out;
	}

	TBytes List(const char* pType, const std::vector<TBytes>& Chunks)
	{
		TBytes Data;
		Data.Id(pType);
		for (const TBytes& C : Chunks)
			Data.Append(C);
		return Chunk("LIST", Data);
	}

	struct TSampleDef
	{
		uint32_t nStart, nEnd, nLoopStart, nLoopEnd, nRate;
		uint8_t nRoot;
		bool bRom;
	};

	// Jeden preset (banka 0, program 0) s jedním nástrojem a jedním vzorkem;
	// vzorek ve smpl (pSamples) nebo v ROM
	std::vector<uint8_t> BuildSf2(const TSampleDef& S, const std::vector<int16_t>& Samples, unsigned nProgram = 0)
	{
		TBytes Info, Ifil, Inam;
		Ifil.U16(2);
		Ifil.U16(1);
		Inam.Name("ACRSynth test", 14);
		const TBytes InfoList = List("INFO", {Chunk("ifil", Ifil), Chunk("INAM", Inam)});

		TBytes Smpl;
		for (int16_t n : Samples)
			Smpl.U16(static_cast<uint16_t>(n));
		const TBytes SdtaList = List("sdta", {Chunk("smpl", Smpl)});

		TBytes Phdr, Pbag, Pmod, Pgen, Inst, Ibag, Imod, Igen, Shdr;
		auto PresetHeader = [&](const char* pName, unsigned nProg, unsigned nBank, unsigned nBag) {
			Phdr.Name(pName, 20);
			Phdr.U16(nProg);
			Phdr.U16(nBank);
			Phdr.U16(nBag);
			Phdr.U32(0);
			Phdr.U32(0);
			Phdr.U32(0);
		};
		PresetHeader("Test", nProgram, 0, 0);
		PresetHeader("EOP", 0, 0, 1);
		Pbag.U16(0), Pbag.U16(0); // zóna 0: generátor 0
		Pbag.U16(1), Pbag.U16(0); // konec
		Pmod.Name("", 10);
		Pgen.U16(41), Pgen.U16(0); // instrument 0
		Pgen.U16(0), Pgen.U16(0);  // konec

		Inst.Name("TestInst", 20), Inst.U16(0);
		Inst.Name("EOI", 20), Inst.U16(1);
		Ibag.U16(0), Ibag.U16(0);
		Ibag.U16(4), Ibag.U16(0);
		Imod.Name("", 10);
		Igen.U16(54), Igen.U16(1);       // sampleModes: smyčka
		Igen.U16(34), Igen.U16(-7973 & 0xFFFF); // náběh 10 ms
		Igen.U16(38), Igen.U16(-7973 & 0xFFFF); // uvolnění 10 ms
		Igen.U16(53), Igen.U16(0);       // sampleID 0
		Igen.U16(0), Igen.U16(0);

		Shdr.Name("TestSample", 20);
		Shdr.U32(S.nStart), Shdr.U32(S.nEnd), Shdr.U32(S.nLoopStart), Shdr.U32(S.nLoopEnd), Shdr.U32(S.nRate);
		Shdr.U8(S.nRoot), Shdr.U8(0), Shdr.U16(0), Shdr.U16(S.bRom ? 0x8001 : 1);
		Shdr.Name("EOS", 20);
		Shdr.U32(0), Shdr.U32(0), Shdr.U32(0), Shdr.U32(0), Shdr.U32(0);
		Shdr.U8(0), Shdr.U8(0), Shdr.U16(0), Shdr.U16(0);

		const TBytes PdtaList = List("pdta", {Chunk("phdr", Phdr), Chunk("pbag", Pbag), Chunk("pmod", Pmod),
		                                      Chunk("pgen", Pgen), Chunk("inst", Inst), Chunk("ibag", Ibag),
		                                      Chunk("imod", Imod), Chunk("igen", Igen), Chunk("shdr", Shdr)});
		TBytes Body;
		Body.Id("sfbk");
		Body.Append(InfoList);
		Body.Append(SdtaList);
		Body.Append(PdtaList);
		return Chunk("RIFF", Body);
	}

	// --- Analýza ------------------------------------------------------------

	struct TStats
	{
		double nPeak = 0, nRms = 0;
		bool bFinite = true;
	};

	TStats Analyze(const std::vector<float>& Buffer, size_t nFrom = 0, size_t nTo = SIZE_MAX)
	{
		TStats S;
		nTo = std::min(nTo, Buffer.size() / 2);
		double nSum = 0;
		for (size_t i = nFrom * 2; i < nTo * 2; ++i)
		{
			const float n = Buffer[i];
			if (!std::isfinite(n))
				S.bFinite = false;
			S.nPeak = std::max(S.nPeak, static_cast<double>(std::fabs(n)));
			nSum += static_cast<double>(n) * n;
		}
		S.nRms = nTo > nFrom ? std::sqrt(nSum / ((nTo - nFrom) * 2)) : 0;
		return S;
	}

	// Kmitočet levého kanálu z průchodů nulou (nahoru), lineární interpolace
	double Frequency(const std::vector<float>& Buffer, size_t nFrom, size_t nTo)
	{
		double nFirst = -1, nLast = -1;
		unsigned nCount = 0;
		for (size_t i = nFrom + 1; i < nTo; ++i)
		{
			const float a = Buffer[(i - 1) * 2], b = Buffer[i * 2];
			if (a < 0 && b >= 0)
			{
				const double t = (i - 1) + a / (a - b);
				if (nFirst < 0)
					nFirst = t;
				else
					++nCount;
				nLast = t;
			}
		}
		return nCount ? nCount * SampleRate / (nLast - nFirst) : 0;
	}

	// Kmitočet autokorelací (pro vzorky s alikvotami), hledá periodu v rozsahu
	double FrequencyAcf(const std::vector<float>& Buffer, size_t nFrom, size_t nLen, double nMinHz, double nMaxHz)
	{
		const size_t nMinLag = static_cast<size_t>(SampleRate / nMaxHz), nMaxLag = static_cast<size_t>(SampleRate / nMinHz);
		std::vector<double> Acf(nMaxLag + 2, 0.0);
		for (size_t nLag = nMinLag - 1; nLag <= nMaxLag + 1; ++nLag)
			for (size_t i = 0; i < nLen; ++i)
				Acf[nLag] += static_cast<double>(Buffer[(nFrom + i) * 2]) * Buffer[(nFrom + i + nLag) * 2];
		size_t nBest = nMinLag;
		for (size_t nLag = nMinLag; nLag <= nMaxLag; ++nLag)
			if (Acf[nLag] > Acf[nBest])
				nBest = nLag;
		// Parabolická interpolace vrcholu
		const double a = Acf[nBest - 1], b = Acf[nBest], c = Acf[nBest + 1];
		const double nDenominator = a - 2 * b + c;
		const double nOffset = nDenominator != 0 ? 0.5 * (a - c) / nDenominator : 0;
		return SampleRate / (nBest + nOffset);
	}

	void WriteWav(const std::string& Path, const std::vector<float>& Buffer)
	{
		FILE* pFile = std::fopen(Path.c_str(), "wb");
		if (!pFile)
		{
			std::printf("  cannot write %s\n", Path.c_str());
			return;
		}
		const uint32_t nData = static_cast<uint32_t>(Buffer.size() * 2);
		TBytes Header;
		Header.Id("RIFF"), Header.U32(36 + nData), Header.Id("WAVE");
		Header.Id("fmt "), Header.U32(16), Header.U16(1), Header.U16(2), Header.U32(SampleRate),
			Header.U32(SampleRate * 4), Header.U16(4), Header.U16(16);
		Header.Id("data"), Header.U32(nData);
		std::fwrite(Header.data(), 1, Header.size(), pFile);
		for (float n : Buffer)
		{
			const long nValue = std::lround(std::max(-1.0f, std::min(1.0f, n)) * 32767.0f);
			const int16_t nSample = static_cast<int16_t>(nValue);
			std::fwrite(&nSample, 2, 1, pFile);
		}
		std::fclose(pFile);
		std::printf("  wrote %s\n", Path.c_str());
	}

	std::vector<uint8_t> ReadFile(const std::string& Path)
	{
		std::vector<uint8_t> Data;
		FILE* pFile = std::fopen(Path.c_str(), "rb");
		if (!pFile)
			return Data;
		std::fseek(pFile, 0, SEEK_END);
		const long nSize = std::ftell(pFile);
		std::fseek(pFile, 0, SEEK_SET);
		if (nSize > 0)
		{
			Data.resize(static_cast<size_t>(nSize));
			if (std::fread(Data.data(), 1, Data.size(), pFile) != Data.size())
				Data.clear();
		}
		std::fclose(pFile);
		return Data;
	}

	void Render(CAwe32Core& Core, std::vector<float>& Out, double nSeconds)
	{
		const size_t nFrames = static_cast<size_t>(nSeconds * SampleRate);
		const size_t nOld = Out.size();
		Out.resize(nOld + nFrames * 2);
		// Po blocích jako v enginu (256 snímků)
		for (size_t i = 0; i < nFrames; i += 256)
			Core.Render(Out.data() + nOld + i * 2, std::min<size_t>(256, nFrames - i));
	}

	inline uint32_t Msg(unsigned nStatus, unsigned nData1, unsigned nData2 = 0)
	{
		return nStatus | (nData1 << 8) | (nData2 << 16);
	}

	// Sinus: perioda 100 vzorků při 44 000 Hz = 440 Hz; smyčka přesně přes periody
	std::vector<int16_t> SineSamples()
	{
		std::vector<int16_t> Samples(1000 + 46, 0);
		for (size_t i = 0; i < 1000; ++i)
			Samples[i] = static_cast<int16_t>(std::lround(16000.0 * std::sin(2 * M_PI * i / 100.0)));
		return Samples;
	}

	// --- Testy --------------------------------------------------------------

	void TestRam(const std::string& OutDir)
	{
		std::printf("RAM SoundFont (synthetic sine, A4):\n");
		const std::vector<int16_t> Samples = SineSamples();
		const std::vector<uint8_t> File = BuildSf2({0, 1000, 500, 1000, 44000, 69, false}, Samples);
		CSf2Bank Bank;
		const char* pError = Bank.Load(File.data(), File.size());
		Check(!pError, pError ? pError : "SF2 parsed");
		if (pError)
			return;
		Check(Bank.UsesRam() && !Bank.UsesRom(), "bank uses RAM samples only");

		CAwe32Core Core(SampleRate);
		pError = Core.SetBank(&Bank);
		Check(!pError, pError ? pError : "bank loaded into chip RAM");
		if (pError)
			return;
		std::printf("  chip RAM %u kB\n", Core.GetRamKB());

		std::vector<float> Out;
		Render(Core, Out, 0.1);
		Check(Analyze(Out).nPeak == 0.0, "silence before note");

		// Bez reverbu a chorusu, aby se měřil čistý tón
		Core.ShortMessage(Msg(0xB0, 91, 0));
		Core.ShortMessage(Msg(0xB0, 93, 0));
		Core.ShortMessage(Msg(0x90, 69, 127));
		const size_t nNoteStart = Out.size() / 2;
		Render(Core, Out, 1.0);
		Check(Core.GetActiveVoices() == 1, "one voice active");
		const TStats Note = Analyze(Out, nNoteStart + SampleRate / 10, nNoteStart + SampleRate);
		std::printf("  peak %.3f rms %.3f\n", Note.nPeak, Note.nRms);
		Check(Note.bFinite, "no NaN/Inf");
		Check(Note.nRms > 0.05, "signal present");
		Check(Note.nPeak < 0.99, "no clipping");
		const double nHz = Frequency(Out, nNoteStart + SampleRate / 10, nNoteStart + SampleRate);
		std::printf("  frequency %.3f Hz\n", nHz);
		Check(std::fabs(nHz - 440.0) < 0.5, "A4 = 440 Hz (+-0.5)");

		// Pitch bend +2 půltóny = 493,88 Hz
		Core.ShortMessage(Msg(0xE0, 0x7F, 0x7F));
		const size_t nBendStart = Out.size() / 2;
		Render(Core, Out, 0.5);
		const double nBendHz = Frequency(Out, nBendStart + SampleRate / 10, nBendStart + SampleRate / 2);
		std::printf("  bend +2 st: %.3f Hz\n", nBendHz);
		Check(std::fabs(nBendHz - 493.88 * 8191.0 / 8192.0) < 1.5, "pitch bend +2 semitones");
		Core.ShortMessage(Msg(0xE0, 0x00, 0x40));

		// CC 7 = 0 ztiší, CC 7 = 100 vrátí
		Core.ShortMessage(Msg(0x90, 69, 0));
		const size_t nReleaseStart = Out.size() / 2;
		Render(Core, Out, 0.5);
		const TStats Tail = Analyze(Out, nReleaseStart + SampleRate / 4);
		Check(Tail.nPeak < 1e-4, "silence after release");
		Check(Core.GetActiveVoices() == 0, "voice freed after release");

		// 32 hlasů najednou (různé noty, s efekty) a 33. nota (krádež)
		Core.ShortMessage(Msg(0xB0, 91, 64));
		Core.ShortMessage(Msg(0xB0, 93, 64));
		for (unsigned i = 0; i < 33; ++i)
			Core.ShortMessage(Msg(0x90 | (i & 7), 40 + i, 80));
		const auto Begin = std::chrono::steady_clock::now();
		const size_t nPolyStart = Out.size() / 2;
		Render(Core, Out, 2.0);
		const double nSeconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - Begin).count();
		Check(Core.GetActiveVoices() == 32, "32 voices active (33rd stole one)");
		const TStats Poly = Analyze(Out, nPolyStart);
		std::printf("  32 voices: peak %.3f, render %.1f%% of real time (x86 host)\n", Poly.nPeak, nSeconds / 2.0 * 100);
		Check(Poly.bFinite && Poly.nRms > 0.01, "32 voices: signal, no NaN");
		Core.ShortMessage(Msg(0xFF, 0));
		Render(Core, Out, 0.5);
		Check(Core.GetActiveVoices() == 0, "reset stops all voices");
		WriteWav(OutDir + "/awe32_ram_sine.wav", Out);
	}

	void TestSyntheticRom(const std::string& OutDir)
	{
		std::printf("ROM sample (synthetic 1 MB ROM, saw):\n");
		std::vector<uint8_t> Rom(CAwe32Core::RomSize, 0);
		// Pila s periodou 100 slov na adrese 0x1000 (smyčka 0x1000..0x1000+1000)
		for (unsigned i = 0; i < 1000; ++i)
		{
			const int16_t n = static_cast<int16_t>((i % 100) * 300 - 15000);
			Rom[(0x1000 + i) * 2] = static_cast<uint8_t>(n & 0xFF);
			Rom[(0x1000 + i) * 2 + 1] = static_cast<uint8_t>((n >> 8) & 0xFF);
		}
		const std::vector<uint8_t> File = BuildSf2({0x1000, 0x1000 + 1000, 0x1000, 0x1000 + 1000, 44000, 69, true}, {});
		CSf2Bank Bank;
		const char* pError = Bank.Load(File.data(), File.size());
		Check(!pError, pError ? pError : "ROM SF2 parsed");
		if (pError)
			return;
		Check(Bank.UsesRom() && !Bank.UsesRam(), "bank uses ROM samples only");

		CAwe32Core Core(SampleRate);
		pError = Core.SetBank(&Bank);
		Check(pError != nullptr, "ROM bank without ROM is refused");
		Check(Core.SetRom(Rom.data(), Rom.size()), "ROM accepted");
		pError = Core.SetBank(&Bank);
		Check(!pError, pError ? pError : "ROM bank loaded");
		if (pError)
			return;
		Check(Core.GetRamKB() == 0, "no chip RAM needed");

		std::vector<float> Out;
		Core.ShortMessage(Msg(0xB0, 91, 0));
		Core.ShortMessage(Msg(0x90, 69, 127));
		Render(Core, Out, 1.0);
		const TStats Note = Analyze(Out, SampleRate / 10);
		std::printf("  peak %.3f rms %.3f\n", Note.nPeak, Note.nRms);
		Check(Note.bFinite && Note.nRms > 0.05 && Note.nPeak < 0.99, "signal, no NaN, no clipping");
		const double nHz = FrequencyAcf(Out, SampleRate / 10, 8192, 200, 1000);
		std::printf("  frequency %.3f Hz\n", nHz);
		Check(std::fabs(nHz - 440.0) < 1.0, "ROM saw A4 = 440 Hz (+-1)");
		WriteWav(OutDir + "/awe32_rom_saw.wav", Out);
	}

	// Ukázka GM: akordy, melodie, bicí
	void PlayDemo(CAwe32Core& Core, std::vector<float>& Out)
	{
		Core.ShortMessage(Msg(0xC0, 0));    // klavír
		Core.ShortMessage(Msg(0xC1, 48));   // smyčce
		Core.ShortMessage(Msg(0xC2, 73));   // flétna
		Core.ShortMessage(Msg(0xC3, 33));   // baskytara
		const unsigned Chords[4][3] = {{60, 64, 67}, {57, 60, 64}, {53, 57, 60}, {55, 59, 62}};
		const unsigned Melody[8] = {76, 74, 72, 74, 76, 76, 76, 79};
		for (unsigned nBar = 0; nBar < 4; ++nBar)
		{
			for (unsigned n : Chords[nBar])
			{
				Core.ShortMessage(Msg(0x90, n, 90));
				Core.ShortMessage(Msg(0x91, n - 12, 70));
			}
			Core.ShortMessage(Msg(0x93, Chords[nBar][0] - 24, 100));
			for (unsigned nBeat = 0; nBeat < 4; ++nBeat)
			{
				Core.ShortMessage(Msg(0x99, nBeat & 1 ? 38 : 36, 110));
				Core.ShortMessage(Msg(0x99, 42, 80));
				const unsigned nNote = Melody[(nBar * 4 + nBeat) & 7];
				Core.ShortMessage(Msg(0x92, nNote, 100));
				Render(Core, Out, 0.25);
				Core.ShortMessage(Msg(0x92, nNote, 0));
				Core.ShortMessage(Msg(0x99, 42, 0));
				Core.ShortMessage(Msg(0x99, nBeat & 1 ? 38 : 36, 0));
				Render(Core, Out, 0.25);
			}
			for (unsigned n : Chords[nBar])
			{
				Core.ShortMessage(Msg(0x80, n, 0));
				Core.ShortMessage(Msg(0x81, n - 12, 0));
			}
			Core.ShortMessage(Msg(0x83, Chords[nBar][0] - 24, 0));
		}
		Core.ShortMessage(Msg(0x99, 49, 110)); // činel
		Core.ShortMessage(Msg(0x90, 60, 90));
		Core.ShortMessage(Msg(0x90, 72, 90));
		Render(Core, Out, 1.0);
		Core.ShortMessage(Msg(0xB0, 123, 0));
		Core.ShortMessage(Msg(0xB9, 123, 0));
		// Doznívání (dlouhé uvolnění činelu a smyčců): nejvýš 8 s
		for (unsigned i = 0; i < 16 && Core.GetActiveVoices(); ++i)
		{
			std::printf("  release tail %.1f s: %u voices\n", i * 0.5, Core.GetActiveVoices());
			Render(Core, Out, 0.5);
		}
	}

	void TestGmBank(const std::string& Path, const std::string& OutDir, const char* pWavName, CAwe32Core& Core)
	{
		const std::vector<uint8_t> File = ReadFile(Path);
		CSf2Bank Bank;
		const char* pError = Bank.Load(File.data(), File.size());
		Check(!pError, pError ? pError : "bank parsed");
		if (pError)
			return;
		std::printf("  \"%s\": %zu presets, %zu samples, RAM %s, ROM %s\n", Bank.GetName(), Bank.GetPresetCount(),
		            Bank.GetSampleCount(), Bank.UsesRam() ? "yes" : "no", Bank.UsesRom() ? "yes" : "no");
		pError = Core.SetBank(&Bank);
		Check(!pError, pError ? pError : "bank loaded into chip");
		if (pError)
			return;
		std::printf("  chip RAM %u kB\n", Core.GetRamKB());

		std::vector<float> Out;
		PlayDemo(Core, Out);
		const TStats Demo = Analyze(Out);
		std::printf("  demo: peak %.3f rms %.3f\n", Demo.nPeak, Demo.nRms);
		Check(Demo.bFinite, "demo: no NaN/Inf");
		Check(Demo.nRms > 0.01, "demo: signal present");
		Check(Demo.nPeak < 1.0, "demo: no clipping");
		Check(Core.GetActiveVoices() == 0, "demo: all voices freed at the end");
		WriteWav(OutDir + "/" + pWavName, Out);

		// Ladění: flétna A4 (bez efektů)
		std::vector<float> Tune;
		Core.ShortMessage(Msg(0xC4, 73));
		Core.ShortMessage(Msg(0xB4, 91, 0));
		Core.ShortMessage(Msg(0xB4, 93, 0));
		Core.ShortMessage(Msg(0x94, 69, 100));
		Render(Core, Tune, 1.0);
		Core.ShortMessage(Msg(0x84, 69, 0));
		const double nHz = FrequencyAcf(Tune, SampleRate / 2, 8192, 300, 600);
		std::printf("  flute A4: %.2f Hz (%.1f cents)\n", nHz, 1200 * std::log2(nHz / 440.0));
		Check(std::fabs(1200 * std::log2(nHz / 440.0)) < 15, "flute A4 within 15 cents");
		Render(Core, Tune, 1.0);

		// Zátěž: 32 hlasů smyčců se sustainem, 4 s
		Core.ShortMessage(Msg(0xC5, 48));
		for (unsigned i = 0; i < 32; ++i)
			Core.ShortMessage(Msg(0x95, 36 + i * 2, 100));
		std::vector<float> Load;
		const auto Begin = std::chrono::steady_clock::now();
		Render(Core, Load, 4.0);
		const double nSeconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - Begin).count();
		std::printf("  32 voices strings: %u active, render %.1f%% of real time (x86 host)\n", Core.GetActiveVoices(),
		            nSeconds / 4.0 * 100);
		Check(Analyze(Load).bFinite, "32 voices: no NaN/Inf");
		Core.ShortMessage(Msg(0xB5, 120, 0));
	}

	bool HasExtension(const std::string& Name, const char* pExt)
	{
		const size_t n = std::strlen(pExt);
		if (Name.size() < n)
			return false;
		for (size_t i = 0; i < n; ++i)
			if (std::tolower(static_cast<unsigned char>(Name[Name.size() - n + i])) != pExt[i])
				return false;
		return true;
	}
}

#include <dirent.h>

int main(int argc, char** argv)
{
	const std::string RomDir = argc > 1 ? argv[1] : "/roms";
	const std::string BankDir = argc > 2 ? argv[2] : "/banks";
	const std::string OutDir = argc > 3 ? argv[3] : ".";

	TestRam(OutDir);
	TestSyntheticRom(OutDir);

	bool bRom = false;
	std::printf("Real ROM %s/AWE32.RAW:\n", RomDir.c_str());
	const std::vector<uint8_t> Rom = ReadFile(RomDir + "/AWE32.RAW");
	if (Rom.empty())
		std::printf("  not found (skipped; put AWE32.RAW into archive/roms/awe32)\n");
	else
	{
		bRom = true;
		CAwe32Core Core(SampleRate);
		Check(Core.SetRom(Rom.data(), Rom.size()), "AWE32.RAW accepted (1 MB)");
		// ROM bank (SoundFont with ROM samples) next to the ROM
		if (DIR* pDir = opendir(RomDir.c_str()))
		{
			while (dirent* pEntry = readdir(pDir))
			{
				const std::string Name = pEntry->d_name;
				if (!HasExtension(Name, ".sf2"))
					continue;
				std::printf("  ROM bank %s:\n", Name.c_str());
				TestGmBank(RomDir + "/" + Name, OutDir, ("awe32_rom_" + Name + ".wav").c_str(), Core);
			}
			closedir(pDir);
		}
	}

	std::printf("GM bank %s/Creative_1mgm.sf2:\n", BankDir.c_str());
	if (ReadFile(BankDir + "/Creative_1mgm.sf2").empty())
		std::printf("  not found (skipped)\n");
	else
	{
		CAwe32Core Core(SampleRate);
		TestGmBank(BankDir + "/Creative_1mgm.sf2", OutDir, "awe32_creative_1mgm_demo.wav", Core);
	}

	std::printf("%s (%d failures)\n", g_nFailures ? "FAILED" : "PASSED", g_nFailures);
	if (g_nFailures)
		return 1;
	return bRom ? 0 : 2;
}
