MIDI file player
================

Copy your MIDI files here, in folders:

  midi/<folder>/*.mid      one subfolder = one item of the folder list
  midi/*.mid               files without a folder are listed as "midi/"

The same folder "midi" on a USB drive is searched too. Extensions .mid .midi
.kar .rmi, standard MIDI files format 0 and 1, max. 8 MB, 512 files in a
folder, 128 folders. Deeper subfolders are not searched.

Button 1 selects the engine that plays the file. Button 2 opens the player and
steps through folder -> file -> playback; buttons 3 / 4 select the folder or
the file, in playback 3 = play and 4 = pause (4 again = back to the start).
About 5 seconds after the start the display shows the 16 MIDI channels as bars.
Button 1 returns to the engine page, the file keeps playing - so you can change
the engine or the preset while it plays.

Multitimbral engines (MT-32, SoundFont, SC-55, XG, OPL3, ...) get the whole
file. Engines with one sound (piano, organ, analog synths, DX7, ...) play all
channels except the drums (channel 10) with the preset you selected.
