# TODO – Faust (fyzikální modely nástrojů)

## bugs / neověřeno
- (2026-12-10) **Pi 3 neověřeno** (kernel se nestavěl, jen `tests/faust/check_aarch64.sh`):
  zátěž z logu („Render load …“ každých 10 s hry; odhad 5–20 % jádra pro mono
  nástroje, **zvony 6 hlasů 30–65 %**), doba `Initialize()` v logu („init … ms“),
  paměť (~6 MB na haldě), zvuk všech 37 presetů, OLED (preset, nástroj a počet hlasů),
  přepínání nástroje tlačítkem 1, SysEx `F0 7D 03 1D F7`, knoby a táhla z klávesnice,
  flush-to-zero přes FPCR.FZ (Circle FPCR jinak nemění?).
- (2026-12-10) **Poslech:** host test měří ladění, úrovně, NaN a ticho; zvuk presetů
  poslechem neověřil nikdo (`out/faust_demo.wav`, `out\win\selftest\*_Faust*.wav`).
  Presety jsou nastavené „od stolu“ – po poslechu doladit (časy obálek, jas, dozvuk,
  úrovně: RMS tónu ~0,12, akordu ~0,15).
- (2026-12-10) **Žestě:** `pm.brassModel` má ve středních polohách odchylku závislou
  na notě (sweep: G4 −16 až −43 centů, A4 lesního rohu −19 centů); ostatní noty
  ±7 centů. Případně korekční tabulka ladění po notách ve wrapperu nebo vlastní fit
  délky trubice.
- (2026-12-10) **Flétna** hraje čistě jen od B3 a s tlakem ≥ 0,8 (fit
  `pm.fluteModel` platí pro embouchure 0,5); knob Position flétnu neovlivňuje.
  Altová flétna (od G3) by potřebovala jiný model / fit – preset proto „Flute mellow“.

## recommended
- (2026-12-10) Zvony mají 50 módů na hlas (nejdražší nástroj). Pokud Pi nestíhá:
  verze s 30 módy (vyšší módy nad ~3,4× nota jsou krátké) nebo omezit `voices`.
- (2026-12-10) Koeficienty modálních filtrů (jas, charakter, místo úderu) se mění
  po blocích 128 vzorků bez vyhlazení – při rychlém otáčení knobem může být slyšet
  „schodovitost“. Případně vyhlazovat ve wrapperu (malé kroky po blocích).
- (2026-12-10) Kytary tlumí po puštění klávesy obálkou výstupu (struna v modelu
  dál kmitá, jen se neposlouchá); fyzikálně správné tlumení = ztráty ve smyčce
  vlnovodu (vlastní kopie `guitarModel` s parametrem útlumu).
- (2026-12-10) Velocity u smyčců mění rychlost smyčce (a tím i barvu); u dechů
  tlak (klarinet, žestě) – při velmi tichém úhozu může model nezaznít. Případně
  křivka velocity per nástroj.

## new features
- (2026-12-10) Další modely z `physmodels.lib`: `djembe` (bicí), `elecGuitar`,
  `vocalBP` / `vocalFOF` (zpívající hlas, formanty), `modularInterpInstr`;
  zvony `frenchBell`, `germanBell`, `russianBell`, `standardBell` jako další presety
  (data módů jako u `englishBell` v `bells.dsp`).
- (2026-12-10) Vlastní `.dsp` ze SD karty nejdou (v kernelu není kompilátor) –
  případně interpret Faustu (FBC / „interp“ backend) by to umožnil, ale je pomalý.
- (2026-12-10) Smyčcový soubor (`String ensemble`) hraje 6 stejných modelů – pro
  plnější zvuk jemné rozladění a různé vibrato po hlasech.

## optimalization
- (2026-12-10) Instance všech 9 modelů pro všech 8 hlasů vznikají při startu
  (~6 MB). Pokud by paměť chyběla: vytvářet jen modely aktuálního nástroje.
- (2026-12-10) Faust `-vec` (vektorový kód) nebo `-fm` (rychlé matematické funkce)
  nezkoušeno; NEON by mohl zrychlit hlavně modální banky (zvony).

## deník
- (2026-12-10) Engine 29 Faust vytvořen (podsession): 7 nástrojů, 37 presetů,
  host test, Windows selftest, kontrola aarch64.
