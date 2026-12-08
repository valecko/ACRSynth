//
// obxd_fastmath_end.h
//
// ACRSynth: removes the libm redirections of obxd_fastmath.h after the OB-Xd
// engine headers (no include guard: used once, after <SynthEngine.h>).
//

#undef tan
#undef tanf
#undef atan
#undef expf
