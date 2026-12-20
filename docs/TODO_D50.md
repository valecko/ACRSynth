# TODO – D-50 (Roland D-50, PicoFaceD5)

## bugs / neověřeno
- (2026-12-20) **Pi 3 neověřeno – hlavně zátěž.** Na PC 16 hlasů 10–16 %
  reálného času (1 hlas ~2,4 % = efekty). Odhad Pi 3 podle poměru PC : Pi 3
  (7–10×) je 100–140 % jádra pro 16 hlasů, podle RP2350 autora (12 hlasů na
  150 MHz) by Pi 3 mělo stačit s rezervou – rozhodne až log „Render load …“.
  Pokud nestačí: `[d50] voices` 8–12, governor, případně `-O3` / `-ffast-math`
  pro `d50core.o`, nebo reverb a chorus na nižším kmitočtu.
- (2026-12-20) **Skutečná ROM D-50 a skutečné banky `.syx` neověřeny** (v
  archivu nejsou). Ověřeno jen falešnou ROM (inverzní kódování) a
  syntetickými bankami. Až budou: `tests\d50\run_d50_test.ps1 <složka>`.
- (2026-12-20) Windows build neproběhl (podsession buildy nespouští, udělá
  ho hlavní session po sloučení do main); exe neposlechnuto,
  poslech jen přes `out\d50\d50_norom.wav` z host testu.
- (2026-12-20) OLED: řádek 2 „banka struktura hlasy“ na 128×32 ověřit, jestli
  se vejde (banka zkrácena na 9 znaků).

## new features
- (2026-12-20) Odpovědi na RQ1 (čtení patche / bulk dump) – PicoFaceD5 je
  umí, ACRSynth nemá MIDI výstup. Až bude MIDI OUT, doplnit.
- (2026-12-20) Ukládání editací (DT1 do paměti patchů) zpět do `.syx` na SD.
- (2026-12-20) Joystick D-50 (balance + LFO) – teď jen CC 8 balance a CC 1.
- (2026-12-20) Formát banky D-550 / PG-1000 a jiné výpisy (např. `.d50`,
  `.bin` z editorů) – teď jen SysEx bulk dump DT1.
- (2026-12-20) Volitelná programová EPROM: názvy vzorků PCM pro displej
  při editaci (teď z tabulky JSON).

## recommended
- (2026-12-20) Výchozí `voices = 16` podle D-50; po měření na desce případně
  snížit výchozí hodnotu.
- ~~(2026-12-20) Číslo 51 předpokládá, že 47–50 obsadí LinnDrum, DMX, Speech a
  SNES. Při sloučení smazat zástupce `Reserved47`–`Reserved50` v
  `include/synth/synth.h`, `include/config.h` (`reserved47`–`reserved50`),
  `src/controllermap.cpp` a `tests/infoscreen/controllermap_test.cpp`.~~ **Hotovo
  2026-12-20** (sloučeno do `main`).

## optimalization
- (2026-12-20) PCM se drží jako 512 kB `int16` v RAM (dekódováno při startu);
  ROM soubory se po dekódování uvolní.
- (2026-12-20) Převzorkování 32 → 48 kHz Hermite stojí málo; pokud by bylo
  třeba, výstup na 32 kHz (I2S) by ho ušetřil.
