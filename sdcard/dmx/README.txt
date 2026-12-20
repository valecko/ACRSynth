DMX engine (Oberheim DMX, 1981) - sample EPROMs
===============================================

The engine emulates the voice cards and the mixer of the DMX (ported from
MAME, oberheim/dmx.cpp) and plays them over MIDI; the Z80 firmware is not
needed. The sample EPROMs are not freely distributable and are NOT part of
ACRSynth: copy your own dumps here (the file names of the MAME set "obdmx",
4096 bytes each):

  file               voice card                       CRC32
  21kick.u7          bass                             3ab63275
  snare6.u7          snare                            eca57ad7
  hat1a.u7           hihat                            36e934f9
  stom5.u7           small toms (Tom 1-3)             e8022d72
  sfltom2.u7         large toms (Tom 4-6)             f5b48db0
  stik.u7            perc 1 (tambourine / rimshot)    61af39e3
  shake6.u7          perc 2 (shaker / claps)          00549f07
  crash1.u12         cymbal: crash 1/4                40d584af
  crash2.u11         cymbal: crash 2/4                8daf2447
  crash3.u10         cymbal: crash 3/4                4a41c86d
  crash4.u9          cymbal: crash 4/4                b30876a9
  ride2a1.u8         cymbal: ride 1/4                 17c960e8
  ride2a2.u7         cymbal: ride 2/4                 5b2198d0
  ride2a3.u6         cymbal: ride 3/4                 4f67cacb
  ride2a4.u5         cymbal: ride 4/4                 25656751

All 15 files are required ("Missing DMX ROMs" otherwise, the log lists the
missing ones). A file with another CRC32 is used with a warning. The
firmware EPROMs (dmx_*.u17, dmx_*.u18) are not needed.

MIDI (mt32-pi.cfg, section [dmx]: path, channel, preset, gain):
  channel 10 (channel = 0: all channels), velocity selects the variant
  (bass and snare: < 48 = 1, < 96 = 2, else 3; ride, tambourine, shaker:
  >= 64 = 2; closed hihat >= 96 = accent), program change = kit:
    0 "GM kit"         General MIDI drum map 35-82, mono output
    1 "GM stereo kit"  the same with the stereo output of the DMX
    2 "DMX keys"       key 36 + n = the n-th sound of the front panel:
                       Bass 1-3, Snare 1-3, Hihat closed / accent / open,
                       Tom 1-6, Ride 1, Ride 2, Crash, Tamb 1-2, Rimshot,
                       Shake 1-2, Claps
  CC 102-109 pitch trimmers, CC 110-117 volume faders (both in the order
  bass, snare, hihat, tom 1, tom 2, cymbal, perc 1, perc 2), CC 118 or
  CC 7 = master volume.
