//
// stk_prefix.h
//
// ACRSynth: forced include (-include) for the unchanged STK sources and the STK
// engine files. The kernel is built with -std=c++14, where newlib's <math.h>
// does not define the POSIX constants M_PI / M_SQRT1_2 used by STK (BiQuad.h).
//

#ifndef _stk_prefix_h
#define _stk_prefix_h

#include <cmath>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

#ifndef M_SQRT1_2
#define M_SQRT1_2 0.70710678118654752440
#endif

#endif
