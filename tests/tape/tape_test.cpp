//
// tape_test.cpp
//
// ACRSynth: host test jádra enginu Tape (CTapeSet, CTapeCore) – bez Circle, v kontejneru
// mt32pi-build (tests/tape/build_tape_test.sh).
//
//   tape_test <out dir>
//
// - názvy souborů -> nota (C3, F#4, Bb2, Fs3, fl_g2, 043, middle_c_octave 3 / 4)
// - načtení WAV z paměti (16 bit stereo 44,1 kHz, 24 bit mono, float), nota ze smpl,
//   duplicitní nota odmítnuta, sada bez normalizace jednotlivých kláves
// - ladění: A4 = 440 Hz (48 kHz i 44,1 kHz výstup), klávesa bez vzorku transponuje,
//   rychlost motoru +1 půltón, pitch bend, nestejné ladění kláves (stálé pro klávesu)
// - délka pásku: konec pásku (3 s, 8 s) = ticho i s drženou klávesou, krátký vzorek
// - wow / flutter: kolísání kmitočtu roste s parametrem, bez nich stálé
// - náběh hlavy, uvolnění, sustain, znovu stisknutá klávesa, 35 hlasů + krádež
// - šum podle hrajících pásků, saturace (crest factor), tón (útlum 5 kHz)
// - každý preset: akord zní, bez NaN, špička < 1,5, po uvolnění ticho
// - zátěž: µs na 1 s výstupu s 35 hlasy
// - sada ze souborů WAV (výběr a pořadí jako CTapeSynth): syntetická flétna zní
//   (<out dir>/tape_synthetic.wav), prázdná sada = 0 not = N/A, ticho (<out dir>/tape_na.wav)
// - demo <out dir>/tape_demo.wav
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

#include <dirent.h>
#include <strings.h>
#include <sys/stat.h>

#include "synth/granular/granularwav.h"
#include "synth/tape/tapecore.h"

namespace
{
	constexpr unsigned Rate = 48000;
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

	// WAV v paměti
	class CMemoryReader : public CGranularReader
	{
	public:
		explicit CMemoryReader(const std::vector<uint8_t>& Data) : m_Data(Data) {}
		virtual uint64_t GetSize() const override { return m_Data.size(); }
		virtual bool Read(uint64_t nOffset, void* pBuffer, size_t nSize) override
		{
			if (nOffset + nSize > m_Data.size())
				return false;
			std::memcpy(pBuffer, m_Data.data() + nOffset, nSize);
			return true;
		}

	private:
		const std::vector<uint8_t>& m_Data;
	};

	void Put16(std::vector<uint8_t>& D, unsigned n) { D.push_back(n & 0xFF); D.push_back((n >> 8) & 0xFF); }
	void Put32(std::vector<uint8_t>& D, uint32_t n) { Put16(D, n & 0xFFFF); Put16(D, n >> 16); }

	// nFormat: 16 = PCM 16, 24 = PCM 24, 3 = float 32
	std::vector<uint8_t> MakeWav(const std::vector<float>& Samples, unsigned nChannels, unsigned nRate, unsigned nFormat,
	                             int nUnityNote = -1)
	{
		const unsigned nBits = nFormat == 3 ? 32 : nFormat, nBytes = nBits / 8;
		std::vector<uint8_t> D;
		const uint32_t nData = static_cast<uint32_t>(Samples.size() * nBytes);
		const uint32_t nSmpl = nUnityNote >= 0 ? 8 + 36 : 0;
		D.insert(D.end(), {'R', 'I', 'F', 'F'});
		Put32(D, 4 + 8 + 16 + nSmpl + 8 + nData);
		D.insert(D.end(), {'W', 'A', 'V', 'E', 'f', 'm', 't', ' '});
		Put32(D, 16);
		Put16(D, nFormat == 3 ? 3 : 1);
		Put16(D, nChannels);
		Put32(D, nRate);
		Put32(D, nRate * nChannels * nBytes);
		Put16(D, nChannels * nBytes);
		Put16(D, nBits);
		if (nUnityNote >= 0)
		{
			D.insert(D.end(), {'s', 'm', 'p', 'l'});
			Put32(D, 36);
			for (int i = 0; i < 3; ++i)
				Put32(D, 0);
			Put32(D, static_cast<uint32_t>(nUnityNote));
			for (int i = 0; i < 5; ++i)
				Put32(D, 0);
		}
		D.insert(D.end(), {'d', 'a', 't', 'a'});
		Put32(D, nData);
		for (float s : Samples)
		{
			if (nFormat == 3)
			{
				uint32_t n;
				std::memcpy(&n, &s, 4);
				Put32(D, n);
			}
			else if (nFormat == 16)
				Put16(D, static_cast<uint16_t>(static_cast<int16_t>(std::lround(s * 32767.0))));
			else
			{
				const int32_t n = static_cast<int32_t>(std::lround(s * 8388607.0));
				D.push_back(n & 0xFF);
				D.push_back((n >> 8) & 0xFF);
				D.push_back((n >> 16) & 0xFF);
			}
		}
		return D;
	}

