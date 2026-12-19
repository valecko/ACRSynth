# TESTS – AWE32 (Creative Sound Blaster AWE32 / AWE64, EMU8000 z 86Boxu)

ROM uživatele `AWE32.RAW` (1 MB) patří do `archive\roms\awe32\` (testy) nebo
`out\win\awe32\` (Windows), nikdy do `out\sdcard\` ani `sdcard\`. Do testů se
mountuje **jen pro čtení**. Banka s vlastními vzorky `Creative_1mgm.sf2` se bere z
`out\win\soundfonts\Cards\` (jen pro čtení).

<!-- INDEX:START -->
<!-- INDEX:END -->

## 2026-12-18 10-00-00 extract_86box_emu8k.py – převzetí čipu EMU8000 z 86Boxu
- Stav: **NÁSTROJ** · Opakovat: ano · Prostředí: Win · Klíče: AWE32, 86BOX, EMU8000, EXTRAKCE

`tests/awe32/extract_86box_emu8k.py` vybalí z nezměněného ZIPu
`archive/src/86box/86Box-397e850f8360f6b9fbadfc4f6ec2ebe85a61a1ab.zip` soubory
`src/sound/snd_emu8k.c` a `src/include/86box/snd_emu8k.h` do
`src/synth/awe32/emu8k/`, nahradí blok includů 86Boxu za `emu8k_port.h` a použije
patch ACRSynth (koeficienty Chamberlinova filtru z tabulky při 44 100 Hz,
odchylka < 0,1 centu). Spustit znovu po změně patche nebo commitu 86Boxu.

```powershell
C:\ProgramData\anaconda3\python.exe -I tests\awe32\extract_86box_emu8k.py
```

## 2026-12-18 10-30-00 awe32_wav_test – čip EMU8000 a přehrávač SF2
- Stav: **ČÁSTEČNĚ** · Opakovat: ano · Prostředí: Docker · Klíče: AWE32, EMU8000, SF2, 86BOX, ZÁTĚŽ

Překládá `snd_emu8k.c` (`-w`), `sf2bank.cpp` a `awe32core.cpp` (`-Wall -Wextra
-Werror`) nativním g++ v kontejneru `mt32pi-build`. WAVy do `out/awe32/`.
Návratový kód 0 = vše OK včetně ROM, 2 = bez ROM (ostatní OK), 1 = chyba.

```powershell
powershell -File tests\awe32\run_awe32_test.ps1
```

Části testu:
1. **Syntetická banka v RAM** (SF2 sestavená v testu, sinus 100 vzorků / 44 kHz,
   kořen 69): A4, pitch bend +2, ticho a uvolnění hlasů po note off, 32 hlasů +
   kradení, reset.
2. **Syntetická ROM** (pila na slově 0x1000) s bankou odkazující do ROM: A4;
   banka ROM bez ROM se odmítne.
3. **`AWE32.RAW` + `*.sf2` z `/roms`** (jen pokud existují): ladění a demo.
4. **`Creative_1mgm.sf2` z `/banks`** (1 MB GM banka s vlastními vzorky): demo
   GM (piano, smyčce, flétna, bas, bicí) do WAV, uvolnění všech hlasů, ladění
   flétny A4 (±15 centů), zátěž 32 hlasů smyčců.

| Část | Výsledek 2026-12-18 |
|---|---|
| 1 RAM | OK – A4 439,950 Hz, bend 493,595 Hz, ticho, 32 hlasů + kradení, reset |
| 2 syntetická ROM | OK – 439,975 Hz, banka ROM bez ROM odmítnuta |
| 3 skutečná ROM | **neověřeno** – `archive\roms\awe32\` neexistuje |
| 4 Creative_1mgm | OK – RAM čipu 1152 kB, špička 0,201, RMS 0,035, hlasy uvolněny (dozvuk 1–1,5 s), flétna 440,66 Hz (+2,6 centu), 32 hlasů 8,1 % reálného času na PC (sinus 5,7 %) |

Odhad Pi 3 (7–10× pomalejší než PC): 55–80 % jádra pro 32 filtrovaných hlasů.
Před tabulkou filtru (patch v extrakci) a flush-to-zero bylo 20–32 %.

## 2026-12-18 10-40-00 profile_awe32.sh – profil zátěže (gprof)
- Stav: **NÁSTROJ** · Opakovat: ne · Prostředí: Docker · Klíče: AWE32, EMU8000, ZÁTĚŽ, GPROF

`tests/awe32/profile_awe32.sh` přeloží host test s `-pg` a vypíše plochý profil.
Ukázal, že ~74 % času je v `emu8k_update` (inlinovaný výpočet koeficientů filtru
`pow`/`sin`/`log2` pro každý vzorek) → patch s tabulkou v
`extract_86box_emu8k.py`. Příkaz je v hlavičce skriptu.

## 2026-12-18 11-00-00 controllermap_test – profil AWE32
- Stav: **OK** · Opakovat: ano · Prostředí: Docker · Klíče: AWE32, CC, CONTROLLERMAP, INFOSCREEN

`tests/infoscreen/controllermap_test.cpp`: profil 44 AWE32 – K3 → CC 91, K4 →
CC 93, F9 → kanál 10 CC 7; static_assert počtu profilů podle `TSynth` prošel.

## 2026-12-18 20-34-00 build Windows a Pi s AWE32
- Stav: **OK** · Opakovat: ne · Prostředí: Docker · Klíče: AWE32, BUILD, KERNEL, WINDOWS

Windows: `win/build_win.sh` v `mt32pi-win` → `out\win\ACRSynth.exe` (14 022 656 B,
obsahuje „Missing AWE32.RAW“), archiv `out\builds\ACRSynth 2026-12-18 20-29.exe`.
Pi: `docker/build_hammond.sh` v `mt32pi-build` → `out\kernel8.img` 6 457 250 B gz
(11 959 224 B nekomprimovaně; referenční kernel 6 429 977 B gz, +27 KB), konec
kernelu 0x1010B08 < limit 0x1880000. Na desce ani ve Windows exe zatím nespuštěno.
