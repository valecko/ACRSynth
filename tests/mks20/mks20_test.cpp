//
// mks20_test.cpp
//
// ACRSynth: host test enginu MKS-20 (bez Circle), viz docs/TESTS_MKS20.md.
//   mks20_test <výstupní složka> [složka s ROM]
// Bez ROM: tabulka souborů, hláška o chybějící ROM, emulace s prázdnými ROM
// (bez pádu, bez NaN) a zátěž: CPU HD63701 + čip SA se všemi 160 částmi
// aktivními (nejhorší případ). S ROM (archive/roms/mks20): pro každý model
// a zvuk ladění A4, akord 16 not, sustain pedál, NaN / clipping, zátěž a WAV.
//
// This file is part of ACRSynth (mt32-pi fork), GPLv3+.
//

#include <dirent.h>
#include <strings.h>

#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#include "synth/mks20/mks20core.h"
#include "synth/mks20/sound_chip.h"
#include "synth/mks20/spaced.h"

namespace
{
	constexpr unsigned OutputRate = 48000;
	unsigned Failures = 0;

	#define CHECK(Cond, ...)                         \
		do                                           \
		{                                            \
			if (Cond)                                \
				printf("  OK   ");                   \
			else                                     \
			{                                        \
				printf("  FAIL ");                   \
				++Failures;                          \
			}                                        \
			printf(__VA_ARGS__);                     \
			printf("\n");                            \
		} while (0)

	double Seconds(std::chrono::steady_clock::time_point Start)
	{
		return std::chrono::duration<double>(std::chrono::steady_clock::now() - Start).count();
	}

	// Soubor ve složce bez ohledu na velikost písmen (jako FAT na SD kartě)
	bool ReadRom(const char* pName, uint8_t* pBuffer, size_t nSize, void* pContext)
	{
		const std::string Dir = static_cast<const char*>(pContext);
		DIR* pDir = opendir(Dir.c_str());
		if (!pDir)
			return false;
		std::string Path;
		while (dirent* pEntry = readdir(pDir))
			if (strcasecmp(pEntry->d_name, pName) == 0)
				Path = Dir + "/" + pEntry->d_name;
		closedir(pDir);
		if (Path.empty())
			return false;

		FILE* pFile = fopen(Path.c_str(), "rb");
		if (!pFile)
			return false;
		fseek(pFile, 0, SEEK_END);
		const long nFileSize = ftell(pFile);
		fseek(pFile, 0, SEEK_SET);
		const bool bOK = nFileSize == static_cast<long>(nSize) && fread(pBuffer, 1, nSize, pFile) == nSize;
		fclose(pFile);
		if (!bOK)
			printf("  %s: size %ld, expected %zu\n", Path.c_str(), nFileSize, nSize);
		return bOK;
	}

	uint32_t Crc32(const uint8_t* p, size_t n)
	{
		uint32_t c = 0xFFFFFFFF;
		for (size_t i = 0; i < n; ++i)
		{
			c ^= p[i];
			for (int k = 0; k < 8; ++k)
				c = (c >> 1) ^ (0xEDB88320 & (0u - (c & 1)));
		}
		return ~c;
	}

	void WriteWav(const std::string& Path, const std::vector<float>& Samples)
	{
		FILE* pFile = fopen(Path.c_str(), "wb");
		if (!pFile)
			return;
		const uint32_t nData = static_cast<uint32_t>(Samples.size() * 2);
		const uint32_t nRate = OutputRate, nByteRate = OutputRate * 4, nRiff = 36 + nData, nFmt = 16;
		const uint16_t nPCM = 1, nChannels = 2, nAlign = 4, nBits = 16;
		fwrite("RIFF", 1, 4, pFile);
		fwrite(&nRiff, 4, 1, pFile);
		fwrite("WAVEfmt ", 1, 8, pFile);
		fwrite(&nFmt, 4, 1, pFile);
		fwrite(&nPCM, 2, 1, pFile);
		fwrite(&nChannels, 2, 1, pFile);
		fwrite(&nRate, 4, 1, pFile);
		fwrite(&nByteRate, 4, 1, pFile);
		fwrite(&nAlign, 2, 1, pFile);
		fwrite(&nBits, 2, 1, pFile);
		fwrite("data", 1, 4, pFile);
		fwrite(&nData, 4, 1, pFile);
		for (float x : Samples)
		{
			const float y = x > 1.0f ? 1.0f : x < -1.0f ? -1.0f : x;
			const int16_t s = static_cast<int16_t>(y * 32767.0f);
			fwrite(&s, 2, 1, pFile);
		}
		fclose(pFile);
	}

