//
// csound_diag.cpp
//
// ACRSynth: diagnostika jednoho .csd přes CCsoundCore – načte soubor, zahraje notu
// (60, velocity 100) na 1 s, vypíše RMS po 100 ms, kanál "voices" a celý log Csoundu.
//   csound_diag <soubor.csd> [nota]
//
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <string>

#include "synth/csound/csoundcore.h"

int main(int argc, char** argv)
{
	if (argc < 2)
		return 2;
	std::string Text;
	FILE* pFile = fopen(argv[1], "rb");
	if (!pFile)
		return 2;
	char Buffer[4096];
	size_t n;
	while ((n = fread(Buffer, 1, sizeof(Buffer), pFile)) > 0)
		Text.append(Buffer, n);
	fclose(pFile);
	const unsigned nNote = argc > 2 ? atoi(argv[2]) : 60;

	static CCsoundCore Core;
	char Line[160];
	Core.Initialize(48000);
	const bool bOk = Core.Load(Text.data(), Text.size(), argv[1]);
	printf("load %s: %s %s\n", argv[1], bOk ? "OK" : "FAILED", Core.GetError());
	while (Core.PopLog(Line, sizeof(Line)))
		printf("  csound: %s\n", Line);
	if (!bOk)
		return 1;

	static float Out[4800 * 2];
	Core.ShortMessage(0x90 | (nNote << 8) | (100 << 16));
	for (int i = 0; i < 15; ++i)
	{
		if (i == 10)
			Core.ShortMessage(0x80 | (nNote << 8));
		Core.Render(Out, 4800);
		double Sum = 0;
		for (float s : Out)
			Sum += s * s;
		printf("%4d ms rms %.5f voices %u finished %d\n", i * 100, std::sqrt(Sum / (4800 * 2)), Core.GetVoices(), Core.IsFinished());
		while (Core.PopLog(Line, sizeof(Line)))
			printf("  csound: %s\n", Line);
	}
	return 0;
}
