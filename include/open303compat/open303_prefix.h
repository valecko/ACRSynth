//
// open303_prefix.h
//
// ACRSynth: forced include (-include) for the unchanged Open303 sources, which were
// written for MSVC and rely on <cstring> (memcpy/memmove) and <climits> (INT_MAX)
// being pulled in indirectly.
//

#ifndef _open303_prefix_h
#define _open303_prefix_h

#include <climits>
#include <cstring>

#endif
