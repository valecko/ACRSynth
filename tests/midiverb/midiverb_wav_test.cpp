//
// midiverb_wav_test.cpp
//
// ACRSynth: host test enginu MIDIverb (bez Circle), viz docs/TESTS_MIDIVERB.md.
//
//   midiverb_wav_test <výstupní složka> [složka s ROM]
//
//   1  syntetický mikrokód přímo na DSP: čisté zpoždění N vzorků (vlevo) a echo
//      se zpětnou vazbou 1/2 (vpravo) – ověřuje sémantiku pipeline (operace
//      o 2 instrukce zpět, posun adresy o 1 zpět, ADC v kroku 0, DAC 0x60 / 0x70)
//   2  celé jádro při 48 kHz se syntetickým mikrokódem: všechny zdroje, mix
//      0 / 0,5 / 1, dozvuk po uvolnění not, NaN, špička, WAV
//   3  zátěž: 8 hlasů Pad + efekt (odhad Pi 3)
//   4  s ROM (mvobj_2-6-86.u51, midifex_7-17-86.u51): impulsní odezva všech
//      63 programů (zpoždění prvního odrazu, doba poklesu o 40 dB), program 64
//      tichý, přetížení vstupu bez NaN, WAV s ukázkami
//
// This file is part of ACRSynth (mt32-pi fork), GPLv3+.
//

#include <chrono>
#include <cmath>
#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#include "synth/midiverb/midiverbcore.h"
#include "synth/midiverb/midiverbdsp.h"

namespace
{
	int g_nFailures = 0;

	void Check(bool bOk, const char* pFormat, ...)
	{
		va_list Args;
		va_start(Args, pFormat);
		printf(bOk ? "  OK    " : "  FAIL  ");
		vprintf(pFormat, Args);
		printf("\n");
		va_end(Args);
		if (!bOk)
			++g_nFailures;
	}

	bool WriteWav(const std::string& Path, const std::vector<float>& Stereo, unsigned nRate)
	{
		FILE* pFile = fopen(Path.c_str(), "wb");
		if (!pFile)
			return false;
		const uint32_t nData = static_cast<uint32_t>(Stereo.size() * 2);
		auto U32 = [&](uint32_t n) { fwrite(&n, 4, 1, pFile); };
		auto U16 = [&](uint16_t n) { fwrite(&n, 2, 1, pFile); };
		fwrite("RIFF", 1, 4, pFile); U32(36 + nData); fwrite("WAVEfmt ", 1, 8, pFile);
		U32(16); U16(1); U16(2); U32(nRate); U32(nRate * 4); U16(4); U16(16);
		fwrite("data", 1, 4, pFile); U32(nData);
		for (float n : Stereo)
		{
			const float c = n > 1.0f ? 1.0f : (n < -1.0f ? -1.0f : n);
			const int16_t s = static_cast<int16_t>(lrintf(c * 32767.0f));
			fwrite(&s, 2, 1, pFile);
		}
		fclose(pFile);
		return true;
	}

	// Syntetický program: op[p] = operace v kroku p, delta[p] = posun adresy po kroku p.
	// Kódování podle MAME: operace kroku p je v instrukci (p - 2), posun po kroku p
	// v instrukci (p - 1).
	struct TSynthProgram
	{
		uint8_t op[128] = {};
		int delta[128] = {};

		void Encode(uint8_t* pRom) const
		{
			for (unsigned i = 0; i < 128; ++i)
			{
				const unsigned nOp = op[(i + 2) & 127];
				const unsigned nDelta = static_cast<unsigned>(delta[(i + 1) & 127]) & 0x3fff;
				pRom[i * 2] = nDelta & 0xff;
				pRom[i * 2 + 1] = static_cast<uint8_t>((nOp << 6) | (nDelta >> 8));
			}
		}
	};

	// Vzorky DSP; linka echa leží v RAM o K dál než vstup: M < K a N + K < 16384
	constexpr int DelayN = 2000;  // 85 ms
	constexpr int EchoM = 12000;  // 512 ms
	constexpr int EchoK = 14000;

