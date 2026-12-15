# TODO – ENSONIQ (VFX / VFX-SD / SD-1 / SD-1 32; 68000 + ES5505 + ES5510 z MAME)

## bugs / neověřeno
- (2026-12-15) **Pi 3 neověřeno.** Kernel se nestavěl, proběhla jen kontrola
  `tests/ensoniq/check_aarch64.sh`. Na desce ověřit:
  - start s ROM v `SD:ensoniq/<model>/` (log „VFX running … boot … ms“);
  - **dobu náběhu** (odhad 2–3 s na model, blokuje start ACRSynth);
  - **zátěž** z logu („Render load …“ každých 10 s). Odhad bez ESP je 35–65 %
    jádra, s ESP (`effects = on`) 100–230 %, tedy nestíhá;
  - zvuk, OLED (program, model, hlasy), presety a modely tlačítky, SysEx
    `F0 7D 03 28 F7`, knoby K1–K4 a F9.
- (2026-12-15) **Windows:** `ACRSynth 2026-12-15 11-32.exe` se nespouštělo (GUI jen se svolením uživatele).
  Ověřit zvuk, přepnutí modelu (ticho po dobu náběhu), stav bez ROM `Missing
  Ensoniq ROMs` / `ROMs -> ensoniq/<mod>/`.
- (2026-12-15) **Poslech:** WAVy `out/ensoniq/ensoniq_<model>.wav` nikdo
  neposlouchal. Test měří jen ladění, úroveň a ořez. Porovnat s MAME
  (`mame vfx`) a nahrávkami; MAME vede všechny modely jako IMPERFECT_SOUND.
- (2026-12-15) **Knoby K2 breath (CC 2) a K3 foot (CC 4) neověřeny.** Zda je
  firmware zpracuje, záleží na programu (modulační zdroje). Host testem změřit
  vliv CC 1, 2, 4 a 64 na výstup a profil v `controllermap.cpp` případně upravit.
- (2026-12-15) **Úroveň výstupu:** jedna nota má špičku 0,06–0,18, `gain` 2,0
  je odhad. Srovnat hlasitost s ostatními enginy na desce.
- (2026-12-15) **Při sloučení s Home Keys (39):** v `include/synth/synth.h` je
  `HomeKeys, // 39` jen jako zástupce (bez enginu) a v `config.h` `ENUM(HomeKeys, homekeys)`, aby čísla seděla s `TSystemDefaultSynth`; v `controllermap.cpp` je pro 39
  prázdný profil (nahradit profilem Home Keys); v `controllermap_test.cpp`
  seznam názvů obsahuje „Home Keys“. Zkontrolovat i `win/hat.cpp` (seznam
  `Order`, smyčka `CurrentSynthID` do `TSynth::Ensoniq`) a `README_ACRSynth.md`.

## optimalization
- (2026-12-15) **ESP (ES5510) je nejdražší část** (~10 % reálného času na PC navíc,
  90 instrukcí na vzorek). Návrhy:
  - odstranit modulo v každé instrukci (ukazatele paměti a DRAM);
  - předdekódovat program ESP do tabulky operací při zápisu instrukce;
  - přeskočit NOP;
  - nebo nahradit ESP vlastním dozvukem / chorusem podle parametrů programu.
- (2026-12-15) **Náběh ~9 s emulovaného času** se počítá při každém startu a
  přepnutí modelu. Možnosti:
  - uložit snímek stavu po náběhu (RAM + registry) na SD a příště ho jen načíst;
  - nebo startovat engine až při prvním výběru.
- (2026-12-15) **68000 běží i v tichu** (firmware obsluhuje panel a časovač).
  Změřit podíl CPU proti OTIS a případně zkrátit krok emulace.

## new features
- (2026-12-15) **NVRAM na SD:** uložit RAM programů (uživatelské programy, globální
  nastavení) při změně a načíst ji při startu, místo reinicializace na tovární.
- (2026-12-15) **Disketa (modely SD):** WD1772 + obrazy disket `.img` z SD karty
  (sekvence, banky programů). MAME má `wd_fdc` a formát `esq16_dsk`.
- (2026-12-15) **KT-76** (esqkt.cpp: 68EC020 + ES5506 + ES5510 ESP2), ROM jsou
  archivované v `archive/roms/ensoniq/kt76.zip`.
- (2026-12-15) **Informační displej:** zobrazit celý VFD 2 × 40 znaků
  (`CEnsoniqCore::GetDisplayRow`, atributy `GetDisplayAttr`). Potřebuje rozšířit
  `CInfoScreen::TStatus` o text enginu (společný soubor, řeší hlavní session).
- (2026-12-15) **Tlačítka panelu z MIDI** (např. CC nebo SysEx ACRSynth →
  `CEnsoniqCore::PressButton`): editace programů, MULTI, volba ROM/INT/CART bank.
