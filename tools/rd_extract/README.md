# tools/rd_extract – převod ROM MKS-20 / MK-80 pro PicoFaceRD (reference)

Skripty z PicoVintageSynthCollection (Michi71, GPL-3.0-or-later), commit
`523cf0d3807b00a039381f55cfd3e8a229b8ca28`, `tools/rd_extract/` (snapshot v
`archive/src/picovintage/`), **beze změny**:

| Soubor | Co dělá |
|---|---|
| `rd_descramble.py` | rozházení adres a dat programové ROM (RD200_B.bin) a IC18, dekódování vln (IC5–7) |
| `rd_parse.py` | čtení patche z ROM: zóny, bloky částí, křivky velocity, řetězce rohů obálky |
| `rd_make_packs.py` | balíček `.rdp` (formát RDP3) jednoho patche |
| `rd_make_rom.py` | blob bank vzorků (4 B na vzorek) a tabulek čipu |
| `rd_chip_tables.bin.xz` | tabulky čipu phase_exp a samples_exp (27 KB, konstanty, ne data Rolandu) |

V ACRSynth se skripty **nespouštějí na data uživatele**: stejný převod dělá v C++
při načtení nástroje `src/synth/rdpicodata.cpp` (ROM ze složky `mks20/` enginu
MKS-20, nic se nezapisuje). Skripty slouží jako reference host testu:
`tests/pico/make_rd_fake_roms.py` vyrobí syntetickou sadu ROM, pustí na ni tyto
skripty a `tests/pico/pico_rd_test.cpp` porovná výstup C++ bajt po bajtu.

`rd_parse.py` čte tabulku obálek ze zdroje enginu (proměnná `ENGINE`, výchozí cesta
platí v PicoVintageSynthCollection); generátor ji přesměruje na
`src/synth/rd/picofacerd/src/rd_new_engine.cpp`.
