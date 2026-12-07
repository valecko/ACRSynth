// ACRSynth for Windows: Circle's CTimer (clock ticks are microseconds, as on the Pi).
#ifndef _circle_timer_h
#define _circle_timer_h

#include "circle/types.h"

#define CLOCKHZ 1000000u
#define HZ 100u
#define MSEC2HZ(msec) ((msec) * HZ / 1000)

class CTimer
{
public:
	static CTimer* Get();
	static unsigned GetClockTicks();
	static u64 GetClockTicks64();
	static void SimpleMsDelay(unsigned nMilliSeconds);
	static void SimpleusDelay(unsigned nMicroSeconds);
	unsigned GetTicks() const; // HZ ticks
};

#endif
