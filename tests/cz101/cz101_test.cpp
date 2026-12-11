//
// cz101_test.cpp
//
// ACRSynth: host test jádra enginu CZ-101 (CCZ101Core + port uPD933 z MAME, čtení a
// zápis SysEx tónů CZ) – bez Circle, v kontejneru mt32pi-build
// (tests/cz101/build_cz101_test.sh).
//
//   cz101_test <out dir>
//
// Kontroly:
// - SysEx: každý vestavěný tón → zpráva 264 B → zpět stejný tón; formát 263 B
//   (odpověď CZ, příkaz 30) a CZ-1 (296 B, příkaz 21, s názvem); banka 16 zpráv
//   v jednom souboru; poškozená zpráva odmítnuta
// - ticho bez not; ladění A4 = 440 Hz čistým sinem (DCW 0) Goertzelem a z průchodů
//   nulou (±0,5 Hz); pitch bend +2 půltóny
// - každý vestavěný tón zní a po uvolnění utichne
// - polyfonie: tón s jednou linkou 8 not = 8 hlasů čipu, 9. nota krade; tón se dvěma
//   linkami 4 noty = 8 hlasů čipu
// - sustain pedál drží notu, velocity (knob CC 70 = 127) mění hlasitost
// - zátěž: CPU na 1 s výstupu 48 kHz bez not a s 8 notami (nejlepší ze 3 běhů)
// - demo WAV <out dir>/cz101_demo.wav (všechny vestavěné tóny), testovací banka
//   <out dir>/cz101_test_bank.syx (16 vestavěných tónů ve formátu CZ-101)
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

#include "synth/cz101/cz101core.h"
#include "synth/cz101/cz101voice.h"

namespace
{
	constexpr unsigned SampleRate = 48000;
	constexpr double Pi = 3.14159265358979323846;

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

	void Render(CCZ101Core& Core, float nSeconds, std::vector<float>& Out, double* pMicros = nullptr)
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

	std::vector<float> Render(CCZ101Core& Core, float nSeconds, double* pMicros = nullptr)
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

	// Výkon Goertzelem na kmitočtu f (levý kanál od nFrom, Hannovo okno)
	double Goertzel(const std::vector<float>& Buffer, size_t nFrom, double f)
	{
		const size_t n = Buffer.size() / 2 - nFrom;
		const double w = 2.0 * Pi * f / SampleRate;
		const double c = 2.0 * std::cos(w);
		double s1 = 0.0, s2 = 0.0;
		for (size_t i = 0; i < n; ++i)
		{
			const double nWin = 0.5 - 0.5 * std::cos(2.0 * Pi * i / (n - 1));
			const double s = Buffer[2 * (nFrom + i)] * nWin + c * s1 - s2;
			s2 = s1;
			s1 = s;
		}
		return s1 * s1 + s2 * s2 - c * s1 * s2;
	}

	// Nejsilnější kmitočet Goertzelem v okolí f0 (krok 0,05 Hz)
	double GoertzelPeak(const std::vector<float>& Buffer, size_t nFrom, double f0, double nSpan)
	{
		double nBest = f0, nBestPower = -1.0;
		for (double f = f0 - nSpan; f <= f0 + nSpan; f += 0.05)
		{
			const double nPower = Goertzel(Buffer, nFrom, f);
			if (nPower > nBestPower)
			{
				nBestPower = nPower;
				nBest = f;
			}
		}
		return nBest;
	}

	void WriteWav(const std::string& Path, const std::vector<float>& Buffer)
	{
		FILE* pFile = fopen(Path.c_str(), "wb");
		if (!pFile)
			return;
		const uint32_t nData = static_cast<uint32_t>(Buffer.size() * 2);
		auto Put32 = [&](uint32_t n) { fwrite(&n, 4, 1, pFile); };
		auto Put16 = [&](uint16_t n) { fwrite(&n, 2, 1, pFile); };
		fwrite("RIFF", 1, 4, pFile);
		Put32(36 + nData);
		fwrite("WAVEfmt ", 1, 8, pFile);
		Put32(16);
		Put16(1);
		Put16(2);
		Put32(SampleRate);
		Put32(SampleRate * 4);
		Put16(4);
		Put16(16);
		fwrite("data", 1, 4, pFile);
		Put32(nData);
		for (float s : Buffer)
		{
			const int n = static_cast<int>(std::max(-1.0f, std::min(1.0f, s)) * 32767.0f);
			Put16(static_cast<uint16_t>(static_cast<int16_t>(n)));
		}
		fclose(pFile);
	}

