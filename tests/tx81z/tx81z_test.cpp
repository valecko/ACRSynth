//
// tx81z_test.cpp
//
// ACRSynth: host test jádra enginu TX81Z (CTX81ZCore + ymfm OPZ / OPP, čtení bank
// SysEx) – bez Circle, v kontejneru mt32pi-build (tests/tx81z/build_tx81z_test.sh).
//
//   tx81z_test <out dir>
//
// Kontroly:
// - banka VMEM (32 hlasů) sestavená z vestavěných hlasů: hlasy a názvy shodné,
//   špatný kontrolní součet = odmítnutí; VCED + ACED (jeden hlas) = stejný hlas;
//   banka FB-01 (48 hlasů, nibbly, 6363 i 6360 B) a jeden hlas FB-01
// - pro oba čipy (OPZ 55,9 kHz, OPP 62,5 kHz): ticho bez not, ladění A4 čistým
//   sinem (±0,3 %), čistota převzorkování (zbytek po odečtení sinu), pevná
//   frekvence OPZ (55 Hz), každý vestavěný hlas zní a po uvolnění utichne,
//   velocity 40 tišší než 120, pitch bend +2 půltóny, knob CC 74 mění barvu,
//   8 not velocity 127 (špička), mono hlas = 1 kanál, AllSoundOff = ticho
// - zátěž: CPU na 1 s výstupu 48 kHz bez not a s 8 notami (nejlepší ze 3 běhů)
// - demo WAV <out dir>/tx81z_opz.wav, tx81z_opp.wav; testovací banky
//   <out dir>/tx81z_test_vmem.syx a tx81z_test_fb01.syx (ke zkoušce na SD kartě)
//
// Návratový kód 0 = vše OK, 1 = některá kontrola selhala.
//

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#include "synth/tx81z/tx81zcore.h"
#include "synth/tx81z/tx81zvoice.h"

namespace
{
	constexpr unsigned SampleRate = 48000;

	int nFailures = 0;

	void Check(bool bCondition, const char* pFormat, ...) __attribute__((format(printf, 2, 3)));
	void Check(bool bCondition, const char* pFormat, ...)
	{
		char Text[256];
		va_list Args;
		va_start(Args, pFormat);
		vsnprintf(Text, sizeof(Text), pFormat, Args);
		va_end(Args);
		printf("  [%s] %s\n", bCondition ? "OK" : "FAIL", Text);
		if (!bCondition)
			++nFailures;
	}

	uint32_t Msg(uint8_t nStatus, uint8_t nData1, uint8_t nData2 = 0)
	{
		return nStatus | (nData1 << 8) | (nData2 << 16);
	}

	void Render(CTX81ZCore& Core, float nSeconds, std::vector<float>& Out, double* pMicros = nullptr)
	{
		const size_t nFrames = static_cast<size_t>(nSeconds * SampleRate);
		const size_t nStart = Out.size();
		Out.resize(nStart + nFrames * 2);
		const auto Start = std::chrono::steady_clock::now();
		// po blocích 256 vzorků jako v mt32-pi
		for (size_t i = 0; i < nFrames; i += 256)
			Core.Render(&Out[nStart + i * 2], std::min<size_t>(256, nFrames - i));
		if (pMicros)
			*pMicros = std::chrono::duration<double, std::micro>(std::chrono::steady_clock::now() - Start).count();
	}

	std::vector<float> Render(CTX81ZCore& Core, float nSeconds, double* pMicros = nullptr)
	{
		std::vector<float> Out;
		Render(Core, nSeconds, Out, pMicros);
		return Out;
	}

	double Rms(const std::vector<float>& Buffer, size_t nFrom = 0)
	{
		double nSum = 0.0;
		size_t n = 0;
		for (size_t i = nFrom * 2; i < Buffer.size(); i += 2, ++n)
			nSum += Buffer[i] * Buffer[i];
		return n ? std::sqrt(nSum / n) : 0.0;
	}

	double Peak(const std::vector<float>& Buffer)
	{
		double nPeak = 0.0;
		for (float s : Buffer)
			nPeak = std::max(nPeak, static_cast<double>(std::fabs(s)));
		return nPeak;
	}

