//
// granular_test.cpp
//
// ACRSynth: host test jádra enginu Granular (CGranularCore + bloky Beads) a loaderu
// WAV – bez Circle, v kontejneru mt32pi-build (tests/granular/build_granular_test.sh).
//
//   granular_test <out dir>
//
// - vyrobí testovací WAV (sinus A4 mono 16 bit 44,1 kHz se smpl = 69, akord stereo
//   24 bit 48 kHz, šum float 32 bit 22,05 kHz) do <out dir>/win/granular/ – stejné
//   soubory použije Windows selftest – a načte je loaderem (formát, kořen, délka)
// - chybné soubory: ne-WAV, 12 bitů, prázdná data -> chyba, ne pád
// - každá varianta (3 generované zdroje, vlny Beads, 3 WAV) × každý preset: akord
//   zní (RMS), bez NaN, špička <= 1,1, po uvolnění ticho
// - ladění: "Dry source" se sinem A4 (smpl 69), nota A5 -> 880 Hz; zrna (wet,
//   freeze) nota A5 -> 880 Hz; pitch bend +2 půltóny
// - velocity 40 tišší než 120, sustain drží, CC 69 freeze, CC 120 ticho
// - zátěž: µs na 1 s výstupu (4 hlasy, nejhustší presety) a srovnání s Clouds
// - demo <out dir>/granular_demo.wav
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

#include "synth/granular/granularcore.h"
#include "synth/granular/granularwav.h"

double CloudsBenchMicros(float nSeconds, float nDensity, float& nRms);

namespace
{
	constexpr unsigned SampleRate = CGranularCore::SampleRate;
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

	// ---- Zápis WAV ----
	void Put16(std::vector<uint8_t>& B, unsigned n) { B.push_back(n & 0xFF); B.push_back((n >> 8) & 0xFF); }
	void Put32(std::vector<uint8_t>& B, uint32_t n) { for (int i = 0; i < 4; ++i) B.push_back((n >> (8 * i)) & 0xFF); }
	void PutTag(std::vector<uint8_t>& B, const char* p) { B.insert(B.end(), p, p + 4); }

	// nFormat 1 = PCM, 3 = float; S = prokládané vzorky -1..1
	std::vector<uint8_t> MakeWav(const std::vector<float>& S, unsigned nChannels, unsigned nRate, unsigned nBits,
	                             unsigned nFormat, int nRootNote)
	{
		std::vector<uint8_t> Data;
		for (float x : S)
		{
			x = std::max(-1.0f, std::min(x, 1.0f));
			if (nFormat == 3)
			{
				uint32_t n;
				std::memcpy(&n, &x, 4);
				Put32(Data, n);
			}
			else if (nBits == 16)
				Put16(Data, static_cast<uint16_t>(static_cast<int16_t>(x * 32767.0f)));
			else if (nBits == 24)
			{
				const int32_t n = static_cast<int32_t>(x * 8388607.0f);
				Data.push_back(n & 0xFF);
				Data.push_back((n >> 8) & 0xFF);
				Data.push_back((n >> 16) & 0xFF);
			}
		}
		std::vector<uint8_t> B;
		PutTag(B, "RIFF");
		Put32(B, 0);
		PutTag(B, "WAVE");
		PutTag(B, "fmt ");
		Put32(B, 16);
		Put16(B, nFormat);
		Put16(B, nChannels);
		Put32(B, nRate);
		Put32(B, nRate * nChannels * nBits / 8);
		Put16(B, nChannels * nBits / 8);
		Put16(B, nBits);
		if (nRootNote >= 0)
		{
			PutTag(B, "smpl");
			Put32(B, 36);
			for (int i = 0; i < 9; ++i)
				Put32(B, i == 3 ? static_cast<uint32_t>(nRootNote) : 0);
		}
		PutTag(B, "data");
		Put32(B, static_cast<uint32_t>(Data.size()));
		B.insert(B.end(), Data.begin(), Data.end());
		const uint32_t nRiff = static_cast<uint32_t>(B.size() - 8);
		std::memcpy(&B[4], &nRiff, 4);
		return B;
	}

	bool WriteFile(const std::string& Path, const std::vector<uint8_t>& B)
	{
		FILE* f = fopen(Path.c_str(), "wb");
		if (!f)
			return false;
		const bool bOK = fwrite(B.data(), 1, B.size(), f) == B.size();
		fclose(f);
		return bOK;
	}

	void WriteOutputWav(const std::string& Path, const std::vector<float>& S)
	{
		std::vector<uint8_t> B = MakeWav(S, 2, SampleRate, 16, 1, -1);
		WriteFile(Path, B);
	}

