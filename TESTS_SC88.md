# TESTS – SC-88 (Roland SC-88 / SC-88Pro; H8/510 + XP + LSP z MAME)

Jádro `CSC88Core` (`src/synth/sc88/sc88core.cpp`) běží nad portem z MAME
(`src/synth/h8500/` sdílené s TG100, `src/synth/sc88/sc88cpu.cpp`, `roland_xp.cpp`,
`roland_lsp.cpp`). Obal je `CSC88Synth` (`src/synth/sc88synth.cpp`). ROM zatím
nejsou k dispozici (`TODO_SC88.md`).

<!-- INDEX:START -->
<!-- INDEX:END -->

## 2026-12-15 14-00-00 sc88_test – tabulka ROM, bez ROM, HLE sub-CPU, stroj naprázdno
- Stav: **ČÁSTEČNĚ** · Opakovat: ano · Prostředí: Docker · Klíče: SC88, XP, H8500, SUBCPU, ZÁTĚŽ

Soubory `tests/sc88/sc88_test.cpp` + `build_sc88_test.sh` (g++ -std=c++14 -Wall
-Wextra -Werror v `mt32pi-build`, bez Circle; výstup do `out/sc88`). Bez ROM
**ALL OK**:
- **Tabulka ROM:** 15 položek najde `FindRom` podle CRC32; SC-88 má 4 verze
  firmwaru a čipy 0–3, Pro 2 verze a čipy 0–4, velikosti sedí.
- **Bez ROM:** chybějící firmware, chybějící vlny, firmware 64 KB a buffery
  jiného modelu `Start()` odmítne; render bez ROM je ticho.
- **HLE sub-CPU** (stroj s čekací smyčkou místo firmwaru): note on → `02 00 3c 64`
  a IRQ2, čtení IPCER0 IRQ shodí; running status; GS reset → kód `60`, příznak
  `80`, délka 9, semafor bit 0, blok v dual-port RAM; dlouhý SysEx (60 bajtů) →
  blok 1 `40 c0 24`, blok 2 čeká na semafor, pak `e7 80 16`. Žádný nenamapovaný
  přístup ani nelegální instrukce.
- **Stroj naprázdno** (firmware = vektor resetu na `BRA -2`): 5 s bez nelegální
  instrukce, sub-CPU neobsloužen (náběh správně „neproběhl“); zátěž
  **9,6 ms (SC-88) / 10,4 ms (Pro) na 1 s** (CPU smyčka + XP bez nastavených hlasů).
- **Neověřeno (chybí ROM):** náběh firmwaru, LCD, ladění A4, akord 16 not,
  zátěž s firmwarem, demo WAV – test to umí (`build_sc88_test.sh /rom sc88|sc88pro`).

## 2026-12-15 11-00-00 xp_bench – syntetická zátěž čipu XP
- Stav: **MĚŘENÍ** · Opakovat: ano · Prostředí: Docker · Klíče: SC88, XP, ZÁTĚŽ, PI3

`tests/sc88/xp_bench.cpp` (`xp_bench [hlasy=64] [sekundy=2] [dsp=1]`): náhodná
8MB vlna, náhodný program DSP, N hlasů ve smyčce. Spouští ho
`build_sc88_test.sh` bez ROM. PC i5-3570 3,4 GHz v Dockeru, ms CPU na 1 s zvuku:
s DSP 0 hlasů **245–277**, 32 hlasů **420**, 64 hlasů **619–684**; bez DSP 0
hlasů **95–98**, 64 hlasů **409–522**. Použito k rozhodnutí: SC-88 ≈ 0,4–0,7
jádra PC, na Pi 3 150–400 % jádra → engine na Pi vypnutý (`README_SC88.md`).

## 2026-12-15 10-00-00 port_xp.py, port_lsp.py – strojový port XP a LSP z MAME
- Stav: **NÁSTROJ** · Opakovat: ano · Prostředí: Win · Klíče: SC88, XP, LSP, MAME, PORT

`tests/sc88/port_xp.py <roland_xp.cpp z MAME> <výstup>` a `port_lsp.py` vyrobí
`src/synth/sc88/roland_xp.cpp` a `roland_lsp.cpp` z originálů
(`archive/src/mame/…/src/devices/sound/`): kontrolují kotevní řádky, nahrazují
rozhraní MAME (callbacky, `BIT`, `bitswap`, `std::clamp`, ladicí výpisy) a
hlásí zbytky. Spouštět `python -I`.

## 2026-12-15 14-30-00 check_aarch64.sh – překlad pro Pi (bez kernelu)
- Stav: **OK** · Opakovat: ano · Prostředí: Docker · Klíče: SC88, AARCH64, BUILD, H8500

`tests/sc88/check_aarch64.sh` přeloží H8/500, port SC-88, `CSC88Core`,
`CSC88Synth` a společné soubory (`mt32pi.cpp`, `controllermap.cpp`, `config.cpp`,
`panel.cpp`) přepínači kernelu (aarch64-none-elf, newlib, -Werror). OK, objekty
216 kB. Opraveno: newlib nemá `std::exp2` (tabulka XP přes `std::pow`).

## 2026-12-15 11-40-00 regrese po sdílení H8/500 – TG100, XG, GZ-70SP, Home Keys, infoscreen
- Stav: **OK** · Opakovat: ano · Prostředí: Docker · Klíče: SC88, TG100, H8500, REGRESE, CONTROLLERMAP

Po přesunu jádra H8/500 a periferií do `src/synth/h8500/` a změnách společných
souborů znovu spuštěny regresní host testy s ROM z `archive/roms/`:
- `tests/tg100` (ROM `tg100_extracted`) **ALL OK** (stejné ladění, CC, náběh;
  zátěž 162 / 183 ms kvůli souběžnému buildu) a `tests/tg100/check_aarch64.sh` OK;
- `tests/xg` (db50xg, mu10, mu50) **ALL OK** – první běh hlásil vlnové ROM 0 B
  (chyba připojení složky v Dockeru při souběhu), samostatné opakování OK;
- `tests/gz70sp` a `tests/homekeys` **ALL OK**;
- `tests/infoscreen` OK (profil SC-88, zástupný řádek 40, `static_assert`).

## 2026-12-15 12-04-00 Windows build se SC-88
- Stav: **ČÁSTEČNĚ** · Opakovat: ano · Prostředí: Docker · Klíče: SC88, WINDOWS, BUILD

`win/build_win.sh` v obrazu `mt32pi-win` s vlastní složkou objektů
(`/work/win-sc88`), výstup `out\win\ACRSynth.exe` (9,3 MB), archiv
`out\builds\ACRSynth 2026-12-15 12-04.exe`. Bez chyb. **Nespuštěno** (GUI jen se
svolením uživatele) – v menu má být SC-88 jako `Missing SC-88 ROMs`.
