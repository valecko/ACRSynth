# TESTS – Vector (vektorová syntéza Prophet VS / Wavestation)

Vlastní kód bez knihoven a ROM: jádro `CVectorCore` (`src/synth/vector/vectorcore.cpp`,
data `vectordata.cpp`), obal `CVectorSynth` (`src/synth/vectorsynth.cpp`). Žádná
chráněná data.

<!-- INDEX:START -->
<!-- INDEX:END -->

## 2026-12-10 17-00-00 vector_test – ladění, mipmapy, vektor, řady vln, presety, zátěž
- Stav: **OK** · Opakovat: ano · Prostředí: Docker · Klíče: VECTOR, VEKTOR, WAVESEQ, MIDI, ZÁTĚŽ

`tests/vector/build_vector_test.sh`: přeloží jádro s `-Wall -Wextra -Werror` nativním
g++ v kontejneru `mt32pi-build` a spustí `vector_test`. Demo `out/vector_demo.wav`
(~20 s: poloha A/C/B/D, obálka vektoru, smyčka, LFO kruh, řada Digi arp, akordy
prvních 4 presetů obou režimů). Návratový kód 0 = OK.

```powershell
docker run --rm -v "D:\Sources\CPP\ACRSynth:/src:ro" -v "D:\Sources\CPP\ACRSynth\out:/out" mt32pi-build sh /src/tests/vector/build_vector_test.sh
```

Kontroly:
- start: tabulky vln za ~26 ms (PC), 14 presetů VS + 8 presetů Wave sequence, všechny
  vlny mají název
- ladění: sinus A4 = 440,00 Hz při 48 kHz i 44,1 kHz, A5 = 880,00 Hz, pitch bend
  +2 = 493,88 Hz
- mipmapy: pila C9 (8372 Hz) – alias 3. harmonické na 22 884 Hz −87 dB; pila A2
  10. harmonická −21 dB (1/n = −20 dB)
- vektor (A sinus, B pila, C čtverec, D sinus, nota A3): joystick X min → H3 −44 dB
  (jen saturace filtru), X max → H3 −9,5 dB (čtverec), Y max → H2 −6,1 dB (pila),
  Y min → sinus; mod wheel 127 → X +1, aftertouch 64 → Y +0,5
- obálka vektoru A → C za 1 s: X po 0,5 s = 0, H3 na začátku o > 10 dB nižší než
  po 1,2 s (−9,5 dB); po puštění k bodu 4 (D)
- smyčka tam a zpět (body 1–3, 0,25 s): 5 obratů za 1,5 s, knob rychlosti 127 → 23
  obratů; LFO na vektor 1,0 → X i Y ±1 (kruh)
- řada „Digi arp“ (pila 0, +7, +12, +19 po 125 ms) na A3: kroky 220,0 / 329,6 /
  440,0 / 659,3 Hz, dvakrát dokola
- 2 režimy × všechny presety: akord 4 not zní (RMS 0,03–0,21), bez NaN, špička
  < 0,8, po puštění ticho a žádný hlas
- MIDI: velocity 40 tišší než 120, CC 120 ticho, sustain drží a uvolní, 9 not na
  8 hlasů (kradení)
- zátěž (8 hlasů, akord 36–74, 1 s): 15–24 ms / 1 s podle presetu (nejvíc Vowel
  Morph, Glass Steps, Gamelan – crossfade řad); odhad Pi 3 (5–10× PC) 10–25 % jádra

Výsledek 2026-12-10: **ALL OK (0 failures)**. Opravy z prvního běhu: saturace na
vstupu filtru byla moc silná (sinus H3 −24 dB) → zesílení 0,3 (−44 dB); vnitřní
smyčka s lokálními fázemi a stavy filtru (zátěž 18–44 → 15–24 ms / 1 s).

## 2026-12-10 17-10-00 check_aarch64 – překlad s přepínači kernelu Pi
- Stav: **OK** · Opakovat: ano · Prostředí: Docker · Klíče: VECTOR, AARCH64, KERNEL

`tests/vector/check_aarch64.sh`: přeloží `vectorcore.cpp`, `vectordata.cpp`,
`vectorsynth.cpp` a navíc společné `src/mt32pi.cpp`, `controllermap.cpp`,
`config.cpp` (zapojení enginu – Windows build je nepřekládá) s přepínači kernelu
(aarch64-none-elf, circle-stdlib, `-Wall -Wextra -Werror`). Kernel se nestaví.

```powershell
docker run --rm -v mt32pi-work:/work:ro -v "D:\Sources\CPP\ACRSynth:/src:ro" mt32pi-build sh /src/tests/vector/check_aarch64.sh
```

Výsledek 2026-12-10: **OK**, engine ~28 KB (text 24 KB + 4 KB tabulka sinu pro
generování; tabulky vln 1,3 MB až na haldě). První běh odhalil `std::exp2`
(newlib ho v `-std=c++14` nemá) → `exp2f`, `lroundf`.

## 2026-12-10 17-20-00 controllermap – profil knobů a táhel Vector
- Stav: **OK** · Opakovat: ano · Prostředí: Docker · Klíče: VECTOR, CC, CONTROLLERMAP, INFOSCREEN

`tests/infoscreen/build_infoscreen_test.sh` (společný test): profil 28 Vector –
knob 1 → CC 16 (X), knob 5 → CC 18 (rychlost vektoru), táhlo 6 → CC 19 (LFO na
vektor), táhlo 8 nepřiřazené; static_assert počtu profilů podle `TSynth::Vector`.
Výsledek **OK**.

## 2026-12-10 17-40-00 selftest Windows – Vector ve všech režimech a presetech
- Stav: **OK** · Opakovat: ano · Prostředí: Win · Klíče: VECTOR, SELFTEST, PRESET, PANEL

`out\win\ACRSynth.exe --selftest` (build `mt32pi-win`, `win/build_win.sh`): projde
všechny enginy, varianty a presety (≤ 16 na variantu), zapíše WAV a snímky OLED
do `out\win\selftest\` a `report.txt`.

Výsledek 2026-12-10: **OK** – `27 Vector peak 0.461 OK, render 27.8 ms per 1 s of
audio`, varianty 2 (Vector VS 14 presetů, Wave sequence 8 presetů), všechny presety
OK (špička 0,08–0,89; nejtišší Bass Seq 0,08, Air Voices 0,11 a Evolution 0,16 –
pomalý náběh při krátké notě selftestu). Ostatní enginy beze změny (MT-32 bez ROM
ticho, SoundScape bez ROM N/A – stav před změnou). Pořadí v reportu = menu
(Vector je 27. položka, `TSynth::Vector` = 28).
