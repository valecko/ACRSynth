# TESTS – SID (Commodore 64, reSIDfp)

Engine bez ROM; reSIDfp (libresidfp 1.3.0) je zkopírovaný v `src/synth/sid/residfp`,
testy nic nestahují. Docker v Git Bash: `MSYS_NO_PATHCONV=1 docker run …`.

<!-- INDEX:START -->
<!-- INDEX:END -->

## 2026-12-09 13-00-00 sid_bench – zátěž reSIDfp a volba počtu čipů
- Stav: **MĚŘENÍ** · Opakovat: ano · Prostředí: Docker · Klíče: SID, RESIDFP, ZÁTĚŽ, VARIANTY

`tests/sid/sid_bench.cpp` (reSIDfp bez MIDI vrstvy): doba výpočtu tabulek filtru
a CPU na 1 s zvuku (3 hlasy, akord) podle modelu, převzorkování (DECIMATE =
lineární, RESAMPLE = sinc) a směrování do filtru. Podle výsledku: **jeden čip,
DECIMATE** (varianta 2× SID by na Pi 3 nestačila).

```powershell
docker run --rm -v "D:\Sources\CPP\ACRSynth:/src:ro" mt32pi-build sh /src/tests/sid/build_sid_bench.sh
```

| Model | Tabulky | DECIMATE (filtr / bez / vypnutý) | RESAMPLE |
|---|---|---|---|
| 6581 | 470–840 ms | 86–97 / 80 / 81 ms | 112–116 ms |
| 8580 | < 1 ms (počítá se s 6581 v `SID()`) | 63–68 / 62 / 63 ms | 87–96 ms |

PC i5-3570 3,4 GHz (Docker, souběžně běžela jiná session → rozptyl). `-O3` nepomohl.
Pi 3 odhad 5–10× pomalejší → 1 čip 6581 ~45–70 % jádra.

## 2026-12-09 14-00-00 sid_wav_test – MIDI vrstva a čip (6581, 8580)
- Stav: **OK** · Opakovat: ano · Prostředí: Docker · Klíče: SID, RESIDFP, ZÁTĚŽ, ADSR, PRESETY

`tests/sid/sid_wav_test.cpp` + `build_sid_test.sh`: překládá reSIDfp (`-w`) a
`sidcore.cpp` (`-Wall -Wextra`) nativním g++ v `mt32pi-build`, zapisuje
`out/sid_test.wav` (~100 s). Pro oba modely: start, všech 9 programů (špička,
ladění ±15 centů, ticho po release, arpeggio C4/G4/C5 v oknech 50 ms, bicí
36/38/42/45/49), pitch bend +2 půltóny, polyfonie 3 z 5 not, velocity → výdrž,
sustain pedál, náběh připraveného hlasu (ADSR delay bug), akord 3 hlasů bez
ořezu, zátěž, změna modelu za hry, šum nečinného čipu. Návratový kód 0 = OK.

```powershell
docker run --rm -v "D:\Sources\CPP\ACRSynth:/src:ro" -v "D:\Sources\CPP\ACRSynth\out:/out" mt32pi-build sh /src/tests/sid/build_sid_test.sh
```

Výsledek viz tabulka v záznamu „sid_wav_test – výsledek“ níže.

## 2026-12-09 14-30-00 check_aarch64 – překlad s přepínači kernelu
- Stav: **OK** · Opakovat: ano · Prostředí: Docker · Klíče: SID, RESIDFP, KERNEL, AARCH64, CIRCLE

`tests/sid/check_aarch64.sh`: jen překlad objektů (bez kernelu, zákaz buildů pro
Pi) toolchainem `aarch64-none-elf-g++` s přepínači Circle `Rules.mk`
(`STDLIB_SUPPORT=3`, `-std=c++14`, `-ffreestanding`, `-fsigned-char`, newlib
circle-stdlib) a `-Wall -Wextra -Werror` pro `sidcore.cpp` a `sidsynth.cpp`
(hlavičky Circle a mt32emu ze svazku `mt32pi-work`, jen pro čtení).

