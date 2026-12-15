# TODO – Combo (tranzistorové combo varhany)

## bugs / neověřeno
- (2026-12-14) **Pi 3 neověřeno.** Kernel se nestavěl, proběhl jen
  `tests/combo/check_aarch64.sh`. Na desce ověřit:
  - **zátěž** z logu: PC 35–53 ms CPU na 1 s (61 kláves, Leslie, dozvuk).
    Pi 3 je 5–10× pomalejší, plný cluster kláves může být 25–50 % jádra.
    Případně zmenšit počet kláves v cestě s obálkou nebo vypnout PolyBLEP
    u nejnižších oktáv;
  - zvuk všech 4 modelů, OLED, varianta a preset tlačítky, program change,
    SysEx `F0 7D 03 26 F7`, knoby K1–K8 a táhla F1–F9.
- (2026-12-14) **`out\sdcard\` neaktualizován** (kernel se nestavěl). Nová
  sekce `[combo]` je v `sdcard/mt32-pi.cfg`; `out\sdcard\mt32-pi.cfg`
  uživatele se nepřepisuje, sekci si doplní ručně (bez ní platí výchozí hodnoty).
- (2026-12-14) **Windows exe nespuštěno** (GUI jen se svolením uživatele).
- (2026-12-14) **ngspice se nepoužívá** (uživatel zatím nechce instalovat
  ngspice ani poppler-utils). Filtry jsou ověřené analyticky v `combo_test`.
  Netlisty zůstávají v `tests/combo/spice/` a `tests/combo/spice.sh` je připravený,
  až to uživatel povolí (porovnání s návrhem ≤ 0,1 dB).
- (2026-12-14) **Poslech:** demo WAVy `out/combo/combo_*.wav` nikdo
  neposlouchal. Úrovně nastavené měřením (akord 4 kláves špička 0,1–0,6,
  WAV špička 0,51–0,74).

## recommended
- (2026-12-14) **Zpřesnit modely podle schémat, která uživatel dodá** („časem
  dodám schémata z jiných varhan“). Postup je v `README_COMBO.md`, „Jak přidat
  model“: jen data v `combomodels.cpp`. Stažená PDF v `archive/doc/combo/`
  se zatím nečtou (pokyn uživatele 2026-12-14).
- (2026-12-14) **Yamaha je aproximace:** schéma tvarování YC-30 / YC-45D chybí
  (servisní manuál YC-45D na dl.lojinx.com vrací 403). Najít jiný zdroj
  a nahradit sítě v `combomodels.cpp`.
- (2026-12-14) **Ace Tone:** přečíst `archive/doc/combo/acetone/Top7Manual.PDF`
  (sken, nebyl převeden na obrázky) a zpřesnit sítě i vibrato (teď 7 Hz odhadem).
- (2026-12-14) **Yamaha YC-25D:** přečíst doplňkový servisní manuál
  (`archive/doc/combo/yamaha/`), možná obsahuje generátor a vibrato.
- (2026-12-14) Farfisa FA10: most 220k je přiblížen článkem 220k ‖ 1,8n.

## new features
- (2026-12-14) Druhý manuál (Vox Continental II, Farfisa Compact Duo) na jiném
  MIDI kanálu.
- (2026-12-14) Basové klávesy Vox (obrácené barvy kláves) jako split.
- (2026-12-14) Stárnutí: mírné rozladění jednotlivých hlavních oscilátorů
  a šum klíčů jako parametr.

## optimalization
- (2026-12-14) Cesta s obálkou (náběh a uvolnění) míchá po vzorcích; při rychlé
  hře mnoha klávesami je pomalejší než ustálená cesta (matice zesílení).
