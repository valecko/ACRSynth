# TESTS – FM Chips (FM čipy Yamaha přes ymfm)

Čipy YM2612 / YM3438, YM2151, YM2413, YM2203, YM2608, Y8950, YM2610 a YM3526 z knihovny ymfm
(`external/ymfm`, `81aec25`), YMF271 (OPX) jako port z MAME (`src/synth/fmchips/ymf271.cpp`,
od 2026-12-23), MIDI vrstva `CFMChipsCore`
(`src/synth/fmchips/fmchipscore.cpp`), nástroje `fmchipspatches.cpp`, obal
`CFMChipsSynth`. Bez povinných ROM; volitelná ROM rytmu YM2608
`fmchips/ym2608_adpcm_rom.bin` (od 2026-12-18), volitelná sada bicích YM2610
`fmchips/ym2610_adpcma.bin` (od 2026-12-20).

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
- Stav: **OK** · Opakovat: ano · Prostředí: Docker · Klíče: FMCHIPS, YM2608, ADPCM, ROM, BICÍ

> 2026-12-20: větev skutečné ROM prošla se skutečnou ROM (CRC32 `23C9E0D8`,
> viz záznam 2026-12-20) → OK; poslech a deska dál v TODO.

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

## 2026-12-20 12-40-00 fmchips_wav_test – varianty YM2610 (Neo Geo) a YM3526 (OPL), bicí ADPCM-A YM2610
- Stav: **OK** · Opakovat: ano · Prostředí: Docker · Klíče: FMCHIPS, YM2610, YM3526, ADPCM, BICÍ, ZÁTĚŽ

Rozšíření `tests/fmchips/fmchips_wav_test.cpp`: celý test čipu (ladění presetů,
bicí, pitch bend, velocity, CC 74, polyfonie, AllSoundOff, demo WAV) běží i pro
varianty 8 YM2610 a 9 YM3526 (smyčka do `ChipCount`); nový oddíl „YM2610 ADPCM-A
drums“; volitelný 3. argument = sada z `tests/fmchips/wav2adpcma.py`. Ve worktree
(výstup do `out\fmchips-test` worktree, ROM YM2608 z `archive` hlavní složky):

```powershell
docker run --rm -v mt32pi-work:/work:ro -v "D:\Sources\CPP\ACRSynth:/src:ro" -v "D:\Sources\CPP\ACRSynth\out\fmchips-test:/out" -v "D:\Sources\CPP\ACRSynth\archive\roms\fmchips:/rom:ro" mt32pi-build sh -c "sh /src/tests/fmchips/build_fmchips_test.sh /rom/ym2608_adpcm_rom.bin > /out/test1.log 2>&1"
C:\ProgramData\anaconda3\python.exe -I tests\fmchips\wav2adpcma.py out\fmchips-test\adpcma_src_0.wav out\fmchips-test\adpcma_src_1.wav out\fmchips-test\adpcma_src_2.wav out\fmchips-test\adpcma_src_3.wav out\fmchips-test\adpcma_src_4.wav out\fmchips-test\adpcma_src_5.wav -o out\fmchips-test\ym2610_adpcma_tool.bin
docker run --rm -v mt32pi-work:/work:ro -v "D:\Sources\CPP\ACRSynth:/src:ro" -v "D:\Sources\CPP\ACRSynth\out\fmchips-test:/out" -v "D:\Sources\CPP\ACRSynth\archive\roms\fmchips:/rom:ro" mt32pi-build sh -c "sh /src/tests/fmchips/build_fmchips_test.sh /rom/ym2608_adpcm_rom.bin /out/ym2610_adpcma_tool.bin > /out/test2.log 2>&1"
```

Pozn.: výstup testu přesměrovat do souboru (ne do roury PowerShellu) – při
přesunu příkazu na pozadí roura přestala číst a test čekal na zápis.

- **YM2610** (4 FM + 3 SSG, 16 presetů): všechny presety ladí, bicí FM + SSG,
  pitch bend, velocity, CC 74 OK; RMS akordu 0,081 (stejně jako YM2608, zisk
  1/20000); hlasitý akord + bicí špička 0,70 (s ROM 0,57).
- **YM3526** (6 FM + rytmus, 14 presetů): jako Y8950 – RMS akordu 0,038, špička
  0,95 < 1 (zisk 1/18000 jako Y8950).
