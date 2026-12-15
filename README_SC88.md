# SC-88 – Roland Sound Canvas SC-88 / SC-88Pro (engine 41)

Uživatelský popis (ROM, knoby, nastavení) je v `README_ACRSynth.md`, kapitola
„41 · SC-88“. Tady je stavba enginu, zdroje a měření zátěže.

Roland SC-88 (1994) a SC-88Pro (1996) jsou GS moduly Sound Canvas druhé a třetí
generace (64 hlasů, 2 × 16 partů, dozvuk, chorus, delay; Pro navíc 64 typů
inzertního efektu). Engine emuluje celý stroj podle MAME s původním firmwarem.

**Stav (2026-12-15):** engine je hotový a v menu. **Host test s ROM:** všech 6
firmwarů (SC-88 1.02 / 1.03 / 1.04 / VL 1.04, SC-88Pro 1.02 / 1.04) nabíhá za
0,54–0,71 s emulovaného času, hraje z MIDI (A4 440,1 Hz), bez nelegální
instrukce a bez nenamapovaného přístupu. Nikdo zatím neposlouchal a Windows
verze se SC-88 nebyla spuštěna. **Na Raspberry Pi 3 se nespouští** (zátěž, viz
níže), jen ve Windows.

## Zdroje a licence
- **MAME** commit `148ff819` (**BSD-3-Clause**), originály v `archive/src/mame/`:
  - `src/mame/roland/roland_sc88.cpp` (AJR, superctr): zapojení stroje,
    rozprostření vlnových ROM (`init_sc88`), mapy paměti obou modelů.
  - `src/mame/roland/sc88_sub.cpp/.h` (superctr): HLE sub-CPU M38881M2 (jeho ROM
    není vyčtená); příjem MIDI, dělení SysEx na bloky, dual-port RAM a semafor.
  - `src/devices/sound/roland_xp.cpp/.h` (superctr, giulioz): PCM čip „XP“
    MBCS30109 – 64 hlasů, filtr, obálky, efektový DSP (dozvuk, chorus, delay).
  - `src/devices/sound/roland_lsp.cpp/.h` (superctr): LSP MB87837 – inzertní
    efekty SC-88Pro.
  - `src/devices/cpu/h8500/h8510.cpp/.h` (R. Belmont, AJR): periferie H8/510
    (HD6415108); jádro H8/500, INTC a watchdog sdílí s TG100.
  - `src/devices/video/hd44780.cpp` (Sandro Ronco): LCD 2 × 40 znaků (jen
    reference, port drží jen paměť znaků).
- **ROM** Roland se nepřibalují. Uživatel je kopíruje do `SD:sc88/`
  (`sdcard/sc88/README.txt`), poznají se podle CRC32. Archiv s README (původ,
  CRC, SHA1): `archive/roms/sc88/` (mimo git).

## Soubory
| Soubor | Obsah |
|---|---|
| `include/synth/sc88synth.h`, `src/synth/sc88synth.cpp` | `CSC88Synth` (CSynthBase): hledání ROM ve složce podle CRC32, model = varianta, preset = program kanálu 1, převod CC 74/71/73/72 na GS NRPN, LCD, zátěž, limiter; na Pi jen chyba `Too slow for Pi 3` |
| `include/synth/sc88/sc88core.h`, `src/synth/sc88/sc88core.cpp` | `CSC88Core`: tabulka ROM, prohození bajtů firmwaru 1.02/1.03, rozprostření vlnových ROM, náběh, MIDI do sub-CPU, převzorkování 32 kHz na výstup (polyfázový Kaiser, 64 odboček), názvy GM |
| `include/synth/sc88/sc88emu.h`, `src/synth/sc88/sc88cpu.cpp` | ruční port `roland_sc88.cpp` + `sc88_sub.cpp`: mapy paměti SC-88 / SC-88Pro, interní registry H8/510, porty, gate array (IRQ0), LCD, HLE sub-CPU (IRQ2), synchronizace XP podle cyklů CPU |
| `include/synth/sc88/roland_xp.h`, `src/synth/sc88/roland_xp.cpp` | čip XP; `.cpp` strojově generuje `tests/sc88/port_xp.py` |
| `include/synth/sc88/roland_lsp.h`, `src/synth/sc88/roland_lsp.cpp` | LSP (jen Pro); `.cpp` strojově generuje `tests/sc88/port_lsp.py` |
| `include/synth/h8500/h8500core.h`, `h8500periph.h`, `src/synth/h8500/` | jádro H8/500 a periferie (INTC, FRT, 8bit časovač, SCI, ADC, watchdog) společné s TG100 |
| `tests/sc88/` | host test, syntetická zátěž XP (`xp_bench`), kontrola aarch64, generátory portů |
| `sdcard/sc88/README.txt` | složka ROM na SD kartě |

