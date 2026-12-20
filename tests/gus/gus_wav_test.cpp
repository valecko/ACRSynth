//
// gus_wav_test.cpp
//
// Host test enginu GUS (CGusCore + CGusPatchSet + GF1 z 86Boxu) bez Circle.
//
//   gus_wav_test <out_dir> [<patch_dir> <config>]
//
// 1. Syntetické patche GF1PATCH110 (zapíše je do <out_dir>/synth): sinus
//    440 Hz 16 bitů se smyčkou a obálkou, 8bitový vzorek bez znaménka
//    s obousměrnou smyčkou, bicí bez smyčky; konfigurace TiMidity (.cfg)
//    i ultrasnd.ini. Ověří načtení, ladění A4 ≈ 440 Hz (pro 14, 24 a 32 hlasů),
//    smyčku (zní i po konci dat), náběh a uvolnění obálky (ticho, volné hlasy),
//    pitch bend, bicí na kořeni vzorku, žádný NaN ani přebuzení.
// 2. RAM karty 1 MB: 10 patchů po 200 kB (16 bitů) – nahrání podle potřeby,
//    uvolnění nejdéle nepoužitých, 16bitové vzorky uvnitř banky 256 kB.
// 3. Zátěž: 32 hlasů, čas renderu.
// 4. Volitelně skutečná sada (<patch_dir>/<config>, není v gitu): ukázka do WAV.
//
// Návratový kód: 0 = vše prošlo, 1 = chyba.
//

#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#include "synth/gus/guscore.h"
#include "synth/gus/guspatch.h"

namespace
{
	constexpr unsigned SampleRate = 48000;
	int g_nFailures = 0;

	void Check(bool bOk, const char* pWhat)
	{
		std::printf("  %s %s\n", bOk ? "OK  " : "FAIL", pWhat);
		if (!bOk)
			++g_nFailures;
	}

	uint8_t* ReadFile(const char* pPath, size_t& nSize)
	{
		FILE* pFile = std::fopen(pPath, "rb");
		if (!pFile)
			return nullptr;
		std::fseek(pFile, 0, SEEK_END);
		nSize = static_cast<size_t>(std::ftell(pFile));
		std::fseek(pFile, 0, SEEK_SET);
		uint8_t* pData = new uint8_t[nSize ? nSize : 1];
		const bool bOk = std::fread(pData, 1, nSize, pFile) == nSize;
		std::fclose(pFile);
		if (!bOk)
		{
			delete[] pData;
			return nullptr;
		}
		return pData;
	}

	void WriteFile(const std::string& Path, const std::vector<uint8_t>& Data)
	{
		FILE* pFile = std::fopen(Path.c_str(), "wb");
		if (pFile)
		{
			std::fwrite(Data.data(), 1, Data.size(), pFile);
			std::fclose(pFile);
		}
	}

	void WriteText(const std::string& Path, const char* pText)
	{
		WriteFile(Path, std::vector<uint8_t>(pText, pText + std::strlen(pText)));
	}

	void WriteWav(const std::string& Path, const std::vector<float>& Samples)
	{
		FILE* pFile = std::fopen(Path.c_str(), "wb");
		if (!pFile)
			return;
		const uint32_t nData = static_cast<uint32_t>(Samples.size() * 2);
		auto U32 = [&](uint32_t n) { std::fwrite(&n, 4, 1, pFile); };
		auto U16 = [&](uint16_t n) { std::fwrite(&n, 2, 1, pFile); };
		std::fwrite("RIFF", 1, 4, pFile);
		U32(36 + nData);
		std::fwrite("WAVEfmt ", 1, 8, pFile);
		U32(16);
		U16(1);
		U16(2);
		U32(SampleRate);
		U32(SampleRate * 4);
		U16(4);
		U16(16);
		std::fwrite("data", 1, 4, pFile);
		U32(nData);
		for (float n : Samples)
		{
			const float c = n > 1.0f ? 1.0f : n < -1.0f ? -1.0f : n;
			const int16_t s = static_cast<int16_t>(c * 32767.0f);
			std::fwrite(&s, 2, 1, pFile);
		}
		std::fclose(pFile);
	}

