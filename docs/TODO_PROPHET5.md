# TODO – Prophet-5 / Six-Trak (engine 56)

## Ověřit (bugs / neověřeno)

- (2026-12-22) **Pi 3:** změřit zátěž z logu („Render load“) pro Prophet-5
  5 hlasů a Six-Trak 6 hlasů při 1× i 2× převzorkování; podle výsledku
  případně změnit výchozí `oversample` na 2 (odhad 36–66 % jádra).
- (2026-12-22) **Poslech** ve Windows exe a na desce: barva filtru,
  samooscilace, poly-mod, unison, hlasitost vůči ostatním enginům.
- (2026-12-22) Časy obálek Six-Trak (firmware se neemuluje – časy jsou
  odhadnuté) a mapování knobů obálek Prophet-5 na CV rate (`EgRateCV`)
  porovnat s nahrávkami originálu.

## New features

- (2026-12-22) Načítání továrních programů z SysEx / dumpů (Prophet-5 rev 3,
  Six-Trak) místo vlastních patchů.
- (2026-12-22) Velocity (volitelně na VCA / filtr), aftertouch.
- (2026-12-22) Multitimbrální režim Six-Trak (originál uměl 6 nezávislých
  stop sekvenceru / MIDI kanálů).

## Recommended (věrnost)

- (2026-12-22) Sync s BLEP (teď jen reset fáze – aliasing při 1×).
- (2026-12-22) Trojúhelník osc B / CEM3394 s BLAMP.
- (2026-12-22) Neideální autotune a vyvážení OTA (v_eq) jako v MAME.
- (2026-12-22) Šum MM5837 (LFSR) místo bílého šumu.

## Optimalization

- (2026-12-22) Pokud Pi nestíhá 2×: filtr CEM3320 v NEON pro 4 hlasy
  najednou, levnější tanh v mixeru.