	// Kmitočet z průchodů nulou nahoru (lineární interpolace), levý kanál od nFrom
	double Frequency(const std::vector<float>& Buffer, size_t nFrom)
	{
		double nFirst = -1.0, nLast = -1.0;
		unsigned nCount = 0;
		for (size_t i = nFrom + 1; i < Buffer.size() / 2; ++i)
		{
			const float a = Buffer[2 * (i - 1)], b = Buffer[2 * i];
			if (a < 0.0f && b >= 0.0f)
			{
				const double t = (i - 1) + a / (a - b);
				if (nFirst < 0.0)
					nFirst = t;
				nLast = t;
				++nCount;
			}
		}
		return nCount > 1 ? (nCount - 1) * SampleRate / (nLast - nFirst) : 0.0;
	}

	unsigned ZeroCrossings(const std::vector<float>& Buffer, size_t nFrom, size_t nTo)
	{
		unsigned n = 0;
		for (size_t i = nFrom + 1; i < nTo && i < Buffer.size() / 2; ++i)
			if ((Buffer[2 * (i - 1)] < 0.0f) != (Buffer[2 * i] < 0.0f))
				++n;
		return n;
	}

	// Zbytek po odečtení nejlépe padnoucího sinu daného kmitočtu (dB vůči sinu)
	double ResidualDb(const std::vector<float>& Buffer, size_t nFrom, double nFreq)
	{
		double c = 0, s = 0, cc = 0, ss = 0, cs = 0;
		const size_t nEnd = Buffer.size() / 2;
		for (size_t i = nFrom; i < nEnd; ++i)
		{
			const double w = 2.0 * M_PI * nFreq * i / SampleRate;
			const double x = Buffer[2 * i];
			c += x * std::cos(w);
			s += x * std::sin(w);
			cc += std::cos(w) * std::cos(w);
			ss += std::sin(w) * std::sin(w);
			cs += std::cos(w) * std::sin(w);
		}
		const double nDet = cc * ss - cs * cs;
		const double a = (c * ss - s * cs) / nDet, b = (s * cc - c * cs) / nDet;
		double nSig = 0, nRes = 0;
		for (size_t i = nFrom; i < nEnd; ++i)
		{
			const double w = 2.0 * M_PI * nFreq * i / SampleRate;
			const double y = a * std::cos(w) + b * std::sin(w);
			nSig += y * y;
			const double r = Buffer[2 * i] - y;
			nRes += r * r;
		}
		return 10.0 * std::log10(nRes / nSig);
	}

	void WriteWav(const std::string& Path, const std::vector<float>& Buffer)
	{
		FILE* pFile = fopen(Path.c_str(), "wb");
		if (!pFile)
			return;
		const uint32_t nData = static_cast<uint32_t>(Buffer.size() * 2);
		auto U32 = [&](uint32_t n) { fwrite(&n, 4, 1, pFile); };
		auto U16 = [&](uint16_t n) { fwrite(&n, 2, 1, pFile); };
		fwrite("RIFF", 1, 4, pFile);
		U32(36 + nData);
		fwrite("WAVEfmt ", 1, 8, pFile);
		U32(16);
		U16(1);
		U16(2);
		U32(SampleRate);
		U32(SampleRate * 4);
		U16(4);
		U16(16);
		fwrite("data", 1, 4, pFile);
		U32(nData);
		for (float s : Buffer)
		{
			const int16_t n = static_cast<int16_t>(std::max(-1.0f, std::min(1.0f, s)) * 32767.0f);
			fwrite(&n, 2, 1, pFile);
		}
		fclose(pFile);
	}

	void WriteFile(const std::string& Path, const std::vector<uint8_t>& Data)
	{
		FILE* pFile = fopen(Path.c_str(), "wb");
		if (!pFile)
			return;
		fwrite(Data.data(), 1, Data.size(), pFile);
		fclose(pFile);
	}

	uint8_t Checksum(const uint8_t* p, size_t n)
	{
		unsigned nSum = 0;
		for (size_t i = 0; i < n; ++i)
			nSum += p[i];
		return static_cast<uint8_t>((0x100 - (nSum & 0xFF)) & 0x7F);
	}

