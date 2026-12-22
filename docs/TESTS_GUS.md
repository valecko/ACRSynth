# TESTS – GUS (Gravis UltraSound, GF1 a InterWave z 86Boxu)

Patche (`.pat`) a sady (`ultrasnd.ini`, TiMidity `.cfg`) nejsou v gitu ani v
`out\sdcard\`. Freepats (GPL-2.0+) je v `archive\banks\gus\`, rozbalené v
`out\win\gus\`. Test bez dat si syntetické patche vytvoří sám (`out\gus\synth\`);
skutečná sada (např. freepats v `out\win\gus\`) se do testu mountuje **jen pro
čtení**.

<!-- INDEX:START – generuje tools/tests_index.py, ručně neupravovat -->

## Přehled

Stav: **OK** prošel · **CHYBA** ukazuje otevřenou chybu · **ČÁSTEČNĚ** část neověřena · **MĚŘENÍ** výkon/paměť (srovnávací hodnoty) · **DIAGNOSTIKA** jednorázové hledání příčiny · **NÁSTROJ** pomocný skript · **ZASTARALÉ** už neplatí. Opakovat: **ano** = vhodný jako regresní test.

Celkem 6 záznamů: OK 6.

| Test | Stav | Opakovat | Prostředí | Klíče |
|---|---|---|---|---|
| 2026-12-18 20-30-00 gus_wav_test – čip GF1 a přehrávač patchů | OK | ano | Docker | GUS, GF1, PATCH, 86BOX, ZÁTĚŽ |
| 2026-12-18 20-45-00 controllermap_test – profil GUS | OK | ano | Docker | GUS, CC, CONTROLLERMAP, INFOSCREEN |
| 2026-12-18 21-00-00 build Windows a Pi s GUS | OK | ne | Docker | GUS, BUILD, KERNEL, WINDOWS |
| 2026-12-19 09-30-00 gus_wav_test s freepats – skutečná sada patchů | OK | ano | Docker | GUS, FREEPATS, PATCH, RAM, ÚROVEŇ |
| 2026-12-21 19-30-00 gus_wav_test – InterWave (rozšířený režim, varianta IW) | OK | ano | Docker | GUS, INTERWAVE, LFO, PATCH, ZÁTĚŽ |
| 2026-12-21 19-40-00 check_aarch64 – GUS s InterWave pro Pi | OK | ano | Docker | GUS, INTERWAVE, AARCH64, NEWLIB |

<!-- INDEX:END -->

## 2026-12-18 20-30-00 gus_wav_test – čip GF1 a přehrávač patchů
- Stav: **OK** · Opakovat: ano · Prostředí: Docker · Klíče: GUS, GF1, PATCH, 86BOX, ZÁTĚŽ

Překládá `gf1.c` (`-w`), `guspatch.cpp` a `guscore.cpp` (`-Wall -Wextra
-Werror`) nativním g++ v kontejneru `mt32pi-build`. WAVy do `out/gus/`
(`gus_synthetic.wav`, s sadou `gus_patchset.wav`). Návratový kód 0 = OK, 1 = chyba.

```powershell
powershell -ExecutionPolicy Bypass -File tests\gus\run_gus_test.ps1
powershell -ExecutionPolicy Bypass -File tests\gus\run_gus_test.ps1 D:\Sources\CPP\ACRSynth\out\win\gus freepats.cfg
```

Části testu:
1. **Syntetické patche GF1PATCH110** (sestavené v testu): sinus 440 Hz 16 bitů
   se smyčkou a obálkou, 8bitový bez znaménka s obousměrnou smyčkou (mezi
   vrcholy sinu), bicí bez smyčky (kořen 220 Hz); sada TiMidity `.cfg`
   (`dir`, `bank 1` se přeskočí, chybějící patch, `pan=left`) a `ultrasnd.ini`.
   Pro 14, 24 a 32 hlasů: A4, smyčka zní i po konci dat, náběh obálky,
   uvolnění → ticho a volné hlasy; pitch bend +2, 8 bitů + panorama, bicí na
   kořeni vzorku dozní sami.
2. **RAM 1 MB:** 10 patchů po 200 kB (dva 16bitové vzorky) – všechny hrají
   440 Hz, rezidentní nejvýš 1024 kB (nejdéle nepoužité se uvolní), dva vzorky
   jednoho patche podle rozsahu kmitočtů.
3. **Zátěž:** 24 a 32 hlasů, 2 s zvuku.
4. **Skutečná sada** (jen s parametry): načtení, každý program (nota 60) a
   bicí nástroj sady musí znít (špička > 0,002), demo (stupnice, akord smyčců,
   bicí) do WAV.

| Část | Výsledek 2026-12-18 |
|---|---|
| 1 syntetické | OK – A4 440,14 / 439,64 / 439,75 Hz (14 / 24 / 32 hlasů, kmitočet čipu 44 100 / 25 725 / 19 293 Hz), smyčka RMS 0,022 po 1 s, ticho po uvolnění, bend 493,90 Hz, 8 bitů ping-pong 439,67 Hz vlevo, bicí 219,79 Hz |
| 2 RAM | OK – 10 patchů hraje, rezidentní 4 patche / 782 kB, dva vzorky patche hrají |
| 3 zátěž | OK – 24 hlasů 0,71 %, 32 hlasů 0,64 % reálného času na PC (méně hlasů = vyšší kmitočet čipu) |
| 4 skutečná sada | viz záznam 2026-12-19 (freepats) |

Odhad Pi 3 (7–10× pomalejší než PC, viz AWE32): **5–10 % jádra** pro 32 hlasů.

Poučení: obálka se samými rychlostmi 0x3F (= „??????“) je podle TiMidity
„podivná“ a vypne se – testovací patche proto mají realistické rychlosti.
Obousměrná smyčka na průchodech nulou sinu dělá zlom (měření kmitočtu
průchody nulou pak lže), proto smyčka mezi vrcholy.

## 2026-12-18 20-45-00 controllermap_test – profil GUS
- Stav: **OK** · Opakovat: ano · Prostředí: Docker · Klíče: GUS, CC, CONTROLLERMAP, INFOSCREEN

`tests/infoscreen/controllermap_test.cpp`: profil 45 GUS – K1 → CC 1, K4 →
CC 7, F1 → kanál 1 CC 7; static_assert počtu profilů podle `TSynth` (46) prošel.
Příkaz v hlavičce `tests/infoscreen/build_infoscreen_test.sh`.

## 2026-12-18 21-00-00 build Windows a Pi s GUS
- Stav: **OK** · Opakovat: ne · Prostředí: Docker · Klíče: GUS, BUILD, KERNEL, WINDOWS

Windows: `win/build_win.sh` v `mt32pi-win` → `out\win\ACRSynth.exe` (14 057 984 B,
obsahuje „Missing GUS patches“, `out\win\gus\README.txt`), archiv
`out\builds\ACRSynth 2026-12-18 21-06.exe`.
Pi: `docker/build_hammond.sh` v `mt32pi-build` → `out\kernel8.img` 6 470 716 B gz
(11 986 296 B nekomprimovaně; po AWE32 6 457 250 B gz, +13 KB), konec kernelu
0x101F4C8 < limit 0x1880000. První pokus selhal: newlib bez `std::lround`/`std::fmin`/
`std::fmax` → globální `lround`/`lroundf`/`fminf`/`fmaxf`, host test znovu OK. Na desce ani ve
Windows exe zatím nespuštěno.

## 2026-12-19 09-30-00 gus_wav_test s freepats – skutečná sada patchů
- Stav: **OK** · Opakovat: ano · Prostředí: Docker · Klíče: GUS, FREEPATS, PATCH, RAM, ÚROVEŇ

Stejný test, část 4 se sadou freepats 2006-02-19 (Debian
`freepats_20060219.orig.tar.gz`, SHA-256 shodný s `.dsc`, viz
`archive\banks\gus\README.md`):

```powershell
powershell -ExecutionPolicy Bypass -File tests\gus\run_gus_test.ps1 D:\Sources\CPP\ACRSynth\out\win\gus freepats.cfg
powershell -ExecutionPolicy Bypass -File tests\gus\run_gus_test.ps1 D:\Sources\CPP\ACRSynth\out\win\gus crude.cfg
```

| Sada | Výsledek |
|---|---|
| `freepats.cfg` | 128 patchů (72 melodických, 56 bicích), 30 286 kB; všechny zní, nejhlasitější špička 0,201; demo špička 0,248, RMS 0,035, RAM karty 740 kB |
| `crude.cfg` | 170 patchů, 42 791 kB; všechny zní; demo špička 0,248, RMS 0,034, RAM 791 kB |

Nalezeno a opraveno:
- **9 patchů freepats je větších než 1 MB** (Acoustic Brite Piano 2,35 MB,
  French Horn 2,3 MB, kytary, piano 1,34 MB …) – s RAM po celých patchích
  (jako ovladač Gravis) nehrály, demo mělo RAM 58 kB a špičku 0,129. RAM se
  teď plní po jednotlivých vzorcích (`CGusCore::MakeResident(const TGusSample*)`).
- **Úroveň:** demo RMS 0,020 proti AWE32 s `Creative_1mgm.sf2` 0,035 → výstup
  jádra ×7/32768 místo ×4/32768 (+4,9 dB); syntetické části bez ořezu (24 hlasů
  špička 0,70).

WAV: `out\gus\gus_freepats.wav`, `out\gus\gus_crude.wav` (neposlechnuto).

Po změně jádra znovu přeloženo: Windows `out\win\ACRSynth.exe` 14 058 496 B
(archiv `out\builds\ACRSynth 2026-12-19 09-33.exe`), Pi `kernel8.img`
6 471 333 B gz, konec 0x101FCC8 < 0x1880000.

## 2026-12-21 19-30-00 gus_wav_test – InterWave (rozšířený režim, varianta IW)
- Stav: **OK** · Opakovat: ano · Prostředí: Docker · Klíče: GUS, INTERWAVE, LFO, PATCH, ZÁTĚŽ

Test z 2026-12-18 rozšířený o části 5 a 6 (`tests/gus/gus_wav_test.cpp`); část 4
se skutečnou sadou běží s GF1 i s InterWave (`gus_patchset.wav`,
`gus_patchset_iw.wav`). Spuštění stejné jako výše (z worktree podsession přímo
`docker run … sh /src/tests/gus/build_gus_test.sh [freepats.cfg]`, sada
`D:\Sources\CPP\ACRSynth\out\win\gus` mountovaná jen pro čtení).

5. **InterWave přes `CGusCore::SetInterWave(true)`** se syntetickými patchi
   (navíc `vibrato.pat`: depth 32 = 50 centů, rate 190 = 5 Hz; `tremolo.pat`:
   depth 255, rate 190; `iwbig0..21.pat` po 200 kB; `high8.pat` 8 bitů 100 kB):
   32 hlasů při 44,1 kHz bez ohledu na `voices`, A4, smyčka, obálka, úroveň
   proti GF1, panorama útlumem (vlevo, pak plynule vpravo), vibrato patche a
   modulační kolečko z LFO čipu (rozkmit kmitočtu v oknech 20 ms), tremolo
   z LFO (rozkmit RMS v oknech 10 ms), 8 bitů ping-pong a bicí, RAM 8 MB
   (22 patchů = 4,3 MB rezidentních, 8bitový vzorek nad 4 MB přes registr
   0x10), zátěž 32 hlasů, návrat na GF1 (24 hlasů, 25 725 Hz). WAV
   `out/gus/gus_interwave.wav`.
6. **Čip přímo (`gf1.c`, porty 0x302–0x305):** hlas z ROM (režim hlasu 0x80,
   syntetická 64kB ROM se sinem – ne `IWROM.BIN`; tentýž hlas z prázdné DRAM
   mlčí), vzorky u-law (režim 0x40, kodér G.711 v testu, úroveň proti
   očekávané ±3 %), LFO kmitočtu v tabulce na 0x8000: rampa hloubky 0 → 3200
   krokem 64 skončí přesně na cíli, výstup LFO 47–49 (= 3200/64 · fáze
   14 bitů), záporná půlvlna.

| Část | Výsledek 2026-12-21 |
|---|---|
| 1–3 (GF1) | beze změny OK – A4 440,14 / 439,64 / 439,75 Hz, zátěž 24 hlasů 0,81 %, 32 hlasů 0,69 % |
| 5 InterWave | OK – 32 hlasů / 44 100 Hz, A4 440,14 Hz, úroveň proti GF1 −0,63 dB, panorama 96 dB vlevo / vpravo, největší skok při přechodu 0,004, vibrato 92 centů š–š (střed 439,5 Hz), kolečko 92 centů (před CC 1: 1,0), tremolo 5,7 dB š–š, ping-pong 440,14 Hz, bicí 220,07 Hz, 8 MB: 45 vzorků / 4299 kB rezidentních, vzorek nad 4 MB 440,14 Hz, návrat na GF1 OK |
| 5 zátěž | 32 hlasů **2,10 %** reálného času na PC (GF1 32 hlasů 0,69 %: kmitočet čipu 44,1 místo 19,3 kHz, panorama útlumem, LFO) |
| 6 čip | OK – ROM 441,00 Hz, z prázdné DRAM ticho, u-law 441,00 Hz, špička 0,0458 (očekávaná 0,0458), LFO: hloubka 3200, výstup 4 po 0,1 s, 49 později, záporná půlvlna ano |
| 4 freepats GF1 | OK – 128 patchů, všechny zní (nejhlasitější 0,201), demo špička 0,248, RMS 0,035, RAM 740 kB |
| 4 freepats InterWave | OK – všechny zní (nejhlasitější 0,157), demo špička 0,230, RMS 0,032, RAM karty 8054 kB |

Odhad Pi 3 (7–10× pomalejší než PC): InterWave **15–25 % jádra** pro 32 hlasů
(GF1 5–10 %). Neověřeno na desce ani poslechem.

Poučení: v testu po přepnutí sady zůstává program kanálu z předchozí části
(kanál 1 měl program 22, který jiná sada nemá – 4 noty zátěže nehrály);
před zátěží reset kanálů (`0xFF`).

## 2026-12-21 19-40-00 check_aarch64 – GUS s InterWave pro Pi
- Stav: **OK** · Opakovat: ano · Prostředí: Docker · Klíče: GUS, INTERWAVE, AARCH64, NEWLIB

`tests/gus/check_aarch64.sh` (podle `tests/solina/check_aarch64.sh`): `gf1.c`
(`-w`), `guscore.cpp`, `guspatch.cpp`, `gussynth.cpp` a `config.cpp` (nový klíč
`[gus] interwave`) přeložené `aarch64-none-elf` s přepínači kernelu a
`-Wall -Wextra -Werror`; výpis nedefinovaných symbolů (newlib: `powf`, `cosf`,
`log10f`, `lroundf`, `fminf`, `fmaxf` … – vše v knihovně). Bez linkování a bez
buildu kernelu.

```powershell
docker run --rm -v mt32pi-work:/work:ro -v "D:\Sources\CPP\ACRSynth:/src:ro" mt32pi-build sh /src/tests/gus/check_aarch64.sh
```

Výsledek 2026-12-21: `aarch64 OK`.
