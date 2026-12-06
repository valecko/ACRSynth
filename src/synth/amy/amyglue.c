//
// amyglue.c
//
// ACRSynth: thin C layer between the AMY engine core (C++, amycore.cpp) and AMY
// (https://github.com/shorepine/amy, MIT licence), so the C++ side does not
// have to include AMY's C headers. Also provides the platform functions AMY
// expects from its host when neither an MCU audio driver nor miniaudio is used
// (built with -DAMY_NO_MINIAUDIO -DAMY_HOST_MIDI).
//
// This file is part of ACRSynth (mt32-pi fork), GPLv3+.
//

#include "amy.h"
#include "amy_midi.h"

#include "synth/amy/amyglue.h"

// ---------------------------------------------------------------------------
// Host platform layer (no audio device, no MIDI device: ACRSynth owns both)
// ---------------------------------------------------------------------------

void amy_platform_init(void) {}
void amy_platform_deinit(void) {}
void amy_update_tasks(void) { amy_execute_deltas(); }
int16_t* amy_render_audio(void) { return amy_simple_fill_buffer(); }
size_t amy_i2s_write(const uint8_t* buffer, size_t nbytes) { (void)buffer; return nbytes; }

void run_midi(void) {}
void stop_midi(void) {}
void midi_out(uint8_t* bytes, uint16_t len) { (void)bytes; (void)len; }

// Only used by AMY's example sequences (examples.c), which ACRSynth never plays
void delay_ms(uint32_t ms) { (void)ms; }

// ---------------------------------------------------------------------------
// ACRSynth API
// ---------------------------------------------------------------------------

int acr_amy_start(unsigned juno_voices, unsigned dx7_voices)
{
	amy_config_t c = amy_default_config();
	c.audio = AMY_AUDIO_IS_NONE;
	c.midi = AMY_MIDI_IS_NONE;
	c.features.default_synths = 1; // Juno-6 on channel 1, DX7 on 2, drums on 10
	c.features.startup_bleep = 0;
	c.overload_threshold = 0.0f;   // ACRSynth's audio task has its own timing
	amy_start(c);

	// Re-create the polyphonic synths with the requested number of voices
	amy_event e = amy_default_event();
	e.synth = 1;
	e.num_voices = juno_voices;
	e.patch_number = 0;
	amy_add_event(&e);

	e = amy_default_event();
	e.synth = 2;
	e.num_voices = dx7_voices;
	e.patch_number = 128;
	amy_add_event(&e);

	return 1;
}

void acr_amy_stop(void)
{
	amy_stop();
}

void acr_amy_midi(const uint8_t* data, unsigned len)
{
	amy_event_midi_message_received((uint8_t*)data, len, len > 3 ? 1 : 0);
}

const int16_t* acr_amy_render(void)
{
	return amy_simple_fill_buffer();
}

unsigned acr_amy_block_size(void)
{
	return AMY_BLOCK_SIZE;
}

unsigned acr_amy_sample_rate(void)
{
	return AMY_SAMPLE_RATE;
}