	struct TStats
	{
		float nPeak = 0.0f;
		double nRms = 0.0;
		bool bFinite = true;
	};

	TStats Render(CMKS20Core& Core, float nSeconds, std::vector<float>* pAll = nullptr, std::vector<float>* pThis = nullptr)
	{
		TStats Stats;
		const size_t nFrames = static_cast<size_t>(nSeconds * OutputRate);
		float Buffer[256 * 2];
		double nSum = 0.0;
		for (size_t n = 0; n < nFrames; n += 256)
		{
			const size_t nCount = nFrames - n < 256 ? nFrames - n : 256;
			Core.Render(Buffer, nCount);
			for (size_t i = 0; i < nCount * 2; ++i)
			{
				const float x = Buffer[i];
				if (!std::isfinite(x))
					Stats.bFinite = false;
				Stats.nPeak = fabsf(x) > Stats.nPeak ? fabsf(x) : Stats.nPeak;
				nSum += static_cast<double>(x) * x;
				if (pAll)
					pAll->push_back(x);
				if (pThis)
					pThis->push_back(x);
			}
		}
		Stats.nRms = sqrt(nSum / (nFrames * 2 > 0 ? nFrames * 2 : 1));
		return Stats;
	}

	// Základní kmitočet (autokorelace levého kanálu, 60-2000 Hz)
	double Pitch(const std::vector<float>& Stereo)
	{
		const size_t nStart = Stereo.size() / 2 / 4;
		const size_t nLength = 8192;
		if (Stereo.size() / 2 < nStart + nLength + OutputRate / 60)
			return 0.0;
		std::vector<double> x(nLength + OutputRate / 60 + 2);
		for (size_t i = 0; i < x.size(); ++i)
			x[i] = Stereo[(nStart + i) * 2];

		const unsigned nMinLag = OutputRate / 2000, nMaxLag = OutputRate / 60;
		std::vector<double> r(nMaxLag + 2, 0.0);
		for (unsigned nLag = nMinLag - 1; nLag <= nMaxLag + 1; ++nLag)
		{
			double s = 0.0;
			for (size_t i = 0; i < nLength; ++i)
				s += x[i] * x[i + nLag];
			r[nLag] = s;
		}
		// První výrazné maximum (> 0,8 globálního), aby se nevzala oktáva níž
		double nMax = 0.0;
		for (unsigned nLag = nMinLag; nLag <= nMaxLag; ++nLag)
			nMax = r[nLag] > nMax ? r[nLag] : nMax;
		for (unsigned nLag = nMinLag; nLag <= nMaxLag; ++nLag)
			if (r[nLag] > 0.8 * nMax && r[nLag] >= r[nLag - 1] && r[nLag] >= r[nLag + 1])
			{
				const double a = r[nLag - 1], b = r[nLag], c = r[nLag + 1];
				const double d = (a - 2 * b + c) != 0.0 ? 0.5 * (a - c) / (a - 2 * b + c) : 0.0;
				return static_cast<double>(OutputRate) / (nLag + d);
			}
		return 0.0;
	}

	void NoteOn(CMKS20Core& Core, uint8_t nNote, uint8_t nVelocity = 100) { Core.ShortMessage(0x90, nNote, nVelocity); }
	void NoteOff(CMKS20Core& Core, uint8_t nNote) { Core.ShortMessage(0x80, nNote, 0); }

