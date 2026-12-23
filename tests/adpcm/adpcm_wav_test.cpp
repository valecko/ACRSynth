//
// adpcm_wav_test.cpp
//
// ACRSynth: host test enginu ADPCM bez Circle a bez skutečných ROM her.
// Vlastní enkodéry (hladový výběr půlbajtu podle dekodéru) zakódují sinus
// a šum do formátů OKI ADPCM (MSM6295 s tabulkou frází, MSM5205, MSM6258),
// uPD7759 (hlavička, tabulka, bloky), YMZ280B, K053260 (KADPCM, PCM) a
// Sega PCM. Kontroluje se: rozpoznání čipu, počet frází, chyba dekódování
// vůči originálu (SNR), výška tónu, délka fráze, žádné NaN, presety,
// filtr a bit crush, zátěž CPU na 1 s při plné polyfonii. WAV do <out>.
//
// This file is part of ACRSynth (mt32-pi fork), GPLv3+.
//

#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#include "synth/adpcm/adpcmcore.h"

namespace
{
	constexpr unsigned OutRate = 48000;
	constexpr double Pi = 3.14159265358979;
	int g_nFailed = 0;

#define CHECK(c, ...)                         \
	do                                        \
	{                                         \
		if (c)                                \
			printf("  OK   ");                \
		else                                  \
		{                                     \
			printf("  FAIL ");                \
			++g_nFailed;                      \
		}                                     \
		printf(__VA_ARGS__);                  \
		printf("\n");                         \
	} while (0)

	// ---- signály ----
	std::vector<float> Sine(double fHz, double fRate, double fSeconds, float fAmp = 0.7f)
	{
		std::vector<float> s(static_cast<size_t>(fRate * fSeconds));
		for (size_t i = 0; i < s.size(); ++i)
			s[i] = fAmp * static_cast<float>(std::sin(2 * Pi * fHz * i / fRate));
		return s;
	}

	std::vector<float> Noise(double fRate, double fSeconds)
	{
		std::vector<float> s(static_cast<size_t>(fRate * fSeconds));
		uint32_t x = 12345;
		for (float& v : s)
		{
			x = x * 1664525u + 1013904223u;
			v = 0.5f * ((x >> 8) / 8388608.0f - 1.0f);
		}
		return s;
	}

	double Snr(const std::vector<float>& Ref, const std::vector<float>& Dec, size_t nSkip = 64)
	{
		double s = 0, e = 0;
		for (size_t i = nSkip; i < Ref.size() && i < Dec.size(); ++i)
		{
			s += Ref[i] * Ref[i];
			e += (Ref[i] - Dec[i]) * (Ref[i] - Dec[i]);
		}
		return 10 * std::log10(s / (e + 1e-20));
	}

	// ---- enkodéry ----
	// OKI ADPCM (stejná tabulka jako dekodér čipu), 12bit signál = vstup * 2048
	std::vector<uint8_t> EncodeOki(const std::vector<float>& In, bool bLowFirst = false)
	{
		COkiAdpcmState State;
		std::vector<uint8_t> Out((In.size() + 1) / 2, 0);
		for (size_t i = 0; i < In.size(); ++i)
		{
			const int nTarget = static_cast<int>(In[i] * 2047);
			int nBest = 0;
			long nBestErr = -1;
			for (int n = 0; n < 16; ++n)
			{
				COkiAdpcmState Try = State;
				const long nErr = std::labs(Try.clock(static_cast<uint8_t>(n)) - nTarget);
				if (nBestErr < 0 || nErr < nBestErr)
				{
					nBestErr = nErr;
					nBest = n;
				}
			}
			State.clock(static_cast<uint8_t>(nBest));
			const bool bHigh = ((i & 1) == 0) != bLowFirst;
			Out[i / 2] |= static_cast<uint8_t>(bHigh ? nBest << 4 : nBest);
		}
		return Out;
	}

