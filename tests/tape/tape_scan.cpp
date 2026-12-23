//
// tape_scan.cpp
//
// ACRSynth: kontrola skutečných sad pásků pro engine Tape (host, bez Circle) –
// tests/tape/build_tape_scan.sh.
//
//   tape_scan <složka tape> <výstupní složka> [middle_c_octave]
//
// Každou podsložku načte jako CTapeSynth (soubory *.wav podle abecedy, jména
// začínající tečkou se přeskočí, CTapeSet::LoadFile, Finalize) a vypíše počet not,
// rozsah (MIDI i název), přeskočené soubory s důvodem, chybějící klávesy v rozsahu,
// délku vzorků a měřítko sady. Do <výstupní složka>/<sada>.wav zapíše ukázku
// (preset M400 Classic): stupnice C4–C5 po 0,4 s, akord C3 E3 G3 C4 4 s
// a nejnižší + nejvyšší klávesa sady.
//
// Návratový kód 0 = všechny sady mají aspoň jednu notu.
//

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#include <dirent.h>
#include <strings.h>
#include <sys/stat.h>

#include "synth/granular/granularwav.h"
#include "synth/tape/tapecore.h"

namespace
{
	constexpr unsigned Rate = 48000;

	class CFileReader : public CGranularReader
	{
	public:
		explicit CFileReader(const std::string& Path) : m_pFile(fopen(Path.c_str(), "rb")), m_nSize(0)
		{
			if (m_pFile)
			{
				fseek(m_pFile, 0, SEEK_END);
				m_nSize = static_cast<uint64_t>(ftell(m_pFile));
			}
		}
		virtual ~CFileReader() override
		{
			if (m_pFile)
				fclose(m_pFile);
		}
		bool IsOpen() const { return m_pFile != nullptr; }
		virtual uint64_t GetSize() const override { return m_nSize; }
		virtual bool Read(uint64_t nOffset, void* pBuffer, size_t nSize) override
		{
			return fseek(m_pFile, static_cast<long>(nOffset), SEEK_SET) == 0 && fread(pBuffer, 1, nSize, m_pFile) == nSize;
		}

	private:
		FILE* m_pFile;
		uint64_t m_nSize;
	};

	std::vector<std::string> List(const std::string& Directory, bool bDirectories)
	{
		std::vector<std::string> Names;
		if (DIR* pDir = opendir(Directory.c_str()))
		{
			while (dirent* pEntry = readdir(pDir))
			{
				const std::string Name = pEntry->d_name;
				if (Name.empty() || Name[0] == '.')
					continue;
				struct stat Info;
				const bool bDirectory = stat((Directory + "/" + Name).c_str(), &Info) == 0 && S_ISDIR(Info.st_mode);
				if (bDirectory != bDirectories)
					continue;
				if (!bDirectories && (Name.size() < 5 || strcasecmp(Name.c_str() + Name.size() - 4, ".wav") != 0))
					continue;
				Names.push_back(Name);
			}
			closedir(pDir);
		}
		std::sort(Names.begin(), Names.end());
		return Names;
	}

	std::string NoteName(unsigned nNote, int nMiddleC)
	{
		static const char* const Names[12] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
		return std::string(Names[nNote % 12]) + std::to_string(static_cast<int>(nNote / 12) - 1 + (nMiddleC - 4));
	}

	uint32_t Msg(uint8_t nStatus, uint8_t nData1, uint8_t nData2 = 0) { return nStatus | (nData1 << 8) | (nData2 << 16); }

	void Put16(FILE* f, unsigned n) { fputc(n & 0xFF, f); fputc((n >> 8) & 0xFF, f); }
	void Put32(FILE* f, uint32_t n) { Put16(f, n & 0xFFFF); Put16(f, n >> 16); }

