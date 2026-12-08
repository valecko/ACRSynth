//
// sc55emu_pcm.cpp
//
// ACRSynth: Nuked-SC55 pcm.cpp (Roland PCM sound chip), unchanged, compiled inside
// namespace NukedSC55 (see synth/sc55/sc55emu_prefix.h).
//
// Upstream defines the wave ROMs as global arrays (0x200000 + 0x200000 + 0x100000
// + 0x200000 + 0x800000 bytes = 15 MB of BSS – far over the Circle kernel limit).
// Here the names are redirected by macros to pointers to arrays of the same size,
// set by Host_ResetPCMState to heap buffers. The code of pcm.cpp indexes them as
// before (waverom1[i] -> (*sc55_waverom1)[i]). The declarations of unknown size in
// pcm.h get other names first (pcm.h is #pragma once, so pcm.cpp does not include
// it again).
//
// This file is part of ACRSynth (mt32-pi fork).
//

#include "synth/sc55/sc55emu_prefix.h"
#include "synth/sc55/sc55emu.h"

namespace NukedSC55
{
#define waverom1 sc55_unused_waverom1
#define waverom2 sc55_unused_waverom2
#define waverom3 sc55_unused_waverom3
#define waverom_card sc55_unused_waverom_card
#define waverom_exp sc55_unused_waverom_exp
#include "pcm.h"
#undef waverom1
#undef waverom2
#undef waverom3
#undef waverom_card
#undef waverom_exp

#define waverom1 (*sc55_waverom1)
#define waverom2 (*sc55_waverom2)
#define waverom3 (*sc55_waverom3)
#define waverom_card (*sc55_waverom_card)
#define waverom_exp (*sc55_waverom_exp)
#include "pcm.cpp"
#undef waverom1
#undef waverom2
#undef waverom3
#undef waverom_card
#undef waverom_exp

	// ACRSynth: chip state to zero and the wave ROM buffers (each at least as large
	// as the upstream array; the caller provides zeroed buffers for absent ROMs)
	void Host_ResetPCMState(uint8_t* pWave1, uint8_t* pWave2, uint8_t* pWave3, uint8_t* pCard, uint8_t* pExp)
	{
		PCM_Reset();
		sc55_waverom1 = reinterpret_cast<decltype(sc55_waverom1)>(pWave1);
		sc55_waverom2 = reinterpret_cast<decltype(sc55_waverom2)>(pWave2);
		sc55_waverom3 = reinterpret_cast<decltype(sc55_waverom3)>(pWave3);
		sc55_waverom_card = reinterpret_cast<decltype(sc55_waverom_card)>(pCard);
		sc55_waverom_exp = reinterpret_cast<decltype(sc55_waverom_exp)>(pExp);
	}
}