	// Program 0: vlevo zpoždění N, vpravo echo y = (x + y[-M]) / 2, výstup y[-M].
	// Program 1: vlevo i vpravo vstup bez zpoždění (průchod).
	std::vector<uint8_t> MakeSyntheticMicrocode()
	{
		std::vector<uint8_t> Rom(CMidiverbDSP::MicrocodeSize, 0);

		TSynthProgram Delay;
		Delay.op[1] = 1;  Delay.delta[0] = 0;                  // LDHF x (adresa P)
		Delay.op[2] = 0;  Delay.delta[1] = EchoK - EchoM;      // ADDHF y[-M]
		Delay.op[3] = 2;  Delay.delta[2] = EchoM;              // STPOS y -> P+K
		Delay.delta[3] = -EchoK;                               // zpět na P
		Delay.delta[0x5f] = EchoK - EchoM;                     // DAC vpravo čte y[-M]
		Delay.delta[0x60] = -(EchoK - EchoM);
		Delay.delta[0x6f] = -DelayN;                           // DAC vlevo čte x[-N]
		Delay.delta[0x70] = DelayN;
		Delay.delta[127] = 1;                                  // ukazatel +1 za vzorek
		Delay.Encode(&Rom[0 * 256]);

		TSynthProgram Thru;
		Thru.delta[127] = 1;
		Thru.Encode(&Rom[1 * 256]);

		// Program 63 = ticho: DAC čte buňku, do které se nic nepíše (P + 100)
		TSynthProgram Silence;
		Silence.delta[0x5f] = 100;
		Silence.delta[0x70] = -100;
		Silence.delta[127] = 1;
		Silence.Encode(&Rom[63 * 256]);
		return Rom;
	}

	// Referenční smyčka = midiverb_dsp_device::sound_stream_update() z MAME doslova
	// (dekódování v každém kroku, ADC/DAC jako v midiverbdsp.cpp)
	struct TReferenceDSP
	{
		const uint8_t* pRom;
		uint8_t m_program = 0;
		uint16_t m_accum = 0, m_reg = 0, m_ram_offset = 0;
		std::vector<uint16_t> m_ram = std::vector<uint16_t>(0x4000, 0);

		static uint16_t adc(float sample)
		{
			const float t = std::fmin(std::fmax(sample, -4.8f), 4.8f) / 4.8f;
			return static_cast<uint16_t>(static_cast<int16_t>(floorf(t * ((1 << 12) / 2 - 1)) * 2 + 1));
		}
		static float dac(uint16_t sample)
		{
			int16_t s = static_cast<int16_t>(sample);
			s = s < -4095 ? -4095 : (s > 4095 ? 4095 : s);
			return 4.8f * float(s) / ((1 << 13) / 2 - 1);
		}

		void Step(float nIn, float& l, float& r)
		{
			static constexpr uint8_t MAX_PC = 0x7f;
			const uint16_t rom_base = uint16_t(m_program) << 8;
			uint16_t rom_address = rom_base + 2 * (MAX_PC - 1);
			for (uint8_t pc = 0; pc <= MAX_PC; ++pc)
			{
				const uint8_t op = pRom[rom_address + 1] >> 6;
				rom_address = rom_base + 2 * ((pc + MAX_PC) & MAX_PC);
				const uint8_t ram_row = pRom[rom_address];
				const uint8_t ram_col = pRom[rom_address + 1] & 0x3f;
				const uint16_t ram_offset_delta = (uint16_t(ram_col) << 8) | ram_row;
				const bool mode_rc0 = (pc == 0);
				const bool ld_dac = (pc == 0x60 || pc == 0x70);
				const bool dac_left = (pc == 0x70);
				const bool ld_dsp = !mode_rc0 && !ld_dac;
				const bool clear_acc = op & 1;
				const bool rd_r0 = (op == 0x02);
				const bool rd_r1 = (op == 0x03);
				const bool dram_w = (op & 2) || mode_rc0;
				uint16_t bus_value = 0;
				if (mode_rc0) bus_value = adc(nIn);
				if (rd_r0) bus_value = m_reg;
				if (rd_r1) bus_value = ~m_reg;
				if (!dram_w) bus_value = m_ram[m_ram_offset];
				if (dram_w) m_ram[m_ram_offset] = bus_value;
				if (ld_dac) (dac_left ? l : r) = dac(bus_value);
				if (clear_acc) m_accum = 0;
				if (ld_dsp)
				{
					const uint16_t sign = (bus_value >> 15) & 1;
					m_accum += ((sign << 15) | (bus_value >> 1)) + sign;
					m_reg = m_accum;
				}
				m_ram_offset = (m_ram_offset + ram_offset_delta) & (m_ram.size() - 1);
			}
		}
	};

