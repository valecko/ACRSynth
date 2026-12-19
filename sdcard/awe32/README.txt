AWE32 engine (Creative Sound Blaster AWE32 / AWE64, E-mu EMU8000) - ROM and banks
================================================================================

The EMU8000 chip only plays samples; General MIDI came from the SoundFont bank
that the AWE32 driver loaded into it. Copy here (nothing of this is
distributed with ACRSynth):

  *.sf2        SoundFont 2 banks. A bank with its own samples (for example
               a GM bank made for the AWE32 / AWE64, up to 28 MB) is loaded
               into the chip RAM and needs nothing else.
  AWE32.RAW    1 MB GM sample ROM of the card (1048576 bytes; dumps with
               1048574 bytes from AWE-DUMP also work). Needed only by banks
               whose samples are in the ROM, e.g. SYNTHGM.SF2 of the AWE32
               driver (the original GM sound of the card).

SoundFont 1 banks (*.SBK of the first AWE32 drivers) are not supported:
convert them to .sf2 first.

Each .sf2 file becomes one variant (button 1, select mode "variant"), sorted
by name; the first bank that loads is used at start-up. Presets are the 128
General MIDI programs on MIDI channel 1; drums play on channel 10. Reverb and
chorus type: [awe32] reverb / chorus in mt32-pi.cfg. The folder is set by
[awe32] path.

Without a playable bank the engine stays in the menu as "Missing AWE32.RAW"
(or "Missing SF2 bank" if only the ROM is there); the other engines are not
affected.
