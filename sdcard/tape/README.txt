Tape engine (Mellotron / Chamberlin emulation) - your sample sets
=================================================================

No samples are included: recordings of Mellotron and Chamberlin tapes are
copyrighted. Copy your own sample sets here, one subfolder per set:

  tape/M400 Strings/   Strings G2.wav, Strings G#2.wav, ... Strings F5.wav
  tape/MkII Flute/     C3.wav, C#3.wav, ...
  tape/Chamberlin/     043.wav, 044.wav, ...

Every subfolder is one variant (button 1, select mode "variant"); the folder
name is shown on the display. Up to 32 sets, up to 128 files per set.

  Note         from the file name: the last note name in it, e.g. "C3",
               "F#4", "Bb2", "Fs3" (s = sharp), "Cello A#2 v1", "fl_g2",
               or a plain MIDI note number ("43", "043"); otherwise from the
               "smpl" chunk (unity note), otherwise C4 (60).
               Middle C (note 60) is "C4" by default; for sets named with
               "C3" = note 60 set [tape] middle_c_octave = 3.
               A second file for the same note (e.g. "C3 v2") is skipped.
  Keys         a key without a sample plays the nearest sample transposed
  Formats      PCM 8 / 16 / 24 / 32 bit or 32-bit float, mono or stereo
               (mixed to mono), any sample rate (resampled to 48 kHz)
  Length       up to 12 s per file are loaded; the tape length of the preset
               (8 s like a Mellotron, knob CC 18: 1-12 s) stops the note
  Level        the whole set is scaled together (loudest file to -1 dB), the
               level differences between the keys stay
  Memory       about 1 MB per 10 s of sample (35 keys x 8 s = 27 MB)

Switching to another set loads it from the card (a few seconds).
The folder is set by [tape] path in mt32-pi.cfg, the start-up set by
[tape] set (folder name).
