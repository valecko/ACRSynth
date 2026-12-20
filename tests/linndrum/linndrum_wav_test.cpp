// Host test enginu LinnDrum (CLinnDrumAudio + CLinnDrumCore, bez Circle).
//
//   linndrum_wav_test <výstupní složka> [<složka s ROM LinnDrum>]
//
// Část 1: companding DAC-76 (tabulka, symetrie, nula, monotonie, plný rozsah).
// Část 2: syntetické EPROM (sinus zakódovaný do bajtů DAC, 1 perioda na 32
//         vzorků) – výška = takt / 32 pro mux hlas, virbl a 5 výšek tomů,
//         výchozí takty podle MAME, knoby ladění, konec vzorku (délka podle
//         velikosti EPROM), tišší varianty (dělič mux, Iref virblu), hi-hat
//         otevřený / zavřený, panorama (kity, mix), tlumení VCF basu,
//         NaN a přebuzení, zátěž; ukázka linndrum_synthetic.wav.
// Část 3 (jen se složkou ROM): načtení souborů podle MAME (CRC32), všech 23
//         zvuků po sobě do linndrum_roms.wav, kontrola, že dumpované zvuky zní.
//
// Návratový kód: 0 = vše prošlo, 1 = chyba.

#include <chrono>
#include <cstdarg>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#include "synth/linndrum/linndrumaudio.h"
#include "synth/linndrum/linndrumcore.h"

namespace
{
	using A = CLinnDrumAudio;
	using C = CLinnDrumCore;

	constexpr unsigned Rate = 48000;
	int g_nErrors = 0;

	void Check(bool bOk, const char* pFormat, ...) __attribute__((format(printf, 2, 3)));
	void Check(bool bOk, const char* pFormat, ...)
	{
		char Text[256];
		va_list Args;
		va_start(Args, pFormat);
		vsnprintf(Text, sizeof(Text), pFormat, Args);
		va_end(Args);
		printf("  [%s] %s\n", bOk ? "OK" : "FAIL", Text);
		if (!bOk)
			++g_nErrors;
	}

	void WriteWav(const std::string& Path, const std::vector<float>& Stereo)
	{
		FILE* pFile = fopen(Path.c_str(), "wb");
		if (!pFile)
			return;
		const uint32_t nData = static_cast<uint32_t>(Stereo.size() * 2);
		auto Put32 = [&](uint32_t v) { fwrite(&v, 4, 1, pFile); };
		auto Put16 = [&](uint16_t v) { fwrite(&v, 2, 1, pFile); };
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
		for (float x : Stereo)
		{
			const float c = x > 1.0f ? 1.0f : (x < -1.0f ? -1.0f : x);
			Put16(static_cast<uint16_t>(static_cast<int16_t>(lrintf(c * 32767.0f))));
		}
		fclose(pFile);
	}

	// Nejbližší kód DAC-76 k hodnotě −1..1
	uint8_t EncodeDac(float x)
	{
		uint8_t nBest = 0;
		float nBestErr = 1e9f;
		for (int n = 0; n < 256; ++n)
		{
			const float e = fabsf(A::DecodeDac(static_cast<uint8_t>(n)) - x);
			if (e < nBestErr)
			{
				nBestErr = e;
				nBest = static_cast<uint8_t>(n);
			}
		}
		return nBest;
	}

	// Syntetická EPROM: na adrese 0 nula (jako originál), pak sinus s periodou nPeriod vzorků
	std::vector<uint8_t> SineRom(size_t nSize, unsigned nPeriod, float nAmp)
	{
		std::vector<uint8_t> Rom(nSize);
		for (size_t i = 0; i < nSize; ++i)
			Rom[i] = i == 0 ? 0x80 : EncodeDac(nAmp * sinf(2.0f * 3.14159265f * static_cast<float>(i) / nPeriod));
		return Rom;
	}

	std::vector<float> RenderFrames(C& Core, size_t nFrames)
	{
		std::vector<float> Out(nFrames * 2);
		Core.Render(Out.data(), nFrames);
		return Out;
	}