	// 1 – DSP přímo
	void TestDspPipeline(const std::vector<uint8_t>& Rom)
	{
		printf("1 DSP pipeline (synthetic microcode)\n");
		CMidiverbDSP Dsp;
		Dsp.SetMicrocode(Rom.data());
		Dsp.SetProgram(0);

		constexpr int Total = 40000, ImpulseAt = 10;
		std::vector<float> Left(Total), Right(Total);
		for (int n = 0; n < Total; ++n)
			Dsp.Step(n == ImpulseAt ? 2.4f : 0.0f, Left[n], Right[n]);

		int nPeakL = 0;
		for (int n = 0; n < Total; ++n)
			if (std::fabs(Left[n]) > std::fabs(Left[nPeakL]))
				nPeakL = n;
		Check(nPeakL == ImpulseAt + DelayN && std::fabs(Left[nPeakL] - 2.4f) < 0.01f,
		      "left: delay %d samples, %.3f V (expected %d, 2.400 V)", nPeakL - ImpulseAt, Left[nPeakL], DelayN);

		const float e1 = Right[ImpulseAt + EchoM], e2 = Right[ImpulseAt + 2 * EchoM], e3 = Right[ImpulseAt + 3 * EchoM];
		Check(std::fabs(e1 - 1.2f) < 0.01f && std::fabs(e2 - 0.6f) < 0.01f && std::fabs(e3 - 0.3f) < 0.01f,
		      "right: echoes at M, 2M, 3M = %.3f %.3f %.3f V (expected 1.2 0.6 0.3)", e1, e2, e3);
		float nOther = 0.0f;
		for (int n = 0; n < Total; ++n)
			if ((n - ImpulseAt) % EchoM != 0 || n < ImpulseAt + EchoM)
				nOther = std::fmax(nOther, std::fabs(Right[n]));
		Check(nOther < 0.01f, "right: nothing between the echoes (max %.4f V)", nOther);

		Dsp.SetProgram(1);
		float l, r;
		Dsp.Step(-1.0f, l, r);
		Check(std::fabs(l + 1.0f) < 0.01f && std::fabs(r + 1.0f) < 0.01f, "thru program: -1 V -> %.3f / %.3f V", l, r);
		Dsp.Step(9.0f, l, r);
		Check(std::fabs(l - 4.8f) < 0.01f, "ADC clamps to 4.8 V: %.3f V", l);

		// Náhodný mikrokód (všechny operace, konflikty sběrnice v krocích 0 / 0x60 / 0x70)
		// a náhodný vstup: optimalizovaný Step() = referenční smyčka MAME bit po bitu
		std::vector<uint8_t> Random(CMidiverbDSP::MicrocodeSize);
		uint32_t x = 1;
		for (uint8_t& b : Random)
		{
			x = x * 1664525u + 1013904223u;
			b = static_cast<uint8_t>(x >> 24);
		}
		CMidiverbDSP Fast;
		Fast.SetMicrocode(Random.data());
		TReferenceDSP Ref;
		Ref.pRom = Random.data();
		unsigned nDiff = 0, nSteps = 0;
		float rl = 0.0f, rr = 0.0f;
		for (unsigned p = 0; p < 64; ++p)
		{
			Fast.SetProgram(p);
			Ref.m_program = static_cast<uint8_t>(p);
			for (unsigned n = 0; n < 2000; ++n, ++nSteps)
			{
				x = x * 1664525u + 1013904223u;
				const float nIn = (static_cast<int32_t>(x) / 2147483648.0f) * 6.0f;
				float fl, fr;
				Fast.Step(nIn, fl, fr);
				Ref.Step(nIn, rl, rr);
				nDiff += (fl != rl) || (fr != rr);
			}
		}
		Check(nDiff == 0, "random microcode, 64 programs x 2000 samples: %u of %u samples differ from the MAME loop", nDiff, nSteps);
	}

