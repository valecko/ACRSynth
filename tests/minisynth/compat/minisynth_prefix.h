// Host test: glibc declares rand_r() in <stdlib.h>, MiniSynth defines its own static
// rand_r() in src/math.h. Include stdlib first, then rename MiniSynth's version.
#include <cstdlib>
#define rand_r minisynth_rand_r
