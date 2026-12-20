# TESTS – DMX (Oberheim DMX, obvody z MAME)

Vzorkové EPROM DMX nejsou volně šiřitelné: nejsou v gitu, v `sdcard/` ani
v `out\sdcard\`. Test bez EPROM používá syntetické vzorky (sinus) sestavené
v paměti; s EPROM v `archive\roms\dmx\` (jména souborů z MAME, viz
`sdcard/dmx/README.txt`) se automaticky spustí i část 3. Složka EPROM se
mountuje **jen pro čtení**.

<!-- INDEX:START -->
<!-- INDEX:END -->

## 2026-12-20 14-30-00 dmx_wav_test – obvody DMX a MIDI vrstva
- Stav: **ČÁSTEČNĚ** · Opakovat: ano · Prostředí: Docker · Klíče: DMX, MAME, DAC76, ZÁTĚŽ

Překládá `dmxaudio.cpp`, `dmxcore.cpp` a sdílené `linndrumaudio.cpp`,
`linndrumcore.cpp` (`-Wall -Wextra -Werror`) a `tests/dmx/dmx_wav_test.cpp`
nativním g++ v kontejneru `mt32pi-build`. Výstup do `out/dmx/`
(`dmx_synthetic.wav`, s EPROM `dmx_roms.wav`). Návratový kód 0 = OK.

```powershell
powershell -ExecutionPolicy Bypass -File tests\dmx\run_dmx_test.ps1
powershell -ExecutionPolicy Bypass -File tests\dmx\run_dmx_test.ps1 D:\cesta\ke\slozce\EPROM
```

Části testu:
1. **Obvody (MAME):** takt 555 proti ručnímu výpočtu, C2 virblu / perkusí 2,
   výšky tomů podle režimu, Iref (max 602,4 µA, pořadí režimů, hi-hat 1 = 2),
   časové konstanty doznění, přenos filtrů (1 kHz ≈ 1; 8 / 16 / 22 kHz proti
   hodnotám bilineárních biquadů MAME).
2. **Syntetické EPROM** (sinus, perioda 32 vzorků; perkuse a činel mají ve
   druhé polovině periodu 16): výška = takt/32 (bas, virbl, 6 tomů), trimr
   PITCH ADJ. virblu 127, trimr činelu nemění jiné karty; délka vzorku (virbl
   4096 kroků, tamburína půl EPROM, crash 16 KB), poloviny EPROM (rimshot /
   tamb, crash / ride), opakovaný úder; 3 úrovně virblu v poměru Iref; doznění
   basu (tau 27,4 ms), hi-hat zavřený / accent / otevřený a utnutí otevřeného;
   kit 0 mono, kit 1 stereo (poměry `MIX_RESISTORS` 20k/8,2k a 100k/6,8k),
   táhlo CC 112, master CC 118; kanál 10 / omni; kit DMX keys a GM mapa; bez
   NaN, špička jednoho hlasu a všech 8 karet, zátěž, ticho po doznění.
3. **EPROM** (jen s `/roms`): načtení podle jmen z MAME, CRC32, všech 24 zvuků
   za sebou → `dmx_roms.wav`.

| Část | Výsledek 2026-12-20 |
|---|---|
| 1 takty | 27 179 Hz (ruční výpočet 27 179), virbl 40 769, perkuse 2 19 083; tomy 36 846 / 31 332 / 27 179 Hz |
| 1 Iref, doznění | OK – bas 118,9 / 251,6 / 602,4 µA; tau bas 9,1 / 11,1 / 27,4 ms, hi-hat 12,7 ms, tomy 56,4 ms |
| 1 filtry | low 8 kHz 0,644, 16 kHz 0,000; high 8 kHz 0,512, 16 kHz 0,109, 22 kHz 0,000 (analog 0,93 / 0,01 a 0,76 / 0,70 – viz TODO) |
| 2 výšky | OK – bas 849,3 Hz (takt/32 849,3), virbl 1273,7 (1274,0), tomy do 0,02 % |
| 2 délky, poloviny | OK – virbl 0,1007 s, tamburína 0,0757 s, crash 0,603 s; rimshot 849 / tamb 1698 Hz |
| 2 hlasitosti | OK – virbl 0,060 < 0,178 < 0,323, poměr 1/3 0,185 = Iref; bas 3 za 35 ms 0,277 (exp 0,279); hi-hat po 40 ms 0,0097 / 0,156 / 0,322 |
| 2 stereo | OK – hi-hat P/L 2,44, virbl L/P 2,44, malé tomy L/P 14,7 |
| 2 špička | jeden hlas 0,794; všech 8 karet sinusem ve fázi 3,148 (limiter enginu) |
| 2 zátěž | všech 8 karet 1,98 % jádra PC (i5-3570, 48 kHz) → odhad Pi 3 15–30 % |
| 3 EPROM | **neověřeno** – EPROM nejsou k dispozici |

Poučení: (1) při kontrole panoramatu a utnutí hi-hatu zastavit předchozí
zvuky (`AllSoundOff`), jinak se míchají; zavřený hi-hat s velocity ≥ 96 je
Accent (delší doznění). (2) Zátěž zprvu 5,1–5,6 % – denormály v biquadech
nečinných karet (s FTZ 2,75 %); po přeskočení ustálených biquadů 1,98 %.

## 2026-12-20 14-35-00 diagnostika denormálů a filtrů DMX
- Stav: **DIAGNOSTIKA** · Opakovat: ne · Prostředí: Docker · Klíče: DMX, ZÁTĚŽ, DENORMÁLY, FILTRY

Jednorázové nástroje ve scratchpadu (nepoužité v kódu, výsledky výše):
gprof (`-pg`) ukázal 87 % času v `CDmxAudio::Render`; přepnutí FTZ/DAZ
(`_mm_setcsr(... | 0x8040)`) snížilo zátěž z 5,65 % na 2,75 %; počítadlo
`fpclassify(FP_SUBNORMAL)` stavů karet našlo denormály v `Filter[0..2].z1`
virblu, malých tomů a perkusí (po konci vzorku, než doběhne C10 s tau
~100 ms). Po opravě nula denormálů. Stejná zkouška FTZ u LinnDrumu: 4,30 % →
3,38 % (návrh v `TODO_DMX.md`, LinnDrum se neměnil).

Přenos analogové kaskády Sallen-Key proti bilineárním biquadům při 48 kHz
(Python, `C:\ProgramData\anaconda3\python.exe -I`):

```python
import cmath, math
def sk(r1,r2,c1,c2,f):            # analogový obvod, zisk 1
    s = 2j*math.pi*f
    return 1/(s*s*r1*r2*c1*c2 + s*c2*(r1+r2) + 1)