	class CMemoryReader : public CGranularReader
	{
	public:
		explicit CMemoryReader(const std::vector<uint8_t>& Data) : m_Data(Data) {}
		uint64_t GetSize() const override { return m_Data.size(); }
		bool Read(uint64_t nOffset, void* pBuffer, size_t nSize) override
		{
			if (nOffset + nSize > m_Data.size())
				return false;
			std::memcpy(pBuffer, &m_Data[nOffset], nSize);
			return true;
		}

	private:
		const std::vector<uint8_t>& m_Data;
	};

	// ---- Analýza ----
	void Render(CGranularCore& Core, float nSeconds, std::vector<float>& Out, double* pMicros = nullptr)
	{
		const size_t nFrames = static_cast<size_t>(nSeconds * SampleRate);
		const size_t nStart = Out.size();
		Out.resize(nStart + nFrames * 2);
		const auto Start = std::chrono::steady_clock::now();
		for (size_t i = 0; i < nFrames; i += 256) // bloky 256 jako mt32-pi
			Core.Render(&Out[nStart + i * 2], std::min<size_t>(256, nFrames - i));
		if (pMicros)
			*pMicros = std::chrono::duration<double, std::micro>(std::chrono::steady_clock::now() - Start).count();
	}

	std::vector<float> Render(CGranularCore& Core, float nSeconds, double* pMicros = nullptr)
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
			nPeak = std::isfinite(x) ? std::max(nPeak, std::fabs(x)) : 1.0e9f;
		return nPeak;
	}

	// Základní kmitočet autokorelací (mono, od nFrom, 0,2 s), hledání 60–2000 Hz
	float Pitch(const std::vector<float>& S, size_t nFrom)
	{
		const size_t nLen = SampleRate / 5, nMaxLag = SampleRate / 60, nMinLag = SampleRate / 2000;
		if (S.size() < (nFrom + nLen + nMaxLag) * 2)
			return 0.0f;
		std::vector<float> M(nLen + nMaxLag);
		for (size_t i = 0; i < M.size(); ++i)
			M[i] = S[(nFrom + i) * 2] + S[(nFrom + i) * 2 + 1];
		std::vector<double> R(nMaxLag + 1);
		for (size_t nLag = nMinLag; nLag <= nMaxLag; ++nLag)
		{
			double nSum = 0;
			for (size_t i = 0; i < nLen; ++i)
				nSum += M[i] * M[i + nLag];
			R[nLag] = nSum;
		}
		const double nMax = *std::max_element(R.begin() + nMinLag, R.end());
		// první lokální maximum nad 85 % globálního (nejkratší perioda)
		for (size_t nLag = nMinLag + 1; nLag < nMaxLag; ++nLag)
			if (R[nLag] > 0.85 * nMax && R[nLag] >= R[nLag - 1] && R[nLag] >= R[nLag + 1])
			{
				const double a = R[nLag - 1], b = R[nLag], c = R[nLag + 1];
				const double d = (a - c) / (2.0 * (a - 2.0 * b + c));
				return static_cast<float>(SampleRate / (nLag + d));
			}
		return 0.0f;
	}

	struct TVariant
	{
		std::string Name;
		int nBuiltin; // -1 = WAV
		std::vector<int16_t> Frames;
		unsigned nRoot;
	};

	void SelectVariant(CGranularCore& Core, const TVariant& V)
	{
		if (V.nBuiltin >= 0 && CGranularCore::IsBuiltinWavetable(V.nBuiltin))
			Core.SetWavetableSource();
		else
		{
			std::vector<int16_t> Copy = V.Frames;
			Core.SetBufferSource(Copy, V.nRoot);
		}
	}

	void Chord(CGranularCore& Core, uint8_t nVelocity = 100)
	{
		for (uint8_t n : {60, 64, 67, 71})
			Core.ShortMessage(Msg(0x90, n, nVelocity));
	}

	void ChordOff(CGranularCore& Core)
	{
		for (uint8_t n : {60, 64, 67, 71})
			Core.ShortMessage(Msg(0x80, n, 0));
	}
}

