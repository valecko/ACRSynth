# TODO – JV880 (engine Roland JV-880 / Mini-JV880)

Engine se překládá jen s `JV880=1` (lokální build) – licence Nuked-SC55 není
slučitelná s GPLv3, kernel s JV-880 se nesmí šířit.

## bugs

- (žádné známé)

## optimalization

- **Výkon na Pi 3** (navrženo 2026-12-07, hlavní riziko): emulace MCU + PCM stojí
  na PC 0,23 s CPU na 1 s zvuku, Pi 3 je řádově 5–10× pomalejší. Nejdřív změřit na
  desce. Pokud nestíhá: rozdělit MCU a PCM na dvě jádra jako Mini-JV880 (mt32-pi
  má volné jádro 3), případně vynechat převzorkování (výstup 32 kHz).

## new features

- **Ukládání NVRAM** (navrženo 2026-12-07): úpravy patchů a nastavení žijí jen do
  restartu; NVRAM se zapisuje na SD jen po tovární inicializaci. Uložit např. na
  povel (SysEx / menu) nebo při přepnutí enginu.
- **Ovládání panelu** (navrženo 2026-12-07): dnes jen PATCH/PERFORM (tlačítko 2).
  Další tlačítka a enkodér JV-880 by šly mapovat na MIDI CC nebo menu ACRSynth.
- **Ověřit nativní vzorkovací frekvenci** (navrženo 2026-12-07): A4 vyšlo 443 Hz
  (+0,7 %). Buď rozladěný patch, nebo emulátor nedává přesně 32 kHz – změřit na
  patchi bez rozladění (sinus / test tone) a případně upravit převzorkování.

## deník

- 2026-12-07: engine JV-880 (Mini-JV880 `126bf6e`) za přepínačem `JV880=1`,
  tovární inicializace NVRAM emulovanými tlačítky, test na PC OK.
