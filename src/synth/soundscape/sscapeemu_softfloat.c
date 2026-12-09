//
// sscapeemu_softfloat.c
//
// ACRSynth: SoundScape engine – compiles the unchanged 86Box source softfloat/softfloat.c
// (external/86Box/src/sound, commit pinned in docker/fetch_86box.sh). Musashi is
// MIT (softfloat: SoftFloat 2b), es5506 is MAME's BSD-3-Clause chip ported by 86Box.
// Include paths: Kernel.mk / win/Makefile / tests/soundscape (SSCAPEEMU_FLAGS).
//
#include "softfloat/softfloat.c"
