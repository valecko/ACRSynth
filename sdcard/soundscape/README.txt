Ensoniq SoundScape S-2000 engine (86Box emulator)
==================================================

Copy your own files here (they are not distributed):

  ensoniq.2m     2 MB sample ROM of the card (2097152 bytes), the same file as
                 86Box roms/sound/ensoniq/soundscape/ensoniq.2m (dumped from
                 the card, e.g. with the dumper from os2museum.com)

  On-board processor code from the official Ensoniq SoundScape driver
  (e.g. the DOS driver sndscape.zip; the same files the Linux ALSA driver loads):
  scope.cod      bootblock (reports which code version the card needs)
  sndscape.co0 .. sndscape.co4
                 code versions (the bootblock selects one), or
  sndscape.cod   optional single code file (used without scope.cod)

At least ensoniq.2m and one sndscape.co? / sndscape.cod are needed. With
scope.cod the code version is chosen like on the real card (sndscape.co<version>,
otherwise sndscape.cod); without it sndscape.cod, or the first sndscape.co? found.
Upper or lower case file names both work on the SD card.

Without these files the engine stays switched off (log: "SoundScape init
failed"); the other engines are not affected.