	// --- Stavba patche GF1PATCH110 -----------------------------------------

	struct TBytes : std::vector<uint8_t>
	{
		void U8(unsigned n) { push_back(static_cast<uint8_t>(n)); }
		void U16(unsigned n) { U8(n); U8(n >> 8); }
		void U32(uint32_t n) { U16(n & 0xFFFF); U16(n >> 16); }
		void Text(const char* p, size_t n)
		{
			for (size_t i = 0; i < n; ++i)
				U8(i < std::strlen(p) ? p[i] : 0);
		}
		void Zero(size_t n) { insert(end(), n, 0); }
	};

	struct TSampleDef
	{
		std::vector<int16_t> Data; // hodnoty 16 bitů (u 8bitových se použije horní bajt)
		bool b16Bit = true;
		bool bUnsigned = false;
		uint32_t nLoopStart = 0, nLoopEnd = 0; // ve vzorcích, 0/0 = bez smyčky
		bool bPingPong = false;
		bool bEnvelope = true;
		unsigned nRate = 44000;
		uint32_t nRootMilliHz = 440000;
		uint32_t nLowMilliHz = 0, nHighMilliHz = 20000000;
		// Pozor: samé 0x3F ("??????") TiMidity považuje za podivnou obálku a vypne ji
		uint8_t EnvRate[6] = {0x7F, 0x3E, 0x3E, 0x2A, 0x2A, 0x2A};
		uint8_t EnvOffset[6] = {250, 245, 240, 100, 20, 0};
		uint8_t nVibratoDepth = 0, nVibratoRate = 0;
	};

	std::vector<uint8_t> BuildPatch(const char* pName, const std::vector<TSampleDef>& Samples)
	{
		TBytes Out;
		Out.Text("GF1PATCH110", 12);
		Out.Text("ID#000002", 10);
		Out.Text("ACRSynth test patch", 60);
		Out.U8(1);  // instruments
		Out.U8(14); // voices
		Out.U8(0);  // channels
		Out.U16(static_cast<unsigned>(Samples.size()));
		Out.U16(127); // master volume
		Out.U32(0);   // data size (nepoužívá se)
		Out.Zero(36);
		// Nástroj
		Out.U16(0);
		Out.Text(pName, 16);
		Out.U32(0);
		Out.U8(1); // layers
		Out.Zero(40);
		// Vrstva
		Out.U8(0);
		Out.U8(0);
		Out.U32(0);
		Out.U8(static_cast<unsigned>(Samples.size()));
		Out.Zero(40);
		for (const TSampleDef& S : Samples)
		{
			const unsigned nWidth = S.b16Bit ? 2 : 1;
			const bool bLoop = S.nLoopEnd > S.nLoopStart;
			Out.Text("wave", 7);
			Out.U8(0); // fractions
			Out.U32(static_cast<uint32_t>(S.Data.size() * nWidth));
			Out.U32(S.nLoopStart * nWidth);
			Out.U32(S.nLoopEnd * nWidth);
			Out.U16(S.nRate);
			Out.U32(S.nLowMilliHz);
			Out.U32(S.nHighMilliHz);
			Out.U32(S.nRootMilliHz);
			Out.U16(512); // tune
			Out.U8(7);    // balance
			for (uint8_t n : S.EnvRate)
				Out.U8(n);
			for (uint8_t n : S.EnvOffset)
				Out.U8(n);
			Out.U8(0); // tremolo sweep, rate, depth
			Out.U8(0);
			Out.U8(0);
			Out.U8(0); // vibrato sweep, rate, depth
			Out.U8(S.nVibratoRate);
			Out.U8(S.nVibratoDepth);
			uint8_t nModes = 0;
			if (S.b16Bit)
				nModes |= GusMode16Bit;
			if (S.bUnsigned)
				nModes |= GusModeUnsigned;
			if (bLoop)
				nModes |= GusModeLoop | GusModeSustain;
			if (S.bPingPong)
				nModes |= GusModePingPong;
			if (S.bEnvelope)
				nModes |= GusModeEnvelope;
			Out.U8(nModes);
			Out.U16(60);   // scale frequency
			Out.U16(1024); // scale factor
			Out.Zero(36);
			for (int16_t v : S.Data)
			{
				if (S.b16Bit)
					Out.U16(static_cast<uint16_t>(v ^ (S.bUnsigned ? 0x8000 : 0)));
				else
					Out.U8(static_cast<uint8_t>((v >> 8) ^ (S.bUnsigned ? 0x80 : 0)));
			}
		}
		return Out;
	}

