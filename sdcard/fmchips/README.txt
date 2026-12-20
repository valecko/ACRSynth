FM Chips engine: YM2608 (OPNA) rhythm ROM and YM2610 (OPNB) drum samples
=========================================================================

Optional: copy your own files here (they are not distributed):

  ym2608_adpcm_rom.bin   internal rhythm ROM of the YM2608 (six ADPCM-A drums:
                         bass drum, snare, top cymbal, hi-hat, tom, rim shot),
                         exactly 8 KB (8192 bytes), the same file as 86Box
                         roms/sound/yamaha/ym2608_adpcm_rom.bin and MAME
                         (CRC32 23C9E0D8)

  ym2610_adpcma.bin      own ADPCM-A drum set of the YM2610 variant (six samples
                         in the order BD, SD, TOP, HH, TOM, RIM), made from WAV
                         files with tests/fmchips/wav2adpcma.py, at most 1 MB

Upper or lower case file names both work on the SD card.

With ym2608_adpcm_rom.bin the YM2608 variant plays MIDI channel 10 from the
chip's own rhythm sounds. Without it (or with a different size) the YM2608
drums use FM and the SSG noise like the other OPN chips; nothing else changes.

The YM2610 variant plays MIDI channel 10 on its ADPCM-A channels from
ym2610_adpcma.bin; without that file from the six sounds of
ym2608_adpcm_rom.bin; without both from FM and the SSG noise. Sample ROMs of
Neo Geo games are not supported (they have no fixed drum layout).
