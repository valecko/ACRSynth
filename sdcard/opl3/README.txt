OPL3 instrument banks for the "opl3" engine
===========================================

The engine has the DMXOPL3 bank built in (https://github.com/sneakernets/DMXOPL,
MIT licence). DMX GENMIDI banks (*.op2, 11908 bytes) in this folder are
selected with button 2 (built-in first, then the files sorted by name).
[opl3] bank_file in mt32-pi.cfg selects the bank used at power-on.

"python tools/install_banks.py" (repository) copies 13 banks here (Doom,
Heretic, Raptor, Strife, Apogee, Fat Man, MS AdLib...; from libADLMIDI, WOPL
banks converted by tools/wopl2op2.py). Sources: archive/banks/opl3/README.md.
The game banks are not freely licensed: keep them local.
