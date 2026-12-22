//
// prophetvs_wav_test.cpp
//
// Host test enginu Prophet VS (CProphetVSCore + PicoFaceVS) bez Circle:
//   1. ladění (program se čtyřmi sinusy, A4 = 440 Hz, C4, transpozice coarse)
//   2. všechny vlastní programy: akord, špička a RMS, ticho po note off
//   3. přepínání presetů, názvy, program change
//   4. knoby (CC 74 cutoff mění jas, CC 16 joystick mění barvu)
//   5. SysEx: banka 100 programů, jeden program, uživatelské vlny
//   6. zátěž: 8 hlasů nejnáročnějšího programu
// WAVy do <out>: prophetvs_presets.wav, prophetvs_joystick.wav, prophetvs_userwave.wav
//
// This file is part of ACRSynth (mt32-pi fork), GPLv3+.
//

#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#include "provs/engine.h"
#include "provs/fw_tables.h"
#include "synth/prophetvs/prophetvscore.h"

using provs::Engine;

namespace
{
	constexpr unsigned Rate = 48000;
	int g_nFailures = 0;

	#define CHECK(cond, ...)                                       \
		do                                                         \
		{                                                          \
			if (cond)                                              \
				printf("  ok    ");                                \
			else                                                   \
			{                                                      \
				printf("  FAIL  ");                                \
				++g_nFailures;                                     \
			}                                                      \
			printf(__VA_ARGS__);                                   \
			printf("\n");                                          \
		} while (0)

	uint32_t Note(uint8_t nNote, uint8_t nVel) { return 0x90 | (nNote << 8) | (nVel << 16); }
	uint32_t NoteOff(uint8_t nNote) { return 0x80 | (nNote << 8); }
	uint32_t CC(uint8_t nCC, uint8_t nValue) { return 0xB0 | (nCC << 8) | (nValue << 16); }

	std::vector<float> Render(CProphetVSCore& Core, float nSeconds)
	{
		std::vector<float> Buffer(static_cast<size_t>(nSeconds * Rate) * 2);
		// Render(L, R) po blocích 100 vzorků (jiná délka než blok jádra 64)
		float Left[100], Right[100];
		for (size_t nPos = 0; nPos < Buffer.size() / 2; nPos += 100)
		{
			const size_t n = std::min<size_t>(100, Buffer.size() / 2 - nPos);
			Core.Render(Left, Right, n);
			for (size_t i = 0; i < n; ++i)
			{
				Buffer[(nPos + i) * 2] = Left[i];
				Buffer[(nPos + i) * 2 + 1] = Right[i];
			}
		}
		return Buffer;
	}

	float Peak(const std::vector<float>& B, size_t nFrom = 0)
	{
		float n = 0.0f;
		for (size_t i = nFrom; i < B.size(); ++i)
			n = std::max(n, std::fabs(B[i]));
		return n;
	}

	float Rms(const std::vector<float>& B)
	{
		double n = 0.0;
		for (float v : B)
			n += double(v) * v;
		return B.empty() ? 0.0f : float(std::sqrt(n / B.size()));
	}

	// Frekvence levého kanálu z průchodů nulou (s lineární interpolací)
	double Frequency(const std::vector<float>& B, size_t nSkipFrames)
	{
		double nFirst = -1.0, nLast = 0.0;
		int nCount = 0;
		for (size_t i = nSkipFrames + 1; i < B.size() / 2; ++i)
		{
			const float a = B[(i - 1) * 2], b = B[i * 2];
			if (a < 0.0f && b >= 0.0f)
			{
				const double t = (i - 1) + a / double(a - b);
				if (nFirst < 0.0)
					nFirst = t;
				else
					++nCount;
				nLast = t;
			}
		}
		return nCount > 0 ? Rate * nCount / (nLast - nFirst) : 0.0;
	}