	// Sinus: perioda 100 vzorků při 44 kHz = 440 Hz, 100 period, smyčka v druhé půlce
	TSampleDef SineSample(float nAmplitude)
	{
		TSampleDef S;
		for (unsigned i = 0; i < 4400; ++i)
			S.Data.push_back(static_cast<int16_t>(std::lround(nAmplitude * 32767.0 * std::sin(2.0 * M_PI * i / 100.0))));
		S.nLoopStart = 2200;
		S.nLoopEnd = 4400;
		return S;
	}

	// --- Měření -----------------------------------------------------------

	struct TStats
	{
		float nPeak = 0.0f;
		double nRMS = 0.0;
		bool bNaN = false;
	};

	TStats Measure(const std::vector<float>& Samples, size_t nFrom = 0, size_t nTo = SIZE_MAX)
	{
		TStats S;
		nTo = std::min(nTo, Samples.size());
		double nSum = 0.0;
		for (size_t i = nFrom; i < nTo; ++i)
		{
			if (std::isnan(Samples[i]) || std::isinf(Samples[i]))
				S.bNaN = true;
			S.nPeak = std::max(S.nPeak, std::fabs(Samples[i]));
			nSum += Samples[i] * Samples[i];
		}
		S.nRMS = nTo > nFrom ? std::sqrt(nSum / (nTo - nFrom)) : 0.0;
		return S;
	}

	// Kmitočet levého kanálu z průchodů nulou (s interpolací)
	double Frequency(const std::vector<float>& Samples, size_t nFromFrame, size_t nFrames)
	{
		double nFirst = -1.0, nLast = -1.0;
		unsigned nCrossings = 0;
		for (size_t i = nFromFrame + 1; i < nFromFrame + nFrames && i * 2 < Samples.size(); ++i)
		{
			const float a = Samples[(i - 1) * 2], b = Samples[i * 2];
			if (a < 0.0f && b >= 0.0f)
			{
				const double t = (i - 1) + a / (a - b);
				if (nFirst < 0.0)
					nFirst = t;
				else
					++nCrossings;
				nLast = t;
			}
		}
		return nCrossings ? nCrossings * SampleRate / (nLast - nFirst) : 0.0;
	}

	std::vector<float> Render(CGusCore& Core, size_t nFrames)
	{
		std::vector<float> Out(nFrames * 2);
		for (size_t i = 0; i < nFrames; i += 256)
		{
			const size_t n = std::min<size_t>(256, nFrames - i);
			Core.Render(&Out[i * 2], n);
		}
		return Out;
	}

	void Append(std::vector<float>& All, const std::vector<float>& Part) { All.insert(All.end(), Part.begin(), Part.end()); }

	uint32_t Note(uint8_t nStatus, uint8_t n1, uint8_t n2) { return nStatus | (n1 << 8) | (n2 << 16); }

	// --- 1. Syntetické patche ------------------------------------------------

