MIDIverb engine - DSP microcode ROMs
====================================

The MIDIverb engine emulates the DSP of the Alesis MIDIverb (1986) with the
code of MAME (src/mame/alesis/midiverb.cpp). The DSP runs the effect programs
from its microcode ROM, which is copyrighted by Alesis and NOT included.
Put your own dumps into this folder (file names as in MAME):

  File                  Size            CRC32     Set (variant)
  mvobj_2-6-86.u51      32768 (27256)   1aa25250  MIDIverb (63 programs)
  midifex_7-17-86.u51   16384 (27128)   098cc1b4  MIDIFEX (63 programs)

At least one file is needed. A 32 KB MIDIverb dump uses its upper half (A14
is tied high on the board); a 16 KB dump of the same "MVOBJ 2-6-86" chip is
accepted too. Another CRC32 is only reported in the log.

The 80C31 firmware ROM (mvop_4-7-86.u54) is NOT needed: the engine selects
the program itself (buttons, MIDI program change, CC 106).

Without a ROM the engine stays in the menu as "Missing MIDIverb ROM".
