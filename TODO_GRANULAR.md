# TODO – Granular (granulární syntéza z bloků Mutable Instruments Beads)

## bugs / neověřeno
- (2026-12-10) **Pi 3 neověřeno** (kernel se nestavěl, jen `tests/granular/check_aarch64.sh`):
  zátěž z logu („Render load …“ každých 10 s hry; odhad 25–60 % jádra se 4
  granulátory, PC 40–65 ms / 1 s), zvuk všech zdrojů a presetů, načítání WAV ze SD
  (doba načtení v logu), OLED (preset, `FRZ`, zdroj, počet zrn), přepínání zdrojů
  tlačítkem 1, SysEx `F0 7D 03 1B F7`. Při přetížení snížit výchozí `voices` (3).
- (2026-12-10) **Poslech:** host test měří ladění, úrovně a ticho; zvuk presetů
  poslechem neověřil nikdo (`out/granular_demo.wav`, `out\win\selftest\*_Granular*.wav`).
  Presety jsou nastavené „od stolu“ – po poslechu doladit (hlavně Glitch, Texture, Drone).
- (2026-12-10) Limiter Beads má náběh: u hutných zdrojů (sinus) špička před soft
  limiterem wrapperu do ~1,05. Pokud bude slyšet zkreslení, snížit `VoiceGain`
  (0,4) nebo zesílení podle počtu znějících hlasů.

## recommended
- (2026-12-10) Převzorkování WAV je Hermitova interpolace bez antialiasingu – při
  zmenšení kmitočtu (88,2 / 96 kHz → 48 kHz) může vzniknout alias. Přidat dolní
  propust (polyfázový filtr) pro poměr > 1.
- (2026-12-10) Načtení WAV probíhá v hlavním vlákně (tlačítko / program change)
  a zdroj se předává pod zámkem audia; vyplnění 10s linky (480 000 zápisů) může
  způsobit krátký výpadek zvuku při přepnutí zdroje – na Pi změřit.
- (2026-12-10) Bez freeze roste obsah linky až na 10 s (smyčka kratšího zdroje se
  opakuje) a pozice tak ukazuje do opakování; zvážit omezit délku linky na délku
  zdroje (Beads `DelayLine` má jen pevné `MAX_DELAY`, šlo by přes `Trim()`).
- (2026-12-10) Výška knobem CC 74 je po půltónech; volitelně jemné ladění (např. RPN 1).
- (2026-12-10) Velocity → hustota má pevný rozsah ±0,15; mohl by být parametr presetu.

## new features
- (2026-12-10) **Režimy Clouds** jako další varianty (Clouds je v submodulu, MIT):
  stretch (WSOLA), looping delay a spektrální režim (phase vocoder). Clouds běží
  na 32 kHz – potřebuje převzorkování 48 ↔ 32 kHz (3:2) a jeden procesor na hlas
  (měření: 1 granulátor ~8 ms / 1 s na PC). Rozhodnutí Beads vs. Clouds viz
  `ACRSynth_internals.md` (Granular).
- (2026-12-10) Delší zdroje než 10 s (konstanta `MaxSourceSeconds`; paměti je
  dost – 10 s = 1,9 MB zdroje + 2 MB linky); případně klíč v cfg.
- (2026-12-10) Delay / tape režim Beads (`DelayController`, multitap delay) jako
  efekt nad granulátory.
- (2026-12-10) Vlastní presety ze SD karty (textový soubor s parametry) a uložení
  aktuálního nastavení knobů.
- (2026-12-10) Sady WAV (podsložka = jedna varianta, nota vybírá soubor).

## optimalization
- (2026-12-10) Každý hlas má 32 zrn (Beads) – při vysoké hustotě a 4 hlasech jsou
  to stovky čtení linky na vzorek. Pokud Pi nestíhá: méně zrn na hlas (vlastní
  `GranularPlayer<DelayGrain, 16>`), nebo zrna z hlasů ve stavu uvolnění ztlumit dřív.

## deník
- 2026-12-10: engine vytvořen (podsession), host test, aarch64 kontrola, Windows
  selftest; Pi 3 neověřeno.
