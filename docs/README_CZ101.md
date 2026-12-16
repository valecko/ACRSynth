# CZ-101 – fázové zkreslení Casio (engine 33)

Uživatelský popis (varianty, CC, nastavení) je v `README_ACRSynth.md`, kapitola
„33 · CZ-101“. Tady je stavba enginu a zdroje.

## Zdroje a licence
- **MAME** `src/devices/sound/upd933.cpp/.h` (Devin Acker, **BSD-3-Clause**), commit
  `148ff819`: emulace čipu NEC/Casio uPD933. Port v `src/synth/cz101/upd933.cpp` a
  `include/synth/cz101/upd933.h` – bez `device_t` / `sound_stream`, výpočet vzorku a
  obálek beze změny, úpravy s anglickým komentářem `ACRSynth:`. Licenční hlavička
  MAME zůstává v souborech. Originály: `archive/src/mame/`.
- **MAME** `src/mame/casio/cz101.cpp`, `cz230s.cpp` (Devin Acker, Dirk Best, BSD-3):
  jen reference zapojení čipu, nic se nepřebírá.
- **Formát tónů** podle editoru **Edisyn** `CasioCZ.java` (Sean Luke, Apache-2.0),
  commit `d17e899`: nibbly, hlavička, obálky, key follow a převodní tabulky
  panelových hodnot (rate, level, vibrato) – jen fakta o formátu, žádný kód. Tabulky
  vygeneroval `tests/cz101/gen_tables.py`. Originál: `archive/src/edisyn/`.
- Vestavěné tóny jsou vlastní (žádné tovární tóny Casio). Firmware CZ (uPD7810) a
  ROM se nepoužívají.

## Soubory
| Soubor | Obsah |
|---|---|
| `include/synth/cz101synth.h`, `src/synth/cz101synth.cpp` | `CCZ101Synth` (CSynthBase): banky ze `SD:cz101/*.syx`, SysEx, varianta = banka, preset = tón, LCD, zátěž, soft limiter |
| `include/synth/cz101/cz101core.h`, `src/synth/cz101/cz101core.cpp` | `CCZ101Core`: MIDI vrstva místo firmwaru (alokace hlasů, obálky, vibrato, key follow, knoby), převzorkování windowed-sinc |
| `include/synth/cz101/cz101voice.h`, `src/synth/cz101/cz101voice.cpp` | tón (`TCZ101Tone`), čtení / zápis SysEx CZ-101 a CZ-1, převodní tabulky, 16 vestavěných tónů |
| `include/synth/cz101/upd933.h`, `src/synth/cz101/upd933.cpp` | port čipu uPD933 z MAME |
| `tests/cz101/` | host test (WAV, SysEx, ladění, polyfonie, zátěž), kontrola překladu aarch64, generátor tabulek |
| `sdcard/cz101/README.txt` | složka bank na SD kartě |

## Jak to funguje
- **Čip:** 8 hlasů, 40 kHz (takt 4,48 MHz / 112), výstup součet hlasů asi ±32760
  (jeden hlas ±4000). Registry (16bitové slovo): `0x00+v` krok DCA, `0x10+v` DCO,
  `0x20+v` DCW (bit 15 směr dolů, bity 8–14 rate, bit 7 sustain, bity 0–6 cíl),
  `0x60+v` výška (půltóny v 7.9 pevné řádové čárce; nota čipu 62 = A4 = 442 Hz),
  `0x68+v` vlny a modulace (lichý registr = linka 1, sudý = linka 2; bity modulace
  na sudém registru platí pro hlas (v+6)&7), `0x98+v` reset fáze.
- **Rate obálky** čipu = (8 | r&7) << (r >> 3). Cíl: DCA level << 18, DCW << 19,
  DCO (lvl & 0x3F) << 16 nebo << 21 při bitu 6.
- **Náhrada firmwaru:** obálka se posouvá po krocích, když čip dosáhne cíle
  (`env_done()` místo IRQ). Krok se sustain bitem drží, krok END zastaví. Uvolnění
  klávesy skočí na krok za sustainem; když za ním nic není, DCA jde na nulu rychlostí
  END kroku. Hlas se uvolní, až je DCA po uvolnění zastavená na nule.
- **Dvojice hlasů** pro tón 1+2' (linka 1 lichý, linka 2 sudý hlas): 5→0, 7→2, 1→4,
  3→6 – tak čip páruje ring / noise modulaci.
- **Ladění:** MIDI nota → (nota − 7) · 512 + korekce −40 (= 6144 · log2(440/442),
  čip ladí A4 na 442 Hz), plus oktáva a detune tónu, bend a vibrato.
- **Řídicí takt** každých 32 vzorků čipu (0,8 ms): vibrato (trojúhelník, pila
  nahoru / dolů, čtverec; zpoždění), pitch bend, zápis výšek, uvolnění hlasů.
- **Hlasitost:** (CC 7 · CC 11 / 127²)², výstup × 2/32768, DC blocker (pól 0,99869),
  pak polyfázový windowed-sinc převzorkovač (jako TX81Z, mono) a soft limiter.
- **Velocity:** CZ-101 velocity nemá. Citlivost = větší z knobu CC 70 a citlivosti
  DCA z tónu CZ-1 (0–15); maximum = −40 kroků úrovně DCA při velocity 0.
- **SysEx:** `ParseMessage` pozná 4 formáty podle délky a příkazu (263 B příkaz 30,
  264 B příkaz 20 pp, CZ-1 295 / 296 B s názvem), `Parse` projde soubor s více
  zprávami (F0 … F7). `Encode` (264 B) slouží testu (round trip).

## Odhady (bez originálu ani firmwaru)
Rychlost a hloubka vibrata, zpoždění, mod wheel, key follow DCA / DCW a velocity
jsou odhadnuté (vzorce v `TODO_CZ101.md`). Ověřit proti nahrávkám originálu nebo
emulaci MAME s ROM.

## Testy
Viz `TESTS_CZ101.md`. Host test:
`MSYS_NO_PATHCONV=1 docker run --rm -v "<kořen>:/src:ro" -v "<kořen>\out\cz101:/out" mt32pi-build sh /src/tests/cz101/build_cz101_test.sh`
