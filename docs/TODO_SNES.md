# TODO – SNES (Super Nintendo S-DSP, vzorky BRR v 64 KB)

## bugs / neověřeno
- (2026-12-20) **Pi 3 neověřeno:** zvuk, OLED (program, zdroj vzorků, echo,
  hlasy), doba převodu SoundFontu ze SD karty (PC 0,3–0,7 s; Pi odhadem
  5–15 s, čtení 1–30 MB ze SD), zátěž z logu („Render load …“, odhad
  25–50 % jádra), paměť (SoundFont se čte celý do RAM, limit 256 MB).
- (2026-12-20) Windows exe neposlechnuto (GUI se v podsession nespouští);
  poslech jen přes WAV z host testu (`out\snes\snes_*.wav`).
- (2026-12-20) `SetVariant` převádí SoundFont v hlavním vlákně (UI) a teprve
  výměnu banky dělá pod zámkem; během převodu hraje stará banka. Ověřit, že
  několikasekundový převod na Pi nevadí MIDI / OLED (případně zobrazit
  „Converting…“).
- (2026-12-20) `GetPresetName` čte název z banky bez zámku (jako GUS/Paula);
  stará banka se maže až po výměně pod zámkem, souběh je jen teoretický.

## new features
- (2026-12-20) Složka vlastních vzorků `.brr` (s hlavičkou smyčky, formát
  ze SNES ripů / AddMusicK) jako další varianta – nástroj = soubor, bez
  převodu. Neudělané (není levné kvůli mapování na GM).
- (2026-12-20) Pitch modulace (PMON) čipu – MIDI vrstva ji nepoužívá; mohla
  by být pro efekty (např. CC na kanál = modulace předchozím hlasem).
- (2026-12-20) Víc vzorků na rodinu GM při volném místě (např. piano a
  e-piano zvlášť, smyčce a pizzicato), priorita podle důležitosti programu.
- (2026-12-20) Volba, které programy dostanou vlastní vzorek (`[snes] programs
  = 0,24,48…`) – uživatel si sestaví „soundtrack“ jako hry.
- (2026-12-20) Uložení převedené banky na SD (64 KB obraz ARAM + nástroje),
  aby se SoundFont nepřeváděl při každém výběru.

## recommended
- (2026-12-20) Úroveň: VOL hlasu max. 56 (čip ořezává součet hlasů na 16 bitů
  před MVOL); 8 hlasů varhan s velocity 100 je pod 0,98. Po poslechu na desce
  případně doladit `VoiceVolumeMax` / `EchoVolumeMax` v `snescore.cpp` nebo
  `[snes] gain`.
- (2026-12-20) Převod ADSR ze SF2 je přibližný (útok lineární, pokles a
  sustain podle tabulky period); u některých SoundFontů může nástroj znít
  kratší / delší než v originále.
- (2026-12-20) Výběr reprezentanta rodiny je pevný (např. program 1, 25,
  41…); zvážit výběr podle „nejlépe znějícího“ regionu (nejdelší smyčka).

## optimalization
- (2026-12-20) Přesný `SPC_DSP` stojí 2–4 % reálného času na PC (odhad
  Pi 3 25–50 %). Pokud by na desce nestačil: „fast DSP“ ze snes_spc
  (`fast_dsp/`, v archivu) nebo vlastní zjednodušení (bez přesného časování
  registrů po taktech).
- (2026-12-20) Převzorkování při převodu (okénkovaný sinc, `sin` na každý
  koeficient) a kodér BRR (hrubá síla 4 filtry × 13 posunů) – na Pi zrychlit
  tabulkou sinc a dřívějším ukončením, pokud bude převod příliš pomalý.

## Deník
- 2026-12-20: engine vytvořen (podsession `engine-snes`), host test
  `tests/snes`, Windows build. Pi 3 neověřeno.
