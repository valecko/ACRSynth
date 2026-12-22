# TODO – GUS (Gravis UltraSound, GF1 a InterWave z 86Boxu)

## bugs / neověřeno
- (2026-12-18) ~~**Skutečná sada patchů neověřena**~~ – **hotovo 2026-12-19:**
  freepats 2006-02-19 (Debian `freepats_20060219.orig.tar.gz`, archiv
  `archive\banks\gus\`, rozbaleno `out\win\gus\`): zní všech 128 položek
  `freepats.cfg` i 170 položek `crude.cfg`, úroveň doladěna na AWE32 (výstup
  +17 dB). Zbývá poslech (obálky, bicí, ladění nástrojů) – GUI v podsession
  nespouštím; WAV `out\gus\gus_freepats.wav`, `gus_crude.wav`.
- (2026-12-18) **Původní sada Gravis** (`ULTRASND\MIDI\*.pat` + `ultrasnd.ini`
  z instalačních disket) není volně šiřitelná – jen z vlastní karty uživatele;
  neověřeno.
- (2026-12-18) **Pi 3 neověřeno:** zátěž z logu („Render load …“, každých 10 s),
  odhad 5–10 % jádra pro 32 hlasů; zvuk, OLED, doba načtení sady (celá sada se
  při výběru varianty čte ze SD do RAM Pi – freepats ~30 MB, několik sekund).
- (2026-12-18) Windows exe neposlechnuto (GUI se v podsession nespouští).

## recommended
- (2026-12-18) Tremolo se uplatní jen při stojící rampě (držený sustain, hlas bez
  obálky) – jako ovladač Gravis, ale TiMidity ho počítá i během obálky.
- (2026-12-18) Uvolnění u vzorků s obrácenou / obousměrnou smyčkou bez obálky:
  konec smyčky se zruší a vzorek dohraje dopředu; ověřit se skutečnými patchi.
- (2026-12-18) Časování obálek (rychlost rampy registru 0x06) se mění s počtem
  hlasů jako na kartě (rampa běží na kmitočtu čipu) – autentické, ale při
  `voices = 32` jsou obálky o ~2,3× pomalejší než při 14. Zvážit přepočet.
- (2026-12-18) Tabulka názvů programů GM je další kopie (AWE32, OPL4,
  AudioPCI) – sloučit.
- (2026-12-18) `gf1.c` je ručně vybraná část `snd_gus.c` (ne skript jako u
  AWE32). Při novém commitu 86Boxu porovnat funkce `gus_write`/`gus_read`
  (větve 0x302–0x305) a `gus_poll_wave` ručně.

## new features
- (2026-12-18) ~~**InterWave (GUS PnP, AMD AM78C201)**~~ – **částečně hotovo
  2026-12-21:** rozšířený režim čipu podle 86Boxu (registry 0x10–0x1D, 24bitové
  adresy, 44,1 kHz, LFO v RAM, panorama útlumem, ROM a u-law hlasy) a varianta
  `IW <sada>` s patchi `.pat` (32 hlasů, 8 MB RAM, vibrato / tremolo z LFO),
  klíč `[gus] interwave`. Zbývá níže (FFF/DAT, IWROM.BIN).
- (2026-12-21) **Sady InterWave `.FFF`/`.DAT`:** formát FFFF (RIFF-like chunky
  `PROG`/`PTCH`/`LAYR`/`WAVE`/`ENVP`, vícevrstvé programy s rozsahy velocity,
  obálky s body) není v archivu – 86Box ho nemá (dělá ho ovladač). Potřeba
  stáhnout (se svolením uživatele) dokumentaci InterWave SDK / „InterWave
  Patch File Format“ nebo zdroj s parserem (např. alsa-lib `src/instr/iwffff.c`,
  GPL/LGPL) a pak loader vedle `CGusPatchSet` + přehrávač vrstev.
- (2026-12-21) **GM sada z ROM `IWROM.BIN`:** čip ROM hlasy umí (režim hlasu
  0x80, test se syntetickou ROM), ale definice programů v ROM jsou ve formátu
  FFFF (hlavička ROM + programy) – závisí na položce výše. ROM není šiřitelná,
  jen z karty uživatele; pak `[gus]` cesta k ROM, `CPanel::NeedFor` jen pokud
  by bez ní varianta nešla (s `.pat` jde).
- (2026-12-21) **InterWave efektové hlasy** (dozvuk / chorus přes efektové
  akumulátory, registry 0x11/0x12, 0x14, 0x16, 0x1D): 86Box je jen ukládá.
- (2026-12-18) Banky TiMidity jiné než `bank 0` / `drumset 0` (GS varianty,
  CC 0) – teď se přeskočí.
- (2026-12-18) ~~Patch větší než 1 MB se nenahraje (nehraje)~~ – **vyřešeno
  2026-12-19:** RAM se plní po jednotlivých vzorcích (9 patchů freepats má přes
  1 MB). Odchylka od ovladače Gravis, který nahrával celé patche.

- (2026-12-21) InterWave: 16bitový vzorek delší než 256 kB loader stále převádí
  na 8 bitů (omezení banky GF1, sada je společná pro obě varianty); InterWave
  by ho zvládl celý – převádět až v přehrávači pro GF1.
- (2026-12-21) InterWave: LFO čipu je trojúhelník (TiMidity sinus) a tremolo
  jde souměrně nahoru i dolů kolem úrovně obálky (TiMidity jen dolů); vibrato
  na nízkých notách hrubší (výstup LFO je celé číslo přičtené k FC).
- (2026-12-21) InterWave neověřen poslechem ani na Pi 3 (odhad zátěže 15–25 %
  jádra pro 32 hlasů při 44,1 kHz; PC 2,1 % reálného času).

## optimalization
- (2026-12-18) GF1 počítá hlasitost a panoramu v `double` pro každý vzorek a
  hlas; při vysoké zátěži na Pi převést na `float`.
- (2026-12-18) Výstup čipu se lineárně převzorkuje na `sample_rate`; při
  14 hlasech (44 100 Hz) a výstupu 44 100 Hz by šlo vynechat.

## deník
- (2026-12-21) InterWave v podsession: rozšířený režim čipu podle 86Boxu (s
  opravami LFO), varianta `IW`, klíč `interwave`, host test části 5–6 a
  freepats v obou režimech, kontrola překladu pro aarch64. FFF/DAT a IWROM.BIN
  nehotové (chybí formát).
- (2026-12-19) Test s freepats: RAM po vzorcích místo patchů, výstup +5 dB,
  v testu kontrola, že zní každý program a bicí nástroj sady.
- (2026-12-18) Engine hotový v podsession: GF1 z 86Boxu, loader patchů
  (`ultrasnd.ini`, TiMidity `.cfg`), GM přehrávač se správou 1 MB RAM,
  integrace, host test se syntetickými patchi, Windows a Pi build (viz
  `TESTS_GUS.md`).