- **Bicí YM2610:** bez ROM i sady kopák z FM a hi-hat ze SSG (obsadí kanál);
  neplatná sada (magic, konec za souborem, začátek v bloku hlavičky, velikost)
  se odmítne. Převedená **syntetická ROM YM2608**: všech 24 GM not hraje správný
  nástroj (poměry 1..6 jako na YM2608 → převzorkování TOM/RIM 2× sedí), žádný
  FM/SSG kanál, špička 0,23–0,25, velocity 30 tišší. **Vlastní sada** (kodér
  v jádře) má přednost před ROM i když ROM přijde později; YM2608 dál hraje
  svou ROM, YM2612 sadu ignoruje.
- **Skutečná ROM YM2608** (`archive/roms/fmchips/ym2608_adpcm_rom.bin`, CRC32
  `23C9E0D8` = známý dump): YM2608 6 nástrojů špička 0,15–0,19, rytmus 0,245,
  celý test YM2608 s ROM OK. Na YM2610 převedená: 6 nástrojů 0,15–0,19 (TOM 0,170
  proti 0,171, RIM 0,175 proti 0,178 na YM2608), rytmus 0,245, celý test YM2610
  s ROM OK. WAV `fmchips_YM2608_rhythm.wav`, `fmchips_YM2610_rhythm.wav`,
  `fmchips_YM2610.wav`, `fmchips_YM3526.wav` (poslechem neověřeno).
- **wav2adpcma.py** (6 sinusů 0,2 s při 18 518 Hz z testu): SNR 26–41 dB
  (vyšší kmitočet = nižší SNR, ADPCM 4 bity), soubor 12 544 B = stejná velikost
  jako sada z kodéru v jádře; 2. běh testu s touto sadou jako 3. argumentem.
- **Zátěž** (nejlepší ze 3 běhů, všechny kanály; PC byl vytížený souběžnými
  buildy, absolutní čísla ~2× vyšší než 2026-12-09 – Y8950 15,5 ms proti 7,1 ms):
  YM2610 50,7 ms, YM2608 61,2 ms, YM3526 20,8 ms, Y8950 15,5 ms. YM2610 je
  levnější než YM2608 (takt/144 místo /48), YM3526 ≈ Y8950 → odhad Pi 3 v rozsahu
  dosavadních čipů (~5–20 % jádra).
- Výsledek 2026-12-20: 1. běh **ALL OK (0 failures)**; 2. běh se sadou z
  `wav2adpcma.py` **ALL OK** (sada načtena, všech 24 GM not správný nástroj, BD 193 Hz,
  špička 0,24, velocity 30 → 0,027).
- `check_aarch64.sh` (přepínače kernelu Pi, jen překlad): OK, 104,6 KB kódu
  (dříve 93 KB; přibyl `ym2610` / `ym3526` a kodér ADPCM-A). Pi kernel se nestavěl.
- Windows build (`win/build_win.sh`, `WIN_WORK=/work/win-fmchips`, `WIN_OUT=/out/win-fmchips`)
  doběhl bez chyb ještě před novým pravidlem (buildy jen z main v hlavní session);
  exe se nearchivovalo, selftest ani GUI se nespouštěly.

## 2026-12-23 14-30-00 fmchips_wav_test – varianta YMF271 (OPX, port z MAME)
- Stav: **OK** · Opakovat: ano · Prostředí: Docker · Klíče: FMCHIPS, YMF271, MAME, ALGORITMY, VLNY, ZÁTĚŽ

Rozšíření `tests/fmchips/fmchips_wav_test.cpp` o variantu 10 YMF271: celý test čipu
(smyčka do `ChipCount`) a dva nové oddíly. Ve worktree (výstup do `out\fmchips-test`):

```powershell
docker run --rm -v mt32pi-work:/work:ro -v "D:\Sources\CPP\ACRSynth:/src:ro" -v "D:\Sources\CPP\ACRSynth\out\fmchips-test:/out" mt32pi-build sh -c "sh /src/tests/fmchips/build_fmchips_test.sh > /out/log.txt 2>&1"
docker run --rm -v mt32pi-work:/work:ro -v "D:\Sources\CPP\ACRSynth:/src:ro" mt32pi-build sh /src/tests/fmchips/check_aarch64.sh
```

