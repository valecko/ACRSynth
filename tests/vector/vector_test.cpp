//
// vector_test.cpp
//
// ACRSynth: host test jádra enginu Vector (CVectorCore) – bez Circle, v kontejneru
// mt32pi-build (tests/vector/build_vector_test.sh).
//
//   vector_test <out dir>
//
// - ladění: sinus A4 = 440 Hz (48 kHz i 44,1 kHz), A5 = 880 Hz, pitch bend +2 půltóny
// - mipmapy: pila na C9 (8372 Hz) bez aliasu 3. harmonické (22884 Hz)
// - vektor: joystick X/Y (A sinus, C čtverec, B pila, D sinus) mění spektrum
//   (3. a 2. harmonická), mod wheel posune X, aftertouch Y, obálka vektoru A -> C
//   za 1 s, smyčka tam a zpět mění směr, LFO vektoru krouží
// - wave sequence: řada "Digi arp" (pila 0, +7, +12, +19 po 125 ms) – výška kroků
// - každý režim × každý preset: akord zní (RMS), bez NaN, špička < 1,5, po uvolnění ticho
// - velocity 40 tišší než 120, sustain drží, CC 120 ticho
// - zátěž: µs na 1 s výstupu s 8 hlasy pro každý preset
// - demo <out dir>/vector_demo.wav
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

#include "synth/vector/vectorcore.h"

namespace
{
	constexpr unsigned SampleRate = 48000;
	constexpr double Pi = 3.14159265358979;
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

	uint32_t Msg(uint8_t nStatus, uint8_t nData1, uint8_t nData2 = 0) { return nStatus | (nData1 << 8) | (nData2 << 16); }

	using TPreset = CVectorCore::TPreset;

	// Testovací preset: otevřený filtr, bez LFO a chorusu, okamžitá obálka, střed
	TPreset TestPreset(uint8_t a, uint8_t b, uint8_t c, uint8_t d)
	{
		TPreset P = {};
		P.pName = "Test";
		const uint8_t Waves[4] = {a, b, c, d};
		for (unsigned i = 0; i < 4; ++i)
			P.Osc[i] = {Waves[i], -1, 0, 0};
		for (auto& Point : P.Points)
			Point = {0, 0};
		P.nLoopStart = -1;
		P.nCutoff = 1.0f;
		P.FilterEnv = {0.001f, 0.1f, 1.0f, 0.05f};
		P.AmpEnv = {0.001f, 0.1f, 1.0f, 0.05f};
		P.nLFORate = 1.0f;
		return P;
	}

	// Mono (levý kanál) z core
	std::vector<float> RenderMono(CVectorCore& Core, double nSeconds, std::vector<float>* pStereo = nullptr)
	{
		const size_t nFrames = static_cast<size_t>(nSeconds * SampleRate);
		std::vector<float> Stereo(nFrames * 2);
		Core.Render(Stereo.data(), nFrames);
		std::vector<float> Mono(nFrames);
		for (size_t i = 0; i < nFrames; ++i)
			Mono[i] = Stereo[2 * i];
		if (pStereo)
			pStereo->insert(pStereo->end(), Stereo.begin(), Stereo.end());
		return Mono;
	}

	// Kmitočet z vzestupných průchodů nulou (lineární interpolace)
	double Frequency(const std::vector<float>& S, size_t nStart, size_t nEnd, unsigned nRate = SampleRate)
	{
		double nFirst = -1, nLast = -1;
		unsigned nCount = 0;
		for (size_t i = std::max<size_t>(nStart, 1); i < nEnd && i < S.size(); ++i)
			if (S[i - 1] < 0.0f && S[i] >= 0.0f)
			{
				const double t = i - 1 + S[i - 1] / (S[i - 1] - S[i]);
				if (nFirst < 0)
					nFirst = t;
				nLast = t;
				++nCount;
			}
		return nCount > 1 ? (nCount - 1) * nRate / (nLast - nFirst) : 0.0;
	}

	// Amplituda složky f (Goertzel s Hannovým oknem)
	double Magnitude(const std::vector<float>& S, size_t nStart, size_t nLength, double f)
	{
		double re = 0, im = 0;
		for (size_t i = 0; i < nLength; ++i)
		{
			const double w = 0.5 - 0.5 * std::cos(2 * Pi * i / nLength);
			const double ph = 2 * Pi * f * i / SampleRate;
			re += S[nStart + i] * w * std::cos(ph);
			im += S[nStart + i] * w * std::sin(ph);
		}
		return std::sqrt(re * re + im * im) / nLength;
	}

