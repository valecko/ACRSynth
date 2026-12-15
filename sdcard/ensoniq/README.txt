Ensoniq VFX / VFX-SD / SD-1 / SD-1 32 engine (68000 + ES5505 OTIS + ES5510 ESP,
ported from MAME)
===============================================================================

Copy the ROMs of each model into its own subfolder (they are not distributed).
File names as in the MAME sets vfx, vfxsd, sd1 and sd132:

  vfx/     vfx230-high.bin + vfx230-low.bin   firmware 2.30 (or vfx210b-*)
           u14.bin, u15.bin, u16.bin          wave ROMs, 512 KB each
  vfxsd/   vfxsd_200_upper.bin + _lower.bin   firmware 2.00 (or vfxsd_133_*)
           u57.bin, u58.bin, u60.bin          wave ROMs, 512 KB each
  sd1/     sd1_21_300b_upper.bin + _lower.bin firmware 3.00b
           u34.bin, u35.bin, u36.bin          wave ROMs, 512 KB each
           u37.bin, u38.bin                   wave ROMs, 1 MB each
  sd132/   sd1_410_hi.bin + sd1_410_lo.bin    firmware 4.10 (or sd1_32_402_*)
           u34.bin ... u38.bin                as sd1

Only the models whose files are present appear as variants (button 1).
Another folder can be set with [ensoniq] rom_path in mt32-pi.cfg. Without any
files the engine stays in the menu as "Missing Ensoniq ROMs".
