Prophet VS (instrument of the Pico engine, PicoFaceVS) - program banks
======================================================================

Select engine Pico, variant "Prophet VS ..." (or [pico] instrument =
prophetvs in mt32-pi.cfg; the folder is [pico] prophetvs_path).
The instrument needs no ROM: the 95 waves of the VS (32-126) are rebuilt from a
harmonic table that is part of PicoFaceVS, and 127 is noise. Bank
"ACRSynth" holds 16 programs of our own.

Put SysEx dumps of the Prophet VS here (any name ending in .syx). Each file
becomes one bank in the menu (button 1, variant "Prophet VS <file>"):

  F0 01 0A 64 <100 x 164 nibbles> F7   all 100 programs
  F0 01 0A nn <164 nibbles> F7         one program into slot nn (0-99)
  F0 01 0A 7F <32 x 384 nibbles> F7    the 32 user waves (0-31)

A file may hold several messages. Programs that use user waves 0-31 play
silence there unless the file (or a dump sent over MIDI) brings the waves.
The factory banks of the VS are not part of ACRSynth; use your own dumps.
Pro VS Mini patch banks (F0 00 20 32 ...) are not supported.