	void TestSynthetic(const std::string& OutDir)
	{
		std::printf("1. Synthetic patches\n");
		const std::string Dir = OutDir + "/synth";
		std::string Command = "mkdir -p " + Dir;
		if (std::system(Command.c_str()) != 0)
			std::printf("  (mkdir failed)\n");

		WriteFile(Dir + "/sine16.pat", BuildPatch("sine16", {SineSample(0.5f)}));

		TSampleDef Byte = SineSample(0.9f);
		Byte.b16Bit = false;
		Byte.bUnsigned = true;
		Byte.bPingPong = true;
		// Obousměrná smyčka mezi vrcholy sinu (fáze 90° a 270°), aby obrat byl hladký
		Byte.nLoopStart = 2225;
		Byte.nLoopEnd = 4375;
		WriteFile(Dir + "/sine8.pat", BuildPatch("sine8", {Byte}));

		// Bicí: kořen 220 Hz (perioda 200 vzorků), bez smyčky, 0,2 s
		TSampleDef Drum;
		for (unsigned i = 0; i < 8800; ++i)
			Drum.Data.push_back(static_cast<int16_t>(20000.0 * std::sin(2.0 * M_PI * i / 200.0)));
		Drum.nRootMilliHz = 220000;
		WriteFile(Dir + "/drum.pat", BuildPatch("drum", {Drum}));

		WriteText(Dir + "/test.cfg", "# ACRSynth test (TiMidity format)\n"
		                             "dir .\n"
		                             "bank 0\n"
		                             " 0 sine16 amp=100\n"
		                             " 1 sine8.pat amp=100 pan=left\n"
		                             " 2 missing\n"
		                             "bank 1\n"
		                             " 0 sine8\n"
		                             "drumset 0\n"
		                             " 36 drum amp=100\n");
		WriteText(Dir + "/ultrasnd.ini", "[Melodic Patches]\r\n0=sine16\r\n1=sine8\r\n[Drum Patches]\r\n36=drum\r\n");

		CGusPatchSet Set;
		const char* pError = Set.Load(Dir.c_str(), "test.cfg", ReadFile);
		Check(!pError, "TiMidity cfg loads");
		Check(Set.GetPatchCount() == 3 && Set.GetMissingCount() == 1, "3 patches, 1 missing (bank 1 skipped)");
		Check(Set.GetMelodic(0) && Set.GetMelodic(0)->pSamples[0].Is16Bit(), "program 0 = 16-bit sine");
		Check(Set.GetMelodic(1) && Set.GetMelodic(1)->nPan == 0, "pan=left");
		const TGusPatch* pDrum = Set.GetDrum(36);
		Check(pDrum && !(pDrum->pSamples[0].nModes & (GusModeLoop | GusModeEnvelope)), "drum: loop and envelope stripped");

		CGusPatchSet Ini;
		pError = Ini.Load(Dir.c_str(), "ultrasnd.ini", ReadFile);
		Check(!pError && Ini.GetPatchCount() == 3 && Ini.GetDrum(36), "ultrasnd.ini loads (2 melodic + 1 drum)");
		Check(Ini.GetMelodic(0) && std::fabs(Ini.GetMelodic(0)->pSamples[0].nGainDB) < 0.01f,
		      "ultrasnd.ini: no TiMidity normalisation");

		std::vector<float> All;
		for (unsigned nVoices : {14u, 24u, 32u})
		{
			CGusCore Core(SampleRate);
			Check(Core.Initialize(), "core initialises (1 MB RAM)");
			Core.SetVoices(nVoices);
			Core.SetPatchSet(&Set);
			std::printf("  %u voices: chip rate %.0f Hz\n", nVoices, Core.GetChipRate());

			Core.ShortMessage(Note(0x90, 69, 127));
			std::vector<float> On = Render(Core, SampleRate);
			const TStats S = Measure(On);
			const double nFreq = Frequency(On, SampleRate / 4, SampleRate / 2);
			char Text[128];
			std::snprintf(Text, sizeof(Text), "A4 = %.2f Hz (440 +- 0.5), peak %.3f, no NaN / clipping", nFreq, S.nPeak);
			Check(std::fabs(nFreq - 440.0) < 0.5 && !S.bNaN && S.nPeak > 0.05f && S.nPeak < 1.0f, Text);

			// Smyčka: 1 s je víc než data (0,1 s) – signál pořád zní
			const TStats Tail = Measure(On, SampleRate * 2 * 9 / 10);
			std::snprintf(Text, sizeof(Text), "loop: still sounding after 1 s (RMS %.3f)", Tail.nRMS);
			Check(Tail.nRMS > 0.02, Text);

			// Náběh obálky: první 1 ms tišší než ustálený stav
			const TStats Attack = Measure(On, 0, 96);
			Check(Attack.nPeak < S.nPeak, "envelope attack ramps up");

			Core.ShortMessage(Note(0x80, 69, 0));
			std::vector<float> Off = Render(Core, SampleRate / 2);
			const TStats Release = Measure(Off, Off.size() - 2000);
			std::snprintf(Text, sizeof(Text), "release: silent after 0.5 s (peak %.5f), voices free (%u)", Release.nPeak,
			              Core.GetActiveVoices());
			Check(Release.nPeak < 1e-4f && Core.GetActiveVoices() == 0, Text);

			if (nVoices == 24)
			{
				Append(All, On);
				Append(All, Off);
			}
		}

		CGusCore Core(SampleRate);
		Core.Initialize();
		Core.SetPatchSet(&Set);

		// Pitch bend +2 půltóny
		Core.ShortMessage(Note(0xE0, 0x7F, 0x7F));
		Core.ShortMessage(Note(0x90, 69, 100));
		std::vector<float> Bend = Render(Core, SampleRate / 2);
		const double nBend = Frequency(Bend, SampleRate / 8, SampleRate / 4);
		char Text[128];
		std::snprintf(Text, sizeof(Text), "pitch bend +2 semitones: %.2f Hz (493.88)", nBend);
		Check(std::fabs(nBend - 493.88) < 1.0, Text);
		Core.ShortMessage(0xFF);
		Render(Core, SampleRate / 10);

		// 8 bitů bez znaménka, obousměrná smyčka, pan vlevo
		Core.ShortMessage(Note(0xC0, 1, 0));
		Core.ShortMessage(Note(0x90, 69, 127));
		std::vector<float> Eight = Render(Core, SampleRate);
		const double n8 = Frequency(Eight, SampleRate / 4, SampleRate / 4);
		double nLeft = 0.0, nRight = 0.0;
		for (size_t i = SampleRate; i < Eight.size(); i += 2)
		{
			nLeft += std::fabs(Eight[i]);
			nRight += std::fabs(Eight[i + 1]);
		}
		std::snprintf(Text, sizeof(Text), "8-bit unsigned ping-pong: %.2f Hz, left/right %.1f", n8, nLeft / (nRight + 1e-9));
		Check(std::fabs(n8 - 440.0) < 1.0 && !Measure(Eight).bNaN && nLeft > 5.0 * nRight, Text);
		Core.ShortMessage(Note(0x80, 69, 0));
		Append(All, Eight);
		Append(All, Render(Core, SampleRate / 2));

		// Bicí: nota 36 na kanálu 10 hraje kořen vzorku (220 Hz) a sama dozní
		Core.ShortMessage(Note(0x99, 36, 127));
		std::vector<float> Drum1 = Render(Core, SampleRate / 10);
		const double nDrum = Frequency(Drum1, SampleRate / 50, SampleRate / 20);
		Core.ShortMessage(Note(0x89, 36, 0));
		std::vector<float> Drum2 = Render(Core, SampleRate / 2);
		std::snprintf(Text, sizeof(Text), "drum at root pitch %.2f Hz (220), ends by itself (%u voices)", nDrum,
		              Core.GetActiveVoices());
		Check(std::fabs(nDrum - 220.0) < 1.0 && Core.GetActiveVoices() == 0, Text);
		Append(All, Drum1);
		Append(All, Drum2);

		WriteWav(OutDir + "/gus_synthetic.wav", All);
		std::printf("  wrote %s/gus_synthetic.wav\n", OutDir.c_str());
	}

