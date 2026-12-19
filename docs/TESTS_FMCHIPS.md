# TESTS – FM Chips (FM čipy Yamaha přes ymfm)

Čipy YM2612 / YM3438, YM2151, YM2413, YM2203, YM2608 a Y8950 z knihovny ymfm
(`external/ymfm`, `81aec25`), MIDI vrstva `CFMChipsCore`
(`src/synth/fmchips/fmchipscore.cpp`), nástroje `fmchipspatches.cpp`, obal
`CFMChipsSynth`. Bez povinných ROM; volitelná ROM rytmu YM2608
`fmchips/ym2608_adpcm_rom.bin` (od 2026-12-18).

Ve worktree (souběh s AudioPCI) se příkazy spouštějí se svazkem
`mt32pi-work-fmchips` a cestou worktree místo `D:\Sources\CPP\ACRSynth`.

<!-- INDEX:START -->
<!-- INDEX:END -->

## 2026-12-09 20-12-00 fmchips_wav_test – jádro a 7 čipů
- Stav: **OK** · Opakovat: ano · Prostředí: Docker · Klíče: FMCHIPS, YMFM, MIDI, ZÁTĚŽ

`tests/fmchips/build_fmchips_test.sh`: přeloží ymfm (OPN, OPM, OPL, ADPCM, SSG,
PCM) a jádro (`-Wall -Wextra -Werror`) nativním g++ v kontejneru `mt32pi-build`
(bez Circle) a spustí `fmchips_wav_test`. Zapisuje demo `out/fmchips_<čip>.wav`
(melodie přes všechny presety, bas na kanálu 2, bicí). Návratový kód 0 = vše OK.

```powershell
docker run --rm -v mt32pi-work:/work:ro -v "D:\Sources\CPP\ACRSynth:/src:ro" -v "D:\Sources\CPP\ACRSynth\out:/out" mt32pi-build sh /src/tests/fmchips/build_fmchips_test.sh
```

Pro každý čip: ticho po startu, každý preset zní a ladí na A (autokorelace ±2 %,
oktáva nerozhoduje – basy a zvony jsou transponované; zvony a vibrafon jen „zní“),
akord a po uvolnění ticho, bicí na kanálu 10 (36, 38, 42, 46, 49, 45), pitch bend
+2 půltóny (±1 %), velocity 40 tišší než 120, knob CC 74 (modulační index) zvýší
počet průchodů nulou, akord přes všechny kanály velocity 127 + kopák a snare:
špička < 1 (před limiterem obalu), AllSoundOff → ticho, RMS akordu C dur
(srovnání hlasitosti) a benchmark zátěže (všechny kanály drží akord, nejlepší ze
3 běhů po 1 s, 48 kHz).

| Čip | Kanály | Presetů | RMS akordu | Špička (akord + bicí) | CPU na 1 s (PC) |
|---|---|---|---|---|---|
| YM2612 | 6 FM | 14 | 0,083 | 0,61 | 18,8 ms |
| YM3438 | 6 FM | 14 | 0,080 | 0,60 | 17,2 ms |
| YM2151 | 8 FM | 14 | 0,080 | 0,70 | 21,9 ms |
| YM2413 | 6 FM + rytmus | 16 | 0,043 | 0,87 | 11,0 ms |
| YM2203 | 3 FM + 3 SSG | 16 | 0,081 | 0,52 | 16,2 ms |
| YM2608 | 6 FM + 3 SSG | 16 | 0,081 | 0,72 | 27,7 ms |
| Y8950 | 6 FM + rytmus | 14 | 0,038 | 0,95 | 7,1 ms |

Výsledek 2026-12-09: **ALL OK (0 failures)**. Zisky čipů (`Chips[].nGain` ve
`fmchipscore.cpp`) nastavené podle tohoto měření (cíl RMS ~0,08 a špička < 1;
YM2413 a Y8950 mají ostré nasazení nástrojů, RMS proto nižší). Odhad Pi 3 podle
poměru u SID (PC 65–85 ms ≈ 45–70 % jádra Pi): FM Chips ~5–20 % jádra.

Opravy z prvních běhů: perioda SSG o oktávu (ymfm taktuje SSG taktem/2 resp.
/4), „SSG Blip“ se uvolnil hned při startu obálky, YM2612 má stejnosměrný posun
z emulace DAC (DC filtr 10 Hz nastavený na klidovou úroveň), AllSoundOff u YM2413
nechával doznívat ROM nástroje (nově reset čipu), zpětná vazba 7 u „Saw Lead“ a
varhan Y8950 rozbila periodu (sníženo na 6 / 3). Poslechem WAV neověřeno.

## 2026-12-09 20-20-00 check_aarch64 – překlad s přepínači kernelu Pi
- Stav: **OK** · Opakovat: ano · Prostředí: Docker · Klíče: FMCHIPS, AARCH64, KERNEL, YMFM

`tests/fmchips/check_aarch64.sh` (podle `tests/sid/check_aarch64.sh`): přeloží
`ymfm_opn.cpp`, `ymfm_ssg.cpp` (`-w`), jádro, patche a `fmchipssynth.cpp`
(`-Wall -Wextra -Werror`) toolchainem `aarch64-none-elf` s přepínači Circle
(`-ffreestanding`, newlib z circle-stdlib). Kernel se nestaví (zakázáno).

```powershell
docker run --rm -v mt32pi-work:/work:ro -v "D:\Sources\CPP\ACRSynth:/src:ro" mt32pi-build sh /src/tests/fmchips/check_aarch64.sh
```

