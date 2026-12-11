Tone banks for the "cz101" engine (Casio CZ phase distortion)
==============================================================

Copy SysEx tone banks (*.syx) into this folder. A file may contain any number
(up to 64) of tone messages:
  - CZ-101 / CZ-1000 / CZ-3000 / CZ-5000 tone dump: 263 bytes (reply to a
    "send" request, F0 44 00 00 7n 30 ...) or 264 bytes (F0 44 00 00 7n 20 pp)
  - CZ-1 tone with its name: 295 or 296 bytes
Tones without a name are listed as "Tone 01", "Tone 02", ...

Banks are sorted by file name and follow the built-in bank "CZ built-in" in
the variant list (button 1); program change selects the tone in the current
bank. Tones sent by SysEx go to the bank "SysEx tones".

Casio factory tones are not included (copyright). Check the licence of each
bank before distributing it.