```powershell
docker run --rm -v mt32pi-work:/work:ro -v "D:\Sources\CPP\ACRSynth:/src:ro" mt32pi-build sh /src/tests/sid/check_aarch64.sh
```

Postupně našel a ověřil opravu: `std::mutex`/`std::thread` (Circle nemá gthreads)
→ `RESIDFP_NO_THREADS`; makro Circle `WEAK` vs. enum reSIDfp a `likely` →
`include/sidcompat/sid_prefix.h`; `std::log1p` / `std::log2` ve freestanding
chybí → `using ::log1p`, `std::log`. Výsledek: OK, ~60 KB kódu.

## 2026-12-09 15-40-00 sid_wav_test – výsledek
- Stav: **OK** · Opakovat: ano · Prostředí: Docker · Klíče: SID, RESIDFP, ZÁTĚŽ, ADSR, PRESETY

| Kontrola | 6581 | 8580 |
|---|---|---|
| start (tabulky obou modelů) | 480–1000 ms | (už spočítané) < 1 ms |
| programy 1–9 | špičky 0,15–0,47, ladění 0 až −1 cent (Ring Bell bez základního tónu), ticho po release, arpeggio 9/10/10 oken C4/G4/C5, bicí min. špička 0,23 | špičky 0,19–0,41, jinak stejně, bicí 0,18 |
| pitch bend +2 | 0 centů od B4 | 0 centů |
| polyfonie | 3 z 5 not | 3 |
| velocity 30 / 127 (RMS výdrže) | 0,030 / 0,069 | 0,040 / 0,094 |
| sustain pedál | drží, po puštění ticho | OK |
| náběh připraveného hlasu | 0,2 ms | 0,2 ms |
| akord 3 hlasů (Saw Brass, vel. 127) | špička 0,52–0,64 | 0,61–0,70 |
| šum nečinného čipu | −64 dBFS (po DC blockeru) | −64 dBFS |
| zátěž 3 hlasy | 84–87 ms / 1 s (klidné PC), 231 ms při souběžném buildu jiné session | 65–70 ms, 174 ms při souběhu |
| změna modelu za hry | < 11 ms, hraje dál | 0,2 ms |

0 chyb (`/out/sid_test.wav`, 98,8 s).

## 2026-12-09 15-30-00 controllermap_test – profil SID
- Stav: **OK** · Opakovat: ano · Prostředí: Docker · Klíče: SID, CC, CONTROLLERMAP, INFOSCREEN

`tests/infoscreen/build_infoscreen_test.sh` (viz `TESTS_ACRSynth.md`): profil 21
SID – knob 4 → CC 80 (typ filtru), táhlo 6 → CC 78 (rychlost arpeggia), táhlo 9
zahozeno; `static_assert` podle `TSynth::SID`; tabulka knobů obsahuje řádek SID.
Výsledek OK.

## 2026-12-09 15-35-00 selftest ACRSynth.exe – SID
- Stav: **OK** · Opakovat: ano · Prostředí: Win · Klíče: SID, SELFTEST, WIN, PRESETY

`out\win\ACRSynth.exe --selftest` (build `win/build_win.sh` v `mt32pi-win`). Log:
„SID 6581 (reSIDfp) at 48000 Hz, tables 499 ms, program 1 (Pulse Lead)“. Report:
`20 SID peak 0.619 OK, render 102.7 ms per 1 s`, varianty 8580 / 6581 špička
0,67 / 0,63, presety 1–9 špička 0,21–0,61, vše OK. Ostatní enginy beze změny
(MT-32 ticho bez ROM jako dřív, `skipped (init failed): SoundScape, OPL4`, SC-55
~579 ms, JV-880 ~297 ms na 1 s); SID odebrán z plánovaných enginů (28 položek menu).