	bool SameTone(const TCZ101Tone& a, const TCZ101Tone& b)
	{
		TCZ101Tone x = a, y = b;
		memset(x.Name, 0, sizeof(x.Name));
		memset(y.Name, 0, sizeof(y.Name));
		return memcmp(&x, &y, sizeof(x)) == 0;
	}

	// Sinus: pila s DCW 0, jedna linka, bez vibrata
	TCZ101Tone SineTone(uint8_t nLineSelect = 0)
	{
		TCZ101Tone Tone;
		CZ101Tone::GetInit(Tone);
		Tone.nLineSelect = nLineSelect;
		for (auto& Line : Tone.Line)
		{
			Line.DCW.nEnd = 0;
			Line.DCW.nSustain = 0;
			Line.DCW.Level[0] = 0;
		}
		return Tone;
	}

	void TestSysEx(const std::string& OutDir)
	{
		printf("SysEx\n");
		const size_t nBuiltin = CZ101Tone::GetBuiltinCount();
		Check(nBuiltin >= 16, "%u built-in tones", static_cast<unsigned>(nBuiltin));

		std::vector<uint8_t> Bank;
		unsigned nSame = 0;
		for (size_t i = 0; i < nBuiltin; ++i)
		{
			TCZ101Tone Tone, Back;
			CZ101Tone::GetBuiltin(i, Tone);
			uint8_t Message[CZ101Tone::MessageSize];
			const size_t nSize = CZ101Tone::Encode(Tone, static_cast<uint8_t>(0x20 + i), Message, sizeof(Message));
			uint8_t nProgram = 0;
			if (nSize == 264 && CZ101Tone::ParseMessage(Message, nSize, Back, &nProgram) &&
			    nProgram == 0x20 + i && SameTone(Tone, Back))
				++nSame;
			if (i < 16)
				Bank.insert(Bank.end(), Message, Message + nSize);
		}
		Check(nSame == nBuiltin, "encode -> parse round trip %u/%u tones", nSame, static_cast<unsigned>(nBuiltin));

		std::vector<TCZ101Tone> Tones(CZ101Tone::MaxTones);
		const size_t nParsed = CZ101Tone::Parse(Bank.data(), Bank.size(), Tones.data(), Tones.size());
		Check(nParsed == 16, "bank of 16 messages (%u B) -> %u tones", static_cast<unsigned>(Bank.size()),
		      static_cast<unsigned>(nParsed));
		FILE* pFile = fopen((OutDir + "/cz101_test_bank.syx").c_str(), "wb");
		if (pFile)
		{
			fwrite(Bank.data(), 1, Bank.size(), pFile);
			fclose(pFile);
		}

		// odpověď CZ (příkaz 30 bez čísla tónu, 263 B)
		TCZ101Tone Tone, Back;
		CZ101Tone::GetBuiltin(5, Tone);
		uint8_t Message[CZ101Tone::MessageSize];
		CZ101Tone::Encode(Tone, 0x60, Message, sizeof(Message));
		std::vector<uint8_t> Reply(Message, Message + 6);
		Reply[5] = 0x30;
		Reply.insert(Reply.end(), Message + 7, Message + 264);
		uint8_t nProgram = 0;
		Check(Reply.size() == 263 && CZ101Tone::ParseMessage(Reply.data(), Reply.size(), Back, &nProgram) &&
		          nProgram == 0xFF && SameTone(Tone, Back),
		      "CZ reply format (263 B, command 30)");

		// CZ-1: 288 nibblů (16 B názvu navíc), příkaz 21
		std::vector<uint8_t> CZ1(Message, Message + 263);
		CZ1[5] = 0x21;
		const char* pName = "CZ-1 NAME TEST  ";
		for (unsigned i = 0; i < 16; ++i)
		{
			CZ1.push_back(static_cast<uint8_t>(pName[i] & 0x0F));
			CZ1.push_back(static_cast<uint8_t>(pName[i] >> 4));
		}
		CZ1.push_back(0xF7);
		const bool bCZ1 = CZ1.size() == 296 && CZ101Tone::ParseMessage(CZ1.data(), CZ1.size(), Back, &nProgram);
		Check(bCZ1 && strcmp(Back.Name, "CZ-1 NAME TEST") == 0 && SameTone(Tone, Back), "CZ-1 format (296 B) name '%s'",
		      bCZ1 ? Back.Name : "");

		// poškozená zpráva (chybí bajt)
		Check(!CZ101Tone::ParseMessage(Message, 263, Back), "truncated message rejected");
	}

