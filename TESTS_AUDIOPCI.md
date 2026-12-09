# TESTS – AudioPCI (banky ECW ovladače Ensoniq AudioPCI / Creative SB PCI64 / SB128)

Banky uživatele: `out\win\audiopci\eapci2m.ecw`, `Eapci4m.ecw`, `eapci8m.ecw`
(originály `archive\banks\audiopci\`), mimo git, nikdy do `out\sdcard\` ani
`sdcard\`. Do testů se mountují **jen pro čtení**.

<!-- INDEX:START -->
<!-- INDEX:END -->

## 2026-12-09 19-45-00 ecw_dump.py – výpis struktur banky ECW
- Stav: **NÁSTROJ** · Opakovat: ano · Prostředí: Win · Klíče: AUDIOPCI, ECW, PARSER, PYTHON

`tests/audiopci/ecw_dump.py <banka.ecw> [header|banks|inst N M|patch N M|samples|sets|stats]`
vypíše hlavičku, mapy bank / bicích sad, nástroje, patche (s prvním vzorkem),
hlavičky vzorků, názvy sad vzorků a statistiku bajtů patchů. Podle specifikace
`archive/src/ecw2sfz/trunk/ecw.txt`. Použito k ověření rozložení (patch: pole 1 na
0x0B, obálky na 0x1B / 0x2A / 0x39; vzorky: pozice v 1/16 vzorku, fine tune bez
znaménka; pole 1 = 0xFFFF v bankách 2M / 4M = patch bez vzorku).

```powershell
C:\ProgramData\anaconda3\python.exe -I tests\audiopci\ecw_dump.py out\win\audiopci\eapci8m.ecw stats
```

## 2026-12-09 19-50-00 ecw_pitch.py / ecw_tune.py – kořenová nota a ladění
- Stav: **NÁSTROJ** · Opakovat: ano · Prostředí: Win · Klíče: AUDIOPCI, ECW, LADĚNÍ, PYTHON

`ecw_pitch.py <banka>` změří periodu smyčky každého vzorku (autokorelace)
a spočte K = nota@44,1 kHz + (coarse − 128) + fine/256; `ecw_tune.py <banka> [nota]`
totéž pro vzorek, který program GM (mapa 0) zahraje na notě 69, s laděním vrstvy
nástroje. Výsledek (použit v `audiopcicore.cpp`, `RootConstant`):

| Banka | programů | medián K + coarse + fine/256 vrstvy | směr. odchylka |
|---|---|---|---|
| eapci2m | 77 / 104 v ±0,15 | 134,82 | 0,064 |
| Eapci4m | 81 / 102 | 134,78 | 0,074 |
| eapci8m | 80 / 103 | 134,80 | 0,066 |

Zbytek mimo ±0,15 = oktávové chyby autokorelace (vrstvy +12) a nepravidelné
zvuky (efekty). Zjištěno: fine tune vzorku je **bez znaménka** (se znaménkem
vycházely dvě skupiny vzdálené o 1 půltón), ladění vrstvy nástroje se znaménkem;
bicí vzorky s „root“ 74,81 hrají na notě 60 přesně 1:1.

```powershell
C:\ProgramData\anaconda3\python.exe -I tests\audiopci\ecw_tune.py out\win\audiopci\eapci8m.ecw 69
```

## 2026-12-09 19-55-00 ecw_env.py – obálky a vibrato programů
- Stav: **NÁSTROJ** · Opakovat: ano · Prostředí: Win · Klíče: AUDIOPCI, ECW, OBÁLKA, PYTHON

`ecw_env.py <banka> [program…]` vypíše obálku amplitudy, výšky a wavetable a vibrato
patchů programů GM. Podle charakteru nástrojů (hi-hat, činely, piano, varhany,
smyčce, pady) odhadnuty jednotky v `audiopcicore.cpp`: úroveň 0,75 dB / krok, čas
12 ms·2^(t/8). Odhad, viz `TODO_AUDIOPCI.md`.

## 2026-12-09 20-05-00 audiopci_test – parser ECW a GM přehrávač (syntetická + skutečné banky)
- Stav: **OK** · Opakovat: ano · Prostředí: Docker · Klíče: AUDIOPCI, ECW, LADĚNÍ, ZÁTĚŽ, BICÍ

Překládá `src/synth/audiopci/ecwbank.cpp`, `audiopcicore.cpp` a test
(`-Wall -Wextra -Werror`) nativním g++ v kontejneru `mt32pi-build`. Banky
z `/roms` jen čte; ukázky zapisuje do `out/audiopci/<banka>.wav`. Návratový kód
0 = vše OK, 1 = chyba, 2 = bez bank (proběhla jen syntetická banka).

```powershell
docker run --rm -v "D:\Sources\CPP\ACRSynth:/src:ro" -v "D:\Sources\CPP\ACRSynth\out:/out" -v "D:\Sources\CPP\ACRSynth\out\win\audiopci:/roms:ro" mt32pi-build sh /src/tests/audiopci/build_audiopci_test.sh
```

Části testu:
1. **Syntetická banka** (generovaná v testu: sinus 441 Hz, smyčka 1 perioda, oblast
   vzorků na lichém offsetu): parser, zarovnání int16, A4 = 440 Hz, pitch bend +2,
   smyčka po 1 s zní, uvolnění, exkluzivní skupina (hi-hat), bicí bez uvolnění
   doznějí, max. 32 hlasů, krátký soubor odmítnut.
2. **Skutečné banky** (každý `*.ecw` v `/roms`): parser, všech 128 programů na notě 60
   zní, výška A4 deseti programů (±20 centů, modulo oktáva), bicí sada noty 35–81,
   zavřený hi-hat dozní do 1 s, String Ens. 1 drží 5 s a po uvolnění dozní, zátěž
   32 hlasů (2 nástroje, 4 s), ukázka (akordy 8 programů, bicí + bas) do WAV.

| Část | Výsledek 2026-12-09 |
|---|---|
| 1 syntetická | OK – A4 439,85 Hz (−0,6 centu), bend 493,82 Hz |
| 2 eapci2m | OK – 128/128 programů, bicí 47/47, A4 −2…+13 centů (Church Organ o oktávu níž = rejstřík 16'), 32 hlasů 9,3 ms CPU / 1 s |
| 2 Eapci4m | OK – 128/128, bicí 47/47, A4 −2…+10 centů (Church Organ 16'), 11,9 ms / 1 s |
| 2 eapci8m | OK – 128/128, bicí 47/47, A4 −2…+13 centů (Acoustic Grand +9,7, Saw Lead +12,7), 10,6 ms / 1 s |

Ukázky `out/audiopci/eapci2m.wav`, `Eapci4m.wav`, `eapci8m.wav` (špička před
rezervou 1,2–1,4, s rezervou obalu 0,5 pod 0,75). Poslechem zatím neověřeno.

## 2026-12-09 20-10-00 controllermap_test – profil AudioPCI
- Stav: **OK** · Opakovat: ano · Prostředí: Docker · Klíče: AUDIOPCI, CC, CONTROLLERMAP, INFOSCREEN

`tests/infoscreen/build_infoscreen_test.sh` (viz `TESTS_ACRSynth.md`): profil 25
AudioPCI – knob 1 → CC 1, táhlo 9 → hlasitost kanálu 10; `static_assert` na počet
profilů podle `TSynth::AudioPCI`; výpis tabulky obsahuje řádek AudioPCI. Výsledek OK.

## 2026-12-09 20-15-00 selftest ACRSynth.exe – AudioPCI se třemi bankami
- Stav: **OK** · Opakovat: ano · Prostředí: Win · Klíče: AUDIOPCI, SELFTEST, WIN, ECW

`out\win\ACRSynth.exe --selftest` (build `win/build_win.sh` v `mt32pi-win`) s bankami
v `out\win\audiopci\`. Report: `24 AudioPCI peak 0.475 OK, render 3.9 ms per 1 s of
audio`, varianty 3 (eapci2m / Eapci4m / eapci8m, špička 0,34–0,53, všechny OK),
presety 1–64 všechny OK (špička 0,4–0,95 s akordem + virblem na kanálu 10).
Ostatní enginy beze změny proti předchozímu běhu (MT-32 bez ROM ticho, SoundScape
bez ROM `skipped`, dřívější tichá místa DX7 / OB-Xd). Neověřeno: poslech, Pi 3.
