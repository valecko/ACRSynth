// Host test enginu TR707 (CTR707Audio + CTR707Core, bez Circle).
//
//   tr707_wav_test <výstupní složka> [<složka s ROM TR-707>]
//
// Část 1: CRC32, VelocityToAccent, mapování not (GM kity a pady).
// Část 2: syntetické ROM (sinus, 1 perioda na 32 vzorků hlasu, ride 64) –
//         výška = takt / 32 pro všech 8 mux hlasů a činely, prokládané varianty
//         (bit 0 adresy), ladění knoby, konec vzorku, akcent z velocity,
//         táhla a MASTER VOLUME, panorama (kity), hi-hat otevřený / zavřený
//         a utnutí, start činelů po impulsu, kanál not, NaN a přebuzení,
//         zátěž; ukázka tr707_synthetic.wav.
// Část 3 (jen se složkou ROM): načtení 4 ROM podle MAME (CRC32), všech 15
//         zvuků po sobě do tr707_roms.wav, kontrola, že všechny zní.
//
// Návratový kód: 0 = vše prošlo, 1 = chyba.

#include <chrono>
#include <cmath>
#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#include "synth/tr707/tr707audio.h"
#include "synth/tr707/tr707core.h"

namespace
{
	using A = CTR707Audio;
	using C = CTR707Core;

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

	uint8_t SineByte(unsigned k, unsigned nPeriod, float nAmp)
	{
		return static_cast<uint8_t>(lrintf(128.0f + nAmp * 127.0f * sinf(2.0f * 3.14159265f * k / nPeriod)));
	}

	// Syntetické ROM: mux hlasy sinus s periodou 32 vzorků hlasu (prokládané
	// varianty: varianta 0 amplituda 0,9, varianta 1 amplituda 0,4), crash
	// perioda 32, ride 64
	struct TSyntheticRoms
	{
		std::vector<uint8_t> Data[A::NumRoms];
		TSyntheticRoms()
		{
			Data[A::RomVoices].resize(A::RomSize[A::RomVoices]);
			for (uint32_t a = 0; a < A::RomSize[A::RomVoices]; ++a)
			{
				const unsigned v = a >> 13;
				const bool bInterleaved = v == A::MuxBass || v == A::MuxSnare || v == A::MuxRimshot || v == A::MuxHandclap;
				const unsigned k = bInterleaved ? (a & 0x1FFF) >> 1 : a & 0x1FFF;
				const float nAmp = bInterleaved && (a & 1) ? 0.4f : 0.9f;
				// Poslední vzorek hlasu = ticho (DAC po konci drží poslední hodnotu)
				Data[A::RomVoices][a] = (a & 0x1FFF) >= 0x1FFE ? 0x80 : SineByte(k, SinePeriod, nAmp);
			}
			Data[A::RomCrash].resize(A::RomSize[A::RomCrash]);
			Data[A::RomRide].resize(A::RomSize[A::RomRide]);
			for (uint32_t a = 0; a < A::RomSize[A::RomCrash]; ++a)
			{
				Data[A::RomCrash][a] = SineByte(a, SinePeriod, 0.9f);
				Data[A::RomRide][a] = SineByte(a, 2 * SinePeriod, 0.9f);
			}
		}
		void Attach(A& Audio) const
		{
			for (unsigned r = 0; r < A::NumRoms; ++r)
				Audio.SetRom(static_cast<A::TRom>(r), Data[r].data());
		}
	};

