# TODO – Tape (Mellotron / Chamberlin)

## bugs / neověřeno
- (2026-12-10) **Pi 3 neověřeno** (kernel se nestavěl, jen `tests/tape/check_aarch64.sh`):
  zátěž z logu („Render load …“ každých 10 s hry; PC ~19 ms / 1 s s 35 pásky, odhad
  Pi 3 10–25 % jádra), doba načtení sady z SD („Set … loaded in … ms“), paměť, zvuk
  presetů, OLED (preset, sada, zbývající pásek), přepínání sad tlačítkem 1 (UI stojí
  po dobu načítání), N/A bez sady (`No tape samples`, `WAV -> tape/<set>/`), SysEx
  `F0 7D 03 1E F7`, knoby a táhla z klávesnice.
- (2026-12-10) ~~Skutečné vzorky Mellotronu nevyzkoušeny~~ – **realizováno 2026-12-15**:
  Sonic Bloom #1–#3 (23 sad) načteny host nástrojem `tests/tape/tape_scan.cpp`,
  pojmenování, rozsah, úrovně a výška OK. Zbývá poslech (`out/tape_scan/*.wav`) a Pi.
- (2026-12-15) Soubory reálných sad mají 6–8 s, tedy kratší než pásek 8 s: nota končí
  koncem vzorku (stažení 20 ms), ne páskem. Poslechem ověřit, jestli konec nezní
  useknutě; případně delší stažení na konci vzorku.
- (2026-12-15) M300B a Woodwinds mají brum 50/60 Hz z nahrávek – případně volitelná
  horní propust (např. 80 Hz) v enginu.
- (2026-12-23) **Přibalené pásky CC BY (PicoFaceMT) – poslech a Pi:** host test OK
  (`tape_scan`, `check_ccby_sets.py`), neposlechnuto. Ověřit: švy smyček (~1 s,
  opakují se do 12 s) neznějí jako pulz, transpozice ±2 půltóny mezi 12 nahrávkami
  nezní skokově, M400 Cello o oktávu níž (záměr nahrávky), start Tape s výchozí sadou
  `MKII Flute` na Pi (doba načtení 6,3 MB z SD), ukázky `scratchpad`/`out/tape_scan`.
  Hlavní session musí spustit `tools/install_banks.py`, aby se sady dostaly do `out\`.
- (2026-12-23) Mapování kláves u přibalených pásků: engine bere nejbližší nahrávku
  (při shodě nižší), PicoFaceMT pevné zóny po třech klávesách – na některých
  klávesách jiná nahrávka. Kdyby to bylo slyšet: podpora rozsahu kláves (např. z
  bloku `smpl`/názvu `G#2 (G2-A2)`) nebo převodník rozkopíruje nahrávky na 35 kláves.
- (2026-12-10) **Poslech:** host test měří ladění, kolísání, délku pásku, úrovně;
  hloubky wow / flutter, náběh a presety jsou nastavené „od stolu“ – poslechem doladit
  (`out/tape_demo.wav`, `out/tape_synthetic.wav`, `out\win\selftest\*_Tape*.wav`).
- (2026-12-10) Kradení hlasu při 35 hrajících páscích přepíše hlas bez stažení
  (možné lupnutí); stejná klávesa se dohrává 20 ms stažením.

## new features
- (2026-12-10) **Míchání dvou sad** (Mellotron M400 / MkII: přepínač stanic mezi
  stopami A/B/C mísí sousední stopy) – preset nebo knob „blend“ s druhou sadou
  (2× paměť).
- (2026-12-10) Návrat pásku: na originálu se pásek po puštění vrací (~0,3 s), krátce
  znovu stisknutá klávesa začne uprostřed. Teď vždy od začátku.
- (2026-12-23) Smyčky ze `smpl` v enginu (smyčku hrát místo rozvinutí): přibalené pásky
  by na SD zabraly 7,9 MB místo 63,5 MB a v RAM ~1,7 MB místo 13,5 MB na sadu.
  Převodník už smyčku do `smpl` zapisuje.
- (2026-12-10) Smyčky: Chamberlin Rhythmate / „Mellotron rhythms“ – smyčkové pásky
  (bicí, doprovody) by potřebovaly smyčku nebo délku pásku podle souboru.
- (2026-12-10) Sada jako jeden soubor (např. SFZ z DecenTronu): čtení `.sfz` (regiony
  s `key` / `pitch_keycenter`) místo pojmenování souborů.

## recommended
- (2026-12-10) Načítání sady blokuje UI (sekundy na Pi). Případně načítat po
  souborech na pozadí (sada nastupuje postupně) nebo zobrazit `Loading…`.
- (2026-12-10) Saturace je na součtu hlasů (levnější); na originálu je v každém
  pásku zvlášť. Při poslechu porovnat, případně per-voice.

## optimalization
- (2026-12-10) Vzorky jsou int16 mono 48 kHz bez komprese (~27 MB na sadu). Při
  nedostatku paměti: uložit při původním kmitočtu (44,1 kHz) a přepočítat poměr.

## deník
- (2026-12-10) Engine vytvořen: jádro, wrapper, integrace, host test, selftest Windows.
- (2026-12-23) **Realizováno:** přibalená výchozí sada – 10 pásků Mellotronu M400S
  (Taijiguy, CC BY 4.0) z PicoFaceMT, převodník `tests/tape/make_ccby_sets.py`
  (volá `tools/install_banks.py`), `[tape] set = MKII Flute`, `CREDITS.txt` v sadách,
  `tape_scan` s odhadem f0 a úrovní, kontrola švů `check_ccby_sets.py`.
