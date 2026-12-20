LinnDrum engine (Linn LM-2 LinnDrum, 1982) - sample EPROMs
==========================================================

The engine emulates the sound circuits of the LinnDrum (ported from MAME,
linndrum_audio_device) and plays them over MIDI; the Z80 firmware is not
needed. The sample EPROMs are not freely distributable and are NOT part of
ACRSynth: copy your own dumps here (the file names of the MAME set
"linndrum", 4096 bytes each):

  file               sound              CRC32
  tamb1.tamb.u25     tambourine         0309eba3
  cbsa.u26           cabasa             (no dump, optional)
  clps.u27           claps              (no dump, optional)
  cwbl1.cwbl.u28     cowbell            819d4a2c
  bass.u29           bass drum          (no dump, optional)
  hat1a.hat1.u30     hihat 1/4          20b35416
  hat1b.hat2.u31     hihat 2/4          fb4b3bac
  hat1c.hat3.u32     hihat 3/4          62d1e667
  hat1d.hat4.u33     hihat 4/4          01819ab1
  ride1a.rid1.u9     ride 1/8           3d0a852f
  ride1b.rid2.u10    ride 2/8           5bb0e082
  ride1c.rid3.u8     ride 3/8           fa48f0e3
  ride1d.rid4.u7     ride 4/8           3a8b4133
  ride1e.rid5.u6     ride 5/8           e30dc9a2
  ride1f.rid6.u5     ride 6/8           ba63cc66
  ride1g.rid7.u4     ride 7/8           d5e24b3e
  ride1h.rid8.u3     ride 8/8           4ac922bb
  crsh1a.crs1.u14    crash 1/8          85ce8dc5
  crsh1b.crs2.u13    crash 2/8          3681d6f0
  crsh1c.crs3.u12    crash 3/8          ff1a4d87
  crsh1d.crs4.u15    crash 4/8          7f623944
  crsh1e.crs5.u16    crash 5/8          851c306a
  crsh1f.crs6.u17    crash 6/8          2fee35fe
  crsh1g.crs7.u18    crash 7/8          53f939bb
  crsh1h.crs8.u11    crash 8/8          7b9f55c2
  sstk1.sstk.u78     sidestick          61af39e3
  snar9.snar.u79     snare              83478583
  cnga1a.cga1.u66    congas 1/2         1a579539
  cnga1b.cga2.u67    congas 2/2         02434d69
  tom6a.tom1.u68     toms 1/2           75f83e43
  tom6b.tom2.u69     toms 2/2           c7633ca4

The 28 dumped files are required ("Missing LinnDrum ROMs" otherwise, the
log lists the missing ones). A file with another CRC32 is used with a
warning. The cabasa, claps and bass drum EPROMs are not dumped in MAME:
without them these sounds stay silent; if you have them, put them here
under the names above and they are used. The firmware EPROMs (ld_2.1_*)
are not needed.

MIDI (mt32-pi.cfg, section [linndrum]: path, channel, preset, gain):
  channel 10 (channel = 0: all channels), velocity >= 64 = the louder
  variant (snare: 3 levels), program change = kit:
    0 "GM kit"         General MIDI drum map 35-70, all sounds centred
    1 "GM stereo kit"  the same with a stereo spread (drummer's view)
    2 "LinnDrum keys"  key 36 + n = the n-th sound of the front panel:
                       Bass 1, Bass 2, Snare 1-3, Sidestick, Hihat 1,
                       Hihat 2, Hihat open, Hi/Mid/Lo tom, Ride 1-2,
                       Crash, Cabasa 1-2, Tamb 1-2, Hi/Lo conga, Cowbell,
                       Claps
  CC 102-109 tuning trimmers (snare, hi/mid/lo tom, hi/lo conga, hihat
  decay, tuning of the other sounds), CC 110-117 mixer volumes (bass,
  snare, sidestick, hihat, toms, cymbals, congas, percussion), CC 118 or
  CC 7 = master volume.
