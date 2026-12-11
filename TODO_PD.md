# TODO – Pd (Pure Data, libpd)

## bugs / neověřeno
- (2026-12-11) **Pi 3 neověřeno.** Kernel se nestavěl (build kernelu zakázán do
  odvolání), proběhl jen `tests/pd/check_aarch64.sh`. Na desce ověřit:
  - otevření patche přes FatFs (`SD:pd/synth/poly_saw.pd`), abstrakce ve složce
    banky (`_subvoice`) i v `pd/lib` (`rev3~`);
  - **zátěž** z logu (každých 10 s). PC: poly_saw 7,8, fm_bell 5,1, pad_reverb
    13,3, drums 1,8 ms CPU na 1 s. Pi 3 je zhruba 5–10× pomalejší, pad_reverb
    odhadem 7–14 % jádra;
  - zvuk, OLED (patch, banka, `E<n>`), varianta a preset tlačítky, program change,
    SysEx `F0 7D 03 25 F7`, knoby K1–K8 a táhla F1–F9;
  - velikost kernelu (Pd přidá ~0,8 MB kódu) – limit Circle, viz
    `ACRSynth_internals.md`, „Velikost kernelu“.
- (2026-12-11) **`out\sdcard\` neaktualizován** (kernel se nestavěl). Při příštím
  buildu kernelu se zkopíruje `sdcard/pd/`.
- (2026-12-11) **Windows:** `ACRSynth 2026-12-11 21-21.exe` nespuštěn (GUI jen se
  svolením uživatele). Ověřit cesty `ACR_MapPath` (patche z `out\win\pd`), zvuk,
  menu, OLED.
- (2026-12-11) **Neotevřený patch = ticho.** `LoadPatch` nejdřív zavře starý patch;
  když nový nejde otevřít (smazaný soubor), engine mlčí až do dalšího výběru.
  Případně vrátit předchozí patch.
- (2026-12-11) **Poslech:** WAV z `tests/pd` (`out/pd_*.wav`) nikdo neposlouchal.
  Úrovně dem jsou nastavené podle měření (špička 0,41–0,57).

## new features
- (2026-12-11) Výstup MIDI z patche (`[noteout]`, `[ctlout]`) do MIDI OUT hatu
  (libpd hooky `libpd_set_noteonhook` …). Zatím se zahazuje.
- (2026-12-11) Víc demo patchů (sekvencer s `[metro]` podle MIDI clock, granulární
  `[tabread4~]` se vzorkem přes `[soundfiler]`).
- (2026-12-11) Zprávy z patche na OLED / info displej (např. `[send acr_lcd]`).

## optimalization
- (2026-12-11) `[clone]` počítá všechny hlasy i v tichu. Pro Pi případně hlasy
  vypínat `[switch~]` po doznění (vzor v demech).
