Yamaha OPL4 General MIDI engine (YMF278B + YRW801, 86Box GM player + ymfm)
===========================================================================

Copy your own file here (it is not distributed):

  yrw801.rom     YRW801-M General MIDI wavetable ROM of the OPL4, exactly
                 2 MB (2097152 bytes), the same file as 86Box
                 roms/sound/yamaha/yrw801.rom (dumped from an OPL4 card such
                 as the SW20 / SoundMan Wave or the OPL4-ML daughterboard)

Upper or lower case file names both work on the SD card. The folder is set by
[opl4] rom_path in mt32-pi.cfg.

Without this file (or with a different size) the engine stays switched off
(log: "OPL4 init failed"); the other engines are not affected.
