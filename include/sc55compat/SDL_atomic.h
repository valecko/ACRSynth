//
// SDL_atomic.h
//
// ACRSynth: stand-in for the SDL2 header used by the Nuked-SC55 emulator (mcu.h).
// ACRSynth runs the whole emulator in one thread (under the engine's lock), so the
// "atomic" button state is a plain int. Only reached via -iquote include/sc55compat
// from the Nuked-SC55 translation units, always inside namespace NukedSC55.
//

#pragma once

struct SDL_atomic_t
{
	int value;
};

inline int SDL_AtomicGet(SDL_atomic_t* pAtomic)
{
	return pAtomic->value;
}

inline void SDL_AtomicSet(SDL_atomic_t* pAtomic, int nValue)
{
	pAtomic->value = nValue;
}
