M1 engine (Korg M1, PicoFaceM1) - ROM image and banks
=====================================================

The engine plays the M1's own PCM multisounds and reads all its tables
(filter, envelopes, effects, factory programs) from the M1 ROMs. They are
not distributable and not part of ACRSynth: use dumps of your own M1.

1. Put the ROM set in one folder on your PC (names as in PicoFaceM1):

     IC36.bin .. IC39.bin   PCM, low bytes         (4 x 524288 bytes)
     IC40.bin .. IC43.bin   PCM, high bytes        (4 x 524288 bytes)
     IC30.bin               coefficient ROM        (65536 bytes; an IC20 or
                                                    IC26 dump is the same)
     two OS halves          original M1 OS Rev 19  (2 x 65536 bytes, e.g.
                            IC32 = even bytes, IC23 = odd bytes; any names,
                            the converter finds the pair by content)
     M1preld.syx            factory preload, an M1 ALL DATA SysEx dump

   The Plus+1 OS (M1 with the expansion) is laid out differently and is
   refused. PicoFaceM1 gives no checksums; instead the converter checks
   every table it reads (kernel tap sum, pitch, velocity and balance
   tables, effect compiler code), so a wrong or damaged file is reported
   instead of converted.

2. Convert it once (Python 3, no extra modules):

     python tools/m1_extract/m1_make_sd.py <ROM folder> <this folder>

   It writes m1rom.bin (4 325 xxx bytes): the 4 MB PCM, the tables and the
   factory programs, combinations and drum kits.

3. Optional banks: *.syx files of the M1 in this folder, each one variant
   (button 1, select mode "variant") after "Factory": ALL DATA (50h),
   ALL PROGRAM (4Ch, 16 350 bytes, e.g. the program banks from
   presetpatch.com) or ALL COMBINATION (4Dh) dumps, also several in one
   file. Parts missing in a file come from the factory memory.

Presets: P00-P99 programs, C00-C99 combinations. Program and combination
dumps (40h / 49h) sent over MIDI play at once (name P** / C**).

Settings in mt32-pi.cfg, section [pico]: m1_path (this folder), m1_voices
(1-16), m1_gain. The M1 is an instrument of the Pico engine (variant
"M1 ...", or [pico] instrument = m1).

Without m1rom.bin the M1 stays in the Pico variants as "M1 N/A"; the
other instruments and engines are not affected.