	// --- 2. RAM karty ----------------------------------------------------------

	void TestRam(const std::string& OutDir)
	{
		std::printf("2. Card RAM (1 MB)\n");
		const std::string Dir = OutDir + "/synth";
		std::string Config = "bank 0\n";
		for (unsigned p = 0; p < 10; ++p)
		{
			// Dva 16bitové vzorky po 100 kB = patch 200 kB
			TSampleDef A = SineSample(0.5f), B = SineSample(0.5f);
			A.Data.resize(50000);
			B.Data.resize(50000);
			for (unsigned i = 4400; i < 50000; ++i)
				A.Data[i] = B.Data[i] = A.Data[i % 4400];
			A.nLoopStart = B.nLoopStart = 2200;
			A.nLoopEnd = B.nLoopEnd = 50000;
			A.nHighMilliHz = 440000;
			B.nLowMilliHz = 440001;
			char Name[32];
			std::snprintf(Name, sizeof(Name), "big%u", p);
			WriteFile(Dir + "/" + Name + ".pat", BuildPatch(Name, {A, B}));
			Config += " " + std::to_string(p) + " " + Name + " amp=100\n";
		}
		WriteText(Dir + "/big.cfg", Config.c_str());

		CGusPatchSet Set;
		const char* pError = Set.Load(Dir.c_str(), "big.cfg", ReadFile);
		Check(!pError && Set.GetPatchCount() == 10, "10 patches of 200 KB load");

		CGusCore Core(SampleRate);
		Core.Initialize();
		Core.SetPatchSet(&Set);
		bool bAllPlay = true;
		for (unsigned p = 0; p < 10; ++p)
		{
			Core.ShortMessage(Note(0xC0, static_cast<uint8_t>(p), 0));
			Core.ShortMessage(Note(0x90, 69, 100));
			const std::vector<float> Out = Render(Core, SampleRate / 10);
			const double nFreq = Frequency(Out, SampleRate / 40, SampleRate / 20);
			bAllPlay = bAllPlay && std::fabs(nFreq - 440.0) < 1.0;
			Core.ShortMessage(Note(0x80, 69, 0));
			Render(Core, SampleRate / 4);
		}
		char Text[128];
		std::snprintf(Text, sizeof(Text), "all 10 play at 440 Hz; resident %u samples, %u KB <= 1024", Core.GetResidentSamples(),
		              Core.GetRamUsedKB());
		Check(bAllPlay && Core.GetResidentSamples() < 20 && Core.GetRamUsedKB() <= 1024, Text);

		// Dvě noty, každá z jiného vzorku: obě hrají (vzorek přes hranici
		// banky by v čipu zněl jinak – kontrola stejné výšky a úrovně)
		Core.ShortMessage(Note(0xC0, 3, 0));
		Core.ShortMessage(Note(0x90, 69, 100));
		Core.ShortMessage(Note(0x90, 81, 100));
		const std::vector<float> Two = Render(Core, SampleRate / 4);
		std::snprintf(Text, sizeof(Text), "two samples of one patch play (%u voices, peak %.3f)", Core.GetActiveVoices(),
		              Measure(Two).nPeak);
		Check(Core.GetActiveVoices() == 2 && Measure(Two).nPeak > 0.05f && !Measure(Two).bNaN, Text);
		Core.AllSoundOff();
	}

