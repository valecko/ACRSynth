# TESTS – ENSONIQ (VFX / VFX-SD / SD-1 / SD-1 32; 68000 + ES5505 + ES5510 z MAME)

Jádro `CEnsoniqCore` (`src/synth/ensoniq/ensoniqcore.cpp`) běží nad porty z MAME
(`esq_es5505.cpp`, `esq_es5510.cpp`, `esq_duart.cpp`) a Musashi z 86Box
(`ensemu_m68k*.c`). Obal je `CEnsoniqSynth` (`src/synth/ensoniqsynth.cpp`). ROM
jsou jen v `archive/roms/ensoniq/upd/*_extracted/` hlavního checkoutu a do testu
se připojí jen pro čtení.

<!-- INDEX:START -->
<!-- INDEX:END -->

## 2026-12-15 11-16-00 ensoniq_test – náběh, VFD, presety, ladění A4, ESP, zátěž, WAV
- Stav: **OK** · Opakovat: ano · Prostředí: Docker · Klíče: ENSONIQ, OTIS, ESP, LADĚNÍ, ZÁTĚŽ, WAV

Soubory `tests/ensoniq/ensoniq_test.cpp` + `build_ensoniq_test.sh`. Překlad v
`mt32pi-build`: g++ -std=c++14, vlastní kód s `-Wall -Wextra -Werror`, Musashi a
softfloat s `-w`. Kontrola `nm`, že Musashi nemá nepřejmenované vnější symboly.

```
MSYS_NO_PATHCONV=1 docker run --rm -v mt32pi-work:/work -v "<worktree>:/src:ro" -v "<worktree>\out\ensoniq:/out" -v "D:\Sources\CPP\ACRSynth\archive\roms\ensoniq\upd:/roms:ro" mt32pi-build sh /src/tests/ensoniq/build_ensoniq_test.sh
```

Volitelně `MODELS="vfx sd1"` (jen vybrané modely) a `TRACE=1` (viz níže).
Návratový kód: 0 OK, 1 chyba, 2 bez ROM. Test kontroluje:
- **Bez ROM:** `Start` odmítne chybějící firmware a vzorky, render je ticho.
- **Pro každý model:**
  - CRC32 ROM (jen výpis);
  - náběh do příjmu MIDI: VFX 8,9 s, VFX-SD 9,6 s, SD-1 9,3 s, SD-1 32 9,3 s
    emulovaného času (0,22–0,33 s na PC), 0 nenamapovaných přístupů;
  - VFD s mapou atributů, např. VFX: `INT0 PLAY-1-NOTE TRANS-TINE SWELLSTRNGS`
    s podtrženým vybraným programem;
  - program change 5 → vybraný (podtržený) název = preset 5 (VFX `DRAWBARS-1`);
  - všech 60 názvů programů neprázdných (výpis v logu);
  - A4 s vypnutým ESP: slyšet, bez ořezu, nejsilnější složka je harmonická
    440 Hz (±15 centů nebo 1 %). Výsledky: 220,0 / 221,1 / 441,2 / 441,2 Hz;
  - A4 se zapnutým ESP (90 instrukcí programu ESP): slyšet, bez ořezu;
  - WAV `out/ensoniq/ensoniq_<model>.wav`;
  - zátěž, viz měření níže.

Výsledek: `0 failure(s)` pro všechny 4 modely, log `out/ensoniq/ensoniq_test.log`.

## 2026-12-15 11-16-00 Zátěž emulace na PC (s ESP a bez)
- Stav: **MĚŘENÍ** · Opakovat: ano · Prostředí: Docker · Klíče: ENSONIQ, ZÁTĚŽ, ESP, OTIS

Ze stejného běhu `ensoniq_test`: doba renderu 1 noty a akordu 8 not v % reálného
času (x86, jedno vlákno; hostitele sdílejí další sessions, hodnoty kolísají).

| Model | ESP vyp. 1 / 8 not | ESP zap. 1 / 8 not |
|---|---|---|
| VFX | 4,8 / 4,9 % | 14,6 / 16,3 % |
| VFX-SD | 4,7 / 4,9 % | 12,6 / 14,9 % |
| SD-1 | 5,3 / 5,5 % | 16,5 / 22,9 % |
| SD-1 32 | 14,7 / 20,0 % (dřívější běh 6–8 %) | 22,7 / 29,3 % |

Rozhodnutí: výchozí `effects = off`. Odhad pro Pi 3 (×7–8): bez ESP 35–65 % jádra,
s ESP 100–230 %. Optimalizace ESP je v `TODO_ENSONIQ.md`.

## 2026-12-15 10-30-00 Chyba náběhu „SYSTEM ERROR 145“ – zpožděná úroveň IRQ
- Stav: **DIAGNOSTIKA** · Opakovat: ne · Prostředí: Docker · Klíče: ENSONIQ, IRQ, DUART, FIRMWARE

