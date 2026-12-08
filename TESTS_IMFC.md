# TESTS – IMFC (IBM Music Feature Card, Yamaha FB-01)

<!-- INDEX:START -->
<!-- INDEX:END -->

## 2026-12-08 20-25-00 imfc_wav_test – firmware karty + YM2164 na PC
- Stav: **OK** · Opakovat: ano · Prostředí: Docker · Klíče: IMFC, FB01, YM2164, LADĚNÍ, POLYFONIE, WAV

Spouští `src/synth/imfc/imfcfirmware.cpp` (port firmwaru z DOSBox Staging,
`imfc_rom.c` z klonu), `imfccore.cpp` a `ymfm_opm.cpp` nativním g++ v kontejneru
`mt32pi-build` (`-Wall -Wextra`, firmware `-w`). Skript si DOSBox Staging
(`ff10a11`, jen soubory IMFC) naklonuje do `/work/hammond/external`, pokud chybí.
Zapisuje `out/imfc_test.wav` (64 s: prvních 8 hlasů každé banky ROM jako akord,
pak 8 nástrojů konfigurace mono 8). Návratový kód 1 při chybě.

```powershell
docker run --rm -v mt32pi-work:/work -v "D:\Sources\CPP\ACRSynth:/src:ro" -v "D:\Sources\CPP\ACRSynth\out:/out" mt32pi-build sh /src/tests/imfc/build_imfc_test.sh
```

| Část | Výsledek |
|---|---|
| názvy | konfigurace 0–15 `user  1` … `user 16`, 16 `single`, 17 `mono 8`, 18 `dual`, 19 `split`; banky `user 1`, `user 2`, `rom1`–`rom5`; po zapnutí single, nástroj 1 = 8 not, kanál 1, rom1 hlas 6 (Piano) |
| ladění (SineWav, Goertzel) | A4 −0,5 centu (i po zapnutí bez pitch bendu); noty 33 / 45 / 57 / 81 / 93: −1,4 / −0,5 / −0,5 / −0,5 / −0,5 |
| pitch bend (Flute, rozsah 2 z hlasu) | +8191 → +194,7 centu, −8192 → −202,4 (vibrato hlasu); SineWav (rozsah 0) beze změny |
| akord 8 not v127 na všech 240 hlasech ROM | špička max 0,76–0,81 (podle stavu LFO; rom2 HardTin / rom3 Pizzic2), průměr 0,37, min 0,018 (rom5 Ghostie) |
| po uvolnění | 3 s po uvolnění 9 hlasů nad 0,01 (zvony, efekty s dlouhým release / LFO), max 0,19; all sound off ticho do 50 ms u všech |
| tiché hlasy | rom5 Wave 0,007 za 6,5 s; rom5 Helicop roste pomalu (0,55 za 6,5 s); rom1 Mars to v prvním běhu 0,000 (stav LFO), v dalších zní |
| polyfonie single | 12 držených not → 8 hlasů (kradení), po uvolnění 0 |
| sustain | nota držená pedálem, po uvolnění pedálu 0 hlasů |
| program change 16 | nástroj 1 → rom1 hlas 17 (Piccolo) |
| SysEx `F0 43 75 00 10 22 11 F7` | konfigurace 17 (mono 8): nástroje 1–8 na kanálech 1–8, po 1 notě, hlasy Brass … EGrand; 8 kanálů = 8 hlasů |
| dual / split | jedna klávesa = 2 hlasy (obě vrstvy); C3 + C5 = 2 hlasy (obě poloviny) |
| mono (CC 126) | A3 → A4 bez portamenta: −0,5 centu, 1 hlas |
| portamento (CC 65 = 127, CC 5 = 90) | A3 → A4: po 50–150 ms −968 centů, po 2,4 s −0,5 (časovač A → přerušení firmwaru) |
| zátěž | 8 hlasů 35–62 ms CPU na 1 s zvuku (Docker na Windows, kolísá) |

Opravy podle prvních běhů:
- ymfm `ym2151::generate()` ořezával součet 8 kanálů na 16 bitů (špičky 1,000
  u 70 hlasů) → `GenerateUnclipped` bez ořezu, měřítko 0,37/32768 (max 2,19 → 0,8);
- pitch bend se neprojevil – převod v portu DOSBoxu byl chybný (viz
  `ACRSynth_internals.md`), střed MSB/LSB prohozený; test ukázal i to, že
  rozsah bere single z dat hlasu (SineWav 0, Flute 2);
- portamento a mono se zprvu nedaly ověřit: výběr hlasu (`SetInstrumentVoice`)
  vrací nástroj do výchozího stavu, CC se musí poslat až po něm.

## 2026-12-08 20-25-00 port_firmware.py – první řez portu firmwaru
- Stav: **NÁSTROJ** · Opakovat: ne · Prostředí: Win · Klíče: IMFC, FIRMWARE, DOSBOX, PORT

`tests/imfc/port_firmware.py <dosbox-staging>/src/hardware/audio/imfc.cpp out.cpp`
vyřízne z originálu (řádky podle `ff10a11`) typy firmwaru a třídu
`MusicFeatureCard`, vynechá emulaci hardwaru a odstraní zámky SDL. Z výstupu
vznikl `src/synth/imfc/imfcfirmware.cpp`, další úpravy jsou ruční (komentáře
`ACRSynth`). Slouží k dohledání původu, znovu se nespouští.

## 2026-12-08 20-25-00 Windows build a selftest s IMFC
- Stav: **OK** · Opakovat: ano · Prostředí: Docker, Win · Klíče: IMFC, WINDOWS, SELFTEST, VARIANTY, PRESETY

```powershell
docker run --rm -v mt32pi-work:/work -v "D:\Sources\CPP\ACRSynth:/src:ro" -v "D:\Sources\CPP\ACRSynth\out:/out" mt32pi-win sh /src/win/build_win.sh
```

```powershell
$p = Start-Process D:\Sources\CPP\ACRSynth\out\win\ACRSynth.exe -ArgumentList "--selftest" -WorkingDirectory D:\Sources\CPP\ACRSynth\out\win -PassThru; $p.WaitForExit()
```

`ACRSynth.exe` 5 959 168 B. `out\win\selftest\report.txt`:
`15 IMFC peak 0.107 OK, render 22.6 ms per 1 s of audio`; 7 variant (rom1–rom5,
user 1, user 2) a 48 presetů (hlasů) včetně návratu na první, akord 4 not v100
0,042–0,132, žádný tichý. OLED `15_IMFC_play.pbm`: `IMFC rom1` / `6 Piano`.
Selftest prošel 17 enginů (MT-32 bez ROM ticho, jako dřív).

Kontrola `-Werror` bez buildu kernelu: `imfcsynth.cpp`, `imfccore.cpp`,
`controllermap.cpp` hostitelským g++ s `-I win/shim -Wall -Wextra -Werror`
(našla `-Wformat-truncation` v `snprintf`, opraveno), `imfccore.cpp` i
`aarch64-none-elf-g++` s `-Werror`. **Kernel přeložen nebyl** (zákaz buildů
pro Pi).

## Neověřeno
- Build kernelu (`docker/build_hammond.sh`) a běh na Pi 3 (zvuk, OLED, zátěž
  na A53) – buildy pro Pi jsou do odvolání zakázané.
- Poslech hlasů proti skutečné kartě / FB-01 a hra Sierra (přes MIDI z DOSBoxu
  s `mididevice` a SysEx konfigurací hry).
- Bankové SysEx (data paket 6,3 kB) – na Pi se nevejdou do bufferu 4 104 B.