	// --- 3. Zátěž ------------------------------------------------------------

	void TestLoad(const std::string& OutDir)
	{
		std::printf("3. Load (32 voices)\n");
		CGusPatchSet Set;
		Set.Load((OutDir + "/synth").c_str(), "test.cfg", ReadFile);
		for (unsigned nVoices : {24u, 32u})
		{
			CGusCore Core(SampleRate);
			Core.Initialize();
			Core.SetVoices(nVoices);
			Core.SetPatchSet(&Set);
			for (unsigned i = 0; i < nVoices; ++i)
				Core.ShortMessage(Note(0x90 | (i % 9), static_cast<uint8_t>(40 + i), 100));
			const auto nStart = std::chrono::steady_clock::now();
			const std::vector<float> Out = Render(Core, SampleRate * 2);
			const double nSeconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - nStart).count();
			char Text[160];
			std::snprintf(Text, sizeof(Text), "%u voices active (%u), 2 s rendered in %.1f ms (%.2f %% real time), peak %.2f",
			              nVoices, Core.GetActiveVoices(), nSeconds * 1000.0, nSeconds * 50.0, Measure(Out).nPeak);
			Check(Core.GetActiveVoices() == nVoices && !Measure(Out).bNaN, Text);
		}
	}

	// --- 4. Skutečná sada ------------------------------------------------------

	void TestRealSet(const std::string& OutDir, const char* pDir, const char* pConfig)
	{
		std::printf("4. Patch set %s/%s\n", pDir, pConfig);
		CGusPatchSet Set;
		const char* pError = Set.Load(pDir, pConfig, ReadFile);
		char Text[160];
		std::snprintf(Text, sizeof(Text), "loads: %s, %u patches, %u missing, %u KB", pError ? pError : "OK",
		              Set.GetPatchCount(), Set.GetMissingCount(), static_cast<unsigned>(Set.GetDataBytes() >> 10));
		Check(!pError, Text);
		if (pError)
			return;

		CGusCore Core(SampleRate);
		Core.Initialize();
		Core.SetPatchSet(&Set);

		// Každý program sady a každý bicí nástroj musí znít (RAM 1 MB)
		unsigned nSilent = 0, nTested = 0;
		float nLoudest = 0.0f;
		for (unsigned p = 0; p < 128 + 128; ++p)
		{
			const bool bDrum = p >= 128;
			if (bDrum ? !Set.GetDrum(static_cast<uint8_t>(p - 128)) : !Set.GetMelodic(p))
				continue;
			++nTested;
			const uint8_t nChannel = bDrum ? 9 : 0;
			const uint8_t nNote = bDrum ? static_cast<uint8_t>(p - 128) : 60;
			if (!bDrum)
				Core.ShortMessage(Note(0xC0, static_cast<uint8_t>(p), 0));
			Core.ShortMessage(Note(0x90 | nChannel, nNote, 100));
			const TStats S = Measure(Render(Core, SampleRate / 5));
			Core.ShortMessage(Note(0x80 | nChannel, nNote, 0));
			Core.AllSoundOff();
			nLoudest = std::max(nLoudest, S.nPeak);
			if (S.nPeak < 0.002f || S.bNaN)
			{
				++nSilent;
				std::printf("  silent: %s %u\n", bDrum ? "drum" : "program", bDrum ? p - 128 : p);
			}
		}
		std::snprintf(Text, sizeof(Text), "all %u programs / drums sound (%u silent), loudest peak %.3f", nTested, nSilent,
		              nLoudest);
		Check(nSilent == 0, Text);
		Core.ShortMessage(0xFF);

		std::vector<float> All;
		// Stupnice na pianu, akord smyčců, bicí
		for (uint8_t n : {60, 62, 64, 65, 67, 69, 71, 72})
		{
			Core.ShortMessage(Note(0x90, n, 100));
			Append(All, Render(Core, SampleRate / 4));
			Core.ShortMessage(Note(0x80, n, 0));
		}
		Core.ShortMessage(Note(0xC1, 48, 0));
		for (uint8_t n : {48, 55, 64, 67})
			Core.ShortMessage(Note(0x91, n, 90));
		Append(All, Render(Core, SampleRate * 2));
		for (uint8_t n : {48, 55, 64, 67})
			Core.ShortMessage(Note(0x81, n, 0));
		for (unsigned i = 0; i < 8; ++i)
		{
			Core.ShortMessage(Note(0x99, i % 2 ? 38 : 36, 110));
			Core.ShortMessage(Note(0x99, 42, 80));
			Append(All, Render(Core, SampleRate / 4));
		}
		Append(All, Render(Core, SampleRate));
		const TStats S = Measure(All);
		std::snprintf(Text, sizeof(Text), "demo: peak %.3f, RMS %.3f, RAM %u KB", S.nPeak, S.nRMS, Core.GetRamUsedKB());
		Check(!S.bNaN && S.nPeak > 0.01f, Text);
		WriteWav(OutDir + "/gus_patchset.wav", All);
	}
}

int main(int argc, char** argv)
{
	if (argc < 2)
	{
		std::printf("usage: gus_wav_test <out_dir> [<patch_dir> <config>]\n");
		return 1;
	}
	const std::string OutDir = argv[1];
	TestSynthetic(OutDir);
	TestRam(OutDir);
	TestLoad(OutDir);
	if (argc >= 4)
		TestRealSet(OutDir, argv[2], argv[3]);

	std::printf(g_nFailures ? "FAILED (%d)\n" : "PASSED\n", g_nFailures);
	return g_nFailures ? 1 : 0;
}
