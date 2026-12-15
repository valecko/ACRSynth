Roland SC-88 / SC-88Pro engine (H8/510 + XP + LSP, ported from MAME)
=====================================================================

Copy the ROMs of the MAME sets sc88 and/or sc88pro here (they are not
distributed). The files are recognised by CRC32, the names do not matter.

SC-88 (firmware 1.04, 1.03, 1.02 or the VL firmware, plus all 4 wave ROMs):

  roland_sc88-control-1.04.ic17    firmware   524 288 bytes, CRC32 979b6c09
  sc88-pcm-ic-325.ic14             wave     2 097 152 bytes, CRC32 f9dd9e49
  sc88-pcm-ic-326.ic8              wave     2 097 152 bytes, CRC32 05f939f2
  sc88-pcm-ic-327.ic7              wave     2 097 152 bytes, CRC32 a6fc7393
  sc88-pcm-ic-328.ic6              wave     2 097 152 bytes, CRC32 7bc514aa

SC-88Pro (firmware 1.04 or 1.02, plus all 5 wave ROMs):

  roland_sc88pro-1.04.ic26         firmware 1 048 576 bytes, CRC32 820824d2
  roland-r01017834-378.ic20        wave     4 194 304 bytes, CRC32 84dfea65
  roland-r01017845-379.ic21        wave     4 194 304 bytes, CRC32 60210227
  roland-r01124778-519.ic22        wave     4 194 304 bytes, CRC32 5f883ddd
  roland-r01124789-520.ic23        wave     4 194 304 bytes, CRC32 ecb4dd39
  roland-r01124790-521.ic24        wave     4 194 304 bytes, CRC32 93541e95

The variant (button 1) switches between the models found here. Another
folder can be set with [sc88] rom_path in mt32-pi.cfg. Without the files the
engine stays in the menu as "Missing SC-88 ROMs".

The emulation needs more than a whole Raspberry Pi 3 core; on the Pi the
engine stays in the menu as "Too slow for Pi 3" and runs only in the Windows
build.
