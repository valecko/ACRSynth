//
// fmchips_wav_test.cpp
//
// ACRSynth: host test jádra enginu FM Chips (CFMChipsCore + ymfm) – bez Circle,
// v kontejneru mt32pi-build (tests/fmchips/build_fmchips_test.sh).
//
//   fmchips_wav_test <out dir> [ym2608_adpcm_rom.bin [ym2610_adpcma.bin]]
//
// Pro každý čip (variantu):
// - ticho na začátku, každý preset zní (A4 a akord), ladění A4 (autokorelace,
//   ±2 %, oktáva nerozhoduje – basy a zvony jsou transponované), uvolnění do ticha
// - bicí na kanálu 10 (kopák, snare, hi-hat, open hat, činel, tom) zní
// - pitch bend +2 půltóny (poměr kmitočtů), velocity 40 tišší než 120
// - knob CC 74 (modulační index) mění barvu (počet průchodů nulou)
// - polyfonie: akord 6 not velocity 127 + snare: špička < 1 (před limiterem)
// - AllSoundOff -> ticho
// - zátěž: CPU na 1 s výstupu 48 kHz (akord + bicí); na konci benchmark všech
//   čipů (všechny kanály, nejlepší ze 3 běhů)
// - RMS akordu C dur (porovnání hlasitosti čipů, Chips[].nGain ve fmchipscore.cpp)
// - demo WAV <out dir>/fmchips_<čip>.wav (melodie přes presety, bicí)
//
// Rytmus YM2608 (ROM ADPCM-A):
// - bez ROM: bicí hrají FM + SSG (obsadí kanál), špatná velikost ROM se odmítne
// - syntetická ROM (6 oblastí se sinusem o periodě 96/n vzorku, kodér ADPCM-A
//   zde v testu): každá GM nota zazní z ADPCM-A (žádný FM/SSG kanál), poměr
//   kmitočtů ukáže, který z 6 nástrojů hraje (mapování GM -> BD/SD/TOP/HH/TOM/RIM),
//   velocity tišší, žádné NaN, špička < 1
// - skutečná ROM (2. argument, výchozí /src/archive/roms/fmchips/ym2608_adpcm_rom.bin;
//   když chybí, SKIP): velikost, CRC32, 6 nástrojů zní, celý test čipu znovu,
//   WAV <out dir>/fmchips_YM2608_rhythm.wav a fmchips_YM2608_rom.wav; syntetická ROM se
//   uloží do <out dir>/fmchips_synthetic_rhythm_rom.bin (podaná jako 2. argument ověří
//   tuto větev i bez skutečné ROM)
//
// Bicí YM2610 (ADPCM-A):
// - bez ROM i sady: FM + SSG bicí; neplatná sada (hlavička, rozsah) se odmítne
// - převedená syntetická ROM YM2608: stejné poměry kmitočtů 1..6 jako na YM2608 (TOM a RIM
//   převzorkované 2×, YM2610 hraje všechny kanály stejnou rychlostí), žádný FM/SSG kanál
// - vlastní sada (kodér CFMChipsCore::EncodeAdpcmA, sinus 96/n vzorku pro nástroj n):
//   mapování GM, přednost před ROM, velocity; zdrojové WAV <out dir>/adpcma_src_<n>.wav
//   pro tests/fmchips/wav2adpcma.py, jehož výstup podaný jako 3. argument se ověří stejně
// - skutečná ROM: 6 nástrojů zní, WAV fmchips_YM2610_rhythm.wav, celý test čipu znovu
//
// YMF271 (OPX, port z MAME src/synth/fmchips/ymf271.cpp):
// - přímo čip (CYmf271, 44,1 kHz): vlnové tvary 0-6 (f0, stejnosměrná složka, tvary se
//   liší), tvar 7 (PCM bez ROM) = ticho; 16 algoritmů – který slot je nosič (jen jeden
//   slot zní) a že modulátory zjasní zvuk (kromě alg. 15); zpětná vazba, hloubka
//   modulace ML, akumulátor ACC (saturace ±8191), LFO AM, úrovně výstupů L/P
// - přes jádro: ladění f0 od A2 do A6 (preset Saw Lead, ±1 %), WAV každého patche
//   <out dir>/fmchips_YMF271_<nn>_<název>.wav, NaN, knob CC 70 (16 algoritmů), zátěž
//   CPU na 1 s při plné polyfonii (12 hlasů 4op, pak + bicí)
//
// Návratový kód 0 = vše OK, 1 = některá kontrola selhala.
//

#include <algorithm>
#include <cctype>
#include <chrono>
#include <cstdarg>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#include "synth/fmchips/fmchipscore.h"
#include "synth/fmchips/ymf271.h"

