# TESTS – Prophet VS (Sequential Prophet VS, PicoFaceVS)

Nástroj Prophet VS enginu Pico (jádro `CProphetVSCore`) nepotřebuje ROM; testy běží v Dockeru (obraz `mt32pi-build`) z repozitáře.
Výstupy do `out\prophetvs\`.

<!-- INDEX:START – generuje tools/tests_index.py, ručně neupravovat -->

## Přehled

Stav: **OK** prošel · **CHYBA** ukazuje otevřenou chybu · **ČÁSTEČNĚ** část neověřena · **MĚŘENÍ** výkon/paměť (srovnávací hodnoty) · **DIAGNOSTIKA** jednorázové hledání příčiny · **NÁSTROJ** pomocný skript · **ZASTARALÉ** už neplatí. Opakovat: **ano** = vhodný jako regresní test.

Celkem 4 záznamů: OK 2, NÁSTROJ 2.

| Test | Stav | Opakovat | Prostředí | Klíče |
|---|---|---|---|---|
| 2026-12-21 17-59-00 gen_data – generování dat PicoFaceVS bez ROM | NÁSTROJ | ano | Win | PROPHETVS, PICOFACEVS, VLNY, GENERÁTOR |
| 2026-12-21 18-00-00 vs_wave_survey – přehled vln VS z harmonické tabulky | NÁSTROJ | ne | Win | PROPHETVS, VLNY, PRESETY |
| 2026-12-21 18-40-00 prophetvs_wav_test – engine, jádro, presety, SysEx, zátěž | OK | ano | Docker | PROPHETVS, PICOFACEVS, SYSEX, ZÁTĚŽ, WAV |
| 2026-12-21 18-50-00 check_aarch64 – překlad pro Pi (newlib) | OK | ano | Docker | PROPHETVS, AARCH64, NEWLIB, PŘEKLAD |

<!-- INDEX:END -->

## 2026-12-21 18-40-00 prophetvs_wav_test – engine, jádro, presety, SysEx, zátěž
- Stav: **OK** · Opakovat: ano · Prostředí: Docker · Klíče: PROPHETVS, PICOFACEVS, SYSEX, ZÁTĚŽ, WAV

Jádro se volá přes rozhraní nástroje (`Initialize(Rate)` s textem chyby,
`Render(L, R, n)` po 100 vzorcích – jiná délka než vnitřní blok 64,
`ProgramChange`, `ShortMessage`, `SysEx`, `LoadBank`). Překládá PicoFaceVS (`provs_engine.cpp`, C++17, `-w`), `prophetvscore.cpp`
(`-Wall -Wextra -Werror`, hlavičky enginu `-isystem`) a
`tests/prophetvs/prophetvs_wav_test.cpp` nativním g++ v kontejneru. Návratový
kód 0 = ALL OK. WAVy: `prophetvs_presets.wav` (všech 16 programů, akord
48/60/64/67 2 s + 1 s doznění), `prophetvs_joystick.wav` (GLASS s joystickem
vlevo a vpravo), `prophetvs_userwave.wav` (uživatelská vlna 0 z dumpu).

```powershell
$W = (Get-Location).Path; docker run --rm -v "${W}:/src:ro" -v "${W}\out:/out" mt32pi-build sh /src/tests/prophetvs/build_prophetvs_test.sh
```

Části testu a výsledky (2026-12-21, znovu po přestavbě na jádro nástroje Pico
se stejnými hodnotami):
1. **Presety:** 16 vlastních programů s názvy, program change 5 vybere 5,
   program change 99 (mimo banku) se ignoruje.
2. **Ladění** (program se čtyřmi sinusy SysExem do slotu 15): A4 440,00 Hz,
   C4 261,63 Hz, A5 880,00 Hz, A1 55,00 Hz (vše < 0,01 centu), A3 + coarse 12
   = 440,00 Hz.
3. **Úrovně** (akord, velocity 100, před obalem): špička 0,21–0,61
   (−13,5 až −4,4 dBFS), RMS −28 až −14 dBFS; po note off všechny hlasy
   uvolněné (0,1–8,2 s podle doznění programu) a ticho (< 1e-4).
4. **Knoby:** CC 74 na SYNBASS mění jas 0,054 < 0,062 < 0,087 (CC 10 / 64 /
   120), změna programu knob vrátí; CC 16 joystick na GLASS: jas vlevo 0,055 <
   vpravo 0,266; CC 121 vycentruje joystick.
5. **SysEx:** banka 100 programů (16 405 B) z `.syx` → 100 presetů, názvy a
   cutoff podle dat; soubor bez programů VS → chyba a vlastní banka; dump
   programu do slotu 3 přes MIDI; program s vlnou 0 bez dumpu vln = ticho, po
   dumpu vln `F0 01 0A 7F` (obdélník) hraje 261,6 Hz; vlastní banka smaže
   uživatelské vlny.
6. **Zátěž** (8 hlasů, 48 kHz, PC v Dockeru): 2,4–3,2 % reálného času, nejhorší
   VS BRASS / E PIANO; po přestavbě na jádro nástroje (Render L/R) 2,5–4,5 %
   (rozptyl měření na PC). Před flush-to-zero měl PLUCK 6,7 % (denormály
   v doznívajících filtrech) → FTZ v `CProphetVSCore::Render`.

## 2026-12-21 18-50-00 check_aarch64 – překlad pro Pi (newlib)
- Stav: **OK** · Opakovat: ano · Prostředí: Docker · Klíče: PROPHETVS, AARCH64, NEWLIB, PŘEKLAD

`tests/prophetvs/check_aarch64.sh`: `provs_engine.cpp` (C++17, `-w`) a
`prophetvscore.cpp` (C++17, `-Werror`) s přepínači kernelu Pi
(aarch64-none-elf, circle-stdlib). Obal (engine Pico) je v jiné větvi; samostatný
engine 58 (`backup/prophetvs-standalone`) prošel i s obalem, `controllermap.cpp`,
`panel.cpp`, `config.cpp` a `mt32pi.cpp`. Nedefinované symboly z libm: `cosf`,
`exp2f`, `expf`, `logf`, `lroundf`, `sinf`, `tanf` (newlib je má). Velikost:
engine 162 kB kódu a dat (vlny 130 kB) + 55 kB BSS (banka 100 programů,
uživatelské vlny), jádro 8 kB.

```powershell
$W = (Get-Location).Path; docker run --rm -v mt32pi-work:/work:ro -v "${W}:/src:ro" mt32pi-build sh /src/tests/prophetvs/check_aarch64.sh
```

## 2026-12-21 18-00-00 vs_wave_survey – přehled vln VS z harmonické tabulky
- Stav: **NÁSTROJ** · Opakovat: ne · Prostředí: Win · Klíče: PROPHETVS, VLNY, PRESETY

`tests/prophetvs/vs_wave_survey.py` vypíše pro vlny 32–125 těžiště spektra,
podíl lichých harmonických, podíl základní harmonické a nejvyšší harmonickou
nad −40 dB. Použito k výběru vln pro 16 vlastních programů v
`prophetvscore.cpp` (např. 32 sinus, 33 pila, 34 obdélník, 45/46/85/102 jasné
bez základní, 47/93 jen liché).

```powershell
C:\ProgramData\anaconda3\python.exe -I tests\prophetvs\vs_wave_survey.py
```

## 2026-12-21 17-59-00 gen_data – generování dat PicoFaceVS bez ROM
- Stav: **NÁSTROJ** · Opakovat: ano · Prostředí: Win · Klíče: PROPHETVS, PICOFACEVS, VLNY, GENERÁTOR

`tools/vs_data/gen_data.py --no-rom` (PicoFaceVS, Python 3 + numpy) zapsal
`src/synth/prophetvs/picofacevs/provs/gen/wavetables.h` a `rom_tables.h`
(„Without ROM. Waves: harmonic table“, špička vln 1,2651), `pvm_state.h`
zapsal `gen_pvm.py` z kolekce bez dat Behringer. Příkaz je v
`docs/README_PROPHETVS.md`.
