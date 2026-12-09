# TESTS – Sampler (Akai S1000/S3000, E-mu EIII / EIV)

Obrazy sample CD uživatele: `out\win\sampler\` (mimo git, nikdy do `out\sdcard\`
ani `sdcard\`). Do testů se mountují **jen pro čtení**. Syntetické obrazy
(`akai_test.iso`, `emu_test.iso`, `eos_test.e4b`) obsahují jen generované vlny
a host test je zapisuje i do `out\win\sampler\` pro Windows selftest.

V příkazech je `<repo>` kořen repozitáře nebo worktree
(`D:\Sources\CPP\ACRSynth\.claude\worktrees\engine-sampler-d62216` při vývoji).

<!-- INDEX:START -->
<!-- INDEX:END -->

## 2026-12-09 15-00-00 sampler_images – generátor syntetických obrazů
- Stav: **NÁSTROJ** · Opakovat: ano · Prostředí: Docker · Klíče: SAMPLER, AKAI, EMU, OBRAZ

`tests/sampler/sampler_images.cpp` (volá ho `sampler_test`): zapisuje formáty
nezávisle na parseru podle struktur ConvertWithMoss.
- `akai_test.iso`: oddíl A (160 bloků po 8 KB), svazek S1000 „SYNTH S1000“
  (vzorky SINE A4 441 Hz -4 c, SAW A2 110,25 Hz @ 22,05 kHz, TRI A4, NOLOOP 0,1 s
  bez smyčky; programy TEST PROG = 3 keygroupy 24–59 / 60–84 (vrstvy 0–63 sinus,
  64–127 trojúhelník) / 85–108, SAW ONLY) a svazek S3000 „S3000 VOL“ (hlavičky
  192 B, pila 441 Hz, programy BRIGHT filtr 99 a DARK filtr 45).
- `emu_test.iso`: disk EMU3, cluster 64 KB, banka E4B v clusterech 1 a 3
  (nesouvisle) a banka EIIIX „E3 TEST BANK“ v clusteru 2.
- `eos_test.e4b`: táž banka E4B samostatně (preset EOS SINE = sinus 441 Hz 1 s,
  EOS STEREO = vlevo pila, vpravo sinus 220,5 Hz).
Použito k ověření parserů a přehrávače (záznam níže).

## 2026-12-09 15-10-00 sampler_test – knihovna obrazů a přehrávač
- Stav: **ČÁSTEČNĚ** · Opakovat: ano · Prostředí: Docker · Klíče: SAMPLER, AKAI, EMU, ZÁTĚŽ

Překládá `src/synth/sampler/*.cpp` (`-Wall -Wextra -Werror`) a test nativním g++
v `mt32pi-build`, svazek `mt32pi-work-sampler`. Vypíše varianty, zapíše WAV
`out/sampler_*.wav`, obrazy do `out/win/sampler/`. Se skutečnými obrazy (`/real`)
projde všechny varianty a první program každé.

```powershell
docker run --rm -v mt32pi-work-sampler:/work -v "<repo>:/src:ro" -v "<repo>\out:/out" mt32pi-build sh /src/tests/sampler/build_sampler_test.sh
```

```powershell
docker run --rm -v mt32pi-work-sampler:/work -v "<repo>:/src:ro" -v "<repo>\out:/out" -v "<repo>\out\win\sampler:/real:ro" mt32pi-build sh /src/tests/sampler/build_sampler_test.sh
```

Kontroly: 5 variant (2 svazky Akai, 3 banky E-mu), chybějící složka = 0;
Akai: názvy svazků / programů, 4 zóny / 4 vzorky, paměť 52 820 B, klávesa 45 →
110,25 Hz, 57 → 220,5 Hz, 69 vel 40 → 439,98 Hz sinus (3. harmonická < 1 %),
vel 100 → trojúhelník (3. harm. 1/9), smyčka drží po 0,8 s (vzorek 0,2 s),
ticho po uvolnění, bez smyčky skončí při držené klávese, oktáva, pitch bend +2,
sustain pedál, S3000 filtr DARK tlumí 8. harmonickou < 10 % BRIGHT, limit paměti
→ „Program too large“; E-mu: banky na disku EMU3 (nesouvislé clustery), název
banky EIIIX z banky, presety E4B, 441 Hz, smyčka přes hranici clusteru, stereo
(vlevo pila, vpravo sinus), EIIIX zóna 21–108, výška, smyčka; zátěž: polyfonie
programu 16, 32 hlasů.

| Část | Výsledek 2026-12-09 |
|---|---|
| syntetické obrazy (všechny kontroly) | OK – výška ±0,1 centu, ALL OK |
| zátěž | 32 hlasů (sinc 8 bodů + SVF 2×): 55–58 ms CPU na 1 s při 48 kHz (PC, Docker) |
| skutečné obrazy | **neověřeno** – v `out\win\sampler\` zatím žádné nejsou |

## 2026-12-09 15-20-00 controllermap_test – profil Sampler
- Stav: **OK** · Opakovat: ano · Prostředí: Docker · Klíče: SAMPLER, CC, CONTROLLERMAP, INFOSCREEN

`tests/infoscreen/build_infoscreen_test.sh` (svazek `mt32pi-work-sampler`): profil
24 Sampler – knob 1 → CC 74, knob 8 → CC 77, táhlo 4 → CC 10; prázdné profily
21–23 (SID, Chips, Theremin z jiných větví); `static_assert` podle
`TSynth::Sampler`. Výsledek OK.

```powershell
docker run --rm -v mt32pi-work-sampler:/work -v "<repo>:/src:ro" -v "<repo>\out:/out" mt32pi-build sh /src/tests/infoscreen/build_infoscreen_test.sh
```

## 2026-12-09 17-40-00 selftest ACRSynth.exe – Sampler se syntetickými obrazy
- Stav: **OK** · Opakovat: ano · Prostředí: Win · Klíče: SAMPLER, SELFTEST, WIN, OBRAZ

Windows build (`win/build_win.sh` v `mt32pi-win`, svazek `mt32pi-work-sampler`),
v `out\win\sampler\` syntetické obrazy z host testu, ROM žádné (MT-32, SC-55,
SoundScape, OPL4, JV-880 proto N/A). Spuštěno z `out\win\` worktree:

```powershell
.\ACRSynth.exe --selftest
```

| Část | Výsledek 2026-12-09 |
|---|---|
| Sampler akord C3–G4 | peak 0,587 OK, render 9,4 ms na 1 s zvuku |
| varianty (5: 2 svazky Akai, 3 banky E-mu) | všechny OK (peak 0,62–0,87) |
| presety (svazek SYNTH S1000: TEST PROG, SAW ONLY) | OK |
| ostatní enginy | stejné úrovně jako v hlavní složce (DX7 se liší bankami v `out\win\dexed`) |

První běh bez rezervy hlasitosti dal peak 1,0 (limiter) → v `samplersynth.cpp`
přidána rezerva `Headroom` = 0,4.
