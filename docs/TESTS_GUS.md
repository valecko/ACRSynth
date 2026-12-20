# TESTS – GUS (Gravis UltraSound, GF1 z 86Boxu)

Patche (`.pat`) a sady (`ultrasnd.ini`, TiMidity `.cfg`) nejsou v gitu ani v
`out\sdcard\`. Freepats (GPL-2.0+) je v `archive\banks\gus\`, rozbalené v
`out\win\gus\`. Test bez dat si syntetické patche vytvoří sám (`out\gus\synth\`);
skutečná sada (např. freepats v `out\win\gus\`) se do testu mountuje **jen pro
čtení**.

<!-- INDEX:START -->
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