	double Rms(const std::vector<float>& S, size_t nStart = 0, size_t nEnd = SIZE_MAX)
	{
		nEnd = std::min(nEnd, S.size());
		double n = 0;
		for (size_t i = nStart; i < nEnd; ++i)
			n += S[i] * S[i];
		return nEnd > nStart ? std::sqrt(n / (nEnd - nStart)) : 0.0;
	}

	double Db(double nRatio) { return 20.0 * std::log10(std::max(nRatio, 1e-12)); }

	void WriteWav(const std::string& Path, const std::vector<float>& S)
	{
		FILE* f = fopen(Path.c_str(), "wb");
		if (!f)
			return;
		auto Put32 = [f](uint32_t n) { fwrite(&n, 4, 1, f); };
		auto Put16 = [f](uint16_t n) { fwrite(&n, 2, 1, f); };
		const uint32_t nData = static_cast<uint32_t>(S.size() * 2);
		fwrite("RIFF", 1, 4, f);
		Put32(36 + nData);
		fwrite("WAVEfmt ", 1, 8, f);
		Put32(16);
		Put16(1);
		Put16(2);
		Put32(SampleRate);
		Put32(SampleRate * 4);
		Put16(4);
		Put16(16);
		fwrite("data", 1, 4, f);
		Put32(nData);
		for (float x : S)
		{
			const int16_t n = static_cast<int16_t>(std::max(-1.0f, std::min(x, 1.0f)) * 32767.0f);
			fwrite(&n, 2, 1, f);
		}
		fclose(f);
	}

	// Indexy vln (pořadí v vectordata.cpp)
	enum : uint8_t { Sine = 0, Triangle = 1, Saw = 2, Square = 3 };

	void TestTuning()
	{
		printf("Tuning\n");
		for (unsigned nRate : {48000u, 44100u})
		{
			CVectorCore Core(nRate);
			Core.Initialize(8);
			Core.LoadPreset(TestPreset(Sine, Sine, Sine, Sine));
			Core.ShortMessage(Msg(0x90, 69, 100));
			const size_t nFrames = nRate;
			std::vector<float> Stereo(nFrames * 2), Mono(nFrames);
			Core.Render(Stereo.data(), nFrames);
			for (size_t i = 0; i < nFrames; ++i)
				Mono[i] = Stereo[2 * i];
			const double f = Frequency(Mono, nRate / 10, nFrames, nRate);
			Check(std::fabs(f - 440.0) < 0.2, "A4 at %u Hz -> %.2f Hz", nRate, f);
		}

		CVectorCore Core(SampleRate);
		Core.Initialize(8);
		Core.LoadPreset(TestPreset(Sine, Sine, Sine, Sine));
		Core.ShortMessage(Msg(0x90, 81, 100));
		std::vector<float> S = RenderMono(Core, 0.5);
		double f = Frequency(S, 4800, S.size());
		Check(std::fabs(f - 880.0) < 0.4, "A5 -> %.2f Hz", f);
		Core.ShortMessage(Msg(0x80, 81));
		RenderMono(Core, 0.3);

		Core.ShortMessage(Msg(0xE0, 0x7F, 0x7F)); // +2 půltóny (bez kroku 8191/8192)
		Core.ShortMessage(Msg(0x90, 69, 100));
		S = RenderMono(Core, 0.5);
		f = Frequency(S, 4800, S.size());
		Check(std::fabs(f - 493.88) < 0.5, "A4 + bend 2 -> %.2f Hz (493.88)", f);
	}

	void TestAliasing()
	{
		printf("Band-limited tables\n");
		CVectorCore Core(SampleRate);
		Core.Initialize(8);
		TPreset P = TestPreset(Saw, Saw, Saw, Saw);
		Core.LoadPreset(P);
		Core.ShortMessage(Msg(0x90, 120, 127)); // C9 = 8372 Hz
		std::vector<float> S = RenderMono(Core, 0.5);
		const double nFund = Magnitude(S, 4800, 16384, 8372.0);
		const double nAlias = Magnitude(S, 4800, 16384, 48000.0 - 3 * 8372.0);
		Check(nFund > 0.01 && Db(nAlias / nFund) < -60.0, "C9 saw: alias of 3rd harmonic %.1f dB", Db(nAlias / nFund));

		CVectorCore Low(SampleRate);
		Low.Initialize(8);
		Low.LoadPreset(P);
		Low.ShortMessage(Msg(0x90, 45, 127)); // A2: pila má i vyšší harmonické
		S = RenderMono(Low, 0.5);
		const double n1 = Magnitude(S, 4800, 16384, 110.0), n10 = Magnitude(S, 4800, 16384, 1100.0);
		Check(std::fabs(Db(n10 / n1) + 20.0) < 1.5, "A2 saw: 10th harmonic %.1f dB (-20)", Db(n10 / n1));
	}

