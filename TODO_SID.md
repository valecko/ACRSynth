# TODO – SID (Commodore 64, reSIDfp)

## bugs / neověřeno
- (2026-12-09) **Pi 3 neověřeno** (kernel se nestavěl, zákaz buildů pro Pi):
  `Kernel.mk` ověřen jen překladem objektů se stejnými přepínači
  (`tests/sid/check_aarch64.sh`), ne linkem. Na desce zkontrolovat: zátěž z logu
  („Render load …“, odhad 45–70 % jádra u 6581), čas startu („tables N ms“,
  odhad 3–6 s), zvuk obou modelů, OLED, přepnutí varianty za hry, paměť (~10 MB).
- (2026-12-09) Poslechem neověřeno (jen host test a selftest): úroveň vůči
  ostatním enginům (`gain`), charakter presetů, bicí, Sync / Ring na 6581 vs 8580.
- (2026-12-09) **ADSR delay bug** zůstává u hlasu, který ještě doznívá: rychlé
  opakování not (rychleji než release + 40 ms) nebo krádež hlasu může začít notu
  až o ~33 ms později. Mono programy (Sync, Ring, Arp) to obcházejí legatem, ale
  nový stisk těsně po puštění se může zpozdit. Řešení bez zásahu do emulace není
  (reSIDfp nezveřejňuje LFSR obálky); případně patch reSIDfp „reset rate counter“
  jako volba `[sid] adsr_bug_fix`.

## recommended
- (2026-12-09) Start: `SID()` počítá tabulky filtru 6581 i 8580 v konstruktoru
  (PC ~0,5 s, Pi 3 odhad několik sekund) při každém zapnutí, i když engine není
  vybraný. Zvážit odložený start (podobně `TODO_SC55.md`, `TODO_OPL4.md`) nebo
  uložení tabulek na SD po prvním výpočtu.
- (2026-12-09) Arpeggio hraje vzestupně krokem 1 snímek; doplnit směr (dolů,
  nahoru-dolů) a oktávy (CC nebo program).
- (2026-12-09) Velocity: SID nemá hlasitost hlasu – teď mění výdrž a hloubku
  otevření filtru. U bicích (S = 0) velocity nemá vliv.
- (2026-12-09) Filtr je společný pro 3 hlasy: posun cutoff (Saw Bass, Saw Brass)
  se restartuje s každou notou i pro ostatní znějící hlasy (jako na C64).

## new features
- (2026-12-09) Varianta **2× SID** (6 hlasů, stereo) – zatím ne kvůli zátěži
  (2× ~85 ms / 1 s na PC). Možné, pokud se na Pi 3 ukáže rezerva, nebo s 8580
  (~65 ms) a filtrem jen na jednom čipu.
- (2026-12-09) Více programů / uživatelské programy (soubor na SD), SysEx pro
  přímý zápis registrů SIDu (přehrávání C64 hudby z PC).
- (2026-12-09) Volba `[sid] sampling = resample` (sinc, vyšší kvalita, +30 ms).
- (2026-12-09) Volby reSIDfp: `combined_waveforms` (average / weak / strong),
  kondenzátory 6581 (2200 / 470 / 330 pF), filter curve / range.

## optimalization
- (2026-12-09) Zátěž je dána emulací cyklus po cyklu (985 tis. cyklů/s, i v
  tichu). Možnosti: `clockSilent()` nebo vynechání `clock()`, když všechny hlasy
  jsou připravené (nulová obálka, vlna 0) – v tichu ušetří skoro vše; pozor na
  doběh filtru a DC blocker.
