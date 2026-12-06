//
// dexed_wav_test.cpp
//
// ACRSynth host test for the Dexed engine: runs Synth_Dexed exactly as
// src/synth/dexedsynth.cpp does (same arm_math.h stand-in, same voice loading
// path), renders a short sequence and writes dexed_test.wav.
//
// Checks:
//   1. built-in fallback voice (FM piano) produces sound and decays to silence
//   2. packed (VMEM) voice from a DX7 bank decodes and plays (bank from the
//      Synth_Dexed Banks example, only used here, not distributed)
//   3. all three engine variants (MSFA, Mark I, OPL) render without clipping
//   4. render time per 128-frame block (host speed, for reference only)
//
// Build: see build_dexed_test.sh (g++ in the mt32pi-build Docker image)
//

#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <vector>

#include "dexed.h"

#define PROGMEM
#include "banks.h"

class CDexedEngine : public Dexed
{
public:
	CDexedEngine(uint8_t nMaxNotes, uint32_t nSampleRate) : Dexed(nMaxNotes, nSampleRate) {}
	using Dexed::getSamples;

	// loadVoiceParameters() only flags the voice for refresh; the refresh then runs in the next
	// getSamples() and resets every live note to envelope stage 3. A note played between the
	// load and the next render (program change directly followed by a note) would lose its
	// attack and decay, and voices with sustain level 0 would be silent. loadVoiceParameters()
	// already stops all notes (panic), so the refresh is done here right away instead.
	void LoadVoice(uint8_t* pData)
	{
		loadVoiceParameters(pData);
		lfo.reset(data + 137);
		refreshVoice = false;
	}
};

static uint8_t FallbackVoice[156] = {
	95, 29, 20, 50, 99, 95, 0, 0, 41, 0, 19, 0, 0, 3, 0, 6, 79, 0, 1, 0, 14,
	95, 20, 20, 50, 99, 95, 0, 0, 0, 0, 0, 0, 0, 3, 0, 0, 99, 0, 1, 0, 0,
	95, 29, 20, 50, 99, 95, 0, 0, 0, 0, 0, 0, 0, 3, 0, 6, 89, 0, 1, 0, 7,
	95, 20, 20, 50, 99, 95, 0, 0, 0, 0, 0, 0, 0, 3, 0, 2, 99, 0, 1, 0, 7,
	95, 50, 35, 78, 99, 75, 0, 0, 0, 0, 0, 0, 0, 3, 0, 7, 58, 0, 14, 0, 7,
	96, 25, 25, 67, 99, 75, 0, 0, 0, 0, 0, 0, 0, 3, 0, 2, 99, 0, 1, 0, 10,
	94, 67, 95, 60, 50, 50, 50, 50,
	4, 6, 0,
	34, 33, 0, 0, 0, 4,
	3, 24,
	'F', 'M', '-', 'P', 'i', 'a', 'n', 'o', ' ', ' ',
	0x3F,
};

static constexpr unsigned SampleRate = 48000;
static constexpr unsigned Block = 128;

struct TStats
{
	float Peak = 0;
	double SumSq = 0;
	size_t Frames = 0;
	double MaxBlockUs = 0;
};

static void RenderSeconds(CDexedEngine& Dx, float nSeconds, std::vector<int16_t>& Wav, TStats& Stats)
{
	float Buffer[Block];
	const size_t nBlocks = static_cast<size_t>(nSeconds * SampleRate / Block);
	for (size_t b = 0; b < nBlocks; ++b)
	{
		const auto t0 = std::chrono::steady_clock::now();
		Dx.getSamples(Buffer, Block);
		const double us = std::chrono::duration<double, std::micro>(std::chrono::steady_clock::now() - t0).count();
		if (us > Stats.MaxBlockUs)
			Stats.MaxBlockUs = us;

		for (unsigned i = 0; i < Block; ++i)
		{
			const float s = Buffer[i];
			Stats.Peak = std::fmax(Stats.Peak, std::fabs(s));
			Stats.SumSq += s * s;
			float c = s > 1.0f ? 1.0f : (s < -1.0f ? -1.0f : s);
			Wav.push_back(static_cast<int16_t>(c * 32767.0f));
			Wav.push_back(static_cast<int16_t>(c * 32767.0f));
		}
		Stats.Frames += Block;
	}
}

static float TailPeak(const std::vector<int16_t>& Wav, size_t nFrames)
{
	float p = 0;
	for (size_t i = Wav.size() - nFrames * 2; i < Wav.size(); ++i)
		p = std::fmax(p, std::fabs(Wav[i] / 32768.0f));
	return p;
}

static void PlayChord(CDexedEngine& Dx, std::vector<int16_t>& Wav, TStats& Stats)
{
	const uint8_t Notes[] = {48, 52, 55, 60};
	for (uint8_t n : Notes)
		Dx.keydown(n, 100);
	RenderSeconds(Dx, 1.0f, Wav, Stats);
	for (uint8_t n : Notes)
		Dx.keyup(n);
	RenderSeconds(Dx, 1.5f, Wav, Stats);
}

