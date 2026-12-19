GUS engine (Gravis UltraSound, GF1 chip) - patch sets
=====================================================

The GF1 chip only plays samples from the 1 MB RAM of the card; General MIDI
came from the Gravis patches (*.pat, format GF1PATCH110) that the driver
loaded into it. Copy here a patch set (nothing of this is distributed with
ACRSynth):

  *.cfg          TiMidity configuration (bank 0 and drumset 0, "dir",
                 "source", options amp= pan= note= keep= strip=).
                 Example: freepats (GPL-2.0+, freepats.zenvoid.org):
                 copy freepats.cfg and the folders Tone_000 and Drum_000.
  ultrasnd.ini   Gravis driver set ([Melodic Patches] / [Drum Patches]),
                 the patches next to it or in the folder midi/
                 (e.g. the original ULTRASND\MIDI patches of your card).

Each .cfg / .ini file becomes one variant (button 1, select mode "variant"),
sorted by name; the first set that loads is used at start-up. Presets are
the 128 General MIDI programs on MIDI channel 1; drums play on channel 10.
Patches are loaded into the 1 MB card RAM on demand (program change,
note-on); the least recently used ones are dropped, as with the Gravis
driver.

Settings in mt32-pi.cfg, section [gus]: path (this folder), voices (14-32
active voices: 14 = 44.1 kHz, 24 = 25.7 kHz, 32 = 19.3 kHz, like the real
chip), gain.

Without a set the engine stays in the menu as "Missing GUS patches"; the
other engines are not affected.