namespace
{
	constexpr unsigned SampleRate = 48000;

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
		return nStatus | (nData1 << 8) | (nData2 << 16);
	}

	void Render(CFMChipsCore& Core, float nSeconds, std::vector<float>& Out, double* pMicros = nullptr)
	{
		const size_t nFrames = static_cast<size_t>(nSeconds * SampleRate);
		const size_t nStart = Out.size();
		Out.resize(nStart + nFrames * 2);
		const auto Start = std::chrono::steady_clock::now();
		// po blocích 256 vzorků jako v mt32-pi
		for (size_t i = 0; i < nFrames; i += 256)
			Core.Render(&Out[nStart + i * 2], std::min<size_t>(256, nFrames - i));
		if (pMicros)
			*pMicros = std::chrono::duration<double, std::micro>(std::chrono::steady_clock::now() - Start).count();
	}

	std::vector<float> Render(CFMChipsCore& Core, float nSeconds, double* pMicros = nullptr)
	{
		std::vector<float> Out;
		Render(Core, nSeconds, Out, pMicros);
		return Out;
	}

	float Rms(const std::vector<float>& S, size_t nFrom = 0)
	{
		double nSum = 0;
		size_t n = 0;
		for (size_t i = nFrom * 2; i < S.size(); ++i, ++n)
			nSum += S[i] * S[i];
		return n ? static_cast<float>(std::sqrt(nSum / n)) : 0.0f;
	}

	float Peak(const std::vector<float>& S)
	{
		float nPeak = 0;
		for (float x : S)
			nPeak = std::max(nPeak, std::fabs(x));
		return nPeak;
	}

	// Průchody nulou za sekundu (levý kanál) – hrubá míra jasu
	float ZeroCrossings(const std::vector<float>& S)
	{
		unsigned n = 0;
		for (size_t i = 2; i < S.size(); i += 2)
			if ((S[i] >= 0) != (S[i - 2] >= 0))
				++n;
		return n * static_cast<float>(SampleRate) / (S.size() / 2);
	}

	// Základní kmitočet autokorelací (mono, od nFrom, 0,25 s), 0 = nenalezen
	float Pitch(const std::vector<float>& S, size_t nFrom)
	{
		const size_t nLen = SampleRate / 4;
		if (S.size() < (nFrom + nLen + SampleRate / 40) * 2)
			return 0.0f;
		std::vector<float> M(nLen + SampleRate / 40);
		double nMean = 0;
		for (size_t i = 0; i < M.size(); ++i)
			nMean += M[i] = S[(nFrom + i) * 2] + S[(nFrom + i) * 2 + 1];
		nMean /= M.size();
		for (float& x : M)
			x -= static_cast<float>(nMean);

		auto Corr = [&](size_t nLag) {
			double nSum = 0, nA = 0, nB = 0;
			for (size_t i = 0; i < nLen; ++i)
			{
				nSum += M[i] * M[i + nLag];
				nA += M[i] * M[i];
				nB += M[i + nLag] * M[i + nLag];
			}
			return nA > 0 && nB > 0 ? nSum / std::sqrt(nA * nB) : 0.0;
		};

		const size_t nMinLag = SampleRate / 2000, nMaxLag = SampleRate / 50;
		std::vector<double> C(nMaxLag + 2);
		for (size_t nLag = nMinLag; nLag <= nMaxLag + 1; ++nLag)
			C[nLag] = Corr(nLag);
		// první lokální maximum nad 0,8 * globální maximum (ne násobek periody)
		double nBest = 0;
		for (size_t nLag = nMinLag; nLag <= nMaxLag; ++nLag)
			nBest = std::max(nBest, C[nLag]);
		for (size_t nLag = nMinLag + 1; nLag <= nMaxLag; ++nLag)
			if (C[nLag] >= 0.8 * nBest && C[nLag] >= C[nLag - 1] && C[nLag] >= C[nLag + 1])
			{
				const double a = C[nLag - 1], b = C[nLag], c = C[nLag + 1];
				const double nDenominator = a - 2 * b + c;
				const double nShift = nDenominator != 0 ? 0.5 * (a - c) / nDenominator : 0.0;
				return static_cast<float>(SampleRate / (nLag + nShift));
			}
		return 0.0f;
	}

	// Odchylka od A (440 Hz v libovolné oktávě) v poměru, 1 = nenalezeno
	float TuningError(float nHz)
	{
		if (nHz <= 0)
			return 1.0f;
		const float nOctaves = std::log2(nHz / 440.0f);
		return std::fabs(std::exp2(nOctaves - std::round(nOctaves)) - 1.0f);
	}

	void WriteWav(const std::string& Path, const std::vector<float>& S)
	{
		FILE* pFile = fopen(Path.c_str(), "wb");
		if (!pFile)
			return;
		const uint32_t nData = static_cast<uint32_t>(S.size() * 2);
		auto U32 = [&](uint32_t v) { fwrite(&v, 4, 1, pFile); };
		auto U16 = [&](uint16_t v) { fwrite(&v, 2, 1, pFile); };
		fwrite("RIFF", 1, 4, pFile);
		U32(36 + nData);
		fwrite("WAVEfmt ", 1, 8, pFile);
		U32(16);
		U16(1);
		U16(2);
		U32(SampleRate);
		U32(SampleRate * 4);
		U16(4);
		U16(16);
		fwrite("data", 1, 4, pFile);
		U32(nData);
		for (float x : S)
		{
			const float y = x > 1.0f ? 1.0f : (x < -1.0f ? -1.0f : x);
			const int16_t v = static_cast<int16_t>(y * 32767.0f);
			fwrite(&v, 2, 1, pFile);
		}
		fclose(pFile);
	}

	bool HasWord(const char* pName, const char* pWord) { return std::strstr(pName, pWord) != nullptr; }

	bool AllFinite(const std::vector<float>& S)
	{
		for (float x : S)
			if (!std::isfinite(x))
				return false;
		return true;
	}

	void TestChip(CFMChipsCore& Core, unsigned nChip, const std::string& OutDir, const char* pSuffix = "")
	{
		printf("== %s\n", CFMChipsCore::GetChipName(nChip));
		Check(Core.SetChip(nChip), "SetChip(%u), %u channels", nChip, Core.GetChannelCount());
		Check(Rms(Render(Core, 0.2f)) < 1e-4f, "silence at start (rms %.6f)", Rms(Render(Core, 0.05f)));

		const unsigned nPresets = Core.GetPresetCount();
		Check(nPresets >= 8 && nPresets <= CFMChipsCore::MaxPresets, "%u presets", nPresets);

		for (unsigned p = 0; p < nPresets; ++p)
		{
			const char* pName = Core.GetPresetName(p);
			Core.ShortMessage(Msg(0xC0, static_cast<uint8_t>(p)));
			Check(Core.GetProgram(0) == p, "program change -> %s", pName);

			const bool bDrums = HasWord(pName, "Drums");
			const uint8_t nNote = bDrums ? 38 : 69;
			Core.ShortMessage(Msg(0x90, nNote, 110));
			std::vector<float> S = Render(Core, 0.45f);
			const float nPeak = Peak(S);
			// zvony a kovové nástroje nemají jasnou periodu
			if (!bDrums && !HasWord(pName, "Bell") && !HasWord(pName, "Vibraphone") && !HasWord(pName, "Blip"))
			{
				const float nPitch = Pitch(S, SampleRate / 10);
				Check(TuningError(nPitch) < 0.02f && nPeak > 0.02f, "%-15s A %.1f Hz, peak %.3f", pName, nPitch, nPeak);
			}
			else
				Check(nPeak > 0.02f, "%-15s sounds, peak %.3f", pName, nPeak);

			Core.ShortMessage(Msg(0x80, nNote));
			uint8_t Chord[] = {60, 64, 67};
			if (bDrums)
			{
				Chord[0] = 36;
				Chord[1] = 38;
				Chord[2] = 42;
			}
			for (uint8_t n : Chord)
				Core.ShortMessage(Msg(0x90, n, 100));
			S = Render(Core, 0.3f);
			const float nChordPeak = Peak(S);
			for (uint8_t n : Chord)
				Core.ShortMessage(Msg(0x80, n));
			Render(Core, 2.0f); // uvolnění
			S = Render(Core, 0.2f);
			Check(nChordPeak > 0.02f && Rms(S) < 1e-3f, "%-15s chord peak %.3f, release -> rms %.5f", pName, nChordPeak, Rms(S));
		}
		Core.ShortMessage(Msg(0xC0, 0));

		// bicí na kanálu 10
		const uint8_t DrumKeys[] = {36, 38, 42, 46, 49, 45};
		for (uint8_t n : DrumKeys)
		{
			Core.ShortMessage(Msg(0x99, n, 110));
			const float nPeak = Peak(Render(Core, 0.15f));
			Check(nPeak > 0.02f, "drum key %u, peak %.3f", n, nPeak);
			Core.ShortMessage(Msg(0x89, n));
			Render(Core, 1.6f);
		}

		// pitch bend +2 půltóny
		Core.ShortMessage(Msg(0x90, 57, 110));
		const float nBase = Pitch(Render(Core, 0.4f), SampleRate / 10);
		Core.ShortMessage(Msg(0xE0, 0x7F, 0x7F));
		const float nBent = Pitch(Render(Core, 0.4f), SampleRate / 10);
		Core.ShortMessage(Msg(0xE0, 0x00, 0x40));
		Core.ShortMessage(Msg(0x80, 57));
		Render(Core, 1.0f);
		const float nRatio = nBase > 0 ? nBent / nBase : 0.0f;
		Check(std::fabs(nRatio / 1.1224f - 1.0f) < 0.01f, "pitch bend ratio %.4f (expected 1.1224 = +2 semitones)", nRatio);

		// velocity
		Core.ShortMessage(Msg(0x90, 69, 120));
		const float nLoud = Rms(Render(Core, 0.3f));
		Core.ShortMessage(Msg(0x80, 69));
		Render(Core, 1.0f);
		Core.ShortMessage(Msg(0x90, 69, 40));
		const float nSoft = Rms(Render(Core, 0.3f));
		Core.ShortMessage(Msg(0x80, 69));
		Render(Core, 1.0f);
		Check(nSoft < nLoud * 0.6f && nSoft > 0.0f, "velocity 40 rms %.4f < velocity 120 rms %.4f", nSoft, nLoud);

		// knob K1 = CC 74 (modulační index); YM2413 má jen ROM nástroje
		if (nChip != CFMChipsCore::YM2413)
		{
			auto Brightness = [&](uint8_t nValue) {
				Core.ShortMessage(Msg(0xB0, 74, nValue));
				Core.ShortMessage(Msg(0x90, 45, 110));
				const float n = ZeroCrossings(Render(Core, 0.3f));
				Core.ShortMessage(Msg(0x80, 45));
				Render(Core, 1.0f);
				return n;
			};
			const float nDark = Brightness(0), nBright = Brightness(127);
			Core.ShortMessage(Msg(0xB0, 74, 64));
			Check(nBright > nDark * 1.2f, "CC 74 mod index: zero crossings %.0f/s (0) -> %.0f/s (127)", nDark, nBright);
		}

		// akord velocity 127 přes všechny hlasy + bicí: špička před limiterem, zátěž
		const uint8_t Big[] = {48, 55, 60, 64, 67, 72, 76, 79};
		for (unsigned i = 0; i < std::min<unsigned>(Core.GetChannelCount(), 8); ++i)
			Core.ShortMessage(Msg(0x90, Big[i], 127));
		Core.ShortMessage(Msg(0x99, 36, 127));
		Core.ShortMessage(Msg(0x99, 38, 127));
		double nMicros = 0;
		std::vector<float> Loud = Render(Core, 1.0f, &nMicros);
		Check(Peak(Loud) < 1.0f && AllFinite(Loud), "loud chord + drums peak %.3f < 1, no NaN, %u active channels", Peak(Loud),
		      Core.GetActiveChannels());
		printf("  load: %.2f ms CPU per 1 s of 48 kHz output\n", nMicros / 1000.0);

		Core.AllSoundOff();
		Render(Core, 0.1f);
		const float nOffRms = Rms(Render(Core, 0.2f));
		Check(nOffRms < 1e-4f, "AllSoundOff -> silence (rms %.6f)", nOffRms);

		// hlasitost: akord C dur velocity 100, preset 0
		const uint8_t Chord[] = {60, 64, 67};
		for (uint8_t n : Chord)
			Core.ShortMessage(Msg(0x90, n, 100));
		printf("  level: chord C major RMS %.3f\n", Rms(Render(Core, 0.5f), SampleRate / 10));
		for (uint8_t n : Chord)
			Core.ShortMessage(Msg(0x80, n));
		Render(Core, 1.0f);

		// demo: melodie přes presety + bicí + bas
		std::vector<float> Demo;
		const uint8_t Melody[] = {72, 74, 76, 79, 76, 74, 72, 67};
		Core.ShortMessage(Msg(0xC1, 0)); // bas na kanálu 2
		for (unsigned p = 0; p < nPresets; ++p)
		{
			Core.ShortMessage(Msg(0xC0, static_cast<uint8_t>(p)));
			for (unsigned i = 0; i < 8; ++i)
			{
				if (i % 2 == 0)
					Core.ShortMessage(Msg(0x99, i % 4 == 0 ? 36 : 38, 100));
				Core.ShortMessage(Msg(0x99, 42, 70));
				if (i % 4 == 0)
					Core.ShortMessage(Msg(0x91, static_cast<uint8_t>(i < 4 ? 48 : 43), 100));
				Core.ShortMessage(Msg(0x90, Melody[i], 100));
				Render(Core, 0.18f, Demo);
				Core.ShortMessage(Msg(0x80, Melody[i]));
				if (i % 4 == 3)
					Core.ShortMessage(Msg(0x81, static_cast<uint8_t>(i < 4 ? 48 : 43)));
				Render(Core, 0.04f, Demo);
			}
			Render(Core, 0.3f, Demo);
		}
		Core.AllSoundOff();
		Core.ShortMessage(Msg(0xC0, 0));
		WriteWav(OutDir + "/fmchips_" + CFMChipsCore::GetChipName(nChip) + pSuffix + ".wav", Demo);
	}

	// ---- rytmus YM2608 (ADPCM-A) ------------------------------------------------------

	// Oblasti nástrojů ve vnitřní ROM (jako ym2608::reset v ymfm), konec včetně
	constexpr uint16_t RomStart[6] = {0x0000, 0x01C0, 0x0440, 0x1B80, 0x1D00, 0x1F80};
	constexpr uint16_t RomEnd[6] = {0x01BF, 0x043F, 0x1B7F, 0x1CFF, 0x1F7F, 0x1FFF};
	const char* const RomNames[6] = {"BD", "SD", "TOP", "HH", "TOM", "RIM"};

	// Kodér ADPCM-A: přesný obraz dekodéru ymfm (adpcm_a_channel::clock), vybírá nejbližší nibble
	void EncodeAdpcmA(const std::vector<int>& Samples, uint8_t* pOut)
	{
		static const uint16_t Steps[49] = {16,  17,  19,  21,  23,  25,  28,  31,  34,  37,  41,  45,  50,
		                                   55,  60,  66,  73,  80,  88,  97,  107, 118, 130, 143, 157, 173,
		                                   190, 209, 230, 253, 279, 307, 337, 371, 408, 449, 494, 544, 598,
		                                   658, 724, 796, 876, 963, 1060, 1166, 1282, 1411, 1552};
		static const int StepInc[8] = {-1, -1, -1, -1, 2, 5, 7, 9};
		int nAcc = 0, nStep = 0;
		for (size_t i = 0; i < Samples.size(); ++i)
		{
			int nBest = 0, nBestErr = 1 << 30, nBestAcc = 0;
			for (int d = 0; d < 16; ++d)
			{
				int nDelta = (2 * (d & 7) + 1) * Steps[nStep] / 8;
				if (d & 8)
					nDelta = -nDelta;
				const int nNew = (nAcc + nDelta) & 0xFFF;
				const int nSigned = nNew >= 0x800 ? nNew - 0x1000 : nNew;
				const int nErr = std::abs(nSigned - Samples[i]);
				if (nErr < nBestErr)
				{
					nBestErr = nErr;
					nBest = d;
					nBestAcc = nNew;
				}
			}
			nAcc = nBestAcc;
			nStep = std::min(48, std::max(0, nStep + StepInc[nBest & 7]));
			if (i % 2 == 0)
				pOut[i / 2] = static_cast<uint8_t>(nBest << 4);
			else
				pOut[i / 2] |= static_cast<uint8_t>(nBest);
		}
	}

	// Kmitočet z průchodů nulou mezi prvním a posledním (Hz), 0 = málo průchodů
	float CrossingHz(const std::vector<float>& S)
	{
		long nFirst = -1, nLast = -1;
		unsigned n = 0;
		for (size_t i = 2; i < S.size(); i += 2)
			if ((S[i] >= 0) != (S[i - 2] >= 0) && std::fabs(S[i] - S[i - 2]) > 1e-3f)
			{
				if (nFirst < 0)
					nFirst = static_cast<long>(i / 2);
				nLast = static_cast<long>(i / 2);
				++n;
			}
		return n >= 4 && nLast > nFirst ? (n - 1) * 0.5f * SampleRate / (nLast - nFirst) : 0.0f;
	}

	// Jeden úder na kanálu 10: špička, kmitočet a počet obsazených kanálů FM/SSG
	struct THit
	{
		float nPeak, nHz;
		unsigned nChannels;
		bool bFinite;
	};

	THit Hit(CFMChipsCore& Core, uint8_t nNote, uint8_t nVelocity, std::vector<float>* pDemo = nullptr)
	{
		Core.ShortMessage(Msg(0x99, nNote, nVelocity));
		const unsigned nChannels = Core.GetActiveChannels();
		std::vector<float> S = Render(Core, 0.25f);
		Core.ShortMessage(Msg(0x89, nNote));
		if (pDemo)
			pDemo->insert(pDemo->end(), S.begin(), S.end());
		Render(Core, 0.6f);
		return {Peak(S), CrossingHz(S), nChannels, AllFinite(S)};
	}

	// GM nota -> očekávaný nástroj ADPCM-A (mapování v fmchipspatches.cpp, README sekce FM Chips)
	struct TGmDrum
	{
		uint8_t nNote;
		uint8_t nInstrument;
	};
	const TGmDrum GmToAdpcm[] = {{35, 0}, {36, 0}, {37, 5}, {38, 1}, {39, 1}, {40, 1}, {41, 4}, {42, 3},
	                             {43, 4}, {44, 3}, {45, 4}, {46, 3}, {47, 4}, {48, 4}, {49, 2}, {50, 4},
	                             {51, 2}, {52, 2}, {53, 2}, {54, 3}, {55, 2}, {56, 5}, {57, 2}, {59, 2}};

	// Syntetická ROM rytmu YM2608: oblast i = sinus s periodou 96/Mul[i] vzorku, 90 % rozkmitu; TOM a
	// RIM čip přehrává poloviční rychlostí (ymfm: kanály 4 a 5 každý druhý takt), proto 10 a 12
	// -> slyšený poměr kmitočtů proti BD je 1..6 = číslo nástroje + 1
	void MakeSyntheticRom(std::vector<uint8_t>& Rom)
	{
		static const unsigned Mul[6] = {1, 2, 3, 4, 10, 12};
		for (unsigned i = 0; i < 6; ++i)
		{
			const size_t nSamples = (RomEnd[i] + 1u - RomStart[i]) * 2u;
			std::vector<int> S(nSamples);
			for (size_t k = 0; k < nSamples; ++k)
				S[k] = static_cast<int>(0.9 * 2047 * std::sin(2 * 3.14159265358979 * Mul[i] * k / 96.0));
			EncodeAdpcmA(S, &Rom[RomStart[i]]);
		}
	}

	// Bicí z ADPCM-A: nástroj n zní n+1krát výš než BD (syntetická data), mapování GM, velocity
	void CheckAdpcmMapping(CFMChipsCore& Core)
	{
		const THit Base = Hit(Core, 36, 127);
		Check(Base.nHz > 0 && Base.nPeak > 0.05f && Base.nPeak < 1.0f && Base.nChannels == 0 && Base.bFinite,
		      "ADPCM-A BD: %.0f Hz, peak %.3f (full-scale sample, velocity 127), no FM/SSG channel", Base.nHz, Base.nPeak);
		for (const TGmDrum& Drum : GmToAdpcm)
		{
			const THit H = Hit(Core, Drum.nNote, 127);
			const float nRatio = Base.nHz > 0 ? H.nHz / Base.nHz : 0.0f;
			const int nInstrument = static_cast<int>(std::lround(nRatio)) - 1;
			Check(nInstrument == Drum.nInstrument && H.nChannels == 0 && H.bFinite && H.nPeak > 0.05f && H.nPeak < 1.0f,
			      "GM %u -> %s (ratio %.2f, expected %s), peak %.3f", Drum.nNote,
			      nInstrument >= 0 && nInstrument < 6 ? RomNames[nInstrument] : "?", nRatio, RomNames[Drum.nInstrument],
			      H.nPeak);
		}
		const THit Soft = Hit(Core, 38, 30);
		const THit Loud = Hit(Core, 38, 127);
		Check(Soft.nPeak < Loud.nPeak * 0.5f && Soft.nPeak > 0.0f, "velocity 30 peak %.3f < velocity 127 peak %.3f",
		      Soft.nPeak, Loud.nPeak);
	}

	void TestRhythmRom(CFMChipsCore& Core, const std::string& OutDir, const std::string& RomPath)
	{
		printf("== YM2608 rhythm ROM (ADPCM-A)\n");

		// bez ROM: FM + SSG bicí, ROM špatné velikosti se odmítne
		std::vector<uint8_t> Rom(CFMChipsCore::RhythmRomSize);
		Check(!Core.HasRhythmRom() && !Core.LoadRhythmRom(Rom.data(), 4096) && !Core.HasRhythmRom(),
		      "no ROM by default, 4096-byte ROM rejected");
		Core.SetChip(CFMChipsCore::YM2608);
		THit Fallback = Hit(Core, 36, 110);
		Check(Fallback.nPeak > 0.02f && Fallback.nChannels > 0, "fallback: kick sounds from FM (%u channel), peak %.3f",
		      Fallback.nChannels, Fallback.nPeak);
		Fallback = Hit(Core, 42, 110);
		Check(Fallback.nPeak > 0.02f && Fallback.nChannels > 0, "fallback: hi-hat sounds from SSG (%u channel), peak %.3f",
		      Fallback.nChannels, Fallback.nPeak);

		MakeSyntheticRom(Rom);
		Check(Core.LoadRhythmRom(Rom.data(), Rom.size()) && Core.HasRhythmRom(), "synthetic ROM loaded");
		// uložená syntetická ROM jde podat jako 2. argument (ověření větve skutečné ROM bez ROM)
		if (FILE* pRomFile = fopen((OutDir + "/fmchips_synthetic_rhythm_rom.bin").c_str(), "wb"))
		{
			fwrite(Rom.data(), 1, Rom.size(), pRomFile);
			fclose(pRomFile);
		}

		CheckAdpcmMapping(Core);
		Core.SetChip(CFMChipsCore::YM2612);
		const THit Other = Hit(Core, 36, 110);
		Check(Other.nChannels > 0, "YM2612 ignores the rhythm ROM (FM kick, %u channel)", Other.nChannels);

		// skutečná ROM (není v gitu, dodá uživatel do archive/roms/fmchips/)
		FILE* pFile = fopen(RomPath.c_str(), "rb");
		if (!pFile)
		{
			printf("  [SKIP] no real ROM at %s\n", RomPath.c_str());
			return;
		}
		std::vector<uint8_t> Real(CFMChipsCore::RhythmRomSize + 1);
		const size_t nSize = fread(Real.data(), 1, Real.size(), pFile);
		fclose(pFile);
		const uint32_t nCrc = CFMChipsCore::Crc32(Real.data(), nSize);
		Check(nSize == CFMChipsCore::RhythmRomSize, "real ROM %s: %u bytes", RomPath.c_str(), static_cast<unsigned>(nSize));
		printf("  real ROM CRC32 %08X (%s)\n", nCrc, nCrc == CFMChipsCore::RhythmRomCrc ? "known dump" : "UNKNOWN dump");
		Check(Core.LoadRhythmRom(Real.data(), nSize), "real ROM loaded");

		Core.SetChip(CFMChipsCore::YM2608);
		std::vector<float> Demo;
		const uint8_t Keys[6] = {36, 38, 49, 42, 45, 37}; // BD SD TOP HH TOM RIM
		for (unsigned i = 0; i < 6; ++i)
		{
			const THit H = Hit(Core, Keys[i], 110, &Demo);
			Check(H.nPeak > 0.01f && H.nPeak < 1.0f && H.nChannels == 0 && H.bFinite, "real ROM %s (GM %u), peak %.3f",
			      RomNames[i], Keys[i], H.nPeak);
		}
		// rytmus: BD/SD + HH, dvakrát
		for (unsigned i = 0; i < 16; ++i)
		{
			if (i % 4 == 0)
				Core.ShortMessage(Msg(0x99, 36, 110));
			if (i % 4 == 2)
				Core.ShortMessage(Msg(0x99, 38, 110));
			Core.ShortMessage(Msg(0x99, 42, 80));
			if (i == 15)
				Core.ShortMessage(Msg(0x99, 49, 110));
			Render(Core, 0.15f, Demo);
		}
		Render(Core, 1.0f, Demo);
		Check(AllFinite(Demo) && Peak(Demo) < 1.0f, "real ROM beat: peak %.3f, no NaN", Peak(Demo));
		WriteWav(OutDir + "/fmchips_YM2608_rhythm.wav", Demo);
		TestChip(Core, CFMChipsCore::YM2608, OutDir, "_rom");
	}

	// ---- bicí YM2610 (ADPCM-A) --------------------------------------------------------

	constexpr unsigned AdpcmARate = CFMChipsCore::AdpcmARate;

	// Sinus nástroje n: perioda 96/(n+1) vzorku 18,5 kHz, 90 % rozkmitu, 0,2 s
	std::vector<int16_t> SetSine(unsigned n)
	{
		std::vector<int16_t> S(AdpcmARate / 5);
		for (size_t k = 0; k < S.size(); ++k)
			S[k] = static_cast<int16_t>(0.9 * 2047 * std::sin(2 * 3.14159265358979 * (n + 1) * k / 96.0));
		return S;
	}

	// Sada ve formátu ym2610_adpcma.bin (hlavička v bloku 0, viz fmchipscore.h)
	std::vector<uint8_t> MakeSet()
	{
		const size_t B = CFMChipsCore::AdpcmABlock;
		std::vector<uint8_t> Set(B, 0);
		memcpy(Set.data(), "ACRADPA1", 8);
		for (unsigned i = 0; i < 6; ++i)
		{
			std::vector<int16_t> S = SetSine(i);
			S.resize((S.size() + 2 * B - 1) / (2 * B) * 2 * B, 0);
			const size_t nStart = Set.size() / B;
			Set.resize(Set.size() + S.size() / 2);
			CFMChipsCore::EncodeAdpcmA(S.data(), S.size(), &Set[nStart * B]);
			const size_t nEnd = Set.size() / B - 1;
			Set[8 + 4 * i] = nStart & 0xFF;
			Set[9 + 4 * i] = static_cast<uint8_t>(nStart >> 8);
			Set[10 + 4 * i] = nEnd & 0xFF;
			Set[11 + 4 * i] = static_cast<uint8_t>(nEnd >> 8);
		}
		return Set;
	}

	void WriteMonoWav(const std::string& Path, const std::vector<int16_t>& S12, unsigned nRate)
	{
		FILE* pFile = fopen(Path.c_str(), "wb");
		if (!pFile)
			return;
		const uint32_t nData = static_cast<uint32_t>(S12.size() * 2);
		auto U32 = [&](uint32_t v) { fwrite(&v, 4, 1, pFile); };
		auto U16 = [&](uint16_t v) { fwrite(&v, 2, 1, pFile); };
		fwrite("RIFF", 1, 4, pFile);
		U32(36 + nData);
		fwrite("WAVEfmt ", 1, 8, pFile);
		U32(16);
		U16(1);
		U16(1);
		U32(nRate);
		U32(nRate * 2);
		U16(2);
		U16(16);
		fwrite("data", 1, 4, pFile);
		U32(nData);
		for (int16_t x : S12)
		{
			const int16_t v = static_cast<int16_t>(x * 16);
			fwrite(&v, 2, 1, pFile);
		}
		fclose(pFile);
	}

	std::vector<uint8_t> ReadFile(const std::string& Path)
	{
		std::vector<uint8_t> Data;
		if (FILE* pFile = fopen(Path.c_str(), "rb"))
		{
			uint8_t Buffer[4096];
			size_t n;
			while ((n = fread(Buffer, 1, sizeof(Buffer), pFile)) > 0)
				Data.insert(Data.end(), Buffer, Buffer + n);
			fclose(pFile);
		}
		return Data;
	}

	void TestYM2610Adpcm(const std::string& OutDir, const std::string& RomPath, const std::string& SetPath)
	{
		printf("== YM2610 ADPCM-A drums\n");

		// bez ROM i sady: FM + SSG bicí, neplatné sady se odmítnou
		{
			CFMChipsCore Core(SampleRate);
			Core.SetChip(CFMChipsCore::YM2610);
			Check(!Core.HasAdpcmASet(), "no ADPCM-A set by default");
			THit H = Hit(Core, 36, 110);
			Check(H.nPeak > 0.02f && H.nChannels > 0, "fallback: kick from FM (%u channel), peak %.3f", H.nChannels, H.nPeak);
			H = Hit(Core, 42, 110);
			Check(H.nPeak > 0.02f && H.nChannels > 0, "fallback: hi-hat from SSG (%u channel), peak %.3f", H.nChannels, H.nPeak);

			std::vector<uint8_t> Bad = MakeSet();
			Bad[0] = 'X';
			bool bRejected = !Core.LoadAdpcmASet(Bad.data(), Bad.size());
			Bad = MakeSet();
			Bad[10] = 0xFF; // konec BD za souborem
			Bad[11] = 0x7F;
			bRejected = bRejected && !Core.LoadAdpcmASet(Bad.data(), Bad.size());
			Bad = MakeSet();
			Bad[8] = Bad[9] = 0; // začátek v hlavičce
			bRejected = bRejected && !Core.LoadAdpcmASet(Bad.data(), Bad.size());
			bRejected = bRejected && !Core.LoadAdpcmASet(Bad.data(), 100);
			Check(bRejected && !Core.HasAdpcmASet(), "bad magic, range, header block and size rejected");
		}

		// převedená syntetická ROM YM2608: stejné poměry jako YM2608 (TOM, RIM převzorkované)
		{
			CFMChipsCore Core(SampleRate);
			Core.SetChip(CFMChipsCore::YM2610);
			std::vector<uint8_t> Rom(CFMChipsCore::RhythmRomSize);
			MakeSyntheticRom(Rom);
			Check(Core.LoadRhythmRom(Rom.data(), Rom.size()) && Core.HasAdpcmASet() && !Core.HasCustomAdpcmASet(),
			      "YM2608 rhythm ROM converted for the YM2610");
			CheckAdpcmMapping(Core);

			// vlastní sada má přednost (i když ROM přišla dřív)
			const std::vector<uint8_t> Set = MakeSet();
			Check(Core.LoadAdpcmASet(Set.data(), Set.size()) && Core.HasCustomAdpcmASet(), "own set loaded (%u bytes)",
			      static_cast<unsigned>(Set.size()));
			Core.LoadRhythmRom(Rom.data(), Rom.size());
			Check(Core.HasCustomAdpcmASet(), "own set kept after the ROM");
			printf("  own set (encoder in the core):\n");
			CheckAdpcmMapping(Core);
			Core.SetChip(CFMChipsCore::YM2608);
			const THit H = Hit(Core, 36, 110);
			Check(H.nChannels == 0, "YM2608 keeps its own rhythm ROM");
			Core.SetChip(CFMChipsCore::YM2612);
			Check(Hit(Core, 36, 110).nChannels > 0, "YM2612 ignores the ADPCM-A set");
		}

		// zdrojové WAV pro wav2adpcma.py
		for (unsigned i = 0; i < 6; ++i)
			WriteMonoWav(OutDir + "/adpcma_src_" + std::to_string(i) + ".wav", SetSine(i), AdpcmARate);

		if (!SetPath.empty())
		{
			const std::vector<uint8_t> Set = ReadFile(SetPath);
			CFMChipsCore Core(SampleRate);
			Core.SetChip(CFMChipsCore::YM2610);
			Check(Core.LoadAdpcmASet(Set.data(), Set.size()), "set from wav2adpcma.py %s (%u bytes)", SetPath.c_str(),
			      static_cast<unsigned>(Set.size()));
			CheckAdpcmMapping(Core);
		}
		else
			printf("  [SKIP] no set from wav2adpcma.py (3rd argument)\n");

		// skutečná ROM YM2608
		const std::vector<uint8_t> Real = ReadFile(RomPath);
		if (Real.size() != CFMChipsCore::RhythmRomSize)
		{
			printf("  [SKIP] no real YM2608 ROM at %s\n", RomPath.c_str());
			return;
		}
		CFMChipsCore Core(SampleRate);
		Check(Core.LoadRhythmRom(Real.data(), Real.size()) && Core.SetChip(CFMChipsCore::YM2610) && Core.HasAdpcmASet(),
		      "real YM2608 ROM converted for the YM2610");
		std::vector<float> Demo;
		const uint8_t Keys[6] = {36, 38, 49, 42, 45, 37};
		for (unsigned i = 0; i < 6; ++i)
		{
			const THit H = Hit(Core, Keys[i], 110, &Demo);
			Check(H.nPeak > 0.01f && H.nPeak < 1.0f && H.nChannels == 0 && H.bFinite, "real ROM on YM2610 %s (GM %u), peak %.3f",
			      RomNames[i], Keys[i], H.nPeak);
		}
		for (unsigned i = 0; i < 16; ++i)
		{
			if (i % 4 == 0)
				Core.ShortMessage(Msg(0x99, 36, 110));
			if (i % 4 == 2)
				Core.ShortMessage(Msg(0x99, 38, 110));
			Core.ShortMessage(Msg(0x99, 42, 80));
			if (i == 15)
				Core.ShortMessage(Msg(0x99, 49, 110));
			Render(Core, 0.15f, Demo);
		}
		Render(Core, 1.0f, Demo);
		Check(AllFinite(Demo) && Peak(Demo) < 1.0f, "real ROM beat on YM2610: peak %.3f, no NaN", Peak(Demo));
		WriteWav(OutDir + "/fmchips_YM2610_rhythm.wav", Demo);
		TestChip(Core, CFMChipsCore::YM2610, OutDir, "_rom");
	}

	// ---- YMF271 (OPX) ----------------------------------------------------------------

	constexpr unsigned OPXRate = CYmf271::DefaultClock / 384; // 44100 Hz

	// Jeden hlas ve skupině 0 zapsaný přímo do registrů čipu
	struct TRaw
	{
		int nAlg = 15, nFB = 0;
		int TL[4] = {127, 127, 127, 127};
		int WS[4] = {0, 0, 0, 0};
		int ML[4] = {0, 0, 0, 0};
		int ACC[4] = {0, 0, 0, 0};
		int MUL[4] = {1, 1, 1, 1};
		int nLfo = 0, nLfoWave = 0, nAms = 0;
		int nLevels = 0x00; // CH0 (L) << 4 | CH1 (P), 0 = plná úroveň
		float nHz = 440.0f;
	};

	void RawReg(CYmf271& Chip, unsigned nBank, unsigned nReg, unsigned nData)
	{
		Chip.Write(2 * nBank, static_cast<uint8_t>(nReg << 4)); // skupina 0 = nibble 0
		Chip.Write(2 * nBank + 1, static_cast<uint8_t>(nData));
	}

	// Mono výstup L (±1 = ±8192 = jeden nosič v plné úrovni), pR = výstup P; prvních 50 ms se zahodí
	std::vector<float> RawRender(const TRaw& R, unsigned nSamples, std::vector<float>* pR = nullptr)
	{
		CYmf271 Chip;
		RawReg(Chip, 0, 0xC, R.nAlg);
		for (unsigned k = 0; k < 4; ++k)
		{
			RawReg(Chip, k, 0x1, R.nLfo);
			RawReg(Chip, k, 0x2, (R.nAms << 6) | R.nLfoWave);
			RawReg(Chip, k, 0x3, R.MUL[k]);
			RawReg(Chip, k, 0x4, R.TL[k]);
			RawReg(Chip, k, 0x5, 31);   // AR
			RawReg(Chip, k, 0x8, 0x0F); // SL 0, RR 15
			RawReg(Chip, k, 0xB, (R.ACC[k] << 7) | ((k == 0 ? R.nFB : R.ML[k]) << 4) | R.WS[k]);
		}
		RawReg(Chip, 0, 0xD, R.nLevels);
		float nF = R.nHz * 2097152.0f / OPXRate;
		int nBlock = 0;
		while (nF >= 4095.5f && nBlock < 7)
		{
			nF *= 0.5f;
			++nBlock;
		}
		while (nF < 2047.5f && nBlock > -8)
		{
			nF *= 2.0f;
			--nBlock;
		}
		const unsigned nFnum = static_cast<unsigned>(nF + 0.5f);
		RawReg(Chip, 0, 0xA, ((nBlock & 15) << 4) | (nFnum >> 8));
		RawReg(Chip, 0, 0x9, nFnum & 0xFF);
		RawReg(Chip, 0, 0x0, 1); // KON

		std::vector<float> L;
		int32_t Out[CYmf271::Outputs];
		for (unsigned i = 0; i < OPXRate / 20 + nSamples; ++i)
		{
			Chip.Generate(Out);
			if (i < OPXRate / 20)
				continue;
			L.push_back(Out[0] / 8192.0f);
			if (pR)
				pR->push_back(Out[1] / 8192.0f);
		}
		return L;
	}

	// mono (44,1 kHz) → prokládané stereo pro Pitch / ZeroCrossings; kmitočty se přepočtou
	std::vector<float> Stereo(const std::vector<float>& M)
	{
		std::vector<float> S(M.size() * 2);
		for (size_t i = 0; i < M.size(); ++i)
			S[2 * i] = S[2 * i + 1] = M[i];
		return S;
	}
	float RawPitch(const std::vector<float>& M) { return Pitch(Stereo(M), 0) * OPXRate / SampleRate; }
	float Mean(const std::vector<float>& M)
	{
		double n = 0;
		for (float x : M)
			n += x;
		return static_cast<float>(n / M.size());
	}
	float RawCrossings(const std::vector<float>& M)
	{
		std::vector<float> D(M);
		const float nMean = Mean(D);
		for (float& x : D)
			x -= nMean;
		return ZeroCrossings(Stereo(D)) * OPXRate / SampleRate;
	}
	float MonoRms(const std::vector<float>& M)
	{
		double n = 0;
		for (float x : M)
			n += x * x;
		return static_cast<float>(std::sqrt(n / M.size()));
	}

	void TestYmf271Chip()
	{
		printf("== YMF271 chip (direct register writes, 44.1 kHz)\n");
		const unsigned N = OPXRate / 2;

		// vlnové tvary jednoho nosiče (S1, alg. 15)
		std::vector<float> Waves[8];
		for (int w = 0; w < 8; ++w)
		{
			TRaw R;
			R.TL[0] = 0;
			R.WS[0] = w;
			Waves[w] = RawRender(R, N);
		}
		// očekávané f0 (|sin| má poloviční periodu) a stejnosměrná složka (ano / ne)
		const float ExpectHz[7] = {440, 440, 880, 440, 440, 440, 0};
		const bool ExpectDC[7] = {false, false, true, true, false, true, true};
		const char* const WaveNames[8] = {"sine", "+-sin^2", "|sin|", "half sine", "sin 2wt half", "|sin 2wt| half", "linear/DC", "PCM"};
		for (int w = 0; w < 7; ++w)
		{
			const float nHz = ExpectHz[w] > 0 ? RawPitch(Waves[w]) : 0.0f;
			const float nDC = Mean(Waves[w]);
			const bool bPitch = ExpectHz[w] == 0 || std::fabs(nHz / ExpectHz[w] - 1.0f) < 0.01f;
			const bool bDC = ExpectDC[w] ? std::fabs(nDC) > 0.05f : std::fabs(nDC) < 0.01f;
			Check(bPitch && bDC && Peak(Waves[w]) > 0.2f && Peak(Waves[w]) <= 1.01f,
			      "wave %d %-14s f0 %.1f Hz (expected %.0f), DC %+.3f, peak %.3f", w, WaveNames[w], nHz, ExpectHz[w], nDC,
			      Peak(Waves[w]));
		}
		Check(Peak(Waves[7]) == 0.0f, "wave 7 (external PCM, no ROM) is silent");
		// tvary 0-5 se navzájem liší (normovaná korelace < 0,99; sinus a ±sin² mají teoreticky 0,980)
		bool bDistinct = true;
		for (int a = 0; a < 6; ++a)
			for (int b = a + 1; b < 6; ++b)
			{
				double nAB = 0, nAA = 0, nBB = 0;
				for (size_t i = 0; i < N; ++i)
				{
					nAB += Waves[a][i] * Waves[b][i];
					nAA += Waves[a][i] * Waves[a][i];
					nBB += Waves[b][i] * Waves[b][i];
				}
				if (nAB / std::sqrt(nAA * nBB) > 0.99)
				{
					bDistinct = false;
					printf("    waves %d and %d correlate %.3f\n", a, b, nAB / std::sqrt(nAA * nBB));
				}
			}
		Check(bDistinct, "waves 0-5 differ from each other (correlation < 0.99)");

		// algoritmy: nosič = slot, který sám zní; modulátory změní zvuk (korelace s výstupem
		// samotných nosičů < 0,9), u alg. 15 (jen nosiče) se nic nezmění
		const uint8_t Carriers[16] = {0x8, 0x8, 0x8, 0x8, 0x8, 0x8, 0xC, 0xC, 0x9, 0x9, 0xE, 0xE, 0xE, 0xB, 0xD, 0xF};
		for (int a = 0; a < 16; ++a)
		{
			unsigned nMask = 0;
			for (int k = 0; k < 4; ++k)
			{
				TRaw R;
				R.nAlg = a;
				R.TL[k] = 0;
				if (MonoRms(RawRender(R, OPXRate / 10)) > 0.1f)
					nMask |= 1u << k;
			}
			TRaw Car, All;
			Car.nAlg = All.nAlg = a;
			for (int k = 0; k < 4; ++k)
			{
				Car.TL[k] = (Carriers[a] >> k) & 1 ? 0 : 127;
				All.TL[k] = (Carriers[a] >> k) & 1 ? 0 : 8;
				Car.MUL[k] = All.MUL[k] = 1 + k; // různé násobky: modulace je slyšet
			}
			const std::vector<float> C = RawRender(Car, N), A = RawRender(All, N);
			double nCA = 0, nCC = 0, nAA = 0;
			for (size_t i = 0; i < N; ++i)
			{
				nCA += C[i] * A[i];
				nCC += C[i] * C[i];
				nAA += A[i] * A[i];
			}
			const double nCorr = nCA / std::sqrt(nCC * nAA);
			const bool bModulated = a == 15 ? nCorr > 0.9999 : nCorr < 0.9;
			Check(nMask == Carriers[a] && bModulated, "algorithm %2d: carriers 0x%X (expected 0x%X), with modulators correlation %.3f",
			      a, nMask, Carriers[a], nCorr);
		}

		// zpětná vazba S1 a hloubka modulace ML (alg. 6: S1 > S3)
		{
			TRaw R;
			R.TL[0] = 0;
			const float nFB0 = RawCrossings(RawRender(R, N));
			R.nFB = 6;
			const float nFB6 = RawCrossings(RawRender(R, N));
			Check(nFB6 > nFB0 * 1.3f, "feedback 6 brighter than 0 (zero crossings %.0f -> %.0f)", nFB0, nFB6);

			TRaw M;
			M.nAlg = 6;
			M.TL[0] = 20;
			M.TL[2] = 0;
			M.MUL[0] = 2;
			float Zc[3];
			const int Levels[3] = {4, 0, 6}; // π, 16π, 64π
			for (int i = 0; i < 3; ++i)
			{
				M.ML[2] = Levels[i];
				Zc[i] = RawCrossings(RawRender(M, N));
			}
			Check(Zc[0] < Zc[1] && Zc[1] < Zc[2],
			      "modulation level ML 4 (pi) < 0 (16 pi) < 6 (64 pi): zero crossings %.0f, %.0f, %.0f", Zc[0], Zc[1], Zc[2]);
		}

		// akumulátor: tišší nosič (TL 20 = -15 dB) saturuje do plného obdélníku
		{
			TRaw R;
			R.TL[0] = 20;
			const float nPlain = Peak(RawRender(R, N));
			R.ACC[0] = 1;
			const std::vector<float> A = RawRender(R, N);
			size_t nRail = 0;
			for (float x : A)
				if (std::fabs(x) > 0.99f)
					++nRail;
			Check(nPlain < 0.2f && nRail > A.size() / 2 && Peak(A) <= 1.0f,
			      "AccOn: TL 20 peak %.3f -> accumulated, %.0f %% of samples at +-8191", nPlain, 100.0 * nRail / A.size());
		}

		// LFO AM (trojúhelník ~5,4 Hz, AMS 3): obálka RMS v oknech 10 ms kolísá
		{
			TRaw R;
			R.TL[0] = 0;
			R.nLfo = 0xD0;
			R.nLfoWave = 3;
			R.nAms = 3;
			const std::vector<float> S = RawRender(R, OPXRate);
			float nMin = 1e9f, nMax = 0;
			for (size_t i = 0; i + OPXRate / 100 <= S.size(); i += OPXRate / 100)
			{
				const float r = MonoRms(std::vector<float>(S.begin() + i, S.begin() + i + OPXRate / 100));
				nMin = std::min(nMin, r);
				nMax = std::max(nMax, r);
			}
			const float nDb = 20.0f * std::log10(nMax / std::max(nMin, 1e-6f));
			Check(nDb > 6.0f, "LFO AM (AMS 3): envelope swing %.1f dB", nDb);
		}

		// úrovně výstupů: L plná, P 13 = ticho; L 2 = -6 dB
		{
			TRaw R;
			R.TL[0] = 0;
			R.nLevels = 0x0D;
			std::vector<float> Right;
			const std::vector<float> Left = RawRender(R, N, &Right);
			R.nLevels = 0x20;
			const float nHalf = MonoRms(RawRender(R, N));
			Check(MonoRms(Left) > 0.5f && Peak(Right) == 0.0f && std::fabs(nHalf / MonoRms(Left) - 0.5f) < 0.02f,
			      "output levels: L 0 rms %.3f, R 13 silent, L 2 = %.3f x", MonoRms(Left), nHalf / MonoRms(Left));
		}
	}

	void TestYmf271Core(const std::string& OutDir)
	{
		printf("== YMF271 MIDI layer\n");
		CFMChipsCore Core(SampleRate);
		const bool bSet = Core.SetChip(CFMChipsCore::YMF271);
		Check(bSet && Core.GetChannelCount() == 12, "YMF271: %u FM voices", Core.GetChannelCount());

		// ladění A2 … A6 po velkých tercích (preset Saw Lead = 6), ±1 %
		Core.ShortMessage(Msg(0xC0, 6));
		Check(std::strcmp(Core.GetPresetName(6), "Saw Lead") == 0, "preset 6 = %s", Core.GetPresetName(6));
		float nWorst = 0;
		for (unsigned n = 45; n <= 93; n += 4)
		{
			Core.ShortMessage(Msg(0x90, static_cast<uint8_t>(n), 110));
			const float nHz = Pitch(Render(Core, 0.4f), SampleRate / 10);
			Core.ShortMessage(Msg(0x80, static_cast<uint8_t>(n)));
			Render(Core, 0.3f);
			const float nExpect = 440.0f * std::exp2((static_cast<float>(n) - 69.0f) / 12.0f);
			const float nOct = nHz > 0 ? std::log2(nHz / nExpect) : 0.0f;
			const float nErr = nHz > 0 ? std::fabs(std::exp2(nOct - std::round(nOct)) - 1.0f) : 1.0f;
			nWorst = std::max(nWorst, nErr);
			if (nErr > 0.01f)
				printf("    note %u: %.2f Hz, expected %.2f Hz\n", n, nHz, nExpect);
		}
		Check(nWorst < 0.01f, "tuning A2..A6 in major thirds: worst error %.3f %%", nWorst * 100);
		Core.ShortMessage(Msg(0xC0, 0));

		// WAV každého patche: arpeggio se stoupající velocity, akord, doznění
		for (unsigned p = 0; p < Core.GetPresetCount(); ++p)
		{
			const char* pName = Core.GetPresetName(p);
			Core.AllSoundOff();
			Core.ShortMessage(Msg(0xC0, static_cast<uint8_t>(p)));
			std::vector<float> S;
			const bool bDrums = HasWord(pName, "Drums");
			const uint8_t Arp[] = {60, 64, 67, 72, 76, 79, 84, 79};
			const uint8_t Kit[] = {36, 42, 38, 42, 36, 36, 38, 46};
			for (unsigned i = 0; i < 8; ++i)
			{
				const uint8_t n = bDrums ? Kit[i] : Arp[i];
				Core.ShortMessage(Msg(0x90, n, static_cast<uint8_t>(70 + 7 * i)));
				Render(Core, 0.15f, S);
				Core.ShortMessage(Msg(0x80, n));
				Render(Core, 0.05f, S);
			}
			const uint8_t Chord[] = {48, 60, 64, 67, 71};
			const uint8_t Hits[] = {36, 38, 42, 49, 45};
			for (unsigned i = 0; i < 5; ++i)
				Core.ShortMessage(Msg(0x90, bDrums ? Hits[i] : Chord[i], 100));
			Render(Core, 1.2f, S);
			for (unsigned i = 0; i < 5; ++i)
				Core.ShortMessage(Msg(0x80, bDrums ? Hits[i] : Chord[i]));
			Render(Core, 0.8f, S);
			Check(AllFinite(S) && Peak(S) > 0.02f && Peak(S) < 1.0f, "patch %2u %-11s WAV, peak %.3f, no NaN", p, pName, Peak(S));
			std::string File = pName;
			for (char& c : File)
				if (!std::isalnum(static_cast<unsigned char>(c)))
					c = '_';
			char Prefix[8];
			snprintf(Prefix, sizeof(Prefix), "%02u_", p);
			WriteWav(OutDir + "/fmchips_YMF271_" + Prefix + File + ".wav", S);
		}

		// knob CC 70 (algoritmus, 16 hodnot, krok 8): OPX Bass alg. 6 → 0 (řetězec S1>S3>S2>S4)
		Core.AllSoundOff();
		Core.ShortMessage(Msg(0xC0, 0));
		auto Play = [&](uint8_t nValue) {
			Core.ShortMessage(Msg(0xB0, 70, nValue));
			Core.ShortMessage(Msg(0x90, 57, 110));
			std::vector<float> S = Render(Core, 0.3f);
			Core.ShortMessage(Msg(0x80, 57));
			Render(Core, 1.0f);
			return S;
		};
		const std::vector<float> Alg6 = Play(64), Alg0 = Play(0);
		Core.ShortMessage(Msg(0xB0, 70, 64));
		const float nZc6 = ZeroCrossings(Alg6), nZc0 = ZeroCrossings(Alg0), nRms6 = Rms(Alg6), nRms0 = Rms(Alg0);
		Check(std::fabs(nZc0 / nZc6 - 1.0f) > 0.1f || std::fabs(nRms0 / nRms6 - 1.0f) > 0.2f,
		      "CC 70 algorithm 6 -> 0: zero crossings %.0f -> %.0f /s, rms %.3f -> %.3f", nZc6, nZc0, nRms6, nRms0);

		// plná polyfonie: 12 hlasů (Strings s vibratem LFO), pak + bicí (kradou hlasy) – zátěž
		Core.ShortMessage(Msg(0xC0, 5));
		const uint8_t Notes[12] = {36, 43, 48, 52, 55, 60, 64, 67, 72, 76, 79, 84};
		for (uint8_t n : Notes)
			Core.ShortMessage(Msg(0x90, n, 100));
		Check(Core.GetActiveChannels() == 12, "12 voices sounding (%u)", Core.GetActiveChannels());
		double nBest = 1e9;
		std::vector<float> Full;
		for (unsigned r = 0; r < 3; ++r)
		{
			double nMicros = 0;
			Full = Render(Core, 1.0f, &nMicros);
			nBest = std::min(nBest, nMicros / 1000.0);
		}
		Check(AllFinite(Full) && Peak(Full) < 1.0f, "12-voice chord: peak %.3f, no NaN", Peak(Full));
		printf("  load: %.2f ms CPU per 1 s of 48 kHz output, 12 voices x 4 slots (best of 3)\n", nBest);
		Core.ShortMessage(Msg(0x99, 36, 127));
		Core.ShortMessage(Msg(0x99, 42, 127));
		double nMicros = 0;
		Full = Render(Core, 1.0f, &nMicros);
		Check(AllFinite(Full) && Peak(Full) < 1.0f, "12 voices + drums (voice stealing): peak %.3f, %.2f ms CPU", Peak(Full),
		      nMicros / 1000.0);
		Core.AllSoundOff();
	}
}