	struct TStats
	{
		float nPeak = 0.0f;
		bool bNaN = false;
		double nEnergy = 0.0;
	};

	TStats Stats(const float* p, size_t nSamples)
	{
		TStats s;
		for (size_t i = 0; i < nSamples; ++i)
		{
			if (!std::isfinite(p[i]))
				s.bNaN = true;
			s.nPeak = std::fmax(s.nPeak, std::fabs(p[i]));
			s.nEnergy += double(p[i]) * p[i];
		}
		return s;
	}

	uint32_t Msg(uint8_t s, uint8_t d1, uint8_t d2 = 0) { return s | (d1 << 8) | (d2 << 16); }

	// Render: noty C-E-G-C 0,4 s, pak 2,4 s ticha (dozvuk)
	std::vector<float> PlayChord(CMidiverbCore& Core, unsigned nRate, float& nTailRms)
	{
		const size_t nHold = nRate * 4 / 10, nTail = nRate * 24 / 10;
		std::vector<float> Out((nHold + nTail) * 2);
		for (uint8_t n : {60, 64, 67, 72})
			Core.ShortMessage(Msg(0x90, n, 100));
		Core.Render(Out.data(), nHold);
		for (uint8_t n : {60, 64, 67, 72})
			Core.ShortMessage(Msg(0x80, n, 0));
		Core.Render(Out.data() + nHold * 2, nTail);

		// RMS posledních 1,4 s (1 s po uvolnění not zdroj s CC 103 = 0 téměř dozněl)
		const size_t nFrom = (nHold + nRate) * 2;
		const TStats s = Stats(Out.data() + nFrom, Out.size() - nFrom);
		nTailRms = static_cast<float>(sqrt(s.nEnergy / (Out.size() - nFrom)));
		return Out;
	}

	// 2 – celé jádro
	void TestCore(const std::vector<uint8_t>& Rom, const std::string& OutDir)
	{
		printf("2 core at 48 kHz (synthetic microcode, echo program)\n");
		constexpr unsigned Rate = 48000;
		std::vector<float> All;
		for (unsigned nSource = 0; nSource < CMidiverbCore::NumSources; ++nSource)
		{
			float Tail[3] = {};
			unsigned nMixIndex = 0;
			for (float nMix : {0.0f, 0.5f, 1.0f})
			{
				CMidiverbCore Core(Rate);
				Core.SetMicrocode(Rom.data());
				Core.SetProgram(0);
				Core.ShortMessage(Msg(0xB0, 102, static_cast<uint8_t>(nSource * 32)));
				Core.ShortMessage(Msg(0xB0, 103, 0));  // krátké tóny
				Core.SetMix(nMix);
				float nTail = 0.0f;
				const std::vector<float> Out = PlayChord(Core, Rate, nTail);
				const TStats s = Stats(Out.data(), Out.size());
				Check(!s.bNaN && s.nPeak < 1.0f && s.nPeak > 0.05f, "%-5s mix %.1f: peak %.3f, tail RMS %.5f",
				      CMidiverbCore::GetSourceName(nSource), nMix, s.nPeak, nTail);
				Tail[nMixIndex++] = nTail;
				if (nMix == 0.5f)
					All.insert(All.end(), Out.begin(), Out.end());
			}
			// Bell a Pad doznívají pomaleji než echo, porovnává se jen u krátkých zdrojů
			if (nSource == CMidiverbCore::SourcePluck || nSource == CMidiverbCore::SourcePerc)
				Check(Tail[0] < 1e-5f && Tail[1] > 1e-5f && Tail[2] > Tail[1],
				      "%-5s echo tail grows with the mix (%.5f < %.5f < %.5f)", CMidiverbCore::GetSourceName(nSource),
				      Tail[0], Tail[1], Tail[2]);
		}

		// Program change: PC 1 = program 2 (průchod), PC 99 se ignoruje
		CMidiverbCore Core(Rate);
		Core.SetMicrocode(Rom.data());
		Core.ShortMessage(Msg(0xC5, 1));
		Core.ShortMessage(Msg(0xC5, 99));
		Check(Core.GetProgram() == 1, "program change 1 -> program index %u", Core.GetProgram());
		Core.ShortMessage(Msg(0xB0, 106, 127));
		Check(Core.GetProgram() == 62, "CC 106 = 127 -> program index %u (63)", Core.GetProgram());

		const std::string Path = OutDir + "/midiverb_synthetic.wav";
		Check(WriteWav(Path, All, Rate), "%s", Path.c_str());
	}

