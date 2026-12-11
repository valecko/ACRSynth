//
// tg100_test.cpp
//
// ACRSynth: host test jádra enginu TG100 (CTG100Core + port H8/520, GEW8 a YM3413
// z MAME) – bez Circle, v kontejneru mt32pi-build (tests/tg100/build_tg100_test.sh).
//
//   tg100_test <rom dir> <out dir>
//   tg100_test --norom
//
// Kontroly:
// - bez ROM: Start() odmítne chybějící ROM i špatné velikosti (obal pak hlásí
//   "Missing TG100 ROMs")
// - ROM: velikosti 128 kB a 2 MB, CRC32 8fb6139c a 01dc6954 (jako MAME)
// - náběh firmwaru do příjmu MIDI, text LCD, žádná nelegální instrukce, nemapovaný
//   je jen registr WCR 0xfff8 (v MAME také nezapojený), ticho bez not
// - ladění: A4 (nota 69) Square Lead a Flute = 440 Hz Goertzelem (±1,5 Hz)
// - GM program change: Acoustic Grand a Trumpet na stejné notě mají jiné spektrum
// - bicí na kanálu 10: nota 38 (snare) zní a je šumová
// - pan: CC 10 = 0 při vypnutém dozvuku (CC 91 = 0) dá levý kanál
// - kontrolery: které CC firmware zpracuje (rozdíl výstupu proti kontrolnímu
//   kanálu) – podklad pro profil knobů v src/controllermap.cpp
// - polyfonie: akord 16 not zapne alespoň 16 hlasů čipu, po note off utichne
// - zátěž: CPU na 1 s výstupu 48 kHz bez not a se 16 notami (nejlepší ze 3 běhů)
// - demo WAV <out dir>/tg100_demo.wav (stupnice, programy GM, bicí)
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

