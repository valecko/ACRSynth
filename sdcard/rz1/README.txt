RZ1 engine (Casio RZ-1 sampling rhythm composer, 1986) - sound ROMs
====================================================================

The engine emulates the two uPD934G PCM chips of the RZ-1 (ported from
MAME, rz1.cpp and upd934g.cpp) and plays them over MIDI; the uPD7811
firmware is not needed. The sound ROMs are not freely distributable and are
NOT part of ACRSynth: copy your own dumps here (the file names of the MAME
set "rz1", 32768 bytes each):

  file           sounds                                      CRC32
  sound_a.cm5    toms 1-3, bass drum, snare, rimshot, hihat  c643ff24
  sound_b.cm6    claps, ride, cowbell, crash                 ee5b703e

Both files are required ("Missing RZ-1 ROMs" otherwise). A file with
another CRC32 is used with a warning. The CPU and program ROMs
(upd7811g-120.bin, program.bin) are not needed. The start addresses of the
sounds come from the published ROM layout (the firmware is not emulated).

Samples 1-4 (the sampling function of the RZ-1) are optional WAV files in
this folder: sample1.wav, sample2.wav, sample3.wav, sample4.wav (PCM, 8 or
16 bit, mono or stereo, any rate; resampled to 20 kHz 8-bit, at most 4096
samples = 0.2 s each, longer files are cut). Missing files stay silent.

MIDI (mt32-pi.cfg, section [rz1]: path, channel, preset, gain):
  channel 10 (channel = 0: all channels), velocity 100-127 = accent,
  program change = kit:
    0 "GM kit"         General MIDI drum map, mono like the original;
                       samples 1-4 on keys 60-63
    1 "GM stereo kit"  the same with a stereo spread (drummer's view)
    2 "RZ-1 pads"      key 36 + n = sound button n + 1: Tom 1-3, Bass
                       drum, Rimshot, Snare, Closed hihat, Open hihat,
                       Claps, Ride, Cowbell, Crash, Sample 1-4
  Sounds on the same chip channel cut each other like on the original
  (tom 1/2, tom 3/bass, rim/snare, hihats, claps/ride, cowbell/crash,
  samples 1/2, samples 3/4).
  CC 102-109 tuning (bass, snare, rimshot, toms, hihat, claps, cowbell,
  cymbals; 64 = original, +-12 semitones), CC 110-117 volumes (bass,
  snare, rimshot, toms, hihat, claps + cowbell, cymbals, samples),
  CC 118 or CC 7 = master volume.
