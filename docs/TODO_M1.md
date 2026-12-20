# TODO – M1 (Korg M1, PicoFaceM1)

## bugs / neověřeno
- (2026-12-20) **S ROM neověřeno:** uživatel dodá ROM set do `archive\roms\m1\`
  (IC36–IC43, IC30, OS Rev 19, `M1preld.syx`), pak
  `powershell -ExecutionPolicy Bypass -File tests\m1\run_m1_test.ps1` převede
  ROM (`out\m1\rom\m1rom.bin`) a spustí část 3 testu: 200 presetů (ticho, NaN,
  špička), zátěž 16 hlasů s efekty, `out\m1\m1_demo.wav` k poslechu.
  Zkontrolovat i výpis konvertoru (odhadnuté hodnoty efektů).
- (2026-12-20) **Pi 3 neověřeno:** zvuk, OLED (název programu / kombinace,
  banka, hlasy), doba načtení `m1rom.bin` (4,3 MB) při startu, zátěž z logu
  („Render load …“, odhad 15–25 % jádra s efekty), přepnutí banky `.syx`.
- (2026-12-20) Windows exe neposlechnuto (GUI se v podsession nespouští);
  `m1rom.bin` patří do `out\win\m1\`.
- (2026-12-20) Úroveň výstupu (× 2 jako PicoFaceM1) ověřit s ROM proti
  ostatním enginům (`m1_demo.wav`, RMS).

## new features
- (2026-12-20) Převod ROM přímo na desce (C++ port `m1_rom.py` +
  `m1_fx_tables.py`), aby stačilo nahrát ROM soubory na SD bez PC – port
  efektových tabulek je ~300 řádků aritmetiky firmwaru; ověřit bajt po bajtu
  proti `m1rom.bin` z Python konvertoru.
- (2026-12-20) Multitimbrální režim: timbry kombinací na vlastních MIDI
  kanálech (bajt 10 timbru), volba `[m1] channel_mode = omni | multi`.
- (2026-12-20) Bankové dumpy přes MIDI (4Ch 16 kB, 50h ~28 kB) – buffer SysExu
  mt32-pi má 6 400 B; buď větší buffer pro M1, nebo proudové zpracování.
- (2026-12-20) Knoby pro efekty (balance efektu 1 / 2): `refreshEffects` maže
  paměť zpoždění → nutná funkce jen pro balance bez rekonfigurace.
- (2026-12-20) Knoby i v kombinacích (kopie programů timbrů).
- (2026-12-20) Odpovědi SysEx (data load completed / error, dump request) –
  chybí MIDI výstup enginu v ACRSynth.

## recommended
- (2026-12-20) **Sjednotit s D-50 (PicoFaceD5)** po sloučení: oba enginy jsou
  z jedné kolekce, ale nesdílejí kód (M1 nepotřebuje `core/` kolekce).
  Společné by mohly být: převzorkování z nativního kmitočtu (M1 31 250 Hz, D-50
  32 000 Hz; tady kopie z CZ-101 – kandidát na sdílenou třídu `CResampler`),
  čtení `.syx` s více zprávami a 7bitové balení Korg/Roland se liší, a jeden
  README archivu `archive\src\picovintage\`.
- (2026-12-20) Číslo 56: ve větvi je `TSynth::M1` hned za Paulou (hodnota 47);
  po sloučení se 47–55 vloží před M1 do `TSynth`, `ENUM_SYSTEMDEFAULTSYNTH`,
  profilů `controllermap.cpp`, pole `Engines` v `controllermap_test.cpp` a
  seznamů v `mt32pi.cpp` / `win/hat.cpp`. **Hotovo 2026-12-20:** sloučeno do `main`, M1 = 56.

## optimalization
- (2026-12-20) Převzorkování 32 bodů stereo na 48 kHz (~3 M násobení/s):
  změřit jeho podíl na zátěži; 16–24 bodů by stačilo (signál M1 končí pod
  15,6 kHz).
- (2026-12-20) Paměť: `m1rom.bin` se při startu načte celý do RAM (4,3 MB)
  a pak zkopíruje do tabulek (dočasně 8,6 MB) – lze číst po částech.
