//
// sc55emu_timer.cpp
//
// ACRSynth: Nuked-SC55 mcu_timer.cpp (H8/532 timers), unchanged, compiled inside
// namespace NukedSC55 (see synth/sc55/sc55emu_prefix.h).
//
// Speed-up: the upstream TIMER_Clock walks every timer cycle (6 per MCU instruction)
// and checks all four timers in each, although they only count every 2nd to 1024th
// cycle. The TIMER_Clock below jumps straight to the next cycle in which a timer
// counts and runs the unchanged upstream loop for exactly that cycle; the cycles in
// between change nothing but timer_cycles, so the result is identical (tests/sc55
// compares the output bit by bit with -DNUKEDSC55_REFERENCE).
//
// This file is part of ACRSynth (mt32-pi fork).
//

#include "synth/sc55/sc55emu_prefix.h"
#include "synth/sc55/sc55emu.h"

namespace NukedSC55
{
#ifndef NUKEDSC55_REFERENCE
#define TIMER_Clock TIMER_Clock_Reference
#endif
#include "mcu_timer.cpp"
#ifndef NUKEDSC55_REFERENCE
#undef TIMER_Clock

	// Divider mask of a timer that counts, or 0 when it is stopped
	static inline uint64_t FRTMask(const frt_t& Timer)
	{
		switch (Timer.tcr & 3)
		{
			case 0: return 3;
			case 1: return 7;
			case 2: return 31;
			default: return mcu_mk1 ? 3 : 1;
		}
	}

	static inline uint64_t TimerMask()
	{
		switch (timer.tcr & 7)
		{
			case 1: return 7;
			case 2: return 63;
			case 3: return 1023;
			case 5:
			case 6:
			case 7: return mcu_mk1 ? 3 : 1;
			default: return 0;
		}
	}

	void TIMER_Clock(uint64_t cycles)
	{
		// First timer cycle the upstream loop does not run any more
		const uint64_t nEnd = (cycles + 1) / 2;
		while (timer_cycles < nEnd)
		{
			// Next cycle (>= timer_cycles) in which any timer counts
			uint64_t nNext = UINT64_MAX;
			for (int i = 0; i < 3; i++)
			{
				const uint64_t nMask = FRTMask(frt[i]);
				const uint64_t nTick = (timer_cycles + nMask) & ~nMask;
				if (nTick < nNext)
					nNext = nTick;
			}
			const uint64_t nMask = TimerMask();
			if (nMask)
			{
				const uint64_t nTick = (timer_cycles + nMask) & ~nMask;
				if (nTick < nNext)
					nNext = nTick;
			}

			if (nNext >= nEnd)
			{
				timer_cycles = nEnd;
				break;
			}

			// Exactly one iteration of the upstream loop (it ends with timer_cycles++)
			timer_cycles = nNext;
			TIMER_Clock_Reference(timer_cycles * 2 + 1);
		}
	}
#endif

	// ACRSynth: upstream never calls TIMER_Reset (the globals start at zero); a
	// restart with another ROM set needs it
	void Host_ResetTimerState()
	{
		TIMER_Reset();
	}
}
