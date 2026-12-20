// Host test enginu M1 (CM1Rom + CM1Core + engine PicoFaceM1, bez Circle).
//
//   m1_wav_test <výstupní složka> <syntetický m1rom.bin> <m1rom_markers.txt> [<m1rom.bin z ROM>]
//
// Část 1: načítání – chybné soubory (hlavička, zkrácený soubor), syntetický obraz
//         z tools/m1_extract/m1_make_sd.py --synthetic: rozložení efektových
//         tabulek (každá hodnota = své pořadí, pozice spočtené podle m1_fx.h).
// Část 2: zvuk se syntetickým obrazem – ladění A4 (vzorek 440 Hz, +2,3 centu
//         firmwaru), oktáva, pitch bend, převzorkování 31 250 -> 48 000 Hz,
//         polyfonie 16 a krádež hlasů, limit hlasů, Double, bicí, kombinace
//         (dělení klaviatury), uvolnění hlasů, SysEx dump programu, banka .syx,
//         názvy presetů, NaN / přebuzení, zátěž.
// Část 3 (jen s m1rom.bin z ROM): všech 100 programů a 100 kombinací, ticho,
//         NaN, špička, zátěž 16 hlasů, ukázka m1_demo.wav.
//
// Návratový kód: 0 = vše prošlo, 1 = chyba.