static bool WriteWav(const char* pPath, const std::vector<int16_t>& Wav)
{
	FILE* f = fopen(pPath, "wb");
	if (!f)
		return false;
	const uint32_t nData = static_cast<uint32_t>(Wav.size() * 2);
	const uint32_t nRiff = 36 + nData, nFmt = 16, nRate = SampleRate, nByteRate = SampleRate * 4;
	const uint16_t nPcm = 1, nCh = 2, nAlign = 4, nBits = 16;
	fwrite("RIFF", 1, 4, f); fwrite(&nRiff, 4, 1, f); fwrite("WAVEfmt ", 1, 8, f);
	fwrite(&nFmt, 4, 1, f); fwrite(&nPcm, 2, 1, f); fwrite(&nCh, 2, 1, f); fwrite(&nRate, 4, 1, f);
	fwrite(&nByteRate, 4, 1, f); fwrite(&nAlign, 2, 1, f); fwrite(&nBits, 2, 1, f);
	fwrite("data", 1, 4, f); fwrite(&nData, 4, 1, f);
	fwrite(Wav.data(), 2, Wav.size(), f);
	fclose(f);
	return true;
}

int main(int argc, char** argv)
{
	const char* pOut = argc > 1 ? argv[1] : "dexed_test.wav";
	int nFailures = 0;
	std::vector<int16_t> Wav;

	CDexedEngine Dx(16, SampleRate);
	Dx.setEngineType(MKI);
	Dx.setPBController(2, 0);
	Dx.setMWController(99, 1, 0);
	Dx.setTranspose(24);
	Dx.setGain(0.5f); // same overall level as the engine default (dexed gain = 0.5)
	Dx.setCompressor(false);

	// 1. Built-in fallback voice
	Dx.LoadVoice(FallbackVoice);
	Dx.setOPAll(0x3F);
	Dx.activate();
	char Name[11] = {0};
	Dx.getName(Name);

	TStats S1;
	PlayChord(Dx, Wav, S1);
	const float nTail1 = TailPeak(Wav, 4800);
	printf("1. fallback '%s': peak %.3f, rms %.4f, tail peak %.5f, notes playing after release %d\n", Name, S1.Peak,
	       std::sqrt(S1.SumSq / S1.Frames), nTail1, Dx.getNumNotesPlaying());
	if (S1.Peak < 0.05f || S1.Peak >= 1.0f || nTail1 > 0.01f)
	{
		printf("   FAIL\n");
		++nFailures;
	}

	// 2. Packed voices from a bank (decodeVoice path used by CDexedSynth::SelectVoice)
	for (int nVoice : {0, 1, 2})
	{
		uint8_t Unpacked[156];
		Dx.decodeVoice(Unpacked, progmem_bank[0][nVoice]);
		Dx.LoadVoice(Unpacked);
		Dx.setOPAll(0x3F);
		Dx.getName(Name);

		TStats S2;
		PlayChord(Dx, Wav, S2);
		printf("2. bank 0 voice %d '%s': peak %.3f, rms %.4f\n", nVoice + 1, Name, S2.Peak, std::sqrt(S2.SumSq / S2.Frames));
		if (S2.Peak < 0.02f || S2.Peak >= 1.0f)
		{
			printf("   FAIL\n");
			++nFailures;
		}
	}

	// 3. Engine variants with the fallback voice
	const char* const EngineNames[] = {"MSFA", "MkI", "OPL"};
	double nMaxBlockUs = 0;
	for (uint8_t nEngine = 0; nEngine < 3; ++nEngine)
	{
		Dx.setEngineType(nEngine);
		Dx.LoadVoice(FallbackVoice);
		Dx.setOPAll(0x3F);

		TStats S3;
		PlayChord(Dx, Wav, S3);
		nMaxBlockUs = std::fmax(nMaxBlockUs, S3.MaxBlockUs);
		printf("3. engine %s: peak %.3f, rms %.4f\n", EngineNames[nEngine], S3.Peak, std::sqrt(S3.SumSq / S3.Frames));
		if (S3.Peak < 0.05f || S3.Peak >= 1.0f)
		{
			printf("   FAIL\n");
			++nFailures;
		}
	}

	// 4. Full polyphony load
	Dx.setEngineType(MKI);
	Dx.LoadVoice(FallbackVoice);
	Dx.setOPAll(0x3F);
	for (uint8_t n = 0; n < 16; ++n)
		Dx.keydown(36 + n * 3, 90);
	TStats S4;
	RenderSeconds(Dx, 1.0f, Wav, S4);
	Dx.panic();
	RenderSeconds(Dx, 0.5f, Wav, S4);
	printf("4. 16 notes: peak %.3f, max block %.1f us (budget %.0f us)\n", S4.Peak, S4.MaxBlockUs, Block * 1e6 / SampleRate);

	if (!WriteWav(pOut, Wav))
	{
		printf("Cannot write %s\n", pOut);
		return 2;
	}
	printf("Wrote %s (%.1f s)\n", pOut, Wav.size() / 2.0 / SampleRate);
	printf("%s (%d failures)\n", nFailures ? "CHYBA" : "OK", nFailures);
	return nFailures ? 1 : 0;
}