	// uPD7759 (tabulka z MAME upd7759.cpp)
	const int UpdStep[16][16] = {
		{0, 0, 1, 2, 3, 5, 7, 10, 0, 0, -1, -2, -3, -5, -7, -10},
		{0, 1, 2, 3, 4, 6, 8, 13, 0, -1, -2, -3, -4, -6, -8, -13},
		{0, 1, 2, 4, 5, 7, 10, 15, 0, -1, -2, -4, -5, -7, -10, -15},
		{0, 1, 3, 4, 6, 9, 13, 19, 0, -1, -3, -4, -6, -9, -13, -19},
		{0, 2, 3, 5, 8, 11, 15, 23, 0, -2, -3, -5, -8, -11, -15, -23},
		{0, 2, 4, 7, 10, 14, 19, 29, 0, -2, -4, -7, -10, -14, -19, -29},
		{0, 3, 5, 8, 12, 16, 22, 33, 0, -3, -5, -8, -12, -16, -22, -33},
		{1, 4, 7, 10, 15, 20, 29, 43, -1, -4, -7, -10, -15, -20, -29, -43},
		{1, 4, 8, 13, 18, 25, 35, 53, -1, -4, -8, -13, -18, -25, -35, -53},
		{1, 6, 10, 16, 22, 31, 43, 64, -1, -6, -10, -16, -22, -31, -43, -64},
		{2, 7, 12, 19, 27, 37, 51, 76, -2, -7, -12, -19, -27, -37, -51, -76},
		{2, 9, 16, 24, 34, 46, 64, 96, -2, -9, -16, -24, -34, -46, -64, -96},
		{3, 11, 19, 29, 41, 57, 79, 117, -3, -11, -19, -29, -41, -57, -79, -117},
		{4, 13, 24, 36, 50, 69, 96, 143, -4, -13, -24, -36, -50, -69, -96, -143},
		{4, 16, 29, 44, 62, 85, 118, 175, -4, -16, -29, -44, -62, -85, -118, -175},
		{6, 20, 36, 54, 76, 104, 144, 214, -6, -20, -36, -54, -76, -104, -144, -214},
	};
	const int UpdState[16] = {-1, -1, 0, 0, 1, 2, 2, 3, -1, -1, 0, 0, 1, 2, 2, 3};

	std::vector<uint8_t> EncodeUpdNibbles(const std::vector<float>& In)
	{
		int nSample = 0, nState = 0;
		std::vector<uint8_t> Nib;
		for (float f : In)
		{
			const int nTarget = static_cast<int>(f * 255);
			int nBest = 0, nBestErr = 1 << 30;
			for (int n = 0; n < 16; ++n)
			{
				const int nErr = std::abs(nSample + UpdStep[nState][n] - nTarget);
				if (nErr < nBestErr)
				{
					nBestErr = nErr;
					nBest = n;
				}
			}
			nSample += UpdStep[nState][nBest];
			nState += UpdState[nBest];
			nState = nState < 0 ? 0 : nState > 15 ? 15 : nState;
			Nib.push_back(static_cast<uint8_t>(nBest));
		}
		return Nib;
	}

	// ROM uPD7759: hlavička, tabulka offsetů (/2), vzorky z bloků 0x40 (256 půlbajtů)
	// a 0x80 (n půlbajtů), konec 0x00. nDivider = (ffffff + 1): 640 kHz / 4 / nDivider.
	std::vector<uint8_t> BuildUpdRom(const std::vector<std::vector<float>>& Samples, int nDivider)
	{
		std::vector<uint8_t> Rom = {static_cast<uint8_t>(Samples.size() - 1), 0x5a, 0xa5, 0x69, 0x55};
		Rom.resize(5 + 2 * Samples.size(), 0);
		for (size_t s = 0; s < Samples.size(); ++s)
		{
			if (Rom.size() & 1)
				Rom.push_back(0);
			const size_t nOffset = Rom.size();
			Rom[5 + 2 * s] = static_cast<uint8_t>((nOffset / 2) >> 8);
			Rom[6 + 2 * s] = static_cast<uint8_t>(nOffset / 2);
			Rom.push_back(0); // přeskočený bajt (STATE_DUMMY2 dělá m_offset++)
			std::vector<uint8_t> Nib = EncodeUpdNibbles(Samples[s]);
			if (Nib.size() & 1)
				Nib.push_back(0);
			size_t i = 0;
			while (i < Nib.size())
			{
				const size_t nCount = Nib.size() - i >= 256 ? 256 : Nib.size() - i;
				if (nCount == 256)
					Rom.push_back(static_cast<uint8_t>(0x40 | (nDivider - 1)));
				else
				{
					Rom.push_back(static_cast<uint8_t>(0x80 | (nDivider - 1)));
					Rom.push_back(static_cast<uint8_t>(nCount - 1));
				}
				for (size_t k = 0; k < nCount; k += 2)
					Rom.push_back(static_cast<uint8_t>(Nib[i + k] << 4 | Nib[i + k + 1]));
				i += nCount;
			}
			Rom.push_back(0x00);
		}
		return Rom;
	}