int main(int argc, char** argv)
{
	const std::string OutDir = argc > 1 ? argv[1] : ".";

	CFMChipsCore Core(SampleRate);
	Check(CFMChipsCore::FindChip("ym2413") == CFMChipsCore::YM2413 && CFMChipsCore::FindChip("ym2610") == CFMChipsCore::YM2610 &&
	          CFMChipsCore::FindChip("ym3526") == CFMChipsCore::YM3526 && CFMChipsCore::FindChip("xyz") < 0 &&
		          CFMChipsCore::FindChip("ymf271") == CFMChipsCore::YMF271,
	      "FindChip");

	double nWorstMs = 0;
	for (unsigned nChip = 0; nChip < CFMChipsCore::ChipCount; ++nChip)
		TestChip(Core, nChip, OutDir);

	// rytmus YM2608 až po testu bez ROM (vlastní instance jádra, benchmark zůstane bez ROM)
	{
		CFMChipsCore RhythmCore(SampleRate);
		TestRhythmRom(RhythmCore, OutDir, argc > 2 ? argv[2] : "/src/archive/roms/fmchips/ym2608_adpcm_rom.bin");
	}
	TestYM2610Adpcm(OutDir, argc > 2 ? argv[2] : "/src/archive/roms/fmchips/ym2608_adpcm_rom.bin", argc > 3 ? argv[3] : "");
	TestYmf271Chip();
	TestYmf271Core(OutDir);

	// Zátěž: všechny kanály drží akord (preset 0), nejlepší ze 3 běhů po 1 s
	printf("== load benchmark (all channels sounding, best of 3 x 1 s)\n");
	for (unsigned nChip = 0; nChip < CFMChipsCore::ChipCount; ++nChip)
	{
		Core.SetChip(nChip);
		const uint8_t Notes[] = {48, 55, 60, 64, 67, 72, 76, 79};
		for (uint8_t n : Notes)
			Core.ShortMessage(Msg(0x90, n, 100));
		double nBest = 1e9;
		for (unsigned r = 0; r < 3; ++r)
		{
			double nMicros = 0;
			Render(Core, 1.0f, &nMicros);
			nBest = std::min(nBest, nMicros / 1000.0);
		}
		printf("  %-7s %.2f ms CPU per 1 s of 48 kHz output\n", CFMChipsCore::GetChipName(nChip), nBest);
		nWorstMs = std::max(nWorstMs, nBest);
		Core.AllSoundOff();
	}

	printf("worst load: %.2f ms CPU per 1 s\n", nWorstMs);
	printf("%s (%d failures)\n", nFailures ? "FAILED" : "ALL OK", nFailures);
	return nFailures ? 1 : 0;
}
