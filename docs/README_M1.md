# README – M1 (Korg M1, engine PicoFaceM1)

Engine **56** (`TSynth::M1`, `default_synth = m1`, SysEx `F0 7D 03 38 F7`).
Uživatelský popis je v `README_ACRSynth.md`, kapitola „56 · M1“; tady je
technika, původ a stav.

## Původ

- **PicoVintageSynthCollection** (Michi71, https://github.com/Michi71/PicoVintageSynthCollection),
  commit `523cf0d3807b00a039381f55cfd3e8a229b8ca28` (7. 12. 2026), nástroj
  `instruments/PicoFaceM1`. Archiv (ZIP z GitHubu) je v hlavní složce
  `archive\src\picovintage\` (stejný snapshot jako engine D-50).
- **Licence:** engine (`m1_engine.*`, `m1_fx.*`) GPL-3.0-or-later (SPDX hlavičky
  v každém souboru, © 2026 Michi71), konvertor `tools/m1_extract/*.py` MIT.
  ACRSynth je GPL-3.0 → kompatibilní.
- **Co je převzato beze změn:**
  - `src/synth/m1/picofacem1/m1_engine/m1_engine.{h,cpp}`, `m1_fx.{h,cpp}` –
    hlasy, obálky, MG, VDF/VDA, alokace, programy a kombinace, 33 efektů.
    Žádná závislost na Pico SDK, `core/` ani `lib/` kolekce (jen `<math.h>`,
    `<string.h>`, `<new>`); překládá se jako C++14.
  - `tools/m1_extract/m1_rom.py`, `m1_fx_tables.py`, `m1_make_blob.py` –
    čtení ROM a tabulek z OS (s kontrolami obsahu).
- **Nevzato:** `M1_Bridge` / `M1_Controller` / `M1_Midi` / `M1_SysEx` /
  `m1_memory` / `m1_params` (UI s OLED a enkodéry, flash, USB, edit stránky) –
  nahrazeno `CM1Core` (MIDI, banky, SysEx dumpy, převzorkování).

## Soubory

| Soubor | Co dělá |
|---|---|
| `tools/m1_extract/m1_make_sd.py` | vlastní: ROM set → `m1rom.bin` (volá původní konvertor), `--synthetic` = testovací obraz bez ROM |
| `src/synth/m1/m1rom.cpp`, `include/synth/m1/m1rom.h` | `CM1Rom`: načte `m1rom.bin` do `m1::RomTables` (kontrola hlavičky, délky, koncové značky a adres) |
| `src/synth/m1/m1core.cpp`, `include/synth/m1/m1core.h` | `CM1Core`: paměť M1 (100 programů, 100 kombinací, 4 bicí sady, global), banky `.syx`, MIDI, SysEx Korg, knoby, převzorkování 31 250 Hz → výstup |
| `src/synth/m1synth.cpp`, `include/synth/m1synth.h` | `CM1Synth : CSynthBase`: SD karta, varianty / presety, LCD, zátěž, limiter |

## Soubor m1rom.bin

Engine potřebuje tabulky, které konvertor PicoFaceM1 dekóduje z OS M1
(efektové tabulky se dopočítávají aritmetikou firmwaru z kódu kompilátoru
efektů, `m1_fx_tables.py`, ~25 kB Pythonu). Místo přepisu do C++ (bez ROM
neověřitelného) se převod dělá **jednou na PC původním konvertorem** a výsledek
se uloží jako binární obraz:

```
"ACRM1ROM", u32 verze (1), u32 počet zón, u32 počet bicích zvuků
PCM 2 M × i16 (IC36–39 dolní, IC40–43 horní bajty, prokládané)
100 × multisample (u16 první zóna, u8 počet, u8 DWGS, 11 B název)
zóny (u32 start, loop, end, i16 tune128, u8 top, pan, root, flags, i8 tune, level, cutoff, decay)
bicí zvuky (položka 0 prázdná; u32 start, loop, end, i16 tune128, u8 flags)
jádro IC30 32 kB, VDF k1/k2 (u16 × 4096), T0 1/2 (i16 × 4096)
u16 tabulky: EG rise/fall, velocity, MG freq/delay/int P/int F, pitch S/F, pan reg, pan101, delay start
i8 × 12 stupnice (pure major)
m1::FxTables pole po poli (f32 / i16 / i32 v pořadí deklarace m1_fx.h, 7 832 hodnot)
paměť M1 v pořadí ALL DATA: global 21, kity 840, kombinace 12 400, programy 14 300 B
"M1ROMEND"
```

Vše little-endian bez zarovnání, ~4,3 MB. Loader odmítne soubor s jinou
délkou (každé posunutí pole se projeví na koncové značce). Rozložení
efektových tabulek hlídá host test (značky = pořadové číslo hodnoty, pozice
spočtené nezávisle z `m1_fx.h`).

## Zvuk a MIDI

- Engine: 16 hlasů (`[m1] voices`), 31 250 Hz, aktualizace hlasu po 650
  vzorcích (20,8 ms) s lineární rampou cutoff / amplitudy, VDF 4 póly 2× na
  vzorek, efekty v 2 × 32 K slov paměti zpoždění (128 kB).
- Převzorkování: okno Kaiser (β 7), 32 bodů, 256 fází s lineární interpolací,
  mezní kmitočet 0,45 × 31 250 Hz (~14 kHz), jako engine CZ-101.
- Výstup × 2 (jako PicoFaceM1: jeden hlas M1 má špičku ~−12 dBFS) × `gain` ×
  hlasitost, měkký limiter ACRSynth.
- MIDI: omni → globální kanál enginu (0). Program change, CC 0 (0 programy /
  1 kombinace), CC 1/2 joystick ±Y, 7, 64, 65 (rotary), 71–74 knoby, 120,
  121, 123–127, pitch bend, channel aftertouch, System Reset.
- **Knoby:** program hraje z kopie (`m_ProgramEdit`), engine ji čte živě
  (cutoff a EG intensity od další aktualizace, časy obálky od další noty);
  posun je relativní k uloženému programu (`m_ProgramOrig`).
- **SysEx Korg M1:** 40h program a 49h kombinace do editačního bufferu (hraje
  se hned), 4Ch / 4Dh / 50h / 51h do paměti (jen interní banka, 7bitové
  balení Korg). Odpovědi (load OK / error) se neposílají – ACRSynth nemá
  MIDI výstup enginu.

## Co PicoFaceM1 umí / neumí (podle README a ENGINE.md kolekce)

Umí: multisamply 0–99 (PCM i DWGS), zóny, NT, ladění; jádro IC30, VDF, VDA a
EG odpovídají referenci analýzy (2,6·10⁻³ špičky na všech 26 single továrních
programech); Single, Double, Mono, Hold, zpožděný start OSC 2; Drums (3
tovární sady); kombinace 8 timbrů (rozsahy kláves a velocity, transpozice,
detune, úroveň, pan); alokace hlasů jako OS; 33 typů efektů sériově /
paralelně, balance, panoramy Out 3/4; stupnice (Equal Temp 1/2, Pure
Major/Minor, User). Na RP2350 32 % jádra při 16 hlasech.

Neumí / odhad: Out 3/4 jako samostatné výstupy (paralelní efekt 2 je slyšet
jen přes panoramy Out 3/4); tvar hardwarové rampy VDF/VDA a topologie VDF
(4 póly ze 2 tabulek) jsou odhad; Symphonic Ensemble má odhadnuté hodnoty
(slyšitelný rozdíl, chybí nahrávka M1); několik konstant efektů doplňuje
konvertor odhadem (`fill_assumed`, vypíše je); M1 Plus+1 OS není podporován;
per-timbre MIDI kanály kombinací se nepoužívají (vše globální kanál);
sekvencer M1 ne. Srovnání se skutečným M1 jen dvě nahrávky MP3.

## Stav

Viz `TESTS_M1.md` a `TODO_M1.md`. Bez ROM ověřeno host testem se syntetickým
obrazem; s ROM, na Pi 3 a poslechem ve Windows **neověřeno**.
