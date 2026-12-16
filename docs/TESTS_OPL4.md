# TESTS – OPL4 (Yamaha YMF278B + YRW801, přehrávač GM z 86Boxu)

ROM uživatele: `out\win\opl4\yrw801.rom` (2 MB), mimo git, nikdy do `out\sdcard\`
ani `sdcard\`. Do testů se mountuje **jen pro čtení**.

<!-- INDEX:START -->
<!-- INDEX:END -->

## 2026-12-09 12-00-00 opl4_wav_test – přehrávač a čip se syntetickou ROM
- Stav: **ČÁSTEČNĚ** · Opakovat: ano · Prostředí: Docker · Klíče: OPL4, 86BOX, YMFM, YRW801, ZÁTĚŽ

Překládá `src/synth/opl4/opl4emu_yrw801.c` (nezměněné tabulky 86Boxu `397e850f`,
`-w`), ymfm (`ymfm_opl`, `ymfm_pcm`, `ymfm_adpcm`, `-w`) a `opl4core.cpp`
(`-Wall -Wextra -Werror`) nativním g++ v kontejneru `mt32pi-build`; 86Box stáhne
`docker/fetch_86box.sh` do `/work/hammond/external`. Zapisuje `out/opl4_demo.wav`
(jen s ROM). Návratový kód 0 = vše OK, 1 = chyba, 2 = bez ROM (proběhly jen
kontroly se syntetickou ROM).

```powershell
docker run --rm -v mt32pi-work:/work -v "D:\Sources\CPP\ACRSynth:/src:ro" -v "D:\Sources\CPP\ACRSynth\out:/out" -v "D:\Sources\CPP\ACRSynth\out\win\opl4:/roms:ro" mt32pi-build sh /src/tests/opl4/build_opl4_test.sh
```

Části testu:
1. **Bez ROM:** `Start()` vrátí false bez ROM a s 1 MB ROM.
2. **Syntetická ROM** (v testu: 384 hlaviček tónů → smyčka sinu 64 vzorků, 8 bitů,
   žádná autorská data): ticho na začátku, nota zní, pitch bend +2 půltóny (poměr
   kmitočtů autokorelací), note off → ticho do 2 s, bicí na kanálu 10, všech 128
   programů a klávesy bicích 27–87, max. 24 hlasů, AllSoundOff, CC 7 = 0,
   GM master volume 0, GM reset (program 1, master volume zpět), zátěž 16 not.
3. **S ROM `yrw801.rom`:** ladění A4 (program 81 Square Lead, ±2 %), velký buben,
   demo GM (piano, smyčce, bas, bicí) do WAV, špička < 1, zátěž.

| Část | Výsledek 2026-12-09 |
|---|---|
| 1 bez ROM | OK |
| 2 syntetická ROM | OK – bend 1,1207 (čekáno 1,1219 = 255/128 půltónu), release na 0, virbl RMS 0,009 (bicí +18 útlum), 61/61 kláves bicích, ~30–39 ms CPU na 1 s při 16 notách |
| 3 s ROM | **neověřeno** – uživatel zatím nemá `yrw801.rom` |

## 2026-12-09 12-10-00 controllermap_test – profil OPL4
- Stav: **OK** · Opakovat: ano · Prostředí: Docker · Klíče: OPL4, CC, CONTROLLERMAP, INFOSCREEN

`tests/infoscreen/build_infoscreen_test.sh` (viz `TESTS_ACRSynth.md`): profil 20
OPL4 – knob 5 → CC 91, táhlo 9 → hlasitost kanálu 10; `static_assert` na počet
profilů podle `TSynth::OPL4`; výpis tabulky knobů obsahuje řádek OPL4. Výsledek OK.

## 2026-12-09 12-20-00 selftest ACRSynth.exe – OPL4 bez ROM
- Stav: **ČÁSTEČNĚ** · Opakovat: ano · Prostředí: Win · Klíče: OPL4, SELFTEST, WIN, ROM

`out\win\ACRSynth.exe --selftest` (build `win/build_win.sh` v `mt32pi-win`). Bez
`yrw801.rom` se engine nenainicializuje (log „SD:opl4/yrw801.rom needed …“),
report `skipped (init failed): SoundScape, OPL4`. Ostatních 18 enginů OK (MT-32 v
prvním řádku ticho jako dřív, varianty hrají; SC-55 ~545 ms, JV-880 ~224 ms na
1 s). S ROM zopakovat: řádek OPL4 s peak, render ms/1 s a presety 1–128.
