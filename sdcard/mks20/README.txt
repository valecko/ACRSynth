MKS-20 engine (Roland SA piano) - ROM folder
============================================

The engine emulates the Roland MKS-20 piano module (also RD-1000 / RD-300,
same SA sound) and the Rhodes MK-80 with librdpiano (giulioz/rdpiano): the
HD63701 CPU runs the original firmware and plays the original wave ROMs on
the emulated SA chip. The ROMs are Roland's copyrighted firmware and are NOT
distributed with ACRSynth. Dump them from your own unit and copy them here
(file names as in rdpiano, upper / lower case does not matter):

  Shared by both models:
    RD200_B.bin            8 192 B   program ROM of CPU B (RD-200 firmware,
                                     the emulation only works with this one)

  MKS-20 (all 7 files needed):
    mks20_15179738.BIN   131 072 B   wave ROM set A, IC5
    mks20_15179737.BIN   131 072 B   wave ROM set A, IC6
    mks20_15179736.BIN   131 072 B   wave ROM set A, IC7
    mks20_15179741.BIN   131 072 B   wave ROM set B, IC5
    mks20_15179740.BIN   131 072 B   wave ROM set B, IC6
    mks20_15179739.BIN   131 072 B   wave ROM set B, IC7
    mks20_15179757.BIN   131 072 B   tone parameters, IC18

  Rhodes MK-80 (optional second variant):
    MK80_IC5.bin         131 072 B   wave ROM, IC5
    MK80_IC6.bin         131 072 B   wave ROM, IC6
    MK80_IC7.bin         131 072 B   wave ROM, IC7
    MK80_IC18.bin        131 072 B   tone parameters, IC18

Checksums: no public reference list exists (MAME has no driver for these
units). tests/mks20 prints the CRC32 of the files it finds; they will be
listed here once verified dumps are available.

Every model with a complete set is a variant (button 1, select mode
"variant"); MKS-20 is used first. Presets = the 8 tones of the model
(MKS-20: Piano 1-3, Harpsichord, Clavi, Vibraphone, E-Piano 1-2), also
program change 0-7 or CC 102 on any MIDI channel.

Without the files the engine stays in the menu as "Missing MKS-20 ROMs".
Settings in mt32-pi.cfg, section [mks20]: path (this folder), tone, chorus,
tremolo, gain.