#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#include "synth/m1/m1core.h"
#include "synth/m1/m1rom.h"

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

	std::vector<uint8_t> ReadFile(const char* pPath)
	{
		std::vector<uint8_t> Data;
		FILE* f = fopen(pPath, "rb");
		if (!f)
			return Data;
		fseek(f, 0, SEEK_END);
		Data.resize(static_cast<size_t>(ftell(f)));
		fseek(f, 0, SEEK_SET);
		if (fread(Data.data(), 1, Data.size(), f) != Data.size())
			Data.clear();
		fclose(f);
		return Data;
	}

	void WriteWav(const std::string& Path, const std::vector<float>& Samples)
	{
		FILE* f = fopen(Path.c_str(), "wb");
		if (!f)
			return;
		const uint32_t nData = static_cast<uint32_t>(Samples.size() * 2);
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
		for (float s : Samples)
		{
			const float c = s > 1.0f ? 1.0f : (s < -1.0f ? -1.0f : s);
			const int16_t v = static_cast<int16_t>(c * 32767.0f);
			fwrite(&v, 2, 1, f);
		}
		fclose(f);
	}

	std::vector<float> Render(CM1Core& Core, double nSeconds)
	{
		std::vector<float> Out(static_cast<size_t>(nSeconds * Rate) * 2);
		Core.Render(Out.data(), Out.size() / 2);
		return Out;
	}

	struct TStats
	{
		float nPeak = 0.0f;
		double nRms = 0.0;
		bool bNaN = false;
	};

	TStats Stats(const std::vector<float>& S, size_t nFrom = 0)
	{
		TStats R;
		double nSum = 0.0;
		size_t n = 0;
		for (size_t i = nFrom * 2; i < S.size(); ++i, ++n)
		{
			if (!std::isfinite(S[i]))
				R.bNaN = true;
			R.nPeak = std::max(R.nPeak, std::fabs(S[i]));
			nSum += static_cast<double>(S[i]) * S[i];
		}
		R.nRms = n ? std::sqrt(nSum / n) : 0.0;
		return R;
	}

	// Kmitočet levého kanálu z průchodů nulou (lineární interpolace) od snímku nFrom
	double Frequency(const std::vector<float>& S, size_t nFrom)
	{
		double nFirst = -1.0, nLast = -1.0;
		unsigned nCount = 0;
		for (size_t i = nFrom + 1; i < S.size() / 2; ++i)
		{
			const float a = S[(i - 1) * 2], b = S[i * 2];
			if (a < 0.0f && b >= 0.0f)
			{
				const double t = (i - 1) + a / (a - b);
				if (nFirst < 0.0)
					nFirst = t;
				else
					++nCount;
				nLast = t;
			}
		}
		return nCount ? nCount * Rate / (nLast - nFirst) : 0.0;
	}

	double Cents(double f, double nRef) { return 1200.0 * std::log2(f / nRef); }

	uint32_t Msg(uint8_t s, uint8_t a, uint8_t b = 0) { return s | (a << 8) | (b << 16); }

	// Korg 7bitové balení
	std::vector<uint8_t> Pack7(const uint8_t* p, size_t n)
	{
		std::vector<uint8_t> Out;
		for (size_t i = 0; i < n; i += 7)
		{
			uint8_t nMsb = 0;
			const size_t nGroup = std::min<size_t>(7, n - i);
			for (size_t j = 0; j < nGroup; ++j)
				nMsb |= ((p[i + j] >> 7) & 1) << j;
			Out.push_back(nMsb);
			for (size_t j = 0; j < nGroup; ++j)
				Out.push_back(p[i + j] & 0x7F);
		}
		return Out;
	}

	std::vector<uint8_t> KorgDump(uint8_t nFunc, const std::vector<uint8_t>& Pre, const uint8_t* p, size_t n)
	{
		std::vector<uint8_t> M = {0xF0, 0x42, 0x30, 0x19, nFunc};
		M.insert(M.end(), Pre.begin(), Pre.end());
		const std::vector<uint8_t> Packed = Pack7(p, n);
		M.insert(M.end(), Packed.begin(), Packed.end());
		M.push_back(0xF7);
		return M;
	}

	// Pozice hodnot efektových tabulek (pořadí polí m1::FxTables v m1_fx.h)
	void CheckFxLayout(const CM1Rom& Rom, unsigned nExpected)
	{
		const m1::FxTables& T = Rom.GetFx();
		const unsigned RevType = 4 + 8 + 16 + 1 + 392 + 400 + 4 + 3;   // 828
		const unsigned Rot = 8 + 6 + 10 + 4 + 2 + 42 + 4;                // 76
		const unsigned Sym = 3 + 3 + 3 + 2 + 3;                          // 14
		const unsigned ComboRev = 3 + 2 + 4 + 3 + 4 + 4 + 6 + 1 + 392 + 400 + 3; // 822
		const unsigned ComboEr = 4 + 25 + 25 + 4 + 1;                    // 59
		const unsigned DlyA = 6 * RevType, Wt = DlyA + 200, Wt2 = Wt + 0x102 + 130, LfoInc = Wt2 + 130;
		const unsigned Er = LfoInc + 217, ErT = Er + 3 * 29, TremK = ErT + 25 + 4, RotC20 = TremK + 2;
		const unsigned SymMix = RotC20 + Rot, Crev = SymMix + Sym, Cer = Crev + 2 * ComboRev, EqK = Cer + ComboEr;
		const unsigned Total = EqK + 5 + 13;
		char Text[160];
		snprintf(Text, sizeof(Text), "effect table values: %u read, %u written, %u from m1_fx.h", Rom.GetFxValueCount(),
		         nExpected, Total);
		Check(Rom.GetFxValueCount() == nExpected && nExpected == Total, Text);
		const bool bOk = T.rev[0].g[0] == 0.0f && T.rev[1].g[0] == RevType && T.rev[0].base_ap == (RevType - 7) &&
		                 T.rev[5].er_scale[2] == (DlyA - 1) && T.dly_a[0] == DlyA && T.wt[0] == Wt && T.wt2[0] == Wt2 &&
		                 T.lfo_inc[0] == static_cast<int32_t>(LfoInc) && T.lfo_inc[216] == static_cast<int32_t>(Er - 1) &&
		                 T.er[0].g[0] == Er && T.er[2].tg[24] == (ErT - 1) && T.er_T[0] == ErT && T.trem_k == TremK &&
		                 T.exc_k == TremK + 1 && T.rot.c20 == RotC20 && T.rot.h_fb_tap == static_cast<int16_t>(RotC20 + 8) &&
		                 T.rot.depth_k[3] == (SymMix - 1) && T.sym.mix2[0] == SymMix &&
		                 T.sym.off[2] == static_cast<int16_t>(Crev - 1) && T.crev[0].g[0] == Crev &&
		                 T.crev[1].g[0] == Crev + ComboRev && T.crev[1].base_c == static_cast<int16_t>(Cer - 1) &&
		                 T.cer.g[0] == Cer && T.cer.g_in == (EqK - 1) && T.eq_k[0] == static_cast<int16_t>(EqK) &&
		                 T.eq_gain[12] == static_cast<int16_t>(Total - 1);
		Check(bOk, "effect table fields at the positions of m1_fx.h (rev, delay, LFO, ER, rotary, symphonic, combos, EQ)");
	}

	void PartLoad(const std::vector<uint8_t>& Image, unsigned nMarkers, CM1Rom& Rom)
	{
		printf("Part 1: loading\n");
		{
			CM1Rom Bad;
			const uint8_t Junk[64] = {1, 2, 3};
			Check(Bad.Load(Junk, sizeof(Junk)) != nullptr, "junk file refused");
			std::vector<uint8_t> Short(Image.begin(), Image.end() - 100);
			const char* pError = Bad.Load(Short.data(), Short.size());
			Check(pError && !strcmp(pError, "Bad m1rom.bin layout"), "truncated file refused (Bad m1rom.bin layout)");
			std::vector<uint8_t> Long(Image);
			Long.push_back(0);
			Check(Bad.Load(Long.data(), Long.size()) != nullptr, "file with extra bytes refused");
		}
		const char* pError = Rom.Load(Image.data(), Image.size());
		Check(!pError, pError ? pError : "synthetic m1rom.bin loaded");
		if (pError)
			return;
		Check(!strcmp(Rom.GetMultisoundName(0), "Sine") && Rom.GetSplitCount() == 100 && Rom.GetDrumCount() == 1,
		      "multisound table (100 x Sine, 1 split each, 1 drum sound)");
		CheckFxLayout(Rom, nMarkers);
		printf("  RAM of the ROM image: %zu KB\n", Rom.GetRamSize() >> 10);
	}

	void PartSound(const CM1Rom& Rom, const std::string& OutDir)
	{
		printf("Part 2: sound (synthetic image)\n");
		CM1Core Core(&Rom, Rate);
		Check(Core.Initialize(), "core initialised");
		char Name[32], Text[160];

		Core.GetPresetName(0, Name, sizeof(Name));
		Check(!strcmp(Name, "P00 Sine"), "preset 0 name P00 Sine");
		Core.GetPresetName(103, Name, sizeof(Name));
		Check(!strcmp(Name, "C03 Combi 03"), "preset 103 name C03 Combi 03");

		// Ladění: syntetický vzorek je 440 Hz na kořeni 69, firmware přidává +3/128 půltónu
		const double nA4 = 440.0 * std::pow(2.0, 3.0 / 128.0 / 12.0);
		Core.ShortMessage(Msg(0x90, 69, 100));
		std::vector<float> S = Render(Core, 1.5);
		double f = Frequency(S, Rate / 2);
		snprintf(Text, sizeof(Text), "A4 = %.2f Hz (expected %.2f, %+.2f cents)", f, nA4, Cents(f, nA4));
		Check(std::fabs(Cents(f, nA4)) < 1.0, Text);
		TStats St = Stats(S, Rate / 2);
		snprintf(Text, sizeof(Text), "one voice: peak %.3f, RMS %.3f, no NaN", St.nPeak, St.nRms);
		Check(!St.bNaN && St.nPeak > 0.05f && St.nPeak < 1.0f, Text);
		WriteWav(OutDir + "/m1_sine_a4.wav", S);

		// Stereo: program hraje na sběrnice A/B 5:5 -> L = P
		float nDiff = 0.0f;
		for (size_t i = Rate; i < S.size() / 2; ++i)
			nDiff = std::max(nDiff, std::fabs(S[i * 2] - S[i * 2 + 1]));
		Check(nDiff < 1e-4f, "program pan 5:5 -> left = right");

		Core.ShortMessage(Msg(0xE0, 0x7F, 0x7F));
		S = Render(Core, 0.5);
		f = Frequency(S, Rate / 10);
		Core.ShortMessage(Msg(0xE0, 0x00, 0x40));
		snprintf(Text, sizeof(Text), "pitch bend up = %+.1f cents (synthetic program: JS bend 0 -> no bend)", Cents(f, nA4));
		Check(std::fabs(Cents(f, nA4)) < 1.0, Text);
		Core.ShortMessage(Msg(0x80, 69, 0));

		Core.ShortMessage(Msg(0x90, 81, 100));
		S = Render(Core, 1.0);
		f = Frequency(S, Rate / 4);
		Core.ShortMessage(Msg(0x80, 81, 0));
		snprintf(Text, sizeof(Text), "A5 = %.2f Hz (%+.2f cents)", f, Cents(f, 2 * nA4));
		Check(std::fabs(Cents(f, 2 * nA4)) < 1.0, Text);

		// Uvolnění: release 20 -> hlasy dozní a uvolní se
		S = Render(Core, 3.0);
		snprintf(Text, sizeof(Text), "voices free after release (%u active)", Core.GetActiveVoices());
		Check(Core.GetActiveVoices() == 0, Text);

		// Polyfonie: 16 hlasů, sedmnáctá nota krade
		for (int n = 0; n < 16; ++n)
			Core.ShortMessage(Msg(0x90, 48 + n, 100));
		S = Render(Core, 0.2);
		snprintf(Text, sizeof(Text), "16 notes -> %u voices", Core.GetActiveVoices());
		Check(Core.GetActiveVoices() == 16, Text);
		Core.ShortMessage(Msg(0x90, 70, 100));
		S = Render(Core, 0.2);
		snprintf(Text, sizeof(Text), "17th note steals (%u voices)", Core.GetActiveVoices());
		Check(Core.GetActiveVoices() == 16, Text);

		// Zátěž: 16 hlasů, 10 s
		const auto t0 = std::chrono::steady_clock::now();
		S = Render(Core, 10.0);
		const double nSec = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
		St = Stats(S);
		// 16 sinusů v plné úrovni: nejvýš 16 x jeden hlas (omezovač je až v CM1Synth)
		snprintf(Text, sizeof(Text), "16 voices: peak %.3f <= 16 x one voice, no NaN", St.nPeak);
		Check(!St.bNaN && St.nPeak < 16.0f * 0.33f, Text);
		printf("  LOAD 16 voices (synthetic, no effects): %.2f %% of real time on this PC\n", nSec / 10.0 * 100.0);
		Core.ShortMessage(Msg(0xB0, 123, 0));
		Render(Core, 3.0);

		// Limit hlasů
		Core.AllSoundOff();
		Core.SetVoices(8);
		for (int n = 0; n < 12; ++n)
			Core.ShortMessage(Msg(0x90, 48 + n, 100));
		Render(Core, 0.1);
		snprintf(Text, sizeof(Text), "voice limit 8 -> %u voices", Core.GetActiveVoices());
		Check(Core.GetActiveVoices() == 8, Text);
		Core.AllSoundOff();
		Core.SetVoices(16);

		// Double: dva hlasy na notu, OSC 2 o oktávu výš
		Core.ShortMessage(Msg(0xC0, 1));
		Core.GetCurrentName(Name, sizeof(Name));
		Check(!strcmp(Name, "P01 Double"), "program change 1 -> P01 Double");
		Core.ShortMessage(Msg(0x90, 60, 100));
		S = Render(Core, 0.5);
		snprintf(Text, sizeof(Text), "Double: one note -> %u voices", Core.GetActiveVoices());
		Check(Core.GetActiveVoices() == 2, Text);
		Core.AllSoundOff();

		// Bicí: kit 0, zvuk 1 na klávese 36 (i pod ní), nad ní nic; one-shot skončí
		Core.SelectPreset(2);
		Core.ShortMessage(Msg(0x90, 36, 120));
		Core.ShortMessage(Msg(0x90, 37, 120));
		S = Render(Core, 0.05);
		snprintf(Text, sizeof(Text), "drums: key 36 sounds, key 37 has no instrument (%u voices)", Core.GetActiveVoices());
		Check(Core.GetActiveVoices() == 1, Text);
		S = Render(Core, 1.0);
		St = Stats(S);
		snprintf(Text, sizeof(Text), "drum one-shot ends and frees its voice (%u active, peak %.3f)", Core.GetActiveVoices(),
		         St.nPeak);
		Check(Core.GetActiveVoices() == 0 && !St.bNaN, Text);
		Core.ShortMessage(Msg(0x80, 36, 0));
		Core.ShortMessage(Msg(0x80, 37, 0));

		// Kombinace 0: Sine pod C4, Double od C4 (CC 0 = 1, program change 0)
		Core.ShortMessage(Msg(0xB0, 0, 1));
		Core.ShortMessage(Msg(0xC0, 0));
		Check(Core.GetPreset() == 100, "CC 0 = 1 + program change 0 -> combination 0");
		Core.ShortMessage(Msg(0x90, 48, 100));
		Render(Core, 0.1);
		const unsigned nLow = Core.GetActiveVoices();
		Core.ShortMessage(Msg(0x90, 72, 100));
		Render(Core, 0.1);
		snprintf(Text, sizeof(Text), "combination split: C3 -> %u voice, C5 adds %u (Double)", nLow,
		         Core.GetActiveVoices() - nLow);
		Check(nLow == 1 && Core.GetActiveVoices() == 3, Text);
		Core.AllSoundOff();

		// SysEx: dump programu (40h) do editačního bufferu
		std::vector<uint8_t> Prog(143, 0);
		{
			const uint8_t* pFactory = Rom.GetFactoryMemory() + CM1Rom::GlobalSize + CM1Rom::KitsSize + CM1Rom::CombisSize;
			memcpy(Prog.data(), pFactory + 3 * 143, 143);
			memcpy(Prog.data(), "SysExProg ", 10);
			Prog[17] = 0xFD;             // OSC 2 detune -3: bajt s bitem 7 (balení 7 bitů)
			const std::vector<uint8_t> M = KorgDump(0x40, {}, Prog.data(), Prog.size());
			Check(Core.SysEx(M.data(), M.size()), "M1 SysEx recognised");
		}
		Core.GetCurrentName(Name, sizeof(Name));
		snprintf(Text, sizeof(Text), "SysEx program dump -> edit buffer \"%s\"", Name);
		Check(!strcmp(Name, "P** SysExProg"), Text);
		Core.ShortMessage(Msg(0x90, 69, 100));
		S = Render(Core, 0.6);
		Check(Stats(S).nPeak > 0.01f, "edit buffer plays");
		Core.AllSoundOff();

		// Banka .syx: ALL PROGRAM (4Ch) s přejmenovaným programem 5, ALL DATA by šel stejně
		{
			std::vector<uint8_t> Programs(Rom.GetFactoryMemory() + CM1Rom::GlobalSize + CM1Rom::KitsSize + CM1Rom::CombisSize,
			                              Rom.GetFactoryMemory() + CM1Rom::MemorySize);
			memcpy(&Programs[5 * 143], "BankProg  ", 10);
			const std::vector<uint8_t> M = KorgDump(0x4C, {0x00}, Programs.data(), Programs.size());
			printf("  ALL PROGRAM dump: %zu bytes\n", M.size());
			Check(Core.LoadBank(M.data(), M.size()) == nullptr, "ALL PROGRAM bank loaded");
			Core.GetPresetName(5, Name, sizeof(Name));
			Check(!strcmp(Name, "P05 BankProg"), "bank program 5 renamed");
			Core.GetPresetName(100, Name, sizeof(Name));
			Check(!strcmp(Name, "C00 Combi 00"), "combinations stay factory");
			std::vector<uint8_t> Cut(M.begin(), M.begin() + 2000);
			Cut.push_back(0xF7);
			Check(Core.LoadBank(Cut.data(), Cut.size()) != nullptr, "truncated bank refused");
			Core.GetPresetName(5, Name, sizeof(Name));
			Check(!strcmp(Name, "P05 BankProg"), "memory unchanged after a refused bank");
			Core.LoadFactory();
			Core.GetPresetName(5, Name, sizeof(Name));
			Check(!strcmp(Name, "P05 Sine 05"), "factory memory restored");
		}

		// Filtr a pomalý náběh (program 3): bez NaN, začíná potichu (nejdřív doznít
		// zbytku po AllSoundOff v bufferech převzorkování)
		Render(Core, 0.1);
		Core.SelectPreset(3);
		Core.ShortMessage(Msg(0x90, 60, 100));
		S = Render(Core, 2.0);
		Core.ShortMessage(Msg(0x80, 60, 0));
		const TStats Start = Stats(std::vector<float>(S.begin(), S.begin() + Rate / 20 * 2));
		St = Stats(S);
		snprintf(Text, sizeof(Text), "slow attack (40): first 50 ms peak %.4f < 0.2 x whole %.3f", Start.nPeak, St.nPeak);
		Check(!St.bNaN && Start.nPeak < 0.2f * St.nPeak, Text);
		WriteWav(OutDir + "/m1_slowfilter.wav", S);
		Render(Core, 3.0);

		// Knob CC 74 (cutoff, posun kolem hodnoty programu 30): 0 tmavší, 127 jasnější
		double Rms[3];
		const uint8_t Knob[3] = {0, 64, 127};
		for (int k = 0; k < 3; ++k)
		{
			Core.ShortMessage(Msg(0xB0, 74, Knob[k]));
			Core.ShortMessage(Msg(0x90, 69, 100));
			S = Render(Core, 2.0);
			Core.ShortMessage(Msg(0x80, 69, 0));
			Render(Core, 3.0);
			Rms[k] = Stats(S, Rate).nRms;
		}
		snprintf(Text, sizeof(Text), "CC 74 cutoff knob: RMS %.4f (0) < %.4f (64) < %.4f (127)", Rms[0], Rms[1], Rms[2]);
		Check(Rms[0] < 0.5 * Rms[1] && Rms[1] < Rms[2], Text);
		Core.SelectPreset(3);
		Core.ShortMessage(Msg(0x90, 69, 100));
		S = Render(Core, 2.0);
		Core.ShortMessage(Msg(0x80, 69, 0));
		snprintf(Text, sizeof(Text), "program change resets the knob (RMS %.4f = %.4f)", Stats(S, Rate).nRms, Rms[1]);
		Check(std::fabs(Stats(S, Rate).nRms - Rms[1]) < 0.01 * Rms[1], Text);
	}

	void PartRom(const char* pPath, const std::string& OutDir)
	{
		printf("Part 3: ROM image %s\n", pPath);
		const std::vector<uint8_t> Image = ReadFile(pPath);
		CM1Rom* pRom = new CM1Rom;
		const char* pError = pRom->Load(Image.data(), Image.size());
		Check(!pError, pError ? pError : "m1rom.bin loaded");
		if (pError)
			return;
		printf("  %u splits, %u drum sounds, RAM %zu KB\n", pRom->GetSplitCount(), pRom->GetDrumCount(),
		       pRom->GetRamSize() >> 10);
		CM1Core Core(pRom, Rate);
		Check(Core.Initialize(), "core initialised");

		std::vector<float> Demo;
		unsigned nSilent = 0, nBad = 0;
		float nMaxPeak = 0.0f;
		char Name[32], Text[200];
		for (unsigned p = 0; p < CM1Core::Presets; ++p)
		{
			Core.SelectPreset(p);
			const bool bCombi = p >= CM1Core::Programs;
			const uint8_t Chord[] = {48, 55, 60, 64, 67};
			for (unsigned i = 0; i < (bCombi ? 5u : 1u); ++i)
				Core.ShortMessage(Msg(0x90, bCombi ? Chord[i] : 60, 100));
			std::vector<float> S = Render(Core, 1.2);
			Core.ShortMessage(Msg(0xB0, 123, 0));
			std::vector<float> R = Render(Core, 0.6);
			S.insert(S.end(), R.begin(), R.end());
			const TStats St = Stats(S);
			Core.GetPresetName(p, Name, sizeof(Name));
			printf("  %-16s peak %.3f RMS %.4f%s\n", Name, St.nPeak, St.nRms, St.bNaN ? " NaN" : "");
			if (St.nPeak < 1e-4f)
				++nSilent;
			if (St.bNaN || St.nPeak > 4.0f)
				++nBad;
			nMaxPeak = std::max(nMaxPeak, St.nPeak);
			if (p % 10 == 0)
				Demo.insert(Demo.end(), S.begin(), S.end());
			Core.AllSoundOff();
		}
		snprintf(Text, sizeof(Text), "200 presets: %u silent (Wait...... has attack 99), %u NaN/overflow, max peak %.3f",
		         nSilent, nBad, nMaxPeak);
		Check(nBad == 0 && nSilent <= 2, Text);
		WriteWav(OutDir + "/m1_demo.wav", Demo);

		// Zátěž: program 0, 16 not
		Core.SelectPreset(0);
		for (int n = 0; n < 16; ++n)
			Core.ShortMessage(Msg(0x90, 40 + 3 * n, 100));
		const auto t0 = std::chrono::steady_clock::now();
		std::vector<float> S = Render(Core, 10.0);
		const double nSec = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
		printf("  LOAD 16 voices (P00 with effects): %.2f %% of real time on this PC\n", nSec / 10.0 * 100.0);
		delete pRom;
	}
}

int main(int argc, char** argv)
{
	if (argc < 4)
	{
		printf("usage: m1_wav_test <out dir> <synthetic m1rom.bin> <m1rom_markers.txt> [<m1rom.bin from ROM>]\n");
		return 2;
	}
	const std::string OutDir = argv[1];
	const std::vector<uint8_t> Image = ReadFile(argv[2]);
	unsigned nMarkers = 0;
	if (FILE* f = fopen(argv[3], "r"))
	{
		if (fscanf(f, "%u", &nMarkers) != 1)
			nMarkers = 0;
		fclose(f);
	}

	CM1Rom* pRom = new CM1Rom;
	PartLoad(Image, nMarkers, *pRom);
	if (!g_nErrors)
		PartSound(*pRom, OutDir);
	delete pRom;
	if (argc > 4)
		PartRom(argv[4], OutDir);

	printf(g_nErrors ? "FAILED: %d error(s)\n" : "ALL OK\n", g_nErrors);
	return g_nErrors ? 1 : 0;
}
