SNES engine (Super Nintendo S-DSP) - SoundFonts for the BRR conversion
=====================================================================

The engine plays General MIDI on an emulated Super Nintendo sound chip
(S-DSP of blargg's snes_spc 0.9.0): 8 voices, BRR samples in the 64 KB of
the audio RAM, ADSR / GAIN envelopes, the noise generator and the echo with
its 8-tap FIR filter, at 32 kHz.

Variants (button 1, select mode "variant"):

  Built-in                 synthetic samples (one wave per GM family,
                           drums made of noise), always available.
  snes/*.sf2               SoundFonts in this folder and its subfolders,
  soundfonts/*.sf2         then those of the soundfonts folder.

A SoundFont is converted to BRR when the variant is selected (a few
seconds): one sample per GM family of 8 programs (piano, chromatic
percussion, organ, ... sound effects) and 11 drum groups (kick, snare,
toms, hi-hats, cymbals ...), resampled and shortened until everything fits
into the 64 KB together with the echo buffer. All programs of a family
share the sample but keep their own envelope, volume and name. Missing
drum groups use the built-in noise drums.

Small GM SoundFonts (1-8 MB) sound best: the representative sample of a
family is taken from bank 0 (any bank if missing), drums from bank 128.
No SoundFonts are distributed with ACRSynth in this folder; copy your own.

Settings in mt32-pi.cfg, section [snes]: path (this folder), echo_delay
(the echo length reserved in the 64 KB, 0-15 x 16 ms; more echo = less
room for samples), echo_feedback, echo_filter, gain.
MIDI: CC 91 echo send, CC 80 echo delay, CC 81 echo feedback, CC 82 echo
filter (flat, low-pass, high-pass, band-pass).
