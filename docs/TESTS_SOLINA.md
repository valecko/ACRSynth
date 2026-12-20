# TESTS – Solina (ARP / Eminent String Ensemble, PicoFaceSM)

Engine je bez ROM, všechny testy běží bez dalších souborů. Výstupy do
`out\solina\` (gitignorováno).

<!-- INDEX:START -->
<!-- INDEX:END -->

## 2026-12-20 15-00-00 solina_wav_test – ladění, polyfonie, obálka, ensemble, zátěž
- Stav: **OK** · Opakovat: ano · Prostředí: Docker · Klíče: SOLINA, ENSEMBLE, LADĚNÍ, ZÁTĚŽ

Překládá DSP PicoFaceSM (`src/synth/solina/picofacesm/solina/*.cpp`,
`-Wall -Wextra`) a `solinacore.cpp` (`-Werror`) s
`-DSOLINA_HOST_BUILD -DSAMPLES_PER_BUFFER=64` a `tests/solina/solina_wav_test.cpp`
nativním g++ v kontejneru `mt32pi-build`, 48 kHz. Návratový kód 0 = OK.

```powershell
docker run --rm -v "D:\Sources\CPP\ACRSynth:/src:ro" -v "D:\Sources\CPP\ACRSynth\out:/out" mt32pi-build sh /src/tests/solina/build_solina_test.sh
```

Části testu:
1. **Ladění:** A4 na Viola 8′ (varianta Mono 1974, ensemble vypnutý CC 93 = 0)
   autokorelací přes 20 period ±0,05 Hz; pitch bend nahoru = B4; Violin 4′ zní
   o oktávu výš (880 Hz ±0,1).
2. **Polyfonie:** všech 49 kláves C2–C6 (Full Strings) v každé variantě: 49
   znějících kláves, žádný NaN, špička ≤ 1.
3. **Crescendo / sustain:** CC 73 = 0 / 127 → náběh na 90 % < 50 ms / > 0,5 s;
   CC 72 = 0 / 100 → doznění na −40 dB < 150 ms / > 0,8 s; klávesy se po
   doznění uvolní.
4. **Ensemble:** směrodatná odchylka energie pásma 1–4 kHz v rámcích 50 ms
   (pohyb spektra v čase) se zapnutým ensemble o > 1 dB vyšší než bez něj;
   korelace L/R: Mono 1974 > 0,999, ostatní varianty < 0,9.
5. **Presety:** akord C3–C5 (6 not) v každém z 10 presetů: slyšitelný
   (> −40 dBFS), konečný, bez clippingu; nejhorší případ (všechny knoby a táhla
   na 127, 49 kláves) ≤ 1; program change 5 = Brass; AllSoundOff ztiší.
6. **Ukázka** `solina_demo_strings.wav` (4 akordy Full Strings), dál
   `solina_49keys.wav`, `solina_ensemble_note.wav`, `solina_variant0–3.wav`.
7. **Zátěž:** 20 s renderu po 256 rámcích, varianta s phaserem, všech 6
   registrů, 10 a 49 kláves.

| Část | Výsledek 2026-12-20 |
|---|---|
| 1 ladění | OK – A4 439,997 Hz, bend 493,872 Hz, Violin 4′ 879,989 Hz |
| 2 polyfonie | OK – 49 kláves; RMS −8,0 / −6,5 / −10,7 / −10,0 dBFS (Solina, String Machine, Phaser, Mono), špička ≤ 1,000 (soft limiter) |
| 3 obálka | OK – náběh 0,00 / 0,84 s, doznění 0,05 / 2,99 s |
| 4 ensemble | OK – pohyb 0,17 dB (vypnuto) / 1,23 dB (zapnuto); korelace L/R 0,04 / −0,22 / −0,02 / 1,00 |
| 5 presety | OK – akord RMS −23,1 (Violin) až −16,3 dBFS (Strings+Brass), špička 0,16–0,59; vše na max 0,9998 |
| 7 zátěž | 10 kláves 47× reálný čas (2,1 % jádra PC), 49 kláves 21× (4,7 %) → odhad Pi 3 (Cortex-A53 1,2 GHz ~10× pomalejší) 20–50 % jádra |

Poučení: první odhad výšky (parabolická interpolace přes jednu periodu) dával
u 880 Hz chybu 0,2 Hz – měření, ne engine; zpřesnění přes 20 period dává
±0,01 Hz. Úroveň PicoFaceSM (`SOLINA_OUTPUT_SCALE` 0,115) byla o ~10 dB pod
ostatními enginy (akord špička 0,1–0,3) → +6 dB.

## 2026-12-20 15-10-00 check_aarch64.sh – překlad pro Pi 3
- Stav: **OK** · Opakovat: ano · Prostředí: Docker · Klíče: SOLINA, AARCH64, BUILD, NEWLIB

Překlad DSP PicoFaceSM (`-w`), `solinacore.cpp`, `solinasynth.cpp`,
`controllermap.cpp`, `panel.cpp` a `config.cpp` s přepínači kernelu
(aarch64-none-elf, C++14, newlib z circle-stdlib, `-Werror`) a výpis
nedefinovaných symbolů. Druhý skript `check_mt32pi_aarch64.sh` přeloží
`src/mt32pi.cpp` se všemi enginy.

```powershell
docker run --rm -v mt32pi-work:/work:ro -v "D:\Sources\CPP\ACRSynth:/src:ro" mt32pi-build sh /src/tests/solina/check_aarch64.sh
docker run --rm -v mt32pi-work:/work:ro -v "D:\Sources\CPP\ACRSynth:/src:ro" mt32pi-build sh /src/tests/solina/check_mt32pi_aarch64.sh
```

Výsledek 2026-12-20: OK, objekty 88 595 B (text 86 750 B); knihovní funkce
jen `expf`, `powf`, `sinf`, `cosf`, `tanf`, `tanhf`, `sqrtf`, `memset`,
`snprintf` (v newlib jsou). `mt32pi.cpp` přeložen bez chyb a varování.

## 2026-12-20 15-15-00 controllermap_test – profil knobů Soliny
- Stav: **OK** · Opakovat: ano · Prostředí: Docker · Klíče: SOLINA, CC, CONTROLLERMAP, INFOSCREEN

`tests/infoscreen/controllermap_test.cpp` (static_assert počtu profilů podle
`TSynth`, název „Solina“ v poli enginů, K1 → CC 73, K3 → CC 93, F1 → CC 102,
F6 → CC 107, F9 → CC 7). Spuštěno jen překladem testu do `/tmp` (bez zápisu do
svazku `mt32pi-work`):

```powershell
docker run --rm -v "D:\Sources\CPP\ACRSynth:/src:ro" mt32pi-build sh -c "g++ -std=gnu++17 -O2 -Wall -Wextra -I /src/win/shim -I /src/include /src/tests/infoscreen/controllermap_test.cpp /src/src/controllermap.cpp -o /tmp/cm && /tmp/cm"
```

Výsledek 2026-12-20: OK.
