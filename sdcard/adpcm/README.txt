ADPCM engine (arcade lo-fi sampler) - sample ROMs
=================================================

The engine plays the sample ROMs of arcade boards on the ADPCM / PCM sample
chips ported from MAME. The ROMs are not freely distributable and are NOT
part of ACRSynth: copy dumps of boards you own here, one subfolder per ROM
set (the subfolders are the variants of the engine, button 1):

  adpcm/
    final fight/        <- ROM set "final fight"
      ff_18.11c         <- ROM file(s), joined in name order
      ff_19.12c
      set.txt           <- optional: chip and clock (see below)
    double dragon/
      21j-6             <- MSM5205 stream ROMs
      21j-7
      set.txt
      samples.txt       <- optional: list of the samples in the stream

Use the sound ROM region of the MAME set (the one that MAME loads into the
chip: "oki", "upd", "adpcm", "ymz", "k053260", "segapcm" or similar). Only the
sample data is used: no CPU, no sound program.

Chips
-----

  chip=       table in ROM  voices / chip  rate                    examples
  okim6295    yes (phrases)  4             clock / 132 (pin7=high)  Street Fighter II, Final Fight
                                           or / 165 (pin7=low)      (CPS1), Raiden, NBA Jam
  upd7759     yes (header)   1             640 kHz clock, rate in   Sega System 16 (Altered Beast,
                                           the sample blocks        Shinobi), TMNT (speech)
  msm5205     no (stream)    1             rate= (384 kHz / 48 =    Double Dragon, Rygar
                                           8000 Hz)
  msm6258     no (stream)    1             rate= (15625 Hz)         Sharp X68000 ADPCM
  ymz280b     no             1             rate= (16000 Hz)         Cave shooters (ESP Ra.De.,
                                                                    Guwange, Dangun Feveron)
  k053260     no             1             rate= (16000 Hz)         Konami (The Simpsons, Sunset
  k053260pcm                                                        Riders, TMNT 2)
  segapcm     no             1             rate= (15625 Hz)         Out Run, Space Harrier

(The examples are for orientation only: check the sound chips of the board
in MAME.) Without set.txt the chip is detected from the ROM: a uPD7759 header
("nn 5A A5 69 55" at the start), a samples.txt (= msm5205), a valid OKIM6295
phrase table (8 bytes per phrase at the start), otherwise msm5205 with the
samples found between the padding (runs of 256 or more equal bytes).

set.txt (key = value, # comments; all optional)
-----------------------------------------------

  chip = okim6295      okim6295, upd7759, msm5205 (also msm6585), msm6258,
                       ymz280b, k053260, k053260pcm, segapcm
  name = Final Fight   name shown on the display (default: folder name)
  clock = 1000000      chip clock in Hz (okim6295 1000000, upd7759 640000)
  pin7 = high          okim6295: high = clock / 132, low = clock / 165
  rate = 8000          sample rate in Hz of the chips without a table
  bits = 10            msm5205: DAC bits (10, the MSM6585 has 12);
                       msm6258: 10 or 12
  nibble = high        order of the 4-bit samples in a byte (msm5205:
                       depends on the board, high = high nibble first)
  rom = ff_18.11c      ROM files in this order (repeat the line); default:
  rom = ff_19.12c      all files except *.txt and *.md in name order

samples.txt (chips without a table)
-----------------------------------

One sample per line: offset length [note] [rate] [name...]. Numbers are
decimal or hex (0x...), offset and length in bytes of the joined ROM, note =
MIDI note number for the "Sample map" preset (- = none), rate = sample rate of
this sample (- = rate from set.txt). Example:

  # offset  length  note  rate  name
  0x0000    0x1a00  36    -     kick
  0x1a00    0x0c00  38    -     snare
  0x2600    0x3000  -     6000  voice "go"

K053260: the offsets are the start addresses written by the game (playback
begins one byte later, as on the chip).

Playing
-------

Presets (button 1, program change):
  1 Phrases from C1   C1 (note 24) = first phrase (okim6295 phrase 1, upd7759
                      sample 0, first sample of samples.txt), C#1 the next...
  2 Phrase = note     phrase number = note number
  3 Pitched phrase    one phrase (knob 8 / CC 104 picks it from the valid
                      ones) played chromatically, C4 = original pitch
  4 Sample map        notes from samples.txt (only if it has notes)

Velocity = volume (okim6295: the 3 dB attenuation steps of the chip). The
phrases play to their end like on the arcade board (one-shot); with release
(knob 4 / CC 72) above 0 note off fades them out. Knobs: 1 filter, 2 chip
clock (pitch and speed, +-1 octave), 3 bit crush, 4 release, 5 attack,
6 phrase shift, 7 ROM bank (okim6295 256 KB, upd7759 128 KB windows),
8 phrase of the Pitched preset; faders 1 volume, 2 expression.

The ROM sets are never committed to git and are not copied to out\sdcard.