	void TestBasics()
	{
		printf("Part 1: CRC32, accent, note maps\n");
		const char* pText = "123456789";
		Check(C::CRC32(reinterpret_cast<const uint8_t*>(pText), 9) == 0xCBF43926u, "CRC32 check value");
		Check(C::VelocityToAccent(1) == 24 && C::VelocityToAccent(127) == 63, "velocity 1 -> accent 24, 127 -> 63 (%u, %u)",
		      C::VelocityToAccent(1), C::VelocityToAccent(127));
		bool bMono = true;
		for (unsigned v = 2; v < 128; ++v)
			bMono &= C::VelocityToAccent(static_cast<uint8_t>(v)) >= C::VelocityToAccent(static_cast<uint8_t>(v - 1));
		Check(bMono, "accent monotonic in velocity");

		C Core(Rate);
		Check(Core.NoteToSound(0, 36) == C::SoundBass1 && Core.NoteToSound(0, 35) == C::SoundBass2 &&
		          Core.NoteToSound(0, 42) == C::SoundClosedHat && Core.NoteToSound(0, 46) == C::SoundOpenHat &&
		          Core.NoteToSound(0, 49) == C::SoundCrash && Core.NoteToSound(0, 51) == C::SoundRide &&
		          Core.NoteToSound(0, 56) == C::SoundCowbell && Core.NoteToSound(0, 54) == C::SoundTambourine,
		      "GM map");
		Check(Core.NoteToSound(0, 60) == C::SoundNone && Core.NoteToSound(1, 34) == C::SoundNone, "unmapped notes silent");
		Check(Core.NoteToSound(2, 36) == C::SoundBass1 && Core.NoteToSound(2, 51) == C::SoundRide &&
		          Core.NoteToSound(2, 52) == C::SoundNone && Core.NoteToSound(2, 35) == C::SoundNone,
		      "TR-707 pads 36-51");
		bool bNames = true;
		for (unsigned s = 0; s < C::NumSounds; ++s)
			bNames &= strlen(C::GetSoundName(static_cast<C::TSound>(s))) > 0 && strlen(C::GetSoundName(static_cast<C::TSound>(s))) <= 13;
		Check(bNames, "sound names 1-13 characters (LCD)");
	}

	// Úder zvuku na čerstvém jádře, render nFrames
	std::vector<float> Hit(const TSyntheticRoms& Roms, uint8_t nNote, uint8_t nVelocity, size_t nFrames,
	                       unsigned nKit = 0, uint8_t nTuneCC = 0, uint8_t nTuneValue = 64)
	{
		C Core(Rate);
		Roms.Attach(Core.GetAudio());
		Core.SetKit(nKit);
		if (nTuneCC)
			Core.ShortMessage(CCMsg(nTuneCC, nTuneValue));
		Core.ShortMessage(Note(nNote, nVelocity));
		return RenderFrames(Core, nFrames);
	}