	// Jas: podíl energie první diference (strmost) proti signálu
	float Brightness(const std::vector<float>& B)
	{
		double e = 0.0, d = 0.0;
		for (size_t i = 2; i < B.size(); i += 2)
		{
			e += double(B[i]) * B[i];
			const double x = B[i] - B[i - 2];
			d += x * x;
		}
		return e > 0.0 ? float(std::sqrt(d / e)) : 0.0f;
	}

	void Append(std::vector<float>& Out, const std::vector<float>& B) { Out.insert(Out.end(), B.begin(), B.end()); }

	bool WriteWav(const std::string& Path, const std::vector<float>& B)
	{
		FILE* f = fopen(Path.c_str(), "wb");
		if (!f)
			return false;
		const uint32_t nData = static_cast<uint32_t>(B.size() * 2);
		auto U32 = [&](uint32_t v) { fwrite(&v, 4, 1, f); };
		auto U16 = [&](uint16_t v) { fwrite(&v, 2, 1, f); };
		fwrite("RIFF", 1, 4, f); U32(36 + nData); fwrite("WAVEfmt ", 1, 8, f);
		U32(16); U16(1); U16(2); U32(Rate); U32(Rate * 4); U16(4); U16(16);
		fwrite("data", 1, 4, f); U32(nData);
		for (float v : B)
		{
			const float c = v > 1.0f ? 1.0f : (v < -1.0f ? -1.0f : v);
			U16(static_cast<uint16_t>(static_cast<int16_t>(c * 32767.0f)));
		}
		fclose(f);
		return true;
	}

	// Program z init programu enginu s jinými poli
	void InitFields(uint8_t* pFields) { memcpy(pFields, provs::kInitProgram, Engine::kVsFields); }

	std::vector<uint8_t> ProgramDump(const uint8_t* pFields, int nSlot)
	{
		std::vector<uint8_t> D(Engine::kVsDumpBytes);
		Engine::dumpVsProgram(pFields, nSlot, D.data());
		return D;
	}

	float PlayAndRelease(CProphetVSCore& Core, std::vector<float>* pDemo, float& nTailPeak, float& nRms, double& nReleaseSeconds)
	{
		const uint8_t Chord[] = {48, 60, 64, 67};
		for (uint8_t n : Chord)
			Core.ShortMessage(Note(n, 100));
		std::vector<float> Hold = Render(Core, 2.0f);
		for (uint8_t n : Chord)
			Core.ShortMessage(NoteOff(n));
		std::vector<float> Release;
		nReleaseSeconds = 0.0;
		while (nReleaseSeconds < 10.0 && Core.GetActiveVoices())
		{
			Append(Release, Render(Core, 0.1f));
			nReleaseSeconds += 0.1;
		}
		// Ještě 0,2 s po uvolnění všech hlasů (chorus doznívá)
		std::vector<float> Tail = Render(Core, 0.2f);
		nTailPeak = Peak(Tail, Tail.size() / 2);
		nRms = Rms(Hold);
		if (pDemo)
		{
			Append(*pDemo, Hold);
			std::vector<float> R = Release;
			R.resize(std::min<size_t>(R.size(), Rate * 2 * 1), 0.0f);   // max 1 s doznění do dema
			Append(*pDemo, R);
		}
		return Peak(Hold);
	}
}

