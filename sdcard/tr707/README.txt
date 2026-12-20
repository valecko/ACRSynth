TR707 engine (Roland TR-707 rhythm composer, 1985) - voice ROMs
================================================================

The engine emulates the sound circuits of the TR-707 (ported from MAME,
roland_tr707.cpp, tr707_audio_device) and plays them over MIDI; the HD6303
firmware is not needed. The voice ROMs are not freely distributable and are
NOT part of ACRSynth: copy your own dumps here (the file names of the MAME
set "tr707", 32768 bytes each):

  file                          sounds                         CRC32
  hn61256p_c71_15179694.ic34    bass, snare, toms (IC34)       a196489b
  hn61256p_c72_15179695.ic35    hihat, rim/cowbell, clap/tamb  b05302e5
  hn61256p_c73_15179696.ic19    crash cymbal (IC19)            b0bea07f
  hn61256p_c74_15179697.ic22    ride cymbal (IC22)             9411943a

All 4 files are required ("Missing TR-707 ROMs" otherwise, the log lists
the missing ones). A file with another CRC32 is used with a warning. The
firmware ROM (os_rom_firmware.ic13) is not needed. The TR-727 (Latin
percussion) uses other voice ROMs that are not dumped in MAME.

MIDI (mt32-pi.cfg, section [tr707]: path, channel, preset, gain):
  channel 10 (channel = 0: all channels), velocity = accent level,
  program change = kit:
    0 "GM kit"       General MIDI drum map, original stereo panning
    1 "GM mono kit"  the same, all sounds centred
    2 "TR-707 pads"  key 36 + n = pad n + 1: Bass 1, Bass 2, Snare 1,
                     Snare 2, Low/Mid/Hi tom, Rimshot, Cowbell, Handclap,
                     Tambourine, Closed hihat (2x), Open hihat, Crash, Ride
  CC 102-109 tuning (bass, snare, toms, rimshot/cowbell, handclap/
  tambourine, hihat, crash, ride; 64 = original, +-12 semitones),
  CC 110-117 mixer faders (same groups), CC 118 or CC 7 = master volume.
