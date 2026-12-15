Home Keys engine (Casio and Yamaha home keyboards, ported from MAME)
=====================================================================

Copy the ROMs here (they are not distributed). File names as in MAME:

    msm538002e-t6gs.lsi2        CTK-551 (2000)   1 048 576 bytes, CRC32 66fc34cd
    mx23c1610mc-12ca62.lsi3     CTK-601 (1997)   2 097 152 bytes, CRC32 23ae6ab1
    mx23c1610mc-12ca20.lsi104   CTK-630 (1995)   2 097 152 bytes, CRC32 69ebc7e5
    mx23c8100pc-12ca19.lsi102   CTK-530 (1995)   1 048 576 bytes, CRC32 961bff85
    mx23c8100mc-12ca17.lsi303   AP-10   (1995)   1 048 576 bytes, CRC32 39caa214
    yamaha6301y0a72.ic1         PSR-11  (1986)      16 384 bytes, CRC32 83937c8a
    xc194a0_31y0b61p.ic1        PSS-170 (1986)      16 384 bytes, CRC32 b7601a8f
    xl561a00.ic4                PSR-150 (1992)     524 288 bytes, CRC32 ccb11ccf

The Yamaha keyboards have no MIDI: notes press the keys (no velocity, lowest
key = MIDI note 36) and program change presses the voice buttons.

Every model with its ROM here becomes a variant (button 1). The model at
power-on is set with [homekeys] model, another folder with [homekeys] rom_path
in mt32-pi.cfg. Without a ROM the engine stays in the menu as
"No Home Keys ROM".
