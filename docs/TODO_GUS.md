# TODO – GUS (Gravis UltraSound, GF1 z 86Boxu)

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
- (2026-12-18) **InterWave (GUS PnP, AMD AM78C201):** 86Box ho má v `snd_gus.c`,
  ale rozšířený režim potřebuje ROM `IWROM.BIN` (GM sada v ROM karty, není
  šiřitelná), 32 hlasů s LFO v RAM, další registry a jiný ovladač (soubor
  `.FFF`/`.DAT` místo `.pat`). Nevypadlo to snadno – samostatná práce.
- (2026-12-18) Banky TiMidity jiné než `bank 0` / `drumset 0` (GS varianty,
  CC 0) – teď se přeskočí.
- (2026-12-18) ~~Patch větší než 1 MB se nenahraje (nehraje)~~ – **vyřešeno
  2026-12-19:** RAM se plní po jednotlivých vzorcích (9 patchů freepats má přes
  1 MB). Odchylka od ovladače Gravis, který nahrával celé patche.

## optimalization
- (2026-12-18) GF1 počítá hlasitost a panoramu v `double` pro každý vzorek a
  hlas; při vysoké zátěži na Pi převést na `float`.
- (2026-12-18) Výstup čipu se lineárně převzorkuje na `sample_rate`; při
  14 hlasech (44 100 Hz) a výstupu 44 100 Hz by šlo vynechat.

## deník
- (2026-12-19) Test s freepats: RAM po vzorcích místo patchů, výstup +5 dB,
  v testu kontrola, že zní každý program a bicí nástroj sady.
- (2026-12-18) Engine hotový v podsession: GF1 z 86Boxu, loader patchů
  (`ultrasnd.ini`, TiMidity `.cfg`), GM přehrávač se správou 1 MB RAM,
  integrace, host test se syntetickými patchi, Windows a Pi build (viz
  `TESTS_GUS.md`).
