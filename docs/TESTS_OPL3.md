# TESTS – OPL3 (engine Yamaha YMF262 / ymfm)

<!-- INDEX:START -->
<!-- INDEX:END -->

## 2026-12-06 15-50-00 opl3_wav_test – GM přehrávač OPL3 na PC
- Stav: **OK** · Opakovat: ano · Prostředí: Docker · Klíče: OPL3, YMFM, GENMIDI, WAV, GM

Spouští jádro enginu `src/synth/opl3/oplmidi.cpp` (stejný kód jako v kernelu) s
ymfm a vestavěnou bankou DMXOPL3 nativním g++ v kontejneru `mt32pi-build` a
zapisuje `out/opl3_test.wav` (12,3 s, 48 kHz stereo).

Spuštění (předtím musí proběhnout `docker/build_hammond.sh`, který naklonuje ymfm
do svazku `mt32pi-work`):

```powershell
docker run --rm -v mt32pi-work:/work -v "D:\Sources\CPP\ACRSynth:/src:ro" -v "D:\Sources\CPP\ACRSynth\out:/out" mt32pi-build sh /src/tests/opl3/build_opl3_test.sh
```

Soubory: `tests/opl3/opl3_wav_test.cpp`, `tests/opl3/build_opl3_test.sh`.

| Část | Výsledek |
|---|---|
| 1. banka | načtena; program 1 „Acoustic Grand Piano“, 49 „String Ensemble 1 (DMX)“ |
| 2. melodie | piano akord špička 0,235 (6 hlasů – dvojhlasý nástroj), smyčce 0,081 |
| 3. bicí (kanál 10) | kick/snare/hi-hat špička 0,183 |
| 4. pitch bend +2 půltóny | poměr průchodů nulou 1,128 (očekáváno 1,122) |
| 5. sustain | pedál drží notu, uvolnění pedálu ji pustí, po `AllNotesOff` ticho |
| 6. 30 not najednou | 18 hlasů (krádež nejstaršího), špička 0,460 |
| 7. rychlost (x86, orientačně) | 0,023–0,028 s CPU na 1 s zvuku |

## 2026-12-06 15-56-00 build kernelu s OPL3 (Docker)
- Stav: **OK** · Opakovat: ano · Prostředí: Docker · Klíče: OPL3, YMFM, BUILD, KERNEL, DOCKER

`docker/build_hammond.sh` (pi3-64): 0 varování, `kernel8.img` 633 263 B gzip
(s DX7 bez OPL3 616 481 B). ymfm se překládá s `-w` (třetí strana), vlastní kód
s `-Werror -Wextra`.

## Neověřeno
- Běh na Pi 3 (zvuk, zátěž CPU při 18 hlasech – ymfm běží na 49 716 Hz, LCD,
  načtení vlastní banky ze SD). Na desku jen po dotazu.