	// Testovací hlas: čistý sinus (algoritmus 8, jen OP1 / C2 slyšet), ratio 1 nebo pevná frekvence
	TX81ZBank::TTXParams SineParams(bool bFix)
	{
		TX81ZBank::TTXParams P = {"Sine", 7, 0, 0, 0, 0, 0, 0, 0, 0, 0, 24, 2, 0, 0, 0, 0, {}};
		const uint8_t On[17] = {31, 0, 0, 15, 15, 0, 0, 0, 0, 99, 4, 3, 0, 0, 0, 0, 0};
		const uint8_t Off[17] = {31, 0, 0, 15, 15, 0, 0, 0, 0, 0, 4, 3, 0, 0, 0, 0, 0};
		memcpy(P.Op[0], On, 17);
		for (int i = 1; i < 4; ++i)
			memcpy(P.Op[i], Off, 17);
		if (bFix)
		{
			P.Op[0][10] = 12; // CRS 12 >> 2 = 3 → 48 Hz
			P.Op[0][12] = 1;  // FIX
			P.Op[0][14] = 7;  // FINE +7 Hz = 55 Hz
		}
		return P;
	}

	TTX81ZVoice VoiceFrom(const TX81ZBank::TTXParams& P)
	{
		uint8_t m[128];
		TX81ZBank::PackVMEMVoice(P, m);
		TTX81ZVoice v;
		TX81ZBank::ParseVMEMVoice(m, v);
		return v;
	}

	// FB-01: hlas 64 B (obraz registrů OPM) se sinem na OP1 (slot C2, offset 40)
	void FB01SineVoice(uint8_t* d, const char* pName)
	{
		memset(d, 0, 64);
		memcpy(d, pName, std::min<size_t>(7, strlen(pName)));
		d[8] = 0;        // LFO speed
		d[11] = 0x78;    // všechny operátory zapnuté
		d[12] = 0xC0 | 7; // L+P, FB 0, algoritmus 7
		d[15] = 0;       // transpozice
		for (int k = 0; k < 4; ++k)
		{
			uint8_t* b = d + 16 + 8 * k;
			b[0] = k == 3 ? 0 : 127; // TL (jen slot C2 = OP1)
			b[3] = 0x01;             // DT1 0, MUL 1
			b[4] = 31;               // AR
			b[5] = 0;                // D1R
			b[6] = 0;
			b[7] = 0x0F;             // SL 0, RR 15
		}
		d[59] = 2; // pitch bend ±2
	}

	std::vector<uint8_t> FB01Bank(const uint8_t Voices[48][64], bool bWith75)
	{
		std::vector<uint8_t> s;
		auto Nibbles = [&](const uint8_t* p, size_t n) {
			const size_t nStart = s.size();
			for (size_t i = 0; i < n; ++i)
			{
				s.push_back(p[i] & 15);
				s.push_back(p[i] >> 4);
			}
			s.push_back(Checksum(&s[nStart], n * 2));
		};
		if (bWith75)
			s = {0xF0, 0x43, 0x75, 0x00, 0x00, 0x00, 0x00, 0x00, 0x40};
		else
			s = {0xF0, 0x43, 0x00, 0x0C, 0x00, 0x40};
		uint8_t Header[32] = {'T', 'E', 'S', 'T', 'B', 'A', 'N', 'K'};
		Nibbles(Header, 32);
		for (int v = 0; v < 48; ++v)
		{
			s.push_back(0x01);
			s.push_back(0x00);
			Nibbles(Voices[v], 64);
		}
		s.push_back(0xF7);
		return s;
	}

	bool SameVoice(const TTX81ZVoice& a, const TTX81ZVoice& b)
	{
		return memcmp(&a, &b, sizeof(TTX81ZVoice)) == 0;
	}

