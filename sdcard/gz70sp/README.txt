Casio GZ-70SP engine (GT913 emulation ported from MAME)
=======================================================

Copy romsxgm.bin here (it is not distributed). The file comes from the Casio
SW-10 software synthesizer (LANA Lite, 1997): 2 097 152 bytes,
CRC32 c392cf89, SHA1 93ebe213ea7a085c67d88974ed39ac3e9bf8059b - the same
file MAME uses for the gz70sp machine. It holds the GZ-70SP firmware and all
samples.

  gz70sp/romsxgm.bin

Another folder can be set with [gz70sp] rom_path in mt32-pi.cfg. Without the
file the engine stays in the menu as "Missing gz70sp rom".
