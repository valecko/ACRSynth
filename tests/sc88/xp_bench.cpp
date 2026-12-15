//
// xp_bench.cpp
//
// ACRSynth: syntetické měření zátěže čipu XP (port MAME roland_xp) bez ROM:
// náhodná vlnová data, náhodný program DSP přes celý rámec, N hlasů ve smyčce.
// Výstup: ms výpočtu na 1 s emulovaného zvuku (32 kHz, 8,192 M cyklů).
//   xp_bench [hlasy=64] [sekundy=2] [dsp=1]
//
// This file is part of ACRSynth (mt32-pi fork), GPLv3+.
//

#include "synth/sc88/roland_xp.h"

#include <chrono>
#include <stdio.h>
#include <stdlib.h>
#include <vector>

using namespace SC88Emu;

static void page_w(roland_xp_device& xp, int voice, int page, uint32_t value)
{
	const uint32_t address = page * 0x100 + voice * 4;
	xp.write(address >> 1, uint16_t(value >> 16));
	xp.write((address + 2) >> 1, uint16_t(value));
}

static void reg_w(roland_xp_device& xp, uint32_t address, uint16_t value)
{
	xp.write(address >> 1, value);
}

int main(int argc, char** argv)
{
	const int nVoices = argc > 1 ? atoi(argv[1]) : 64;
	const int nSeconds = argc > 2 ? atoi(argv[2]) : 2;
	const bool bDSP = argc > 3 ? atoi(argv[3]) != 0 : true;

	std::vector<uint8_t> Wave(8 << 20);
	uint32_t nSeed = 12345;
	for (auto& b : Wave)
	{
		nSeed = nSeed * 1103515245 + 12345;
		b = uint8_t(nSeed >> 16);
	}

	roland_xp_device* pXP = new roland_xp_device();
	for (int r = 0; r < 8; ++r)
		pXP->set_wave_region(r, &Wave[size_t(r) << 20]);

	// 64 hlasů = 256 cyklů na rámec, DSP zapnutý se sériovým výstupem
	reg_w(*pXP, roland_xp_device::HIGHEST_VOICE, 63);
	reg_w(*pXP, roland_xp_device::SERIAL_CONFIG, 0xc000);
	reg_w(*pXP, roland_xp_device::DSP_CONFIG, 0x08c0);

	// program DSP: náhodná slova (bez skoků zpět: CRAM bez bitu 9)
	for (int i = 0; i < roland_xp_device::DSP_SLOTS; ++i)
	{
		nSeed = nSeed * 1103515245 + 12345;
		const uint32_t w = (nSeed >> 4) & 0x0dffffff;
		nSeed = nSeed * 1103515245 + 12345;
		const uint16_t c = uint16_t(nSeed >> 12) & 0x3dff;
		reg_w(*pXP, roland_xp_device::PRAM_BASE + i * 4, uint16_t(w >> 16));
		reg_w(*pXP, roland_xp_device::PRAM_BASE + i * 4 + 2, uint16_t(w));
		reg_w(*pXP, roland_xp_device::CRAM_BASE + i * 2, c);
	}
	reg_w(*pXP, roland_xp_device::DSP_MODE, bDSP ? 7 : 0);

	for (int v = 0; v < nVoices; ++v)
	{
		page_w(*pXP, v, roland_xp_device::CONTROL, uint32_t(v & 7));
		page_w(*pXP, v, roland_xp_device::ADDRESS, 0x100);
		page_w(*pXP, v, roland_xp_device::LOOP, 0x100);
		page_w(*pXP, v, roland_xp_device::END, 0x80000);
		page_w(*pXP, v, roland_xp_device::PITCH_SEED, 0x3c000 + v * 64);
		page_w(*pXP, v, roland_xp_device::TVF_SEED, 0x30000);
		page_w(*pXP, v, roland_xp_device::TVA1_SEED, 0x3fffe);
		page_w(*pXP, v, roland_xp_device::TVA2_SEED, 0x3fffe);
		page_w(*pXP, v, roland_xp_device::TVA1_CONTROL, 0x0100);
		for (int b = 0; b < 4; ++b)
			reg_w(*pXP, roland_xp_device::SEND_BASE + b * 0x80 + v * 2, uint16_t(0x8000 | (b * 8 + (v & 7))));
	}
	uint64_t nMask = nVoices >= 64 ? ~0ULL : ((1ULL << nVoices) - 1);
	for (int w = 0; w < 4; ++w)
		reg_w(*pXP, roland_xp_device::RUN_MASK + w * 2, uint16_t(nMask >> (16 * w)));
	pXP->read(roland_xp_device::RUN_MASK >> 1); // commit

	const uint64_t nCycles = 8192000ULL * nSeconds;
	const auto t0 = std::chrono::steady_clock::now();
	pXP->run_cycles(nCycles);
	const auto t1 = std::chrono::steady_clock::now();
	const double ms = std::chrono::duration<double, std::milli>(t1 - t0).count() / nSeconds;

	printf("XP %d voices (%u running), %u frames: %.1f ms per 1 s, port C %d %d\n", nVoices,
	       pXP->running_voices(), pXP->frame_counter(), ms, pXP->port_word(1, 0), pXP->port_word(1, 1));
	delete pXP;
	return 0;
}
