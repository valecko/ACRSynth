/*
 * hammond_wav_test.c - ověření jádra setBfree ve Windows bez JACK/LV2.
 *
 * Sestaví stejný řetězec jako b_synth/lv2.c (tonegen -> preamp -> reverb ->
 * whirl), pošle do něj MIDI zprávy přes parse_raw_midi_data() a výsledek
 * uloží do 16bit stereo WAV. Zároveň měří čas renderu jednoho bloku
 * 128 vzorků vůči reálnému času (2,67 ms při 48 kHz).
 *
 * Použití: hammond_wav_test.exe [vystup.wav] [config.cfg] [program.pgm]
 */

#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <windows.h>

#include "global_inst.h"
#include "cfgParser.h"
#include "pgmParser.h"
#include "main.h"
#include "state.h"

/* ---- Symboly, které jinak dodává main.c / lv2.c ---- */

double SampleRateD = 48000.0;

int mainConfig (ConfigContext* cfg)
{
	(void)cfg;
	return 0;
}

const ConfigDoc* mainDoc ()
{
	return NULL;
}

/* ---- Inicializace podle b_synth/lv2.c ---- */

static void allocSynth (struct b_instance* inst)
{
	inst->state   = allocRunningConfig ();
	inst->progs   = allocProgs ();
	inst->reverb  = allocReverb ();
	inst->whirl   = allocWhirl ();
	inst->midicfg = allocMidiCfg (inst->state);
	inst->synth   = allocTonegen ();
	inst->preamp  = allocPreamp ();

	initControllerTable (inst->midicfg);
	midiPrimeControllerMapping (inst->midicfg);
}

static void initSynth (struct b_instance* inst, double rate)
{
	unsigned int defaultPreset[9] = { 8, 8, 6, 0, 0, 0, 0, 0, 0 };

	initToneGenerator (inst->synth, inst->midicfg);
	initVibrato (inst->synth, inst->midicfg);
	initPreamp (inst->preamp, inst->midicfg);
	initReverb (inst->reverb, inst->midicfg, rate);
	initWhirl (inst->whirl, inst->midicfg, rate);
	initRunningConfig (inst->state, inst->midicfg);
	initMidiTables (inst->midicfg);

	setDrawBars (inst, 0, defaultPreset);
}

/* ---- Render ---- */

static float bufA[BUFFER_SIZE_SAMPLES];
static float bufB[BUFFER_SIZE_SAMPLES];
static float bufC[BUFFER_SIZE_SAMPLES];
static float bufD[2][BUFFER_SIZE_SAMPLES];
static float bufL[2][BUFFER_SIZE_SAMPLES];

static int16_t* wav      = NULL;
static size_t   wavCap   = 0;
static size_t   wavFrames = 0;

static LARGE_INTEGER perfFreq;
static double        tMax = 0, tSum = 0;
static size_t        tBlocks = 0;
static size_t        tOver   = 0;

static int16_t toS16 (float v)
{
	v *= 32767.0f;
	if (v > 32767.0f) v = 32767.0f;
	if (v < -32768.0f) v = -32768.0f;
	return (int16_t)lrintf (v);
}

static void renderBlocks (struct b_instance* inst, size_t nBlocks)
{
	for (size_t b = 0; b < nBlocks; ++b) {
		LARGE_INTEGER t0, t1;
		QueryPerformanceCounter (&t0);

		oscGenerateFragment (inst->synth, bufA, BUFFER_SIZE_SAMPLES);
		preamp (inst->preamp, bufA, bufB, BUFFER_SIZE_SAMPLES);
		reverb (inst->reverb, bufB, bufC, BUFFER_SIZE_SAMPLES);
		whirlProc3 (inst->whirl, bufC, bufL[0], bufL[1], bufD[0], bufD[1], BUFFER_SIZE_SAMPLES);

		QueryPerformanceCounter (&t1);
		double us = (double)(t1.QuadPart - t0.QuadPart) * 1e6 / (double)perfFreq.QuadPart;
		tSum += us;
		if (us > tMax) tMax = us;
		if (us > 1e6 * BUFFER_SIZE_SAMPLES / SampleRateD) {
			++tOver;
			printf ("  blok %zu (%.2f s): %.0f us\n", tBlocks, wavFrames / SampleRateD, us);
		}
		++tBlocks;

		if (wavFrames + BUFFER_SIZE_SAMPLES > wavCap) {
			wavCap = wavCap ? wavCap * 2 : 48000 * 16;
			wav    = (int16_t*)realloc (wav, wavCap * 2 * sizeof (int16_t));
		}
		for (int i = 0; i < BUFFER_SIZE_SAMPLES; ++i) {
			wav[2 * (wavFrames + i)]     = toS16 (bufL[0][i]);
			wav[2 * (wavFrames + i) + 1] = toS16 (bufL[1][i]);
		}
		wavFrames += BUFFER_SIZE_SAMPLES;
	}
}

static void renderSeconds (struct b_instance* inst, double s)
{
	renderBlocks (inst, (size_t)(s * SampleRateD / BUFFER_SIZE_SAMPLES + 0.5));
}

static void midi3 (struct b_instance* inst, uint8_t a, uint8_t b, uint8_t c)
{
	uint8_t m[3] = { a, b, c };
	parse_raw_midi_data (inst, m, 3);
}

