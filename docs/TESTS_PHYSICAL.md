# TESTS – PHYSICAL (engine Elements + Rings, Mutable Instruments)

<!-- INDEX:START -->
<!-- INDEX:END -->

## 2026-12-07 21-00-00 physical_wav_test – 12 modelů na PC
- Stav: **OK** · Opakovat: ano · Prostředí: Docker · Klíče: PHYSICAL, ELEMENTS, RINGS, LADĚNÍ, VÝKON, WAV

Spouští jádro `src/synth/physical/physicalcore.cpp` + `ringspart.cpp` s nezměněnými
Elements, Rings a stmlib nativním g++ v kontejneru `mt32pi-build`, se stejnými
přepínači jako kernel. Každý model: držené A3 (ladění Goertzelem ±100 centů),
uvolnění, akord C4 E4 G4 C5. Zapisuje `out/physical_test.wav` (49,3 s).
Argumenty: počet hlasů Elements a strun Rings (výchozí 4 4).

```powershell
docker run --rm -v mt32pi-work:/work -v "D:\Sources\CPP\ACRSynth:/src:ro" -v "D:\Sources\CPP\ACRSynth\out:/out" mt32pi-build sh /src/tests/physical/build_physical_test.sh
```

Výsledek (4 hlasy / 4 struny, x86):

| Model | Špička | Ladění | ms CPU / 1 s |
|---|---|---|---|
| 1 Bowed Str | 0,525 | +2 c | 35 |
| 2 Flute | 0,527 | −2 c | 34 |
| 3 Reed Brass | 0,845 | −8 c | 47 |
| 4 Mallet | 0,589 | 0 c | 24 |
| 5 Plucked Str | 0,531 | +1 c | 10 |
| 6 Bell | 0,454 | −22 c (neharmonický) | 14 |
| 7 Modal Res | 0,689 | 0 c | 14 |
| 8 Sympath Str | 0,600 | 0 c | 16 |
| 9 Inharm Str | 0,870 | +28 c (neharmonická) | 16 |
| 10 FM Voice | 0,794 | 0 c | 10 |
| 11 Sympath Chrd | 0,558 | +1 c | 16 |
| 12 String Verb | 0,511 | +61 c (dozvuk / modulace) | 19 |

Opravy podle prvních běhů (stejný den):
- **denormální čísla:** Rings Modal s 1 strunou 387 ms/s (víc než se 4 strunami),
  Elements 113 ms/s → zapnutí flush-to-zero v `Render` → 13–47 ms/s;
- Reed Brass po dozvuku špička 1,83 → výstup Elements ×0,55; Bowed sám 0,1 →
  zesílení po presetech (Bowed ×3, Bell ×2,5, …).

## 2026-12-07 21-10-00 build kernelu a Windows verze s Physical
- Stav: **OK** · Opakovat: ano · Prostředí: Docker, Win · Klíče: PHYSICAL, BUILD, KERNEL, WINDOWS, SELFTEST

`docker/build_hammond.sh` (pi3-64, JV880=1): `kernel8.img` 1 546 566 B gzip
(2 689 752 B nekomprimovaně). Nejdřív selhal: makra `LUT_*` z `elements/resources.h`
a `rings/resources.h` v jedné překladové jednotce (`-Werror`) → Rings do
`ringspart.cpp`.

Windows (`win/build_win.sh`, `ACRSynth.exe --selftest`): Physical hraje, 12 modelů
tlačítkem 2 – všechny špičky 0,29–0,80. První selftest hlásil 8 hlasů a model 12:
Windows Makefile nesledoval hlavičky a `config.o` zůstal se starou strukturou
`CConfig` → `-MMD -MP` + `-include` souborů `.d`, čistý build.

## Neověřeno
- Běh na Pi 3: zvuk, **zátěž CPU** (log „Render load …“ každých 10 s hry),
  LCD, tlačítko 2. Na desku jen po dotazu.
- Poslech presetů (nastavené podle parametrů, ne podle sluchu).
