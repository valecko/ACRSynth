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

Upravené ze sbírek `.csd` (GPLv3, původ a změny v hlavičce souboru, sbírky
jsou archivované v `archive/banks/csound/`):

| Banka | Preset | Původ | Popis | K1–K8 | F1–F8 |
|---|---|---|---|---|---|
| drone | audrey_ii | csound-explore `sccode/audreyII` | zpětnovazební dron (vcomb ve smyčce, filtry, freeverb, echo), mono, zní při držené klávese | zpětná vazba, tělo, lowpass, highpass, dozvuk mix / doba, echo poslat / čas | F1 zpětná vazba echa, F2 náhodný pohyb, F3 doba náběhu/doběhu |
| drums | phisem_shakers | FLOSS 04-G př. 12 | PhISEM tamburína, bambus, rolničky (nota mod 3; GM 54, 83) | hustota, tlumení, výška, energie třesení, stereo | úrovně tamburína, bambus, rolničky |
| drums | three_kicks | csound-explore `sccode/3kicks` (snappizz) | 3 syntetické kopáky (nota mod 3; GM 35, 36) | výška, doznění, drive, úroveň kliku | úrovně kopák 1–3 |
| keys | fm_rhodes | csound-explore `sccode/fm_rhodes` (snappizz, STK Rhodey) | 4op FM elektrické piano | FM index, mix, rychlost a hloubka tremola, doznění, uvolnění, stereo | – |
| physical | bowed_string | FLOSS 04-G př. 9 a 10 | smyčec `wgbow`, 2 smyčce do sterea, dozvuk | tlak smyčce, pohyb tlaku, místo smyčce, rychlost a hloubka vibrata, náběh, uvolnění, dozvuk | F1 jas |
| synth | moog_2osc | FLOSS 04-B př. 1 | 2 oscilátory (pila + čtverec) + šum, `moogladder2` s obálkou | cutoff, rezonance, pokles a sustain filtru, rozladění a oktáva osc 2, náběh, uvolnění | úrovně osc 1, osc 2, šum |
| synth | wavetable_bass | csound-explore `sccode/wavetable_bass` (snappizz) | 3 rozladěné wavetable oscilátory + sub, drive, filtr s náhodným pohybem | pozice tabulky, pohyb a rychlost pohybu, cutoff, pohyb cutoffu, rozladění, sub, uvolnění | F1 drive |

Melodické presety: pitch bend ±2 půltóny, síla úderu = hlasitost (a jas),
u vlastních dem i CC 64 sustain. Popis každého `.csd` je v jeho hlavičce.

Zátěž na PC (host test, 32 hlasů, % jednoho jádra): moog_2osc 23,
wavetable_bass 19, fm_rhodes 37, bowed_string 35, audrey_ii 3,5 (mono,
běží stále). Na Pi 3 je to odhadem 8–10× víc, čili rozumná polyfonie je
kolem 8 hlasů (viz `TODO_CSOUND.md`).

### Sbírky a výběr

Stažené sbírky (`archive/banks/csound/README.md`): FLOSS Manual a
csound-explore (GPLv3), manuál Csoundu a csound-live-code (bez licence:
**jen archiv a inspirace, ne na SD ani do repozitáře**). Výběr dělají dva nástroje:
`tests/csound/scan_csd.py` (statické třídění: MIDI / soubory / GUI / pluginy)
a `tests/csound/csound_scan.cpp` (každý kandidát v enginu: překlad, nota,
akord, ticho, zátěž, WAV). Z ~2000 souborů hraje z MIDI bez úprav jen
pár desítek. Většina sbírek jsou příklady řízené skóre, které se pro engine
musí přepsat (MIDI místo p-polí, knoby, `voices`).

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
  aFlt moogladder2 aOsc, 200 + 8000*kCut*kCut, 0.3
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
- **`<CsOptions>` engine ignoruje** (obsah nahradí mezerami). Volby autorů
  (`-odac`, `-Ma`, `-Q`, `-+rtmidi=…`) by jinak přebily MIDI z hosta. Výstup
  MIDI (`midiout`, `midion`, `outkc`…) se zahazuje.
- Opcody bez argumentů ve funkčním zápisu (`notnum()`) v k-výrazu neprojdou,
  použij `iNote notnum`.
- `wgbow`: tlak smyčce 1–5 (manuál). Hodnoty 0,03–0,1 z FLOSS příkladu dají
  v Csoundu 7 jen slabý odraz.
- PhISEM (`tambourine`, `bamboo`…) třese po celou délku noty `p3`. Z MIDI
  noty proto spusť událost s pevnou délkou (`schedule`).
- `moogladder` je drahý (~48 ms CPU na hlas a 1 s na PC), `moogladder2`
  zhruba 7× levnější.
- Perkusní nástroje: `xtratim`, nebo `schedule` + `turnoff`. Doběh lineárně
  do nuly (`portk` se k nule jen blíží a host test hlídá ticho po doznění).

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

Csound 7 je LGPL 2.1+. Knihovna je slinkovaná staticky do kernelu (GPLv3+),
to LGPL dovoluje. Jediná změna je patch 1 v `docker/fetch_csound.sh`: oprava
pádu opcodu `midion` (ukazatel `port` ve struktuře `KOUT_ON`). Zdroj je archivovaný v `archive/src/csound/`.
Demo `.csd` jsou vlastní práce pod GPLv3+, nástroje upravené ze sbírek jsou
pod GPLv3 (FLOSS Manual, csound-explore).