static void noteOn (struct b_instance* inst, int n) { midi3 (inst, 0x90, (uint8_t)n, 100); }
static void noteOff (struct b_instance* inst, int n) { midi3 (inst, 0x80, (uint8_t)n, 0); }

static void writeWav (const char* path)
{
	FILE* f = fopen (path, "wb");
	if (!f) {
		fprintf (stderr, "Nelze zapsat %s\n", path);
		return;
	}
	uint32_t dataBytes = (uint32_t)(wavFrames * 4);
	uint32_t rate      = (uint32_t)SampleRateD;
	uint32_t u32;
	uint16_t u16;
	fwrite ("RIFF", 1, 4, f);
	u32 = 36 + dataBytes; fwrite (&u32, 4, 1, f);
	fwrite ("WAVEfmt ", 1, 8, f);
	u32 = 16; fwrite (&u32, 4, 1, f);
	u16 = 1; fwrite (&u16, 2, 1, f);        /* PCM */
	u16 = 2; fwrite (&u16, 2, 1, f);        /* stereo */
	fwrite (&rate, 4, 1, f);
	u32 = rate * 4; fwrite (&u32, 4, 1, f); /* byte rate */
	u16 = 4; fwrite (&u16, 2, 1, f);        /* block align */
	u16 = 16; fwrite (&u16, 2, 1, f);       /* bits */
	fwrite ("data", 1, 4, f);
	fwrite (&dataBytes, 4, 1, f);
	fwrite (wav, 4, wavFrames, f);
	fclose (f);
}

int main (int argc, char** argv)
{
	const char* outPath = argc > 1 ? argv[1] : "hammond_test.wav";
	const char* cfgPath = argc > 2 ? argv[2] : NULL;
	const char* pgmPath = argc > 3 ? argv[3] : NULL;

	QueryPerformanceFrequency (&perfFreq);

	struct b_instance* inst = (struct b_instance*)calloc (1, sizeof (struct b_instance));
	allocSynth (inst);
	if (cfgPath && parseConfigurationFile (inst, cfgPath))
		fprintf (stderr, "Chyba v konfiguraci %s\n", cfgPath);
	if (pgmPath && loadProgrammeFile (inst->progs, (char*)pgmPath))
		fprintf (stderr, "Chyba v programech %s\n", pgmPath);
	initSynth (inst, SampleRateD);

	/* Zahřátí (reverb, whirl) */
	renderSeconds (inst, 0.2);

	/* 1) Akord C dur s Leslie pomalu (výchozí stav), táhla 886000000 */
	noteOn (inst, 48);
	noteOn (inst, 60);
	noteOn (inst, 64);
	noteOn (inst, 67);
	renderSeconds (inst, 3.0);

	/* 2) Leslie rychle: CC1 (rotary.speed-preset) na maximum */
	midi3 (inst, 0xB0, 1, 127);
	renderSeconds (inst, 3.0);

	/* 3) Zpět pomalu */
	midi3 (inst, 0xB0, 1, 64);
	renderSeconds (inst, 2.0);

	noteOff (inst, 48);
	noteOff (inst, 60);
	noteOff (inst, 64);
	noteOff (inst, 67);
	renderSeconds (inst, 1.0);

	/* 4) Perkuse (CC80) a plná táhla 888888888 (CC70-78), rychlá melodie */
	midi3 (inst, 0xB0, 80, 127);
	for (int cc = 70; cc <= 78; ++cc)
		midi3 (inst, 0xB0, (uint8_t)cc, 0);
	{
		static const int melody[] = { 60, 62, 64, 65, 67, 69, 71, 72, 71, 69, 67, 65, 64, 62, 60 };
		for (size_t i = 0; i < sizeof (melody) / sizeof (melody[0]); ++i) {
			noteOn (inst, melody[i]);
			renderSeconds (inst, 0.18);
			noteOff (inst, melody[i]);
			renderSeconds (inst, 0.04);
		}
	}
	renderSeconds (inst, 1.0);

	/* 5) Zátěžový test: 10 kláves najednou, Leslie rychle */
	midi3 (inst, 0xB0, 1, 127);
	double tMaxBefore = tMax;
	tMax              = 0;
	{
		static const int chord[] = { 36, 43, 48, 52, 55, 60, 64, 67, 72, 76 };
		for (size_t i = 0; i < 10; ++i)
			noteOn (inst, chord[i]);
		renderSeconds (inst, 3.0);
		for (size_t i = 0; i < 10; ++i)
			noteOff (inst, chord[i]);
	}
	double tMaxStress = tMax;
	renderSeconds (inst, 1.5);

	writeWav (outPath);

	const double budgetUs = 1e6 * BUFFER_SIZE_SAMPLES / SampleRateD;
	printf ("WAV: %s, %.1f s, %d Hz\n", outPath, wavFrames / SampleRateD, (int)SampleRateD);
	printf ("Blok %d vzorku = %.0f us realneho casu\n", BUFFER_SIZE_SAMPLES, budgetUs);
	printf ("Render prumer: %.1f us (%.2f %% realneho casu)\n", tSum / tBlocks, 100.0 * tSum / tBlocks / budgetUs);
	printf ("Render maximum mimo zatez: %.1f us, pri 10 klavesach + Leslie fast: %.1f us\n", tMaxBefore, tMaxStress);
	printf ("Bloku nad rozpoctem: %zu z %zu\n", tOver, tBlocks);
	return 0;
}