	// Bez ROM: tabulka souborů a hláška
	void TestRomTable(const char* pEmptyDir)
	{
		printf("ROM table and missing ROMs\n");
		CHECK(CMKS20RomSet::GetFileSize(0) == 0x2000 && CMKS20RomSet::GetFileSize(1) == 0x20000 && CMKS20RomSet::GetFileSize(7) == 0x20000,
		      "file sizes 8 KB program, 128 KB wave / params");
		for (unsigned m = 0; m < CMKS20Core::ModelCount; ++m)
		{
			printf("  %s:", CMKS20Core::GetModelName(static_cast<CMKS20Core::TModel>(m)));
			for (unsigned i = 0; i < CMKS20RomSet::FileCount; ++i)
				if (const char* p = CMKS20RomSet::GetFileName(static_cast<CMKS20Core::TModel>(m), i))
					printf(" %s", p);
			printf("\n");
		}
		CMKS20RomSet Set;
		const bool bLoaded = Set.Load(CMKS20Core::ModelMKS20, ReadRom, const_cast<char*>(pEmptyDir));
		CHECK(!bLoaded && Set.GetMissing() && strcmp(Set.GetMissing(), "RD200_B.bin") == 0, "empty folder: missing %s",
		      Set.GetMissing() ? Set.GetMissing() : "(none)");
		const char* pError = "Missing MKS-20 ROMs"; // m_pInitError v CMKS20Synth
		CHECK(strlen(pError) <= 21, "init error \"%s\" fits the OLED (%zu chars)", pError, strlen(pError));
		CHECK(strlen("MKS-20 ROMs -> mks20/") <= 21, "CPanel::NeedFor fits the OLED");
		for (unsigned t = 0; t < CMKS20Core::ToneCount; ++t)
			CHECK(strlen(CMKS20Core::GetToneName(CMKS20Core::ModelMKS20, t)) <= 18 &&
			          strlen(CMKS20Core::GetToneName(CMKS20Core::ModelMK80, t)) <= 18,
			      "tone %u names %s / %s", t + 1, CMKS20Core::GetToneName(CMKS20Core::ModelMKS20, t),
			      CMKS20Core::GetToneName(CMKS20Core::ModelMK80, t));
	}

	// Bez ROM: emulace s prázdnými (nulovými) ROM – nesmí spadnout ani dát NaN
	void TestEmptyRoms()
	{
		printf("Emulation with zeroed ROMs (smoke test)\n");
		std::vector<uint8_t> Program(CMKS20Core::ProgramRomSize, 0), Wave(CMKS20Core::WaveRomSize, 0), Params(CMKS20Core::ParamsRomSize, 0);
		CMKS20Core::TRoms Roms = {};
		Roms.pProgram = Program.data();
		for (unsigned s = 0; s < 2; ++s)
			for (unsigned c = 0; c < 3; ++c)
				Roms.pWave[s][c] = Wave.data();
		Roms.pParams = Params.data();

		CMKS20Core Core(OutputRate);
		auto Start = std::chrono::steady_clock::now();
		const bool bStarted = Core.Start(CMKS20Core::ModelMKS20, Roms, 0);
		CHECK(bStarted, "Start() %.1f ms", Seconds(Start) * 1000.0);
		NoteOn(Core, 60);
		Start = std::chrono::steady_clock::now();
		const TStats Stats = Render(Core, 1.0f);
		const double nCpu = Seconds(Start);
		CHECK(Stats.bFinite && Stats.nPeak < 1.0f, "1 s rendered, finite, peak %.4f", Stats.nPeak);
		printf("  MEAS emulation with chorus %.1f ms per 1 s of audio\n", nCpu * 1000.0);
		Core.ShortMessage(0xB0, 93, 0);
		Start = std::chrono::steady_clock::now();
		Render(Core, 1.0f);
		printf("  MEAS emulation without chorus %.1f ms per 1 s of audio\n", Seconds(Start) * 1000.0);
		Core.ShortMessage(0xB0, 93, 64);
		Start = std::chrono::steady_clock::now();
		for (unsigned t = 0; t < CMKS20Core::ToneCount; ++t)
			Core.ShortMessage(0xC0, static_cast<uint8_t>(t), 0);
		printf("  MEAS 8 tone changes %.2f ms\n", Seconds(Start) * 1000.0);
		CHECK(Core.GetTone() == 7, "program change 7 -> tone %u", Core.GetTone() + 1);
		Core.ShortMessage(0xB0, 102, 0);
		CHECK(Core.GetTone() == 0, "CC 102 = 0 -> tone 1");
		Core.AllSoundOff();
		CHECK(Core.GetHeldNotes() == 0, "AllSoundOff releases held notes");
	}

