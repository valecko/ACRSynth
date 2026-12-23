//
// demoscene_bench.cpp
//
// ACRSynth: měření zátěže jádra Demoscene pro gprof (profile_demoscene.sh):
// zvolený syntezátor a preset, N not najednou, 10 s renderu.
//   demoscene_bench <varianta 0-2> <název presetu> <počet not>
//
// This file is part of ACRSynth (mt32-pi fork), GPLv3+.
//

#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>

#include "synth/demoscene/demoscenecore.h"

int main(int argc, char** argv)
{
	const unsigned nVariant = argc > 1 ? static_cast<unsigned>(atoi(argv[1])) : 0;
	const char* pName = argc > 2 ? argv[2] : "";
	const unsigned nNotes = argc > 3 ? static_cast<unsigned>(atoi(argv[3])) : 8;

	CDemosceneCore Core(48000);
	Core.SetVoiceLimit(64);
	unsigned nPreset = 0;
	for (unsigned p = 0; p < CDemosceneCore::GetPresetCount(nVariant); ++p)
		if (!strcmp(CDemosceneCore::GetPresetName(nVariant, p), pName))
			nPreset = p;
	Core.Select(nVariant, nPreset);
	for (unsigned i = 0; i < nNotes; ++i)
		Core.ShortMessage(0x90 | ((36 + (i * 7) % 60) << 8) | (100 << 16));

	std::vector<float> Buf(256 * 2);
	const auto t0 = std::chrono::steady_clock::now();
	for (unsigned i = 0; i < 48000 * 10 / 256; ++i)
		Core.Render(Buf.data(), 256);
	const double nSec = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
	printf("%s / %s: %u not, %u hlasu, %.2f %% jadra PC (10 s)\n", CDemosceneCore::GetVariantName(nVariant),
	       CDemosceneCore::GetPresetName(nVariant, nPreset), nNotes, Core.GetActiveVoices(), nSec * 10.0);
	return 0;
}
