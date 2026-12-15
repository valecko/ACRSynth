# ACRSynth – engine 43 · Csound (vlastní nástroje v souborech .csd)

Engine hraje nástroje napsané v jazyce [Csound](https://csound.com) 7
(LGPL 2.1+). Nástroje jsou textové soubory `.csd` (Csound Unified File) na SD
kartě. Uživatel je může psát a upravovat bez překladu kernelu, podobně jako
patche v enginu Pd. Knihovna Csound 7.0.0 je přeložená beze změn jako statická
knihovna bez pluginů.

- Kód: `include/synth/csound/csoundcore.h` + `src/synth/csound/csoundcore.cpp`
  (obal API Csoundu), engine `include/synth/csoundsynth.h` +
  `src/synth/csoundsynth.cpp`, náhrady POSIX funkcí
  `src/synth/csound/csoundcompat.c`.
- Číslo enginu `43`, `default_synth = csound`, SysEx `F0 7D 03 2B F7`.
- Testy: `tests/csound/` (deník `TESTS_CSOUND.md`), úkoly `TODO_CSOUND.md`.
- Zdroj: `archive/src/csound/` (originál `csound-7.0.0.tar.gz` s README).

## Jak to funguje

```
 SD: csound/<banka>/<preset>.csd ──FatFs──► text .csd ──► csoundCompileCSD (text)
                                                             + csoundStart
 MIDI (noty, CC, bend, aftertouch) ──► vstupní MIDI buffer Csoundu
                                       (massign, midinoteon, ctrl7, pchbend…)
 knoby CC 20–27 ──► kanály k1–k8 ┐
 táhla CC 70–77 ──► kanály f1–f8 ├─ chnget (0–1)
 táhlo F9 (CC 7) ─► kanál f9     ┘   + hlasitost enginu
 výstup spout (ksmps vzorků) ──► gain × hlasitost ──► měkký limiter ──► I2S / WASAPI
```

- Engine **přebije `sr`** v `.csd` vzorkovací frekvencí výstupu ACRSynth
  (`--sample-rate`). `nchnls` může být 1 nebo 2, `0dbfs = 1` je doporučené.
- Csound běží bez audio a MIDI zařízení (`-n`, MIDI přes vlastní callbacky).
  Soubory sám neotevírá: celý `.csd` mu engine předá jako text.
- `ksmps` max. 2048. Doporučené je 32–64.
- **Program change** vybere preset v aktuální bance (dokola) a do Csoundu nejde.
  Ostatní kanálové zprávy jdou do Csoundu beze změny. SysEx se zahazuje.
- Kanál `voices` (pokud ho `.csd` nastaví, např. `chnset active:k(1), "voices"`)
  ukazuje displej jako počet hlasů.
- Hodnoty knobů a táhel, se kterými uživatel pohnul, engine po přepnutí presetu
  znovu nastaví. Ostatní kanály si nastaví `.csd` sám.
- Chyba kompilace `.csd` se vypíše do logu (`csound:` + hláška Csoundu).
  Engine pak znovu načte předchozí preset (pokud nějaký byl).

## Banky a presety

Podsložka `csound/` na SD = **banka** (varianta, tlačítko 1), soubor `.csd`
v ní = **preset** (program, tlačítka 3/4, program change). Řazení je podle
jména. Max. 32 bank, 128 souborů v bance, soubor max. 256 kB. Bez použitelného
`.csd` engine hlásí `No Csound files` / `No valid .csd` a zůstane v menu jako
nedostupný.

Přibalené demo (vlastní práce, GPLv3+):

| Banka | Preset | Popis | K1–K8 | F1–F8 |
|---|---|---|---|---|
| drums | drum_kit | syntetické bicí, GM čísla not, všechny kanály | výška kopáku, doznění kopáku, tón snare, struny snare, doznění hi-hatu, výška tomů, drive, místnost | úrovně kopák, snare, hi-hat, tomy, činely |
| synth | fm_epiano | 2op FM piano / zvon, tremolo | FM index, poměr, doznění, pokles indexu, uvolnění, hloubka a rychlost tremola, rozladění | F1 zvonová složka |
| synth | pad_strings | smyčcový pad (3 pily na hlas), dozvuk reverbsc | jas, hloubka a rychlost pohybu filtru, náběh, uvolnění, rozladění, množství a velikost dozvuku | F1 oktáva nahoru, F2 suchý signál |
| synth | pluck_guitar | drnkaná struna (streson + šumový úder), tělo | místo úderu, tlumení, jas, tělo, uvolnění, šířka sterea, rozladění 2. struny, drive | F1 úroveň 2. struny |
| synth | subtractive | 2 pily + sub, 24dB filtr s obálkou | cutoff, rezonance, obálka filtru, náběh, uvolnění, rozladění, sub oscilátor, drive | F1 vibrato, F2 sledování klávesnice |

Melodické presety: pitch bend ±2 půltóny, CC 64 sustain, síla úderu =
hlasitost (a jas). Popis každého `.csd` je v jeho hlavičce.

## Psaní vlastního .csd

Kostra nástroje pro ACRSynth:

```csound
<CsoundSynthesizer>
<CsOptions>
</CsOptions>
<CsInstruments>
sr     = 48000      ; přebije engine
ksmps  = 32
nchnls = 2
0dbfs  = 1

massign 0, 1        ; všechny MIDI kanály -> instr 1
chn_k "k1", 1, 2, 0.5, 0, 1   ; jen nápověda (hint), hodnotu nenastaví
chnset 0.5, "k1"              ; výchozí hodnota knobu K1
chn_k "voices", 2

instr 1
  iCps cpsmidi
  iVel ampmidi 1
  kCut chnget "k1"
  aOsc vco2 0.3*iVel, iCps
  aFlt moogladder aOsc, 200 + 8000*kCut*kCut, 0.3
  aEnv madsr 0.01, 0.1, 0.8, 0.3
  outs aFlt*aEnv, aFlt*aEnv
endin

instr 99            ; počet hlasů pro displej
  chnset active:k(1), "voices"
endin
schedule 99, 0, -1
</CsInstruments>
<CsScore>
</CsScore>
</CsoundSynthesizer>
```

Poučení z dema (Csound 7):
- **`chn_k` výchozí hodnotu kanálu nenastaví**, je to jen nápověda pro GUI.
  Hodnotu nastav `chnset` v hlavičce.
- `active(1)` ve funkčním zápisu se vyhodnotí jen při inicializaci. Pro
  průběžný počet hlasů použij `active:k(1)`.
- Tagy CSD (`<CsInstruments>` …) piš každý na samostatný řádek.
- `wgpluck2` ladí jen na celé vzorky (A3 o 17 centů níž). Pro přesné ladění
  struny je lepší `streson` (ladí allpassem).

**Nedostupné opcody:** vše, co potřebuje soubory (`soundin`, `diskin`,
`GEN01` se souborem, `fout`…), pluginy (mimo jádro knihovny), síť, vlákna,
Python, Tcl/Tk okna (`control`, `button`…) a MIDI/audio zařízení. K dispozici
jsou opcody jádra knihovny (oscilátory, filtry, obálky, `reverbsc`, `streson`,
`wguide`, FM, granulární, phase vocoder `pvs*` z paměti apod.).

## Nastavení `[csound]`

- `gain` (1,0) – zesílení výstupu před limiterem;
- `path` (`csound`) – složka s bankami na SD (ve Windows vedle EXE);
- `bank`, `preset` – banka a preset po startu (prázdné = první).

## Displej

- řádek 1: název presetu (jméno souboru bez `.csd`);
- řádek 2: banka a počet hlasů (`V 3`, z kanálu `voices`);
- vpravo: úroveň výstupu.
- V logu každých pár sekund zátěž renderu a počet hlasů.

## Build

- `docker/fetch_csound.sh <external>` rozbalí `csound-7.0.0.tar.gz` (kontrola
  SHA-256) a **jednou** spustí CMake s `docker/csound/Custom.cmake`
  (BARE_METAL, float, bez pluginů). Ten vygeneruje parser (flex + bison) a
  hlavičky `float-version.h`, `version.h` do `<external>/csound-cfg`. Flex a
  bison má jen obraz `mt32pi-win`. Pi obraz (`mt32pi-build`) proto použije
  parser vygenerovaný dřív ve sdíleném svazku `mt32pi-work`.
- Seznam zdrojů a definic je v `csound.mk` (generuje
  `tests/csound/gen_csound_mk.py` z `compile_commands.json`).
- Knihovna se slinkuje do jednoho objektu (`ld -r`) a globální zůstanou jen
  symboly `csound*` (`objcopy --keep-global-symbol`). Csound má globální jména
  jako `reverb`, která kolidují se setBfree.
- Windows (`win/Makefile`): C zdroje Csoundu dostanou `-include windows.h`.
  Upstream ho na Windows dostává přes libsndfile, který tu chybí.
- Pi (`Kernel.mk`): C++ opcody dostanou `-include
  include/csoundcompat/csound_prefix.h`. Libstdc++ toolchainu nemá
  `std::round`, `std::trunc`, `std::fmin` atd. (bez `_GLIBCXX_USE_C99_MATH_TR1`).
- Velikost na aarch64: ~2,9 MB kódu, ~110 kB dat.

## Licence

Csound 7 je LGPL 2.1+. Knihovna je beze změn, slinkovaná staticky do kernelu
(GPLv3+), to LGPL dovoluje. Zdroj je archivovaný v `archive/src/csound/`.
Demo `.csd` jsou vlastní práce pod GPLv3+.
