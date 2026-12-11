# TESTS – Bristol (emulace analogových syntezátorů)

Převzatý kód Bristolu 0.60.11 (Nick Copeland, GPLv3+) v `src/synth/bristol/upstream/`,
hostitel `bristolhost.c`, bezhlavé GUI `bristolgui.c`, paměti `bristolmemories.c`,
jádro `CBristolCore` (`src/synth/bristol/bristolcore.cpp`), obal `CBristolSynth`
(`src/synth/bristolsynth.cpp`). Žádná chráněná data, nic na SD kartě.

<!-- INDEX:START -->
<!-- INDEX:END -->

## 2026-12-10 22-30-00 bristol_test – presety, ladění A4, knoby, zátěž, alokace, WAV
- Stav: **OK** · Opakovat: ano · Prostředí: Docker · Klíče: BRISTOL, PRESETY, LADĚNÍ, ZÁTĚŽ, WAV

`tests/bristol/build_bristol_test.sh`: přeloží kopii Bristolu (`-w -fcommon`), vlastní C
a C++ (`-Wall -Wextra -Werror`) nativním gcc v kontejneru `mt32pi-build` a spustí
`bristol_test` (volitelně počet hlasů, výchozí 8). WAV každé varianty
`out/bristol/bristol_<varianta>.wav` (prvních 8 presetů: fráze A3–C4–E4–A4 a
akord). `BRISTOL_VERBOSE=1` vypíše úroveň a výšku každého presetu.

```powershell
docker run --rm -v "D:\Sources\CPP\ACRSynth:/src:ro" -v "D:\Sources\CPP\ACRSynth\out:/out" mt32pi-build sh /src/tests/bristol/build_bristol_test.sh
```

Kontroly a výsledky (PC, 48 kHz, 8 hlasů):
- start 7 ms, 2 465 196 B (6 emulací × 16 hlasů, tabulky vln, paměti GUI)
- 6 variant × všechny presety (60 + 1 + 66 + 21 + 9 + 8 = 165): nota A4 1 s zní
  (špička > −80 dB), bez NaN, špička před limiterem < 3 (max 1,87 Juno-60)
- medián RMS noty přes presety po vyrovnání zisku −24,0 až −26,7 dB (Voyager má 1
  preset); akord 4 not presetu 0: Prophet −22,9 dB, Juno −19,1 dB
- ladění (glide 0, detune 0, YIN po 0,5 s, vůči A v libovolné oktávě): nejlepší
  preset Minimoog 0,1, Voyager 3,4, Prophet 0,0, OB-X 0,0, Juno 0,5, Odyssey
  4,5 centu; medián 4,1 / 3,4 / 7,1 / 0,9 / 4,1 / 33,5 centu (Odyssey: knoby VCO
  v pamětech nejsou na středu, S/H modulace výšky – medián kolísá 33–88 centů,
  limit mediánu proto 100 centů od 2026-12-11)
- druhý běh s `RAND_MAX = 32767` jako MinGW (`tests/bristol/compat/randmax_mingw.h`
  vynucený do kopie Bristolu, od 2026-12-11): ALL OK; původní `midinote.c` v tomto
  režimu padal (Segmentation fault) stejně jako Windows selftest
- pitch bend max (Mini 1) +205,6 centu (±15 od +200), knob cutoff CC 74 10 → 120
  +2 dB, CC 7 = 32 o 10 dB tišší
- přepínání variant za hry bez NaN, po `Initialize` žádná alokace (počet bajtů
  `bristolmalloc` se nezmění)
- zátěž (všechny hlasy, akord, 1 s; minimum ze 3 běhů, Docker kolísá až 2×):
  Prophet-5 8 hlasů 37 ms, OB-X 35 ms, Juno-60 34 ms (~4,5 ms/hlas), Minimoog 7 ms,
  Odyssey 9 ms, Voyager 16 ms; 16 hlasů ~78–126 ms. Odhad Pi 3 (~10× PC): ~5 %
  jádra na polyfonní hlas, 8 hlasů ~40 %.

Výsledek 2026-12-10: **ALL OK**. Opravy z prvních běhů: tiché presety Mini (chyba
Bristolu s mono hlasem po all notes off → `hostResetVoices`), alokace
`prophetdco.c` při prvním použití hlasu (zahřátí 16 hlasů), OB-X bez šířky pulsu
(preset přes program change GUI), Odyssey o půltón výš (chyba PPC), prázdné paměti
Mini 3 a 12 vynechány.

## 2026-12-10 22-35-00 check_aarch64 – překlad s přepínači kernelu Pi
- Stav: **OK** · Opakovat: ano · Prostředí: Docker · Klíče: BRISTOL, AARCH64, KERNEL, BUILD

`tests/bristol/check_aarch64.sh`: kopie Bristolu, vlastní C (`-std=gnu99
-ffreestanding -nostdinc` + newlib, `-Werror -Wextra`), jádro a obal (C++14) a
společné `src/mt32pi.cpp`, `controllermap.cpp`, `config.cpp` kompilátorem
`aarch64-none-elf` do `/tmp` – kernel se nestaví. Vypíše nedefinované symboly
převzatého kódu (smí být jen libc/libm).