## Jak to funguje
- **Stroj:** CPU HD6415108 (H8/510) na 10 MHz, režim 4 (maximální, 16bitová
  sběrnice). SC-88: firmware 512 KB na 0–0x7ffff, NVRAM 64 KB na 0x80000 (zrcadlo
  RAM 0x8000–0xffff a 0xe8000), XP na 0xe0000, sub-CPU 0xf0000, gate array 0xfc100.
  SC-88Pro: firmware 1 MB, NVRAM 0xc00000, XP 0xc80000, sub-CPU 0xe00000, gate
  array 0xefc100, LSP 0xf00000.
- **XP:** 8,192 M cyklů/s, rámec = 64 hlasů × 4 cykly → **32 kHz**. Dopočítává se
  líně podle času CPU (poměr 512/625) při každém přístupu na čip, na portu 7
  (IRQ XP) a na konci dávky. Výstup je port C (24 bitů); na Pro i port D přes LSP
  (neověřeno, zda D nedubluje C).
- **ROM:** firmware SC-88 1.04 a Pro jsou už v pořadí sběrnice, SC-88 1.02 / 1.03
  a VL mají prohozené bajty slov. Vlnové ROM mají v blocích 256 KB přeházené
  adresní a datové vodiče (`init_sc88`), přepočítají se při startu; XP vidí čip *k*
  na oblastech 16k… (SC-88 2 MB = 2 oblasti, Pro 4 MB = 4 oblasti).
- **MIDI:** bajty jdou do fronty (8 KB) a do HLE sub-CPU po 320 µs (3 200 cyklů,
  31 250 Bd). HLE skládá zprávy jako MAME: krátké zprávy do registrů 0xdc–0xdf
  s IRQ2, SysEx po blocích 0x24 bajtů v dual-port RAM se semaforem.
- **Start:** emulace běží, dokud firmware poprvé nesnímá tlačítka panelu přes port
  sub-CPU (režim 4 registru SPCON, ~150 ms – hlavní smyčka běží), pak ještě
  500 ms; limit 5 s. Registr IPC mode 0xd8 firmware nezapisuje (první odhad
  kritéria byl špatný, náběh pak trval celý limit). Celkem 0,54–0,71 s
  emulovaného času, na PC 0,8–1,6 s. LCD ještě ~2 s po startu prochází úvodní
  obrazovky (`COMPUTER SW:MIDI`, nastavení vstupů), MIDI už se hraje.
- **Odchylky od MAME:** přetečení watchdogu se jen počítá (MAME
  resetuje CPU), LCD jen paměť znaků, přepínače panelu vrací 0xff (nic
  stisknuto), ADC kanál 0 = 0x2a0 (baterie). Výstup TX sub-CPU (MIDI OUT) se
  zahazuje.

## Zátěž (měřeno 2026-12-15)
**S firmwarem** (host test, 1 s výstupu 48 kHz, PC i5-3570 3,4 GHz v Dockeru; PC
bylo vytížené jinými procesy ~40 %, hodnoty kolísají 2–3×, uvedené jsou
nejnižší naměřené):

| Model | bez not | 16 not |
|---|---|---|
| SC-88 | **360 ms** (až 980) | **450 ms** (až 1 300) |
| SC-88Pro | **600 ms** (až 1 600) | **690 ms** (až 1 900) |