	// 3. harmonická / základ (dB) a 2. harmonická / základ
	void Harmonics(const std::vector<float>& S, size_t nStart, double f, double& n2, double& n3)
	{
		const double n1 = Magnitude(S, nStart, 8192, f);
		n2 = Db(Magnitude(S, nStart, 8192, 2 * f) / n1);
		n3 = Db(Magnitude(S, nStart, 8192, 3 * f) / n1);
	}

	void TestVector(std::vector<float>& Demo)
	{
		printf("Vector (X/Y, envelope, modulation)\n");
		CVectorCore Core(SampleRate);
		Core.Initialize(8);
		Core.LoadPreset(TestPreset(Sine, Saw, Square, Sine)); // A sinus, B pila, C čtverec, D sinus
		const double f = 220.0;
		double n2, n3;

		struct
		{
			uint8_t nX, nY;
			const char* pName;
		} Positions[] = {{0, 64, "A (X min)"}, {127, 64, "C (X max)"}, {64, 127, "B (Y max)"}, {64, 0, "D (Y min)"}};
		double Third[4], Second[4];
		for (unsigned i = 0; i < 4; ++i)
		{
			Core.ShortMessage(Msg(0xB0, CVectorCore::CCVectorX, Positions[i].nX));
			Core.ShortMessage(Msg(0xB0, CVectorCore::CCVectorY, Positions[i].nY));
			Core.ShortMessage(Msg(0x90, 57, 100));
			std::vector<float> S = RenderMono(Core, 0.4, &Demo);
			Harmonics(S, 4800, f, n2, n3);
			Third[i] = n3;
			Second[i] = n2;
			float x, y;
			Core.GetVectorPosition(x, y);
			printf("    %-10s x %+.2f y %+.2f  H2 %6.1f dB  H3 %6.1f dB\n", Positions[i].pName, x, y, n2, n3);
			Core.ShortMessage(Msg(0x80, 57));
			RenderMono(Core, 0.2, &Demo);
		}
		Check(Third[0] < -35 && Second[0] < -60, "A = sine (H2 %.1f, H3 %.1f dB)", Second[0], Third[0]);
		Check(std::fabs(Third[1] + 9.5) < 1.5 && Second[1] < -40, "C = square (H3 %.1f dB, -9.5)", Third[1]);
		Check(std::fabs(Second[2] + 6.0) < 1.5, "B = saw (H2 %.1f dB, -6)", Second[2]);
		Check(Third[3] < -35 && Second[3] < -60, "D = sine (H3 %.1f dB)", Third[3]);

		// Mod wheel posune X, aftertouch Y (joystick ve středu)
		Core.ShortMessage(Msg(0xB0, CVectorCore::CCVectorX, 64));
		Core.ShortMessage(Msg(0xB0, CVectorCore::CCVectorY, 64));
		Core.ShortMessage(Msg(0x90, 57, 100));
		Core.ShortMessage(Msg(0xB0, 1, 127));
		Core.ShortMessage(Msg(0xD0, 64));
		RenderMono(Core, 0.05);
		float x, y;
		Core.GetVectorPosition(x, y);
		Check(x > 0.99f && std::fabs(y - 0.5f) < 0.02f, "mod wheel -> X %+.2f, aftertouch 64 -> Y %+.2f", x, y);
		Core.ShortMessage(Msg(0xB0, 1, 0));
		Core.ShortMessage(Msg(0xD0, 0));
		Core.ShortMessage(Msg(0x80, 57));
		RenderMono(Core, 0.2);

		// Obálka vektoru: A -> C za 1 s, po uvolnění do D
		TPreset P = TestPreset(Sine, Saw, Square, Sine);
		P.Points[0] = {-1, 0};
		P.Points[1] = {1, 0};
		P.Points[2] = P.Points[3] = {1, 0};
		P.Points[4] = {0, -1};
		P.Times[0] = 1.0f;
		P.Times[3] = 0.2f;
		Core.LoadPreset(P);
		Core.ShortMessage(Msg(0x90, 57, 100));
		std::vector<float> S = RenderMono(Core, 0.5, &Demo);
		Core.GetVectorPosition(x, y);
		Check(std::fabs(x) < 0.05f, "envelope A -> C: X after 0.5 s %+.2f (0)", x);
		std::vector<float> S2 = RenderMono(Core, 1.0, &Demo);
		S.insert(S.end(), S2.begin(), S2.end());
		double nStart3, nEnd3;
		Harmonics(S, 0, f, n2, nStart3);
		Harmonics(S, static_cast<size_t>(1.2 * SampleRate), f, n2, nEnd3);
		Check(nStart3 < nEnd3 - 10 && std::fabs(nEnd3 + 9.5) < 1.5, "envelope: H3 %.1f dB at start, %.1f dB after 1.2 s", nStart3, nEnd3);
		Core.ShortMessage(Msg(0x80, 57));
		RenderMono(Core, 0.15);
		Core.GetVectorPosition(x, y);
		Check(y < -0.5f, "release -> point 4 (D): Y %+.2f", y);
		RenderMono(Core, 0.3);

		// Smyčka tam a zpět mezi body 1..3: X mění směr
		P.Points[1] = {-1, 0};
		P.Points[2] = {1, 0};
		P.Points[3] = {-1, 0};
		P.Times[0] = 0.01f;
		P.Times[1] = 0.25f;
		P.Times[2] = 0.25f;
		P.nLoopStart = 1;
		P.bLoopBackForth = true;
		Core.LoadPreset(P);
		Core.ShortMessage(Msg(0x90, 57, 100));
		unsigned nTurns = 0;
		float nPrev = -1.0f, nDir = 0.0f;
		for (int i = 0; i < 60; ++i)
		{
			RenderMono(Core, 0.025, &Demo);
			Core.GetVectorPosition(x, y);
			const float d = x - nPrev;
			if (std::fabs(d) > 0.01f)
			{
				if (nDir != 0.0f && (d > 0) != (nDir > 0))
					++nTurns;
				nDir = d;
			}
			nPrev = x;
		}
		Check(nTurns >= 4, "loop back and forth: %u turns in 1.5 s", nTurns);

		// Rychlost obálky (knob): 4× rychleji = více obratů
		Core.ShortMessage(Msg(0xB0, CVectorCore::CCVectorRate, 127));
		unsigned nFastTurns = 0;
		nDir = 0.0f;
		for (int i = 0; i < 60; ++i)
		{
			RenderMono(Core, 0.025);
			Core.GetVectorPosition(x, y);
			const float d = x - nPrev;
			if (std::fabs(d) > 0.01f)
			{
				if (nDir != 0.0f && (d > 0) != (nDir > 0))
					++nFastTurns;
				nDir = d;
			}
			nPrev = x;
		}
		Check(nFastTurns > nTurns * 2, "vector rate knob 127: %u turns (> 2 x %u)", nFastTurns, nTurns);
		Core.ShortMessage(Msg(0xB0, CVectorCore::CCVectorRate, 64));
		Core.ShortMessage(Msg(0x80, 57));
		RenderMono(Core, 0.3);

		// LFO vektoru: kruh (statický střed, hloubka 1)
		P = TestPreset(Sine, Saw, Square, Sine);
		P.nLFORate = 2.0f;
		P.nLFOVector = 1.0f;
		Core.LoadPreset(P);
		Core.ShortMessage(Msg(0x90, 57, 100));
		float nMinX = 1, nMaxX = -1, nMinY = 1, nMaxY = -1;
		for (int i = 0; i < 40; ++i)
		{
			RenderMono(Core, 0.0125, &Demo);
			Core.GetVectorPosition(x, y);
			nMinX = std::min(nMinX, x), nMaxX = std::max(nMaxX, x);
			nMinY = std::min(nMinY, y), nMaxY = std::max(nMaxY, y);
		}
		Check(nMinX < -0.9f && nMaxX > 0.9f && nMinY < -0.9f && nMaxY > 0.9f, "LFO circle X %+.2f..%+.2f Y %+.2f..%+.2f", nMinX,
		      nMaxX, nMinY, nMaxY);
		Core.ShortMessage(Msg(0x80, 57));
		RenderMono(Core, 0.3, &Demo);
	}