	void TestBanks(const std::string& OutDir)
	{
		printf("== Banky SysEx\n");
		const size_t nBuiltin = TX81ZBank::GetBuiltinCount(TTX81ZChip::OPZ);
		Check(nBuiltin >= 8 && TX81ZBank::GetBuiltinCount(TTX81ZChip::OPP) >= 8, "vestavěné hlasy: OPZ %zu, OPP %zu", nBuiltin,
		      TX81ZBank::GetBuiltinCount(TTX81ZChip::OPP));

		// VMEM: 32 testovacích hlasů (sinus, každý druhý s pevnou frekvencí, různé
		// algoritmy, úrovně a vlny); očekávaný hlas = ParseVMEMVoice téhož obrazu
		std::vector<uint8_t> Bank = {0xF0, 0x43, 0x00, 0x04, 0x20, 0x00};
		std::vector<TTX81ZVoice> Expected;
		for (size_t v = 0; v < 32; ++v)
		{
			TX81ZBank::TTXParams P = SineParams(v % 2 == 1);
			char Name[16];
			snprintf(Name, sizeof(Name), "TEST %02zu", v + 1);
			P.pName = Name;
			P.Op[1][9] = static_cast<uint8_t>(v * 3); // OP2 OL různé pro každý hlas
			P.Op[2][15] = static_cast<uint8_t>(v % 8); // vlna OP3
			P.nAlg = static_cast<uint8_t>(v % 8);
			uint8_t m[128];
			TX81ZBank::PackVMEMVoice(P, m);
			Bank.insert(Bank.end(), m, m + 128);
			TTX81ZVoice Voice;
			TX81ZBank::ParseVMEMVoice(m, Voice);
			Expected.push_back(Voice);
		}
		Bank.push_back(Checksum(&Bank[6], 4096));
		Bank.push_back(0xF7);
		Check(Bank.size() == 4104, "VMEM má 4104 B");

		std::vector<TTX81ZVoice> Voices(48);
		TTX81ZChip Chip = TTX81ZChip::OPP;
		size_t n = TX81ZBank::Parse(Bank.data(), Bank.size(), Voices.data(), 48, Chip);
		bool bSame = n == 32;
		for (size_t v = 0; bSame && v < 32; ++v)
			bSame = SameVoice(Voices[v], Expected[v]);
		Check(bSame && Chip == TTX81ZChip::OPZ, "VMEM: 32 hlasů, OPZ, shodné (%zu)", n);
		Check(strcmp(Voices[4].Name, "TEST 05") == 0 && Voices[4].nAlgorithm == 4 && Voices[3].Op[2].nWave == 3,
		      "VMEM: název '%s', algoritmus %u, vlna OP3 %u", Voices[4].Name, Voices[4].nAlgorithm, Voices[3].Op[2].nWave);
		Check(Voices[1].Op[3].nFix == 1 && Voices[1].Op[3].nFixFreq == 3 && Voices[1].Op[3].nFine == 7,
		      "VMEM: pevná frekvence OP1 (slot C2) fix %u, freq %u, fine %u", Voices[1].Op[3].nFix, Voices[1].Op[3].nFixFreq,
		      Voices[1].Op[3].nFine);
		WriteFile(OutDir + "/tx81z_test_vmem.syx", Bank);

		std::vector<uint8_t> Bad = Bank;
		Bad[100] ^= 1;
		Check(TX81ZBank::Parse(Bad.data(), Bad.size(), Voices.data(), 48, Chip) == 0, "VMEM se špatným součtem odmítnuta");

		// VCED + ACED z hlasu 2 (pevná frekvence) a 4 (vlny)
		for (size_t v : {size_t(1), size_t(3)})
		{
			const uint8_t* m = &Bank[6 + 128 * v];
			std::vector<uint8_t> Vced = {0xF0, 0x43, 0x00, 0x03, 0x00, 0x5D};
			uint8_t d[93] = {};
			for (int k = 0; k < 4; ++k)
			{
				const uint8_t* p = m + 10 * k;
				uint8_t* o = d + 13 * k;
				o[0] = p[0]; o[1] = p[1]; o[2] = p[2]; o[3] = p[3]; o[4] = p[4]; o[5] = p[5];
				o[6] = (p[9] >> 3) & 3; o[7] = (p[6] >> 3) & 7; o[8] = (p[6] >> 6) & 1; o[9] = p[6] & 7;
				o[10] = p[7]; o[11] = p[8]; o[12] = p[9] & 7;
			}
			d[52] = m[40] & 7; d[53] = (m[40] >> 3) & 7; d[54] = m[41]; d[55] = m[42]; d[56] = m[43]; d[57] = m[44];
			d[58] = (m[40] >> 6) & 1; d[59] = m[45] & 3; d[60] = (m[45] >> 4) & 7; d[61] = (m[45] >> 2) & 3;
			d[62] = m[46]; d[63] = (m[48] >> 3) & 1; d[64] = m[47]; d[66] = m[49]; d[67] = m[50]; d[71] = m[51];
			d[72] = m[52];
			memcpy(d + 77, m + 57, 10);
			Vced.insert(Vced.end(), d, d + 93);
			Vced.push_back(Checksum(d, 93));
			Vced.push_back(0xF7);

			std::vector<uint8_t> Aced = {0xF0, 0x43, 0x00, 0x7E, 0x00, 0x21};
			const char* pId = "LM  8976AE";
			Aced.insert(Aced.end(), pId, pId + 10);
			for (int k = 0; k < 4; ++k)
			{
				const uint8_t* x = m + 73 + 2 * k;
				Aced.push_back((x[0] >> 3) & 1);
				Aced.push_back(x[0] & 7);
				Aced.push_back(x[1] & 15);
				Aced.push_back((x[1] >> 4) & 7);
				Aced.push_back((x[0] >> 4) & 3);
			}
			Aced.push_back(m[81] & 7);
			Aced.push_back(0);
			Aced.push_back(0);
			Aced.push_back(Checksum(&Aced[6], 33));
			Aced.push_back(0xF7);

			TTX81ZVoice FromVced, FromAced;
			memset(&FromAced, 0, sizeof(FromAced));
			bool bAced = false;
			const size_t nA = TX81ZBank::Parse(Aced.data(), Aced.size(), &FromAced, 1, Chip, &bAced);
			const size_t nV = TX81ZBank::Parse(Vced.data(), Vced.size(), &FromVced, 1, Chip);
			TX81ZBank::CopyAced(FromAced, FromVced);
			Check(nA == 0 && bAced && nV == 1 && SameVoice(FromVced, Expected[v]), "VCED (%zu B) + ACED (%zu B) hlasu %zu = hlas z VMEM",
			      Vced.size(), Aced.size(), v + 1);
		}

		// FB-01: 48 hlasů, různé TL modulátorů, algoritmy a názvy
		static uint8_t Fb[48][64];
		for (int v = 0; v < 48; ++v)
		{
			char Name[8];
			snprintf(Name, sizeof(Name), "FB%02d", v + 1);
			FB01SineVoice(Fb[v], Name);
			Fb[v][12] = static_cast<uint8_t>(0xC0 | (v % 8) << 3 | (v % 8));
			Fb[v][16] = static_cast<uint8_t>(v); // TL slotu M1
		}
		for (bool b75 : {true, false})
		{
			const std::vector<uint8_t> Fbank = FB01Bank(Fb, b75);
			n = TX81ZBank::Parse(Fbank.data(), Fbank.size(), Voices.data(), 48, Chip);
			Check(n == 48 && Chip == TTX81ZChip::OPP && strcmp(Voices[47].Name, "FB48") == 0 && Voices[10].Op[0].nTL == 10 &&
			          Voices[10].nAlgorithm == 2 && Voices[10].nFeedback == 2 && Voices[0].Op[3].nTL == 0 && Voices[0].nPBRange == 2,
			      "FB-01 banka %zu B: %zu hlasů, OPP, '%s', TL %u, ALG %u", Fbank.size(), n, Voices[47].Name, Voices[10].Op[0].nTL,
			      Voices[10].nAlgorithm);
			if (b75)
				WriteFile(OutDir + "/tx81z_test_fb01.syx", Fbank);
		}

		// FB-01 jeden hlas (139 B)
		std::vector<uint8_t> Single = {0xF0, 0x43, 0x75, 0x00, 0x08, 0x00, 0x00, 0x01, 0x00};
		for (int i = 0; i < 64; ++i)
		{
			Single.push_back(Fb[5][i] & 15);
			Single.push_back(Fb[5][i] >> 4);
		}
		Single.push_back(Checksum(&Single[9], 128));
		Single.push_back(0xF7);
		n = TX81ZBank::Parse(Single.data(), Single.size(), Voices.data(), 1, Chip);
		Check(n == 1 && strcmp(Voices[0].Name, "FB06") == 0, "FB-01 jeden hlas (%zu B): '%s'", Single.size(), Voices[0].Name);
	}