	void TestTuning()
	{
		printf("Tuning\n");
		CCZ101Core Core(SampleRate);
		std::vector<float> Silence = Render(Core, 0.5f);
		Check(Peak(Silence) < 1e-6, "silence without notes (peak %.2g)", Peak(Silence));

		Core.SetTone(SineTone());
		Core.ShortMessage(Msg(0x90, 69, 100));
		std::vector<float> Out = Render(Core, 2.0f);
		const double nZero = Frequency(Out, SampleRate / 2);
		const double nGoertzel = GoertzelPeak(Out, SampleRate / 2, 440.0, 3.0);
		Check(std::fabs(nZero - 440.0) < 0.5 && std::fabs(nGoertzel - 440.0) < 0.5,
		      "A4 = %.2f Hz (zero crossings), %.2f Hz (Goertzel)", nZero, nGoertzel);
		const double nLevel = Rms(Out, SampleRate / 2);
		Check(nLevel > 0.05 && nLevel < 0.5, "sine level RMS %.3f", nLevel);

		Core.ShortMessage(Msg(0xE0, 0x7F, 0x7F)); // bend +2 půltóny
		Out = Render(Core, 1.0f);
		const double nBend = Frequency(Out, SampleRate / 4);
		Check(std::fabs(nBend / 440.0 - std::pow(2.0, 2.0 / 12)) < 0.003, "pitch bend +2 semitones: %.2f Hz", nBend);
		Core.ShortMessage(Msg(0xE0, 0x00, 0x40));
		Core.ShortMessage(Msg(0x80, 69));
		Out = Render(Core, 1.0f);
		Check(Rms(Out, SampleRate / 2) < 1e-4 && Core.GetActiveVoices() == 0, "note off -> silence, %u voices",
		      Core.GetActiveVoices());
	}

	void TestTones(std::vector<float>& Demo)
	{
		printf("Built-in tones\n");
		CCZ101Core Core(SampleRate);
		const uint8_t Chord[] = {48, 55, 60, 64};
		unsigned nSound = 0, nQuiet = 0;
		for (size_t i = 0; i < CZ101Tone::GetBuiltinCount(); ++i)
		{
			TCZ101Tone Tone;
			CZ101Tone::GetBuiltin(i, Tone);
			Core.SetTone(Tone);
			std::vector<float> Out;
			for (uint8_t n : Chord)
				Core.ShortMessage(Msg(0x90, n, 100));
			Render(Core, 1.2f, Out);
			const double nOn = Rms(Out);
			for (uint8_t n : Chord)
				Core.ShortMessage(Msg(0x80, n));
			Render(Core, 2.5f, Out);
			std::vector<float> Tail = Render(Core, 0.5f);
			const double nTail = Rms(Tail);
			Demo.insert(Demo.end(), Out.begin(), Out.end());
			if (nOn > 0.01)
				++nSound;
			if (nTail < 1e-4 && Core.GetActiveVoices() == 0)
				++nQuiet;
			else
				printf("    %s: RMS %.4f, tail %.6f, %u voices\n", Tone.Name, nOn, nTail, Core.GetActiveVoices());
			printf("    %-12s RMS %.3f peak %.3f\n", Tone.Name, nOn, Peak(Out));
		}
		const unsigned nCount = static_cast<unsigned>(CZ101Tone::GetBuiltinCount());
		Check(nSound == nCount, "%u/%u tones sound", nSound, nCount);
		Check(nQuiet == nCount, "%u/%u tones silent after release", nQuiet, nCount);
	}

