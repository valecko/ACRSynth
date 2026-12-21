D-50 engine (Roland D-50, PicoFaceD5) - PCM ROMs and patch banks
================================================================

The engine needs the PCM sample ROMs of your own Roland D-50 (they are
copyrighted by Roland and are not distributed with ACRSynth). Copy them
here; files are recognised by their content (CRC32), any file name works:

  IC30  PCM ROM A  256 KB  CRC32 1461C0FB
  IC29  PCM ROM B  256 KB  CRC32 E50599BF
  or one combined 512 KB image (A followed by B), CRC32 E2AED2D9

Doubled dumps (the same data repeated, e.g. read as a 27C040) are folded
automatically. The program EPROM is not needed. Without the PCM ROMs the
engine stays in the menu as unavailable ("Missing D-50 PCM ROMs").

Patch banks: SysEx bulk dumps (*.syx) of 64 patches (D-50 patch memory,
DT1 messages from 02-00-00) from this folder, sorted by file name, up to
32 banks. Bank = variant (button 1, select mode "variant"), patch 1-64 =
preset; MIDI bank select (CC 0) + program change work too. Without any
bank the 8 built-in presets of PicoFaceD5 are used (Fantasia, Glass
Voices, Soft Pad, Bell Ring, Steel Pluck, Breath Choir, Digital Bass,
Sweep Lead - home-made, not the Roland factory sounds).

Patch edits over SysEx (DT1 to the temporary area 00-00-00, or to the
patch memory) are applied as on a real D-50; edits to the patch memory are
kept only until the next start.

Settings in mt32-pi.cfg, section [pico]: d50_path (this folder), d50_channel
(0 = omni), d50_voices (1-16), d50_gain. The D-50 is an instrument of the
Pico engine (variant "D-50 ...", or [pico] instrument = d50).