	// 3 – zátěž
	void TestLoad(const std::vector<uint8_t>& Rom)
	{
		printf("3 load: 8 Pad voices + effect, 10 s at 48 kHz\n");
		constexpr unsigned Rate = 48000;
		CMidiverbCore Core(Rate);
		Core.SetMicrocode(Rom.data());
		Core.ShortMessage(Msg(0xB0, 102, 32));
		for (uint8_t n = 48; n < 48 + 8 * 3; n += 3)
			Core.ShortMessage(Msg(0x90, n, 90));
		std::vector<float> Buffer(256 * 2);
		const auto t0 = std::chrono::steady_clock::now();
		for (unsigned i = 0; i < Rate * 10 / 256; ++i)
			Core.Render(Buffer.data(), 256);
		const double nSec = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
		Check(Core.GetActiveVoices() == 8, "%u voices active", Core.GetActiveVoices());
		printf("        %.2f %% of a PC core (Pi 3 estimate x7-x14: %.0f-%.0f %%)\n", nSec * 10.0, nSec * 70.0, nSec * 140.0);

		// Jen efekt (DSP + analogová cesta)
		CMidiverbFx Fx(Rate);
		Fx.GetDSP().SetMicrocode(Rom.data());
		const auto t1 = std::chrono::steady_clock::now();
		for (unsigned i = 0; i < Rate * 10 / 256; ++i)
			Fx.Process(Buffer.data(), 256);
		const double nFx = std::chrono::duration<double>(std::chrono::steady_clock::now() - t1).count();
		printf("        effect only: %.2f %% of a PC core (Pi 3 estimate %.0f-%.0f %%)\n", nFx * 10.0, nFx * 70.0, nFx * 140.0);
	}

	bool LoadRom(const std::string& Path, std::vector<uint8_t>& Rom)
	{
		FILE* pFile = fopen(Path.c_str(), "rb");
		if (!pFile)
			return false;
		std::vector<uint8_t> Data(0x8000);
		const size_t nSize = fread(Data.data(), 1, Data.size(), pFile);
		fclose(pFile);
		// 27256 (32 KB): použitá je horní polovina (A14 na VCC), 27128 (16 KB) celý
		if (nSize != 0x8000 && nSize != 0x4000)
			return false;
		Rom.assign(Data.begin() + (nSize == 0x8000 ? 0x4000 : 0), Data.begin() + nSize);
		return true;
	}