	void TestPolyphony()
	{
		printf("Polyphony\n");
		CCZ101Core Core(SampleRate);
		Core.SetTone(SineTone(0));
		for (uint8_t n = 0; n < 8; ++n)
			Core.ShortMessage(Msg(0x90, static_cast<uint8_t>(60 + n), 100));
		Render(Core, 0.2f);
		Check(Core.GetActiveVoices() == 8 && Core.GetPolyphony() == 8, "line select 1: 8 notes = %u chip voices",
		      Core.GetActiveVoices());
		Core.ShortMessage(Msg(0x90, 72, 100));
		std::vector<float> Out = Render(Core, 0.2f);
		Check(Core.GetActiveVoices() == 8, "9th note steals (%u voices), peak %.3f", Core.GetActiveVoices(), Peak(Out));

		Core.SetTone(SineTone(3));
		for (uint8_t n = 0; n < 4; ++n)
			Core.ShortMessage(Msg(0x90, static_cast<uint8_t>(60 + n), 100));
		Render(Core, 0.2f);
		Check(Core.GetActiveVoices() == 8 && Core.GetPolyphony() == 4, "line select 1+2': 4 notes = %u chip voices",
		      Core.GetActiveVoices());

		// sustain pedál
		Core.SetTone(SineTone(0));
		Core.ShortMessage(Msg(0xB0, 64, 127));
		Core.ShortMessage(Msg(0x90, 60, 100));
		Render(Core, 0.1f);
		Core.ShortMessage(Msg(0x80, 60));
		Out = Render(Core, 0.5f);
		Check(Rms(Out) > 0.05 && Core.GetActiveVoices() == 1, "sustain pedal holds the note");
		Core.ShortMessage(Msg(0xB0, 64, 0));
		Render(Core, 1.0f);
		Check(Core.GetActiveVoices() == 0, "pedal up releases the note");

		// velocity (knob CC 70)
		Core.ShortMessage(Msg(0xB0, 70, 127));
		Core.ShortMessage(Msg(0x90, 60, 40));
		Out = Render(Core, 0.5f);
		const double nSoft = Rms(Out, SampleRate / 4);
		Core.ShortMessage(Msg(0x80, 60));
		Render(Core, 0.5f);
		Core.ShortMessage(Msg(0x90, 60, 120));
		Out = Render(Core, 0.5f);
		const double nLoud = Rms(Out, SampleRate / 4);
		Check(nSoft < nLoud * 0.7, "velocity 40 (%.3f) quieter than 120 (%.3f)", nSoft, nLoud);
		Core.ShortMessage(Msg(0x80, 60));
		Render(Core, 0.5f);

		// velocity z tónu CZ-1 (citlivost DCA 15) při knobu 0
		Core.ShortMessage(Msg(0xB0, 70, 0));
		TCZ101Tone VelTone = SineTone(0);
		VelTone.Line[0].nVelocityDCA = 15;
		Core.SetTone(VelTone);
		Core.ShortMessage(Msg(0x90, 60, 40));
		Out = Render(Core, 0.5f);
		const double nToneSoft = Rms(Out, SampleRate / 4);
		Core.ShortMessage(Msg(0x80, 60));
		Render(Core, 0.5f);
		Core.ShortMessage(Msg(0x90, 60, 120));
		Out = Render(Core, 0.5f);
		const double nToneLoud = Rms(Out, SampleRate / 4);
		Check(nToneSoft < nToneLoud * 0.7, "CZ-1 tone velocity 40 (%.3f) quieter than 120 (%.3f)", nToneSoft, nToneLoud);
		Core.ShortMessage(Msg(0x80, 60));

		Core.AllSoundOff();
		Out = Render(Core, 0.2f);
		Check(Rms(Out, SampleRate / 10) < 1e-4, "AllSoundOff -> silence");
	}

	void TestLoad()
	{
		printf("CPU load (1 s at 48 kHz)\n");
		double nIdle = 1e30, nBusy = 1e30;
		for (int r = 0; r < 3; ++r)
		{
			CCZ101Core Core(SampleRate);
			double nMicros;
			Render(Core, 1.0f, &nMicros);
			nIdle = std::min(nIdle, nMicros);
			TCZ101Tone Tone;
			CZ101Tone::GetBuiltin(0, Tone); // Brass (1+1', 4 noty = 8 hlasů)
			Core.SetTone(Tone);
			for (uint8_t n = 0; n < 8; ++n)
				Core.ShortMessage(Msg(0x90, static_cast<uint8_t>(48 + 3 * n), 100));
			Render(Core, 1.0f, &nMicros);
			nBusy = std::min(nBusy, nMicros);
		}
		printf("  idle %.1f ms (%.1f %%), 8 chip voices %.1f ms (%.1f %%)\n", nIdle / 1000.0, nIdle / 10000.0,
		       nBusy / 1000.0, nBusy / 10000.0);
		Check(nBusy < 200000.0, "8 voices under 20 %% of one PC core");
	}
}

int main(int argc, char** argv)
{
	const std::string OutDir = argc > 1 ? argv[1] : ".";

	TestSysEx(OutDir);
	TestTuning();
	std::vector<float> Demo;
	TestTones(Demo);
	WriteWav(OutDir + "/cz101_demo.wav", Demo);
	TestPolyphony();
	TestLoad();

	printf("%s (%d failures)\n", nFailures ? "FAILED" : "ALL OK", nFailures);
	return nFailures ? 1 : 0;
}