	// Nejhorší případ zvukového čipu: všech 16 hlasů x 10 částí aktivních
	void TestChipLoad()
	{
		printf("Sound chip worst case (160 active parts)\n");
		std::vector<uint8_t> Wave(CMKS20Core::WaveRomSize);
		for (size_t i = 0; i < Wave.size(); ++i)
			Wave[i] = static_cast<uint8_t>(i * 37 + (i >> 7));
		SoundChip* pChip = new SoundChip(Wave.data(), Wave.data(), Wave.data());
		for (unsigned v = 0; v < 16; ++v)
		{
			pChip->write(v * 0x100 + 6, 3); // flags 0 / 1 (hlas zapnutý, smyčka)
			for (unsigned p = 0; p < 10; ++p)
			{
				const unsigned nBase = v * 0x100 + p * 0x10;
				pChip->write(nBase + 0, 0x40 + v);
				pChip->write(nBase + 1, 0x10 * p);
				pChip->write(nBase + 2, 0x20);
				pChip->write(nBase + 3, static_cast<uint8_t>(p * 8 + v));
				pChip->write(nBase + 4, 0xE0);
				pChip->write(nBase + 5, 0x01);
				pChip->write(nBase + 7, 0x10);
			}
		}
		const unsigned Rates[] = {20000, 32000};
		for (unsigned nRate : Rates)
		{
			int64_t nSum = 0;
			const auto Start = std::chrono::steady_clock::now();
			for (unsigned i = 0; i < nRate; ++i)
				nSum += pChip->update();
			printf("  MEAS chip update %u kHz, 160 parts: %.1f ms per 1 s (checksum %lld)\n", nRate / 1000, Seconds(Start) * 1000.0,
			       static_cast<long long>(nSum));
		}
		delete pChip;

		// Chorus SpaceD na 32 kHz (běží na zdrojové frekvenci tónu)
		SpaceD* pChorus = new SpaceD();
		pChorus->reset();
		pChorus->rate = spaceDRateFromMs(100.0f);
		pChorus->depth = spaceDDepth(0.5f);
		int64_t nSum = 0;
		const auto Start = std::chrono::steady_clock::now();
		for (unsigned i = 0; i < 32000; ++i)
		{
			pChorus->audioInL = pChorus->audioInR = static_cast<int32_t>((i * 7919u) & 0xffff) << 8;
			pChorus->process();
			nSum += pChorus->audioOutL;
		}
		printf("  MEAS chorus SpaceD 32 kHz: %.1f ms per 1 s (checksum %lld)\n", Seconds(Start) * 1000.0, static_cast<long long>(nSum));
		delete pChorus;
	}

