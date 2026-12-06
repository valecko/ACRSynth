// Host test stand-in for Circle's timer (Synth_Dexed uses it only for millis()).
#ifndef _circle_timer_h
#define _circle_timer_h
#include <chrono>
// Real circle/timer.h pulls in circle/types.h, which defines boolean
typedef bool boolean;
#define CLOCKHZ 1000000u
class CTimer
{
public:
	static CTimer* Get() { static CTimer Timer; return &Timer; }
	unsigned long long GetClockTicks() const
	{
		using namespace std::chrono;
		return duration_cast<microseconds>(steady_clock::now().time_since_epoch()).count();
	}
};
#endif
