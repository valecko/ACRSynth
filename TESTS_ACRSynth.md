# TESTS – ACRSynth (společné)

Testy jednotlivých enginů: `TESTS_DEXED.md`, `TESTS_OPL3.md`, `TESTS_MINISYNTH.md`,
`TESTS_OPEN303.md`, `TESTS_PLAITS.md`, `TESTS_AMY.md`.

<!-- INDEX:START -->
<!-- INDEX:END -->

## 2026-12-06 19-00-00 build_demo – ukázka zvuků všech nových enginů
- Stav: **NÁSTROJ** · Opakovat: ano · Prostředí: Docker · Klíče: DEMO, WAV, HAMMOND, DEXED, OPL3, MINISYNTH, OPEN303, PLAITS, AMY

Renderuje 10–13 zvuků každého enginu přes stejné jádro jako kernel (výchozí
`gain` enginu a měkký limiter) a spojí je do jednoho souboru:

```powershell
docker run --rm -v mt32pi-work:/work -v "D:\Sources\CPP\ACRSynth:/src:ro" -v "D:\Sources\CPP\ACRSynth\out:/out" mt32pi-build sh /src/tests/demo/build_demo.sh
```

```powershell
C:\ProgramData\anaconda3\python.exe tests\demo\concat_demo.py
```

Soubory: `tests/demo/demo_common.h` (fráze, basová linka, rytmus, zápis WAV),
`demo_<engine>.cpp`, `build_demo.sh`, `concat_demo.py`. Výstup `out/demo/`:
`<engine>.wav` + `<engine>.txt`, `ACRSynth_demo.wav` (4:58,5) + `ACRSynth_demo.txt`.

Špičky (ukazují i rozdíly hlasitosti mezi enginy): Hammond 0,225 · DX7 0,954 ·
OPL3 0,652 · MiniSynth 0,626 · Open303 0,833 · Plaits 0,830 · AMY 0,652.
Hammond s výchozím `gain = 0.5` je o ~10 dB tišší (viz `TODO_ACRSynth.md`).
Hlasy DX7 jsou z bank v příkladu Synth_Dexed (jen lokální ukázka, nešíří se).
Použito pro `README_ACRSynth.md` (oddíl Ukázky zvuků).
