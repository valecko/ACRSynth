# TESTS – STK (Synthesis ToolKit in C++)

<!-- INDEX:START -->
<!-- INDEX:END -->

## 2026-12-08 09-30-00 stk_wav_test – 20 nástrojů na PC
- Stav: **OK** · Opakovat: ano · Prostředí: Docker · Klíče: STK, LADĚNÍ, POLYFONIE, SUSTAIN, CC, WAV

Spouští `src/synth/stk/stkcore.cpp` (+ náhradní `stkbase.cpp`, `stkfileread.cpp`,
`stkrawwaves.cpp`) se zdroji STK nativním g++ v kontejneru `mt32pi-build`
(naše soubory `-Wall -Wextra`, STK `-w`). Skript si STK naklonuje, pokud chybí.
Zapisuje `out/stk_test.wav` (129 s). Argument: polyfonie (výchozí 8).

```powershell
docker run --rm -v mt32pi-work:/work -v "D:\Sources\CPP\ACRSynth:/src:ro" -v "D:\Sources\CPP\ACRSynth\out:/out" mt32pi-build sh /src/tests/stk/build_stk_test.sh
```

Na každý nástroj: držené A4 (ladění Goertzelem ±100 centů, jen harmonické
nástroje), akord 8 not (C3–G5, měří se čas renderu), uvolnění a 3 s doznění
(všechny hlasy musí být volné). Pak sweep CC 1/2/70–73 a channel pressure na
všech nástrojích, pitch bend, sustain pedál, all sound off, 40 rychlých not,
počet chyb STK.

| Nástroj | Špička (akord 8 not) | A4 | ms CPU / 1 s (8 hlasů, i5-3570) |
|---|---|---|---|
| 1 Clarinet | 0,57 | 0 c | 12–20 |
| 2 Saxophone | 0,81 | +1 c | 15 |
| 3 Flute | 0,60 | −2 c | 15 |
| 4 Blow Bottle | 0,52 | −3 c | 12 |
| 5 Bowed String | 0,60 | 0 c | 36–41 |
| 6 Stiff String | 0,56 | 0 c | 14–29 |
| 7 Sitar | 0,53 | +1 c | 16 |
| 8 Mandolin | 0,62 | +1 c | 17 |
| 9 Marimba | 0,60 | 0 c | 14–31 |
| 10 Vibraphone | 0,61 | 0 c | 15–33 |
| 11 Rhodes | 0,59 | 0 c | 29–36 |
| 12 Wurlitzer | 0,60 | 0 c | 28 |
| 13 Tubular Bell | 0,60 | – | 32–41 |
| 14 B3 Organ | 0,60 | −2 c | 24–31 |
| 15 FM Voices | 0,60 | 0 c | 60–65 |
| 16 Perc Flute | 0,60 | 0 c | 63–70 |
| 17 Heavy Metal | 0,60 | 0 c | 60–126 |
| 18 Tibetan Bowl | 0,60 | – | 52–87 |
| 19 Moog | 0,61 | 0 c | 23–47 |
| 20 Shakers | 0,32–0,51 (náhodné) | – | 4–14 |

Ostatní části: sweep CC bez NaN; pitch bend +2 → 0 centů od B4; sustain (Mandolin)
1 hlas pod pedálem, 0 po uvolnění; all sound off 0 hlasů, špička 0; 40 not při 8
hlasech = 8 hlasů; chyby STK 0. Časy renderu kolísají v Dockeru až 2× mezi běhy.

Opravy podle prvních běhů (stejný den):
- **zesílení:** špičky akordu 0,02–3,5 → zisk po nástrojích (`Programs[].Gain`);
- **ladění:** Saxophone −7 až −35 c, Flute +26 až +42 c, Stiff String, Sitar,
  Mandolin −5 až −40 c (roste s výškou = chyba zpoždění ve vzorcích) → korekce
  periody podle `fit_tuning.py`; Perc Flute +702 c (nosná STK ×1,5) → kvinta dolů;
- **hlasy po uvolnění:** Mandolin (STK `noteOff` nic nedělá) → tlumení strun;
  Tibetan Bowl → zeslabení 2 s po uvolnění;
- STK Brass nezní (viz nástroj níže) → vyřazen, Glass Harmonica (BandedWG se
  smyčcem) náběh přes 1 s a po uvolnění zní dál → nahrazena Tibetan Bowl (úder).

## 2026-12-08 09-10-00 stk_wav_test tuning – ladění A2–A5
- Stav: **NÁSTROJ** · Opakovat: ano · Prostředí: Docker · Klíče: STK, LADĚNÍ, DIAGNOSTIKA

