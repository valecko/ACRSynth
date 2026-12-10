//
// clouds_bench.cpp
//
// ACRSynth: srovnávací měření Mutable Instruments Clouds (GranularProcessor,
// granulární režim, 32 kHz stereo 16 bitů, bloky 32 vzorků) pro rozhodnutí Clouds
// vs. Beads v enginu Granular. Vlastní překladová jednotka: resources.h Clouds a
// Beads definují stejná makra LUT_*.
//
// This file is part of ACRSynth (mt32-pi fork), GPLv3+.
//

#include <chrono>
#include <cmath>
#include <cstdint>

#include "clouds/dsp/granular_processor.h"

// Doba výpočtu nSeconds výstupu Clouds (µs) a RMS výstupu (kontrola, že zní)
double CloudsBenchMicros(float nSeconds, float nDensity, float& nRms)
{
	static uint8_t LargeBuffer[118784];
	static uint8_t SmallBuffer[65536 - 128];
	static clouds::GranularProcessor Processor;
	Processor.Init(LargeBuffer, sizeof(LargeBuffer), SmallBuffer, sizeof(SmallBuffer));
	Processor.set_num_channels(2);
	Processor.set_low_fidelity(false);
	Processor.set_playback_mode(clouds::PLAYBACK_MODE_GRANULAR);
	Processor.Prepare();

	constexpr size_t BlockSize = 32;
	const size_t nBlocks = static_cast<size_t>(nSeconds * 32000.0f) / BlockSize;
	float nPhase = 0.0f;
	double nSum = 0.0, nMicros = 0.0;
	for (size_t b = 0; b < nBlocks; ++b)
	{
		clouds::Parameters* p = Processor.mutable_parameters();
		p->trigger = false;
		p->gate = false;
		p->freeze = false;
		p->position = 0.5f;
		p->size = 0.6f;
		p->pitch = 0.0f;
		p->density = nDensity;
		p->texture = 0.5f;
		p->feedback = 0.2f;
		p->dry_wet = 1.0f;
		p->reverb = 0.5f;
		p->stereo_spread = 0.5f;

		clouds::ShortFrame In[BlockSize], Out[BlockSize];
		for (size_t i = 0; i < BlockSize; ++i)
		{
			nPhase += 220.0f / 32000.0f;
			if (nPhase >= 1.0f)
				nPhase -= 1.0f;
			In[i].l = In[i].r = static_cast<short>(16000.0f * std::sin(6.2831853f * nPhase));
		}

		const auto Start = std::chrono::steady_clock::now();
		Processor.Process(In, Out, BlockSize);
		Processor.Prepare();
		nMicros += std::chrono::duration<double, std::micro>(std::chrono::steady_clock::now() - Start).count();

		for (size_t i = 0; i < BlockSize; ++i)
			nSum += (static_cast<double>(Out[i].l) * Out[i].l + static_cast<double>(Out[i].r) * Out[i].r) / (2.0 * 32768.0 * 32768.0);
	}
	nRms = static_cast<float>(std::sqrt(nSum / (nBlocks * BlockSize)));
	return nMicros;
}
