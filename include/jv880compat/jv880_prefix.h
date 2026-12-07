//
// jv880_prefix.h
//
// ACRSynth: forced include (-include) for the unchanged Mini-JV880 emulator sources
// (Nuked-SC55 based) and the JV-880 engine core.
//
// The PCM chip emulation guards its state with a Circle CSpinLock because
// Mini-JV880 can run the PCM on a second core. ACRSynth runs MCU and PCM in the
// same thread, so the lock is not needed; a CSpinLock (default IRQ_LEVEL) would
// also disable interrupts on every PCM update. The real <circle/spinlock.h> is
// skipped via its include guard and the emulator gets a no-op lock under its own
// class name (no clash with Circle's CSpinLock in other translation units).
//

#ifndef _jv880_prefix_h
#define _jv880_prefix_h

#define _circle_spinlock_h
#define CSpinLock CJV880NoLock

class CJV880NoLock
{
public:
	void Acquire() {}
	void Release() {}
};

#endif