	// S ROM: celý model
	void TestModel(CMKS20Core::TModel Model, const char* pRomDir, const std::string& OutDir)
	{
		const char* pModel = CMKS20Core::GetModelName(Model);
		CMKS20RomSet Set;
		if (!Set.Load(Model, ReadRom, const_cast<char*>(pRomDir)))
		{
			printf("%s: ROMs not found (missing %s), skipped\n", pModel, Set.GetMissing());
			return;
		}
		printf("%s with ROMs from %s\n", pModel, pRomDir);
		for (unsigned i = 0; i < CMKS20RomSet::FileCount; ++i)
			if (const char* p = CMKS20RomSet::GetFileName(Model, i))
			{
				const uint8_t* pData = i == 0 ? Set.GetRoms().pProgram : i == 7 ? Set.GetRoms().pParams : Set.GetRoms().pWave[(i - 1) / 3][(i - 1) % 3];
				printf("  %-20s CRC32 %08X\n", p, Crc32(pData, CMKS20RomSet::GetFileSize(i)));
			}

		std::vector<float> Demo;
		for (unsigned t = 0; t < CMKS20Core::ToneCount; ++t)
		{
			const char* pTone = CMKS20Core::GetToneName(Model, t);
			CMKS20Core Core(OutputRate);
			CHECK(Core.Start(Model, Set.GetRoms(), t), "%s tone %u %s started (%u Hz)", pModel, t + 1, pTone, Core.GetSourceRate());
			Core.SetChorus(false, 5, 14);
			Render(Core, 0.1f);

			// Ladění A4 (bez chorusu)
			std::vector<float> Note;
			NoteOn(Core, 69);
			Render(Core, 1.0f, &Demo, &Note);
			NoteOff(Core, 69);
			Render(Core, 0.3f, &Demo);
			const double nHz = Pitch(Note);
			const double nCents = nHz > 0.0 ? 1200.0 * log2(nHz / 440.0) : 9999.0;
			CHECK(fabs(nCents) < 15.0, "  A4 %.2f Hz (%+.1f cents)", nHz, nCents);

			// Akord 16 not s chorusem, zátěž
			Core.SetChorus(true, 5, 14);
			const auto Start = std::chrono::steady_clock::now();
			for (unsigned n = 0; n < 16; ++n)
				NoteOn(Core, static_cast<uint8_t>(36 + n * 3), 127);
			const TStats Chord = Render(Core, 1.0f, &Demo);
			const double nCpu = Seconds(Start);
			for (unsigned n = 0; n < 16; ++n)
				NoteOff(Core, static_cast<uint8_t>(36 + n * 3));
			Render(Core, 0.5f, &Demo);
			CHECK(Chord.bFinite && Chord.nPeak < 1.0f, "  16-note chord vel 127: finite, peak %.3f (rms %.3f)", Chord.nPeak, Chord.nRms);
			printf("  MEAS %s %s: %.1f ms CPU per 1 s of audio (16 notes, chorus)\n", pModel, pTone, nCpu * 1000.0);

			// Sustain pedál: nota drží po uvolnění klávesy, po pedálu doznívá
			Core.ShortMessage(0xB0, 64, 127);
			NoteOn(Core, 60);
			Render(Core, 0.3f, &Demo);
			NoteOff(Core, 60);
			Render(Core, 0.5f, &Demo);
			const TStats Held = Render(Core, 0.2f, &Demo);
			Core.ShortMessage(0xB0, 64, 0);
			Render(Core, 2.5f, &Demo);
			const TStats Released = Render(Core, 0.2f, &Demo);
			CHECK(Held.nRms > 4.0 * Released.nRms && Held.nRms > 1e-4, "  sustain: held rms %.5f, after pedal up %.5f", Held.nRms,
			      Released.nRms);
		}
		WriteWav(OutDir + "/mks20_" + (Model == CMKS20Core::ModelMK80 ? "mk80" : "mks20") + "_demo.wav", Demo);
	}
}

int main(int argc, char** argv)
{
	const std::string OutDir = argc > 1 ? argv[1] : ".";
	const char* pRomDir = argc > 2 ? argv[2] : nullptr;

	TestRomTable(OutDir.c_str());
	TestEmptyRoms();
	TestChipLoad();
	if (pRomDir)
	{
		TestModel(CMKS20Core::ModelMKS20, pRomDir, OutDir);
		TestModel(CMKS20Core::ModelMK80, pRomDir, OutDir);
	}
	else
		printf("No ROM folder: tests with ROMs skipped (put the ROMs into archive/roms/mks20)\n");

	printf(Failures ? "FAILED (%u)\n" : "ALL OK\n", Failures);
	return Failures ? 1 : 0;
}