int main(int argc, char** argv)
{
	const std::string OutDir = argc > 1 ? argv[1] : ".";
	const std::string WavDir = OutDir + "/win/granular";

	printf("== WAV loader\n");
	std::vector<std::vector<uint8_t>> Files;
	std::vector<std::string> FileNames = {"test_sine_a4.wav", "test_chord.wav", "test_noise.wav"};
	{
		// Sinus A4 mono 16 bit 44,1 kHz, 2 s, smpl unity = 69
		std::vector<float> S(44100 * 2);
		for (size_t i = 0; i < S.size(); ++i)
			S[i] = 0.5f * std::sin(6.2831853f * 440.0f * i / 44100.0f);
		Files.push_back(MakeWav(S, 1, 44100, 16, 1, 69));

		// Akord C dur (C4 E4 G4) stereo 24 bit 48 kHz, 3 s, bez smpl (kořen 60)
		std::vector<float> C(48000 * 3 * 2);
		for (size_t i = 0; i < C.size() / 2; ++i)
		{
			const float t = static_cast<float>(i) / 48000.0f;
			const float a = std::sin(6.2831853f * 261.63f * t), b = std::sin(6.2831853f * 329.63f * t),
			            c = std::sin(6.2831853f * 392.0f * t);
			C[i * 2] = 0.3f * (a + 0.7f * b);
			C[i * 2 + 1] = 0.3f * (a + 0.7f * c);
		}
		Files.push_back(MakeWav(C, 2, 48000, 24, 1, -1));

		// Šum float 32 bit 22,05 kHz stereo, 12 s (delší než limit 10 s -> zkrácen)
		std::vector<float> N(22050 * 12 * 2);
		uint32_t nState = 1;
		for (float& x : N)
		{
			nState = nState * 1664525u + 1013904223u;
			x = 0.2f * (static_cast<int32_t>(nState) / 2147483648.0f);
		}
		Files.push_back(MakeWav(N, 2, 22050, 32, 3, 60));
	}

	const unsigned ExpectedRoot[] = {69, 60, 60};
	const unsigned ExpectedRate[] = {44100, 48000, 22050};
	std::vector<TVariant> Variants;
	for (unsigned i = 0; i < CGranularCore::BuiltinCount; ++i)
	{
		TVariant V{CGranularCore::GetBuiltinName(i), static_cast<int>(i), {}, 48};
		if (!CGranularCore::IsBuiltinWavetable(i))
		{
			const bool bOK = CGranularCore::GenerateBuiltin(i, V.Frames, V.nRoot);
			Check(bOK && V.Frames.size() == 4 * SampleRate * 2, "builtin %s generated (%zu frames, root %u)", V.Name.c_str(),
			      V.Frames.size() / 2, V.nRoot);
		}
		Variants.push_back(V);
	}
	for (size_t f = 0; f < Files.size(); ++f)
	{
		Check(WriteFile(WavDir + "/" + FileNames[f], Files[f]), "write %s/%s", WavDir.c_str(), FileNames[f].c_str());
		CMemoryReader Reader(Files[f]);
		TVariant V{FileNames[f], -1, {}, 60};
		TGranularWavInfo Info;
		const char* pError = nullptr;
		const bool bOK = GranularLoadWav(Reader, CGranularCore::MaxSourceFrames, V.Frames, Info, pError);
		V.nRoot = Info.nRootNote;
		const size_t nExpected = f == 2 ? CGranularCore::MaxSourceFrames : f == 0 ? 2 * SampleRate : 3 * SampleRate;
		const long nDiff = static_cast<long>(V.Frames.size() / 2) - static_cast<long>(nExpected);
		Check(bOK && Info.nRootNote == ExpectedRoot[f] && Info.nSampleRate == ExpectedRate[f] && std::labs(nDiff) <= 2 &&
		          Info.bTruncated == (f == 2),
		      "load %s: %u Hz %u ch %u bit root %u, %zu frames at 48 kHz%s", FileNames[f].c_str(), Info.nSampleRate,
		      Info.nChannels, Info.nBits, Info.nRootNote, V.Frames.size() / 2, Info.bTruncated ? " (truncated)" : "");
		int16_t nMax = 0;
		for (int16_t x : V.Frames)
			nMax = std::max<int16_t>(nMax, static_cast<int16_t>(std::abs(x)));
		Check(nMax > 28000 && nMax < 29500, "%s normalized to -1 dB (peak %d)", FileNames[f].c_str(), nMax);
		Variants.push_back(V);
	}
	{
		std::vector<uint8_t> Bad = {'J', 'U', 'N', 'K', 0, 0, 0, 0, 'W', 'A', 'V', 'E', 0, 0};
		std::vector<int16_t> Frames;
		TGranularWavInfo Info;
		const char* pError = nullptr;
		CMemoryReader R1(Bad);
		Check(!GranularLoadWav(R1, 1000, Frames, Info, pError) && pError, "not a WAV -> error (%s)", pError ? pError : "-");
		std::vector<uint8_t> B12 = MakeWav(std::vector<float>(100), 1, 48000, 16, 1, -1);
		B12[34] = 12; // bitů na vzorek
		CMemoryReader R2(B12);
		pError = nullptr;
		Check(!GranularLoadWav(R2, 1000, Frames, Info, pError) && pError, "12 bit -> error (%s)", pError ? pError : "-");
		std::vector<uint8_t> Empty = MakeWav(std::vector<float>(), 1, 48000, 16, 1, -1);
		CMemoryReader R3(Empty);
		pError = nullptr;
		Check(!GranularLoadWav(R3, 1000, Frames, Info, pError) && pError, "empty data -> error (%s)", pError ? pError : "-");
	}

	CGranularCore Core;
	Check(Core.Initialize(CGranularCore::MaxVoices), "initialize %u voices", CGranularCore::MaxVoices);
	{
		std::vector<float> S = Render(Core, 0.2f);
		Check(Peak(S) < 1.0e-6f, "silence at start (peak %g)", Peak(S));
	}

	printf("== variants x presets\n");
	for (const TVariant& V : Variants)
	{
		SelectVariant(Core, V);
		for (unsigned p = 0; p < CGranularCore::PresetCount; ++p)
		{
			Core.SetPreset(p);
			const CGranularCore::TPreset& Pr = CGranularCore::Presets[p];
			Chord(Core);
			std::vector<float> S = Render(Core, 1.5f);
			const float nRms = Rms(S, SampleRate / 2), nPeak = Peak(S);
			ChordOff(Core);
			std::vector<float> T = Render(Core, Pr.nRelease + 0.5f);
			// dozvuk reverbu: posledních 0,1 s po konci uvolnění + 4 s
			Render(Core, 4.0f, T);
			const float nTail = Rms(std::vector<float>(T.end() - SampleRate / 5, T.end()));
			// limiter Beads má náběh (krátký překmit nad 0,9); zbytek srovná soft limiter wrapperu
			Check(nRms > 0.02f && nPeak <= 1.1f && nTail < 1.0e-3f && Core.GetActiveVoices() == 0,
			      "%-16s %-11s RMS %.3f peak %.3f tail %.5f", V.Name.c_str(), Pr.pName, nRms, nPeak, nTail);
			Core.AllNotesOff();
		}
	}

	printf("== tuning\n");
	{
		// Dry source + sinus A4 (kořen 69): A5 = 880 Hz
		SelectVariant(Core, Variants[CGranularCore::BuiltinCount]);
		Core.SetPreset(8);
		Core.ShortMessage(Msg(0x90, 81, 100));
		std::vector<float> S = Render(Core, 0.6f);
		const float nDry = Pitch(S, SampleRate / 4);
		Check(std::fabs(nDry / 880.0f - 1.0f) < 0.01f, "dry A5 = %.1f Hz (880)", nDry);
		Core.ShortMessage(Msg(0xE0, 0x7F, 0x7F)); // bend +2
		S = Render(Core, 0.6f);
		const float nBend = Pitch(S, SampleRate / 4);
		Check(std::fabs(nBend / (880.0f * 1.12246f) - 1.0f) < 0.01f, "dry A5 + bend 2 = %.1f Hz (987.8)", nBend);
		Core.ShortMessage(Msg(0xE0, 0x00, 0x40));
		Core.AllNotesOff();

		// Zrna: Freeze (wet), A5 = 880 Hz
		Core.SetPreset(3);
		Core.ShortMessage(Msg(0xB0, CGranularCore::CCSpread, 0));
		Core.ShortMessage(Msg(0xB0, CGranularCore::CCReverb, 0));
		Core.ShortMessage(Msg(0x90, 81, 100));
		S = Render(Core, 2.0f);
		const float nWet = Pitch(S, SampleRate);
		Check(std::fabs(nWet / 880.0f - 1.0f) < 0.01f, "grains A5 = %.1f Hz (880)", nWet);
		Core.ShortMessage(Msg(0xB0, CGranularCore::CCPitch, 32)); // pitch knob -12
		S = Render(Core, 2.0f);
		const float nDown = Pitch(S, SampleRate);
		Check(std::fabs(nDown / 440.0f - 1.0f) < 0.01f, "grains A5 + pitch knob -12 = %.1f Hz (440)", nDown);
		Core.AllNotesOff();
	}

	printf("== MIDI\n");
	{
		SelectVariant(Core, Variants[0]);
		Core.SetPreset(0);
		Core.ShortMessage(Msg(0x90, 60, 40));
		const float nSoft = Rms(Render(Core, 1.5f), SampleRate / 2);
		Core.AllNotesOff();
		Render(Core, 4.0f);
		Core.ShortMessage(Msg(0x90, 60, 120));
		const float nLoud = Rms(Render(Core, 1.5f), SampleRate / 2);
		Check(nLoud > nSoft * 1.5f, "velocity 40 (%.3f) quieter than 120 (%.3f)", nSoft, nLoud);
		Core.AllNotesOff();
		Render(Core, 4.0f);

		Core.ShortMessage(Msg(0xB0, 64, 127));
		Core.ShortMessage(Msg(0x90, 60, 100));
		Render(Core, 1.0f);
		Core.ShortMessage(Msg(0x80, 60, 0));
		Render(Core, 3.0f);
		Check(Core.GetActiveVoices() == 1, "sustain holds the note (%u voices)", Core.GetActiveVoices());
		Core.ShortMessage(Msg(0xB0, 64, 0));
		Render(Core, 3.0f);
		Check(Core.GetActiveVoices() == 0, "sustain up releases (%u voices)", Core.GetActiveVoices());

		Core.ShortMessage(Msg(0xB0, CGranularCore::CCFreeze, 0));
		const bool bOff = !Core.IsFrozen();
		Core.ShortMessage(Msg(0xB0, CGranularCore::CCFreeze, 127));
		Check(bOff && Core.IsFrozen(), "CC 69 freeze off/on");

		// 6 not na 4 hlasy: kradení, bez NaN
		for (uint8_t n : {48, 52, 55, 59, 62, 65})
			Core.ShortMessage(Msg(0x90, n, 127));
		std::vector<float> S = Render(Core, 1.0f);
		Check(Core.GetActiveVoices() == CGranularCore::MaxVoices && Peak(S) <= 1.0f, "6 notes on 4 voices (peak %.3f)", Peak(S));
		Core.ShortMessage(Msg(0xB0, 120, 0));
		S = Render(Core, 2.0f);
		Check(Core.GetActiveVoices() == 0, "CC 120 all sound off");
	}

	printf("== load (4 voices, 1 s at 48 kHz)\n");
	double nWorst = 0;
	for (const TVariant& V : Variants)
	{
		if (V.nBuiltin > 0 && !CGranularCore::IsBuiltinWavetable(V.nBuiltin))
			continue; // generované zdroje stojí stejně jako první
		SelectVariant(Core, V);
		for (unsigned p : {1u, 2u, 4u})
		{
			Core.SetPreset(p);
			Chord(Core, 127);
			Render(Core, 0.5f);
			double nBest = 1e30;
			for (int r = 0; r < 3; ++r)
			{
				double nMicros;
				Render(Core, 1.0f, &nMicros);
				nBest = std::min(nBest, nMicros);
			}
			printf("  %-16s %-8s %6.1f ms / 1 s, %u grains\n", V.Name.c_str(), CGranularCore::Presets[p].pName, nBest / 1000.0,
			       Core.GetActiveGrains());
			nWorst = std::max(nWorst, nBest);
			Core.AllNotesOff();
		}
	}
	Check(nWorst < 150000.0, "worst load %.1f ms / 1 s on PC", nWorst / 1000.0);
	{
		float nRms = 0;
		double nBest = 1e30;
		for (int r = 0; r < 3; ++r)
			nBest = std::min(nBest, CloudsBenchMicros(1.0f, 0.85f, nRms));
		printf("  Clouds GranularProcessor (1 granulator, 32 kHz, density 0.85): %.1f ms / 1 s (RMS %.3f)\n", nBest / 1000.0, nRms);
		Check(nRms > 0.01f, "Clouds benchmark produced sound");
	}

	printf("== demo\n");
	{
		std::vector<float> Demo;
		const unsigned DemoVariants[] = {0, 1, 3, CGranularCore::BuiltinCount + 1};
		const unsigned DemoPresets[] = {0, 1, 3, 2};
		for (unsigned k = 0; k < 4; ++k)
		{
			SelectVariant(Core, Variants[DemoVariants[k]]);
			Core.SetPreset(DemoPresets[k]);
			const uint8_t Notes[] = {48, 55, 60, 63};
			for (uint8_t n : Notes)
			{
				Core.ShortMessage(Msg(0x90, n, 100));
				Render(Core, 0.6f, Demo);
			}
			for (uint8_t n : Notes)
				Core.ShortMessage(Msg(0x80, n, 0));
			Render(Core, 2.5f, Demo);
			Core.AllNotesOff();
		}
		WriteOutputWav(OutDir + "/granular_demo.wav", Demo);
		printf("  %s/granular_demo.wav (%.1f s)\n", OutDir.c_str(), Demo.size() / 2.0 / SampleRate);
	}

	printf(nFailures ? "FAILED (%d failures)\n" : "ALL OK (0 failures)\n", nFailures);
	return nFailures ? 1 : 0;
}