	void TestSynthetic(const std::string& OutDir)
	{
		printf("Part 2: synthetic ROMs\n");
		const TSyntheticRoms Roms;

		// Výška a ladění: GM nota, hlas, CC knobu
		struct TPitch
		{
			const char* pName;
			uint8_t nNote;
			unsigned nVoice;
			uint8_t nKnob;
		};
		const TPitch Pitch[] = {
			{"bass", 36, A::MuxBass, 102},     {"snare", 38, A::MuxSnare, 103},   {"low tom", 41, A::MuxLowTom, 104},
			{"mid tom", 45, A::MuxMidTom, 104}, {"hi tom", 50, A::MuxHiTom, 104}, {"rimshot", 37, A::MuxRimshot, 105},
			{"handclap", 39, A::MuxHandclap, 106}, {"open hat", 46, A::MuxHiHat, 107},
			{"crash", 49, A::NumMuxVoices + A::CymbalCrash, 108}, {"ride", 51, A::NumMuxVoices + A::CymbalRide, 109},
		};
		for (const TPitch& p : Pitch)
		{
			C Probe(Rate);
			const float nRate = Probe.GetAudio().GetVoiceRate(p.nVoice);
			const float nExpected = nRate / (p.nVoice == A::NumMuxVoices + A::CymbalRide ? 2 * SinePeriod : SinePeriod);
			auto Out = Hit(Roms, p.nNote, 127, Rate / 5);
			const float f = MeasureFreq(Out, 0, Rate / 100, Rate / 20);
			Check(fabsf(f - nExpected) < nExpected * 0.02f, "%-8s %.0f Hz (expected %.0f = %.0f Hz / %u)", p.pName, f,
			      nExpected, nRate, nExpected > 0 ? static_cast<unsigned>(nRate / nExpected + 0.5f) : 0);
			auto Up = Hit(Roms, p.nNote, 127, Rate / 5, 0, p.nKnob, 127);
			const float fUp = MeasureFreq(Up, 0, Rate / 100, Rate / 20);
			Check(fabsf(fUp / f - 2.0f) < 0.05f, "%-8s knob CC %u = 127: +12 semitones (x%.3f)", p.pName, p.nKnob, fUp / f);
		}

		// Výchozí takty podle MAME
		{
			C Probe(Rate);
			const A& Audio = Probe.GetAudio();
			Check(Audio.GetVoiceRate(A::MuxBass) == 25000.0f && Audio.GetVoiceRate(A::MuxLowTom) == 12500.0f &&
			          Audio.GetVoiceRate(A::MuxHiHat) == 25000.0f &&
			          Audio.GetVoiceRate(A::NumMuxVoices + A::CymbalCrash) == 25000.0f,
			      "sample rates 25 kHz (toms 12.5 kHz)");
		}

		// Prokládané varianty: amplituda 0,9 / 0,4
		{
			const uint8_t Pairs[][2] = {{36, 35}, {38, 40}, {37, 56}, {39, 54}};
			const char* Names[] = {"bass 1/2", "snare 1/2", "rim/cowbell", "clap/tamb"};
			for (unsigned i = 0; i < 4; ++i)
			{
				const float r0 = Rms(Hit(Roms, Pairs[i][0], 127, Rate / 10), 0, Rate / 100, Rate / 50);
				const float r1 = Rms(Hit(Roms, Pairs[i][1], 127, Rate / 10), 0, Rate / 100, Rate / 50);
				Check(fabsf(r1 / r0 - 0.4f / 0.9f) < 0.05f, "%-11s variant bit 0 of the address (ratio %.3f, expected %.3f)",
				      Names[i], r1 / r0, 0.4f / 0.9f);
			}
		}

		// Konec vzorku: bas 4096 vzorků / 25 kHz = 164 ms, tomy 8192 / 12,5 kHz = 655 ms
		{
			C Core(Rate);
			Roms.Attach(Core.GetAudio());
			Core.ShortMessage(Note(36, 127));
			auto Out = RenderFrames(Core, Rate / 4);
			const float nDuring = Rms(Out, 0, Rate / 10, Rate / 50);
			const float nAfter = Rms(Out, 0, Rate * 18 / 100, Rate / 50);
			Check(nAfter < nDuring * 0.02f, "bass stops after 4096 samples (rms %.4f -> %.5f)", nDuring, nAfter);
			Check(Core.GetAudio().GetActiveVoices() == 0, "no active voice after the sample end");
		}

		// Akcent: velocity 127 vs 40 (napětí EG 4,4 V vs 2,26 V)
		{
			const float rHi = Rms(Hit(Roms, 38, 127, Rate / 10), 0, Rate / 100, Rate / 50);
			const float rLo = Rms(Hit(Roms, 38, 40, Rate / 10), 0, Rate / 100, Rate / 50);
			const float nExpected = (5.0f * 63 / 63 - 0.6f) / (5.0f * C::VelocityToAccent(40) / 63 - 0.6f);
			Check(fabsf(rHi / rLo - nExpected) < nExpected * 0.05f, "accent: velocity 127 / 40 = %.2f (expected %.2f)",
			      rHi / rLo, nExpected);
		}

		// Táhla a MASTER VOLUME
		{
			auto Level = [&](uint8_t nCC, uint8_t nValue, uint8_t nNote) {
				C Core(Rate);
				Roms.Attach(Core.GetAudio());
				Core.ShortMessage(CCMsg(nCC, nValue, 0)); // CC na kterémkoli kanálu
				Core.ShortMessage(Note(nNote, 127));
				return Rms(RenderFrames(Core, Rate / 10), 0, Rate / 100, Rate / 50);
			};
			const float nFull = Level(110, 127, 36);
			Check(Level(110, 0, 36) < nFull * 1e-4f, "fader CC 110 = 0 mutes the bass");
			Check(fabsf(Level(110, 64, 36) / nFull - 64.0f / 127) < 0.02f, "fader CC 110 = 64 halves the bass");
			Check(Level(110, 0, 38) > nFull * 0.1f, "fader CC 110 does not affect the snare");
			const float nMaster = Level(118, 127, 36);
			Check(fabsf(nMaster / nFull - 2.0f) < 0.05f, "master CC 118 = 127 is twice the default 50 %% (x%.3f)", nMaster / nFull);
			Check(Level(118, 0, 36) < nFull * 1e-4f, "master CC 118 = 0 mutes");
		}

		// Panorama: low tom 22k vlevo / 47k vpravo (kit 0), střed v kitu 1
		{
			auto Ratio = [&](unsigned nKit, uint8_t nNote) {
				auto Out = Hit(Roms, nNote, 127, Rate / 10, nKit);
				return Rms(Out, 0, Rate / 100, Rate / 50) / Rms(Out, 1, Rate / 100, Rate / 50);
			};
			Check(fabsf(Ratio(0, 41) - 47.0f / 22.0f) < 0.05f, "GM kit: low tom L/R = %.3f (47k / 22k)", Ratio(0, 41));
			Check(fabsf(Ratio(0, 36) - 1.0f) < 0.01f, "GM kit: bass centre (L/R %.3f)", Ratio(0, 36));
			Check(fabsf(Ratio(1, 41) - 1.0f) < 0.01f, "GM mono kit: low tom centre (L/R %.3f)", Ratio(1, 41));
		}

		// Hi-hat: zavřený se vybíjí rychle (14 ms), otevřený pomalu (185 ms)
		{
			const float rOpen = Rms(Hit(Roms, 46, 127, Rate / 5), 0, Rate * 6 / 100, Rate / 25);
			const float rClosed = Rms(Hit(Roms, 42, 127, Rate / 5), 0, Rate * 6 / 100, Rate / 25);
			Check(rClosed < rOpen * 0.05f, "closed hat decays faster (60-100 ms: open %.4f, closed %.5f)", rOpen, rClosed);

			C Core(Rate);
			Roms.Attach(Core.GetAudio());
			Core.ShortMessage(Note(46, 127));
			RenderFrames(Core, Rate / 20);
			Core.ShortMessage(Note(42, 127));
			auto Out = RenderFrames(Core, Rate / 5);
			Check(Rms(Out, 0, Rate / 10, Rate / 25) < rOpen * 0.05f, "closed hat chokes the open hat");
		}

		// Činely: start až po spouštěcím impulsu (1 ms)
		{
			auto Out = Hit(Roms, 49, 127, Rate / 20);
			size_t nFirst = 0;
			for (size_t i = 0; i < Out.size() / 2; ++i)
				if (fabsf(Out[i * 2]) > 1e-3f)
				{
					nFirst = i;
					break;
				}
			Check(nFirst >= Rate / 1000 - 2 && nFirst < Rate / 1000 + 48, "crash starts after the trigger pulse (%zu frames)", nFirst);
		}

		// Kanál not: nota na kanálu 1 se ignoruje, kanál 0 = všechny
		{
			C Core(Rate);
			Roms.Attach(Core.GetAudio());
			Core.ShortMessage(Note(36, 127, 0));
			Check(Peak(RenderFrames(Core, Rate / 20)) < 1e-6f, "note on channel 1 ignored (drum channel 10)");
			Core.SetChannel(0);
			Core.ShortMessage(Note(36, 127, 0));
			Check(Peak(RenderFrames(Core, Rate / 20)) > 1e-3f, "channel 0 = omni");
			Core.ShortMessage(CCMsg(120, 0));
			Check(Core.GetAudio().GetActiveVoices() == 0, "CC 120 stops all voices");
		}

		// Špička jednoho hlasu při plném akcentu (MASTER VOLUME 50 % jako MAME)
		{
			const uint8_t Notes[] = {36, 38, 41, 45, 50, 46, 37, 39, 49, 51};
			float nMax = 0.0f;
			for (uint8_t n : Notes)
			{
				const float p = Peak(Hit(Roms, n, 127, Rate / 5));
				printf("    note %u peak %.3f\n", n, p);
				nMax = fmaxf(nMax, p);
			}
			// Úroveň jako MAME (plný sinus basu ~1,1); rezervu dává [tr707] gain
			Check(nMax < 1.25f, "single voice at full accent peaks below 1.25 (max %.3f, MAME level)", nMax);
		}

		// Všech 10 hlasů najednou: NaN, špička, zátěž
		{
			C Core(Rate);
			Roms.Attach(Core.GetAudio());
			const uint8_t All[] = {36, 38, 41, 45, 50, 46, 37, 39, 49, 51};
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
			Check(!bNaN, "no NaN / Inf with all 10 voices");
			// Součet 10 plných sinusů ve fázi je nejhorší možný případ (skutečné
			// vzorky nejsou v plném rozsahu ani ve fázi); soft limiter v CTR707Synth
			printf("  peak with all 10 synthetic full-scale voices in phase: %.3f (engine gain 1.0)\n", nPeak);
			printf("  load: %.1f ms for %u s of output = %.2f %% of one PC core\n", nSec * 1000.0, nSeconds,
			       100.0 * nSec / nSeconds);
		}

		// Ukázka: všechny GM noty po sobě, pak rytmus
		{
			C Core(Rate);
			Roms.Attach(Core.GetAudio());
			std::vector<float> Demo;
			const uint8_t Notes[] = {36, 35, 38, 40, 41, 45, 50, 37, 56, 39, 54, 42, 46, 49, 51};
			for (uint8_t n : Notes)
			{
				Core.ShortMessage(Note(n, 110));
				auto Out = RenderFrames(Core, Rate * 2 / 5);
				Demo.insert(Demo.end(), Out.begin(), Out.end());
			}
			WriteWav(OutDir + "/tr707_synthetic.wav", Demo);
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
		printf("Part 3: TR-707 ROMs from %s\n", RomDir.c_str());
		std::vector<uint8_t> Data[A::NumRoms];
		for (unsigned r = 0; r < A::NumRoms; ++r)
			Data[r].assign(A::RomSize[r], 0x80);

		unsigned nLoaded = 0, nBadCrc = 0;
		for (const C::TRomFile& File : C::RomFiles)
		{
			uint8_t* p = Data[File.Region].data() + File.nOffset;
			if (!ReadFileExact(RomDir + "/" + File.pName, p, C::RomFileSize))
			{
				printf("    missing %s\n", File.pName);
				continue;
			}
			++nLoaded;
			const uint32_t nCrc = C::CRC32(p, C::RomFileSize);
			if (nCrc != File.nCRC32)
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
		Check(nLoaded == C::NumRomFiles, "all 4 voice ROMs present (%u files loaded)", nLoaded);
		Check(nBadCrc == 0, "CRC32 match MAME ROM_START");

		C Core(Rate);
		for (unsigned r = 0; r < A::NumRoms; ++r)
			Core.GetAudio().SetRom(static_cast<A::TRom>(r), Data[r].data());
		Core.SetKit(2); // pady
		std::vector<float> Demo;
		bool bAllSound = true, bNaN = false;
		for (unsigned p = 0; p < C::NumPads; ++p)
		{
			const uint8_t nNote = static_cast<uint8_t>(C::PadBaseNote + p);
			Core.ShortMessage(Note(nNote, 127));
			auto Out = RenderFrames(Core, Rate * 3 / 5);
			const float r = Rms(Out, 0, 0, Rate / 5) + Rms(Out, 1, 0, Rate / 5);
			printf("    pad %2u %-13s rms %.4f\n", p + 1, C::GetSoundName(Core.NoteToSound(2, nNote)), r);
			bAllSound &= r > 1e-3f;
			bNaN |= HasNaN(Out);
			Demo.insert(Demo.end(), Out.begin(), Out.end());
		}
		Check(bAllSound, "all 16 pads audible");
		Check(!bNaN, "no NaN with ROM samples");
		printf("  peak %.3f\n", Peak(Demo));
		WriteWav(OutDir + "/tr707_roms.wav", Demo);
	}
}

int main(int argc, char** argv)
{
	const std::string OutDir = argc > 1 ? argv[1] : ".";
	TestBasics();
	TestSynthetic(OutDir);
	if (argc > 2)
		TestRoms(argv[2], OutDir);

	printf(g_nErrors ? "FAILED: %d error(s)\n" : "ALL OK\n", g_nErrors);
	return g_nErrors ? 1 : 0;
}
