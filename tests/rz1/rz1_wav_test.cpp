// Host test enginu RZ1 (CRZ1Audio + CRZ1Core, bez Circle).
//
//   rz1_wav_test <výstupní složka> [<složka s ROM RZ-1>]
//
// Část 1: CRC32, mapování not (GM kity, pady), délky zvuků z tabulky adres,
//         dekodér WAV (8/16 bitů, mono/stereo, převzorkování, chybné soubory).
// Část 2: syntetické ROM (každý zvuk sinus s vlastní periodou 8 + 2·n vzorků
//         od své začáteční adresy) – správná adresa a takt 20 kHz pro všech
//         12 zvuků, ladění, konec vzorku, akcent, přerušení na kanálu čipu,
//         hlasitost a MASTER, panorama kitů, vlastní vzorky 1–4 (prázdný =
//         ticho), kanál not, NaN a přebuzení, zátěž; ukázka rz1_synthetic.wav.
// Část 3 (jen se složkou ROM): načtení obou ROM podle MAME (CRC32), všech
//         12 zvuků z ROM po sobě do rz1_roms.wav, kontrola, že zní.
//
// Návratový kód: 0 = vše prošlo, 1 = chyba.

#include <chrono>
#include <cmath>
#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#include "synth/rz1/rz1audio.h"
#include "synth/rz1/rz1core.h"

namespace
{
	using A = CRZ1Audio;
	using C = CRZ1Core;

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

	// WAV v paměti (pro dekodér): PCM, nBits 8/16, nChannels 1/2
	std::vector<uint8_t> MakeWav(unsigned nRate, unsigned nBits, unsigned nChannels, const std::vector<float>& Mono,
	                             uint16_t nFormat = 1)
	{
		std::vector<uint8_t> w;
		auto Put = [&](uint32_t v, unsigned n) {
			for (unsigned i = 0; i < n; ++i)
				w.push_back(static_cast<uint8_t>(v >> (8 * i)));
		};
		const uint32_t nData = static_cast<uint32_t>(Mono.size() * nChannels * nBits / 8);
		w.insert(w.end(), {'R', 'I', 'F', 'F'});
		Put(36 + 10 + nData, 4);
		w.insert(w.end(), {'W', 'A', 'V', 'E'});
		w.insert(w.end(), {'L', 'I', 'S', 'T'}); // neznámý chunk se přeskočí
		Put(2, 4);
		Put(0, 2);
		w.insert(w.end(), {'f', 'm', 't', ' '});
		Put(16, 4);
		Put(nFormat, 2);
		Put(nChannels, 2);
		Put(nRate, 4);
		Put(nRate * nChannels * nBits / 8, 4);
		Put(nChannels * nBits / 8, 2);
		Put(nBits, 2);
		w.insert(w.end(), {'d', 'a', 't', 'a'});
		Put(nData, 4);
		for (float x : Mono)
			for (unsigned c = 0; c < nChannels; ++c)
			{
				if (nBits == 8)
					Put(static_cast<uint32_t>(lrintf(128.0f + x * 127.0f)), 1);
				else
					Put(static_cast<uint16_t>(static_cast<int16_t>(lrintf(x * 32767.0f))), 2);
			}
		return w;
	}

	std::vector<float> RenderFrames(C& Core, size_t nFrames)
	{
		std::vector<float> Out(nFrames * 2);
		Core.Render(Out.data(), nFrames);
		return Out;
	}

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

	// Perioda syntetického sinu zvuku (vzorky 20 kHz)
	unsigned SoundPeriod(unsigned nSound) { return 8 + 2 * nSound; }