	// Sinus (mono int16, 48 kHz) pro sadu
	std::vector<int16_t> Sine(double nFrequency, double nSeconds, double nAmplitude = 0.5)
	{
		std::vector<int16_t> S(static_cast<size_t>(nSeconds * Rate));
		for (size_t i = 0; i < S.size(); ++i)
			S[i] = static_cast<int16_t>(std::lround(nAmplitude * 32767.0 * std::sin(2.0 * Pi * nFrequency * i / Rate)));
		return S;
	}

	double NoteFrequency(int nNote) { return 440.0 * std::pow(2.0, (nNote - 69) / 12.0); }

	// Mono (levý kanál) z rendru
	std::vector<float> RenderMono(CTapeCore& Core, double nSeconds, unsigned nRate = Rate)
	{
		std::vector<float> Out(static_cast<size_t>(nSeconds * nRate));
		std::vector<float> Block(256 * 2);
		for (size_t nDone = 0; nDone < Out.size();)
		{
			const size_t n = std::min<size_t>(256, Out.size() - nDone);
			Core.Render(Block.data(), n);
			for (size_t i = 0; i < n; ++i)
				Out[nDone + i] = Block[i * 2];
			nDone += n;
		}
		return Out;
	}

	double Rms(const std::vector<float>& S, size_t nFrom, size_t nTo)
	{
		nTo = std::min(nTo, S.size());
		double nSum = 0;
		for (size_t i = nFrom; i < nTo; ++i)
			nSum += S[i] * S[i];
		return nTo > nFrom ? std::sqrt(nSum / (nTo - nFrom)) : 0.0;
	}

	double Peak(const std::vector<float>& S, size_t nFrom, size_t nTo)
	{
		double nPeak = 0;
		for (size_t i = nFrom; i < std::min(nTo, S.size()); ++i)
			nPeak = std::max(nPeak, static_cast<double>(std::fabs(S[i])));
		return nPeak;
	}

	// Kmitočet z kladných průchodů nulou (lineární interpolace)
	double Frequency(const std::vector<float>& S, size_t nFrom, size_t nTo, unsigned nRate = Rate)
	{
		double nFirst = -1, nLast = -1;
		int nCrossings = 0;
		for (size_t i = nFrom + 1; i < std::min(nTo, S.size()); ++i)
			if (S[i - 1] < 0 && S[i] >= 0)
			{
				const double t = (i - 1) + S[i - 1] / (S[i - 1] - S[i]);
				if (nFirst < 0)
					nFirst = t;
				nLast = t;
				++nCrossings;
			}
		return nCrossings > 1 ? (nCrossings - 1) * nRate / (nLast - nFirst) : 0.0;
	}

	// Kolísání kmitočtu: směrodatná odchylka v centech z oken po 20 ms
	double FrequencyDeviationCents(const std::vector<float>& S, size_t nFrom, size_t nTo, double nNominal)
	{
		std::vector<double> Cents;
		for (size_t i = nFrom; i + Rate / 50 <= nTo; i += Rate / 50)
		{
			const double f = Frequency(S, i, i + Rate / 50);
			if (f > 0)
				Cents.push_back(1200.0 * std::log2(f / nNominal));
		}
		double nMean = 0;
		for (double c : Cents)
			nMean += c;
		nMean /= std::max<size_t>(Cents.size(), 1);
		double nVar = 0;
		for (double c : Cents)
			nVar += (c - nMean) * (c - nMean);
		return std::sqrt(nVar / std::max<size_t>(Cents.size(), 1));
	}

	// Čistý pásek: vše vypnuto, okamžitý náběh a krátké uvolnění
	void CleanTape(CTapeCore& Core)
	{
		const uint8_t Zero[] = {16, 17, 19, 80, 82, 73};
		for (uint8_t cc : Zero)
			Core.ShortMessage(Msg(0xB0, cc, 0));
		Core.ShortMessage(Msg(0xB0, 74, 127)); // tón otevřený
		Core.ShortMessage(Msg(0xB0, 81, 64));  // jmenovitá rychlost
		Core.ShortMessage(Msg(0xB0, 72, 0));   // uvolnění 10 ms
		Core.ShortMessage(Msg(0xB0, 18, 81));  // pásek ~8 s
	}

	void WriteWav(const std::string& Path, const std::vector<float>& Stereo, unsigned nRate)
	{
		FILE* f = fopen(Path.c_str(), "wb");
		if (!f)
			return;
		std::vector<uint8_t> D;
		std::vector<float> S(Stereo);
		const auto W = MakeWav(S, 2, nRate, 16);
		fwrite(W.data(), 1, W.size(), f);
		fclose(f);
	}
}

