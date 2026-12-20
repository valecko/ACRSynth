# TODO – Solina (ARP / Eminent String Ensemble, PicoFaceSM)

## bugs / neověřeno
- (2026-12-20) **Pi 3 neověřeno:** zvuk, OLED (preset, varianta, počet kláves),
  zátěž z logu („Render load …“) při 49 klávesách, všech 6 registrech a
  phaseru (odhad z PC 20–50 % jádra; host test: 4,7 % jádra PC při 49
  klávesách, 2,1 % při 10).
- (2026-12-20) Windows exe neposlechnuto (GUI se v podsession nespouští):
  ensemble, crescendo, varianty, knoby a táhla z MIDI klávesnice.
- (2026-12-20) Úroveň výstupu (+6 dB proti PicoFaceSM, akord −23 až −16 dBFS
  RMS, špička 0,16–0,6) porovnat poslechem s ostatními enginy.

## recommended
- (2026-12-20) Pitch bend range z `[solina]` (PicoFaceSM má pevně ±2 půltóny,
  `Solina::setPitchBend`) – doplnit parametr do převzatého kódu.
- (2026-12-20) Zvážit knob / CC pro Tune (±1 půltón, parametr `SOLINA_TUNE`)
  a Ensemble Tone (rekonstrukční filtr) – teď jen přes variantu.

## optimalization
- (2026-12-20) Při zátěži na Pi nad ~50 %: zmenšit `SOLINA_MAX_ACTIVE_KEYS`
  nebo zrychlit `SolinaKeyboard::process` (pila s polyBLEP na klávesu je
  hlavní náklad), případně phaser jen při zapnutí (už se přeskakuje).

## deník
- 2026-12-20: engine hotový ve větvi `claude/engine-solina-824c88` (DSP
  PicoFaceSM, 4 varianty, 10 presetů, mapa knobů / táhel, host test a
  kontrola aarch64 OK). Build Windows / Pi dělá hlavní session po sloučení.