Diagnostický režim host testu: pro každý nástroj A2, A3, A4, A5 – odchylka
(±300 centů), špička jedné noty, hlasy 1 s / 3 s po uvolnění. Použit k měření
ladění pro `fit_tuning.py` a ke kontrole korekce.

```powershell
docker run --rm -v mt32pi-work:/work -v "D:\Sources\CPP\ACRSynth:/src:ro" -v "D:\Sources\CPP\ACRSynth\out:/out" mt32pi-build sh /src/tests/stk/build_stk_test.sh tuning
```

Po korekci: Clarinet, ModalBar, FM nástroje, Moog 0 až ±3 c ve všech oktávách;
Saxophone 0 až −7 c, Flute +5 / −6 / −2 / +19 c, Mandolin +9 / +17 c v A3 / A5
(dvě rozladěné struny), Blow Bottle +33 c v A3 (Helmholtzův rezonátor). Flute A2
(pod rozsahem flétny) doznívá pomalu, hlas se uvolní až po 3 s.

## 2026-12-08 09-15-00 fit_tuning.py – korekce ladění
- Stav: **NÁSTROJ** · Opakovat: ne · Prostředí: Win · Klíče: STK, LADĚNÍ, PYTHON

Z centů naměřených v A2–A5 bez korekce spočítá lineární model periody
(`efektivní = scale × zadaná + offset`) metodou nejmenších čtverců → hodnoty
`PeriodScale` / `PeriodOffset` v `Programs[]` (`stkcore.cpp`).

```powershell
C:\ProgramData\anaconda3\python.exe tests\stk\fit_tuning.py
```

## 2026-12-08 09-05-00 stk_explore – Brass, BandedWG, Flute, PercFlut
- Stav: **NÁSTROJ** · Opakovat: ne · Prostředí: Docker · Klíče: STK, BRASS, BANDEDWG, DIAGNOSTIKA

`tests/stk/stk_explore.cpp` hraje třídy STK přímo (bez `CStkCore`):

```powershell
docker run --rm -v mt32pi-work:/work -v "D:\Sources\CPP\ACRSynth:/src:ro" -v "D:\Sources\CPP\ACRSynth\out:/out" mt32pi-build sh /src/tests/stk/build_stk_test.sh explore
```

- **Brass:** A2–D#4 při amplitudě 0,3–0,9 i napětí rtů (CC 2) 40–88 ticho (špička
  0,00), A4–A5 skáče o 50–600 centů → vyřazen.
- **BandedWG A4:** úder preset 0/1/2/3 špička 0,03 / 0,07 / 0,04 / 0,12, smyčec
  (CC 2 = 32–64) náběh > 1 s (0,002 v 1. s) a po `noteOff` zní dál (0,37–0,41) →
  Tibetan Bowl (preset 3, úder).
- **Flute A2:** po `noteOff` 0,35 → 0,0007 za 3 s (rezonance trubice pod rozsahem).
- **PercFlut A4:** nejsilnější složka +702 centů (kvinta).

## 2026-12-08 09-40-00 build kernelu a Windows verze se STK
- Stav: **OK** · Opakovat: ano · Prostředí: Docker, Win · Klíče: STK, BUILD, KERNEL, WINDOWS, SELFTEST

`docker/build_hammond.sh` (pi3-64, JV880=1, `-Werror`, 0 varování): `kernel8.img`
2 562 771 B gzip (4 086 496 B nekomprimovaně; text + data + BSS 4,55 MB, limit
8 MB), o 542 KB víc než s ePiano (STK + `<iostream>` / `<sstream>`). První build
selhal: `M_SQRT1_2` (newlib + `-std=c++14`) → `include/stkcompat/stk_prefix.h`,
`std::fmax` chybí → vlastní porovnání. Zkopírováno do `out/sdcard/kernel8.img`.

Windows (`win/build_win.sh`, `ACRSynth.exe --selftest`): STK špička 0,306,
5,9 ms CPU / 1 s (akord 4 not); tlačítkem 2 všech 20 nástrojů a návrat na první
(0,33–0,81). Smyčka selftestu přes enginy zvětšena z 12 na 16 (STK je 12. engine).

## Neověřeno
- Běh na Pi 3: zvuk, **zátěž CPU** (log „Render load …“ každých 10 s hry; odhad
  podle PC 15–45 % jádra při 8 hlasech FM), start kernelu se statickými objekty
  `<iostream>` / `std::ostringstream` STK, LCD, tlačítko 2. Na desku jen po dotazu.
- Poslech nástrojů a CC 70–73 (nastaveno podle měření, ne podle sluchu).
- Ráz při změně programu (nové hlasy se alokují pod zámkem syntezátoru).
