# TESTS – MIDIverb (Alesis MIDIverb z MAME, engine 55)

ROM mikrokódu (Alesis) nejsou v gitu ani v `out\sdcard\`. Test s ROM čte složku
`archive\roms\midiverb\` (nebo zadanou) **jen pro čtení**; bez ní běží jen
části se syntetickým mikrokódem, který si test sestaví v paměti.

<!-- INDEX:START -->
<!-- INDEX:END -->

## 2026-12-20 12-30-00 midiverb_wav_test – DSP, jádro se zdrojem, zátěž, ROM
- Stav: **ČÁSTEČNĚ** · Opakovat: ano · Prostředí: Docker · Klíče: MIDIVERB, MAME, DSP, ZÁTĚŽ, ROM

Překládá `midiverbdsp.cpp` a `midiverbcore.cpp` (`-Wall -Wextra -Werror`) a
`tests/midiverb/midiverb_wav_test.cpp` nativním g++ v kontejneru
`mt32pi-build`. Výstup do `out/midiverb/` (WAV). Návratový kód 0 = OK.

```powershell
powershell -ExecutionPolicy Bypass -File tests\midiverb\run_midiverb_test.ps1
powershell -ExecutionPolicy Bypass -File tests\midiverb\run_midiverb_test.ps1 D:\Sources\CPP\ACRSynth\archive\roms\midiverb
```

Části testu:
1. **DSP přímo, syntetický mikrokód** (`TSynthProgram` kóduje operace o 2
   a posuny o 1 instrukci zpět jako pipeline MAME): vlevo zpoždění N = 2 000
   vzorků → impuls 2,4 V přesně na vzorku 2 010; vpravo echo
   y = (x + y[−M]) / 2, M = 12 000 → 1,199 / 0,599 / 0,299 V a mezi echy ticho;
   průchod −1 V → −1,000 V; ADC omezí 9 V na 4,8 V. **Náhodný mikrokód**
   (64 programů × 2 000 vzorků, náhodný vstup ±6 V): optimalizovaný
   `CMidiverbDSP::Step` = doslovná smyčka `sound_stream_update()` z MAME,
   0 rozdílů ze 128 000.
2. **Jádro při 48 kHz** (echo program): 4 zdroje × mix 0 / 0,5 / 1 – bez NaN,
   špička 0,09–0,70; u Pluck a Perc ocas po 1 s od uvolnění not: mix 0 = 0,
   roste s mixem (Pluck 0 / 0,00105 / 0,00210). Program change 1 → index 1,
   PC 99 ignorován, CC 106 = 127 → program 63. `midiverb_synthetic.wav`.
3. **Zátěž** 8 hlasů Pad + efekt, 10 s: **3,6 % jádra PC** (samotný efekt
   2,2 %) → odhad Pi 3 (×7–×14) 25–50 % / efekt 16–31 %.
4. **S ROM** (`mvobj_2-6-86.u51`, `midifex_7-17-86.u51`): impulsní odezva
   (klik 1 ms) všech 63 programů – první odraz, špička a pokles o 40 dB po
   10 ms, bez NaN, špička < 1; program 64 tichý; přetížení (CC 105 = 127,
   8 not) bez NaN; `midiverb_<sada>_rom.wav` (každý 4. program + akordy
   Pluck přes programy 1, 9, 17, 33, 49). **Zatím neběželo – ROM chybí.**

Výsledek 2026-12-20: části 1–3 **ALL OK**; část 4 čeká na ROM (proto
ČÁSTEČNĚ). Při prvním běhu test odhalil chybu: krok resampleru byl obráceně
(DSP běželo na 98 kHz, zátěž 15,7 %) – opraveno, viz `ACRSynth_internals.md`.

## 2026-12-20 12-40-00 check_aarch64 – překlad pro Pi (bez Pi buildu)
- Stav: **OK** · Opakovat: ano · Prostředí: Docker · Klíče: MIDIVERB, AARCH64, BUILD

`tests/midiverb/check_aarch64.sh`: přepínače kernelu Pi (aarch64-none-elf,
`-std=c++14`, newlib, `-Werror`) pro `midiverbdsp.cpp`, `midiverbcore.cpp`,
`midiverbsynth.cpp` a společné soubory s integrací `mt32pi.cpp`, `panel.cpp`,
`controllermap.cpp` (hlavičky ostatních enginů ze svazku `mt32pi-work`, jen
čtení). Celý Pi build se v podsession nespouští (sdílený svazek).

```powershell
docker run --rm -v mt32pi-work:/work:ro -v "D:\Sources\CPP\ACRSynth:/src:ro" mt32pi-build sh /src/tests/midiverb/check_aarch64.sh
```

Výsledek 2026-12-20: OK, engine 15,5 kB kódu.

## 2026-12-20 12-45-00 controllermap_test – profil knobů MIDIverb
- Stav: **OK** · Opakovat: ano · Prostředí: Docker · Klíče: MIDIVERB, CONTROLLERMAP, CC

`tests/infoscreen/build_infoscreen_test.sh` (spuštěno bez svazku
`mt32pi-work`): profil 55 MIDIverb (K1 CC 91 mix, K2 CC 106 program, K3–K6
CC 102–105, F1 CC 7, F2 CC 11), knob 1 → CC 91, knob 2 → CC 106 se stejným
kanálem, táhlo 2 → CC 11. Výsledek: OK.

## 2026-12-20 13-22-00 Windows build – ACRSynth.exe s MIDIverb
- Stav: **OK** · Opakovat: ano · Prostředí: Docker · Klíče: MIDIVERB, BUILD, WIN

`docker run --rm -e WIN_WORK=/work/win-midiverb -e WIN_OUT=/out/win-midiverb
-v mt32pi-work:/work -v "<worktree>:/src:ro" -v "D:\Sources\CPP\ACRSynth\out:/out"
mt32pi-win sh /src/win/build_win.sh` (vlastní složky, aby se nepřepsal hlavní
build). Výsledek: OK, `out\win-midiverb\ACRSynth.exe` 14 103 552 B, log
`out\win-midiverb-build.log`, archiv `out\builds\ACRSynth 2026-12-20 13-22.exe`.
GUI ani selftest se nespouštěly.