	// YMZ280B (tabulky z MAME ymz280b.cpp), vysoký půlbajt první
	std::vector<uint8_t> EncodeYmz(const std::vector<float>& In)
	{
		static const int Scale[8] = {0x0e6, 0x0e6, 0x0e6, 0x0e6, 0x133, 0x199, 0x200, 0x266};
		int nSignal = 0, nStep = 0x7f;
		std::vector<uint8_t> Out((In.size() + 1) / 2, 0);
		for (size_t i = 0; i < In.size(); ++i)
		{
			const int nTarget = static_cast<int>(In[i] * 32767);
			int nBest = 0;
			long nBestErr = -1;
			for (int n = 0; n < 16; ++n)
			{
				const int nDiff = ((n & 7) * 2 + 1) * ((n & 8) ? -1 : 1);
				int s = nSignal + nStep * nDiff / 8;
				s = s > 32767 ? 32767 : s < -32768 ? -32768 : s;
				if (nBestErr < 0 || std::labs(s - nTarget) < nBestErr)
				{
					nBestErr = std::labs(s - nTarget);
					nBest = n;
				}
			}
			const int nDiff = ((nBest & 7) * 2 + 1) * ((nBest & 8) ? -1 : 1);
			nSignal += nStep * nDiff / 8;
			nSignal = nSignal > 32767 ? 32767 : nSignal < -32768 ? -32768 : nSignal;
			nStep = (nStep * Scale[nBest & 7]) >> 8;
			nStep = nStep > 0x6000 ? 0x6000 : nStep < 0x7f ? 0x7f : nStep;
			Out[i / 2] |= static_cast<uint8_t>((i & 1) ? nBest : nBest << 4);
		}
		return Out;
	}

	// K053260 KADPCM: s8 akumulátor, nízký půlbajt první, data od bajtu start+1
	std::vector<uint8_t> EncodeKadpcm(const std::vector<float>& In)
	{
		static const int8_t Table[] = {0, 1, 2, 4, 8, 16, 32, 64, -128, -64, -32, -16, -8, -4, -2, -1};
		int8_t nOut = 0;
		std::vector<uint8_t> Out((In.size() + 1) / 2 + 1, 0);
		for (size_t i = 0; i < In.size(); ++i)
		{
			const int nTarget = static_cast<int>(In[i] * 127);
			int nBest = 0, nBestErr = 1 << 30;
			for (int n = 0; n < 16; ++n)
			{
				const int8_t v = static_cast<int8_t>(nOut + Table[n]);
				if (std::abs(v - nTarget) < nBestErr)
				{
					nBestErr = std::abs(v - nTarget);
					nBest = n;
				}
			}
			nOut = static_cast<int8_t>(nOut + Table[nBest]);
			Out[1 + i / 2] |= static_cast<uint8_t>((i & 1) ? nBest << 4 : nBest);
		}
		return Out;
	}

	// ---- WAV ----
	void WriteWav(const std::string& Path, const std::vector<float>& Stereo)
	{
		FILE* f = fopen(Path.c_str(), "wb");
		if (!f)
			return;
		const uint32_t nData = static_cast<uint32_t>(Stereo.size() * 2);
		auto W32 = [f](uint32_t v) { fwrite(&v, 4, 1, f); };
		auto W16 = [f](uint16_t v) { fwrite(&v, 2, 1, f); };
		fwrite("RIFF", 1, 4, f);
		W32(36 + nData);
		fwrite("WAVEfmt ", 1, 8, f);
		W32(16);
		W16(1);
		W16(2);
		W32(OutRate);
		W32(OutRate * 4);
		W16(4);
		W16(16);
		fwrite("data", 1, 4, f);
		W32(nData);
		for (float v : Stereo)
		{
			const float c = v > 1.0f ? 1.0f : v < -1.0f ? -1.0f : v;
			W16(static_cast<uint16_t>(static_cast<int16_t>(c * 32767)));
		}
		fclose(f);
	}

	// ---- pomocné měření ----
	struct TStats
	{
		bool bNaN = false;
		float fPeak = 0.0f;
		double fLength = 0.0;  // s, poslední vzorek nad prahem
		double fFreq = 0.0;    // Hz z průchodů nulou v ustálené části
	};

	TStats Measure(const std::vector<float>& Stereo, double fFrom = 0.05, double fTo = 0.3)
	{
		TStats S;
		const size_t n = Stereo.size() / 2;
		size_t nLast = 0;
		for (size_t i = 0; i < n; ++i)
		{
			const float v = Stereo[2 * i];
			if (std::isnan(v) || std::isinf(v))
				S.bNaN = true;
			if (std::fabs(v) > S.fPeak)
				S.fPeak = std::fabs(v);
			if (std::fabs(v) > 0.003f)
				nLast = i;
		}
		S.fLength = static_cast<double>(nLast) / OutRate;
		// průchody nulou nahoru s hysterezí
		const size_t a = static_cast<size_t>(fFrom * OutRate), b = static_cast<size_t>(fTo * OutRate);
		size_t nFirst = 0, nLastCross = 0;
		unsigned nCross = 0;
		bool bLow = true;
		for (size_t i = a; i < b && i < n; ++i)
		{
			const float v = Stereo[2 * i];
			if (bLow && v > 0.02f)
			{
				if (nCross == 0)
					nFirst = i;
				nLastCross = i;
				++nCross;
				bLow = false;
			}
			else if (!bLow && v < -0.02f)
				bLow = true;
		}
		if (nCross > 2)
			S.fFreq = (nCross - 1) * static_cast<double>(OutRate) / (nLastCross - nFirst);
		return S;
	}