- **Celý test čipu** (12 FM hlasů, 14 presetů): všech 13 nástrojů ladí na A
  (219,9–440,1 Hz; Bell jen „zní“), akordy a uvolnění do ticha, bicí FM (patche OPN
  převedené na OPX), pitch bend 1,1231, velocity 40 → 0,0071 / 120 → 0,0624, CC 74
  110 → 2723 průchodů/s, hlasitý akord 8 hlasů + bicí špička 0,863 < 1, bez NaN,
  AllSoundOff ticho. RMS akordu 0,072 (zisk 1/64000; ostatní čipy 0,04–0,08).
- **Čip přímo** (`CYmf271`, registry skupiny 0, 44,1 kHz): vlnové tvary 0–6 mají
  f0 440 Hz (|sin| 880 Hz), stejnosměrnou složku podle tvaru (|sin| +0,635, půlsinus
  a |sin 2ωt| +0,32, lineární +0,997, ostatní 0), tvar 7 (PCM bez ROM) ticho, tvary
  0–5 se liší (korelace < 0,99; sinus a ±sin² teoreticky 0,980). Všech **16
  algoritmů**: maska nosičů (sám zní jen nosič) sedí s `alg4` MAME i s `CarriersOPX`
  v jádře, modulátory změní zvuk (korelace 0,05–0,75, alg. 15 = 1,000). Zpětná vazba 6
  (880 → 15 310 průchodů/s), hloubka modulace ML 4 < 0 < 6 (880, 4398, 18 474),
  akumulátor ACC (TL 20 → 62 % vzorků na ±8191), LFO AM (AMS 3) 22,8 dB, úrovně
  výstupů (P 13 = ticho, L 2 = 0,500×).
- **MIDI vrstva:** ladění A2–A6 po velkých tercích (Saw Lead) nejhůř 0,19 %;
  WAV každého patche `out/fmchips_YMF271_<nn>_<název>.wav` (arpeggio s rostoucí
  velocity, akord, doznění; špičky 0,10–0,32, bez NaN) a demo `fmchips_YMF271.wav`;
  knob CC 70 (16 algoritmů, krok 8) alg. 6 → 0 mění barvu (240 → 1127 průchodů/s).
- **Zátěž** (PC, souběžně běžela jiná session): plná polyfonie 12 hlasů × 4 sloty
  (Strings s vibratem LFO) **51,9 ms** CPU na 1 s výstupu, + bicí (kradení hlasů)
  48,6 ms; benchmark 8 hlasů preset 0 28,3 ms (YM2608 25,6 ms, YM2151 21,9 ms).
  Odhad Pi 3 podle poměru u SID (~0,7 % jádra na 1 ms PC): ~35 % jádra při 12
  hlasech. Cache fázového inkrementu bez LFO PM (úprava `ACRSynth:` v `ymf271.cpp`)
  ušetřila ~6 %.
- Ostatní čipy beze změny ALL OK (kontrola NaN přibyla do hlasitého akordu všech čipů).
- `check_aarch64.sh`: OK, 116,8 KB (dříve 104,6 KB; přibyl `ymf271.cpp`).
- Host test `tests/infoscreen` (infoscreen + controllermap, `--tmpfs /work:exec`
  místo svazku): OK, profil FM Chips beze změny.
- Výsledek 2026-12-23: **ALL OK (0 failures)**. Poslech WAV a deska neověřeny.

## 2026-12-20 12-45-00 wav2adpcma.py – sada bicích ADPCM-A pro YM2610 z WAV
- Stav: **NÁSTROJ** · Opakovat: ano · Prostředí: Win · Klíče: FMCHIPS, YM2610, ADPCM, BICÍ

`tests/fmchips/wav2adpcma.py BD.wav SD.wav TOP.wav HH.wav TOM.wav RIM.wav -o ym2610_adpcma.bin`
(`-` = prázdný nástroj, `--no-normalize`): převzorkuje na 18 518 Hz, normalizuje na
90 %, zakóduje ADPCM-A (stejný algoritmus jako `CFMChipsCore::EncodeAdpcmA`),
vypíše délku a SNR každého vzorku a zapíše soubor s hlavičkou „ACRADPA1“ (formát
ve `fmchipscore.h`). Použit k ověření formátu v záznamu 2026-12-20 výše; soubor
pro uživatele patří na SD do `fmchips/`.