	// Frekvence z průchodů nulou (kanál nChannel, úsek od nStart)
	float MeasureFreq(const std::vector<float>& Out, unsigned nChannel, size_t nStart, size_t nLength)
	{
		int nCross = 0;
		size_t nFirst = 0, nLast = 0;
		for (size_t i = nStart + 1; i < nStart + nLength && i * 2 + nChannel < Out.size(); ++i)
		{
			const float a = Out[(i - 1) * 2 + nChannel], b = Out[i * 2 + nChannel];
			if (a < 0.0f && b >= 0.0f)
			{
				if (!nCross)
					nFirst = i;
				nLast = i;
				++nCross;
			}
		}
		if (nCross < 2)
			return 0.0f;
		return static_cast<float>(nCross - 1) * Rate / static_cast<float>(nLast - nFirst);
	}

	float Rms(const std::vector<float>& Out, unsigned nChannel, size_t nStart, size_t nLength)
	{
		double s = 0.0;
		size_t n = 0;
		for (size_t i = nStart; i < nStart + nLength && i * 2 + nChannel < Out.size(); ++i, ++n)
			s += Out[i * 2 + nChannel] * Out[i * 2 + nChannel];
		return n ? static_cast<float>(sqrt(s / n)) : 0.0f;
	}

	float Peak(const std::vector<float>& Out)
	{
		float p = 0.0f;
		for (float x : Out)
			p = fmaxf(p, fabsf(x));
		return p;
	}

	bool HasNaN(const std::vector<float>& Out)
	{
		for (float x : Out)
			if (!std::isfinite(x))
				return true;
		return false;
	}

	uint32_t Note(uint8_t nNote, uint8_t nVelocity, uint8_t nChannel = 9)
	{
		return 0x90u | nChannel | (static_cast<uint32_t>(nNote) << 8) | (static_cast<uint32_t>(nVelocity) << 16);
	}
	uint32_t CCMsg(uint8_t nCC, uint8_t nValue, uint8_t nChannel = 9)
	{
		return 0xB0u | nChannel | (static_cast<uint32_t>(nCC) << 8) | (static_cast<uint32_t>(nValue) << 16);
	}

	constexpr unsigned SinePeriod = 32;

	// Syntetické EPROM pro všechny oblasti (ride a crash s periodou 16 / 64 pro odlišení)
	struct TSyntheticRoms
	{
		std::vector<uint8_t> Data[A::NumRoms];
		TSyntheticRoms()
		{
			for (unsigned r = 0; r < A::NumRoms; ++r)
				Data[r] = SineRom(A::RomSize[r], SinePeriod, 0.9f);
		}
		void Attach(A& Audio) const
		{
			for (unsigned r = 0; r < A::NumRoms; ++r)
				Audio.SetRom(static_cast<A::TRom>(r), Data[r].data());
		}
	};

	void TestCompanding()
	{
		printf("Part 1: DAC-76 companding\n");
		Check(A::DecodeDac(0x00) == 0.0f && A::DecodeDac(0x80) == 0.0f, "codes 0x00 / 0x80 = 0");
		Check(fabsf(A::DecodeDac(0xFF) - 1.0f) < 1e-6f && fabsf(A::DecodeDac(0x7F) + 1.0f) < 1e-6f,
		      "full scale 0xFF = +1, 0x7F = -1 (8031 steps)");
		bool bSym = true, bMono = true;
		for (int n = 0; n < 128; ++n)
		{
			bSym &= A::DecodeDac(static_cast<uint8_t>(n)) == -A::DecodeDac(static_cast<uint8_t>(n | 0x80));
			if (n > 0)
				bMono &= A::DecodeDac(static_cast<uint8_t>(n | 0x80)) > A::DecodeDac(static_cast<uint8_t>((n - 1) | 0x80));
		}
		Check(bSym, "sign bit 7 symmetric");
		Check(bMono, "magnitude monotonic over chords and steps");
		// Krok segmentu 0 = 2/8031, segmentu 7 = 256/8031 (companding 1:128)
		const float nStep0 = A::DecodeDac(0x81) - A::DecodeDac(0x80);
		const float nStep7 = A::DecodeDac(0xF1) - A::DecodeDac(0xF0);
		Check(fabsf(nStep7 / nStep0 - 128.0f) < 0.01f, "chord 7 step / chord 0 step = %.1f (128)", nStep7 / nStep0);
	}