	std::vector<float> Play(CAdpcmCore& Core, uint8_t nNote, double fSeconds, uint8_t nVelocity = 127, double fHold = -1)
	{
		std::vector<float> Out(static_cast<size_t>(fSeconds * OutRate) * 2);
		Core.ShortMessage(0x90 | nNote << 8 | nVelocity << 16);
		const size_t nHold = fHold < 0 ? ~size_t(0) : static_cast<size_t>(fHold * OutRate);
		for (size_t n = 0; n < Out.size() / 2; n += 256)
		{
			if (n <= nHold && n + 256 > nHold)
				Core.ShortMessage(0x80 | nNote << 8);
			const size_t c = Out.size() / 2 - n < 256 ? Out.size() / 2 - n : 256;
			Core.Render(&Out[2 * n], c);
		}
		return Out;
	}

	bool MakeSet(CAdpcmRomSet& Set, const char* pSetText, std::vector<uint8_t> Rom, const char* pSamples)
	{
		std::string Error;
		if (!Set.ParseSetText(pSetText, Error))
		{
			printf("  set.txt: %s\n", Error.c_str());
			return false;
		}
		Set.SetRom(std::move(Rom));
		if (!Set.Finalize(pSamples, Error))
		{
			printf("  finalize: %s\n", Error.c_str());
			return false;
		}
		return true;
	}

	void Append(std::vector<float>& All, const std::vector<float>& Part, double fGap = 0.1)
	{
		All.insert(All.end(), Part.begin(), Part.end());
		All.resize(All.size() + static_cast<size_t>(fGap * OutRate) * 2, 0.0f);
	}
}