Tedy **SC-88 ≈ 0,4–0,5 a Pro ≈ 0,6–0,7 jádra PC** v klidu. Při vytíženém PC
může Pro nestíhat v reálném čase (viz `TODO_SC88.md`).

Čip XP zvlášť, synteticky (`tests/sc88/xp_bench.cpp`:
náhodná 8MB vlna a náhodný program DSP, N hlasů ve smyčce). PC i5-3570 3,4 GHz
v Dockeru, ms CPU na 1 s zvuku:

| XP | 0 hlasů | 32 hlasů | 64 hlasů |
|---|---|---|---|
| s DSP | 245–277 | 420 | 619–684 |
| bez DSP | 95–98 | – | 409–522 |

Firmware nastaví 64 hlasů vždy (smyčka XP běží přes všechny), DSP (dozvuk,
chorus, delay) stojí ~180 ms. CPU H8/510 podle TG100 ~100 ms. Odhad bez ROM
(SC-88 0,4–0,7 jádra PC) měření s firmwarem potvrdilo; LSP Pro přidá ~250 ms. Stroj s čekací smyčkou místo firmwaru (XP
naprázdno) ~10 ms.

**Raspberry Pi 3** (Cortex-A53 1,2 GHz, podle ostatních enginů 4–6× pomalejší
než toto PC na jedno jádro): SC-88 **150–270 %**, Pro **240–420 %** jednoho
jádra – nereálné. Proto na Pi
engine hned hlásí `Too slow for Pi 3` (zůstává v menu). Rozhodnutí koordinátora
2026-12-15: plný engine jen pro Windows, na Pi init error; uživatel o tom ví.

**Podklad pro pozdější přehodnocení** (odhady odvozené z měření na PC):

| Varianta | Zátěž na jádro | Verdikt |
|---|---|---|
| Pi 3 (A53 1,2 GHz), současný kód | 150–400 % | nejde |
| Pi 3 + optimalizace (2–3×) | 60–200 % | nespolehlivé, bez rezervy |
| Pi 3 + optimalizace + 2 jádra (XP DSP / hlasy na druhém jádře) | 35–100 % | hranice, Circle má jen jádro 0 pro audio, vlákna nutno přidat |
| Pi 4 (A72 1,5–1,8 GHz, ~2,5× Pi 3) | 60–160 % | s optimalizací reálné |
| Pi 5 (A76 2,4 GHz, ~5× Pi 3) | 30–80 % | reálné i bez optimalizace (SC-88), Pro těsně |

Optimalizace, které dávají smysl (podle profilu `xp_bench`: DSP ~180 ms,
smyčka 64 hlasů ~420 ms na 1 s na PC):
- **vynechat nečinné hlasy XP** – firmware hlasy nevypíná, ale nečinný hlas má
  nulovou obálku; podle hudby 1,5–3× na smyčce hlasů;
- **NEON / SIMD smyčky hlasů** (filtr a interpolace 4 hlasy naráz) ~1,5–2×;
- **DSP s pevnou řádovou čárkou** (jako originál, 24 bitů) ~1,3×, případně
  volba „bez efektů“ jako u Ensoniq (−180 ms);
- **rozdělení na jádra:** CPU H8 + hlasy XP na jednom, DSP XP (+ LSP) na druhém,
  synchronizace po rámcích – v Circle vyžaduje víc jader pro audio (zatím
  jádro 0); obecně ~1,6×.
Celkem odhad 2–3× na jednom jádře, s druhým jádrem 3–5×.

## Testy
Viz `TESTS_SC88.md`. Host test bez ROM:
`MSYS_NO_PATHCONV=1 docker run --rm -v "<kořen>:/src:ro" -v "<kořen>\out\sc88:/out" mt32pi-build sh /src/tests/sc88/build_sc88_test.sh`

S ROM (složka se sadou MAME, model `sc88` nebo `sc88pro`):
`… -v "<složka s ROM>:/rom:ro" … build_sc88_test.sh /rom sc88pro`