def dig(r1,r2,c1,c2,f,fs=48000):  # bilineární s předzkreslením na fc (MAME)
    rt = math.sqrt(r1*r2*c1*c2); fc = 1/(2*math.pi*rt); q = rt/(r1*c2+r2*c2)
    K = math.tan(math.pi*fc/fs); n = 1/(1+K/q+K*K)
    z = cmath.exp(-2j*math.pi*f/fs)
    return K*K*n*(1+2*z+z*z)/(1+2*(K*K-1)*n*z+(1-K/q+K*K)*n*z*z)
LOW  = [(6.8e3,6.2e3,10e-9,4.7e-9),(9.1e3,9.1e3,10e-9,560e-12),(5.1e3,5.1e3,47e-9,200e-12)]
HIGH = [(4.7e3,4.7e3,10e-9,4.7e-9),(5.6e3,5.6e3,10e-9,560e-12),(3.3e3,3.3e3,47e-9,200e-12)]
for st in (LOW, HIGH):
    for h in (sk, dig):
        print([round(abs(math.prod(h(*p,f) for p in st)),3) for f in (1000,8000,16000,22000)])
```

Výsledek: low analog 1,028 / 0,926 / 0,009 / 0,001, digitálně 1,023 /
0,644 / 0,000 / 0,000; high analog 1,012 / 0,764 / 0,697 / 0,021, digitálně
1,007 / 0,512 / 0,109 / 0,000.

## 2026-12-20 14-40-00 controllermap_test – profil DMX
- Stav: **OK** · Opakovat: ano · Prostředí: Docker · Klíče: DMX, CC, CONTROLLERMAP, INFOSCREEN

`tests/infoscreen/controllermap_test.cpp`: profil 48 DMX – K1 → CC 102,
K8 → CC 109, F1 → CC 110, F9 → CC 118; static_assert počtu profilů podle
`TSynth` (49) prošel. Příkaz v hlavičce `tests/infoscreen/build_infoscreen_test.sh`.

## 2026-12-20 14-45-00 check_aarch64 – překlad DMX pro kernel Pi
- Stav: **OK** · Opakovat: ano · Prostředí: Docker · Klíče: DMX, AARCH64, KERNEL, BUILD

`tests/dmx/check_aarch64.sh`: přeloží `dmxaudio.cpp`, `dmxcore.cpp` a
`dmxsynth.cpp` překladačem `aarch64-none-elf` se stejnými přepínači jako
kernel (`-std=c++14`, newlib, `-ffreestanding`) a `-Wall -Wextra -Werror`.
Výsledek: bez varování, kód 16,2 kB. Příkaz v hlavičce skriptu.

## 2026-12-20 14-50-00 regrese LinnDrum po přidání DMX
- Stav: **OK** · Opakovat: ano · Prostředí: Docker · Klíče: LINNDRUM, DMX, REGRESE

`tests\linndrum\run_linndrum_test.ps1` a `tests/linndrum/check_aarch64.sh`
po přidání DMX (sdílí `DecodeDac` a `CRC32`): ALL OK, aarch64 OK. Zátěž
LinnDrumu v tomto běhu 4,98 % jádra PC (v deníku LinnDrumu 2,14 % – kolísání
mezi běhy Dockeru a denormály, viz diagnostika výše).

## 2026-12-20 14-55-00 buildy Windows a Pi s enginem DMX
- Stav: **ČÁSTEČNĚ** · Opakovat: ne · Prostředí: Docker · Klíče: DMX, BUILD, WIN, KERNEL

Windows (`win/build_win.sh`, obraz `mt32pi-win`): OK, archiv
`out\builds\ACRSynth 2026-12-20 12-56.exe` (14,1 MB, řetězce „Missing DMX
ROMs“ i „Missing LinnDrum ROMs“ v exe; linkování trvalo ~40 min kvůli
souběžným buildům jiných sessions). Pi (`docker/build_hammond.sh`): OK,
`kernel8.img` 6,50 MB (s LinnDrumem 6,49 MB), kernel end 0x0102cba8 (limit
0x1880000). Exe ani deska se nespouštěly (GUI v podsession ne) – menu,
hláška bez EPROM a zvuk neověřené. `out\sdcard\` se neaktualizoval (připraví
hlavní session před testem na desce; `sdcard/dmx/README.txt` patří do
`out\sdcard\dmx\`).
