//
// aeolus_prefix.h
//
// ACRSynth: forced include (-include) for the unchanged Aeolus sources.
// - The kernel is built with -std=c++14, where newlib's <math.h> does not
//   define M_PI (rankwave.cc, reverb.cc).
// - Rngen::init(0) seeds the random generator with time(0); its static instance
//   (Pipewave::_rgen) is constructed before the Circle timer exists. A fixed
//   seed also makes the generated pipe waves (random detune, instability)
//   reproducible. <time.h> is included first so that its declaration is not
//   touched by the macro.
//

#ifndef _aeolus_prefix_h
#define _aeolus_prefix_h

#include <cmath>
#include <time.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

#define time(p) (static_cast<time_t>(0x41454f4c))

#endif
