FM Chips engine: YM2608 (OPNA) rhythm ROM
=========================================

Optional: copy your own file here (it is not distributed):

  ym2608_adpcm_rom.bin   internal rhythm ROM of the YM2608 (six ADPCM-A drums:
                         bass drum, snare, top cymbal, hi-hat, tom, rim shot),
                         exactly 8 KB (8192 bytes), the same file as 86Box
                         roms/sound/yamaha/ym2608_adpcm_rom.bin and MAME
                         (CRC32 23C9E0D8)

Upper or lower case file names both work on the SD card.

With this file the YM2608 variant plays MIDI channel 10 from the chip's own
rhythm sounds. Without it (or with a different size) the YM2608 drums use FM
and the SSG noise like the other OPN chips; nothing else changes.