	void TestSynthetic(const std::string& OutDir)
	{
		printf("Part 2: synthetic EPROMs\n");
		TSyntheticRoms Roms;

		// Výchozí takty (MAME: mux trimr 25, virbl 25, tomy 60/50/40, konga 52/40)
		{
			A Audio(Rate);
			printf("  rates: mux %.0f Hz, snare %.0f Hz, toms %.0f/%.0f/%.0f Hz, congas %.0f/%.0f Hz\n", Audio.GetMuxRate(),
			       Audio.GetSnareRate(), Audio.GetTomRate(A::TomHiToms), Audio.GetTomRate(A::TomMidToms),
			       Audio.GetTomRate(A::TomLowToms), Audio.GetTomRate(A::TomHiConga), Audio.GetTomRate(A::TomLowConga));
			Check(Audio.GetMuxRate() > 20000 && Audio.GetMuxRate() < 30000, "mux sample rate %.0f Hz (MAME ~24.8 kHz)",
			      Audio.GetMuxRate());
			Check(Audio.GetSnareRate() > 20000 && Audio.GetSnareRate() < 27000, "snare sample rate %.0f Hz",
			      Audio.GetSnareRate());
			Check(Audio.GetTomRate(A::TomHiToms) > Audio.GetTomRate(A::TomMidToms) &&
			          Audio.GetTomRate(A::TomMidToms) > Audio.GetTomRate(A::TomLowToms) &&
			          Audio.GetTomRate(A::TomHiConga) > Audio.GetTomRate(A::TomLowConga),
			      "tom / conga pitches ordered by default knobs");
		}

		// Výška = takt / 32 (mux = ride, virbl, tom)
		{
			C Core(Rate);
			Roms.Attach(Core.GetAudio());
			A& Audio = Core.GetAudio();

			Core.ShortMessage(Note(51, 127)); // ride 1
			auto Out = RenderFrames(Core, Rate / 4);
			const float nRide = MeasureFreq(Out, 0, 1000, Rate / 5);
			const float nExpect = Audio.GetMuxRate() / SinePeriod;
			Check(fabsf(nRide / nExpect - 1.0f) < 0.005f, "ride pitch %.2f Hz = mux rate / 32 (%.2f)", nRide, nExpect);

			Core.ShortMessage(0xFF); // reset
			Core.ShortMessage(Note(38, 127));
			Out = RenderFrames(Core, Rate / 8);
			const float nSnare = MeasureFreq(Out, 0, 500, 3000);
			const float nSnareExpect = Audio.GetSnareRate() / SinePeriod;
			Check(fabsf(nSnare / nSnareExpect - 1.0f) < 0.005f, "snare pitch %.2f Hz = snare rate / 32 (%.2f)", nSnare,
			      nSnareExpect);

			// Knob SNARE na 100 %: takt nahoru
			Core.ShortMessage(CCMsg(C::KnobBaseCC + A::KnobSnare, 127));
			Core.ShortMessage(Note(38, 127));
			Out = RenderFrames(Core, Rate / 8);
			const float nSnareHi = MeasureFreq(Out, 0, 500, 2000);
			Check(nSnareHi > nSnare * 1.3f && fabsf(nSnareHi / (Audio.GetSnareRate() / SinePeriod) - 1.0f) < 0.01f,
			      "snare knob 127: %.1f Hz (rate %.0f Hz)", nSnareHi, Audio.GetSnareRate());

			// Trimr mux: ride jinak vysoko
			Core.ShortMessage(CCMsg(C::KnobBaseCC + A::KnobMuxTuning, 0));
			Core.ShortMessage(Note(51, 127));
			Out = RenderFrames(Core, Rate / 4);
			const float nRideLow = MeasureFreq(Out, 0, 1000, Rate / 5);
			Check(nRideLow < nRide && fabsf(nRideLow / (Audio.GetMuxRate() / SinePeriod) - 1.0f) < 0.01f,
			      "mux trimmer 0: ride %.1f Hz (rate %.0f Hz)", nRideLow, Audio.GetMuxRate());
			Core.ShortMessage(0xFF);

			// Tomy a konga: 5 výšek
			const uint8_t TomNotes[5] = {50, 47, 43, 63, 64};
			const A::TTomVoice TomVoices[5] = {A::TomHiToms, A::TomMidToms, A::TomLowToms, A::TomHiConga, A::TomLowConga};
			bool bTomsOk = true;
			for (int t = 0; t < 5; ++t)
			{
				Core.ShortMessage(Note(TomNotes[t], 127));
				Out = RenderFrames(Core, Rate / 10);
				const float f = MeasureFreq(Out, 0, 300, 3000);
				const float e = Audio.GetTomRate(TomVoices[t]) / SinePeriod;
				printf("    tom note %u: %.1f Hz (expected %.1f)\n", TomNotes[t], f, e);
				bTomsOk &= fabsf(f / e - 1.0f) < 0.01f;
			}
			Check(bTomsOk, "5 tom / conga pitches follow their rates");
		}

		// Konec vzorku: délka = velikost EPROM / takt
		{
			C Core(Rate);
			Roms.Attach(Core.GetAudio());
			A& Audio = Core.GetAudio();
			Core.ShortMessage(Note(56, 127)); // cowbell 4 KB
			const float nLength = A::RomSize[A::RomCowbell] / Audio.GetMuxRate();
			size_t nFrames = 0;
			while (Audio.GetActiveVoices() && nFrames < Rate)
			{
				RenderFrames(Core, 16);
				nFrames += 16;
			}
			const float nMeasured = static_cast<float>(nFrames) / Rate;
			Check(fabsf(nMeasured - nLength) < 0.002f, "cowbell ends after %.4f s (4096 / rate = %.4f s)", nMeasured, nLength);
			auto Out = RenderFrames(Core, Rate / 2);
			Check(Rms(Out, 0, Rate / 10, Rate / 10) < 1e-4f, "silence after sample end (rms %.2g)", Rms(Out, 0, Rate / 10, Rate / 10));

			// Crash 32 KB je 8× delší
			Core.ShortMessage(Note(49, 127));
			nFrames = 0;
			while (Audio.GetActiveVoices() && nFrames < 4 * Rate)
			{
				RenderFrames(Core, 64);
				nFrames += 64;
			}
			const float nCrash = static_cast<float>(nFrames) / Rate;
			Check(fabsf(nCrash - A::RomSize[A::RomCrash] / Audio.GetMuxRate()) < 0.003f, "crash ends after %.3f s (32768 samples)",
			      nCrash);

			// Opakovaný úder začne vzorek znovu
			Core.ShortMessage(Note(56, 127));
			RenderFrames(Core, Rate / 20);
			Core.ShortMessage(Note(56, 127));
			nFrames = 0;
			while (Audio.GetActiveVoices() && nFrames < Rate)
			{
				RenderFrames(Core, 16);
				nFrames += 16;
			}
			Check(fabsf(static_cast<float>(nFrames) / Rate - nLength) < 0.002f, "retrigger restarts the sample");
		}

		// Tišší varianty
		{
			C Core(Rate);
			Roms.Attach(Core.GetAudio());
			Core.ShortMessage(Note(51, 127));
			auto Loud = RenderFrames(Core, Rate / 4);
			Core.ShortMessage(0xFF);
			Core.ShortMessage(Note(51, 40));
			auto Soft = RenderFrames(Core, Rate / 4);
			const float r = Rms(Soft, 0, 2000, 6000) / Rms(Loud, 0, 2000, 6000);
			Check(fabsf(r - 0.2552f) < 0.01f, "ride velocity < 64: divider R60/R62 x%.3f (0.255)", r);

			// Zvon a tleskání vždy plně
			Core.ShortMessage(0xFF);
			Core.ShortMessage(Note(56, 127));
			auto Bell1 = RenderFrames(Core, Rate / 20);
			Core.ShortMessage(0xFF);
			Core.ShortMessage(Note(56, 20));
			auto Bell2 = RenderFrames(Core, Rate / 20);
			Check(fabsf(Rms(Bell1, 0, 500, 1500) / Rms(Bell2, 0, 500, 1500) - 1.0f) < 0.01f, "cowbell ignores velocity");

			// Virbl: tři úrovně proudem Iref
			float nLevels[3];
			const uint8_t Velocities[3] = {30, 70, 120};
			for (int i = 0; i < 3; ++i)
			{
				Core.ShortMessage(0xFF);
				Core.ShortMessage(Note(38, Velocities[i]));
				auto Out = RenderFrames(Core, Rate / 20);
				nLevels[i] = Rms(Out, 0, 500, 1500);
			}
			Check(nLevels[0] < nLevels[1] && nLevels[1] < nLevels[2], "snare 3/2/1 levels %.3f < %.3f < %.3f", nLevels[0],
			      nLevels[1], nLevels[2]);
		}

		// Hi-hat: zavřený utichne rychleji než otevřený, zavřený utne otevřený
		{
			C Core(Rate);
			Roms.Attach(Core.GetAudio());
			Core.ShortMessage(Note(46, 127));
			auto Open = RenderFrames(Core, Rate / 4);
			Core.ShortMessage(0xFF);
			Core.ShortMessage(Note(42, 127));
			auto Closed = RenderFrames(Core, Rate / 4);
			const float nOpen = Rms(Open, 0, Rate / 5, Rate / 50);
			const float nClosed = Rms(Closed, 0, Rate / 5, Rate / 50);
			Check(nClosed < nOpen * 0.1f, "closed hat after 200 ms %.4f << open %.4f", nClosed, nOpen);
			const float nStart = Rms(Closed, 0, 50, 200);
			Check(nStart > 0.5f * Rms(Open, 0, 50, 200), "closed hat starts at full level (556 hold)");

			// HIHAT DECAY 0 vs 127
			Core.ShortMessage(0xFF);
			Core.ShortMessage(CCMsg(C::KnobBaseCC + A::KnobHatDecay, 127));
			Core.ShortMessage(Note(42, 127));
			auto Long = RenderFrames(Core, Rate / 4);
			Check(Rms(Long, 0, Rate / 10, Rate / 50) > 2.0f * Rms(Closed, 0, Rate / 10, Rate / 50), "HIHAT DECAY knob lengthens closed hat");

			// Choke
			Core.ShortMessage(0xFF);
			Core.ShortMessage(Note(46, 127));
			RenderFrames(Core, Rate / 10);
			Core.ShortMessage(Note(42, 127));
			auto Choke = RenderFrames(Core, Rate / 4);
			Check(Rms(Choke, 0, Rate / 5, Rate / 50) < nOpen * 0.2f, "closed hat chokes open hat");
		}

		// Panorama: kit 0 uprostřed, kit 1 hi-hat vlevo a ride vpravo, pan 0 = jen vlevo
		{
			C Core(Rate);
			Roms.Attach(Core.GetAudio());
			Core.ShortMessage(Note(51, 127));
			auto Out = RenderFrames(Core, Rate / 10);
			Check(fabsf(Rms(Out, 0, 1000, 2000) - Rms(Out, 1, 1000, 2000)) < 1e-5f, "GM kit: ride centred");

			Core.ShortMessage(0xC9 | (1u << 8)); // program 2 na kanálu 10
			Check(Core.GetKit() == 1, "program change 1 -> GM stereo kit");
			Core.ShortMessage(Note(42, 127));
			Out = RenderFrames(Core, Rate / 20);
			const float nHatL = Rms(Out, 0, 500, 1000), nHatR = Rms(Out, 1, 500, 1000);
			Core.ShortMessage(Note(51, 127));
			Out = RenderFrames(Core, Rate / 20);
			const float nRideL = Rms(Out, 0, 500, 1000), nRideR = Rms(Out, 1, 500, 1000);
			Check(nHatL > nHatR && nRideR > nRideL, "stereo kit: hat L %.3f > R %.3f, ride R %.3f > L %.3f", nHatL, nHatR,
			      nRideR, nRideL);

			Core.ShortMessage(0xFF);
			Core.GetAudio().SetPan(A::MixRide, 0.0f);
			Core.ShortMessage(Note(51, 127));
			Out = RenderFrames(Core, Rate / 20);
			Check(Rms(Out, 1, 500, 1000) < 1e-6f && Rms(Out, 0, 500, 1000) > 0.01f, "pan 0 = left only");

			// Táhlo skupiny činelů na 0 ztiší ride
			Core.ShortMessage(CCMsg(C::FaderBaseCC + 5, 0));
			Core.ShortMessage(Note(51, 127));
			Out = RenderFrames(Core, Rate / 20);
			Check(Rms(Out, 0, 500, 1000) < 1e-6f && Rms(Out, 1, 500, 1000) < 1e-6f, "fader CC 115 = 0 mutes ride");
			Core.ShortMessage(CCMsg(C::FaderBaseCC + 5, 127));

			// Master volume
			Core.ShortMessage(0xFF);
			Core.ShortMessage(Note(51, 127));
			auto Full = RenderFrames(Core, Rate / 20);
			Core.ShortMessage(0xFF);
			Core.ShortMessage(CCMsg(C::MasterVolumeCC, 64));
			Core.ShortMessage(Note(51, 127));
			auto Half = RenderFrames(Core, Rate / 20);
			Check(Rms(Half, 0, 500, 1000) < 0.5f * Rms(Full, 0, 500, 1000), "master volume CC 118 attenuates");
		}

		// Kanál: notes jen na kanálu 10, kanál 0 = všechny
		{
			C Core(Rate);
			Roms.Attach(Core.GetAudio());
			Core.ShortMessage(Note(36, 127, 0));
			Check(Core.GetAudio().GetActiveVoices() == 0, "note on channel 1 ignored (channel = 10)");
			Core.SetChannel(0);
			Core.ShortMessage(Note(36, 127, 0));
			Check(Core.GetAudio().GetActiveVoices() == 1, "channel 0 = omni");

			// Kit LinnDrum keys: 23 zvuků od noty 36
			Core.SetKit(2);
			Check(Core.NoteToSound(2, 36, 1) == C::SoundBass1 && Core.NoteToSound(2, 58, 1) == C::SoundClaps &&
			          Core.NoteToSound(2, 59, 1) == C::SoundNone,
			      "LinnDrum keys: 36 = Bass 1 ... 58 = Claps");
		}

		// Basový buben: VCF propustí náběh, pak se zavře (sinus takt / 4 ≈ 6 kHz;
		// obálka se vybíjí přes 1M / 0,1 uF, ke 150 ms je mez pod 4 kHz)
		{
			C Core(Rate);
			Roms.Attach(Core.GetAudio());
			const std::vector<uint8_t> High = SineRom(A::RomSize[A::RomBass], 4, 0.9f);
			Core.GetAudio().SetRom(A::RomBass, High.data());
			Core.ShortMessage(Note(36, 127));
			auto Out = RenderFrames(Core, Rate / 5);
			const float nAttack = Rms(Out, 0, 50, 400);
			const float nLater = Rms(Out, 0, Rate * 3 / 20, 400);
			Check(nAttack > 3.0f * nLater, "bass VCF open on attack (%.3f) then closes (%.4f)", nAttack, nLater);
		}

		// Všech 10 jader najednou: NaN, špička, zátěž
		{
			C Core(Rate);
			Roms.Attach(Core.GetAudio());
			const uint8_t All[] = {36, 38, 42, 49, 51, 54, 56, 39, 69, 50};
			std::vector<float> Demo;
			bool bNaN = false;
			float nPeak = 0.0f;
			const auto t0 = std::chrono::steady_clock::now();
			const unsigned nSeconds = 10;
			for (unsigned b = 0; b < nSeconds * 8; ++b)
			{
				for (uint8_t n : All)
					Core.ShortMessage(Note(n, 127));
				auto Out = RenderFrames(Core, Rate / 8);
				bNaN |= HasNaN(Out);
				nPeak = fmaxf(nPeak, Peak(Out));
			}
			const double nSec = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
			Check(!bNaN, "no NaN / Inf with all 10 voice cores");
			printf("  peak with all cores at full volume: %.3f (engine gain 1.0 before soft limiter)\n", nPeak);
			Check(nPeak < 1.5f, "peak %.3f < 1.5 (soft limiter in CLinnDrumSynth handles the rest)", nPeak);
			printf("  load: %.1f ms for %u s of output = %.2f %% of one PC core\n", nSec * 1000.0, nSeconds,
			       100.0 * nSec / nSeconds);

			// Ukázka: všechny GM noty po sobě
			Core.ShortMessage(0xFF);
			const uint8_t Demo1[] = {36, 37, 38, 39, 42, 44, 46, 41, 45, 48, 49, 51, 54, 56, 62, 64, 69};
			for (uint8_t n : Demo1)
			{
				Core.ShortMessage(Note(n, 127));
				auto Out = RenderFrames(Core, Rate * 2 / 5);
				Demo.insert(Demo.end(), Out.begin(), Out.end());
			}
			WriteWav(OutDir + "/linndrum_synthetic.wav", Demo);
		}
	}