```powershell
docker run --rm -v mt32pi-work-bristol:/work:ro -v "D:\Sources\CPP\ACRSynth:/src:ro" mt32pi-build sh /src/tests/bristol/check_aarch64.sh
```

Výsledek 2026-12-10: **OK**, 176 KB kódu + 72 KB dat + 238 KB BSS; nedefinované jen
`calloc cos cosf exit expf free logf memmove memset pow powf printf rand sin sinf
snprintf sqrt sqrtf strcmp tan tanhf` (`printf` jen `blo.c` při startu).

## 2026-12-10 22-40-00 Windows build s enginem Bristol
- Stav: **OK** · Opakovat: ano · Prostředí: Docker · Klíče: BRISTOL, WINDOWS, BUILD, MINGW

`win/build_win.sh` v obrazu `mt32pi-win` (svazek `mt32pi-work-bristol`): EXE 7,37 MB
bez kolizí symbolů s ostatními enginy. První běh odhalil chybějící BSD typy
`u_char` / `u_int64_t` a `pthread_t` v MinGW (opraveno v `bristol.h`, `brighton.h`,
`bristolmidi.h`). Selftest se nespouštěl (dělá hlavní session po vývoji).

## 2026-12-11 09-00-00 pád selftestu Windows při startu Bristolu – diagnostika
- Stav: **DIAGNOSTIKA** · Opakovat: ne · Prostředí: Win + Docker · Klíče: BRISTOL, WINDOWS, SELFTEST, JUNO, RAND_MAX

Po sloučení do main (`cb8b755`) `ACRSynth.exe --selftest` padal (c0000005, offset
`0x10fd54`) hned po „Tape init failed“. Postup: nestripovaný build (kopie
`win/Makefile` bez `strip`), offset z protokolu událostí Windows (událost 1000) +
`x86_64-w64-mingw32-objdump` / `addr2line` → `junodco.c operate()`, čtení `wt[(int) wtp]`
mimo tabulku při zahřátí Juna. Příčina: drift ladění v `midinote.c` dělený `RAND_MAX`
(MinGW 32767). Ověřeno: hypotéza zásobníku (host test s `ulimit -s 256`) a kolize
symbolů (`nm`, `-fcommon`) vyloučeny. Po opravě Windows selftest projde startem.

## 2026-12-10 22-45-00 gen_memories.py – paměti Bristolu do C tabulky
- Stav: **NÁSTROJ** · Opakovat: ano · Prostředí: Win · Klíče: BRISTOL, PRESETY, PAMĚTI, GENERÁTOR

`tests/bristol/gen_memories.py` čte `memory/<algo>/<algo><n>.mem` z
`archive/src/bristol/extracted/bristol-0.60.11` (32 B algoritmus, 32 B název,
4 × short count / vers / active / pad, float hodnoty ovladačů) a zapíše
`src/synth/bristol/bristolmemories.c`. Prázdné paměti (vše 0) vynechá.

```powershell
C:\ProgramData\anaconda3\python.exe -I tests\bristol\gen_memories.py
```

Použito pro 165 presetů enginu (vynechány mini3, mini12).

## 2026-12-10 22-50-00 trace_alloc – kdo alokuje po startu
- Stav: **NÁSTROJ** · Opakovat: ano · Prostředí: Docker · Klíče: BRISTOL, ALOKACE, DIAGNOSTIKA, PAMĚŤ

`tests/bristol/trace_alloc.sh` přeloží kopii `bristolhost.c`, kde `bristolmalloc()`
vypíše velikost a návratovou adresu, a projde všechny varianty a presety; adresy
převede `addr2line` na soubor a řádek. Prázdný výpis = „no allocation after
Initialize“.

```powershell
docker run --rm -v "D:\Sources\CPP\ACRSynth:/src:ro" mt32pi-build sh /src/tests/bristol/trace_alloc.sh
```

Použito 2026-12-10: našel `prophetdco.c:422–426` (tabulky vln hlasu při prvním
použití, 3 × 4 KB na hlas) → zahřátí všech 16 hlasů v `CBristolCore::Initialize`.
Teď: **no allocation after Initialize**.

## 2026-12-10 22-55-00 tiché presety Minimoog – diagnostika
- Stav: **DIAGNOSTIKA** · Opakovat: ne · Prostředí: Docker · Klíče: BRISTOL, MINIMOOG, MONO, HLASY

Presety Mini 19, 50, 60, 66–76, 96–99 hrály v sekvenci presetů ticho, samostatně
(po přepnutí varianty) zněly. Příčina: `allNotesOff()` Bristolu u mono emulace s
prioritou not nechá hlas v playlistu a další nota vezme nový hlas – po několika all
notes off nezbyde žádný. Opraveno `hostResetVoices()` v `bristolhost.c`; regresi
hlídá `bristol_test` (0 tichých presetů).