int main(int argc, char** argv)
{
	const std::string OutDir = argc > 1 ? argv[1] : ".";
	std::vector<float> All;

	// ------------------------------------------------------------------
	printf("1. OKIM6295: tabulka frazi, autodetekce, dekodovani\n");
	const double fOkiRate = 1000000.0 / 132;
	const std::vector<float> OkiSine = Sine(440, fOkiRate, 0.5);
	const std::vector<float> OkiNoise = Noise(fOkiRate, 0.2);
	const std::vector<float> OkiLong = Sine(1000, fOkiRate, 2.0, 0.5f);
	std::vector<uint8_t> OkiRom(0x400, 0);
	auto AddPhrase = [&OkiRom](int nPhrase, const std::vector<uint8_t>& Data) {
		const uint32_t nStart = static_cast<uint32_t>(OkiRom.size());
		const uint32_t nStop = nStart + static_cast<uint32_t>(Data.size()) - 1;
		OkiRom.insert(OkiRom.end(), Data.begin(), Data.end());
		uint8_t* p = &OkiRom[8 * nPhrase];
		p[0] = nStart >> 16; p[1] = nStart >> 8; p[2] = nStart;
		p[3] = nStop >> 16; p[4] = nStop >> 8; p[5] = nStop;
	};
	AddPhrase(1, EncodeOki(OkiSine));
	AddPhrase(2, EncodeOki(OkiNoise));
	AddPhrase(3, EncodeOki(OkiLong));

	{
		// Přímé dekódování čipem (bez převzorkování) proti originálu
		COkim6295 Chip;
		Chip.set_rom(OkiRom.data(), OkiRom.size(), 0);
		Chip.write(0x81);
		Chip.write(0x10);
		std::vector<float> Dec;
		while (Chip.playing(0))
			Dec.push_back(Chip.clock_voice(0));
		const double fSnr = Snr(OkiSine, Dec);
		// konec fráze je včetně bajtu stop: lichá délka dostane jeden půlbajt navíc
		CHECK(Dec.size() == (OkiSine.size() + 1) / 2 * 2, "OKI phrase 1 length %zu nibbles (source %zu samples)", Dec.size(), OkiSine.size());
		CHECK(fSnr > 15.0, "OKI ADPCM SNR %.1f dB (> 15)", fSnr);
		CHECK((Chip.read() & 0x0f) == 0, "OKI status idle after phrase");
		// útlum: hlasitost 2 = -6 dB
		Chip.write(0x81);
		Chip.write(0x12);
		float fPeak = 0.0f;
		while (Chip.playing(0))
			fPeak = std::fmax(fPeak, std::fabs(Chip.clock_voice(0)));
		CHECK(std::fabs(fPeak - 0.7f * 0.5f) < 0.05f, "OKI attenuation -6 dB peak %.3f (expected 0.35)", fPeak);
	}

	CAdpcmRomSet OkiSet;
	CHECK(MakeSet(OkiSet, "", OkiRom, nullptr) && OkiSet.GetChip() == TAdpcmChip::OKIM6295, "autodetect OKIM6295 (got %s)",
	      CAdpcmRomSet::GetChipName(OkiSet.GetChip()));
	CHECK(OkiSet.GetPhraseCount() == 3, "OKI phrases %u (3)", OkiSet.GetPhraseCount());

	CAdpcmCore Core(OutRate);
	Core.Initialize(8);
	Core.SetRomSet(&OkiSet);
	{
		std::vector<float> Out = Play(Core, 24, 0.8);
		const TStats S = Measure(Out);
		CHECK(!S.bNaN, "OKI C1: no NaN");
		CHECK(std::fabs(S.fFreq - 440) < 4.4, "OKI C1 -> phrase 1: %.1f Hz (440)", S.fFreq);
		CHECK(std::fabs(S.fLength - 0.5) < 0.02, "OKI C1 phrase length %.3f s (0.5)", S.fLength);
		CHECK(Core.GetLastPhrase() == 1 && Core.GetActiveVoices() == 0, "OKI last phrase %d, voices %u after end", Core.GetLastPhrase(), Core.GetActiveVoices());
		Append(All, Out);
		WriteWav(OutDir + "/oki_c1_sine440.wav", Out);

		Out = Play(Core, 25, 0.4);
		const TStats N = Measure(Out);
		CHECK(!N.bNaN && N.fPeak > 0.1f && std::fabs(N.fLength - 0.2) < 0.02, "OKI C#1 -> noise phrase: peak %.2f, length %.3f s", N.fPeak, N.fLength);
		Append(All, Out);

		Out = Play(Core, 27, 0.3);
		CHECK(Measure(Out).fPeak == 0.0f, "OKI D#1 (no phrase 4) is silent");

		// velocity 64: 40 log10(64/127) = -11,9 dB -> útlum čipu 4 (-12 dB)
		Out = Play(Core, 24, 0.6, 64);
		const TStats V = Measure(Out);
		CHECK(std::fabs(V.fPeak / S.fPeak - 0.25f) < 0.04f, "OKI velocity 64 -> %.3f of full (0.25 = -12 dB)", V.fPeak / S.fPeak);

		// Pitched: fráze 1 (CC 104 = 0 → první platná) o oktávu výš
		Core.SetPreset(CAdpcmCore::PresetPitched);
		Out = Play(Core, 72, 0.5, 127, 0.2);
		const TStats P = Measure(Out);
		CHECK(std::fabs(P.fFreq - 880) < 9, "OKI pitched C5: %.1f Hz (880)", P.fFreq);
		CHECK(P.fLength < 0.23, "OKI pitched note off at 0.2 s: sound ends %.3f s", P.fLength);
		Append(All, Out);

		// Preset Phrase = note: nota 2 = fráze 2
		Core.SetPreset(CAdpcmCore::PresetNoteNumber);
		Out = Play(Core, 2, 0.3);
		CHECK(Core.GetLastPhrase() == 2 && Measure(Out).fPeak > 0.1f, "OKI preset 'Phrase = note': note 2 -> phrase %d", Core.GetLastPhrase());
		Core.SetPreset(CAdpcmCore::PresetFromC1);
		CHECK(Core.GetPresetCount() == 3, "OKI set has 3 presets (no sample map)");

		// takt čipu CC 76 = 127 (+1 oktáva bez 1/64) a release
		Core.ShortMessage(0xB0 | 76 << 8 | 127 << 16);
		Out = Play(Core, 24, 0.5);
		const TStats R = Measure(Out);
		CHECK(std::fabs(R.fFreq - 440 * std::exp2(63.0 / 64)) < 10, "OKI CC 76 = 127: %.1f Hz (%.1f)", R.fFreq, 440 * std::exp2(63.0 / 64));
		Core.ShortMessage(0xB0 | 121 << 8);

		// filtr 300 Hz utlumí 1 kHz, bit crush 4 bity
		Core.ShortMessage(0xB0 | 74 << 8 | 20 << 16);
		Out = Play(Core, 26, 0.3, 127, 0.25);
		const float fFiltered = Measure(Out, 0.1, 0.2).fPeak;
		Core.ShortMessage(0xB0 | 121 << 8);
		Out = Play(Core, 26, 0.3, 127, 0.25);
		Core.AllSoundOff();
		const float fOpen = Measure(Out, 0.1, 0.2).fPeak;
		CHECK(fFiltered < 0.5f * fOpen, "OKI filter CC 74 = 20 (~%.0f Hz): 1 kHz peak %.3f vs open %.3f", 100 * std::exp2(20 / 126.0 * 7.5), fFiltered, fOpen);
		Core.ShortMessage(0xB0 | 77 << 8 | 127 << 16);
		Out = Play(Core, 24, 0.3);
		Core.AllSoundOff();
		const TStats C = Measure(Out);
		unsigned nLevels = 0;
		std::vector<float> Seen;
		for (size_t i = 0; i < Out.size(); i += 2)
		{
			bool bNew = true;
			for (float s : Seen)
				bNew = bNew && s != Out[i];
			if (bNew)
				Seen.push_back(Out[i]), ++nLevels;
		}
		CHECK(!C.bNaN && nLevels <= 17, "OKI bit crush CC 77 = 127: %u distinct levels (<= 17)", nLevels);
		Append(All, Out);
		Core.ShortMessage(0xB0 | 121 << 8);
	}

	// ------------------------------------------------------------------
	printf("2. uPD7759: hlavicka, tabulka, bloky\n");
	const std::vector<float> UpdSine = Sine(440, 8000, 0.5, 0.8f);
	const std::vector<float> UpdNoise = Noise(8000, 0.25);
	std::vector<uint8_t> UpdRom = BuildUpdRom({UpdSine, UpdNoise}, 20); // 640 kHz / 4 / 20 = 8 kHz
	{
		CUpd7759 Chip;
		Chip.set_rom(UpdRom.data(), UpdRom.size(), 0);
		Chip.reset_w(0);
		Chip.reset_w(1);
		Chip.port_w(0);
		Chip.start_w(0);
		Chip.start_w(1);
		// 640 kHz / 8 kHz = 80 taktů na výstupní vzorek
		std::vector<float> Dec;
		unsigned nGuard = 0;
		while (!Chip.busy_r() && ++nGuard < 100000)
			Dec.push_back(Chip.render(80 << CUpd7759::FRAC_BITS));
		// začátek: zpoždění stavového automatu (asi 300 taktů = 4 vzorky)
		size_t nLead = 0;
		while (nLead < Dec.size() && Dec[nLead] == 0.0f)
			++nLead;
		std::vector<float> Aligned(Dec.begin() + static_cast<long>(nLead > 0 ? nLead - 1 : 0), Dec.end());
		std::vector<float> Ref(UpdSine.size());
		for (size_t i = 0; i < Ref.size(); ++i)
			Ref[i] = UpdSine[i] * 255.0f / 256.0f;
		// SNR jen přes první blok (256 půlbajtů): hlavička každého bloku trvá
		// 36 taktů navíc ("just a guess" v MAME), takže se fáze vůči originálu
		// posouvá o necelý půl vzorku na blok
		Ref.resize(250);
		double fBest = -100;
		for (int d = 0; d < 8; ++d)
		{
			std::vector<float> Shift(Aligned.begin() + d, Aligned.end());
			fBest = std::fmax(fBest, Snr(Ref, Shift, 8));
		}
		CHECK(Chip.last_sample() == 1, "uPD7759 header: last sample %d (1)", Chip.last_sample());
		CHECK(std::fabs(static_cast<double>(Dec.size()) - UpdSine.size()) < 20, "uPD7759 sample 0: %zu samples (%zu)", Dec.size(), UpdSine.size());
		CHECK(fBest > 15.0, "uPD7759 ADPCM SNR %.1f dB (> 15)", fBest);
	}

	CAdpcmRomSet UpdSet;
	CHECK(MakeSet(UpdSet, "", UpdRom, nullptr) && UpdSet.GetChip() == TAdpcmChip::UPD7759, "autodetect uPD7759 (got %s)",
	      CAdpcmRomSet::GetChipName(UpdSet.GetChip()));
	CHECK(UpdSet.GetPhraseCount() == 2, "uPD7759 samples %u (2)", UpdSet.GetPhraseCount());
	Core.SetRomSet(&UpdSet);
	{
		std::vector<float> Out = Play(Core, 24, 0.8);
		const TStats S = Measure(Out);
		CHECK(!S.bNaN && std::fabs(S.fFreq - 440) < 4.4, "uPD7759 C1 -> sample 0: %.1f Hz (440)", S.fFreq);
		CHECK(std::fabs(S.fLength - 0.5) < 0.02, "uPD7759 length %.3f s (0.5)", S.fLength);
		Append(All, Out);
		Out = Play(Core, 25, 0.4);
		const TStats N = Measure(Out);
		CHECK(!N.bNaN && std::fabs(N.fLength - 0.25) < 0.02, "uPD7759 C#1 -> noise: length %.3f s (0.25)", N.fLength);
		Append(All, Out);
		Core.SetPreset(CAdpcmCore::PresetPitched);
		Out = Play(Core, 48, 0.6, 127, 0.55);
		const TStats P = Measure(Out);
		CHECK(std::fabs(P.fFreq - 220) < 3, "uPD7759 pitched C3: %.1f Hz (220)", P.fFreq);
		Core.SetPreset(CAdpcmCore::PresetFromC1);
		Append(All, Out);
	}

	// ------------------------------------------------------------------
	printf("3. Cipy bez tabulky: samples.txt a deleni podle vyplne\n");
	struct TStreamCase
	{
		const char* pName;
		const char* pSetText;
		double fRate;
		double fMinSnr;
	};
	const TStreamCase Cases[] = {
		{"MSM5205", "chip=msm5205\nrate=8000\n", 8000, 15.0},
		{"MSM6258", "chip=msm6258\nrate=15625\n", 15625, 15.0},
		{"YMZ280B", "chip=ymz280b\nrate=16000\n", 16000, 15.0},
		{"K053260", "chip=k053260\nrate=16000\n", 16000, 10.0},
		{"K053260 PCM", "chip=k053260pcm\nrate=16000\n", 16000, 30.0},
		{"SegaPCM", "chip=segapcm\nrate=15625\n", 15625, 30.0},
	};
	for (const TStreamCase& Case : Cases)
	{
		const std::vector<float> Src = Sine(440, Case.fRate, 0.5, 0.7f);
		std::vector<uint8_t> Data;
		const std::string Name = Case.pName;
		if (Name == "MSM5205")
			Data = EncodeOki(Src);
		else if (Name == "MSM6258")
			Data = EncodeOki(Src, true);
		else if (Name == "YMZ280B")
			Data = EncodeYmz(Src);
		else if (Name == "K053260")
			Data = EncodeKadpcm(Src);
		else if (Name == "K053260 PCM")
		{
			// s8, první bajt (start) se přeskočí
			Data.push_back(0);
			for (float v : Src)
				Data.push_back(static_cast<uint8_t>(static_cast<int8_t>(v * 127)));
		}
		else
			for (float v : Src)
				Data.push_back(static_cast<uint8_t>(static_cast<int>(v * 127) + 0x80));

		// Přímé dekódování
		CAdpcmStream Stream;
		const CAdpcmStream::TFormat Format = Name == "MSM5205" ? CAdpcmStream::MSM5205 : Name == "MSM6258" ? CAdpcmStream::MSM6258
		                                     : Name == "YMZ280B" ? CAdpcmStream::YMZ280B : Name == "K053260" ? CAdpcmStream::K053260
		                                     : Name == "K053260 PCM" ? CAdpcmStream::K053260_PCM : CAdpcmStream::SEGAPCM;
		Stream.start(Data.data(), Data.size(), 0, static_cast<uint32_t>(Data.size()), Format, Name == "MSM5205" ? 12 : 12, Name == "MSM6258" || Name == "K053260");
		std::vector<float> Dec;
		while (Stream.playing())
			Dec.push_back(Stream.clock());
		const double fSnr = Snr(Src, Dec);
		CHECK(fSnr > Case.fMinSnr, "%s decode SNR %.1f dB (> %.0f), %zu samples", Case.pName, fSnr, Case.fMinSnr, Dec.size());

		// Sada: dva vzorky oddělené výplní (bez samples.txt) a se samples.txt
		std::vector<uint8_t> Rom = Data;
		Rom.resize(Rom.size() + 1024, Name == "SegaPCM" ? 0x80 : 0x00);
		const uint32_t nSecond = static_cast<uint32_t>(Rom.size());
		Rom.insert(Rom.end(), Data.begin(), Data.begin() + static_cast<long>(Data.size() / 2));
		Rom.resize(Rom.size() + 512, 0x00);

		CAdpcmRomSet Auto;
		CHECK(MakeSet(Auto, Case.pSetText, Rom, nullptr) && Auto.GetSamples().size() == 2, "%s auto split: %zu samples (2)", Case.pName,
		      Auto.GetSamples().size());

		char Samples[160];
		snprintf(Samples, sizeof(Samples), "# offset length note rate name\n0 %zu 36 - sine A\n0x%X %zu 38 %u half rate\n", Data.size(), nSecond,
		         Data.size() / 2, static_cast<unsigned>(Case.fRate / 2));
		CAdpcmRomSet Set;
		CHECK(MakeSet(Set, Case.pSetText, Rom, Samples) && Set.GetSamples().size() == 2 && Set.HasNoteMap(), "%s samples.txt: %zu samples, note map",
		      Case.pName, Set.GetSamples().size());
		Core.SetRomSet(&Set);
		CHECK(Core.GetPresetCount() == 4 && Core.SetPreset(CAdpcmCore::PresetSampleMap), "%s preset 'Sample map'", Case.pName);
		std::vector<float> Out = Play(Core, 36, 0.7);
		const TStats S = Measure(Out);
		CHECK(!S.bNaN && std::fabs(S.fFreq - 440) < 5 && std::fabs(S.fLength - 0.5) < 0.02, "%s note 36: %.1f Hz, %.3f s", Case.pName, S.fFreq,
		      S.fLength);
		Append(All, Out, 0.05);
		Out = Play(Core, 38, 0.7);
		const TStats H = Measure(Out);
		CHECK(!H.bNaN && std::fabs(H.fFreq - 220) < 3 && std::fabs(H.fLength - 0.5) < 0.02, "%s note 38 (rate/2): %.1f Hz, %.3f s", Case.pName,
		      H.fFreq, H.fLength);
		Append(All, Out, 0.05);
		Core.SetPreset(CAdpcmCore::PresetFromC1);
	}

	// ------------------------------------------------------------------
	printf("4. Chyby sad\n");
	{
		CAdpcmRomSet Bad;
		std::string Error;
		CHECK(!Bad.ParseSetText("chip=foo\n", Error), "unknown chip rejected (%s)", Error.c_str());
		CAdpcmRomSet Empty;
		CHECK(!MakeSet(Empty, "chip=okim6295\n", std::vector<uint8_t>(4096, 0), nullptr), "OKIM6295 without phrases rejected");
		CAdpcmRomSet Banks;
		std::vector<uint8_t> Big = OkiRom;
		Big.resize(0x40000, 0);
		Big.insert(Big.end(), OkiRom.begin(), OkiRom.end());
		CHECK(MakeSet(Banks, "chip=okim6295\n", Big, nullptr) && Banks.GetBankCount() == 2 && Banks.GetPhraseCount() == 6, "OKI 2 banks: %u banks, %u phrases",
		      Banks.GetBankCount(), Banks.GetPhraseCount());
		Core.SetRomSet(&Banks);
		Core.ShortMessage(0xB0 | 103 << 8 | 1 << 16);
		std::vector<float> Out = Play(Core, 24, 0.6);
		CHECK(Core.GetBank() == 1 && std::fabs(Measure(Out).fFreq - 440) < 5, "OKI bank 1 (CC 103) plays phrase 1");
	}

	// ------------------------------------------------------------------
	printf("5. Zatez: 1 s pri plne polyfonii (%u hlasu)\n", CAdpcmCore::MaxVoices);
	{
		struct TLoadCase
		{
			const char* pName;
			const CAdpcmRomSet* pSet;
			uint8_t nNote;
		};
		CAdpcmRomSet YmzSet;
		{
			const std::vector<float> Src = Sine(440, 16000, 2.0, 0.7f);
			char Samples[64];
			std::vector<uint8_t> Data = EncodeYmz(Src);
			snprintf(Samples, sizeof(Samples), "0 %zu 36\n", Data.size());
			MakeSet(YmzSet, "chip=ymz280b\nrate=16000\n", Data, Samples);
		}
		const TLoadCase Loads[] = {{"OKIM6295", &OkiSet, 26}, {"uPD7759", &UpdSet, 24}, {"YMZ280B", &YmzSet, 36}};
		for (const TLoadCase& L : Loads)
		{
			for (int nLinear = 0; nLinear < 2; ++nLinear)
			{
				CAdpcmCore Load(OutRate);
				Load.Initialize(CAdpcmCore::MaxVoices);
				Load.SetRomSet(L.pSet);
				Load.SetInterpolation(nLinear != 0);
				Load.SetPreset(CAdpcmCore::PresetPitched);
				if (L.pSet == &YmzSet)
					Load.SetPreset(CAdpcmCore::PresetPitched);
				Load.ShortMessage(0xB0 | 74 << 8 | 100 << 16); // filtr zapnutý
				Load.ShortMessage(0xB0 | 104 << 8 | (L.pSet == &OkiSet ? 2 : 0) << 16);
				for (unsigned v = 0; v < CAdpcmCore::MaxVoices; ++v)
					Load.ShortMessage(0x90 | (48 + v) << 8 | 100 << 16);
				const unsigned nActive = Load.GetActiveVoices();
				std::vector<float> Buf(256 * 2);
				bool bNaN = false;
				const auto t0 = std::chrono::steady_clock::now();
				for (unsigned n = 0; n < OutRate; n += 256)
				{
					Load.Render(Buf.data(), 256);
					for (float f : Buf)
						bNaN = bNaN || std::isnan(f);
				}
				const double fMs = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
				CHECK(nActive == CAdpcmCore::MaxVoices && !bNaN, "%s %s: %u voices, 1 s rendered in %.2f ms (%.2f %% of real time on PC)", L.pName,
				      nLinear ? "linear" : "hold", nActive, fMs, fMs / 10.0);
			}
		}
	}

	WriteWav(OutDir + "/adpcm_all.wav", All);
	printf("\n%s: %d failed\n", g_nFailed ? "FAILED" : "PASSED", g_nFailed);
	return g_nFailed ? 1 : 0;
}