Příznak: firmware všech modelů ukázal `SYSTEM ERROR 145 REINITIALIZE`. VFX se pak
zastavil s neúplným VFD, SD-1 32 nezapnul příjem MIDI.

Postup:
1. Trasa (`TRACE=1`) ukázala SR = 2310 v obsluze chyby.
2. Disassembler firmwaru: obsluha DUARTu na `c020ae` čte ISR `$28000b`. Když v
   něm nenajde obsloužený bit, skončí `trap #0` s kódem 0x91 = 145.

Příčina: úroveň IRQ se přepočítávala jen mezi úseky CPU. Po vynulování příznaku
zůstala stará úroveň a CPU vstoupil do ISR znovu.

Oprava: `UpdateIRQ()` hned po každém čtení a zápisu OTIS a DUARTu. Hlášku
„PRESS ANY KEY“ při prázdné NVRAM odstraní automatický stisk tlačítka 62. Ověřeno
během `ensoniq_test` výše.

## 2026-12-15 10-30-00 ensoniq_dis – disassembler firmwaru 68000
- Stav: **NÁSTROJ** · Opakovat: ano · Prostředí: Docker · Klíče: ENSONIQ, FIRMWARE, M68K, DIAGNOSTIKA

Soubory `tests/ensoniq/ensoniq_dis.c` + `run_ensoniq_dis.sh`. Disassembler nad
`m68kdasm.c` z Musashi. Firmware z horního a dolního souboru (sudé a liché bajty)
vypíše od adresy:

```
run_ensoniq_dis.sh <high> <low> <hexaddr> <count>
```

Použití: hledání příčiny chyby 145 (obsluha DUARTu `c020ae`, odesílání na panel z
obsluhy časovače `c021d6`). Výstup `out/ensoniq/vfx230.dis`.

## 2026-12-15 10-30-00 TRACE=1 – trasa CPU, přerušení a panelu
- Stav: **NÁSTROJ** · Opakovat: ano · Prostředí: Docker · Klíče: ENSONIQ, IRQ, DUART, DIAGNOSTIKA

`TRACE=1 sh build_ensoniq_test.sh` přeloží jádro s `-DENSONIQ_TRACE`. Trasa
vypisuje:
- bajty na panel a z panelu s časem a PC;
- každých 0,1 s PC, SR, úroveň IRQ, IRQ OTIS a DUARTu, stav disketové jednotky,
  zastavení ESP, D0, SP a slova ze zásobníku.

Použití: diagnostika chyby 145 a náběhu. Výstup `out/ensoniq/trace_vfx.txt`.

## 2026-12-15 11-20-00 check_aarch64 – překlad pro Pi 3 (bez kernelu)
- Stav: **OK** · Opakovat: ano · Prostředí: Docker · Klíče: ENSONIQ, AARCH64, BUILD

`tests/ensoniq/check_aarch64.sh` přeloží engine s přepínači kernelu Pi:
- `aarch64-none-elf`, Circle s `STDLIB_SUPPORT=3`;
- vlastní kód s `-Wall -Wextra -Werror`, Musashi s `-w`.

Přeloží i společné soubory (`mt32pi.cpp`, `controllermap.cpp`, `config.cpp`,
`panel.cpp`) a zkontroluje přejmenování symbolů Musashi. Výsledek: `aarch64
compile OK`, objekty enginu 1,23 MB (text 377 kB, bss 853 kB).

```
MSYS_NO_PATHCONV=1 docker run --rm -v mt32pi-work:/work:ro -v "<worktree>:/src:ro" mt32pi-build sh /src/tests/ensoniq/check_aarch64.sh
```

## 2026-12-15 11-22-00 controllermap_test – profil knobů Ensoniq
- Stav: **OK** · Opakovat: ano · Prostředí: Docker · Klíče: ENSONIQ, CC, KNOBY, CONTROLLERMAP

`tests/infoscreen/build_infoscreen_test.sh`, výsledek `OK`:
- profil 40: K1 mod wheel, K2 breath, K3 foot, K4 sustain, F9 hlasitost;
- 39 (Home Keys) je zatím prázdný profil.

Kontroly: knob 2 → CC 2, knob 4 → CC 64, knob 5 a táhlo 1 se zahodí, táhlo 9 →
CC 7.

## 2026-12-15 11-32-00 Windows build s enginem Ensoniq
- Stav: **ČÁSTEČNĚ** · Opakovat: ano · Prostředí: Docker · Klíče: ENSONIQ, WINDOWS, BUILD

`win/build_win.sh` v `mt32pi-win`, s vlastní složkou objektů `/work/win_ensoniq` a
výstupem `out/ensoniq/win/`. Hlavní `out\win\` se nemění.
- Výsledek: překlad bez varování.
- Archiv: `out\builds\ACRSynth 2026-12-15 11-32.exe`.
- **Exe se nespouštělo** (GUI a zvuk jen se svolením uživatele). Zvuk, menu a stav
  bez ROM neověřeny, viz `TODO_ENSONIQ.md`.