	void TestWaveSequence(std::vector<float>& Demo)
	{
		printf("Wave sequence\n");
		CVectorCore Core(SampleRate);
		Core.Initialize(8);
		TPreset P = TestPreset(Sine, Sine, Sine, Sine);
		P.Osc[0] = {0, 2, 0, 0}; // řada "Digi arp" na A
		P.Points[0] = P.Points[1] = P.Points[2] = P.Points[3] = P.Points[4] = {-1, 0};
		P.nCutoff = 0.85f;
		Core.LoadPreset(P);
		Check(std::strcmp(CVectorCore::Sequences[2].pName, "Digi arp") == 0, "sequence 2 = %s", CVectorCore::Sequences[2].pName);
		Core.ShortMessage(Msg(0x90, 57, 100));
		std::vector<float> S = RenderMono(Core, 1.1, &Demo);
		const double Expected[4] = {220.0, 329.63, 440.0, 659.26};
		const size_t nStep = SampleRate / 8; // 125 ms
		for (unsigned i = 0; i < 8; ++i)
		{
			const double nFreq = Frequency(S, i * nStep + nStep / 8, (i + 1) * nStep - nStep / 8);
			Check(std::fabs(nFreq - Expected[i % 4]) < Expected[i % 4] * 0.01, "step %u -> %.1f Hz (%.1f)", i, nFreq, Expected[i % 4]);
		}
		Core.ShortMessage(Msg(0x80, 57));
		RenderMono(Core, 0.3, &Demo);
	}

