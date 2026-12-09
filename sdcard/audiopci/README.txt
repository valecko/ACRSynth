AudioPCI engine (Ensoniq AudioPCI / Creative SB PCI64 / SB128) - ECW banks
==========================================================================

Copy the ECW wavetable banks of the AudioPCI driver here (they are part of
the Ensoniq / Creative drivers and are not distributed):

  eapci2m.ecw   2 MB bank   (about 2.2 MB)
  eapci4m.ecw   4 MB bank   (about 5.0 MB)
  eapci8m.ecw   8 MB GM/GS bank (about 8.3 MB)

They are installed with the Windows 9x / 2000 drivers of the Ensoniq
AudioPCI, Sound Blaster AudioPCI 64V, Sound Blaster PCI64 / PCI128 and
SB128 (usually in C:\WINDOWS\SYSTEM). Any file with the extension .ecw
works; upper or lower case file names both work. The folder is set by
[audiopci] path in mt32-pi.cfg.

Each bank becomes one variant (button 1, select mode "variant"); the
largest one is loaded at start-up. Presets are the 128 General MIDI
programs on MIDI channel 1. The whole bank is loaded into memory (8 MB for
the 8 MB bank); switching banks takes a moment.

Without any bank the engine stays in the menu as "Missing eapci*.ecw"; the
other engines are not affected.
