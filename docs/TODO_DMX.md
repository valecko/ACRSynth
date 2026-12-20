# TODO – DMX (Oberheim DMX, obvody z MAME)

## bugs / neověřeno
- (2026-12-20) **Bez EPROM neposlechnuto:** host test hraje jen syntetické
  vzorky (sinus). Po nahrání 15 vzorkových EPROM do `archive\roms\dmx\`
  (jména v `sdcard/dmx/README.txt`) spustit `tests\dmx\run_dmx_test.ps1` –
  část 3 ověří CRC a zapíše `out\dmx\dmx_roms.wav` (všech 24 zvuků po sobě,
  kit DMX keys); poslechnout a porovnat s nahrávkami DMX (hlasitosti režimů,
  ladění tomů, délka hi-hatu, ride / crash z poloviny EPROM činelu).
- (2026-12-20) **Předpoklad „číslo tlačítka = režim spuštění“** (Bass 1 = TR0
  = nejtišší, Bass 3 = TR0+TR1 = plný Iref; Tom 1 = režim 1 = nejvyšší; Ride
  = druhá polovina EPROM činelu) neověřen proti firmwaru / manuálu DMX. Kdyby
  byl jinak, stačí přehodit tabulku zvuků v `dmxcore.cpp`.
- (2026-12-20) **Pi 3 neověřeno:** zvuk, OLED (kit, poslední zvuk, hrající
  karty), hláška „Missing DMX ROMs“ a `CPanel::NeedFor` bez EPROM, zátěž
  z logu („Render load …“, odhad 15–30 % jádra při všech kartách).
- (2026-12-20) Windows exe neposlechnuto (GUI se v podsession nespouští).

## recommended
- (2026-12-20) **Filtry Sallen-Key nad 8 kHz:** bilineární biquady s
  předzkreslením na fc (stejně jako `filter_biquad` v MAME při 48 kHz) mají
  proti analogovému obvodu výrazně nižší přenos: „high“ 8 kHz 0,51 (analog
  0,76), 16 kHz 0,11 (analog 0,70); „low“ 8 kHz 0,64 (analog 0,93). Příčina:
  třetí stupeň má fc 10–16 kHz s Q 7,6 blízko Nyquistu. Pokud bude DMX znít
  tupě, počítat filtry na 2× převzorkovaném signálu nebo navrhnout biquady
  podle analogového přenosu (např. vyrovnání magnitudy). Výpočet:
  `tests/dmx/dmx_wav_test.cpp` (část 1) a Python ve `TESTS_DMX.md`.
- (2026-12-20) Lineární interpolace DAC místo zero-order hold mírně utlumí
  výšky proti originálu (hold má sin(x)/x) – v kombinaci s filtry výše
  porovnat s MAME `obdmx` na stejných EPROM.
- (2026-12-20) Pokud se ukáže, že kernel Pi nemá ve FPCR zapnuté
  flush-to-zero, prověřit denormály i v LinnDrumu: host test LinnDrum se
  s FTZ zrychlí z 4,3 % na 3,4 % jádra PC (DMX měl ×2,5, opraveno
  přeskočením ustálených biquadů).

## new features
- (2026-12-20) Metronom (karta v MAME má klik) – pro automat ovládaný z MIDI
  nemá smysl, jen pokud by se emuloval sekvencer.
- (2026-12-20) Volitelně panorama v kitu (dnes pevné `MIX_RESISTORS` nebo
  mono) a výstupy jednotlivých karet.
- (2026-12-20) Alternativní EPROM (DMX měl vyměnitelné čipy, MAME uvádí
  různé verze) jako varianty: složky v `dmx/<sada>/`.

## optimalization
- (2026-12-20) 3 biquady na kartu jsou většina zátěže; při hraní ≥ 6 karet
  na Pi nad 30 % jádra zvážit sloučení do jednoho filtru 6. řádu v kaskádě
  SOS s NEON (4 karty paralelně).