	// Syntetické ROM: každý zvuk od své začáteční adresy sinus s vlastní periodou
	struct TSyntheticRoms
	{
		std::vector<uint8_t> Data[A::NumRoms];
		TSyntheticRoms()
		{
			for (unsigned r = 0; r < A::NumRoms; ++r)
				Data[r].assign(A::RomSize, 0);
			for (unsigned s = 0; s < A::Sample1; ++s)
			{
				const A::TSound Sound = static_cast<A::TSound>(s);
				std::vector<uint8_t>& Rom = Data[A::GetSoundChip(Sound) == A::ChipB ? A::RomA : A::RomB];
				const uint32_t nStart = A::GetSoundStart(Sound);
				// Délka + 1 (adresa „konce“ už patří dalšímu zvuku nebo je volná)
				const uint32_t nEnd = nStart + A(Rate).GetSoundLength(Sound);
				for (uint32_t a = nStart; a < nEnd && a < A::RomSize; ++a)
					Rom[a] = static_cast<uint8_t>(static_cast<int8_t>(
						lrintf(100.0f * sinf(2.0f * 3.14159265f * (a - nStart) / SoundPeriod(s)))));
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
		printf("Part 1: CRC32, note maps, sound table, WAV decoder\n");
		const char* pText = "123456789";
		Check(C::CRC32(reinterpret_cast<const uint8_t*>(pText), 9) == 0xCBF43926u, "CRC32 check value");

		C Core(Rate);
		Check(Core.NoteToSound(0, 36) == A::BassDrum && Core.NoteToSound(0, 38) == A::SnareDrum &&
		          Core.NoteToSound(0, 42) == A::ClosedHiHat && Core.NoteToSound(0, 46) == A::OpenHiHat &&
		          Core.NoteToSound(0, 39) == A::Claps && Core.NoteToSound(0, 49) == A::Crash &&
		          Core.NoteToSound(0, 51) == A::Ride && Core.NoteToSound(0, 56) == A::Cowbell &&
		          Core.NoteToSound(0, 50) == A::Tom1 && Core.NoteToSound(0, 41) == A::Tom3,
		      "GM map");
		Check(Core.NoteToSound(1, 60) == A::Sample1 && Core.NoteToSound(1, 63) == A::Sample4 &&
		          Core.NoteToSound(1, 64) == -1 && Core.NoteToSound(0, 54) == -1,
		      "samples 1-4 on notes 60-63, unmapped notes silent");
		Check(Core.NoteToSound(2, 36) == A::Tom1 && Core.NoteToSound(2, 47) == A::Crash &&
		          Core.NoteToSound(2, 51) == A::Sample4 && Core.NoteToSound(2, 52) == -1,
		      "RZ-1 pads 36-51 in panel order");

		bool bNames = true;
		for (int s = 0; s < A::NumSounds; ++s)
			bNames &= strlen(C::GetSoundName(s)) > 0 && strlen(C::GetSoundName(s)) <= 12;
		Check(bNames, "sound names 1-12 characters (LCD)");

		// Délky podle rozložení ROM (R-Massive): konec = adresa dalšího − 1
		const A Audio(Rate);
		Check(Audio.GetSoundLength(A::Tom1) == 3790 && Audio.GetSoundLength(A::BassDrum) == 1626 &&
		          Audio.GetSoundLength(A::OpenHiHat) == 12008 && Audio.GetSoundLength(A::Crash) == 14370,
		      "sound lengths (tom 1 %u, bass %u, open hat %u, crash %u)", Audio.GetSoundLength(A::Tom1),
		      Audio.GetSoundLength(A::BassDrum), Audio.GetSoundLength(A::OpenHiHat), Audio.GetSoundLength(A::Crash));
		bool bInside = true;
		for (unsigned s = 0; s < A::Sample1; ++s)
			bInside &= A::GetSoundStart(static_cast<A::TSound>(s)) + Audio.GetSoundLength(static_cast<A::TSound>(s)) < A::RomSize;
		Check(bInside, "all ROM sounds inside their 32 KB ROM");
		bool bShared = A::GetSoundChannel(A::Tom1) == A::GetSoundChannel(A::Tom2) &&
		               A::GetSoundChannel(A::Rimshot) == A::GetSoundChannel(A::SnareDrum) &&
		               A::GetSoundChip(A::Claps) == A::ChipC && A::GetSoundChip(A::BassDrum) == A::ChipB;
		Check(bShared, "chip / channel routing as rz1.cpp");

		// Dekodér WAV
		std::vector<float> Sine(1000);
		for (size_t i = 0; i < Sine.size(); ++i)
			Sine[i] = 0.8f * sinf(2.0f * 3.14159265f * i / 20.0f);
		int8_t Out[A::UserSampleSize];

		auto w = MakeWav(20000, 8, 1, Sine);
		size_t n = C::DecodeWav(w.data(), w.size(), Out, sizeof(Out));
		bool bMatch = n == 1000;
		for (size_t i = 0; bMatch && i < n; ++i)
			bMatch &= abs(Out[i] - static_cast<int>(lrintf(Sine[i] * 127.0f))) <= 1;
		Check(bMatch, "8-bit mono 20 kHz decoded 1:1 (%zu samples)", n);

		w = MakeWav(40000, 16, 2, Sine);
		n = C::DecodeWav(w.data(), w.size(), Out, sizeof(Out));
		Check(n == 500 && abs(Out[5] - static_cast<int>(lrintf(Sine[10] * 128.0f))) <= 1,
		      "16-bit stereo 40 kHz resampled to 20 kHz (%zu samples)", n);

		std::vector<float> Long(20000, 0.5f);
		w = MakeWav(20000, 16, 1, Long);
		Check(C::DecodeWav(w.data(), w.size(), Out, sizeof(Out)) == A::UserSampleSize, "long WAV cut to 4096 samples");

		w = MakeWav(20000, 16, 1, Sine, 3); // IEEE float
		Check(C::DecodeWav(w.data(), w.size(), Out, sizeof(Out)) == 0, "non-PCM WAV rejected");
		Check(C::DecodeWav(w.data(), 20, Out, sizeof(Out)) == 0, "truncated WAV rejected");
		const uint8_t Junk[64] = {'R', 'I', 'F', 'X'};
		Check(C::DecodeWav(Junk, sizeof(Junk), Out, sizeof(Out)) == 0, "not a RIFF file rejected");
	}

	std::vector<float> Hit(const TSyntheticRoms& Roms, uint8_t nNote, uint8_t nVelocity, size_t nFrames, unsigned nKit = 0,
	                       uint8_t nCC = 0, uint8_t nValue = 64)
	{
		C Core(Rate);
		Roms.Attach(Core.GetAudio());
		Core.SetKit(nKit);
		if (nCC)
			Core.ShortMessage(CCMsg(nCC, nValue));
		Core.ShortMessage(Note(nNote, nVelocity));
		return RenderFrames(Core, nFrames);
	}

	void TestSynthetic(const std::string& OutDir)
	{
		printf("Part 2: synthetic ROMs\n");
		const TSyntheticRoms Roms;

		// Adresa a takt všech 12 zvuků (pady), ladění knobem
		const uint8_t Knob[A::Sample1] = {105, 105, 105, 102, 104, 103, 106, 106, 107, 109, 108, 109};
		for (unsigned s = 0; s < A::Sample1; ++s)
		{
			const uint8_t nNote = static_cast<uint8_t>(C::PadBaseNote + s);
			const float nExpected = 20000.0f / SoundPeriod(s);
			const float f = MeasureFreq(Hit(Roms, nNote, 127, Rate / 10, 2), 0, Rate / 200, Rate / 20);
			const float fUp = MeasureFreq(Hit(Roms, nNote, 127, Rate / 10, 2, Knob[s], 127), 0, Rate / 200, Rate / 40);
			Check(fabsf(f - nExpected) < nExpected * 0.01f && fabsf(fUp / f - 2.0f) < 0.05f,
			      "%-10s %4.0f Hz (start %5u, expected %4.0f), knob CC %u = 127: x%.3f", C::GetSoundName(static_cast<int>(s)),
			      f, A::GetSoundStart(static_cast<A::TSound>(s)), nExpected, Knob[s], fUp / f);
		}

		// Konec vzorku: basový buben 1626 vzorků / 20 kHz = 81 ms
		{
			C Core(Rate);
			Roms.Attach(Core.GetAudio());
			Core.ShortMessage(Note(36, 127));
			auto Out = RenderFrames(Core, Rate / 10);
			Check(Rms(Out, 0, Rate * 6 / 100, Rate / 100) > 0.05f && Rms(Out, 0, Rate * 83 / 1000, Rate / 100) == 0.0f,
			      "bass drum stops after 1626 samples");
			Check(Core.GetAudio().GetActiveVoices() == 0, "no active channel after the sample end");
		}

		// Akcent: velocity >= 100 = efekt 3 (1,0), jinak efekt 2 (0,4)
		{
			const float rAcc = Rms(Hit(Roms, 38, 127, Rate / 10), 0, Rate / 100, Rate / 50);
			const float rNorm = Rms(Hit(Roms, 38, 99, Rate / 10), 0, Rate / 100, Rate / 50);
			const float rLow = Rms(Hit(Roms, 38, 1, Rate / 10), 0, Rate / 100, Rate / 50);
			Check(fabsf(rAcc / rNorm - 2.5f) < 0.05f && rNorm == rLow, "accent / normal = %.3f (1.0 / 0.4)", rAcc / rNorm);
		}

		// Přerušení: tom 1 a tom 2 sdílí kanál, tom 1 a tom 3 ne
		{
			C Core(Rate);
			Roms.Attach(Core.GetAudio());
			Core.ShortMessage(Note(50, 127));
			Core.ShortMessage(Note(45, 127));
			RenderFrames(Core, 64);
			const unsigned nShared = Core.GetAudio().GetActiveVoices();
			Core.ShortMessage(Note(41, 127));
			RenderFrames(Core, 64);
			Check(nShared == 1 && Core.GetAudio().GetActiveVoices() == 2, "tom 1 / tom 2 share a channel, tom 3 does not");
			Core.ShortMessage(CCMsg(120, 0));
			Core.ShortMessage(Note(42, 127));
			Core.ShortMessage(Note(46, 127));
			auto Out = RenderFrames(Core, Rate / 5);
			Check(Core.GetAudio().GetActiveVoices() == 1 && MeasureFreq(Out, 0, Rate / 10, Rate / 20) > 0.0f,
			      "closed and open hi-hat share a channel (open hat rings on)");
		}

		// Hlasitost a MASTER
		{
			auto Level = [&](uint8_t nCC, uint8_t nValue, uint8_t nNote) {
				return Rms(Hit(Roms, nNote, 127, Rate / 10, 0, nCC, nValue), 0, Rate / 100, Rate / 50);
			};
			const float nFull = Level(110, 127, 36);
			Check(Level(110, 0, 36) == 0.0f, "volume CC 110 = 0 mutes the bass drum");
			Check(fabsf(Level(110, 64, 36) / nFull - 64.0f / 127) < 0.01f, "volume CC 110 = 64 halves the bass drum");
			Check(Level(110, 0, 38) > 0.05f, "volume CC 110 does not affect the snare");
			Check(Level(117, 0, 60) == 0.0f, "volume CC 117 = 0 mutes samples (empty sample is silent anyway)");
			Check(Level(118, 0, 36) == 0.0f, "master CC 118 = 0 mutes");
			Check(fabsf(Level(118, 127, 36) / nFull - 1.0f / 0.8f) < 0.01f, "master CC 118 = 127 vs default 80 %%");
		}

		// Panorama: GM kit uprostřed, GM stereo kit crash vlevo (30 %)
		{
			auto Ratio = [&](unsigned nKit, uint8_t nNote) {
				auto Out = Hit(Roms, nNote, 127, Rate / 10, nKit);
				return Rms(Out, 0, Rate / 100, Rate / 50) / Rms(Out, 1, Rate / 100, Rate / 50);
			};
			Check(fabsf(Ratio(0, 49) - 1.0f) < 1e-3f, "GM kit: crash centre");
			Check(fabsf(Ratio(1, 49) - 50.0f / 30.0f) < 0.01f, "GM stereo kit: crash left (L/R %.3f)", Ratio(1, 49));
		}

		// Vlastní vzorky: prázdný se nespustí, nahraný hraje 20 kHz
		{
			C Core(Rate);
			Roms.Attach(Core.GetAudio());
			Core.ShortMessage(Note(60, 127));
			Check(Core.GetAudio().GetActiveVoices() == 0, "empty sample 1 does not play");
			int8_t Pcm[2000];
			for (int i = 0; i < 2000; ++i)
				Pcm[i] = static_cast<int8_t>(lrintf(100.0f * sinf(2.0f * 3.14159265f * i / 40.0f)));
			Core.GetAudio().SetUserSample(2, Pcm, sizeof(Pcm));
			Core.ShortMessage(Note(62, 127));
			auto Out = RenderFrames(Core, Rate / 5);
			const float f = MeasureFreq(Out, 0, Rate / 100, Rate / 20);
			Check(fabsf(f - 500.0f) < 5.0f, "sample 3 (note 62) plays 2000 samples at 20 kHz (%.0f Hz)", f);
			Check(Rms(Out, 0, Rate / 10 + Rate / 50, Rate / 50) == 0.0f, "sample 3 stops after 100 ms");
		}

		// Kanál not a CC 120
		{
			C Core(Rate);
			Roms.Attach(Core.GetAudio());
			Core.ShortMessage(Note(36, 127, 0));
			Check(Peak(RenderFrames(Core, Rate / 20)) == 0.0f, "note on channel 1 ignored (drum channel 10)");
			Core.SetChannel(0);
			Core.ShortMessage(Note(36, 127, 0));
			Check(Peak(RenderFrames(Core, Rate / 20)) > 0.01f, "channel 0 = omni");
			Core.ShortMessage(Note(49, 127, 0));
			Core.ShortMessage(CCMsg(120, 0));
			Check(Core.GetAudio().GetActiveVoices() == 0, "CC 120 stops all channels");
		}

		// Všech 12 zvuků + 4 vzorky: NaN, špička, zátěž
		{
			C Core(Rate);
			Roms.Attach(Core.GetAudio());
			int8_t Pcm[A::UserSampleSize];
			for (size_t i = 0; i < sizeof(Pcm); ++i)
				Pcm[i] = static_cast<int8_t>(lrintf(100.0f * sinf(2.0f * 3.14159265f * i / 50.0f)));
			for (unsigned s = 0; s < A::NumUserSamples; ++s)
				Core.GetAudio().SetUserSample(s, Pcm, sizeof(Pcm));
			Core.SetKit(2);
			bool bNaN = false;
			float nPeak = 0.0f;
			const auto t0 = std::chrono::steady_clock::now();
			const unsigned nSeconds = 10;
			for (unsigned b = 0; b < nSeconds * 8; ++b)
			{
				for (unsigned s = 0; s < A::NumSounds; ++s)
					Core.ShortMessage(Note(static_cast<uint8_t>(C::PadBaseNote + s), 127));
				auto Out = RenderFrames(Core, Rate / 8);
				bNaN |= HasNaN(Out);
				nPeak = fmaxf(nPeak, Peak(Out));
			}
			const double nSec = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
			Check(!bNaN, "no NaN / Inf with all 8 chip channels");
			printf("  peak with all 8 channels at accent: %.3f (engine gain 1.0 before soft limiter)\n", nPeak);
			// 8 kanálů × akcent 1,0 × vzorek 100/128 × MASTER 80 % × OutputScale 0,625
			Check(nPeak <= 8.0f * 0.8f * 0.625f * 100.0f / 128.0f, "peak %.3f within 8 channels x master", nPeak);
			printf("  load: %.1f ms for %u s of output = %.2f %% of one PC core\n", nSec * 1000.0, nSeconds,
			       100.0 * nSec / nSeconds);
		}

		// Ukázka
		{
			C Core(Rate);
			Roms.Attach(Core.GetAudio());
			std::vector<float> Demo;
			const uint8_t Notes[] = {36, 38, 37, 39, 42, 46, 50, 45, 41, 56, 49, 51};
			for (uint8_t n : Notes)
			{
				Core.ShortMessage(Note(n, 127));
				auto Out = RenderFrames(Core, Rate * 3 / 10);
				Demo.insert(Demo.end(), Out.begin(), Out.end());
			}
			WriteWav(OutDir + "/rz1_synthetic.wav", Demo);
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
		printf("Part 3: RZ-1 ROMs from %s\n", RomDir.c_str());
		std::vector<uint8_t> Data[A::NumRoms];
		unsigned nLoaded = 0, nBadCrc = 0;
		for (const C::TRomFile& File : C::RomFiles)
		{
			Data[File.Rom].assign(A::RomSize, 0);
			if (!ReadFileExact(RomDir + "/" + File.pName, Data[File.Rom].data(), A::RomSize))
			{
				printf("    missing %s\n", File.pName);
				continue;
			}
			++nLoaded;
			const uint32_t nCrc = C::CRC32(Data[File.Rom].data(), A::RomSize);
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
		Check(nLoaded == C::NumRomFiles, "both sound ROMs present (%u files loaded)", nLoaded);
		Check(nBadCrc == 0, "CRC32 match MAME ROM_START");

		C Core(Rate);
		for (unsigned r = 0; r < A::NumRoms; ++r)
			Core.GetAudio().SetRom(static_cast<A::TRom>(r), Data[r].data());
		Core.SetKit(2);
		std::vector<float> Demo;
		bool bAllSound = true, bNaN = false;
		for (unsigned s = 0; s < A::Sample1; ++s)
		{
			Core.ShortMessage(Note(static_cast<uint8_t>(C::PadBaseNote + s), 127));
			auto Out = RenderFrames(Core, Rate * 3 / 5);
			const float r = Rms(Out, 0, 0, Rate / 10);
			// Začátek zvuku by měl být blízko nuly (adresa z tabulky sedí)
			printf("    %-10s rms %.4f, first sample %+.3f\n", C::GetSoundName(static_cast<int>(s)), r, Out[2]);
			bAllSound &= r > 1e-3f;
			bNaN |= HasNaN(Out);
			Demo.insert(Demo.end(), Out.begin(), Out.end());
		}
		Check(bAllSound, "all 12 ROM sounds audible");
		Check(!bNaN, "no NaN with ROM samples");
		printf("  peak %.3f\n", Peak(Demo));
		WriteWav(OutDir + "/rz1_roms.wav", Demo);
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
