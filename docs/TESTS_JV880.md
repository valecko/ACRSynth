# TESTS – JV880 (engine Roland JV-880 / Mini-JV880)

<!-- INDEX:START -->
<!-- INDEX:END -->

ROM uživatele: `archive\roms\jv880\` (mimo git, nikdy do `out\sdcard\`).

## 2026-12-07 10-30-00 jv880_wav_test – firmware JV-880 na PC
- Stav: **OK** · Opakovat: ano · Prostředí: Docker · Klíče: JV880, ROM, NVRAM, FACTORY, WAV

Spouští jádro `src/synth/jv880/jv880core.cpp` s nezměněným emulátorem
Mini-JV880 a ROM uživatele, bez souboru NVRAM (tedy s tovární inicializací).
Zapisuje `out/jv880_test.wav` (41,4 s) a `out/jv880_test.wav.nvram.bin`.

```powershell
docker run --rm -v mt32pi-work:/work -v "D:\Sources\CPP\ACRSynth:/src:ro" -v "D:\Sources\CPP\ACRSynth\out:/out" -v "D:\Sources\CPP\ACRSynth\archive\roms\jv880:/roms:ro" mt32pi-build sh /src/tests/jv880/build_jv880_test.sh
```

| Část | Výsledek |
|---|---|
| 1. ROM, start, Factory preset | OK, na PC 2,6 s; LCD „Perf 1\|2\|3\|4\|5\|6\|7 8“ |
| 2./3. program change 0–7 na kanálu 1, akord | špičky 0,27–0,58, po uvolnění ticho |
| 4. ladění A4 (Goertzel) | 443,0 Hz (+0,7 %, v toleranci; možná rozladění patche nebo přesná nativní frekvence ≠ 32 kHz – viz TODO) |
| 5. rychlost (x86) | 0,23 s CPU na 1 s zvuku |

## 2026-12-07 10-00-00 diag_panel / diag_buttons – start firmwaru a ovládání panelu
- Stav: **DIAGNOSTIKA** · Opakovat: ne · Prostředí: Docker · Klíče: JV880, NVRAM, PANEL, ROM2, FACTORY

`tests/jv880/diag_panel.cpp` (+ `run_diag.sh`) mačká emulovaná tlačítka podle
zadaných kroků a vypisuje LCD; `diag_buttons.sh` vypisuje, jakými hodnotami
firmware skenuje klávesnici (dočasná kopie emulátoru v /tmp).

Zjištění:
- ROM2 **1.0.1** → „trap 03 18fc“: emulátor přepisuje bajt 0x318F7 (vypnutí intra)
  napsaný pro **1.0.0** (tam je `5E` → `19`), u 1.0.1 tím rozbije kód. Používá se 1.0.0.
- Prázdná NVRAM → „Internal RAM read error“, vnitřní patche prázdné (Level 0),
  všechny „System MIDI Rx switch“ OFF (program change se ignoroval).
- Ovládání: kurzor vlevo (bit 0) přepíná název stránky / hodnotu, enkodér listuje;
  Utility stránky: Patch write, Patch copy, Patch initialize, Data card, Bulk dump,
  Temporary dump, Load patch single/group, Memory protect, **Factory preset**, ROM play.
- `PU+++++++++EWEWEWWWW` (Utility → Factory preset → Enter → Enter) → „Complete“,
  I01 „JV Strings“, Performance „Syn Lead“, zvuk OK → postup převzat do
  `CJV880Core::FactoryPreset()`; výsledná NVRAM v `archive\roms\jv880\jv880_nvram.bin`.
- Presety v ROM hrají i bez inicializace (B64 „Analog Seq“, peak 0,52).

## 2026-12-07 10-38-00 build kernelu s JV-880 (Docker)
- Stav: **OK** · Opakovat: ano · Prostředí: Docker · Klíče: JV880, BUILD, KERNEL, LICENCE

`docker/build_hammond.sh` (výchozí `JV880=1`): 0 varování, 1 194 252 B gzip, v kernelu
symboly `CJV880*`. `JV880=0` (varianta pro GitHub): 0 varování, 1 172 620 B, bez JV-880.

## Neověřeno
- **Výkon na Pi 3** (hlavní riziko), zvuk, LCD, tlačítko 2, uložení NVRAM na SD.
  Na desku jen po dotazu.