#include "synth/tg100/tg100core.h"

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
		return nStatus | (static_cast<uint32_t>(nData1) << 8) | (static_cast<uint32_t>(nData2) << 16);
	}

	// Render nSeconds do bufferu (stereo), volitelně doba výpočtu
	void Render(CTG100Core& Core, std::vector<float>& Out, double nSeconds, double* pMicros = nullptr)
	{
		const size_t nFrames = static_cast<size_t>(nSeconds * SampleRate);
		const size_t nBase = Out.size();
		Out.resize(nBase + nFrames * 2);
		const auto Start = std::chrono::steady_clock::now();
		for (size_t f = 0; f < nFrames; f += 256)
			Core.Render(&Out[nBase + f * 2], std::min<size_t>(256, nFrames - f));
		if (pMicros)
			*pMicros = std::chrono::duration<double, std::micro>(std::chrono::steady_clock::now() - Start).count();
	}

	double Peak(const std::vector<float>& Buffer, size_t nFrom = 0)
	{
		double nPeak = 0.0;
		for (size_t i = nFrom * 2; i < Buffer.size(); ++i)
			nPeak = std::max(nPeak, static_cast<double>(std::fabs(Buffer[i])));
		return nPeak;
	}

	// Podíl energie první diference (vysoké kmitočty) k energii signálu, levý kanál
	double Brightness(const std::vector<float>& Buffer, size_t nFrom = 0)
	{
		double nSignal = 0.0, nDiff = 0.0;
		for (size_t f = nFrom + 1; f < Buffer.size() / 2; ++f)
		{
			const double x = Buffer[f * 2], d = x - Buffer[(f - 1) * 2];
			nSignal += x * x;
			nDiff += d * d;
		}
		return nSignal > 0.0 ? nDiff / nSignal : 0.0;
	}

	// Výkon Goertzelem na kmitočtu f (levý kanál od nFrom, Hannovo okno)
	double Goertzel(const std::vector<float>& Buffer, size_t nFrom, double f)
	{
		const size_t nCount = Buffer.size() / 2 - nFrom;
		const double w = 2.0 * Pi * f / SampleRate, c = 2.0 * std::cos(w);
		double s1 = 0.0, s2 = 0.0;
		for (size_t n = 0; n < nCount; ++n)
		{
			const double nWin = 0.5 - 0.5 * std::cos(2.0 * Pi * n / (nCount - 1));
			const double s0 = Buffer[(nFrom + n) * 2] * nWin + c * s1 - s2;
			s2 = s1;
			s1 = s0;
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

	// Relativní síla harmonických 1..8 (spektrální „otisk“ tónu)
	std::vector<double> Harmonics(const std::vector<float>& Buffer, size_t nFrom, double f0)
	{
		std::vector<double> H;
		double nSum = 0.0;
		for (int h = 1; h <= 8; ++h)
		{
			H.push_back(std::sqrt(Goertzel(Buffer, nFrom, f0 * h)));
			nSum += H.back();
		}
		for (double& x : H)
			x = nSum > 0.0 ? x / nSum : 0.0;
		return H;
	}

	void WriteWav(const std::string& Path, const std::vector<float>& Buffer)
	{
		FILE* pFile = fopen(Path.c_str(), "wb");
		if (!pFile)
			return;
		const uint32_t nData = static_cast<uint32_t>(Buffer.size() * 2);
		auto Put32 = [&](uint32_t v) { fwrite(&v, 4, 1, pFile); };
		auto Put16 = [&](uint16_t v) { fwrite(&v, 2, 1, pFile); };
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

	double Energy(const std::vector<float>& Buffer, int nSide, size_t nFrom = 0)
	{
		double e = 0.0;
		for (size_t f = nFrom; f < Buffer.size() / 2; ++f)
			e += Buffer[f * 2 + nSide] * Buffer[f * 2 + nSide];
		return e;
	}

	std::vector<uint8_t> LoadFile(const char* pPath)
	{
		std::vector<uint8_t> Data;
		FILE* pFile = fopen(pPath, "rb");
		if (!pFile)
			return Data;
		uint8_t Buffer[65536];
		size_t n;
		while ((n = fread(Buffer, 1, sizeof(Buffer), pFile)) > 0)
			Data.insert(Data.end(), Buffer, Buffer + n);
		fclose(pFile);
		return Data;
	}

	void TestNoRom()
	{
		printf("No ROM\n");
		CTG100Core Core(SampleRate);
		Check(!Core.Start(nullptr, 0, nullptr, 0), "missing ROMs rejected");
		std::vector<uint8_t> Small(0x10000, 0), Wave(CTG100Core::WaveSize, 0);
		Check(!Core.Start(Small.data(), Small.size(), Wave.data(), Wave.size()), "64 kB firmware rejected (size)");
		std::vector<uint8_t> Fw(CTG100Core::FirmwareSize, 0);
		Check(!Core.Start(Fw.data(), Fw.size(), Small.data(), Small.size()), "64 kB wave ROM rejected (size)");
		Check(!Core.IsRunning(), "core not running");
		std::vector<float> Out;
		Render(Core, Out, 0.1);
		Check(Peak(Out) == 0.0, "render without ROM = silence");
	}

	// Jedna nota: render nSeconds od note on, note off, krátký dozvuk
	std::vector<float> PlayNote(CTG100Core& Core, uint8_t nChannel, uint8_t nProgram, uint8_t nNote, double nSeconds)
	{
		std::vector<float> Out;
		if (nChannel != 9)
			Core.ShortMessage(Msg(0xC0 | nChannel, nProgram));
		Render(Core, Out, 0.05);
		Out.clear();
		Core.ShortMessage(Msg(0x90 | nChannel, nNote, 100));
		Render(Core, Out, nSeconds);
		Core.ShortMessage(Msg(0x80 | nChannel, nNote, 64));
		std::vector<float> Tail;
		Render(Core, Tail, 1.0);
		return Out;
	}

	// Fázově necitlivé příznaky záznamu po oknech 20 ms: obálka (RMS L+P), vyvážení
	// (RMS L / (L+P)) a počet průchodů nulou levého kanálu (výška, vibrato)
	struct TFeatures
	{
		std::vector<double> Envelope, Balance, Crossings;
	};

	TFeatures Features(const std::vector<float>& Input)
	{
		// zarovnání na nástup noty (firmware zpracuje note on s proměnným zpožděním)
		size_t nOnset = 0;
		while (nOnset < Input.size() / 2 && std::fabs(Input[nOnset * 2]) < 0.005f && std::fabs(Input[nOnset * 2 + 1]) < 0.005f)
			++nOnset;
		const std::vector<float> Buffer(Input.begin() + nOnset * 2, Input.end());

		TFeatures F;
		const size_t nWindow = SampleRate / 50;
		for (size_t w = 0; (w + 1) * nWindow <= Buffer.size() / 2; ++w)
		{
			double l = 0.0, r = 0.0;
			double nFirst = -1.0, nLast = -1.0;
			unsigned nRising = 0;
			for (size_t f = w * nWindow; f < (w + 1) * nWindow; ++f)
			{
				l += Buffer[f * 2] * Buffer[f * 2];
				r += Buffer[f * 2 + 1] * Buffer[f * 2 + 1];
				// vzestupný průchod nulou s lineární interpolací času
				if (f > w * nWindow && Buffer[(f - 1) * 2] < 0.0f && Buffer[f * 2] >= 0.0f)
				{
					const double a = Buffer[(f - 1) * 2], b = Buffer[f * 2];
					const double t = (f - 1) + a / (a - b);
					if (nFirst < 0.0)
						nFirst = t;
					nLast = t;
					++nRising;
				}
			}
			l = std::sqrt(l / nWindow);
			r = std::sqrt(r / nWindow);
			F.Envelope.push_back(l + r);
			F.Balance.push_back(l + r > 1e-4 ? l / (l + r) : 0.5);
			// kmitočet okna (Hz) z period mezi prvním a posledním průchodem
			F.Crossings.push_back(l > 1e-3 && nRising > 2 ? (nRising - 1) * SampleRate / (nLast - nFirst) : 0.0);
		}
		return F;
	}

	// Kolísání kmitočtu (vibrato): směrodatná odchylka kmitočtů oken / průměr, jen
	// ustálená část noty (obálka nad 10 % maxima, bez prvních 100 ms)
	double PitchWobble(const TFeatures& F)
	{
		double nMax = 0.0;
		for (double e : F.Envelope)
			nMax = std::max(nMax, e);
		double nSum = 0.0, nSq = 0.0;
		unsigned n = 0;
		for (size_t w = 5; w < F.Crossings.size(); ++w)
			if (F.Crossings[w] > 0.0 && F.Envelope[w] > 0.1 * nMax)
			{
				const double f = F.Crossings[w];
				nSum += f;
				nSq += f * f;
				++n;
			}
		if (n < 3)
			return 0.0;
		const double nMean = nSum / n;
		return std::sqrt(std::max(0.0, nSq / n - nMean * nMean)) / nMean;
	}

	// Rozdíl příznaků: obálka relativně, vyvážení absolutně (jen okna, kde zní oba
	// záznamy), vibrato jako změna kolísání kmitočtu
	void Difference(const std::vector<float>& A, const std::vector<float>& B, double& nEnv, double& nBal, double& nPitch)
	{
		const TFeatures Fa = Features(A), Fb = Features(B);
		double nEnvDiff = 0.0, nEnvSum = 0.0, nBalDiff = 0.0;
		unsigned nBoth = 0;
		for (size_t w = 0; w < std::min(Fa.Envelope.size(), Fb.Envelope.size()); ++w)
		{
			nEnvDiff += std::fabs(Fa.Envelope[w] - Fb.Envelope[w]);
			nEnvSum += Fa.Envelope[w];
			if (Fa.Envelope[w] > 0.01 && Fb.Envelope[w] > 0.01)
			{
				nBalDiff += std::fabs(Fa.Balance[w] - Fb.Balance[w]);
				++nBoth;
			}
		}
		nEnv = nEnvSum > 0.0 ? nEnvDiff / nEnvSum : 0.0;
		nBal = nBoth ? nBalDiff / nBoth : 0.0;
		nPitch = std::fabs(PitchWobble(Fb) - PitchWobble(Fa));
	}

	// Nota 1 s + 1 s dozvuku na kanálu nChannel (záznam včetně dozvuku)
	std::vector<float> PlayWithTail(CTG100Core& Core, uint8_t nChannel, uint8_t nNote)
	{
		std::vector<float> Out;
		Core.ShortMessage(Msg(0x90 | nChannel, nNote, 100));
		Render(Core, Out, 1.0);
		Core.ShortMessage(Msg(0x80 | nChannel, nNote, 64));
		Render(Core, Out, 1.0);
		std::vector<float> Rest;
		Render(Core, Rest, 1.5);
		return Out;
	}

	bool TestWithRom(const std::string& RomDir, const std::string& OutDir)
	{
		printf("ROM %s\n", RomDir.c_str());
		const std::vector<uint8_t> Fw = LoadFile((RomDir + "/xk731c0.ic4").c_str());
		const std::vector<uint8_t> Wave = LoadFile((RomDir + "/xk992a0.ic6").c_str());
		Check(Fw.size() == CTG100Core::FirmwareSize, "firmware size %u B", static_cast<unsigned>(Fw.size()));
		Check(Wave.size() == CTG100Core::WaveSize, "wave ROM size %u B", static_cast<unsigned>(Wave.size()));
		if (Fw.size() != CTG100Core::FirmwareSize || Wave.size() != CTG100Core::WaveSize)
			return false;
		const uint32_t nFwCRC = CTG100Core::CRC32(Fw.data(), Fw.size());
		const uint32_t nWaveCRC = CTG100Core::CRC32(Wave.data(), Wave.size());
		Check(nFwCRC == CTG100Core::FirmwareCRC32, "firmware CRC32 %08x", nFwCRC);
		Check(nWaveCRC == CTG100Core::WaveCRC32, "wave ROM CRC32 %08x", nWaveCRC);

		CTG100Core Core(SampleRate);
		const auto BootStart = std::chrono::steady_clock::now();
		const bool bStarted = Core.Start(Fw.data(), Fw.size(), Wave.data(), Wave.size());
		const double nBootWall = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - BootStart).count();
		Check(bStarted, "firmware boot to MIDI receive: %u ms emulated, %.0f ms host", Core.GetBootMillis(), nBootWall);
		if (!bStarted)
			return false;

		// ticho (firmware mezitím dokončí uvítání na LCD)
		std::vector<float> Silence;
		Render(Core, Silence, 1.0);
		const double nSilencePeak = Peak(Silence);
		Check(nSilencePeak < 1e-3, "silence without notes (peak %.6f)", nSilencePeak);
		Check(strstr(Core.GetLCDText(), "GrandPno") != nullptr, "LCD '%s'", Core.GetLCDText());
		Check(Core.GetUnmappedAccesses() == 0 || Core.GetLastUnmappedAddress() == 0xfff8,
		      "unmapped accesses %u (last %05x = WCR, unmapped in MAME too)", Core.GetUnmappedAccesses(),
		      Core.GetLastUnmappedAddress());

		// ladění A4
		for (uint8_t nProgram : {80, 73})
		{
			const std::vector<float> Out = PlayNote(Core, 0, nProgram, 69, 1.5);
			const double f = GoertzelPeak(Out, SampleRate / 2, 440.0, 10.0);
			Check(std::fabs(f - 440.0) < 1.5 && Peak(Out) > 0.01, "A4 %s = %.2f Hz (peak %.3f)",
			      CTG100Core::GetProgramName(nProgram), f, Peak(Out));
		}

		// GM program change: jiný nástroj = jiné spektrum
		{
			const std::vector<float> Piano = PlayNote(Core, 0, 0, 60, 1.0);
			const std::vector<float> Trumpet = PlayNote(Core, 0, 56, 60, 1.0);
			const double f0 = 261.63;
			const std::vector<double> A = Harmonics(Piano, SampleRate / 4, f0);
			const std::vector<double> B = Harmonics(Trumpet, SampleRate / 4, f0);
			double nDistance = 0.0;
			for (size_t h = 0; h < A.size(); ++h)
				nDistance += std::fabs(A[h] - B[h]);
			Check(Peak(Piano) > 0.01 && Peak(Trumpet) > 0.01 && nDistance > 0.2,
			      "program change Acoustic Grand -> Trumpet: spectra differ (L1 %.2f, peaks %.3f / %.3f)", nDistance,
			      Peak(Piano), Peak(Trumpet));
		}

		// bicí na kanálu 10
		{
			const std::vector<float> Drum = PlayNote(Core, 9, 0, 38, 0.5);
			const std::vector<float> Melodic = PlayNote(Core, 0, 0, 38, 0.5);
			const double nDrum = Brightness(Drum), nMelodic = Brightness(Melodic);
			Check(Peak(Drum) > 0.01 && nDrum > 3.0 * nMelodic,
			      "channel 10 note 38 = snare (peak %.3f, brightness %.4f vs %.4f on channel 1)", Peak(Drum), nDrum, nMelodic);
		}

		// pan (CC 10) bez dozvuku: efekt LDSP by rozléval signál do obou kanálů
		{
			Core.ShortMessage(Msg(0xB0, 91, 0));
			Core.ShortMessage(Msg(0xB0, 93, 0));
			Core.ShortMessage(Msg(0xB0, 10, 0));
			const std::vector<float> Left = PlayNote(Core, 0, 80, 69, 0.5);
			Core.ShortMessage(Msg(0xB0, 10, 127));
			const std::vector<float> Right = PlayNote(Core, 0, 80, 69, 0.5);
			Core.ShortMessage(Msg(0xB0, 10, 64));
			const double nLL = Energy(Left, 0), nLR = Energy(Left, 1), nRL = Energy(Right, 0), nRR = Energy(Right, 1);
			Check(nLR < 0.1 * nLL && nRL < 0.1 * nRR, "CC 10 pan 0: L %.3f R %.3f, pan 127: L %.3f R %.3f", nLL, nLR, nRL, nRR);
		}

		// kontrolery: kanál 2+ (každé CC na svém kanálu), Square Lead, nota 69;
		// kontrolní kanál zahraje totéž dvakrát beze změny
		{
			struct
			{
				uint8_t nCC, nValue;
				const char* pName;
			} const Controls[] = {
				{1, 127, "Modulation"}, {7, 20, "Volume"},     {10, 0, "Pan"},       {11, 20, "Expression"},
				{64, 127, "Sustain"},   {71, 127, "Resonance"}, {72, 127, "Release"}, {73, 127, "Attack"},
				{74, 0, "Brightness"},  {91, 127, "Reverb"},   {93, 127, "Chorus"},
			};
			uint8_t nChannel = 1;
			// první nota po program change se liší (zahřátí), proto se zahraje navíc
			Core.ShortMessage(Msg(0xC0 | 12, 80));
			PlayWithTail(Core, 12, 69);
			const std::vector<float> C1 = PlayWithTail(Core, 12, 69);
			const std::vector<float> C2 = PlayWithTail(Core, 12, 69);
			double nCEnv, nCBal, nCPitch;
			Difference(C1, C2, nCEnv, nCBal, nCPitch);
			printf("  [MEASURE] control channel: envelope %.4f, balance %.4f, vibrato %.4f\n", nCEnv, nCBal, nCPitch);
			for (const auto& Control : Controls)
			{
				if (nChannel == 9)
					++nChannel; // kanál 10 = bicí
				Core.ShortMessage(Msg(0xC0 | nChannel, 80));
				PlayWithTail(Core, nChannel, 69);
				const std::vector<float> A = PlayWithTail(Core, nChannel, 69);
				Core.ShortMessage(Msg(0xB0 | nChannel, Control.nCC, Control.nValue));
				const std::vector<float> B = PlayWithTail(Core, nChannel, 69);
				if (Control.nCC == 64)
					Core.ShortMessage(Msg(0xB0 | nChannel, 64, 0));
				double nEnv, nBal, nPitch;
				Difference(A, B, nEnv, nBal, nPitch);
				const bool bHandled = nEnv > 3.0 * nCEnv + 0.05 || nBal > 3.0 * nCBal + 0.05 || nPitch > 3.0 * nCPitch + 0.002;
				printf("  [MEASURE] CC %3u %-10s = %3u: envelope %.4f, balance %.4f, vibrato %.4f (%s)\n", Control.nCC,
				       Control.pName, Control.nValue, nEnv, nBal, nPitch, bHandled ? "handled" : "ignored");
				++nChannel;
			}
			std::vector<float> Rest;
			Render(Core, Rest, 3.0);
		}

		// polyfonie
		{
			Core.ShortMessage(Msg(0xC0, 48));
			std::vector<float> Out;
			for (uint8_t n = 0; n < 16; ++n)
				Core.ShortMessage(Msg(0x90, static_cast<uint8_t>(48 + 2 * n), 90));
			Render(Core, Out, 0.5);
			const unsigned nVoices = Core.GetActiveVoices();
			for (uint8_t n = 0; n < 16; ++n)
				Core.ShortMessage(Msg(0x80, static_cast<uint8_t>(48 + 2 * n), 64));
			Out.clear();
			Render(Core, Out, 4.0);
			const unsigned nAfter = Core.GetActiveVoices();
			std::vector<float> Last(Out.end() - SampleRate / 5 * 2, Out.end());
			Check(nVoices >= 16 && Peak(Last) < 1e-3, "16 notes: %u chip voices, after note off %u voices, tail peak %.6f",
			      nVoices, nAfter, Peak(Last));
		}

		// zátěž
		{
			double nIdle = 1e30, nBusy = 1e30;
			for (int r = 0; r < 3; ++r)
			{
				std::vector<float> Out;
				double nMicros;
				Render(Core, Out, 1.0, &nMicros);
				nIdle = std::min(nIdle, nMicros);
			}
			Core.ShortMessage(Msg(0xC0, 48));
			for (uint8_t n = 0; n < 16; ++n)
				Core.ShortMessage(Msg(0x90, static_cast<uint8_t>(48 + 2 * n), 90));
			unsigned nVoices = 0;
			for (int r = 0; r < 3; ++r)
			{
				std::vector<float> Out;
				double nMicros;
				Render(Core, Out, 1.0, &nMicros);
				nBusy = std::min(nBusy, nMicros);
				nVoices = std::max(nVoices, Core.GetActiveVoices());
			}
			for (uint8_t n = 0; n < 16; ++n)
				Core.ShortMessage(Msg(0x80, static_cast<uint8_t>(48 + 2 * n), 64));
			std::vector<float> Out;
			Render(Core, Out, 3.0);
			printf("  [MEASURE] load per 1 s of 48 kHz output: %.0f ms idle, %.0f ms with 16 notes (%u chip voices)\n",
			       nIdle / 1000.0, nBusy / 1000.0, nVoices);
		}

		Check(!Core.HasCrashed(), "no illegal instruction, %u MIDI bytes pending, %u overruns", Core.GetPendingMIDIBytes(),
		      Core.GetMIDIOverruns());

		// demo
		{
			std::vector<float> Demo;
			Core.ShortMessage(Msg(0xB0, 91, 40));
			Core.ShortMessage(Msg(0xC0, 0));
			for (uint8_t n : {60, 62, 64, 65, 67, 69, 71, 72})
			{
				Core.ShortMessage(Msg(0x90, n, 100));
				Render(Core, Demo, 0.25);
				Core.ShortMessage(Msg(0x80, n, 64));
			}
			Render(Core, Demo, 0.5);
			for (uint8_t nProgram : {4, 16, 24, 33, 40, 48, 56, 65, 73, 80, 88, 104})
			{
				Core.ShortMessage(Msg(0xC0, nProgram));
				Render(Core, Demo, 0.02);
				for (uint8_t n : {60, 64, 67})
					Core.ShortMessage(Msg(0x90, n, 100));
				Render(Core, Demo, 0.8);
				for (uint8_t n : {60, 64, 67})
					Core.ShortMessage(Msg(0x80, n, 64));
				Render(Core, Demo, 0.3);
			}
			for (int nBar = 0; nBar < 2; ++nBar)
				for (int nStep = 0; nStep < 8; ++nStep)
				{
					Core.ShortMessage(Msg(0x99, 42, 90));
					if (nStep % 4 == 0)
						Core.ShortMessage(Msg(0x99, 36, 110));
					if (nStep % 4 == 2)
						Core.ShortMessage(Msg(0x99, 38, 110));
					Render(Core, Demo, 0.15);
				}
			Render(Core, Demo, 1.5);
			printf("  [MEASURE] demo peak %.3f\n", Peak(Demo));
			WriteWav(OutDir + "/tg100_demo.wav", Demo);
		}
		return true;
	}
}

int main(int argc, char** argv)
{
	TestNoRom();
	if (argc >= 3)
		TestWithRom(argv[1], argv[2]);
	else if (argc < 2 || strcmp(argv[1], "--norom") != 0)
	{
		printf("usage: tg100_test <rom dir> <out dir> | --norom\n");
		return 1;
	}

	printf(nFailures ? "FAILED: %d\n" : "ALL OK\n", nFailures);
	return nFailures ? 1 : 0;
}