int main(int argc, char** argv)
{
	const std::string OutDir = argc > 1 ? argv[1] : ".";

	printf("Note names\n");
	{
		struct
		{
			const char* pName;
			int nOctave;
			int nExpected;
		} Cases[] = {
			{"C4.wav", 4, 60}, {"C3.wav", 3, 60}, {"C3.wav", 4, 48}, {"A4.WAV", 4, 69}, {"F#4.wav", 4, 66}, {"Bb2.wav", 4, 46},
			{"Fs3.wav", 4, 54}, {"Flute G2.wav", 4, 43}, {"fl_g2.wav", 4, 43}, {"Cello A#2 v1.wav", 4, 46},
			{"STR_Ab2.wav", 4, 44}, {"043.wav", 4, 43}, {"60.wav", 3, 60}, {"MkII Violins D#5.wav", 4, 75},
			{"C-1.wav", 4, 0}, {"Cello.wav", 4, -1}, {"Strings 1.wav", 4, -1}, {"200.wav", 4, -1}, {"dir/E3.wav", 4, 52},
			{"Choir Ab3 (2).wav", 4, 56}, {"Bass.wav", 4, -1}, {"G9.wav", 4, 127}, {"A9.wav", 4, -1},
		};
		for (const auto& C : Cases)
		{
			const int n = CTapeSet::ParseNoteName(C.pName, C.nOctave);
			Check(n == C.nExpected, "\"%s\" (C%d = 60) -> %d (expected %d)", C.pName, C.nOctave, n, C.nExpected);
		}
	}

	printf("Loading WAV files\n");
	{
		CTapeSet Set;
		const char* pError = nullptr;

		// 16 bit stereo 44,1 kHz, A4 v názvu, úroveň 0,25
		std::vector<float> St(44100 * 2 * 2);
		for (size_t i = 0; i < St.size() / 2; ++i)
			St[i * 2] = St[i * 2 + 1] = static_cast<float>(0.25 * std::sin(2 * Pi * 440.0 * i / 44100));
		const auto W1 = MakeWav(St, 2, 44100, 16);
		CMemoryReader R1(W1);
		Check(Set.LoadFile("Test A4.wav", R1, 4, pError), "16 bit stereo 44.1 kHz loaded");

		// 24 bit mono, nota jen ze smpl (72), úroveň 0,5
		std::vector<float> M(48000);
		for (size_t i = 0; i < M.size(); ++i)
			M[i] = static_cast<float>(0.5 * std::sin(2 * Pi * 523.25 * i / 48000));
		const auto W2 = MakeWav(M, 1, 48000, 24, 72);
		CMemoryReader R2(W2);
		Check(Set.LoadFile("Strings.wav", R2, 4, pError), "24 bit mono, note from smpl loaded");

		// float 32, C3 (48)
		const auto W3 = MakeWav(M, 1, 96000, 3);
		CMemoryReader R3(W3);
		Check(Set.LoadFile("x_C3.wav", R3, 4, pError), "float 32 bit 96 kHz loaded");

		// duplicitní nota
		CMemoryReader R4(W1);
		pError = nullptr;
		const bool bDuplicate = Set.LoadFile("A4 v2.wav", R4, 4, pError);
		Check(!bDuplicate && pError && !std::strcmp(pError, "Duplicate note"),
		      "duplicate note rejected (%s)", pError ? pError : "-");
		// nesmysl
		const std::vector<uint8_t> Junk(100, 0x55);
		CMemoryReader R5(Junk);
		pError = nullptr;
		const bool bJunk = Set.LoadFile("D4.wav", R5, 4, pError);
		Check(!bJunk && pError, "junk file rejected (%s)", pError ? pError : "-");

		Set.Finalize();
		Check(Set.GetNoteCount() == 3 && Set.GetLowestNote() == 48 && Set.GetHighestNote() == 72, "3 notes 48-72 (%u, %u-%u)",
		      Set.GetNoteCount(), Set.GetLowestNote(), Set.GetHighestNote());
		unsigned nNote = 0;
		const std::vector<int16_t>* pA = Set.GetSample(69, nNote);
		const std::vector<int16_t>* pC5 = Set.GetSample(72, nNote);
		Check(pA && std::abs(static_cast<double>(pA->size()) - 96000) < 10, "44.1 kHz resampled to 48 kHz (%zu frames)",
		      pA ? pA->size() : 0);
		int nPeakA = 0, nPeakC = 0;
		for (int16_t s : *pA)
			nPeakA = std::max(nPeakA, std::abs(static_cast<int>(s)));
		for (int16_t s : *pC5)
			nPeakC = std::max(nPeakC, std::abs(static_cast<int>(s)));
		Check(std::fabs(static_cast<double>(nPeakA) / nPeakC - 0.5) < 0.02, "key levels kept (A4/C5 peak %.3f, expected 0.5)",
		      static_cast<double>(nPeakA) / nPeakC);
		Check(std::fabs(Set.GetScale() * nPeakC - 0.89) < 0.01, "set scaled to -1 dB on loudest key (%.3f)", Set.GetScale() * nPeakC);
		Set.GetSample(57, nNote);
		Check(nNote == 48, "key 57 -> nearest sample 48 (%u)", nNote);
		Set.GetSample(60, nNote);
		Check(nNote == 69, "key 60 -> nearest sample 69 (%u)", nNote);
		Set.GetSample(61, nNote);
		Check(nNote == 69, "key 61 -> nearest sample 69 (%u)", nNote);
		Set.GetSample(127, nNote);
		Check(nNote == 72, "key 127 -> sample 72 (%u)", nNote);
		Set.GetSample(0, nNote);
		Check(nNote == 48, "key 0 -> sample 48 (%u)", nNote);
	}

	// Sada pro zvukové testy: sinus na A4 (69) a C4 (60), 9 s
	CTapeSet Set;
	Set.AddNote(69, Sine(440.0, 9.0));
	Set.AddNote(60, Sine(NoteFrequency(60), 9.0));
	Set.AddNote(84, Sine(NoteFrequency(84), 1.0)); // krátký vzorek C6
	Set.Finalize();

	printf("Tuning\n");
	{
		for (unsigned nRate : {48000u, 44100u})
		{
			CTapeCore Core(nRate);
			Core.Initialize(35);
			Core.SetTapeSet(&Set);
			CleanTape(Core);
			Core.ShortMessage(Msg(0x90, 69, 100));
			const auto S = RenderMono(Core, 1.0, nRate);
			const double f = Frequency(S, nRate / 5, nRate, nRate);
			Check(std::fabs(f - 440.0) < 0.2, "A4 at %u Hz output = %.2f Hz", nRate, f);
		}
		CTapeCore Core(Rate);
		Core.Initialize(35);
		Core.SetTapeSet(&Set);
		CleanTape(Core);
		Core.ShortMessage(Msg(0x90, 71, 100)); // bez vzorku -> 69 + 2 půltóny
		auto S = RenderMono(Core, 1.0);
		double f = Frequency(S, 9600, 48000);
		Check(std::fabs(f - NoteFrequency(71)) < 0.3, "B4 from A4 sample = %.2f Hz (%.2f)", f, NoteFrequency(71));
		Core.ShortMessage(Msg(0x80, 71));
		RenderMono(Core, 0.2);

		Core.ShortMessage(Msg(0xB0, 81, 127)); // rychlost +1 půltón (127 = +63/64)
		Core.ShortMessage(Msg(0x90, 69, 100));
		S = RenderMono(Core, 1.0);
		f = Frequency(S, 9600, 48000);
		const double nExpected = 440.0 * std::pow(2.0, 63.0 / 64.0 / 12.0);
		Check(std::fabs(f - nExpected) < 0.3, "speed 127 = %.2f Hz (%.2f)", f, nExpected);
		Core.ShortMessage(Msg(0xB0, 81, 64));
		Core.ShortMessage(Msg(0xE0, 0x7F, 0x7F)); // bend +2 (téměř)
		S = RenderMono(Core, 0.5);
		f = Frequency(S, 4800, 24000);
		Check(std::fabs(f - 440.0 * std::pow(2.0, (8191.0 / 8192.0) * 2 / 12.0)) < 0.5, "pitch bend +2 = %.2f Hz", f);
		Core.ShortMessage(Msg(0xE0, 0x00, 0x40));
		Core.ShortMessage(Msg(0x80, 69));
		RenderMono(Core, 0.2);

		// Nestejné ladění kláves: odchylka do ±25 centů, při dalším stisku stejná
		Core.ShortMessage(Msg(0xB0, 82, 127));
		double nCents[2];
		for (int k = 0; k < 2; ++k)
		{
			Core.ShortMessage(Msg(0x90, 70, 100));
			S = RenderMono(Core, 1.0);
			nCents[k] = 1200.0 * std::log2(Frequency(S, 9600, 48000) / NoteFrequency(70));
			Core.ShortMessage(Msg(0x80, 70));
			RenderMono(Core, 0.2);
		}
		Check(std::fabs(nCents[0]) > 0.5 && std::fabs(nCents[0]) <= 25.5 && std::fabs(nCents[0] - nCents[1]) < 0.2,
		      "key detune 127: key 70 %+.1f cents, again %+.1f cents", nCents[0], nCents[1]);
		double nSpread = 0;
		for (int nKey = 60; nKey < 72; ++nKey)
		{
			Core.ShortMessage(Msg(0x90, nKey, 100));
			S = RenderMono(Core, 0.6);
			const double c = 1200.0 * std::log2(Frequency(S, 4800, 28800) / NoteFrequency(nKey));
			nSpread = std::max(nSpread, std::fabs(c));
			Core.ShortMessage(Msg(0x80, nKey));
			RenderMono(Core, 0.1);
		}
		Check(nSpread > 10.0 && nSpread <= 25.5, "key detune 127: max deviation over an octave %.1f cents", nSpread);
	}

	printf("Tape length\n");
	{
		CTapeCore Core(Rate);
		Core.Initialize(35);
		Core.SetTapeSet(&Set);
		CleanTape(Core);
		Core.ShortMessage(Msg(0xB0, 18, 23)); // 1 + 11 * 23 / 127 = 2,99 s
		Core.ShortMessage(Msg(0x90, 60, 100));
		auto S = RenderMono(Core, 4.0);
		Check(Rms(S, Rate * 2.8, Rate * 2.9) > 0.05, "3 s tape: playing at 2.85 s (RMS %.3f)", Rms(S, Rate * 2.8, Rate * 2.9));
		Check(Peak(S, Rate * 3.05, Rate * 4) < 1e-6, "3 s tape: silent after the end with the key held (peak %.2g)",
		      Peak(S, Rate * 3.05, Rate * 4));
		Check(Core.GetActiveVoices() == 0, "voice freed at the end of the tape");
		Core.ShortMessage(Msg(0x80, 60));

		Core.ShortMessage(Msg(0xB0, 18, 81)); // 1 + 11 * 81 / 127 = 8,02 s
		Core.ShortMessage(Msg(0x90, 60, 100));
		S = RenderMono(Core, 8.5);
		Check(Rms(S, Rate * 7.8, Rate * 7.9) > 0.05 && Peak(S, Rate * 8.1, Rate * 8.5) < 1e-6,
		      "8 s tape (sample 9 s): plays to 7.9 s, silent from 8.1 s");
		Core.ShortMessage(Msg(0x80, 60));

		Core.ShortMessage(Msg(0x90, 84, 100)); // vzorek 1 s
		S = RenderMono(Core, 1.5);
		Check(Rms(S, Rate * 0.5, Rate * 0.9) > 0.05 && Peak(S, Rate * 1.05, Rate * 1.5) < 1e-6, "1 s sample ends before the tape");
		Core.ShortMessage(Msg(0x80, 84));
	}

	printf("Wow and flutter\n");
	{
		double nDeviation[3];
		const uint8_t Settings[3][2] = {{0, 0}, {127, 0}, {0, 127}};
		for (int k = 0; k < 3; ++k)
		{
			CTapeCore Core(Rate);
			Core.Initialize(35);
			Core.SetTapeSet(&Set);
			CleanTape(Core);
			Core.ShortMessage(Msg(0xB0, 16, Settings[k][0]));
			Core.ShortMessage(Msg(0xB0, 17, Settings[k][1]));
			Core.ShortMessage(Msg(0x90, 69, 100));
			const auto S = RenderMono(Core, 6.0);
			nDeviation[k] = FrequencyDeviationCents(S, Rate / 2, Rate * 6, 440.0);
		}
		Check(nDeviation[0] < 0.5, "no wow / flutter: deviation %.2f cents", nDeviation[0]);
		Check(nDeviation[1] > 3.0 && nDeviation[1] < 20.0, "wow 127: deviation %.2f cents", nDeviation[1]);
		Check(nDeviation[2] > 0.8 && nDeviation[2] < 8.0, "flutter 127: deviation %.2f cents", nDeviation[2]);
	}

	printf("Envelope and voices\n");
	{
		CTapeCore Core(Rate);
		Core.Initialize(35);
		Core.SetTapeSet(&Set);
		CleanTape(Core);
		Core.ShortMessage(Msg(0x90, 69, 100));
		auto S = RenderMono(Core, 0.2);
		const double nFast = Rms(S, 0, 480);
		Core.ShortMessage(Msg(0x80, 69));
		auto R = RenderMono(Core, 0.1);
		Check(Peak(R, 2400, 4800) < 1e-6, "release 10 ms: silent after 50 ms");
		Core.ShortMessage(Msg(0xB0, 73, 127)); // náběh 150 ms
		Core.ShortMessage(Msg(0x90, 69, 100));
		S = RenderMono(Core, 0.3);
		const double nSlow = Rms(S, 0, 480);
		Check(nSlow < nFast * 0.2 && Rms(S, 9600, 14400) > nFast * 0.8, "head attack 150 ms: first 10 ms %.3f vs %.3f", nSlow, nFast);
		Core.ShortMessage(Msg(0xB0, 73, 0));
		Core.ShortMessage(Msg(0xB0, 72, 127)); // uvolnění 600 ms
		Core.ShortMessage(Msg(0x80, 69));
		R = RenderMono(Core, 0.8);
		Check(Rms(R, 4800, 9600) > 0.01 && Peak(R, Rate * 0.65, Rate * 0.8) < 2e-4, "release 600 ms: audible at 0.15 s, gone at 0.65 s");
		Core.ShortMessage(Msg(0xB0, 72, 0));

		// Sustain
		Core.ShortMessage(Msg(0xB0, 64, 127));
		Core.ShortMessage(Msg(0x90, 69, 100));
		Core.ShortMessage(Msg(0x80, 69));
		S = RenderMono(Core, 0.5);
		Check(Rms(S, 12000, 24000) > 0.05, "sustain holds the tape");
		Core.ShortMessage(Msg(0xB0, 64, 0));
		S = RenderMono(Core, 0.1);
		Check(Peak(S, 2400, 4800) < 1e-6 && Core.GetActiveVoices() == 0, "sustain off releases");

		// Znovu stisknutá klávesa: starý pásek dohraje rychle, hraje jeden
		Core.ShortMessage(Msg(0x90, 69, 100));
		RenderMono(Core, 0.1);
		Core.ShortMessage(Msg(0x90, 69, 100));
		RenderMono(Core, 0.1);
		Check(Core.GetActiveVoices() == 1, "retriggered key: one tape (%u)", Core.GetActiveVoices());
		Core.ShortMessage(Msg(0xB0, 123, 0));
		RenderMono(Core, 0.1);

		// 35 hlasů, 36. krade
		for (int n = 36; n < 71; ++n)
			Core.ShortMessage(Msg(0x90, n, 100));
		RenderMono(Core, 0.05);
		Check(Core.GetActiveVoices() == 35, "35 tapes at once (%u)", Core.GetActiveVoices());
		Core.ShortMessage(Msg(0x90, 80, 100));
		S = RenderMono(Core, 0.05);
		Check(Core.GetActiveVoices() == 35, "36th key steals a voice (%u)", Core.GetActiveVoices());
		Core.ShortMessage(Msg(0xB0, 120, 0));
		S = RenderMono(Core, 0.01);
		Check(Core.GetActiveVoices() == 0 && Peak(S, 0, S.size()) < 1e-6, "CC 120 silences");

		// Velocity: jen mírně (Mellotron nemá dynamiku)
		Core.ShortMessage(Msg(0x90, 69, 127));
		S = RenderMono(Core, 0.2);
		const double nLoud = Rms(S, 4800, 9600);
		Core.ShortMessage(Msg(0xB0, 120, 0));
		Core.ShortMessage(Msg(0x90, 69, 1));
		S = RenderMono(Core, 0.2);
		const double nSoft = Rms(S, 4800, 9600);
		Core.ShortMessage(Msg(0xB0, 120, 0));
		Check(nSoft < nLoud && nSoft > nLoud * 0.7, "velocity 1 vs 127: %.3f vs %.3f", nSoft, nLoud);
	}

	printf("Noise, saturation, tone\n");
	{
		CTapeSet Silent;
		Silent.AddNote(60, std::vector<int16_t>(Rate * 9, 0));
		Silent.AddNote(61, Sine(5000.0, 9.0, 0.5));
		Silent.AddNote(62, Sine(200.0, 9.0, 0.99));
		Silent.Finalize();
		CTapeCore Core(Rate);
		Core.Initialize(35);
		Core.SetTapeSet(&Silent);
		CleanTape(Core);
		Core.ShortMessage(Msg(0x90, 60, 100));
		auto S = RenderMono(Core, 0.5);
		Check(Peak(S, 0, S.size()) < 1e-6, "noise 0: silent tape is silent");
		Core.ShortMessage(Msg(0xB0, 80, 127));
		S = RenderMono(Core, 0.5);
		const double nHiss1 = Rms(S, 4800, 24000);
		Core.ShortMessage(Msg(0x90, 64, 100)); // druhý pásek (nejbližší 62 transponovaný) -> víc šumu
		Core.ShortMessage(Msg(0xB0, 80, 127));
		Core.ShortMessage(Msg(0xB0, 120, 0));
		for (int n = 50; n < 58; ++n) // 8 tichých pásků (všechny z noty 60)
			Core.ShortMessage(Msg(0x90, n, 100));
		S = RenderMono(Core, 0.5);
		const double nHiss8 = Rms(S, 9600, 24000);
		Check(nHiss1 > 0.002 && nHiss1 < 0.05, "noise 127, 1 tape: hiss RMS %.4f", nHiss1);
		Check(nHiss8 > nHiss1 * 2.0, "8 tapes: more hiss (%.4f vs %.4f)", nHiss8, nHiss1);
		Core.ShortMessage(Msg(0xB0, 120, 0));
		Core.ShortMessage(Msg(0xB0, 80, 0));
		RenderMono(Core, 0.1);
		Check(Peak(RenderMono(Core, 0.2), 0, 9600) < 1e-6, "no tapes: no hiss");

		// Saturace: crest factor hlasitého sinu klesá
		Core.ShortMessage(Msg(0xB0, 7, 127));
		Core.ShortMessage(Msg(0x90, 62, 127));
		Core.ShortMessage(Msg(0x90, 62 - 12, 127)); // přidat další pásky (silnější součet)
		S = RenderMono(Core, 0.5);
		const double nCrest0 = Peak(S, 9600, 24000) / Rms(S, 9600, 24000);
		Core.ShortMessage(Msg(0xB0, 19, 127));
		S = RenderMono(Core, 0.5);
		const double nCrest1 = Peak(S, 9600, 24000) / Rms(S, 9600, 24000);
		Check(nCrest1 < nCrest0 * 0.97, "saturation 127 lowers the crest factor (%.3f -> %.3f)", nCrest0, nCrest1);
		Core.ShortMessage(Msg(0xB0, 19, 0));
		Core.ShortMessage(Msg(0xB0, 120, 0));

		// Tón: 5 kHz utlumen
		Core.ShortMessage(Msg(0x90, 61, 100));
		S = RenderMono(Core, 0.5);
		const double nOpen = Rms(S, 9600, 24000);
		Core.ShortMessage(Msg(0xB0, 74, 0)); // 1,2 kHz
		S = RenderMono(Core, 0.5);
		const double nDark = Rms(S, 9600, 24000);
		Check(nDark < nOpen * 0.1, "tone 0: 5 kHz attenuated %.1f dB", 20 * std::log10(nDark / nOpen));
		Core.ShortMessage(Msg(0xB0, 74, 110));
		S = RenderMono(Core, 0.5);
		const double nMid = Rms(S, 9600, 24000);
		Check(nMid > nOpen * 0.7, "tone 110: 5 kHz nearly kept (%.1f dB)", 20 * std::log10(nMid / nOpen));
	}

	printf("Presets\n");
	std::vector<float> Demo;
	{
		for (unsigned p = 0; p < CTapeCore::PresetCount; ++p)
		{
			CTapeCore Core(Rate);
			Core.Initialize(35);
			Core.SetTapeSet(&Set);
			Core.SetPreset(p);
			const uint8_t Chord[] = {48, 60, 64, 67, 72};
			for (uint8_t n : Chord)
				Core.ShortMessage(Msg(0x90, n, 100));
			std::vector<float> Out(Rate * 3 * 2);
			Core.Render(Out.data(), Rate * 2);
			for (uint8_t n : Chord)
				Core.ShortMessage(Msg(0x80, n));
			Core.Render(Out.data() + Rate * 2 * 2, Rate);
			bool bFinite = true;
			double nPeak = 0;
			for (float s : Out)
			{
				bFinite = bFinite && std::isfinite(s);
				nPeak = std::max(nPeak, static_cast<double>(std::fabs(s)));
			}
			std::vector<float> L(Out.size() / 2);
			for (size_t i = 0; i < L.size(); ++i)
				L[i] = Out[i * 2];
			const double nRms = Rms(L, Rate / 2, Rate * 2);
			const double nTail = Peak(L, Rate * 2 + Rate * 7 / 10, Rate * 3);
			Check(bFinite && nRms > 0.05 && nPeak < 1.5 && nTail < 0.003, "%-13s RMS %.3f, peak %.3f, tail %.4f",
			      CTapeCore::GetPreset(p).pName, nRms, nPeak, nTail);
			if (p < 4)
				Demo.insert(Demo.end(), Out.begin(), Out.end());
		}
	}

	printf("Load\n");
	{
		CTapeCore Core(Rate);
		Core.Initialize(35);
		Core.SetTapeSet(&Set);
		Core.SetPreset(0);
		for (int n = 36; n < 71; ++n)
			Core.ShortMessage(Msg(0x90, n, 100));
		std::vector<float> Out(Rate * 2);
		const auto Start = std::chrono::steady_clock::now();
		Core.Render(Out.data(), Rate);
		const double nMicros = std::chrono::duration<double, std::micro>(std::chrono::steady_clock::now() - Start).count();
		Check(Core.GetActiveVoices() == 35, "35 voices active");
		printf("  35 voices: %.0f us per 1 s of audio\n", nMicros);
	}

	// Sada ze souborů jako na SD kartě (výběr WAV a pořadí jako CTapeSynth::LoadSet):
	// syntetická sada -> zní, prázdná sada -> 0 not = "No tape samples" (N/A), ticho
	printf("Set from files (synthetic) and N/A\n");
	{
		const std::string Base = "/tmp/tapeset";
		const std::string Flute = Base + "/Test Flute", Empty = Base + "/Empty";
		mkdir(Base.c_str(), 0755);
		mkdir(Flute.c_str(), 0755);
		mkdir(Empty.c_str(), 0755);
		static const char* const Names[12] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
		for (int n = 48; n <= 72; n += 2)
		{
			// flétna: 3 harmonické s náběhem, 9 s, 44,1 kHz 16 bit mono
			std::vector<float> S(44100 * 9);
			const double f = NoteFrequency(n);
			for (size_t i = 0; i < S.size(); ++i)
			{
				const double t = static_cast<double>(i) / 44100;
				S[i] = static_cast<float>(std::min(1.0, t / 0.06) *
				                          (0.4 * std::sin(2 * Pi * f * t) + 0.1 * std::sin(4 * Pi * f * t) + 0.03 * std::sin(6 * Pi * f * t)));
			}
			const auto W = MakeWav(S, 1, 44100, 16);
			char Name[64];
			snprintf(Name, sizeof(Name), "%s/Flute %s%d.wav", Flute.c_str(), Names[n % 12], n / 12 - 1);
			FILE* f2 = fopen(Name, "wb");
			fwrite(W.data(), 1, W.size(), f2);
			fclose(f2);
		}
		FILE* pText = fopen((Flute + "/readme.txt").c_str(), "w"); // není WAV -> přeskočí se
		fputs("not a sample", pText);
		fclose(pText);
		pText = fopen((Empty + "/notes.txt").c_str(), "w");
		fclose(pText);

		auto LoadDirectory = [](const std::string& Directory, CTapeSet& TapeSet, unsigned& nFailed) {
			std::vector<std::string> Files;
			if (DIR* pDir = opendir(Directory.c_str()))
			{
				while (dirent* pEntry = readdir(pDir))
				{
					const std::string Name = pEntry->d_name;
					if (Name.size() > 4 && Name[0] != '.' && strcasecmp(Name.c_str() + Name.size() - 4, ".wav") == 0)
						Files.push_back(Name);
				}
				closedir(pDir);
			}
			std::sort(Files.begin(), Files.end());
			nFailed = 0;
			for (const std::string& Name : Files)
			{
				FILE* f = fopen((Directory + "/" + Name).c_str(), "rb");
				std::vector<uint8_t> Data;
				if (f)
				{
					fseek(f, 0, SEEK_END);
					Data.resize(static_cast<size_t>(ftell(f)));
					fseek(f, 0, SEEK_SET);
					Data.resize(fread(Data.data(), 1, Data.size(), f));
					fclose(f);
				}
				CMemoryReader Reader(Data);
				const char* pError = nullptr;
				if (!TapeSet.LoadFile(Name.c_str(), Reader, 4, pError))
					++nFailed;
			}
			TapeSet.Finalize();
		};

		CTapeSet FileSet;
		unsigned nFailed = 0;
		LoadDirectory(Flute, FileSet, nFailed);
		Check(FileSet.GetNoteCount() == 13 && FileSet.GetLowestNote() == 48 && FileSet.GetHighestNote() == 72 && nFailed == 0,
		      "\"Test Flute\" from files: %u notes (%u-%u), %u failed", FileSet.GetNoteCount(), FileSet.GetLowestNote(),
		      FileSet.GetHighestNote(), nFailed);

		CTapeCore Core(Rate);
		Core.Initialize(35);
		Core.SetTapeSet(&FileSet);
		Core.SetPreset(0);
		const uint8_t Chord[] = {48, 60, 64, 67};
		for (uint8_t n : Chord)
			Core.ShortMessage(Msg(0x90, n, 100));
		std::vector<float> Out(Rate * 4 * 2);
		Core.Render(Out.data(), Rate * 3);
		for (uint8_t n : Chord)
			Core.ShortMessage(Msg(0x80, n));
		Core.Render(Out.data() + Rate * 3 * 2, Rate);
		std::vector<float> L(Out.size() / 2);
		for (size_t i = 0; i < L.size(); ++i)
			L[i] = Out[i * 2];
		Check(Rms(L, Rate / 2, Rate * 3) > 0.05 && Peak(L, Rate * 3 + Rate / 2, Rate * 4) < 0.003,
		      "chord on the file set sounds (RMS %.3f) and stops after release", Rms(L, Rate / 2, Rate * 3));
		WriteWav(OutDir + "/tape_synthetic.wav", Out, Rate);

		CTapeSet EmptySet;
		LoadDirectory(Empty, EmptySet, nFailed);
		Check(EmptySet.GetNoteCount() == 0, "empty set: 0 notes -> engine N/A \"No tape samples\"");
		CTapeCore NoSet(Rate);
		NoSet.Initialize(35);
		NoSet.SetTapeSet(EmptySet.GetNoteCount() ? &EmptySet : nullptr);
		for (uint8_t n : Chord)
			NoSet.ShortMessage(Msg(0x90, n, 100));
		std::vector<float> Silent(Rate * 2);
		NoSet.Render(Silent.data(), Rate);
		Check(NoSet.GetActiveVoices() == 0 && Peak(Silent, 0, Silent.size()) == 0.0, "without a set: no voices, silence");
		WriteWav(OutDir + "/tape_na.wav", Silent, Rate);
	}

	WriteWav(OutDir + "/tape_demo.wav", Demo, Rate);
	printf("%s (%d failures)\n", nFailures ? "FAILED" : "ALL OK", nFailures);
	return nFailures ? 1 : 0;
}
