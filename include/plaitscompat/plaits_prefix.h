//
// plaits_prefix.h
//
// ACRSynth: forced include (-include) for the unchanged Plaits / stmlib sources.
// - With -DTEST, plaits/user_data.h uses printf() without including <cstdio>.
// - The kernel is built with -std=c++14, where newlib's <math.h> does not define
//   M_PI (a POSIX extension), which stmlib and Plaits use.
//

#ifndef _plaits_prefix_h
#define _plaits_prefix_h

#include <cmath>
#include <cstdio>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

#endif
