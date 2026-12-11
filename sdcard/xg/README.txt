Yamaha XG engine (DB50XG / MU10 / MU50, H8/300H + SWP00 ported from MAME)
========================================================================

Copy the ROMs here (they are not distributed). File names as in MAME:

  Firmware (at least one model, 524 288 bytes each):
    xr253a0.ic7     DB50XG   CRC32 6c2a2c49
    xs289a0.ic07    MU10     CRC32 6438c5a7
    xr174c0.ic7     MU50     CRC32 902520a4

  Wave ROM (one set is enough, the content is the same):
    xr709a0.ic11                 4 194 304 bytes, CRC32 4261c0bc (MU10)
    xq730b0.ic9 + xq731b0.ic10   2 x 2 097 152 bytes, CRC32 d4adbc7e, 7b68f475 (DB50XG)
    xq057c0.ic18 + xq058c0.ic19  2 x 2 097 152 bytes, same content (MU50)

Every model with its firmware here becomes a variant (button 1). The model at
power-on is set with [xg] model, another folder with [xg] rom_path in
mt32-pi.cfg. Without the files the engine stays in the menu as
"Missing XG ROMs".