	void TestPresets(std::vector<float>& Demo)
	{
		printf("Presets (chord C-E-G, 1.5 s, release)\n");
		for (unsigned m = 0; m < CVectorCore::ModeCount; ++m)
		{
			const auto Mode = static_cast<CVectorCore::TMode>(m);
			CVectorCore Core(SampleRate);
			Core.Initialize(8);
			Core.SetMode(Mode);
			for (unsigned p = 0; p < CVectorCore::GetPresetCount(Mode); ++p)
			{
				Core.SetPreset(p);
				const char* pName = CVectorCore::GetPreset(Mode, p).pName;
				for (uint8_t n : {48, 60, 64, 67})
					Core.ShortMessage(Msg(0x90, n, 100));
				std::vector<float> Stereo;
				std::vector<float> S = RenderMono(Core, 1.5, &Stereo);
				for (uint8_t n : {48, 60, 64, 67})
					Core.ShortMessage(Msg(0x80, n));
				double nPeak = 0;
				bool bNaN = false;
				for (float x : Stereo)
				{
					bNaN |= !std::isfinite(x);
					nPeak = std::max(nPeak, static_cast<double>(std::fabs(x)));
				}
				const double nRms = Rms(S);
				std::vector<float> Tail;
				double nSeconds = 0;
				while (Core.GetActiveVoices() && nSeconds < 12.0)
				{
					RenderMono(Core, 0.1, &Tail);
					nSeconds += 0.1;
				}
				const std::vector<float> After = RenderMono(Core, 0.1);
				Check(!bNaN && nRms > 0.02 && nPeak < 1.5 && Rms(After) < 1e-5 && !Core.GetActiveVoices(),
				      "%-13s %-15s RMS %.3f peak %.2f, silent after %.1f s", CVectorCore::GetModeName(Mode), pName, nRms, nPeak,
				      nSeconds);
				if (p < 4)
					Demo.insert(Demo.end(), Stereo.begin(), Stereo.end());
			}
		}
	}

	void TestControls()
	{
		printf("Velocity, sustain, CC 120\n");
		CVectorCore Core(SampleRate);
		Core.Initialize(8);
		Core.SetPreset(0);
		Core.ShortMessage(Msg(0x90, 60, 40));
		const double nSoft = Rms(RenderMono(Core, 1.0), SampleRate / 2);
		Core.ShortMessage(Msg(0xB0, 120, 0));
		Core.ShortMessage(Msg(0x90, 60, 120));
		const double nLoud = Rms(RenderMono(Core, 1.0), SampleRate / 2);
		Check(nSoft < nLoud * 0.8, "velocity 40 RMS %.3f < velocity 120 RMS %.3f", nSoft, nLoud);
		Core.ShortMessage(Msg(0xB0, 120, 0));
		const double nOff = Rms(RenderMono(Core, 0.05));
		Check(nOff < 1e-6 && !Core.GetActiveVoices(), "CC 120 -> silence (RMS %.7f)", nOff);

		Core.SetPreset(5); // VS Bass: krátký release
		Core.ShortMessage(Msg(0xB0, 64, 127));
		Core.ShortMessage(Msg(0x90, 48, 100));
		RenderMono(Core, 0.2);
		Core.ShortMessage(Msg(0x80, 48));
		const double nHeld = Rms(RenderMono(Core, 1.0), SampleRate / 2);
		Core.ShortMessage(Msg(0xB0, 64, 0));
		RenderMono(Core, 1.5);
		const double nReleased = Rms(RenderMono(Core, 0.2));
		Check(nHeld > 0.01 && nReleased < 1e-5, "sustain holds (RMS %.3f), pedal up releases (RMS %.6f)", nHeld, nReleased);

		// 9 not na 8 hlasů: kradení, bez pádu
		for (uint8_t n = 50; n < 59; ++n)
			Core.ShortMessage(Msg(0x90, n, 100));
		RenderMono(Core, 0.1);
		Check(Core.GetActiveVoices() == 8, "9 notes -> %u voices (8)", Core.GetActiveVoices());
		Core.AllNotesOff();
	}

