# TESTS – Speech (zpívající řečové čipy)

ROM SP0256-AL2 a Votrax SC-01-A nejsou v gitu ani v `out\sdcard\`; lokálně jsou
v `archive\roms\speech\` (README tam). Bez nich test zkouší jen TMS5220,
TMS5100 a MEA 8000. Složka ROM se mountuje **jen pro čtení**.

<!-- INDEX:START -->
<!-- INDEX:END -->

## 2026-12-20 12-00-00 speech_wav_test – fráze, ladění, pitch bend a zátěž všech čipů
- Stav: **OK** · Opakovat: ano · Prostředí: Docker · Klíče: SPEECH, SP0256, VOTRAX, TMS5220, MEA8000, ZÁTĚŽ

Překládá 6 souborů `src/synth/speech/*.cpp` (`-Wall -Wextra -Werror`) a
`tests/speech/speech_wav_test.cpp` nativním g++ v kontejneru `mt32pi-build`
(`tests/speech/build_speech_test.sh`). Výstup: WAVy v `out\speech\`
(`<čip>_speak_NN.wav` – každá fráze v režimu věta, `<čip>_sing_daisy.wav` –
Daisy Bell zazpívaná po slabikách). Návratový kód 0 = OK. Běží 6–10 min
(DFT zpřesnění výšky a 11 frází × 5 čipů).

```powershell
powershell -ExecutionPolicy Bypass -File tests\speech\run_speech_test.ps1
powershell -ExecutionPolicy Bypass -File tests\speech\run_speech_test.ps1 D:\cesta\k\rom
```

Části testu:
1. **Presety a text:** všech 11 frází se rozloží na slabiky; SysEx text
   s neznámým fonémem (`HEH-LOW XQZ`) se odmítne, `/HAY DHEHR` se přijme
   (2 slabiky, preset „SysEx text“).
2. **Každý čip, režim věta:** každá fráze zní (aktivní ≥ 0,15 s, jednoslabičné
   ≥ 0,05 s), skončí do 30 s, ořez ≤ 0,1 %, bez NaN.
3. **Ladění:** samohláska AA držená na notách 45 / 57 / 69 / 81 (A2–A5),
   výška autokorelací zpřesněná DFT, tolerance ±10 centů; pitch bend +2 na A4.
4. **Formant:** F1 samohlásky AA leží nad F1 IY o víc než 150 Hz.
5. **Zpěv:** Daisy Bell po notách (každá nota další slabika) do WAV, zátěž
   za 10 s zpěvu (odhad Pi 3 = PC × 15).

Výsledky (2026-12-20, ROM z archivu):

| Čip | Ladění A2–A5 | Bend +2 | F1 AA / IY | Zátěž PC (× 15 Pi 3) |
|---|---|---|---|---|
| SP0256-AL2 | ±0,1 centu | 0,0 | 880 / 330 Hz | 0,10–0,45 % (2–7 %) |
| Votrax SC-01A | 0,0 | 0,0 | 770 / 330 Hz | 1,4–1,8 % (21–28 %) |
| TMS5220 | 0,0 | 0,0 | 770 / 330 Hz | 0,27–0,83 % (4–12 %) |
| TMS5100 | ±0,1 | +0,1 | 770 / 440 Hz | 0,23–4,5 % (4–68 %) * |
| MEA 8000 | 0,0 | −0,2 | 770 / 220 Hz | 0,46–0,87 % (7–13 %) |

\* Zátěž se měřila (4 běhy) při souběžných buildech jiných session
v Dockeru – čísla kolísají, nejvyšší hodnoty jsou z nejvytíženějšího běhu.
Skutečnou zátěž ověřit na Pi 3 z logu („Render load …“).

Historie: první běh odhalil SP0256 o 7 centů výš (pulz zpěvu se posouval
i u vzorků, které čip nevydal – opraveno v `Lpc12::update`) a rostoucí
hlasitost s výškou (kompenzace (220/f)^e). Autokorelace samotná na notě 81
SP0256 ukazovala −33 centů – chyba detektoru (viz `speech_pitch_dbg`),
proto zpřesnění DFT na harmonické u 800 Hz (DFT na základní frekvenci 0,2 s
okna měla na A2 chybu −12 centů).

## 2026-12-20 13-00-00 speech_pitch_dbg – výška SP0256 přes DFT
- Stav: **DIAGNOSTIKA** · Opakovat: ne · Prostředí: Docker · Klíče: SPEECH, SP0256, LADĚNÍ

`tests/speech/speech_pitch_dbg.cpp`: SP0256 (preset Aah) na notách 79–84,
nejsilnější složka DFT v okolí noty po 1 s. Výsledek: všechny noty do
±0,2 centu (881 → 880,00 Hz) – odchylka −33 centů v `speech_wav_test` byla
chyba autokorelace (perioda 54,5 vzorku blízko F1), ne čipu. Překlad (ROM
v `/roms`):

```powershell
docker run --rm -v "${PWD}:/src:ro" -v "${PWD}\archive\roms\speech:/roms:ro" mt32pi-build sh -c "cd /tmp && for f in chipsp0256 chipvotrax chiptms5220 chipmea8000 speechphonemes speechcore; do g++ -O2 -std=gnu++17 -I /src/include -c /src/src/synth/speech/`$f.cpp -o `$f.o; done && g++ -O2 -std=gnu++17 -I /src/include /src/tests/speech/speech_pitch_dbg.cpp *.o -o dbg && ./dbg"
```

## 2026-12-20 13-10-00 controllermap_test – profil knobů Speech
- Stav: **OK** · Opakovat: ano · Prostředí: Docker · Klíče: SPEECH, CONTROLLERMAP, CC, INFOSCREEN

`tests/infoscreen/build_infoscreen_test.sh` (viz `TESTS_ACRSynth.md`): profil
Speech existuje (static_assert podle `TSynth`), knob 1 → CC 5, knob 6 →
CC 102, táhlo 1 → CC 7. Výpis profilu: knoby Glide, Formant, Vib rate,
Vib depth, Vib delay, Sing/Speak, Restart, Brightness; táhla Volume,
Expression. Výsledek OK.
