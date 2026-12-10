# TODO – Bristol (emulace analogových syntezátorů)

## bugs / neověřeno
- (2026-12-10) **Pi 3 neověřeno** (kernel se nestavěl, jen `tests/bristol/check_aarch64.sh`):
  start (log „… poly voices, variant …, … KB in … ms“, ~2,4 MB paměti), zátěž z logu
  („Render load …“ každých 10 s hry; odhad ~5 % jádra na polyfonní hlas, 8 hlasů
  ~40 %, PC 4,5 ms / hlas / 1 s), zvuk všech 6 nástrojů, OLED (preset, nástroj,
  hlasy `3/8`), přepínání nástroje tlačítkem 1, SysEx `F0 7D 03 1F F7`, knoby a
  táhla z klávesnice. Při zátěži nad ~70 % snížit výchozí `voices`.
- (2026-12-10) **Poslech:** host test měří úrovně, ladění a ticho; zvuk presetů nikdo
  neposlouchal (`out/bristol/bristol_*.wav`). Hlavně ověřit filtry (Mini posílá typ
  4 = Huovilainen), chorus Juna, glide a mono chování (priorita vyšší noty,
  retrigger).
- (2026-12-10) Výchozí `detune = 25` (±2,6 centu na notu). Bristol má 100 (±10,5
  centu, náhodně + nebo − pro každou notu – akordy znatelně „rozladěné“). Po
  poslechu případně upravit.
- (2026-12-10) Zisk variant je vyrovnaný na medián noty A4 (−24 dB); hlasitost mezi
  presety jedné varianty se liší až o 40 dB (paměti Bristolu). Případně tabulka
  úrovní presetů (jako OB-Xd `program_levels.txt`).
- (2026-12-10) `printf` v `upstream/blo.c` (generování tabulek BLO při startu, nevkládá
  `bristol.h`) – na Pi jde do konzole newlib. Ověřit, že nic nevypisuje / nebrzdí
  start.

## recommended
- (2026-12-10) **Jména presetů:** paměti Bristolu nemají jména (`no name`), preset je
  `<nástroj> <číslo paměti>`. Po poslechu doplnit popisné názvy (tabulka v
  `gen_memories.py`).
- (2026-12-10) Voyager má v distribuci jen 1 paměť (s glide 3,5 s). Doplnit pár
  vlastních presetů (např. podle pamětí Minimoogu převedených na panel Voyageru) a
  uložit je jako `.mem` do `archive/banks/bristol/`.
- (2026-12-10) Paměti OB-X 0, 13, 14, 15 nemají v mixu oscilátor (šum / ticho) –
  vynechat nebo opravit, až se poslechem ověří.
- (2026-12-10) Knob K6 (uvolnění) u Minimoogu nic nedělá (Mini má jen přepínač
  Release). Případně přemapovat na přepínač (≥ 64 = zapnuto) nebo na sustain.
- (2026-12-10) Mono nástroje Bristolu jsou jednohlasé; ARP Odyssey je ve skutečnosti
  duofonní (`voices = 2` v Bristolu jako „-voices 2“ – vyzkoušet).

## new features
- (2026-12-10) Další emulace Bristolu (zdroj je v archivu): Prophet-52, Pro-One,
  Memory Moog, Poly-6 / Mono/Poly, Jupiter-8 (složité GUI se dvěma vrstvami), Arp 2600
  (patch kabely), Sonic 6, OB-Xa. Postup: kopie `bristol<x>.c` + operátorů do
  `upstream`, `brighton<X>.c`, řádek v `hostAlgos` / `guiApps` / `Variants`,
  paměti do `gen_memories.py`. Hammond ani DX ne (máme setBfree a Dexed).
- (2026-12-10) Arpeggiator / sekvencer Bristolu (Juno-60, Prophet „arpeggiate“) – kód
  `arpeggiator.c` se překládá, ale GUI zprávy operátoru 64 se zahazují.
- (2026-12-10) Uložení vlastních presetů na SD (formát `.mem` Bristolu, `saveMemory`).

## optimalization
- (2026-12-10) Bristol počítá i hlasy v uvolnění až do konce obálky a bloky po 64
  vzorcích s mnoha mezibuffery; na Pi měřit, případně zvětšit blok na 128.
- (2026-12-10) Přepnutí varianty znovu načte celou paměť (parametry ve sdílené paletě
  operátorů) – trvá ~1 ms na PC, jen na tlačítko.
