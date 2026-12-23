# TODO – TX81Z (Yamaha TX81Z / DX11, FB-01; ymfm OPZ / OPP)

## bugs / neověřeno
- (2026-12-11) **Pi 3 neověřeno** (kernel se nestavěl, jen `tests/tx81z/check_aarch64.sh`):
  start (log „N banks, … at 55930 Hz“), zátěž z logu („Render load …“ každých 10 s;
  PC ~25 ms / 1 s s 8 notami, bez not 8–9 ms, odhad Pi 3 ~25–30 % jádra), zvuk vestavěných bank
  TX81Z i FB-01, OLED (hlas, banka, noty `3/8`), tlačítko 1 (banky) a preset,
  SysEx `F0 7D 03 20 F7`, knoby K1–K8 a táhla F1–F3 z klávesnice, banky ze
  `SD:tx81z` (zkušební `out/tx81z_test_vmem.syx`, `out/tx81z_test_fb01.syx`).
- (2026-12-11) **Poslech:** host test měří ladění, úrovně a ticho; vestavěné hlasy
  ani převod skutečných bank nikdo neposlouchal (`out/tx81z_opz.wav`,
  `out/tx81z_opp.wav`). Ověřit s reálnými bankami TX81Z (vlny W2–W8, EG shift,
  reverb rate) a FB-01.
- (2026-12-11) Převody jsou odhad, ne firmware TX81Z: výstupní úroveň 0–99 → TL
  (stupnice DX7), citlivost na velocity (KVS 7 = až 27 dB), level scaling (lineárně
  od C2, 99 = 30 dB na C8), LFO speed 0–99 → registr 0–255 lineárně, PMD/AMD ×127/99,
  pevná frekvence CRS >> 2 (kroky 16 Hz). Srovnat s nahrávkami originálu / MAME.
- (2026-12-11) FB-01: pořadí bloků operátorů v hlasu bráno jako sloty OPM (M1, M2,
  C1, C2 = OP4, OP3, OP2, OP1); Edisyn uvádí jen „obrácené pořadí“. Ověřit na reálné
  bance (špatné pořadí = zaměněné modulátory / nosiče u algoritmů 1–4). Typ a znaménko
  key level scaling a „adjust TL“ se ignorují; bit 7 bajtu operátoru +5 se bere
  jako AM enable (Edisyn: carrier / AM flag).
- (2026-12-11) ymfm 81aec25: pevná frekvence OPZ opravena v `tx81zymfm.cpp` (krok
  fáze 1024× malý, viz ACRSynth_internals.md). Při aktualizaci ymfm ověřit, zda
  oprava není v upstreamu (pak makro odstranit) – host test „pevná frekvence“.

## new features
- (2026-12-11) LFO delay (LFD), portamento (PORT, full time / fingered), pitch EG
  (DX21 PR/PL), breath / foot controller (BC, FC), aftertouch – data se čtou,
  engine je zatím nepoužívá.
- (2026-12-11) TX81Z performance (PMEM/PCED: 8 instrumentů, multitimbrálně, split /
  dual) – jen jeden hlas pro všechny kanály.
- (2026-12-11) Bank select (CC 0 / 32) = výběr banky; zatím jen tlačítko 1.
- (2026-12-11) Parametrové zprávy SysEx (`F0 43 1n 12/13 pp vv F7`) pro editaci
  hlasu z editoru (Edisyn) – teď jen celé hlasy a banky.
- (2026-12-11) Druhé LFO OPZ a šum (0x0F) nepoužité.

## recommended
- (2026-12-23) **Varianta reface DX – blokováno licencí.** PicoFaceDX (PicoVintageSynthCollection, snapshot `archive/src/picovintage/`, commit 523cf0d) je port projektu [copych/RDX-Reface-DX-emu](https://github.com/copych/RDX-Reface-DX-emu) (ESP32, poslední commit c37c7f7 z 21. 9. 2026). Upstream **nemá žádnou licenci** (GitHub API `license: null`, žádný `LICENSE` v kořeni, soubory jádra `RDX_*.h` a `fx_*.h` bez hlaviček; licence mají jen přibalené knihovny USB MIDI). PicoFaceDX ho vydává jako GPL-3 s poznámkou „copyright is shared with its authors“ a v tabulce licencí uvádí „see that project“ – udělení licence autorem originálu tedy chybí. Tovární presety (32 hlasů) jsou navíc převedené z továrních `.syx` Yamaha. **Nic se nepřevzalo.** Možnosti: (a) požádat autora copych o licenci (issue na GitHubu) a pak převzít PicoFaceDX; (b) vlastní 4op FM jádro podle veřejného Yamaha reface DX Data List (12 algoritmů, feedback ±, efekty) bez cizího kódu, s vlastní sadou presetů; (c) nedělat (máme DX7 a TX81Z).
- (2026-12-11) **Banky:** volně šiřitelné banky TX81Z / FB-01 s jasnou licencí se
  nenašly; tovární ROM banky Yamaha (TX81Z „A–D“, FB-01 ROM) jsou chráněné. Pokud
  uživatel nějaké má, nahrát do `SD:tx81z/` (ne do gitu); případně archivovat do
  `archive/banks/tx81z/` s README (zdroj, licence).
- (2026-12-11) Hlasitost: jedna nota sinus = −16 dBFS při hlasitosti 100; 8 not
  Organ velocity 127 špička 0,53 (OPZ). Po poslechu porovnat s ostatními enginy a
  případně upravit `[tx81z] gain`.

## optimalization
- (2026-12-11) Zátěž: bez not 8–9 ms / 1 s na PC (čip + převzorkovač 32 odboček
  běží pořád), s 8 notami ~25 ms (ymfm 8 kanálů × 4 operátory). Možnosti:
  méně odboček (24), generovat jen aktivní kanály (ymfm už přeskakuje neaktivní),
  OPP bez převzorkování na 62,5 kHz nelze (pevný výstup 48 kHz).

## deník
- 2026-12-11: engine vytvořen (podsession), host test ALL OK, Windows build OK.
- 2026-12-23: rešerše varianty reface DX (PicoFaceDX) – zastaveno, upstream bez licence (viz recommended).
