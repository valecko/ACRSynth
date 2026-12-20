// Host test enginu D-50 (CD50Core + PicoFaceD5, bez Circle).
//
//   d50_wav_test <výstupní složka> [<složka s ROM D-50>]
//
// Část 1: bez ROM – inicializace, 8 vestavěných presetů, syntetické partials
//         (S+S „Soft Pad“): ladění A4 = 440 Hz, oktáva, pitch bend; 16 hlasů a krádež,
//         NaN / přebuzení, zátěž; knoby (cutoff, reverb).
// Část 2: banka SysEx (vygenerovaný bulk dump) – rozbor, kontrolní součty, rozsahy,
//         názvy, bank select + program change, DT1 do dočasné oblasti (přejmenování).
// Část 3: dekodér PCM ROM – falešná ROM zakódovaná do log formátu D-50 se musí
//         dekódovat zpět; PCM partial (preset „Fantasia“) pak hraje.
// Část 4 (jen se složkou ROM): rozpoznání IC29/IC30 podle CRC32, všech 8 presetů
//         a banky *.syx ze složky do d50_demo.wav.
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

#include "synth/d50/d50core.h"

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

	void WriteWav(const std::string& Path, const std::vector<float>& Samples)
	{
		FILE* pFile = fopen(Path.c_str(), "wb");
		if (!pFile)
			return;
		const uint32_t nData = static_cast<uint32_t>(Samples.size() * 2);
		auto Put32 = [&](uint32_t n) { fwrite(&n, 4, 1, pFile); };
		auto Put16 = [&](uint16_t n) { fwrite(&n, 2, 1, pFile); };
		fwrite("RIFF", 1, 4, pFile);
		Put32(36 + nData);
		fwrite("WAVEfmt ", 1, 8, pFile);
		Put32(16);
		Put16(1);
		Put16(2);
		Put32(Rate);
		Put32(Rate * 4);
		Put16(4);
		Put16(16);
		fwrite("data", 1, 4, pFile);
		Put32(nData);
		for (float n : Samples)
		{
			const float c = n > 1.0f ? 1.0f : (n < -1.0f ? -1.0f : n);
			const int16_t s = static_cast<int16_t>(c * 32767.0f);
			fwrite(&s, 2, 1, pFile);
		}
		fclose(pFile);
	}

	std::vector<float> RenderSeconds(CD50Core& Core, float nSeconds)
	{
		std::vector<float> Out(static_cast<size_t>(nSeconds * Rate) * 2);
		const size_t Block = 128;
		for (size_t i = 0; i < Out.size() / 2; i += Block)
		{
			const size_t n = std::min(Block, Out.size() / 2 - i);
			Core.Render(&Out[i * 2], n);
		}
		return Out;
	}

	struct TStats
	{
		float nPeak = 0.0f;
		bool bNaN = false;
	};

	TStats Stats(const std::vector<float>& Samples)
	{
		TStats s;
		for (float n : Samples)
		{
			if (!std::isfinite(n))
				s.bNaN = true;
			else
				s.nPeak = std::max(s.nPeak, std::fabs(n));
		}
		return s;
	}

	// Základní frekvence levého kanálu: autokorelace s parabolickou interpolací
	float Pitch(const std::vector<float>& Samples, float nFrom, float nLength, float nMinHz = 50.0f, float nMaxHz = 2000.0f)
	{
		const size_t nStart = static_cast<size_t>(nFrom * Rate);
		const size_t nCount = static_cast<size_t>(nLength * Rate);
		std::vector<float> x(nCount);
		double nMean = 0;
		for (size_t i = 0; i < nCount; ++i)
			nMean += x[i] = Samples[(nStart + i) * 2];
		nMean /= nCount;
		for (float& n : x)
			n -= static_cast<float>(nMean);
		const int nMinLag = static_cast<int>(Rate / nMaxHz), nMaxLag = static_cast<int>(Rate / nMinHz);
		std::vector<double> r(nMaxLag + 2, 0.0);
		for (int lag = nMinLag - 1; lag <= nMaxLag + 1; ++lag)
		{
			double s = 0;
			for (size_t i = 0; i + lag < nCount; ++i)
				s += static_cast<double>(x[i]) * x[i + lag];
			r[lag] = s / (nCount - lag);
		}
		// Nejkratší perioda, která koreluje skoro jako nejlepší (proti oktávovým chybám)
		double nBest = 0;
		for (int lag = nMinLag; lag <= nMaxLag; ++lag)
			nBest = std::max(nBest, r[lag]);
		int nLag = nMinLag;
		for (int lag = nMinLag; lag <= nMaxLag; ++lag)
			if (r[lag] >= 0.9 * nBest && r[lag] >= r[lag - 1] && r[lag] >= r[lag + 1])
			{
				nLag = lag;
				break;
			}
		const double a = r[nLag - 1], b = r[nLag], c = r[nLag + 1];
		const double d = a - 2 * b + c;
		const double nShift = d != 0 ? 0.5 * (a - c) / d : 0.0;
		return static_cast<float>(Rate / (nLag + nShift));
	}

	uint32_t CC(uint8_t nCC, uint8_t nValue, uint8_t nChannel = 0) { return 0xB0 | nChannel | nCC << 8 | nValue << 16; }
	uint32_t On(uint8_t nNote, uint8_t nVel = 100) { return 0x90 | nNote << 8 | nVel << 16; }
	uint32_t Off(uint8_t nNote) { return 0x80 | nNote << 8; }

	// DT1 zpráva D-50 s kontrolním součtem
	std::vector<uint8_t> Dt1(uint32_t nAddress, const uint8_t* pData, size_t nSize)
	{
		std::vector<uint8_t> m = {0xF0, 0x41, 0x00, 0x14, 0x12, static_cast<uint8_t>((nAddress >> 14) & 0x7F),
		                          static_cast<uint8_t>((nAddress >> 7) & 0x7F), static_cast<uint8_t>(nAddress & 0x7F)};
		unsigned nSum = m[5] + m[6] + m[7];
		for (size_t i = 0; i < nSize; ++i)
		{
			m.push_back(pData[i] & 0x7F);
			nSum += pData[i] & 0x7F;
		}
		m.push_back(static_cast<uint8_t>((128 - nSum % 128) % 128));
		m.push_back(0xF7);
		return m;
	}

	// Kódování názvu do znakové sady D-50
	void PutName(uint8_t* pPatch, const char* pName)
	{
		static const char Chars[] = " ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz1234567890-";
		for (size_t k = 0; k < 18; ++k)
		{
			const char c = k < strlen(pName) ? pName[k] : ' ';
			const char* p = strchr(Chars, c);
			pPatch[6 * 64 + k] = p ? static_cast<uint8_t>(p - Chars) : 0;
		}
	}

	// Bulk dump 64 patchů (DT1 po 256 bajtech od 02-00-00, jako tovární soubor)
	std::vector<uint8_t> BuildBank(const char* pPrefix)
	{
		std::vector<uint8_t> Memory(64 * 448, 0);
		for (int p = 0; p < 64; ++p)
		{
			uint8_t* pPatch = &Memory[p * 448];
			// Rozumné hodnoty: coarse 36 (C4), fine 50, struktura 1, úrovně
			for (int b : {0, 1, 3, 4})
			{
				pPatch[b * 64 + 0] = 36;
				pPatch[b * 64 + 1] = 50;
				pPatch[b * 64 + 13] = 60; // cutoff
			}
			char Name[20];
			snprintf(Name, sizeof(Name), "%s %02d", pPrefix, p + 1);
			PutName(pPatch, Name);
		}
		std::vector<uint8_t> File;
		for (size_t nOffset = 0; nOffset < Memory.size(); nOffset += 256)
		{
			const size_t n = std::min<size_t>(256, Memory.size() - nOffset);
			const std::vector<uint8_t> m = Dt1(0x8000 + static_cast<uint32_t>(nOffset), &Memory[nOffset], n);
			File.insert(File.end(), m.begin(), m.end());
		}
		return File;
	}

	std::vector<uint8_t> ReadFile(const std::string& Path)
	{
		std::vector<uint8_t> Data;
		FILE* pFile = fopen(Path.c_str(), "rb");
		if (!pFile)
			return Data;
		fseek(pFile, 0, SEEK_END);
		Data.resize(ftell(pFile));
		fseek(pFile, 0, SEEK_SET);
		if (fread(Data.data(), 1, Data.size(), pFile) != Data.size())
			Data.clear();
		fclose(pFile);
		return Data;
	}

	void TestWithoutRom(const std::string& OutDir)
	{
		printf("Part 1: no ROM, built-in presets, synth partials\n");
		CD50Core Core(Rate);
		Check(Core.Initialize(), "Initialize without ROM");
		Check(!Core.HasPcm(), "no PCM loaded");
		Check(Core.GetBankCount() == 1 && !strcmp(Core.GetBankName(), "Presets"), "one variant 'Presets'");
		Check(Core.GetPatchCount() == 8, "8 built-in presets");
		Check(!strcmp(Core.GetPatchName(), "Fantasia"), "preset 1 = Fantasia");

		// Soft Pad (S+S), suché (bez reverbu a chorusu) kvůli měření výšky
		Core.ShortMessage(0xC0 | 2 << 8);
		Check(!strcmp(Core.GetPatchName(), "Soft Pad") && !strcmp(Core.GetStructureName(), "S+S"), "program 3 = Soft Pad, S+S");
		Core.ShortMessage(CC(91, 0));
		Core.ShortMessage(CC(93, 0));
		Core.ShortMessage(On(69));
		std::vector<float> a4 = RenderSeconds(Core, 1.5f);
		const float nA4 = Pitch(a4, 0.7f, 0.5f);
		printf("    A4 = %.2f Hz\n", nA4);
		Check(std::fabs(nA4 - 440.0f) < 2.5f, "A4 = 440 Hz (+-2.5)");
		Core.ShortMessage(Off(69));
		RenderSeconds(Core, 2.0f);

		Core.ShortMessage(On(57));
		std::vector<float> a3 = RenderSeconds(Core, 1.5f);
		const float nA3 = Pitch(a3, 0.7f, 0.5f);
		printf("    A3 = %.2f Hz\n", nA3);
		Check(std::fabs(nA3 - 220.0f) < 1.5f, "A3 = 220 Hz (octave)");
		// Pitch bend +2 půltóny (rozsah patche 2)
		Core.ShortMessage(0xE0 | 0x7F << 8 | 0x7F << 16);
		std::vector<float> bent = RenderSeconds(Core, 1.0f);
		const float nBent = Pitch(bent, 0.3f, 0.5f);
		printf("    A3 + bend = %.2f Hz\n", nBent);
		Check(std::fabs(nBent - 220.0f * std::pow(2.0f, 2.0f / 12.0f)) < 2.0f, "pitch bend +2 semitones");
		Core.ShortMessage(0xE0 | 0x00 << 8 | 0x40 << 16);
		Core.ShortMessage(Off(57));
		RenderSeconds(Core, 3.0f);
		Check(Core.GetActiveVoices() == 0, "voices released after note off");

		// Polyfonie: 16 not (WHOLE), 17. krade
		Core.ShortMessage(CC(91, 60));
		Core.ShortMessage(CC(93, 60));
		std::vector<float> Demo;
		for (int n = 0; n < 16; ++n)
			Core.ShortMessage(On(static_cast<uint8_t>(36 + n * 3), 127));
		std::vector<float> Poly = RenderSeconds(Core, 0.5f);
		printf("    voices %u/%u\n", Core.GetActiveVoices(), Core.GetMaxVoices());
		Check(Core.GetActiveVoices() == 16, "16 voices sounding");
		Core.ShortMessage(On(90, 127));
		std::vector<float> Poly2 = RenderSeconds(Core, 0.2f);
		Check(Core.GetActiveVoices() <= 17, "17th note steals (voices <= 16 + release)");

		// Zátěž: 16 hlasů, 10 s
		const auto Start = std::chrono::steady_clock::now();
		std::vector<float> Load = RenderSeconds(Core, 10.0f);
		const double nSeconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - Start).count();
		printf("    16 voices: %.2f %% of real time (PC)\n", nSeconds * 10.0);
		TStats s = Stats(Poly);
		TStats s2 = Stats(Load);
		printf("    16 voices peak %.3f / %.3f\n", s.nPeak, s2.nPeak);
		Check(!s.bNaN && !s2.bNaN, "no NaN");
		Check(s.nPeak < 1.5f && s2.nPeak < 1.5f, "16 voices at velocity 127 stay below 1.5 (limiter after)");
		Core.ShortMessage(CC(123, 0));
		RenderSeconds(Core, 3.0f);

		// Knob cutoff: zavřený filtr = méně energie
		Core.ShortMessage(CC(91, 0));
		Core.ShortMessage(CC(93, 0));
		auto Rms = [](const std::vector<float>& v) {
			double s = 0;
			for (float n : v)
				s += n * n;
			return std::sqrt(s / v.size());
		};
		auto Hf = [](const std::vector<float>& v) {
			double s = 0;
			for (size_t i = 2; i < v.size(); i += 2)
				s += (v[i] - v[i - 2]) * (v[i] - v[i - 2]);
			return std::sqrt(s / v.size());
		};
		Core.ShortMessage(On(60));
		std::vector<float> Open = RenderSeconds(Core, 1.0f);
		Core.ShortMessage(Off(60));
		RenderSeconds(Core, 3.0f);
		Core.ShortMessage(CC(74, 0));
		Core.ShortMessage(On(60));
		std::vector<float> Closed = RenderSeconds(Core, 1.0f);
		Core.ShortMessage(Off(60));
		Core.ShortMessage(CC(74, 64));
		RenderSeconds(Core, 3.0f);
		printf("    cutoff 64: rms %.4f hf %.4f, cutoff 0: rms %.4f hf %.4f\n", Rms(Open), Hf(Open), Rms(Closed), Hf(Closed));
		Check(Hf(Closed) < 0.5 * Hf(Open), "knob cutoff (CC 74) closes the TVF");

		// Ukázka: všech 8 presetů (bez ROM hrají jen syntetické partials)
		Core.ShortMessage(CC(91, 76));
		Core.ShortMessage(CC(93, 64));
		for (int p = 0; p < 8; ++p)
		{
			Core.ShortMessage(0xC0 | p << 8);
			for (uint8_t n : {48, 55, 60, 64})
				Core.ShortMessage(On(n, 100));
			std::vector<float> v = RenderSeconds(Core, 1.2f);
			for (uint8_t n : {48, 55, 60, 64})
				Core.ShortMessage(Off(n));
			std::vector<float> t = RenderSeconds(Core, 1.0f);
			Demo.insert(Demo.end(), v.begin(), v.end());
			Demo.insert(Demo.end(), t.begin(), t.end());
			const TStats st = Stats(v);
			printf("    preset %d %-13s %-3s peak %.3f%s\n", p + 1, Core.GetPatchName(), Core.GetStructureName(), st.nPeak,
			       st.bNaN ? " NaN!" : "");
			if (st.bNaN)
				Check(false, "preset without NaN");
		}
		WriteWav(OutDir + "/d50_norom.wav", Demo);
		printf("    wrote %s/d50_norom.wav\n", OutDir.c_str());
	}

	void TestBank()
	{
		printf("Part 2: SysEx bank\n");
		CD50Core Core(Rate);
		Core.Initialize();

		std::vector<uint8_t> File = BuildBank("TEST");
		CD50Core::TBank Bank;
		const char* pError = CD50Core::ParseBank(File.data(), File.size(), Bank);
		Check(!pError && Bank.Names.size() == 64, "bulk dump: 64 patches");
		Check(Bank.Names.size() > 4 && Bank.Names[4] == "TEST 05", "patch 5 name 'TEST 05'");

		std::vector<uint8_t> Bad = File;
		Bad[20] ^= 0x01; // data v první zprávě -> špatný součet
		CD50Core::TBank Dummy;
		Check(CD50Core::ParseBank(Bad.data(), Bad.size(), Dummy) != nullptr, "checksum error rejected");
		std::vector<uint8_t> Junk(1000, 0x55);
		Check(CD50Core::ParseBank(Junk.data(), Junk.size(), Dummy) != nullptr, "non-D-50 file rejected");

		// Struktura mimo rozsah (blok 2, bajt 10 = 9) -> odmítnuto
		std::vector<uint8_t> Memory(448, 0);
		Memory[2 * 64 + 10] = 9;
		std::vector<uint8_t> One = Dt1(0x8000, Memory.data(), Memory.size());
		Check(CD50Core::ParseBank(One.data(), One.size(), Dummy) != nullptr, "out-of-range structure rejected");

		Bank.Name = "TEST";
		Core.AddBank(std::move(Bank));
		CD50Core::TBank Bank2;
		std::vector<uint8_t> File2 = BuildBank("SECOND");
		CD50Core::ParseBank(File2.data(), File2.size(), Bank2);
		Bank2.Name = "SECOND";
		Core.AddBank(std::move(Bank2));
		Check(Core.GetBankCount() == 2 && Core.HasBanks(), "2 banks, presets replaced");
		Check(!strcmp(Core.GetPatchName(), "TEST 01"), "bank 1 patch 1 active");

		Core.ShortMessage(CC(0, 1));
		Core.ShortMessage(0xC0 | 9 << 8);
		Check(Core.GetBank() == 1 && Core.GetPatch() == 9 && !strcmp(Core.GetPatchName(), "SECOND 10"),
		      "bank select 1 + program 10 -> SECOND 10");

		// DT1 do dočasné oblasti: nový název hraného patche
		uint8_t Name[18];
		uint8_t Temp[448] = {};
		PutName(Temp, "EDITED");
		memcpy(Name, Temp + 6 * 64, 18);
		std::vector<uint8_t> Edit = Dt1(6 * 64, Name, 18);
		Core.SysEx(Edit.data(), Edit.size());
		Check(!strcmp(Core.GetPatchName(), "EDITED"), "DT1 temp area renames the playing patch");

		// DT1 do paměti patchů: slot 3 hrané banky
		PutName(Temp, "STORED");
		std::vector<uint8_t> Store = Dt1(0x8000 + 2 * 448 + 6 * 64, Temp + 6 * 64, 18);
		Core.SysEx(Store.data(), Store.size());
		Core.ShortMessage(0xC0 | 2 << 8);
		Check(!strcmp(Core.GetPatchName(), "STORED"), "DT1 patch memory stores into the bank (RAM)");

		Core.ShortMessage(On(60));
		const TStats s = Stats(RenderSeconds(Core, 1.0f));
		Check(!s.bNaN, "bank patch renders without NaN");
	}

	// Falešná PCM ROM: vzorky zakódované do formátu D-50 (inverze dekodéru)
	void EncodeChip(const std::vector<float>& Values, std::vector<uint8_t>& Chip)
	{
		static std::vector<unsigned> Inverse;
		if (Inverse.empty())
		{
			Inverse.assign(65536, 0);
			for (unsigned nRaw = 0; nRaw < 65536; ++nRaw)
			{
				unsigned o = nRaw & 0x8000;
				o |= (nRaw << 8) & 0x4000;
				o |= (nRaw >> 1) & 0x3F80;
				o |= (nRaw << 1) & 0x007E;
				o |= (nRaw >> 7) & 0x0001;
				Inverse[o] = nRaw;
			}
		}
		Chip.assign(CD50Core::PcmChipBytes, 0);
		for (size_t i = 0; i < Values.size(); ++i)
		{
			const float v = Values[i];
			const float a = std::max(std::fabs(v), 1e-6f);
			int nMag = static_cast<int>(std::lround(32767.0 + 2048.0 * std::log2(a)));
			nMag = std::max(0, std::min(32767, nMag));
			const unsigned o = (v < 0 ? 0x8000u : 0u) | static_cast<unsigned>(nMag);
			const unsigned nRaw = Inverse[o];
			Chip[2 * i] = static_cast<uint8_t>(nRaw >> 8);
			Chip[2 * i + 1] = static_cast<uint8_t>(nRaw);
		}
	}

	void TestPcmDecoder()
	{
		printf("Part 3: PCM ROM decoder (fake ROM)\n");
		std::vector<float> A(CD50Core::PcmChipBytes / 2), B(CD50Core::PcmChipBytes / 2);
		for (size_t i = 0; i < A.size(); ++i)
		{
			A[i] = 0.5f * std::sin(2.0f * 3.14159265f * i / 64.0f);
			B[i] = 0.25f * std::sin(2.0f * 3.14159265f * i / 128.0f);
		}
		std::vector<uint8_t> ChipA, ChipB;
		EncodeChip(A, ChipA);
		EncodeChip(B, ChipB);

		size_t nSize = ChipA.size();
		Check(CD50Core::IdentifyRom(ChipA.data(), nSize) == CD50Core::TRomKind::Unknown, "fake ROM not identified as D-50");
		std::vector<uint8_t> Doubled = ChipA;
		Doubled.insert(Doubled.end(), ChipA.begin(), ChipA.end());
		nSize = Doubled.size();
		CD50Core::IdentifyRom(Doubled.data(), nSize);
		Check(nSize == CD50Core::PcmChipBytes, "doubled dump folded to 256 KB");

		CD50Core Core(Rate);
		Core.Initialize();
		Check(Core.LoadPcm(ChipA.data(), ChipB.data()), "LoadPcm");
		const int16_t* pPcm = Core.GetPcm();
		double nErr = 0;
		for (size_t i = 0; i < A.size(); ++i)
		{
			nErr = std::max(nErr, std::fabs(pPcm[i] / 32767.0 - A[i]));
			nErr = std::max(nErr, std::fabs(pPcm[A.size() + i] / 32767.0 - B[i]));
		}
		printf("    max decode error %.5f\n", nErr);
		Check(nErr < 0.002, "decoded = encoded (chip A then chip B)");

		// Fantasia: PCM partial (Lpiano) + synth
		Core.ShortMessage(CC(91, 0));
		Core.ShortMessage(On(60));
		const TStats s = Stats(RenderSeconds(Core, 0.3f));
		printf("    Fantasia with fake PCM: peak %.3f\n", s.nPeak);
		Check(!s.bNaN && s.nPeak > 0.01f, "PCM partial sounds");
	}

	void TestWithRom(const std::string& OutDir, const std::string& RomDir)
	{
		printf("Part 4: ROM from %s\n", RomDir.c_str());
		std::vector<uint8_t> ChipA, ChipB, Combined;
		std::vector<std::string> Syx;
		DIR* pDir = opendir(RomDir.c_str());
		if (!pDir)
		{
			printf("    (no ROM folder, skipped)\n");
			return;
		}
		while (dirent* pEntry = readdir(pDir))
		{
			const std::string Name = pEntry->d_name;
			if (Name[0] == '.')
				continue;
			const std::string Path = RomDir + "/" + Name;
			if (Name.size() > 4 && (Name.substr(Name.size() - 4) == ".syx" || Name.substr(Name.size() - 4) == ".SYX"))
			{
				Syx.push_back(Path);
				continue;
			}
			std::vector<uint8_t> Data = ReadFile(Path);
			if (Data.empty() || Data.size() > (2u << 20))
				continue;
			size_t nSize = Data.size();
			const CD50Core::TRomKind Kind = CD50Core::IdentifyRom(Data.data(), nSize);
			Data.resize(nSize);
			if (Kind == CD50Core::TRomKind::PcmA)
				ChipA = Data;
			else if (Kind == CD50Core::TRomKind::PcmB)
				ChipB = Data;
			else if (Kind == CD50Core::TRomKind::PcmCombined)
				Combined = Data;
			printf("    %-28s %s\n", Name.c_str(),
			       Kind == CD50Core::TRomKind::PcmA       ? "PCM A (IC30)"
			       : Kind == CD50Core::TRomKind::PcmB     ? "PCM B (IC29)"
			       : Kind == CD50Core::TRomKind::PcmCombined ? "PCM A+B"
			                                              : "-");
		}
		closedir(pDir);
		if (ChipA.empty() && !Combined.empty())
		{
			ChipA.assign(Combined.begin(), Combined.begin() + CD50Core::PcmChipBytes);
			ChipB.assign(Combined.begin() + CD50Core::PcmChipBytes, Combined.end());
		}
		if (ChipA.empty() || ChipB.empty())
		{
			printf("    (no PCM ROM pair, skipped)\n");
			return;
		}

		CD50Core Core(Rate);
		Core.Initialize();
		Check(Core.LoadPcm(ChipA.data(), ChipB.data()), "LoadPcm (real ROM)");
		std::sort(Syx.begin(), Syx.end());
		for (const std::string& Path : Syx)
		{
			std::vector<uint8_t> Data = ReadFile(Path);
			CD50Core::TBank Bank;
			const char* pError = CD50Core::ParseBank(Data.data(), Data.size(), Bank);
			printf("    %s: %s (%u patches)\n", Path.c_str(), pError ? pError : "OK", static_cast<unsigned>(Bank.Names.size()));
			if (!pError)
			{
				Bank.Name = Path;
				Core.AddBank(std::move(Bank));
			}
		}

		std::vector<float> Demo;
		const size_t nPatches = std::min<size_t>(Core.GetPatchCount(), 16);
		for (size_t p = 0; p < nPatches; ++p)
		{
			Core.SelectPatch(p);
			for (uint8_t n : {48, 60, 64, 67})
				Core.ShortMessage(On(n, 100));
			std::vector<float> v = RenderSeconds(Core, 2.0f);
			for (uint8_t n : {48, 60, 64, 67})
				Core.ShortMessage(Off(n));
			std::vector<float> t = RenderSeconds(Core, 1.5f);
			const TStats st = Stats(v);
			printf("    %2u %-18s %-3s peak %.3f%s\n", static_cast<unsigned>(p + 1), Core.GetPatchName(), Core.GetStructureName(),
			       st.nPeak, st.bNaN ? " NaN!" : "");
			Check(!st.bNaN && st.nPeak > 0.001f, "patch sounds without NaN");
			Demo.insert(Demo.end(), v.begin(), v.end());
			Demo.insert(Demo.end(), t.begin(), t.end());
		}
		WriteWav(OutDir + "/d50_demo.wav", Demo);
		printf("    wrote %s/d50_demo.wav\n", OutDir.c_str());
	}
}

int main(int argc, char** argv)
{
	const std::string OutDir = argc > 1 ? argv[1] : ".";
	TestWithoutRom(OutDir);
	TestBank();
	TestPcmDecoder();
	if (argc > 2)
		TestWithRom(OutDir, argv[2]);

	printf(g_nErrors ? "FAILED (%d)\n" : "PASSED\n", g_nErrors);
	return g_nErrors ? 1 : 0;
}
