# TODO – SC-55 (Nuked-SC55: SC-55, SC-55mk2, CM-300/SCC-1, SC-155, JV-880)

## new features
- (2026-12-08) Tlačítka předního panelu SC-55 (PART, INSTRUMENT, LEVEL, PAN,
  REVERB, CHORUS, KEY SHIFT, MIDI CH) – emulátor je má (`MCU_BUTTON_*`,
  `Host_SetButtons`); třeba jako třetí úroveň výběru nebo na knoby.
- (2026-12-08) Výběr variace (bank select CC 0) a bicí sady na kanálu 10
  z tlačítek – teď preset = jen capital tone kanálu 1.
- (2026-12-08) JV-880 ve variantě SC-55: přepínání Patch / Performance (teď vždy
  Patch) a ukládání NVRAM po úpravách (jako `TODO_JV880.md`).
- (2026-12-08) Zobrazit grafiku LCD SC-55 (sloupce úrovní partů v CG znacích
  `LCD_Data[20..23, 60..63]`) na informačním displeji.

## bugs
- (2026-12-08) SC-55mk2 přijímá MIDI až ~3,5 s emulovaného času po startu (úvodní
  animace); engine čeká 4 s. Displej přejde z animace na part až kolem 4,5 s, i když
  MIDI už hraje. Ověřit proti skutečné jednotce.
- (2026-12-08) Přepnutí modelu (varianta) drží zámek enginu po celý boot (mk2 4 s
  emulovaného času, JV-880 bez NVRAM ~14 s) – audio vlákno stojí; na Pi 3 může
  trvat desítky sekund. Zvážit boot mimo zámek (emulátor má globální stav, Render
  by musel mezitím vracet ticho).

## recommended
- (2026-12-08) Start kernelu: `InitSC55Synth` při každém zapnutí načte ROM (~5 MB
  z SD) a nabootuje model (mk2 4 s emulovaného času, na Pi 3 odhadem 15–30 s),
  i když se SC-55 nepoužije. Zvážit odložený start (ROM jen najít, emulátor
  spustit až při prvním přepnutí na engine).
- (2026-12-08) **Změřit na Pi 3** (hlavní riziko): zátěž z logu („Render load …“
  každých 10 s), čas startu všech enginů (SC-55 + JV-880 boot), zvuk, LCD.
- (2026-12-08) SC-55 (mk1) hraje Square Wave A4 o +7 centů (CM-300 se stejnou
  architekturou 0); zjistit, zda je to vlastnost ROM / vzorku.
- (2026-12-08) Engine JV-880 (mini-jv880, nekomerční licence) by šel nahradit
  variantou JV-880 tohoto enginu (GPL-2+), pak by šlo JV-880 šířit – rozhodnout
  v hlavní session (zachovat Performance režim a tlačítko PATCH/PERFORM).

## optimalization
- (2026-12-08) Zátěž na PC (Docker): mk2 ~550 ms CPU na 1 s zvuku, SC-55 / CM-300
  ~330–360, JV-880 ~370 (mini-jv880 230). Pi 3 je ~5–10× pomalejší → v jednom
  jádře téměř jistě nestíhá. Možnosti:
  - časovače: specializovaná smyčka jen pro běžící časovače (teď volá upstream
    tělo, 33 % času u mk2), ověřit bitovou shodu s `NUKEDSC55_REFERENCE`;
  - PCM na druhé jádro (jako Mini-JV880) – MCU a PCM si předávají registry;
  - sub-MCU (mk2) ~10 %: spouštět jen při čekajících MIDI datech / časovači;
  - `Host_InterruptPending` přes 64bitová slova místo 37 bajtů.

## Deník
- 2026-12-08: engine SC-55 (#18, SysEx `12`) nad Nuked-SC55 `0410d61`
  (GPL-2.0-or-later), 9 modelů jako varianty, host test (5 dostupných sad ROM),
  Windows selftest; kernel nepřeložen (zákaz buildů pro Pi).
