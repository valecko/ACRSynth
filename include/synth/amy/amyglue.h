//
// amyglue.h
//
// ACRSynth: C interface to AMY used by the C++ engine (see amyglue.c).
//
// This file is part of ACRSynth (mt32-pi fork), GPLv3+.
//

#ifndef _amyglue_h
#define _amyglue_h

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

// Starts AMY without audio/MIDI devices; Juno-6 synth on MIDI channel 1, DX7 on 2,
// GM drums on 10
int acr_amy_start(unsigned juno_voices, unsigned dx7_voices);
void acr_amy_stop(void);

// One complete MIDI message (short message or SysEx F0..F7)
void acr_amy_midi(const uint8_t* data, unsigned len);

// Renders one block: interleaved stereo int16, acr_amy_block_size() frames
const int16_t* acr_amy_render(void);

unsigned acr_amy_block_size(void);
unsigned acr_amy_sample_rate(void);

#ifdef __cplusplus
}
#endif

#endif
