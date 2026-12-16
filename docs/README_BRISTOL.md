# README – engine Bristol (č. 31)

Emulace klasických analogových syntezátorů z projektu **Bristol** (Nick Copeland,
1996–2012, https://bristol.sourceforge.net, vydání 0.60.11, GPLv3+) jako engine
ACRSynth. Uživatelský popis (varianty, MIDI, nastavení) je v `README_ACRSynth.md`,
kapitola 31; tady je přehled implementace a postup údržby.

## Co je převzaté

Bristol je linuxová aplikace ze dvou procesů: **engine** (`bristol`: audio a MIDI
vlákna, JACK/ALSA, operátory a algoritmy nástrojů) a **GUI** (`brighton`: X11 panely,
paměti). Komunikují přes socket zprávami „operátor / parametr / hodnota“.

ACRSynth přebírá:

| Část | Soubory | Jak |
|---|---|---|
| operátory | `dco`, `envelope`, `dca`, `filter`, `filter2`, `noise`, `lfo`, `prophetdco`, `hpf`, `junodco`, `dimensionD` (chorus), `expdco`, `arpdco`, `ringmod`, `blo` | kopie beze změny |
| algoritmy nástrojů | `bristolmm.c` (Mini), `bristolexplorer.c` (Voyager), `bristolprophet.c`, `bristolobx.c`, `bristoljuno.c`, `bristolodyssey.c` | kopie, Odyssey s opravou PPC |
| správa hlasů | `audioEngine.c` (`doAudioOps`), `midinote.c`, `arpeggiator.c`, `activesense.c`, `soundManager.c`, `libbristol` `mixroutines.c`, `opmgt.c` | kopie beze změny |
| GUI emulací | `brightonMini.c`, `brightonExplorer.c`, `brightonProphet.c`, `brightonOBX.c`, `brightonJuno.c`, `brightonOdyssey.c` | kopie beze změny, překládá se bez oken |
| paměti | `memory/<nástroj>/*.mem` | převedené do `bristolmemories.c` |

Vše v `src/synth/bristol/upstream/` (hlavičky jen použité, změny označené
`ACRSynth:`), originál v `archive/src/bristol/`.

Vlastní kód:
- `src/synth/bristol/bristolhost.c` – náhrada démona (paleta, hlasy, MIDI, NRP,
  systémové zprávy, malloc s počítáním), C rozhraní `include/synth/bristol/bristolhost.h`
- `src/synth/bristol/bristolgui.c` – bezhlavá náhrada libbrighton pro GUI soubory
- `src/synth/bristol/bristolcore.cpp` – C++ jádro: varianty, presety, CC → ovladače
  panelu, zisk, flush-to-zero (`include/synth/bristol/bristolcore.h`)
- `src/synth/bristolsynth.cpp` – obal `CSynthBase` (Circle, displej, zátěž)

Podrobnosti a poučení: `ACRSynth_internals.md` (oddíl Bristol).

## Údržba

- **Paměti znovu:** `C:\ProgramData\anaconda3\python.exe -I tests\bristol\gen_memories.py`
  (čte rozbalený tarball v `archive/src/bristol/extracted/`).
- **Test:** `tests/bristol/build_bristol_test.sh` (viz `TESTS_BRISTOL.md`), kontrola
  kernelu bez stavby `tests/bristol/check_aarch64.sh`, alokace `trace_alloc.sh`.
- **Nová emulace:** viz `TODO_BRISTOL.md` (new features).
- Knoby MIDI klávesnice: profil 31 v `src/controllermap.cpp`, indexy ovladačů panelu
  v tabulce `Variants` v `bristolcore.cpp` (názvy ovladačů vypíše
  `BristolGuiGetControlName`).

## Licence

Bristol: GPLv3 nebo novější (hlavičky souborů, `COPYING`) – slučitelné s ACRSynth
(GPLv3). Paměti jsou součástí distribuce Bristolu.