	bool ReadFileExact(const std::string& Path, uint8_t* pOut, size_t nSize)
	{
		FILE* pFile = fopen(Path.c_str(), "rb");
		if (!pFile)
			return false;
		const size_t n = fread(pOut, 1, nSize, pFile);
		const bool bEof = fgetc(pFile) == EOF;
		fclose(pFile);
		return n == nSize && bEof;
	}

	void TestRoms(const std::string& RomDir, const std::string& OutDir)
	{
		printf("Part 3: LinnDrum ROMs from %s\n", RomDir.c_str());
		std::vector<uint8_t> Data[A::NumRoms];
		for (unsigned r = 0; r < A::NumRoms; ++r)
			Data[r].assign(A::RomSize[r], 0);

		unsigned nLoaded = 0, nMissing = 0, nBadCrc = 0;
		for (const C::TRomFile& File : C::RomFiles)
		{
			uint8_t* p = Data[File.Region].data() + File.nOffset;
			if (!ReadFileExact(RomDir + "/" + File.pName, p, C::RomFileSize))
			{
				if (File.nCRC32)
				{
					printf("    missing %s\n", File.pName);
					++nMissing;
				}
				continue;
			}
			++nLoaded;
			const uint32_t nCrc = C::CRC32(p, C::RomFileSize);
			if (File.nCRC32 && nCrc != File.nCRC32)
			{
				printf("    %s: CRC32 %08x, expected %08x\n", File.pName, nCrc, File.nCRC32);
				++nBadCrc;
			}
		}
		if (!nLoaded)
		{
			printf("  no ROM files found, part 3 skipped\n");
			return;
		}
		Check(nMissing == 0, "all 28 dumped sample EPROMs present (%u files loaded)", nLoaded);
		Check(nBadCrc == 0, "CRC32 match MAME ROM_START");

		C Core(Rate);
		for (unsigned r = 0; r < A::NumRoms; ++r)
			Core.GetAudio().SetRom(static_cast<A::TRom>(r), Data[r].data());
		Core.SetKit(2); // tlačítka panelu
		std::vector<float> Demo;
		bool bAllSound = true, bNaN = false;
		for (unsigned s = 0; s < C::NumSounds; ++s)
		{
			Core.ShortMessage(Note(static_cast<uint8_t>(36 + s), 127));
			auto Out = RenderFrames(Core, Rate * 3 / 5);
			const float r = Rms(Out, 0, 0, Rate / 5) + Rms(Out, 1, 0, Rate / 5);
			const C::TSound Sound = static_cast<C::TSound>(s);
			const bool bDumped = Sound != C::SoundBass1 && Sound != C::SoundBass2 && Sound != C::SoundCabasa1 &&
			                     Sound != C::SoundCabasa2 && Sound != C::SoundClaps;
			printf("    %-11s rms %.4f%s\n", C::GetSoundName(Sound), r, bDumped ? "" : " (NO_DUMP in MAME)");
			if (bDumped)
				bAllSound &= r > 1e-3f;
			bNaN |= HasNaN(Out);
			Demo.insert(Demo.end(), Out.begin(), Out.end());
		}
		Check(bAllSound, "all dumped sounds audible");
		Check(!bNaN, "no NaN with ROM samples");
		printf("  peak %.3f\n", Peak(Demo));
		WriteWav(OutDir + "/linndrum_roms.wav", Demo);
	}
}

int main(int argc, char** argv)
{
	const std::string OutDir = argc > 1 ? argv[1] : ".";
	TestCompanding();
	TestSynthetic(OutDir);
	if (argc > 2)
		TestRoms(argv[2], OutDir);

	printf(g_nErrors ? "FAILED: %d error(s)\n" : "ALL OK\n", g_nErrors);
	return g_nErrors ? 1 : 0;
}