int main(int argc, char** argv)
{
	const std::string Out = argc > 1 ? argv[1] : ".";
	CProphetVSCore Core;
	if (const char* pError = Core.Initialize(Rate))
	{
		printf("FAIL Initialize: %s\n", pError);
		return 1;
	}

	// --- 3. presety ---------------------------------------------------------
	printf("Presets\n");
	const unsigned nFactory = CProphetVSCore::GetFactoryCount();
	CHECK(Core.GetPresetCount() == nFactory && nFactory == 16, "factory bank has %u programs", Core.GetPresetCount());
	char Name[32];
	bool bNames = true;
	for (unsigned i = 0; i < Core.GetPresetCount(); ++i)
	{
		Core.GetPresetName(i, Name, sizeof(Name));
		printf("        %s\n", Name);
		bNames &= strlen(Name) > 3;
	}
	CHECK(bNames, "all programs have names");
	Core.ProgramChange(5);
	CHECK(Core.GetPreset() == 5, "program change selects program 5");
	Core.ShortMessage(0xC0 | (99 << 8));
	CHECK(Core.GetPreset() == 5, "program change beyond the bank is ignored");

	// --- 1. ladění ----------------------------------------------------------
	printf("Tuning\n");
	{
		uint8_t F[Engine::kVsFields];
		InitFields(F);
		F[1] = F[2] = F[3] = 32;   // čtyři sinusy
		const std::vector<uint8_t> D = ProgramDump(F, 15);
		Core.SysEx(D.data(), D.size());
		Core.SelectPreset(15);
		const struct { uint8_t nNote; double nHz; } Tests[] = {{69, 440.0}, {60, 261.6256}, {81, 880.0}, {33, 55.0}};
		for (const auto& T : Tests)
		{
			Core.ShortMessage(Note(T.nNote, 100));
			const std::vector<float> B = Render(Core, 1.0f);
			Core.ShortMessage(NoteOff(T.nNote));
			Render(Core, 0.3f);
			const double nHz = Frequency(B, Rate / 10);
			const double nCents = 1200.0 * std::log2(nHz / T.nHz);
			CHECK(std::fabs(nCents) < 1.0, "note %u: %.2f Hz (expected %.2f, %+.2f cents)", T.nNote, nHz, T.nHz, nCents);
		}
		// Coarse +12 na všech oscilátorech = o oktávu výš
		F[4] = F[5] = F[6] = F[7] = 12;
		const std::vector<uint8_t> D2 = ProgramDump(F, 15);
		Core.SysEx(D2.data(), D2.size());
		Core.ShortMessage(Note(57, 100));
		const std::vector<float> B = Render(Core, 1.0f);
		Core.ShortMessage(NoteOff(57));
		Render(Core, 0.3f);
		const double nHz = Frequency(B, Rate / 10);
		CHECK(std::fabs(1200.0 * std::log2(nHz / 440.0)) < 1.0, "note 57 + coarse 12: %.2f Hz", nHz);
		// Sinus na A4, úroveň jednoho hlasu
		Core.LoadFactory();
	}

	// --- 2. úrovně a ticho ---------------------------------------------------
	printf("Levels (chord 48/60/64/67, velocity 100, before the wrapper)\n");
	std::vector<float> Demo;
	float nMaxPeak = 0.0f;
	for (unsigned i = 0; i < nFactory; ++i)
	{
		Core.SelectPreset(i);
		Core.GetPresetName(i, Name, sizeof(Name));
		float nTail = 0.0f, nRms = 0.0f;
		double nRelease = 0.0;
		const float nPeak = PlayAndRelease(Core, &Demo, nTail, nRms, nRelease);
		nMaxPeak = std::max(nMaxPeak, nPeak);
		CHECK(nPeak > 0.05f && nPeak < 1.0f, "%-12s peak %.3f (%5.1f dBFS), RMS %5.1f dBFS", Name, nPeak,
		      20.0 * std::log10(nPeak), 20.0 * std::log10(nRms + 1e-9));
		CHECK(Core.GetActiveVoices() == 0 && nTail < 1e-4f, "%-12s silent %.1f s after note off (tail %.1e)", Name, nRelease, nTail);
	}
	printf("        max peak %.3f\n", nMaxPeak);
	CHECK(WriteWav(Out + "/prophetvs_presets.wav", Demo), "prophetvs_presets.wav");

	// --- 4. knoby -------------------------------------------------------------
	printf("Knobs\n");
	{
		Core.SelectPreset(3);   // SYNBASS
		auto Measure = [&](uint8_t nCutoff) {
			Core.ShortMessage(CC(74, nCutoff));
			Core.ShortMessage(Note(48, 100));
			const std::vector<float> B = Render(Core, 0.5f);
			Core.ShortMessage(NoteOff(48));
			Render(Core, 1.0f);
			return Brightness(B);
		};
		const float nDark = Measure(10), nMid = Measure(64), nBright = Measure(120);
		CHECK(nDark < nMid && nMid < nBright, "CC 74 cutoff: brightness %.3f < %.3f < %.3f", nDark, nMid, nBright);
		Core.SelectPreset(3);   // knoby zpět na 64
		const float nAfter = Measure(64);
		CHECK(std::fabs(nAfter - nMid) < 0.02f, "preset change resets the knobs (%.3f vs %.3f)", nAfter, nMid);

		// Joystick: GLASS (A = sinus vlevo, C = jasné vlny vpravo)
		std::vector<float> Joy;
		Core.SelectPreset(2);
		float nLeft = 0.0f, nRight = 0.0f;
		for (int x : {0, 127})
		{
			Core.ShortMessage(CC(16, static_cast<uint8_t>(x)));
			Core.ShortMessage(Note(60, 100));
			const std::vector<float> B = Render(Core, 1.0f);
			Core.ShortMessage(NoteOff(60));
			Append(Joy, B);
			Append(Joy, Render(Core, 1.0f));
			(x ? nRight : nLeft) = Brightness(B);
		}
		CHECK(nLeft < nRight, "CC 16 joystick: brightness left %.3f < right %.3f", nLeft, nRight);
		CHECK(std::fabs(Core.GetJoystickX() - 1.0f) < 1e-6f, "joystick X reads back as +1");
		Core.ShortMessage(CC(121, 0));
		CHECK(Core.GetJoystickX() == 0.0f, "CC 121 centers the joystick");
		CHECK(WriteWav(Out + "/prophetvs_joystick.wav", Joy), "prophetvs_joystick.wav");
	}

	// --- 5. SysEx ---------------------------------------------------------------
	printf("SysEx\n");
	{
		// Banka 100 programů: 0-15 vlastní, ostatní s cutoff = číslo
		std::vector<uint8_t> Bank = {0xF0, 0x01, 0x0A, 0x64};
		uint8_t F[Engine::kVsFields];
		for (int p = 0; p < 100; ++p)
		{
			memcpy(F, Engine::vsProgram(p % 16), sizeof(F));
			F[12] = static_cast<uint8_t>(p);
			F[78] = static_cast<uint8_t>(p / 10);        // název "AJ...": znaková sada A-Z
			F[79] = static_cast<uint8_t>(p % 10);
			uint8_t Nib[2 * Engine::kVsProgramBytes];
			Engine::dumpVsNibbles(F, Nib);
			Bank.insert(Bank.end(), Nib, Nib + sizeof(Nib));
		}
		Bank.push_back(0xF7);
		CHECK(Bank.size() == 16405, "bank dump is %u bytes", static_cast<unsigned>(Bank.size()));
		CHECK(Core.LoadBank(Bank.data(), Bank.size()) == nullptr && Core.GetPresetCount() == 100, "bank file loads 100 programs");
		Core.GetPresetName(37, Name, sizeof(Name));
		CHECK(!strncmp(Name, "37 DH", 5), "program 37 is named '%s'", Name);
		CHECK(Engine::vsProgram(37)[12] == 37, "program 37 has cutoff 37");

		const uint8_t Junk[] = {0xF0, 0x43, 0x00, 0x09, 0xF7};
		const char* pError = Core.LoadBank(Junk, sizeof(Junk));
		CHECK(pError && Core.GetPresetCount() == nFactory, "file without VS programs: '%s', factory bank back", pError ? pError : "-");

		// Jeden program přes MIDI do slotu 3 aktuální banky
		memcpy(F, Engine::vsProgram(0), sizeof(F));
		F[78] = 25; F[79] = 25;   // "ZZ"
		const std::vector<uint8_t> D = ProgramDump(F, 3);
		Core.SysEx(D.data(), D.size());
		Core.GetPresetName(3, Name, sizeof(Name));
		CHECK(!strncmp(Name, "03 ZZ", 5), "single program dump into slot 3: '%s'", Name);

		// Uživatelské vlny: vlna 0 = obdélník; program s vlnou 0 je bez nich ticho
		uint8_t P[Engine::kVsFields];
		InitFields(P);
		P[0] = P[1] = P[2] = P[3] = 0;
		const std::vector<uint8_t> D0 = ProgramDump(P, 15);
		Core.SysEx(D0.data(), D0.size());
		Core.SelectPreset(15);
		Core.ShortMessage(Note(60, 100));
		const float nSilent = Peak(Render(Core, 0.5f));
		Core.ShortMessage(NoteOff(60));
		Render(Core, 0.5f);
		CHECK(nSilent < 1e-4f, "user wave 0 not loaded: silence (%.1e)", nSilent);

		std::vector<uint8_t> Waves = {0xF0, 0x01, 0x0A, 0x7F};
		for (int w = 0; w < Engine::kUserWaves; ++w)
		{
			int16_t S[Engine::kWaveSamples];
			for (int n = 0; n < Engine::kWaveSamples; ++n)
				S[n] = w == 0 ? static_cast<int16_t>(n < 64 ? 1500 : -1500) : 0;
			uint8_t Record[Engine::kWaveRecordBytes];
			Engine::packWave(S, Record);
			for (uint8_t b : Record)
			{
				Waves.push_back(b >> 4);
				Waves.push_back(b & 15);
			}
		}
		Waves.push_back(0xF7);
		Core.SysEx(Waves.data(), Waves.size());
		CHECK(Engine::userWaveMask() == 1u, "wave dump sets user wave 0 (mask %08X)", Engine::userWaveMask());
		Core.ShortMessage(Note(60, 100));
		const std::vector<float> B = Render(Core, 1.0f);
		Core.ShortMessage(NoteOff(60));
		Render(Core, 0.5f);
		const double nHz = Frequency(B, Rate / 10);
		CHECK(Peak(B) > 0.05f && std::fabs(1200.0 * std::log2(nHz / 261.6256)) < 5.0, "user wave 0 plays: peak %.3f, %.1f Hz",
		      Peak(B), nHz);
		CHECK(WriteWav(Out + "/prophetvs_userwave.wav", B), "prophetvs_userwave.wav");
		Core.LoadFactory();
		CHECK(Engine::userWaveMask() == 0u, "factory bank clears the user waves");
	}

	// --- 6. zátěž -----------------------------------------------------------------
	printf("Load (8 voices, %u Hz)\n", Rate);
	{
		double nWorst = 0.0;
		for (unsigned p = 0; p < nFactory; ++p)
		{
			Core.SelectPreset(p);
			for (int n = 0; n < 8; ++n)
				Core.ShortMessage(Note(static_cast<uint8_t>(48 + n * 3), 100));
			Render(Core, 0.1f);
			const auto t0 = std::chrono::steady_clock::now();
			Render(Core, 5.0f);
			const double nSec = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
			const double nPercent = 100.0 * nSec / 5.0;
			Core.GetPresetName(p, Name, sizeof(Name));
			printf("        %-12s %u voices  %5.2f %% of real time\n", Name, Core.GetActiveVoices(), nPercent);
			nWorst = std::max(nWorst, nPercent);
			Core.ShortMessage(CC(123, 0));
			Core.AllSoundOff();
			Render(Core, 3.0f);
		}
		printf("        worst %.2f %% on this PC\n", nWorst);
		CHECK(nWorst < 20.0, "worst program below 20 %% of real time on the host");
	}

	printf(g_nFailures ? "FAILED (%d)\n" : "ALL OK\n", g_nFailures);
	return g_nFailures ? 1 : 0;
}
