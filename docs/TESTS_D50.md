# TESTS – D-50 (Roland D-50, PicoFaceD5)

PCM ROM D-50 a tovární patche nejsou v gitu ani v `out\sdcard\`. Skutečná ROM
zatím není ani v `archive\roms\d50\` – testy proto ověřují dekodér falešnou
ROM (kódovanou inverzně) a banky syntetickými bulk dumpy sestavenými v testu.
Složka ROM se mountuje **jen pro čtení**.

<!-- INDEX:START -->
<!-- INDEX:END -->

## 2026-12-20 16-30-00 d50_wav_test – jádro D-50, banky SysEx a dekodér ROM
- Stav: **OK** · Opakovat: ano · Prostředí: Docker · Klíče: D50, PICOFACED5, SYSEX, ROM, ZÁTĚŽ

Překládá `src/synth/d50/d50core.cpp` (`-Wall -Wextra -Werror -std=gnu++17`,
hlavičky PicoFaceD5 jako `-isystem`) a `tests/d50/d50_wav_test.cpp` nativním
g++ v kontejneru `mt32pi-build`. Výstup do `out/d50/` (`d50_norom.wav`, se
skutečnou ROM i `d50_demo.wav`). Návratový kód 0 = OK, 1 = chyba.

```powershell
powershell -ExecutionPolicy Bypass -File tests\d50\run_d50_test.ps1
powershell -ExecutionPolicy Bypass -File tests\d50\run_d50_test.ps1 D:\Sources\CPP\ACRSynth\archive\roms\d50
```

Části testu:
1. **Bez ROM (presety):** 8 presetů, Soft Pad A4 / A3, pitch bend o 2
   půltóny, 16 hlasů a krádež 17. noty, uvolnění hlasů po note off, zátěž
   16 hlasů, bez NaN, knob cutoff (CC 74) zavře TVF, špičky všech presetů,
   ukázka `d50_norom.wav`.
2. **Banka SysEx** (sestavená v testu, 64 patchů „TEST nn“, DT1 s kontrolním
   součtem): načtení, název patche, odmítnutí chybného součtu, cizího souboru
   a struktury mimo rozsah; 2 banky nahradí presety; bank select + program
   change; DT1 do dočasné oblasti přejmenuje hraný patch; DT1 do paměti
   patchů uloží patch do banky (RAM).
3. **Dekodér ROM** (falešná ROM kódovaná inverzní permutací bitů a log2):
   neplatná ROM se nepozná jako D-50, zdvojený výpis se složí na 256 kB,
   dekódování = původní vzorky (čip A pak B), Fantasia s PCM zní.
4. **Skutečná ROM** (jen když je složka `/roms`): poznání podle CRC32, banky
   `.syx` ze složky, ukázka `d50_demo.wav`.

| Část | Výsledek 2026-12-20 |
|---|---|
| 1 presety | OK – A4 440,17 Hz, A3 220,06 Hz, bend 246,97 Hz; 16/16 hlasů, špička 16 hlasů 0,957 / 0,961; cutoff 64 → 0: HF 0,0106 → 0,0000 |
| 1 špičky presetů | Fantasia 0,496, Glass Voices 0,714, Soft Pad 0,802, Bell Ring 0,577, **Steel Pluck 0 (P*S) a Breath Choir 0 (P+P) – bez ROM mlčí**, Digital Bass 0,632, Sweep Lead 0,497 |
| 1 zátěž | 16 hlasů 13,7–14,7 % reálného času na PC (Docker, souběžně jiné buildy) |
| 2 banky | OK – vše podle očekávání |
| 3 dekodér | OK – max. chyba 0,00011, Fantasia s falešnou PCM špička 0,142 |
| 4 skutečná ROM | **neověřeno** – ROM není k dispozici |

Poučení: presety PicoFaceD5 s parciály PCM bez ROM mlčí (struktury P*S, P+P),
proto engine bez ROM nestartuje (init error), i když by syntetické presety
hrály.

## 2026-12-20 16-35-00 make_pcm_table – tabulka vzorků PCM z JSON
- Stav: **NÁSTROJ** · Opakovat: ano · Prostředí: Win · Klíče: D50, PICOFACED5, PCM, ROM

`tests/d50/make_pcm_table.py` převede `src/synth/d50/picofaced5/d5_sample_table.json`
(začátky, délky, smyčky a ladění 100 vzorků, změřené autorem PicoFaceD5 ze
zvuku – bez dat ROM) na hlavičku `d5_pcm_table.h` (namespace `d5`,
`PcmSample`, `kPcmCount` 100, `kPcmWords` 262144). Použito pro vygenerování
hlavičky v gitu; spustit znovu jen při aktualizaci PicoFaceD5.

```powershell
C:\ProgramData\anaconda3\python.exe -I tests\d50\make_pcm_table.py
```

## 2026-12-20 16-40-00 d50_bench – zátěž jádra D-50 na PC
- Stav: **MĚŘENÍ** · Opakovat: ano · Prostředí: Docker · Klíče: D50, PICOFACED5, ZÁTĚŽ

`tests/d50/d50_bench.cpp` (`tests/d50/build_d50_bench.sh`): presety Soft Pad,
Fantasia, Bell Ring, Sweep Lead bez ROM, efekty vypnuté / zapnuté, 1 a 16
hlasů, 10 s výstupu 48 kHz; druhý běh s FTZ/DAZ.

```powershell
docker run --rm -v "D:\Sources\CPP\ACRSynth:/src:ro" mt32pi-build sh /src/tests/d50/build_d50_bench.sh
```

| Měření | Výsledek 2026-12-20 (PC, Docker) |
|---|---|
| 1 hlas | ~2,4 % reálného času (z velké části efekty: reverb a chorus) |
| 16 hlasů | 10–16 % podle presetu |
| FTZ/DAZ | rozdíl malý (denormály nejsou problém) |
| 2. běh (Docker vytížený ~10 souběžnými buildy jiných session) | 1 hlas 3,5–9 %, 16 hlasů 20–39 % – hodnoty rozházené (bez efektů občas víc než s nimi), jen orientačně; měřit na klidném PC |

Odhad Pi 3: poměr PC : Pi 3 z dřívějších měření (7–10×) dává pro 16 hlasů
100–140 % jádra, porovnání s RP2350 autora (12 hlasů na 150 MHz Cortex-M33)
naopak rezervu – **nejisté, rozhodne log „Render load“ na desce**. Proto
governor (ukončení doznívajících hlasů při zátěži nad 86 / 92 %) a
`[d50] voices`.

## 2026-12-20 16-45-00 check_aarch64 – překlad D-50 pro kernel Pi
- Stav: **OK** · Opakovat: ano · Prostředí: Docker · Klíče: D50, AARCH64, KERNEL, CONTROLLERMAP

`tests/d50/check_aarch64.sh`: `aarch64-none-elf-g++` s přepínači kernelu
(newlib z circle-stdlib, `-Wall -Wextra -Werror`), `d50core.cpp` s
`-std=gnu++17 -isystem src/synth/d50/picofaced5` jako v `Kernel.mk`, dále
`d50synth.cpp`, `controllermap.cpp`, `config.cpp` (static_assert pořadí
`TSynth`) a `panel.cpp`. Objekty jen do `/tmp` kontejneru – nesahá na
sdílený build Pi.

```powershell
docker run --rm -v mt32pi-work:/work:ro -v "D:\Sources\CPP\ACRSynth:/src:ro" mt32pi-build sh /src/tests/d50/check_aarch64.sh
```

Výsledek 2026-12-20: OK – `d50core.o` 83,8 kB kódu + 1,4 kB bss, `d50synth.o`
13,5 kB.

## 2026-12-20 16-50-00 controllermap_test – profil D-50
- Stav: **OK** · Opakovat: ano · Prostředí: Docker · Klíče: D50, CC, CONTROLLERMAP, INFOSCREEN

`tests/infoscreen/controllermap_test.cpp`: profil 51 D-50 – K1 → CC 74
(cutoff), K3 → CC 8 (balance), F3 → CC 1 (modulace); static_assert počtu
profilů podle `TSynth` (52, včetně zástupců 47–50) prošel. Příkaz v hlavičce
`tests/infoscreen/build_infoscreen_test.sh` (v podsession bez svazku
`mt32pi-work`, binárky jen v kontejneru).