	void TestChip(TTX81ZChip ChipType, const std::string& OutDir, std::vector<float>& Demo)
	{
		const char* pName = ChipType == TTX81ZChip::OPZ ? "OPZ" : "OPP";
		printf("== %s\n", pName);
		CTX81ZCore Core(SampleRate);
		const bool bStart = Core.SetChip(ChipType);
		Check(bStart, "%s: start, nativní kmitočet %u Hz", pName, Core.GetNativeRate());

		Check(Rms(Render(Core, 0.2f)) < 1e-6, "%s: ticho bez not", pName);
		double nIdle = 1e30;
		for (int r = 0; r < 3; ++r)
		{
			double nMicros = 0.0;
			Render(Core, 1.0f, &nMicros);
			nIdle = std::min(nIdle, nMicros);
		}
		printf("  zátěž %s bez not: %.1f ms na 1 s výstupu (čip + převzorkování)\n", pName, nIdle / 1000.0);

		// ladění A4 a čistota převzorkování (čistý sinus)
		Core.SetVoice(VoiceFrom(SineParams(false)));
		Core.ShortMessage(Msg(0x90, 69, 127));
		std::vector<float> Out = Render(Core, 1.0f);
		double f = Frequency(Out, SampleRate / 10);
		Check(std::fabs(f / 440.0 - 1.0) < 0.003, "%s: A4 = %.2f Hz", pName, f);
		const double nRes = ResidualDb(Out, SampleRate / 10, f);
		Check(nRes < -50.0, "%s: zbytek po odečtení sinu %.1f dB (převzorkování, kvantování čipu)", pName, nRes);
		Check(Peak(Out) > 0.12, "%s: úroveň sinu %.3f (hlasitost 100)", pName, Peak(Out));

		// vysoký tón: alias z převzorkování (C8 = 4186 Hz, sinus)
		Core.ShortMessage(Msg(0x80, 69));
		Core.AllSoundOff();
		Core.ShortMessage(Msg(0x90, 108, 127));
		Out = Render(Core, 0.5f);
		f = Frequency(Out, SampleRate / 10);
		const double nResHigh = ResidualDb(Out, SampleRate / 10, f);
		Check(std::fabs(f / 4186.0 - 1.0) < 0.003 && nResHigh < -45.0, "%s: C8 = %.1f Hz, zbytek %.1f dB", pName, f, nResHigh);
		Core.AllSoundOff();

		// pitch bend +2 půltóny (rozsah hlasu 2)
		Core.ShortMessage(Msg(0x90, 69, 127));
		Core.ShortMessage(Msg(0xE0, 0x7F, 0x7F));
		Out = Render(Core, 0.6f);
		f = Frequency(Out, SampleRate / 10);
		Check(std::fabs(f / (440.0 * std::pow(2.0, 2.0 / 12.0)) - 1.0) < 0.004, "%s: pitch bend +2 = %.2f Hz", pName, f);
		Core.ShortMessage(Msg(0xE0, 0x00, 0x40));
		Core.AllSoundOff();

		// pevná frekvence (jen OPZ)
		if (ChipType == TTX81ZChip::OPZ)
		{
			Core.SetVoice(VoiceFrom(SineParams(true)));
			Core.ShortMessage(Msg(0x90, 60, 127));
			Out = Render(Core, 1.0f);
			f = Frequency(Out, SampleRate / 10);
			Core.AllSoundOff();
			Core.ShortMessage(Msg(0x90, 84, 127));
			std::vector<float> Out2 = Render(Core, 1.0f);
			const double f2 = Frequency(Out2, SampleRate / 10);
			Check(std::fabs(f - 55.0) < 0.5 && std::fabs(f2 - 55.0) < 0.5, "OPZ: pevná frekvence %.2f Hz (C4) / %.2f Hz (C6)", f, f2);
			Core.AllSoundOff();
		}

		// vestavěné hlasy: zní, po uvolnění utichnou
		const size_t nVoices = TX81ZBank::GetBuiltinCount(ChipType);
		for (size_t v = 0; v < nVoices; ++v)
		{
			TTX81ZVoice Voice;
			TX81ZBank::GetBuiltin(ChipType, v, Voice);
			Core.SetVoice(Voice);
			Render(Core, 0.05f);
			Core.ShortMessage(Msg(0x90, 60, 100));
			Core.ShortMessage(Msg(0x90, 64, 100));
			Core.ShortMessage(Msg(0x90, 67, 100));
			Out = Render(Core, 0.8f);
			const double nOn = Rms(Out);
			Core.ShortMessage(Msg(0x80, 60));
			Core.ShortMessage(Msg(0x80, 64));
			Core.ShortMessage(Msg(0x80, 67));
			Render(Core, 3.0f);
			const double nOff = Rms(Render(Core, 0.2f));
			Check(nOn > 0.01 && nOff < 1e-3, "%s: %-10s RMS %.3f, po uvolnění %.5f", pName, Voice.Name, nOn, nOff);
		}

		// velocity
		TTX81ZVoice Piano;
		TX81ZBank::GetBuiltin(ChipType, 0, Piano);
		Core.SetVoice(Piano);
		Core.ShortMessage(Msg(0x90, 60, 40));
		const double nSoft = Rms(Render(Core, 0.4f));
		Core.AllSoundOff();
		Core.ShortMessage(Msg(0x90, 60, 120));
		const double nLoud = Rms(Render(Core, 0.4f));
		Core.AllSoundOff();
		Check(nSoft < nLoud * 0.7, "%s: velocity 40 RMS %.3f < velocity 120 %.3f", pName, nSoft, nLoud);

		// knob CC 74 (úroveň modulátorů) mění barvu
		Core.ShortMessage(Msg(0x90, 60, 100));
		Out = Render(Core, 0.3f);
		const unsigned nZ64 = ZeroCrossings(Out, 0, Out.size() / 2);
		Core.AllSoundOff();
		Core.ShortMessage(Msg(0xB0, 74, 127));
		Core.ShortMessage(Msg(0x90, 60, 100));
		Out = Render(Core, 0.3f);
		const unsigned nZ127 = ZeroCrossings(Out, 0, Out.size() / 2);
		Core.AllSoundOff();
		Core.ShortMessage(Msg(0xB0, 74, 64));
		Check(nZ127 > nZ64 + 20, "%s: CC 74 = 127 jasnější (průchody nulou %u > %u)", pName, nZ127, nZ64);

		// akord 6 not E.Piano velocity 100: bez přebuzení čipu
		for (uint8_t n : {48, 55, 60, 64, 67, 72})
			Core.ShortMessage(Msg(0x90, n, 100));
		Out = Render(Core, 0.5f);
		Check(Peak(Out) < 0.95, "%s: akord 6 not E.Piano špička %.3f", pName, Peak(Out));
		Core.AllSoundOff();

		// polyfonie 8 not velocity 127 (hlas „Organ“ = 4 nosiče)
		TTX81ZVoice Organ;
		TX81ZBank::GetBuiltin(ChipType, 4, Organ);
		Core.SetVoice(Organ);
		for (uint8_t n : {48, 52, 55, 60, 64, 67, 72, 76})
			Core.ShortMessage(Msg(0x90, n, 127));
		Out = Render(Core, 0.5f);
		Check(Core.GetActiveVoices() == 8, "%s: 8 not = 8 kanálů (%u)", pName, Core.GetActiveVoices());
		// 32 nosičů naplno: čip saturuje jako originál (výstup ymfm omezený na 16 bitů)
		printf("  %s: špička 8 not Organ velocity 127: %.3f\n", pName, Peak(Out));
		// devátá nota ukradne nejstarší
		Core.ShortMessage(Msg(0x90, 84, 127));
		Check(Core.GetActiveVoices() == 8, "%s: 9. nota krade kanál (%u)", pName, Core.GetActiveVoices());

		// zátěž: 8 not, 1 s, nejlepší ze 3
		double nBest = 1e30;
		for (int r = 0; r < 3; ++r)
		{
			double nMicros = 0.0;
			Render(Core, 1.0f, &nMicros);
			nBest = std::min(nBest, nMicros);
		}
		printf("  zátěž %s: %.1f ms na 1 s výstupu (8 not)\n", pName, nBest / 1000.0);
		Core.AllSoundOff();
		const double nAfterOff = Rms(Render(Core, 0.1f));
		Check(nAfterOff < 1e-4, "%s: AllSoundOff = ticho (RMS %.6f)", pName, nAfterOff);

		// mono hlas (Sync Lead): dvě noty = jeden kanál, po uvolnění horní zpět na dolní
		TTX81ZVoice Lead;
		TX81ZBank::GetBuiltin(ChipType, 8, Lead);
		Core.SetVoice(Lead);
		Core.ShortMessage(Msg(0x90, 57, 100));
		Core.ShortMessage(Msg(0x90, 69, 100));
		Render(Core, 0.2f);
		const unsigned nMono = Core.GetActiveVoices();
		Core.ShortMessage(Msg(0x80, 69));
		Render(Core, 0.2f);
		Check(Lead.nMono && nMono == 1 && Core.GetActiveVoices() == 1, "%s: mono hlas %s = 1 kanál, legato zpět", pName, Lead.Name);
		Core.AllSoundOff();

		// demo: krátká fráze přes vestavěné hlasy
		const uint8_t Phrase[] = {48, 55, 60, 64, 67, 64, 60, 55};
		for (size_t v = 0; v < nVoices; ++v)
		{
			TTX81ZVoice Voice;
			TX81ZBank::GetBuiltin(ChipType, v, Voice);
			Core.SetVoice(Voice);
			const int nShift = Voice.nMono ? 12 : 0;
			for (uint8_t n : Phrase)
			{
				Core.ShortMessage(Msg(0x90, static_cast<uint8_t>(n + nShift), 100));
				Render(Core, 0.18f, Demo);
				Core.ShortMessage(Msg(0x80, static_cast<uint8_t>(n + nShift)));
			}
			Core.ShortMessage(Msg(0x90, 48, 90));
			Core.ShortMessage(Msg(0x90, 60, 90));
			Core.ShortMessage(Msg(0x90, 64, 90));
			Core.ShortMessage(Msg(0x90, 67, 90));
			Render(Core, 1.0f, Demo);
			for (uint8_t n : {48, 60, 64, 67})
				Core.ShortMessage(Msg(0x80, n));
			Render(Core, 0.6f, Demo);
		}
		WriteWav(OutDir + (ChipType == TTX81ZChip::OPZ ? "/tx81z_opz.wav" : "/tx81z_opp.wav"), Demo);
	}
}