	void WriteWav(const std::string& Path, const std::vector<float>& Stereo)
	{
		FILE* f = fopen(Path.c_str(), "wb");
		if (!f)
			return;
		const uint32_t nData = static_cast<uint32_t>(Stereo.size() * 2);
		fwrite("RIFF", 1, 4, f);
		Put32(f, 36 + nData);
		fwrite("WAVEfmt ", 1, 8, f);
		Put32(f, 16);
		Put16(f, 1);
		Put16(f, 2);
		Put32(f, Rate);
		Put32(f, Rate * 4);
		Put16(f, 4);
		Put16(f, 16);
		fwrite("data", 1, 4, f);
		Put32(f, nData);
		for (float s : Stereo)
			Put16(f, static_cast<uint16_t>(static_cast<int16_t>(std::max(-1.0f, std::min(1.0f, s)) * 32767.0f)));
		fclose(f);
	}

	void Play(CTapeCore& Core, std::vector<float>& Out, double nSeconds)
	{
		const size_t nFrames = static_cast<size_t>(nSeconds * Rate);
		const size_t nStart = Out.size();
		Out.resize(nStart + nFrames * 2);
		Core.Render(Out.data() + nStart, nFrames);
	}
}

int main(int argc, char** argv)
{
	if (argc < 3)
	{
		fprintf(stderr, "usage: tape_scan <tape dir> <out dir> [middle_c_octave]\n");
		return 2;
	}
	const std::string Root = argv[1], OutDir = argv[2];
	const int nMiddleC = argc > 3 && argv[3][0] == '3' ? 3 : 4;
	mkdir(OutDir.c_str(), 0755);

	int nEmpty = 0;
	const std::vector<std::string> Sets = List(Root, true);
	printf("%zu sets in %s (middle C = C%d)\n", Sets.size(), Root.c_str(), nMiddleC);
	for (const std::string& SetName : Sets)
	{
		const std::string Directory = Root + "/" + SetName;
		CTapeSet Set;
		std::vector<std::string> Skipped;
		const std::vector<std::string> Files = List(Directory, false);
		double nMinSeconds = 1e9, nMaxSeconds = 0;
		for (const std::string& Name : Files)
		{
			CFileReader Reader(Directory + "/" + Name);
			const char* pError = "Cannot open file";
			if (!Reader.IsOpen() || !Set.LoadFile(Name.c_str(), Reader, nMiddleC, pError))
				Skipped.push_back(Name + ": " + pError);
		}
		Set.Finalize();
		if (Set.GetNoteCount() == 0)
		{
			printf("%-20s %zu files, NO NOTES -> N/A\n", SetName.c_str(), Files.size());
			++nEmpty;
			continue;
		}

		std::string Missing;
		for (unsigned n = Set.GetLowestNote(); n <= Set.GetHighestNote(); ++n)
		{
			unsigned nSampleNote = 0;
			const std::vector<int16_t>* pSample = Set.GetSample(n, nSampleNote);
			if (nSampleNote != n)
				Missing += " " + NoteName(n, nMiddleC);
			else
			{
				const double s = static_cast<double>(pSample->size()) / CTapeSet::StorageRate;
				nMinSeconds = std::min(nMinSeconds, s);
				nMaxSeconds = std::max(nMaxSeconds, s);
			}
		}
		printf("%-20s %2u notes %u-%u (%s-%s), %.1f-%.1f s, scale %.2f, %zu KB%s%s\n", SetName.c_str(), Set.GetNoteCount(),
		       Set.GetLowestNote(), Set.GetHighestNote(), NoteName(Set.GetLowestNote(), nMiddleC).c_str(),
		       NoteName(Set.GetHighestNote(), nMiddleC).c_str(), nMinSeconds, nMaxSeconds, Set.GetScale() * 32768.0f,
		       Set.GetMemorySize() / 1024, Missing.empty() ? "" : ", missing:", Missing.c_str());
		for (const std::string& S : Skipped)
			printf("    skipped %s\n", S.c_str());

		// Ladění a úroveň vzorků: odhad f0 (rozdílová funkce v okně 0,1 s od 1,0 s,
		// hledání ±6 půltónů kolem očekávané noty) a RMS vůči nejhlasitějšímu vzorku
		std::string Tuning;
		double nMaxCents = 0, nMinDb = 0;
		std::vector<double> Rms(CTapeSet::MaxNotes, 0.0);
		double nMaxRms = 0;
		for (unsigned n = Set.GetLowestNote(); n <= Set.GetHighestNote(); ++n)
		{
			unsigned nSampleNote = 0;
			const std::vector<int16_t>& S = *Set.GetSample(n, nSampleNote);
			if (nSampleNote != n || S.size() < 2 * CTapeSet::StorageRate)
				continue;
			const double nExpected = 440.0 * std::pow(2.0, (static_cast<int>(n) - 69) / 12.0);
			const size_t nStart = CTapeSet::StorageRate, nWindow = CTapeSet::StorageRate / 10;
			const int nLagLo = static_cast<int>(CTapeSet::StorageRate / (nExpected * std::pow(2.0, 0.5)));
			const int nLagHi = static_cast<int>(CTapeSet::StorageRate / (nExpected / std::pow(2.0, 0.5))) + 1;
			std::vector<double> D(nLagHi + 2, 0.0);
			for (int nLag = nLagLo - 1; nLag <= nLagHi + 1; ++nLag)
				for (size_t i = 0; i < nWindow; ++i)
				{
					const double d = S[nStart + i] - S[nStart + i + nLag];
					D[nLag] += d * d;
				}
			int nBest = nLagLo;
			for (int nLag = nLagLo; nLag <= nLagHi; ++nLag)
				if (D[nLag] < D[nBest])
					nBest = nLag;
			const double a = D[nBest - 1], b = D[nBest], c = D[nBest + 1];
			const double nDenominator = a - 2 * b + c;
			const double nLag = nBest + (nDenominator > 0 ? 0.5 * (a - c) / nDenominator : 0.0);
			const double nCents = 1200.0 * std::log2(CTapeSet::StorageRate / nLag / nExpected);
			double nSum = 0;
			for (size_t i = 0; i < 2 * nWindow; ++i)
				nSum += static_cast<double>(S[nStart + i]) * S[nStart + i];
			Rms[n] = std::sqrt(nSum / (2 * nWindow));
			nMaxRms = std::max(nMaxRms, Rms[n]);
			nMaxCents = std::max(nMaxCents, std::fabs(nCents));
			char Item[32];
			snprintf(Item, sizeof(Item), " %s%+.0f", NoteName(n, nMiddleC).c_str(), nCents);
			Tuning += Item;
		}
		std::string Levels;
		for (unsigned n = Set.GetLowestNote(); n <= Set.GetHighestNote(); ++n)
			if (Rms[n] > 0)
			{
				const double nDb = 20.0 * std::log10(Rms[n] / nMaxRms);
				nMinDb = std::min(nMinDb, nDb);
				char Item[32];
				snprintf(Item, sizeof(Item), " %.0f", nDb);
				Levels += Item;
			}
		printf("    f0 (cents):%s  max %.0f\n    level (dB):%s  min %.0f\n", Tuning.c_str(), nMaxCents, Levels.c_str(),
		       nMinDb);

		// Ukázka: stupnice C4–C5, akord, nejnižší a nejvyšší klávesa
		CTapeCore Core(Rate);
		Core.Initialize(35);
		Core.SetTapeSet(&Set);
		Core.SetPreset(0);
		std::vector<float> Out;
		const uint8_t Scale[] = {60, 62, 64, 65, 67, 69, 71, 72};
		for (uint8_t n : Scale)
		{
			Core.ShortMessage(Msg(0x90, n, 100));
			Play(Core, Out, 0.4);
			Core.ShortMessage(Msg(0x80, n));
		}
		Play(Core, Out, 0.3);
		const uint8_t Chord[] = {48, 52, 55, 60};
		for (uint8_t n : Chord)
			Core.ShortMessage(Msg(0x90, n, 100));
		Play(Core, Out, 4.0);
		for (uint8_t n : Chord)
			Core.ShortMessage(Msg(0x80, n));
		Play(Core, Out, 0.5);
		const uint8_t Ends[] = {static_cast<uint8_t>(Set.GetLowestNote()), static_cast<uint8_t>(Set.GetHighestNote())};
		for (uint8_t n : Ends)
		{
			Core.ShortMessage(Msg(0x90, n, 100));
			Play(Core, Out, 1.5);
			Core.ShortMessage(Msg(0x80, n));
			Play(Core, Out, 0.3);
		}
		WriteWav(OutDir + "/" + SetName + ".wav", Out);
	}
	return nEmpty ? 1 : 0;
}
