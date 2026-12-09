//
// theremin_wav_test.cpp
//
// Host test for CThereminCore: per program a held A4 (pitch by a Goertzel scan,
// peak, render time), glissando and legato (pitch track), pitch bend ±12, pitch
// antenna, volume antenna (held note + fader), sustain pedal, the three models
// (harmonic content), all sound off with echo, and the render load of a long
// phrase. Writes the whole test and a separate glissando demo as WAV.
//
// Usage: theremin_wav_test out_test.wav out_glissando.wav
//

#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <vector>

#include "synth/theremin/theremincore.h"

namespace
{
	constexpr unsigned Rate = 48000;
	int nFailures = 0;

#define CHECK(cond, ...)                                  \
	do                                                    \
	{                                                     \
		if (!(cond))                                      \
		{                                                 \
			printf("  FAIL: " __VA_ARGS__);               \
			printf("\n");                                 \
			++nFailures;                                  \
		}                                                 \
	} while (0)

	void WriteWav(const char* pPath, const std::vector<float>& Samples)
	{
		FILE* f = fopen(pPath, "wb");
		if (!f)
			return;
		const uint32_t nData = static_cast<uint32_t>(Samples.size() * 2), nRiff = 36 + nData;
		const uint16_t nFormat = 1, nChannels = 2, nBits = 16, nAlign = 4;
		const uint32_t nRate = Rate, nBytes = Rate * 4, nFmt = 16;
		fwrite("RIFF", 1, 4, f); fwrite(&nRiff, 4, 1, f); fwrite("WAVEfmt ", 1, 8, f);
		fwrite(&nFmt, 4, 1, f); fwrite(&nFormat, 2, 1, f); fwrite(&nChannels, 2, 1, f);
		fwrite(&nRate, 4, 1, f); fwrite(&nBytes, 4, 1, f); fwrite(&nAlign, 2, 1, f); fwrite(&nBits, 2, 1, f);
		fwrite("data", 1, 4, f); fwrite(&nData, 4, 1, f);
		for (float s : Samples)
		{
			s = s > 1.0f ? 1.0f : (s < -1.0f ? -1.0f : s);
			const int16_t v = static_cast<int16_t>(s * 32767.0f);
			fwrite(&v, 2, 1, f);
		}
		fclose(f);
	}

	double Goertzel(const std::vector<float>& Mono, double nFreq)
	{
		const double w = 2.0 * M_PI * nFreq / Rate, c = 2.0 * cos(w);
		double s1 = 0, s2 = 0;
		for (float x : Mono)
		{
			const double s0 = x + c * s1 - s2;
			s2 = s1;
			s1 = s0;
		}
		return s1 * s1 + s2 * s2 - c * s1 * s2;
	}

	// Nejsilnější kmitočet v okolí ±150 centů od očekávaného (krok 1 cent)
	double MeasureCents(const std::vector<float>& Mono, double nExpected)
	{
		double nBest = -1, nBestCents = 0;
		for (int c = -150; c <= 150; ++c)
		{
			const double e = Goertzel(Mono, nExpected * pow(2.0, c / 1200.0));
			if (e > nBest)
			{
				nBest = e;
				nBestCents = c;
			}
		}
		return nBestCents;
	}

	struct TRunner
	{
		CThereminCore Core{Rate};
		std::vector<float> All;     // celý test (stereo)
		std::vector<float> Mono;    // poslední úsek (mono)
		double nSeconds = 0;        // doba renderu
		size_t nFrames = 0;
		float nPeak = 0;

		void Msg(uint8_t s, uint8_t d1, uint8_t d2 = 0) { Core.ShortMessage(s | (d1 << 8) | (d2 << 16)); }
		void CC(uint8_t nCC, uint8_t v) { Msg(0xB0, nCC, v); }

		void Run(float nSec, bool bKeep = true)
		{
			const size_t n = static_cast<size_t>(nSec * Rate);
			std::vector<float> Buf(256 * 2);
			Mono.clear();
			nPeak = 0;
			for (size_t done = 0; done < n;)
			{
				const size_t c = n - done < 256 ? n - done : 256;
				const auto t0 = std::chrono::steady_clock::now();
				Core.Render(Buf.data(), c);
				nSeconds += std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
				nFrames += c;
				for (size_t i = 0; i < c; ++i)
				{
					const float l = Buf[i * 2], r = Buf[i * 2 + 1];
					nPeak = std::fmax(nPeak, std::fmax(std::fabs(l), std::fabs(r)));
					Mono.push_back(0.5f * (l + r));
					if (bKeep)
					{
						All.push_back(l);
						All.push_back(r);
					}
				}
				done += c;
			}
		}

