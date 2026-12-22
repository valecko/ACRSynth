Roland JV-880 engine (only in kernels built with JV880=1)
=========================================================

The same ROMs are used by the JV-880 instrument of the Pico engine (PicoFaceJV,
in every kernel; it needs only jv880_rom2.bin and the two wave ROMs, version
1.0.0 or 1.0.1). Its folder is set by [pico] jv880_path (default jv880).

Copy your own Roland JV-880 ROM dumps here (they are not distributed):

  jv880_rom1.bin       32 KB
  jv880_rom2.bin       256 KB, firmware version 1.0.0 (1.0.1 does not start
                       with the emulator's intro patch)
  jv880_waverom1.bin   2 MB
  jv880_waverom2.bin   2 MB

jv880_nvram.bin (32 KB, the battery-backed memory) is optional: without it the
engine runs Utility -> Factory preset on the first start and writes the file.
