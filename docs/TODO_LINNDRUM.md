# TODO – LinnDrum (Linn LM-2, obvody z MAME)

## bugs / neověřeno
- (2026-12-20) **Bez EPROM neposlechnuto:** host test hraje jen syntetické
  vzorky (sinus). Po nahrání EPROM do `archive\roms\linndrum\` spustit
  `tests\linndrum\run_linndrum_test.ps1` – část 3 ověří CRC a zapíše
  `out\linndrum\linndrum_roms.wav` (všech 23 zvuků); poslechnout a porovnat
  s nahrávkami LinnDrum (hlasitosti skupin, ladění tomů, délka hi-hatu).
- (2026-12-20) **Pi 3 neověřeno:** zvuk, OLED (kit, poslední zvuk, hrající
  jádra), hláška „Missing LinnDrum ROMs“ a `CPanel::NeedFor` bez EPROM,
  zátěž z logu („Render load …“, odhad 15–30 % jádra při všech hlasech).
- (2026-12-20) Windows exe neposlechnuto (GUI se v podsession nespouští).
- (2026-12-20) Předpoklad „1 = hlasitější varianta“ (Bass 1, Ride 1, Hihat 1…
  = latch s bitem 1) neověřen proti firmwaru / manuálu LM-2.

## new features
- (2026-12-20) Klik metronomu a pípání (v MAME jsou, tady vynechané) – pro
  bicí automat ovládaný z MIDI nemají smysl, jen pokud by se emuloval
  sekvencer.
- (2026-12-20) Volitelně panorama a hlasitosti skupin uložené v kitu
  (dnes jen dva pevné rozestavy: střed / stereo).
- (2026-12-20) Alternativní sady EPROM (LinnDrum měl vyměnitelné čipy, např.
  jiné virbly a basy) jako varianty: složky v `linndrum/<sada>/`.

## recommended
- (2026-12-20) Porovnat zjednodušený VCF (4pólový TPT + tanh) s MAME
  `va_vcf` / `cem3320` na stejných vzorcích (bass, tomy) – v MAME se dá
  pustit `linndrum` s EPROM a nahrát WAV.
- (2026-12-20) Lineární interpolace DAC místo zero-order hold mírně utlumí
  výšky proti originálu (hold má sin(x)/x). Pokud bude znít „tupě“, zkusit
  hold + převzorkování.

## optimalization
- (2026-12-20) Mix 15 kanálů s DC blokem a výstupní propustí běží pro každý
  vzorek i u tichých kanálů – lze přeskočit kanály, jejichž jádro nehraje a
  stav filtru je pod prahem (jako VCF).
