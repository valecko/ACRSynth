# archive/banks/opl3 – banky nástrojů pro engine OPL3

| Složka | Původ | Verze | Staženo | Licence |
|---|---|---|---|---|
| `libADLMIDI/` | git https://github.com/Wohlstand/libADLMIDI.git (sparse `fm_banks`) | `117a2d7` (2026-12-01) | 2026-12-07 | knihovna LGPL/GPL; banky pocházejí ze her (Doom, Heretic, Raptor, Strife, Apogee, Fat Man, Microsoft AdLib, Master of Magic, Monopoly) – licence nejasná, jen lokálně |
| `DMXOPL/` | git https://github.com/sneakernets/DMXOPL.git, větev `DMXOPL3` | `e83c144` (2018-07-13) | 2026-12-06 | MIT |

`DMXOPL/GENMIDI.op2` (11 908 B) je vložená do kernelu jako výchozí banka
(`include/synth/opl3/genmidi_dmxopl3.h`). `GENMIDI - Vanilla.op2` je varianta pro
původní DOS Doom, nepoužívá se.

`tools/install_banks.py` kopíruje 5 bank `.op2` z `libADLMIDI/fm_banks/dmx` a 8 bank
WOPL převedených `tools/wopl2op2.py` do `out/sdcard/opl3` a `out/win/opl3`.
Převodník ověřen na DMXOPL: `GENMIDI.wopl` → `.op2` dává 113 ze 175 nástrojů
bajt po bajtu shodných s `GENMIDI.op2`; zbytek se liší novější verzí banky
ve WOPL.