	// 4 – skutečné ROM
	void TestRom(const std::string& RomPath, const char* pName, const std::string& OutDir)
	{
		std::vector<uint8_t> Rom;
		if (!LoadRom(RomPath, Rom))
		{
			printf("4 %s: %s not found, skipped\n", pName, RomPath.c_str());
			return;
		}
		printf("4 %s ROM: impulse responses of programs 1-63\n", pName);
		constexpr unsigned Rate = 48000;
		std::vector<float> Demo;
		bool bAllOk = true;
		for (unsigned p = 0; p < 64; ++p)
		{
			CMidiverbFx Fx(Rate);
			Fx.GetDSP().SetMicrocode(Rom.data());
			Fx.GetDSP().SetProgram(p);
			Fx.SetMix(1.0f);
			// Klik 1 ms (0,5) a 3 s odezvy
			std::vector<float> Out(Rate * 3 * 2, 0.0f);
			for (unsigned i = 0; i < Rate / 1000; ++i)
				Out[i * 2] = Out[i * 2 + 1] = 0.5f;
			Fx.Process(Out.data(), Rate * 3);

			// Obálka po 10 ms: první odraz (> -30 dB od špičky), pokles o 40 dB
			const unsigned nWin = Rate / 100, nWins = 300;
			std::vector<float> Env(nWins);
			float nMax = 0.0f;
			unsigned nMaxAt = 0;
			for (unsigned w = 0; w < nWins; ++w)
			{
				double e = 0.0;
				for (unsigned i = w * nWin; i < (w + 1) * nWin; ++i)
					e += double(Out[i * 2]) * Out[i * 2] + double(Out[i * 2 + 1]) * Out[i * 2 + 1];
				Env[w] = static_cast<float>(sqrt(e / (2 * nWin)));
				if (Env[w] > nMax)
				{
					nMax = Env[w];
					nMaxAt = w;
				}
			}
			unsigned nFirst = 0;
			while (nFirst < nWins && Env[nFirst] < nMax * 0.0316f)
				++nFirst;
			unsigned nDecay = nMaxAt;
			for (unsigned w = nMaxAt; w < nWins; ++w)
				if (Env[w] > nMax * 0.01f)
					nDecay = w;
			const TStats s = Stats(Out.data(), Out.size());
			if (p < 63)
			{
				printf("        prog %2u: first %4u ms, peak %4u ms, -40 dB at %4u ms, peak %.3f\n", p + 1, nFirst * 10,
				       nMaxAt * 10, nDecay * 10, s.nPeak);
				bAllOk = bAllOk && !s.bNaN && s.nPeak < 1.0f && s.nPeak > 0.001f;
			}
			else
				Check(s.nPeak < 0.01f, "program 64 (defeat) silent: peak %.4f", s.nPeak);

			if (p < 63 && p % 4 == 0)
			{
				Out.resize(Rate * 2 * 2);  // 2 s z každého 4. programu
				Demo.insert(Demo.end(), Out.begin(), Out.end());
			}
		}
		Check(bAllOk, "programs 1-63: no NaN, peak below 1, not silent");

		// Přetížení: zdroj s CC 105 = 127 (2x) a akord 8 not, všechny programy
		bool bOverOk = true;
		float nOverPeak = 0.0f;
		for (unsigned p = 0; p < 63; ++p)
		{
			CMidiverbCore Core(Rate);
			Core.SetMicrocode(Rom.data());
			Core.SetProgram(p);
			Core.ShortMessage(Msg(0xB0, 102, 32));
			Core.ShortMessage(Msg(0xB0, 105, 127));
			for (uint8_t n = 48; n < 72; n += 3)
				Core.ShortMessage(Msg(0x90, n, 127));
			std::vector<float> Out(Rate / 2 * 2);
			Core.Render(Out.data(), Rate / 2);
			const TStats s = Stats(Out.data(), Out.size());
			bOverOk = bOverOk && !s.bNaN;
			nOverPeak = std::fmax(nOverPeak, s.nPeak);
		}
		Check(bOverOk, "overdriven input, all programs: no NaN (peak %.3f before the engine limiter)", nOverPeak);

		// Hudební ukázka: Pluck přes programy 1, 9, 17, 33, 49 s mixem 0,5
		for (unsigned p : {0u, 8u, 16u, 32u, 48u})
		{
			CMidiverbCore Core(Rate);
			Core.SetMicrocode(Rom.data());
			Core.SetProgram(p);
			float nTail;
			const std::vector<float> Out = PlayChord(Core, Rate, nTail);
			Demo.insert(Demo.end(), Out.begin(), Out.end());
		}

		const std::string Path = OutDir + "/midiverb_" + pName + "_rom.wav";
		Check(WriteWav(Path, Demo, Rate), "%s", Path.c_str());
	}
}

int main(int argc, char** argv)
{
	const std::string OutDir = argc > 1 ? argv[1] : ".";
	const std::vector<uint8_t> Rom = MakeSyntheticMicrocode();

	TestDspPipeline(Rom);
	TestCore(Rom, OutDir);
	TestLoad(Rom);
	if (argc > 2)
	{
		TestRom(std::string(argv[2]) + "/mvobj_2-6-86.u51", "midiverb", OutDir);
		TestRom(std::string(argv[2]) + "/midifex_7-17-86.u51", "midifex", OutDir);
	}

	printf(g_nFailures ? "%d FAILURES\n" : "ALL OK\n", g_nFailures);
	return g_nFailures ? 1 : 0;
}