Výsledek: OK, 93 KB kódu (text) včetně ymfm OPN/SSG. První běh našel varování
`-Wextra` (enum a 0 v podmíněném výrazu v `GetVariantCount`) – opraveno.

## 2026-12-09 20-25-00 controllermap_test – profily AudioPCI (prázdný) a FM Chips
- Stav: **OK** · Opakovat: ano · Prostředí: Docker · Klíče: FMCHIPS, CC, CONTROLLERMAP, INFOSCREEN

`tests/infoscreen/build_infoscreen_test.sh` (viz `TESTS_ACRSynth.md`): profil 26
FM Chips – knob 1 → CC 74, knob 8 → CC 76, táhlo 9 → hlasitost kanálu 10;
`static_assert` na počet profilů podle `TSynth::FMChips` (s prázdným profilem 25
AudioPCI, nahradí ho větev AudioPCI); výpis tabulky obsahuje řádky AudioPCI a
FM Chips. Výsledek OK.

## 2026-12-09 21-00-00 selftest ACRSynth.exe – FM Chips, 7 čipů a jejich presety
- Stav: **OK** · Opakovat: ano · Prostředí: Win · Klíče: FMCHIPS, SELFTEST, WIN, PRESET

`out\win\ACRSynth.exe --selftest` (build `win/build_win.sh` v `mt32pi-win`, ve
worktree se svazkem `mt32pi-work-fmchips`, bez ROM). FM Chips peak 0,298 OK,
render 18,8 ms na 1 s; varianty 1–7 OK a presety v každé variantě (≤ 16) OK,
nejnižší špička 0,144 (akord + snare). Ostatní enginy beze změny proti hlavní
složce: JX10 preset 47 „TICHO“ (známé), MT-32, SC-55, SoundScape, OPL4, Sampler a
JV-880 bez ROM / dat `N/A`.

## 2026-12-18 19-55-00 fmchips_wav_test – rytmus YM2608 (ROM ADPCM-A)
- Stav: **ČÁSTEČNĚ** · Opakovat: ano · Prostředí: Docker · Klíče: FMCHIPS, YM2608, ADPCM, ROM, BICÍ

Rozšíření `tests/fmchips/fmchips_wav_test.cpp` (oddíl „YM2608 rhythm ROM“, běží
po testu všech čipů bez ROM ve vlastní instanci jádra). Skript přijímá volitelnou
cestu k ROM (v kontejneru), výchozí `/src/archive/roms/fmchips/ym2608_adpcm_rom.bin`:

```powershell
docker run --rm -v mt32pi-work:/work:ro -v "D:\Sources\CPP\ACRSynth:/src:ro" -v "D:\Sources\CPP\ACRSynth\out\fmchips_test:/out" mt32pi-build sh /src/tests/fmchips/build_fmchips_test.sh
docker run --rm -v mt32pi-work:/work:ro -v "D:\Sources\CPP\ACRSynth:/src:ro" -v "D:\Sources\CPP\ACRSynth\out\fmchips_test:/out" mt32pi-build sh /src/tests/fmchips/build_fmchips_test.sh /out/fmchips_synthetic_rhythm_rom.bin
```

- **Bez ROM (fallback):** ROM 4096 B se odmítne; kopák zní z FM a hi-hat ze SSG
  (obsadí kanál), všechny dřívější kontroly YM2608 beze změny → OK.
- **Syntetická ROM** (kodér ADPCM-A v testu = obraz dekodéru ymfm; oblast nástroje
  n = sinus 90 % rozkmitu, TOM a RIM s ohledem na poloviční rychlost přehrávání):
  každá GM nota 35–57, 59 hraje z ADPCM-A (žádný FM/SSG kanál), poměr kmitočtů
  proti BD určí nástroj → mapování BD/SD/TOP/HH/TOM/RIM sedí pro všech 24 not;
  špička BD 0,24 (velocity 127, CC 7 = 100), velocity 30 → 0,03; YM2612 ROM
  ignoruje. Syntetická ROM se uloží do `out/fmchips_test/fmchips_synthetic_rhythm_rom.bin`.
- **Větev skutečné ROM** ověřená syntetickou ROM jako souborem (2. příkaz):
  velikost, CRC32 (`74E926D8`, „UNKNOWN dump“ – očekávané), 6 nástrojů zní
  (špička 0,18–0,19), rytmus bez NaN (špička 0,27), celý test YM2608 znovu s ROM
  (`fmchips_YM2608_rom.wav`): hlasitý akord + kopák + snare špička 0,94 < 1.
  První běh s celkovou hlasitostí 0x3A dal 1,02 → snížena na 0x38.
- Výsledek 2026-12-18: oba běhy **ALL OK (0 failures)**; skutečná ROM `[SKIP]`
  (v `archive/roms/fmchips/` zatím není) – proto ČÁSTEČNĚ. Až ji uživatel dodá,
  stačí 1. příkaz; zkontrolovat CRC32 `23C9E0D8`, špičky 6 nástrojů a poslechem
  `out/fmchips_test/fmchips_YM2608_rhythm.wav` (hlasitost rytmu proti FM).
- Buildy 2026-12-18: Windows (`win/build_win.sh`, `mt32pi-win`) OK, archiv
  `out\builds\ACRSynth 2026-12-18 19-43.exe`, složka `out\win\fmchips\README.txt`;
  Pi kernel (`docker/build_hammond.sh`) OK, `out/kernel8.img` 6 432 234 B (gzip),
  kernel end 0xEA7378 < limit 0x1880000. `out/sdcard/` se neaktualizovalo.
