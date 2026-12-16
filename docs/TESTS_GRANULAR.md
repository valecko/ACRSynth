# TESTS – Granular (granulární syntéza z bloků Mutable Instruments Beads)

Bloky DSP Beads (`external/eurorack/beads`, `f4cfa76`, MIT) a stmlib (`e3bd7c9`),
jádro `CGranularCore` (`src/synth/granular/granularcore.cpp`), loader WAV
`GranularLoadWav` (`granularwav.cpp`), obal `CGranularSynth`. Testovací WAV
generuje host test (sinus, akord, šum) – žádná chráněná data.

<!-- INDEX:START -->
<!-- INDEX:END -->

## 2026-12-10 14-00-00 granular_test – loader WAV, zdroje × presety, ladění, zátěž, Clouds
- Stav: **OK** · Opakovat: ano · Prostředí: Docker · Klíče: GRANULAR, BEADS, WAV, MIDI, ZÁTĚŽ

`tests/granular/build_granular_test.sh`: přeloží bloky Beads (`trigger_generator`,
`mu_law`, `resources`), stmlib a pro srovnání Clouds (`granular_processor`,
`correlator`, `mu_law`, phase vocoder, `resources`) s `-w`, jádro s
`-Wall -Wextra -Werror` nativním g++ v kontejneru `mt32pi-build` a spustí
`granular_test`. Zapisuje testovací WAV do `out/win/granular/` (použije je
Windows selftest) a demo `out/granular_demo.wav` (20 s: Saw chord / Cloud pad,
Vowels / Shimmer, Beads waves / Freeze, akord WAV / Glitch). Návratový kód 0 = OK.

```powershell
docker run --rm -v mt32pi-work:/work:ro -v "D:\Sources\CPP\ACRSynth:/src:ro" -v "D:\Sources\CPP\ACRSynth\out:/out" mt32pi-build sh /src/tests/granular/build_granular_test.sh
```

Kontroly:
- loader: sinus A4 mono 16 bit 44,1 kHz s blokem `smpl` (kořen 69), akord stereo
  24 bit 48 kHz (kořen 60), šum float 32 bit 22,05 kHz 12 s (zkrácen na 10 s);
  délka po převzorkování ±2 vzorky, normalizace na -1 dB; ne-WAV, 12 bitů a
  prázdná data → chyba s důvodem
- 4 vestavěné zdroje + 3 WAV × 9 presetů: akord 4 not zní (RMS > 0,02), bez NaN,
  špička ≤ 1,1 (limiter Beads má náběh, zbytek srovná soft limiter wrapperu),
  po uvolnění a dozvuku ticho, žádný hlas aktivní
- ladění: Dry source A5 = 880,0 Hz, s pitch bendem +2 = 987,6 Hz; zrna (Freeze,
  wet) A5 = 881,6 Hz, knob výšky −12 → 440,2 Hz
- MIDI: velocity 40 tišší než 120, sustain drží a uvolní, CC 69 freeze, 6 not na
  4 hlasy (kradení), CC 120 ticho
- zátěž (4 granulátory, velocity 127, nejlepší ze 3 běhů po 1 s): viz tabulka

| Zdroj | Shimmer | Glitch | Texture |
|---|---|---|---|
| Saw chord | 44 ms | 59–66 ms | 60 ms |
| Beads waves | 44 ms | 41–45 ms | 45 ms |
| sinus WAV | 38–40 ms | 50–63 ms | 60–65 ms |
| akord WAV | 38–43 ms | 51–56 ms | 59–66 ms |
| šum WAV | 36–44 ms | 51–86 ms | 63–74 ms |

Tabulka = první běh. Další běhy v Dockeru kolísaly až 2× (41–144 ms, i bez
souběžného selftestu; viz `ACRSynth_internals.md` – měření v Dockeru na Windows),
spolehlivější je selftest Windows (nativně): 43 ms / 1 s s akordem 4 not.
Clouds `GranularProcessor` (1 granulátor, 32 kHz, hustota 0,85): ~7,5–8 ms / 1 s.
Odhad Pi 3 (5–10× PC): 25–60 % jádra se 4 granulátory – ověřit na desce.

Výsledek 2026-12-10: **ALL OK (0 failures)**. Opravy z prvních běhů: assert
`beads::DelayLine::Init` (alokace +2 KB), překmit normalizace po převzorkování
(normalizace až po interpolaci), suchá cesta ×0,5 jako Beads (Dry source byl o
6 dB hlasitější než zrna), preset Reverse hustší (0,75), zisk hlasů 0,4.

## 2026-12-10 14-30-00 check_aarch64 – překlad s přepínači kernelu Pi
- Stav: **OK** · Opakovat: ano · Prostředí: Docker · Klíče: GRANULAR, AARCH64, KERNEL, BEADS

`tests/granular/check_aarch64.sh` (podle `tests/fmchips/check_aarch64.sh`):
bloky Beads (`-w`), `granularcore.cpp`, `granularwav.cpp` a `granularsynth.cpp`
(`-Wall -Wextra -Werror`, `-DTEST` + `plaits_prefix.h` jako v `Kernel.mk`)
toolchainem `aarch64-none-elf` s přepínači Circle. Kernel se nestaví (zakázáno).

```powershell
docker run --rm -v mt32pi-work:/work:ro -v "D:\Sources\CPP\ACRSynth:/src:ro" mt32pi-build sh /src/tests/granular/check_aarch64.sh
```

Výsledek: OK, ~155 KB (text + data; vlny Beads 100 KB). První běh našel
`std::lrint` / `std::round` (newlib s `-std=c++14` je v `std::` nemá) – nahrazeno
`std::floor(x + 0.5f)`, `std::isfinite` porovnáním.

## 2026-12-10 14-35-00 controllermap_test – profil Granular
- Stav: **OK** · Opakovat: ano · Prostředí: Docker · Klíče: GRANULAR, CC, CONTROLLERMAP, INFOSCREEN

`tests/infoscreen/build_infoscreen_test.sh` (viz `TESTS_ACRSynth.md`): profil 27
Granular – knob 1 → CC 70 (pozice), knob 8 → CC 91 (reverb), táhlo 3 → CC 69
(freeze), táhlo 7 se zahodí; `static_assert` na počet profilů podle
`TSynth::Granular`; tabulka obsahuje řádek Granular. Výsledek OK.

## 2026-12-10 15-30-00 selftest ACRSynth.exe – Granular, 7 zdrojů × 9 presetů
- Stav: **OK** · Opakovat: ano · Prostředí: Win · Klíče: GRANULAR, SELFTEST, WIN, PRESET

`out\win\ACRSynth.exe --selftest` (build `win/build_win.sh` v `mt32pi-win`; zdroje
= 4 vestavěné + 3 testovací WAV z `tests/granular` v `out\win\granular\`).
Granular peak 0,262 OK, render 43–50 ms na 1 s (dva běhy); variant 7, presetů 9,
všech 70 kroků (varianty a presety v každé variantě) OK, nejnižší špička 0,036
(Vowels + Drone). Log: načtení WAV 3–13 ms. První běh: Vowels + Drone „TICHO“
(0,008) – náběh Drone 2 s proti 0,4s akordu selftestu → náběh zkrácen na 0,8 s.
Ostatní enginy v obou bězích stejně: MT-32 bez ROM ticho, DX7 některé presety a
JX10 preset 47 „TICHO“ (stav před Granular), SoundScape bez ROM `N/A`.
