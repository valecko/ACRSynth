# TESTS – Paula (Amiga 8364, vzorky z modulů MOD)

Moduly MOD (autorská díla) nejsou v gitu ani v `out\sdcard\`. Testovací moduly
jsou v `archive\tunes\Paula\` (4 moduly z modarchive.org, převzaté z archivu
ACRComp), kopie pro Windows v `out\win\paula\demo\`. Test bez modulů si
syntetické moduly sestaví v paměti; složka modulů se mountuje **jen pro čtení**.

<!-- INDEX:START -->
<!-- INDEX:END -->

## 2026-12-20 09-45-00 paula_wav_test – čip Paula, banka MOD a přehrávač
- Stav: **OK** · Opakovat: ano · Prostředí: Docker · Klíče: PAULA, MOD, AMIGA, ZÁTĚŽ

Překládá `paulachip.cpp`, `modbank.cpp` a `paulacore.cpp` (`-Wall -Wextra
-Werror`) a `tests/paula/paula_wav_test.cpp` nativním g++ v kontejneru
`mt32pi-build`. Výstup do `out/paula/` (`paula_demo.wav`, log
`paula_test.log`). Návratový kód 0 = OK, 1 = chyba.

```powershell
powershell -ExecutionPolicy Bypass -File tests\paula\run_paula_test.ps1
powershell -ExecutionPolicy Bypass -File tests\paula\run_paula_test.ps1 D:\cesta\ke\slozce\modulu
```

Části testu:
1. **Parser MOD** (moduly sestavené v testu): M.K. se 7 vzorky – 3 přidané,
   1 sloučený (stejná data), 1 tichý vynechaný, prázdné vynechané; názvy
   „<modul>: <vzorek>“ a „#nn“; smyčka, finetune, hlasitost; hlasitost 0 → 64;
   15vzorkový modul (začátek smyčky v bajtech, konec za smyčkou), 8CHN,
   nesmysl → chyba; jména souborů `*.mod` / `mod.*`, zkrácení na 8 znaků.
2. **Ladění a smyčky:** vzorek laděný na C4 při periodě 428 (80 period sinu
   ve 2534 B): A4 = perioda 254, kmitočet ±2,5 Hz od 440; smyčka zní po 2 s;
   note off = ticho; oktáva 2× ±0,5 %; pitch bend; finetune +3 → perioda 419;
   vzorek bez smyčky skončí po délce/periodě a uvolní hlas při držené klávese.
3. **Hlasy a ovládání:** 4 hlasy, 5. nota krade nejstarší (hlas 0); 4 hlasy
   bez NaN a špička ≤ 1; CC 10 = 127 → jen kanály 1+2 (levý výstup přesně 0);
   16 hlasů (4 čipy) + zátěž za 10 s; bicí (dohrají po note off, perioda 428,
   klávesy mimo banku mlčí); bank select 1 → vzorek 128; filtr LED (CC 80)
   zeslabí 7,15 kHz; GM reset.
4. **Složka modulů** (výchozí `archive\tunes\Paula`): všechny moduly se načtou,
   výpis všech vzorků, ukázka každý vzorek 0,4 s na C4 → `paula_demo.wav`.

| Část | Výsledek 2026-12-20 |
|---|---|
| 1 parser | OK – vše podle očekávání |
| 2 ladění | OK – A4 440,86 Hz (perioda 254, zaokrouhlení periody = +3,4 centu), A3 220,00 Hz (509), bez smyčky 0,579 s pak ticho |
| 3 hlasy | OK – 4 hlasy špička 0,585, 16 hlasů špička 2,14 (limiter enginu), LED −14,8 dB na 7,15 kHz |
| 3 zátěž | 16 hlasů 0,6–0,7 % reálného času na PC → odhad Pi 3 < 5 % jádra |
| 4 moduly | OK – ELYSIUM 16, hymn_to_aurora 12, space_debris 17, stardstm 16 vzorků = 61 vzorků, 614 kB, 0 sloučených; demo špička 0,312, RMS 0,062 (AWE32 0,035, GUS 0,035) |

Poučení: ve `space_debris.mod` mají akordy a sbor výchozí hlasitost 0 (skladba
ji nastavuje efektem Cxx) – jako presety by mlčely, proto 0 → 64. Názvy vzorků
v modulech jsou často zprávy autora („composed by“, adresa) – tak se ukazují.

## 2026-12-20 09-48-00 controllermap_test – profil Paula
- Stav: **OK** · Opakovat: ano · Prostředí: Docker · Klíče: PAULA, CC, CONTROLLERMAP, INFOSCREEN

`tests/infoscreen/controllermap_test.cpp`: profil 46 Paula – K1 → CC 80 (filtr
LED), K2 → CC 10, F9 → kanál 10 CC 7; static_assert počtu profilů podle
`TSynth` (47) prošel. Příkaz v hlavičce `tests/infoscreen/build_infoscreen_test.sh`.

## 2026-12-20 09-52-00 Windows build s enginem Paula
- Stav: **OK** · Opakovat: ano · Prostředí: Docker · Klíče: PAULA, BUILD, WIN

`win/build_win.sh` v `mt32pi-win` → `out\win\ACRSynth.exe` (14 085 632 B),
bez varování v souborech Paula; archiv `out\builds\ACRSynth 2026-12-20 09-52.exe`.
Exe nespuštěno (GUI se v podsession nespouští).

## 2026-12-20 09-55-00 Build kernelu Pi s enginem Paula
- Stav: **OK** · Opakovat: ano · Prostředí: Docker · Klíče: PAULA, BUILD, PI3, KERNEL

`docker/build_hammond.sh` (log `out\paula\build_pi.log`) → `kernel8.img` 6 483 545 B
gzip (12 010 360 B nekomprimovaně), konec kernelu 0x10252C8 < limit 0x1880000.
Oproti buildu s GUS (6 470 716 B) +13 KB. `out\sdcard\` nepřegenerováno, na desce neověřeno.