	void TestLoad()
	{
		printf("Load (8 voices, 1 s)\n");
		double nMax = 0;
		const char* pMax = "";
		for (unsigned m = 0; m < CVectorCore::ModeCount; ++m)
		{
			const auto Mode = static_cast<CVectorCore::TMode>(m);
			CVectorCore Core(SampleRate);
			Core.Initialize(8);
			Core.SetMode(Mode);
			for (unsigned p = 0; p < CVectorCore::GetPresetCount(Mode); ++p)
			{
				Core.SetPreset(p);
				for (uint8_t n : {36, 48, 55, 60, 64, 67, 71, 74})
					Core.ShortMessage(Msg(0x90, n, 100));
				std::vector<float> Buffer(256 * 2);
				RenderMono(Core, 0.2);
				const auto t0 = std::chrono::steady_clock::now();
				for (unsigned b = 0; b < SampleRate / 256; ++b)
					Core.Render(Buffer.data(), 256);
				const double nMicros =
				    std::chrono::duration<double, std::micro>(std::chrono::steady_clock::now() - t0).count() * 256.0 /
				    (SampleRate / 256 * 256);
				printf("    %-13s %-15s %6.0f us / 1 s (%u voices)\n", CVectorCore::GetModeName(Mode),
				       CVectorCore::GetPreset(Mode, p).pName, nMicros * SampleRate / 256.0, Core.GetActiveVoices());
				if (nMicros * SampleRate / 256.0 > nMax)
				{
					nMax = nMicros * SampleRate / 256.0;
					pMax = CVectorCore::GetPreset(Mode, p).pName;
				}
				Core.AllNotesOff();
			}
		}
		Check(nMax < 150000.0, "max %.1f ms / 1 s (%s); Pi 3 estimate 5-10x PC = %.0f-%.0f %% of a core", nMax / 1000, pMax,
		      nMax * 5 / 10000.0, nMax * 10 / 10000.0);
	}

	void TestInit()
	{
		printf("Initialization\n");
		const auto t0 = std::chrono::steady_clock::now();
		CVectorCore Core(SampleRate);
		const bool bOK = Core.Initialize(8);
		const double nMs = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
		Check(bOK, "Initialize (wave tables) in %.1f ms", nMs);
		Check(CVectorCore::GetPresetCount(CVectorCore::TMode::VS) >= 10 && CVectorCore::GetPresetCount(CVectorCore::TMode::WaveSequence) >= 6,
		      "%u VS presets, %u wave sequence presets", CVectorCore::GetPresetCount(CVectorCore::TMode::VS),
		      CVectorCore::GetPresetCount(CVectorCore::TMode::WaveSequence));
		for (unsigned i = 0; i < CVectorCore::WaveCount; ++i)
			if (!*CVectorCore::GetWaveName(i))
				Check(false, "wave %u has a name", i);
	}
}

int main(int argc, char** argv)
{
	const std::string OutDir = argc > 1 ? argv[1] : ".";
	std::vector<float> Demo;

	TestInit();
	TestTuning();
	TestAliasing();
	TestVector(Demo);
	TestWaveSequence(Demo);
	TestPresets(Demo);
	TestControls();
	TestLoad();

	WriteWav(OutDir + "/vector_demo.wav", Demo);
	printf("Demo: %s/vector_demo.wav (%.1f s)\n", OutDir.c_str(), Demo.size() / 2.0 / SampleRate);
	printf(nFailures ? "FAILED: %d\n" : "ALL OK\n", nFailures);
	return nFailures ? 1 : 0;
}
