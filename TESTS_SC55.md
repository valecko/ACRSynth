# TESTS – SC-55 (Nuked-SC55: SC-55, SC-55mk2, CM-300/SCC-1, SC-155, JV-880)

ROM uživatele: `out\win\sc55\` (přehled sad `out\win\sc55\ROMS.md`), mimo git, nikdy
do `out\sdcard\` ani `sdcard\`. Do testů se mountují **jen pro čtení**.

<!-- INDEX:START -->
<!-- INDEX:END -->

## 2026-12-08 21-00-00 sc55_wav_test – všechny dostupné modely na PC
- Stav: **OK** · Opakovat: ano · Prostředí: Docker · Klíče: SC55, NUKEDSC55, LADĚNÍ, ZÁTĚŽ, ROM, WAV

Překládá obalové jednotky `src/synth/sc55/sc55emu_*.cpp` (nezměněné zdroje
Nuked-SC55 `0410d61` v `namespace NukedSC55`, `-w`) a `sc55core.cpp`
(`-Wall -Wextra -Werror`) nativním g++ v kontejneru `mt32pi-build`. Skript si
Nuked-SC55 naklonuje do `/work/hammond/external`, pokud chybí. Zapisuje
`out/sc55_<model>.wav`; návratový kód 1 při chybě nebo bez ROM.
`SC55_ONLY=<model>` (např. `JV-880`) testuje jeden model, `SC55_TRACE=1` vypíše
změny LCD během startu, `SC55_REFERENCE=1` navíc přeloží emulátor bez zrychlení
(`-DNUKEDSC55_REFERENCE`) a porovná WAV bajt po bajtu.

```powershell
docker run --rm -e SC55_REFERENCE=1 -v mt32pi-work:/work -v "D:\Sources\CPP\ACRSynth:/src:ro" -v "D:\Sources\CPP\ACRSynth\out:/out" -v "D:\Sources\CPP\ACRSynth\out\win\sc55:/roms:ro" mt32pi-build sh /src/tests/sc55/build_sc55_test.sh
```

Postup na model: start (boot), LCD, GS reset (ticho), program 81 Square Wave
(JV-880 patch I01) a A4 1 s → ladění (Goertzel s Hannovým oknem, vrchol 415–466 Hz),
LCD s názvem programu, demo (piano akord, bas, bicí kanál 10) se zátěží, all notes
off → ticho. Nakonec první model znovu (stav emulátoru se resetuje).

| Část | Výsledek |
|---|---|
| bez ROM | `Start()` selže (i se špatnými velikostmi), Render ticho, prázdné LCD; druhá běžící instance odmítnuta |
| dostupné sady | SC-55mk2 v1.01, SC-55 v1.21 (`mk1`), CM-300 (SCC-1A ROM), JV-880 v1.0.0, SC-155mk2 (ROM mk2); SC-55st, SCB-55, RLP-3237, SC-155 nemají ROM |
| nativní rychlost | mk2 / SC-155mk2 66 207 Hz, SC-55 / CM-300 / JV-880 64 000 Hz (2× převzorkování čipu) |
| boot (emulovaný čas / CPU) | mk2 4,0 s / ~2,1 s, SC-55 1,5 s / 0,8 s, CM-300 1,5 s / 0,7 s, JV-880 14,2 s / 5,2 s (vč. Factory preset) |
| LCD | mk2 po startu „** SOUND Canvas **“, po programu „01 081 Square Wave“ / „100 0 40 0 0 01“; SC-55 rovnou „01 001 Piano 1“; JV-880 „Patch RxCH:01“ / „I01:JV Strings [U001]“; CM-300 bez displeje |
| A4 | mk2 +2,2 centu, SC-155mk2 +1,9, SC-55 +7,2, CM-300 −0,2, JV-880 +4,0 |
| demo | špička 0,21–0,23 (SC), 0,60 (JV-880); ticho 1,25 s po all notes off (< 3·10⁻⁴) |
| restart prvního modelu | stejné ladění (stav všech jednotek se nuluje) |
| zrychlení vs. reference | všech 5 WAV bajtově shodných |
| zátěž (ms CPU na 1 s výstupu 48 kHz, Docker, kolísá) | mk2 550–610, SC-155mk2 ~570, SC-55 355–440, CM-300 325–380, JV-880 370–450 (reference bez zrychlení o 10–20 % víc) |

Opravy podle prvních běhů:
- boot počítaný ve vzorcích byl u SC-55 jen 0,2 s emulovaného času (než firmware
  nastaví PCM čip, jde výstup mnohem rychleji) → `RunSilent` podle cyklů MCU;
- mk2 při 1,5 / 3,0 s bootu MIDI zahodil (A4 ticho), od 3,5 s hraje → 4 s;
- JV-880: Utility během úvodní obrazovky a „Internal RAM read error“ nefungovalo →
  čekání na zmizení obou;
- SC-55 / CM-300 mají na výstupu stejnosměrnou složku 512/32768 (0,0156) → DC filtr;
- detektor periody (YIN) u JV Strings chytil oktávu (220 Hz) → spektrální vrchol.

## 2026-12-08 21-00-00 gprof – profil emulace SC-55mk2
- Stav: **MĚŘENÍ** · Opakovat: ne · Prostředí: Docker · Klíče: SC55, NUKEDSC55, ZÁTĚŽ, PROFIL

Stejný test s `-pg` a `gprof -b -p` (`SC55_PROFILE=1` ve `build_sc55_test.sh`):

```powershell
docker run --rm -e SC55_ONLY=SC-55mk2 -e SC55_PROFILE=1 -v mt32pi-work:/work -v "D:\Sources\CPP\ACRSynth:/src:ro" -v "D:\Sources\CPP\ACRSynth\out:/out" -v "D:\Sources\CPP\ACRSynth\out\win\sc55:/roms:ro" mt32pi-build sh /src/tests/sc55/build_sc55_test.sh
```

Před zrychlením:
`TIMER_Clock` 31 %, `PCM_Update` 22 %, `MCU_Interrupt_Handle` 11 %, `calc_tv` 6 %,
sub-MCU ~10 %. Po zrychlení (skok na tik časovače, přerušení jen při žádosti):
časovače 33 % (časovač mk2 tiká každé 2 cykly – skoro nic se nepřeskočí),
`PCM_Update` 22 %, `MCU_Interrupt_Handle` pryč z prvních míst. Návrhy dalšího
zrychlení v `TODO_SC55.md`.

## 2026-12-08 21-30-00 Windows build a selftest se SC-55
- Stav: **OK** · Opakovat: ano · Prostředí: Docker, Win · Klíče: SC55, WINDOWS, SELFTEST, VARIANTY, PRESETY, JV880

```powershell
docker run --rm -v mt32pi-work:/work -v "D:\Sources\CPP\ACRSynth:/src:ro" -v "D:\Sources\CPP\ACRSynth\out:/out" mt32pi-win sh /src/win/build_win.sh
```

Spuštění: `out\win\ACRSynth.exe --selftest` (přes `Start-Process -PassThru` +
`WaitForExit`), report `out\win\selftest\report.txt`, trvá ~30 min.

- Build: mini-jv880 (engine JV-880) i Nuked-SC55 (`NukedSC55::`) v jednom EXE bez
  kolizí; `sc55synth.cpp` / `sc55core.cpp` / `controllermap.cpp` projdou
  `-Wall -Wextra -Werror` proti `win/shim` (náhrada kontroly kernelu).
- SC-55: start SC-55mk2 (`[sc55] model = auto`), boot 3,3 s reálného času;
  peak 0,102, render **588 ms na 1 s** (MinGW `-O2`; JV-880 nad mini-jv880 256 ms).
- Varianty 5: SC-55 (boot 0,8 s), CM-300 (0,8 s), JV-880 (5,8 s vč. Factory preset,
  `jv880_nvram.bin` uložen do `out\win\sc55\`), SC-155mk2 (2,2 s), SC-55mk2 (2,4 s);
  všechny hrají (peak 0,14–0,43).
- Presety 1–64 (programy na kanálu 1): všechny OK, peak 0,115–0,22; OLED „6 E.Piano 2“,
  informační displej „SC-55 SC-55mk2 / 1 Piano 1“.
- Neověřeno: Pi 3 (kernel nepřeložen – zákaz buildů), skutečné MIDI, poslech.
