reface DX (instrument of the Pico engine, PicoFaceDX) - voice banks
===================================================================

Select engine Pico, variant "reface DX ..." (or [pico] instrument =
refacedx in mt32-pi.cfg; the folder is [pico] refacedx_path).
The instrument needs no ROM. Bank "Factory" holds the 32 factory voices of
the Yamaha reface DX (program change 0-31).

Put voice files of the reface DX here (any name ending in .syx), e.g. voices
saved from Soundmondo or a voice bulk dump of the instrument. Each file
becomes one bank in the menu (button 1, variant "reface DX <file>"); a file
may hold several voices (up to 128):

  F0 43 0n 7F 1C 00 04 05 0E 0F 00 .. F7    bulk header
  F0 43 0n 7F 1C 00 2A 05 30 00 00 .. F7    common block (38 bytes)
  F0 43 0n 7F 1C 00 20 05 31 0o 00 .. F7    operator o = 0-3 (28 bytes)
  F0 43 0n 7F 1C 00 04 05 0F 0F 00 .. F7    bulk footer

A voice counts only with the common block and all four operators; blocks
with a wrong checksum are skipped. Voices sent over MIDI (SysEx) are not
received.
