# TESTS – M1 (Korg M1, PicoFaceM1)

ROM M1 nejsou v gitu ani v `out\sdcard\`. Test bez ROM používá syntetický
obraz `m1rom.bin`, který zapíše `tools\m1_extract\m1_make_sd.py --synthetic`
(sinus 440 Hz, šumový bicí zvuk, tabulky ze vzorců, efektové tabulky =
značky). S ROM v `archive\roms\m1\` test navíc převede ROM do
`out\m1\rom\m1rom.bin` a projde všechny presety.

<!-- INDEX:START -->
<!-- INDEX:END -->

## 2026-12-20 13-05-00 m1_wav_test – načítání m1rom.bin, engine a jádro M1
- Stav: **ČÁSTEČNĚ** · Opakovat: ano · Prostředí: Docker · Klíče: M1, KORG, ROM, ZÁTĚŽ

Překládá engine PicoFaceM1 (`m1_engine.cpp`, `m1_fx.cpp`, C++14, `-w`),
`m1rom.cpp` a `m1core.cpp` (`-Wall -Wextra -Werror`) a
`tests/m1/m1_wav_test.cpp` nativním g++ v kontejneru `mt32pi-build`. Výstup do
`out/m1/` (`m1_sine_a4.wav`, `m1_slowfilter.wav`, s ROM `m1_demo.wav`).
Návratový kód 0 = OK, 1 = chyba. Stav ČÁSTEČNĚ: část 3 (ROM) zatím neběžela.

```powershell
powershell -ExecutionPolicy Bypass -File tests\m1\run_m1_test.ps1
powershell -ExecutionPolicy Bypass -File tests\m1\run_m1_test.ps1 D:\cesta\k\ROM\M1
```

Části testu:
1. **Načítání:** nesmysl, zkrácený soubor a soubor s bajtem navíc odmítnuty;
   syntetický obraz načten (100 multisamplů, 1 bicí zvuk); **rozložení
   efektových tabulek**: počet hodnot (zapsané = přečtené = součet z `m1_fx.h`
   = 7 832) a 27 polí na hranicích struktur (reverby, zpoždění, LFO, ER,
   rotary, symphonic, combo reverby, combo ER, EQ) má hodnotu svého pořadí.
2. **Zvuk (syntetický obraz, 48 kHz):** A4 = vzorek 440 Hz + 3/128 půltónu
   firmwaru (440,60 Hz) ±1 cent, A5 ±1 cent; program hraje na sběrnice A/B
   5:5 (L = P); pitch bend při JS bend 0 nemění výšku; uvolnění hlasů po
   release; 16 hlasů, 17. nota krade; zátěž 16 hlasů za 10 s; limit hlasů 8;
   Double = 2 hlasy na notu; Drums (kit 0: klávesa 36 hraje, 37 ne, one-shot
   uvolní hlas); CC 0 = 1 + program change = kombinace, dělení klaviatury
   (C3 1 hlas, C5 + 2 hlasy Double); SysEx dump programu 40h (7bitové balení,
   bajt s bitem 7) → „P** SysExProg“ hraje; banka ALL PROGRAM 4Ch (16 350 B,
   stejná velikost jako banky z presetpatch.com) přejmenuje program 5,
   kombinace zůstanou tovární, zkrácená banka odmítnuta a paměť beze změny,
   Factory obnoví paměť; pomalý náběh (attack 40) začíná potichu; knob CC 74
   (0 / 64 / 127) mění jas, program change knob vrátí.
3. **S ROM** (`m1rom.bin` z ROM uživatele): 100 programů (C4) a 100 kombinací
   (akord), každý 1,2 s + 0,6 s doznění: ticho, NaN, špička > 4; zátěž 16 not
   programu P00 s efekty za 10 s; `m1_demo.wav` (každý 10. preset).

| Část | Výsledek 2026-12-20 |
|---|---|
| 1 načítání | OK – 7 832 hodnot efektových tabulek, všechna pole na svých pozicích; RAM obrazu 4 224 kB |
| 2 zvuk | OK – A4 440,54 Hz (−0,23 centu), A5 881,20 Hz, 1 hlas špička 0,325; 16 hlasů špička ≤ 16 × 1 hlas; banka 16 350 B; knob CC 74: RMS 0,028 / 0,213 / 0,230 |
| 2 zátěž | 16 hlasů bez efektů (sinus, převzorkování 48 kHz) 4,4–5,1 % reálného času na PC (PC vytížený souběžnými buildy) |
| 3 ROM | neběželo – ROM nejsou k dispozici |

Poučení: první pokus se syntetickými tabulkami obálek měl dozvuk ~23 s
(rychlost pádu podle `i²`) – testy uvolnění hlasů pak selhávaly kvůli obrazu,
ne enginu. Po `AllSoundOff` zůstane v bufferech převzorkování ~3 ms starého
zvuku (≤ 64 + 48 vzorků 31,25 kHz) – měření začátku tónu až po krátkém renderu.

## 2026-12-20 13-10-00 m1_make_sd.py – převod ROM M1 na m1rom.bin
- Stav: **NÁSTROJ** · Opakovat: ano · Prostředí: Win · Klíče: M1, KORG, ROM, KONVERTOR

`tools/m1_extract/m1_make_sd.py <složka ROM> <výstup>` zapíše `m1rom.bin` pro
SD kartu (původní konvertor PicoFaceM1 `m1_rom.py` / `m1_fx_tables.py` /
`m1_make_blob.py` beze změn, jen binární zápis místo hlavičky C++).
`--synthetic <výstup>` zapíše testovací obraz bez ROM a `m1rom_markers.txt`
(počet hodnot efektových tabulek) pro `m1_wav_test`. Python 3 bez dalších
modulů: `C:\ProgramData\anaconda3\python.exe -I tools\m1_extract\m1_make_sd.py …`.
Použito k testu rozložení souboru a zvuku bez ROM (výše).

## 2026-12-20 13-15-00 check_aarch64.sh – překlad M1 pro kernel Pi
- Stav: **OK** · Opakovat: ano · Prostředí: Docker · Klíče: M1, AARCH64, KERNEL, NEWLIB

`tests/m1/check_aarch64.sh`: engine PicoFaceM1 (`-w`), `m1rom`, `m1core`,
`m1synth`, `controllermap`, `panel`, `config` (static_assert pořadí
`ENUM_SYSTEMDEFAULTSYNTH` = `TSynth`) přepínači kernelu (aarch64-none-elf,
C++14, newlib, `-Werror`), jen kontrola překladu do `/tmp`; vypíše
nedefinované symboly – `exp2f`, `lrintf`, `floorf`, `roundf` v `libm.a`
circle-stdlib jsou (ověřeno `nm`). Pi build se v podsession nespouští.

```powershell
docker run --rm -v mt32pi-work:/work:ro -v "<repozitář>:/src:ro" mt32pi-build sh /src/tests/m1/check_aarch64.sh
```

## 2026-12-20 13-20-00 controllermap_test – profil M1
- Stav: **OK** · Opakovat: ano · Prostředí: Docker · Klíče: M1, CC, CONTROLLERMAP, INFOSCREEN

`tests/infoscreen/controllermap_test.cpp`: profil M1 – K1 → CC 74 (cutoff),
K7 → CC 65 (rotary), F1 → CC 7; static_assert počtu profilů podle `TSynth`
(ve větvi 48, po sloučení 57) prošel. Spuštěno jen překladem do `/tmp`
(`build_infoscreen_test.sh` píše do sdíleného `/work`).

## 2026-12-20 13-50-00 Windows build – engine M1
- Stav: **OK** · Opakovat: ano · Prostředí: Docker · Klíče: M1, WINDOWS, BUILD, MINGW

`win/build_win.sh` v kontejneru `mt32pi-win` s vlastními složkami worktree
(`WIN_WORK=/work/win-m1`, `WIN_OUT=/out/win-m1`, `/src` = worktree): soubory M1
bez chyb, `out\win-m1\ACRSynth.exe` (14,2 MB) + `m1\README.txt`, archiv
`out\builds\ACRSynth 2026-12-20 13-50.exe` (ve worktree). Exe nespuštěno (GUI
jen na pokyn uživatele; bez `m1rom.bin` ukáže „Missing m1rom.bin“).
