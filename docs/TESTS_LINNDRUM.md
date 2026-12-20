# TESTS – LinnDrum (Linn LM-2, obvody z MAME)

Vzorkové EPROM LinnDrum nejsou volně šiřitelné: nejsou v gitu, v `sdcard/` ani
v `out\sdcard\`. Test bez EPROM používá syntetické vzorky (sinus) sestavené
v paměti; s EPROM v `archive\roms\linndrum\` (jména souborů z MAME, viz
`sdcard/linndrum/README.txt`) se automaticky spustí i část 3. Složka EPROM se
mountuje **jen pro čtení**.

<!-- INDEX:START -->
<!-- INDEX:END -->

## 2026-12-20 12-40-00 linndrum_wav_test – obvody LinnDrum a MIDI vrstva
- Stav: **ČÁSTEČNĚ** · Opakovat: ano · Prostředí: Docker · Klíče: LINNDRUM, MAME, DAC76, ZÁTĚŽ

Překládá `linndrumaudio.cpp` a `linndrumcore.cpp` (`-Wall -Wextra -Werror`) a
`tests/linndrum/linndrum_wav_test.cpp` nativním g++ v kontejneru
`mt32pi-build`. Výstup do `out/linndrum/` (`linndrum_synthetic.wav`, s EPROM
`linndrum_roms.wav`, log `linndrum_test.log`). Návratový kód 0 = OK.

```powershell
powershell -ExecutionPolicy Bypass -File tests\linndrum\run_linndrum_test.ps1
powershell -ExecutionPolicy Bypass -File tests\linndrum\run_linndrum_test.ps1 D:\cesta\ke\slozce\EPROM
```

Části testu:
1. **DAC-76:** 0x00/0x80 = 0, 0xFF/0x7F = ±1, symetrie znaménka, monotonie,
   poměr kroku akordu 7 / 0 = 128.
2. **Syntetické EPROM** (sinus, perioda 32 vzorků): kmitočty taktů jader;
   výška = takt/32 (ride, snare, 5 tomů/kong); knob SNARE 127 = 80 kHz, trimr
   mux 0 = 7 812 Hz; konec vzorku (zvon 4096 vzorků, crash 32 768), opakovaný
   úder; dělič hlasitosti 0,255; 3 úrovně virblu; hi-hat (zavřený krátký,
   HIHAT DECAY prodlouží, zavřený dusí otevřený); kity a panorama; táhla
   CC 110–117 a master CC 118; kanál 10 / omni; VCF basu (otevřený při úderu,
   pak se zavře); bez NaN; špička a zátěž všech 10 jader.
3. **EPROM** (jen s `/roms`): načtení podle jmen z MAME, kontrola CRC32,
   všech 23 zvuků za sebou → `linndrum_roms.wav`.

| Část | Výsledek 2026-12-20 |
|---|---|
| 1 DAC-76 | OK |
| 2 takty | mux 24 836 Hz, snare 23 286 Hz, tomy 47 392 / 40 827 / 34 261 Hz, kongy 42 140 / 34 261 Hz |
| 2 výšky | OK – ride 776,14 Hz (takt/32 = 776,11), snare 727,52 Hz (727,69), tomy do 0,2 % |
| 2 hlasitosti | OK – dělič 0,255; virbl 0,084 < 0,294 < 0,366; hi-hat po 200 ms zavřený 0,0035 / otevřený 0,0886 |
| 2 VCF basu | OK – úder 0,188, pak 0,0120 |
| 2 zátěž | všech 10 jader naplno 2,14 % jádra PC (48 kHz) → odhad Pi 3 15–30 %; špička 1,262 (limiter enginu) |
| 3 EPROM | **neověřeno** – EPROM nejsou k dispozici |

Poučení: kontrolu ztlumení táhlem je nutné měřit RMS v okně po doznění
předchozího zvuku (výstupní propust a DC blok drží zbytek signálu), ne
špičkou od začátku.

## 2026-12-20 12-45-00 controllermap_test – profil LinnDrum
- Stav: **OK** · Opakovat: ano · Prostředí: Docker · Klíče: LINNDRUM, CC, CONTROLLERMAP, INFOSCREEN

`tests/infoscreen/controllermap_test.cpp`: profil 47 LinnDrum – K1 → CC 102,
K8 → CC 109 (kanál zůstává), F1 → CC 110, F9 → CC 118; static_assert počtu
profilů podle `TSynth` (48) prošel. Příkaz v hlavičce
`tests/infoscreen/build_infoscreen_test.sh`.

## 2026-12-20 12-50-00 check_aarch64 – překlad pro kernel Pi
- Stav: **OK** · Opakovat: ano · Prostředí: Docker · Klíče: LINNDRUM, AARCH64, KERNEL, BUILD

`tests/linndrum/check_aarch64.sh`: přeloží `linndrumaudio.cpp`,
`linndrumcore.cpp` a `linndrumsynth.cpp` překladačem `aarch64-none-elf` se
stejnými přepínači jako kernel (`-std=c++14`, newlib, `-ffreestanding`) a
`-Wall -Wextra -Werror`. Výsledek: bez varování, kód 19,4 kB. Příkaz
v hlavičce skriptu.

## 2026-12-20 12-55-00 buildy Windows a Pi s enginem LinnDrum
- Stav: **ČÁSTEČNĚ** · Opakovat: ne · Prostředí: Docker · Klíče: LINNDRUM, BUILD, WIN, KERNEL

Windows (`win/build_win.sh`, obraz `mt32pi-win`): OK, archiv
`out\builds\ACRSynth 2026-12-20 11-28.exe` (14,1 MB, řetězec „Missing
LinnDrum ROMs“ v exe). Pi (`docker/build_hammond.sh`): OK, `kernel8.img`
6,49 MB, kernel end 0x01029768 (limit 0x1880000). Exe ani deska se
nespouštěly (GUI v podsession ne) – menu, hláška bez EPROM a zvuk neověřené.