int main(int argc, char** argv)
{
	const std::string OutDir = argc > 1 ? argv[1] : ".";

	TestBanks(OutDir);

	std::vector<float> DemoOPZ, DemoOPP;
	TestChip(TTX81ZChip::OPZ, OutDir, DemoOPZ);
	TestChip(TTX81ZChip::OPP, OutDir, DemoOPP);

	// FB-01 sinus z banky FB-01 na OPP: ladění A4 (takt 4 MHz)
	{
		printf("== FB-01 hlas na OPP\n");
		uint8_t d[64];
		FB01SineVoice(d, "SINE");
		TTX81ZVoice Voice;
		TX81ZBank::ParseFB01Voice(d, Voice);
		CTX81ZCore Core(SampleRate);
		Core.SetChip(TTX81ZChip::OPP);
		Core.SetVoice(Voice);
		Core.ShortMessage(Msg(0x90, 69, 127));
		std::vector<float> Out = Render(Core, 1.0f);
		const double f = Frequency(Out, SampleRate / 10);
		Check(std::fabs(f / 440.0 - 1.0) < 0.003, "FB-01 sinus A4 = %.2f Hz", f);
	}

	printf(nFailures ? "FAILED: %d\n" : "ALL OK\n", nFailures);
	return nFailures ? 1 : 0;
}
