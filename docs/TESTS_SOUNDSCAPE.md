# TESTS – SoundScape (Ensoniq SoundScape S-2000, 86Box)

Soubory uživatele: `out\win\soundscape\` (`ensoniq.2m`, `SCOPE.COD`,
`SNDSCAPE.CO0`–`CO4`), mimo git, nikdy do `out\sdcard\` ani `sdcard\`. Do testů se
mountují **jen pro čtení**.

<!-- INDEX:START -->
<!-- INDEX:END -->

## 2026-12-09 10-00-00 sscape_wav_test – protokol karty, firmware a zvuk na PC
- Stav: **ČÁSTEČNĚ** · Opakovat: ano · Prostředí: Docker · Klíče: SOUNDSCAPE, 86BOX, MUSASHI, OTTO, FIRMWARE, ZÁTĚŽ

Překládá obalové soubory `src/synth/soundscape/sscapeemu_*.c` (nezměněný Musashi a
es5506 z 86Boxu `397e850f`, `-w`) a `sscapecore.cpp` (`-Wall -Wextra -Werror`)
nativním gcc/g++ v kontejneru `mt32pi-build`; 86Box stáhne
`docker/fetch_86box.sh` do `/work/hammond/external`. Zapisuje
`out/soundscape_demo.wav` (jen s ROM). Návratový kód 0 = vše OK, 1 = chyba,
2 = bez ROM (proběhly jen kontroly bez ROM).

```powershell
docker run --rm -v mt32pi-work:/work -v "D:\Sources\CPP\ACRSynth:/src:ro" -v "D:\Sources\CPP\ACRSynth\out:/out" -v "D:\Sources\CPP\ACRSynth\out\win\soundscape:/roms:ro" mt32pi-build sh /src/tests/soundscape/build_soundscape_test.sh
```

Části testu:
1. **Bez ROM / kódu:** `Start()` vrátí `BadRom` (žádná / 1 kB ROM), `NoCode`, kód
   ze samých 0xFF → `NoBootAck` (5 s emulovaného času, bez pádu), Render ticho.
2. **Syntetický kód 68000** (ručně sestavený v testu, ROM není potřeba): nahrání
   přes DMA (slova little-endian), reset vektory, potvrzení 0xFF + 0xFE, port 0
   v režimu MPU-401, ACK příkazů. Ověří hostitelskou stranu bez originálu.
3. **Originální firmware s prázdnou ROM** (0xFF, bajt 0x12 = 0x00, aby bootblock
   vybral platnou verzi): start, verze kódu, hostitelské příkazy, ACK MPU-401,
   po akordu na kanálu 1 hrají 3 hlasy OTTO, zátěž.
4. **S ROM `ensoniq.2m`:** ladění A4 (program 81 Square Lead), bicí na kanálu 10,
   demo GM (piano, smyčce, bas, bicí) do WAV + zátěž, all notes off → ticho,
   druhá instance `Busy`, restart → stejné ladění.

| Část | Výsledek 2026-12-09 |
|---|---|
| 1 bez ROM | OK |
| 2 syntetický kód | OK – 32 hlasů, 31 250 Hz, 1 s za ~14 ms |
| 3 originální firmware (SCOPE.COD → verze 4 → SNDSCAPE.CO4) | OK – start 0,27 s emulovaného času, příkazy hostitele i MPU potvrzené, hlasy 0 → 3 po akordu, ~45–55 ms CPU na 1 s |
| 4 s ROM | **neověřeno** – uživatel nemá `ensoniq.2m` (`ssromdmp.bin` je 256 B program dumperu) |

## 2026-12-09 10-30-00 controllermap_test – profil SoundScape
- Stav: **OK** · Opakovat: ano · Prostředí: Docker · Klíče: SOUNDSCAPE, CC, CONTROLLERMAP, INFOSCREEN

`tests/infoscreen/build_infoscreen_test.sh` (viz `TESTS_ACRSynth.md`): profil 19
SoundScape – knob 3 → CC 11, knob 4 → CC 64, táhlo 1 → hlasitost kanálu 1;
`static_assert` na počet profilů podle `TSynth::SoundScape`. Výsledek OK.

## 2026-12-09 11-30-00 selftest ACRSynth.exe – SoundScape bez ROM
- Stav: **ČÁSTEČNĚ** · Opakovat: ano · Prostředí: Win · Klíče: SOUNDSCAPE, SELFTEST, WIN, ROM

`out\win\ACRSynth.exe --selftest` (build `win/build_win.sh` v `mt32pi-win`). Bez
`ensoniq.2m` se engine nenainicializuje: log „SD:soundscape/ensoniq.2m and
sndscape.co? … needed“, report `skipped (init failed): SoundScape` (nový řádek
reportu). Ostatních 18 enginů beze změny (MT-32 ticho jako dřív, SC-55 ~630 ms,
JV-880 ~210 ms na 1 s). S ROM zopakovat: řádek SoundScape s peak a render ms.