		double MsPerSecond() const { return nFrames ? 1000.0 * nSeconds * Rate / nFrames : 0; }
		void ResetLoad() { nSeconds = 0; nFrames = 0; }

		// Čistý tón: bez vibrata, šumu a echa
		void Clean()
		{
			CC(CThereminCore::CCVibratoDepth, 0);
			CC(CThereminCore::CCVibratoExtra, 0);
			CC(CThereminCore::CCNoise, 0);
			CC(CThereminCore::CCEchoMix, 0);
		}
	};

	double HarmonicRatio(const std::vector<float>& Mono, double f0)
	{
		const double e1 = Goertzel(Mono, f0);
		double eh = 0;
		for (int h = 2; h <= 6; ++h)
			eh += Goertzel(Mono, f0 * h);
		return 10.0 * log10((eh + 1e-12) / (e1 + 1e-12));
	}
}

int main(int argc, char** argv)
{
	const char* pTestWav = argc > 1 ? argv[1] : "theremin_test.wav";
	const char* pGlissWav = argc > 2 ? argv[2] : "theremin_glissando.wav";
	TRunner R;

	// 1) Programy: držené A4, ladění, špička, zátěž
	printf("Programs (A4 held 1.5 s):\n");
	for (unsigned p = 0; p < CThereminCore::Programs; ++p)
	{
		R.Msg(0xC0, p);
		R.ResetLoad();
		R.Msg(0x90, 69, 100);
		R.Run(1.5f);
		const float nPeak = R.nPeak;
		// ladění bez vibrata a driftu (výška presetu = A4 + oktáva)
		const int nOct = static_cast<int>(std::lround(std::log2(R.Core.GetFrequency() / 440.0)));
		R.Clean();
		R.Run(0.5f, false);
		R.Run(0.5f, false);
		const double nCents = MeasureCents(R.Mono, 440.0 * std::pow(2.0, nOct));
		R.Msg(0x80, 69);
		R.Run(0.8f);
		R.CC(120, 0);
		printf("  %2u %-15s %-9s peak %.3f, A4%+d oct %+.0f cents, %.2f ms CPU / 1 s\n", p + 1,
		       CThereminCore::GetProgramName(p), CThereminCore::GetModelName(R.Core.GetModel()), nPeak, nOct, nCents,
		       R.MsPerSecond());
		CHECK(nPeak > 0.05f && nPeak < 1.0f, "program %u peak %.3f", p + 1, nPeak);
		CHECK(std::fabs(nCents) <= 3, "program %u tuning %+.0f cents", p + 1, nCents);
	}

	// 2) Glissando C4 -> C5 (legato) a zpět, glide CC 5 = 90 (~0,35 s do 95 %)
	printf("Glissando C4 -> C5 -> C4 (Classic RCA, glide 90):\n");
	R.Msg(0xC0, 1);
	R.Clean();
	R.CC(CThereminCore::CCGlide, 90);
	R.Msg(0x90, 60, 100);
	R.Run(0.5f);
	R.Msg(0x90, 72, 100); // legato: C4 stále držené
	float nPrev = R.Core.GetPitch(), t95 = -1;
	bool bMonotonic = true;
	for (int i = 1; i <= 40; ++i)
	{
		R.Run(0.025f);
		const float p = R.Core.GetPitch();
		bMonotonic &= p >= nPrev - 0.001f;
		nPrev = p;
		if (t95 < 0 && p >= 60.0f + 0.95f * 12.0f)
			t95 = i * 0.025f;
		if (i % 4 == 0)
			printf("    t=%.2f s pitch %.2f\n", i * 0.025f, p);
	}
	R.Run(0.5f);
	const double nC5 = MeasureCents(R.Mono, 523.2511);
	printf("  95 %% reached after %.3f s, monotonic %s, C5 %+.0f cents\n", t95, bMonotonic ? "yes" : "no", nC5);
	CHECK(bMonotonic, "glissando not monotonic");
	CHECK(t95 > 0.2f && t95 < 0.6f, "glide time %.3f s", t95);
	CHECK(std::fabs(nC5) <= 3, "C5 %+.0f cents", nC5);
	R.Msg(0x80, 72); // zpět na držené C4
	R.Run(0.6f);
	R.Run(0.4f);
	const double nC4 = MeasureCents(R.Mono, 261.6256);
	printf("  release C5 -> back to held C4: pitch %.2f, %+.0f cents, peak %.3f\n", R.Core.GetPitch(), nC4, R.nPeak);
	CHECK(std::fabs(nC4) <= 3 && R.nPeak > 0.05f, "legato return to C4");

	// 3) Pitch bend ±12 (výchozí rozsah)
	R.Msg(0xE0, 0x7F, 0x7F);
	R.Run(0.3f);
	R.Run(0.5f);
	const double nUp = MeasureCents(R.Mono, 261.6256 * 2.0 * std::pow(2.0, -1.0 / 12.0 / 8192.0 * 12.0));
	R.Msg(0xE0, 0x00, 0x00);
	R.Run(0.3f);
	R.Run(0.5f);
	const double nDown = MeasureCents(R.Mono, 261.6256 / 2.0);
	R.Msg(0xE0, 0x00, 0x40);
	printf("  pitch bend max %+.0f cents from C5, min %+.0f cents from C3\n", nUp, nDown);
	CHECK(std::fabs(nUp) <= 3 && std::fabs(nDown) <= 3, "pitch bend range");

	// 4) Anténa výšky CC 16: 127 = +12 - 12/64, 0 = -12 půltónů
	R.CC(CThereminCore::CCPitchAntenna, 127);
	R.Run(0.3f);
	R.Run(0.5f);
	const double nAntUp = MeasureCents(R.Mono, 261.6256 * std::pow(2.0, (12.0 - 12.0 / 64.0) / 12.0));
	R.CC(CThereminCore::CCPitchAntenna, 0);
	R.Run(0.3f);
	R.Run(0.5f);
	const double nAntDown = MeasureCents(R.Mono, 261.6256 / 2.0);
	R.CC(CThereminCore::CCPitchAntenna, 64);
	printf("  pitch antenna 127: %+.0f cents, 0: %+.0f cents\n", nAntUp, nAntDown);
	CHECK(std::fabs(nAntUp) <= 3 && std::fabs(nAntDown) <= 3, "pitch antenna");

	// 5) Anténa hlasitosti CC 2 s drženou notou
	R.CC(CThereminCore::CCVolumeAntenna, 0);
	R.Run(0.3f);
	R.Run(0.3f);
	const float nVol0 = R.nPeak;
	R.CC(CThereminCore::CCVolumeAntenna, 64);
	R.Run(0.3f);
	R.Run(0.3f);
	const float nVol64 = R.nPeak;
	R.CC(CThereminCore::CCVolumeAntenna, 127);
	R.Run(0.3f);
	R.Run(0.3f);
	const float nVol127 = R.nPeak;
	printf("  volume antenna 0 / 64 / 127: peak %.4f / %.3f / %.3f\n", nVol0, nVol64, nVol127);
	CHECK(nVol0 < 0.002f && nVol64 > 0.02f && nVol127 > 3.0f * nVol64, "volume antenna");
	R.Msg(0x80, 60);
	R.Run(0.5f);
	CHECK(!R.Core.IsNoteHeld(), "note still held");

	// 6) Sustain pedál
	R.Msg(0x90, 64, 100);
	R.Run(0.3f);
	R.CC(64, 127);
	R.Msg(0x80, 64);
	R.Run(0.5f);
	const float nSus = R.nPeak;
	R.CC(64, 0);
	R.Run(0.5f);
	R.Run(0.3f);
	const float nAfter = R.nPeak;
	printf("  sustain: peak under pedal %.3f, after release %.5f\n", nSus, nAfter);
	CHECK(nSus > 0.05f && nAfter < 0.001f, "sustain pedal");

	// 7) Modely: obsah harmonických (stejný preset, tvar vlny 64)
	printf("Models (Classic RCA, waveform 64, A3):\n");
	double Ratio[CThereminCore::Models];
	for (unsigned m = 0; m < CThereminCore::Models; ++m)
	{
		R.Msg(0xC0, 1);
		R.Clean();
		R.Core.SetModel(m);
		R.CC(CThereminCore::CCWaveform, 64);
		R.Msg(0x90, 57, 100);
		R.Run(0.5f);
		R.Run(0.5f);
		Ratio[m] = HarmonicRatio(R.Mono, 220.0);
		printf("  %-9s peak %.3f, harmonics 2-6 vs fundamental %+.1f dB\n", CThereminCore::GetModelName(m), R.nPeak, Ratio[m]);
		CHECK(R.nPeak > 0.05f, "model %u silent", m);
		R.Msg(0x80, 57);
		R.Run(0.5f);
	}
	CHECK(Ratio[1] > Ratio[0] + 3.0, "Etherwave should be brighter than RCA");

	// 8) All sound off utne i echo
	R.Msg(0xC0, 10); // Space Echo
	R.Msg(0x90, 69, 100);
	R.Run(0.5f);
	R.Msg(0x80, 69);
	R.Run(0.6f);
	const float nTail = R.nPeak;
	R.CC(120, 0);
	R.Run(0.3f);
	printf("  echo tail %.3f, after all sound off %.5f, sounding %d\n", nTail, R.nPeak, R.Core.IsSounding());
	CHECK(nTail > 0.01f && R.nPeak < 1e-4f && !R.Core.IsSounding(), "all sound off");

	// 9) Ukázka glissanda (Clara Rockmore): melodie legato, bend a anténa; zátěž
	printf("Test WAV: %.1f s\n", R.All.size() / 2.0 / Rate);
	WriteWav(pTestWav, R.All);
	R.All.clear();
	R.ResetLoad();
	R.Msg(0xC0, 0);
	const struct
	{
		uint8_t nNote;
		float nSec;
	} Melody[] = {{64, 0.9f}, {71, 0.9f}, {69, 0.6f}, {67, 0.6f}, {76, 1.4f}, {74, 0.5f}, {72, 0.5f}, {71, 0.5f}, {69, 1.8f}};
	int nLast = -1;
	for (const auto& n : Melody)
	{
		R.Msg(0x90, n.nNote, 90); // nová nota před uvolněním staré = legato
		if (nLast >= 0)
			R.Msg(0x80, static_cast<uint8_t>(nLast));
		nLast = n.nNote;
		R.Run(n.nSec);
	}
	for (int b = 0; b <= 32; ++b) // bend dolů o 12 a zpět
	{
		const int v = 8192 - (b <= 16 ? b : 32 - b) * 512;
		R.Msg(0xE0, v & 0x7F, (v >> 7) & 0x7F);
		R.Run(0.05f);
	}
	R.Msg(0xE0, 0x00, 0x40);
	for (int a = 0; a <= 40; ++a) // anténa výšky nahoru a hlasitost dolů
	{
		R.CC(CThereminCore::CCPitchAntenna, static_cast<uint8_t>(64 + a));
		R.CC(CThereminCore::CCVolumeAntenna, static_cast<uint8_t>(127 - a * 3));
		R.Run(0.05f);
	}
	R.Msg(0x80, static_cast<uint8_t>(nLast));
	R.CC(121, 0);
	R.Run(1.5f);
	printf("Glissando demo: %.1f s, %.2f ms CPU / 1 s of audio\n", R.All.size() / 2.0 / Rate, R.MsPerSecond());
	WriteWav(pGlissWav, R.All);

	// 10) Zátěž: 10 s dlouhá fráze s echem a šumem (Martian)
	R.ResetLoad();
	R.Msg(0xC0, 11);
	for (int i = 0; i < 20; ++i)
	{
		R.Msg(0x90, static_cast<uint8_t>(55 + (i * 7) % 24), 100);
		R.Run(0.5f, false);
	}
	R.CC(123, 0);
	printf("Load (Martian, 10 s): %.2f ms CPU / 1 s of audio\n", R.MsPerSecond());

	printf("%s (%d failures)\n", nFailures ? "FAILED" : "OK", nFailures);
	return nFailures ? 1 : 0;
}
