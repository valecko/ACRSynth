# TODO – Vector (vektorová syntéza Prophet VS / Wavestation)

## bugs / neověřeno
- (2026-12-10) **Pi 3 neověřeno** (kernel se nestavěl, jen `tests/vector/check_aarch64.sh`):
  zátěž z logu („Render load …“ každých 10 s hry; odhad 10–25 % jádra s 8 hlasy,
  PC 15–24 ms / 1 s), doba generování tabulek v logu („tables in … ms“, PC ~30 ms),
  zvuk všech 22 presetů, OLED (preset, režim, poloha `X… Y…`), přepínání režimu
  tlačítkem 1, SysEx `F0 7D 03 1C F7`, knoby a táhla z klávesnice.
- (2026-12-10) **Poslech:** host test měří ladění, spektrum, polohu vektoru, úrovně a
  ticho; zvuk presetů poslechem neověřil nikdo (`out/vector_demo.wav`,
  `out\win\selftest\*_Vector*.wav`). Presety jsou nastavené „od stolu“ – po poslechu
  doladit (časy obálek, cutoff, hlasitosti mezi presety: RMS akordu 0,03–0,21).
- (2026-12-10) Kradení hlasu a nový hlas nulují fáze oscilátorů (jako VS) – u
  kradeného znějícího hlasu může být slyšet lupnutí. Pokud ano: krátký declick
  (rychlé stažení 2 ms před novým startem).

## recommended
- (2026-12-10) Mipmapa se přepíná skokem po oktávách (horní harmonická 10,8–21,6 kHz):
  při pitch bendu / vibratu přes hranici může být slyšet změna jasu. Případně
  crossfade dvou sousedních úrovní (2× čtení tabulky).
- (2026-12-10) Krok řady vln končí na hranici bloku 16 vzorků (0,33 ms) – rytmické
  řady nejsou vzorkově přesné. Pro synchronizaci s tempem: MIDI clock nebo délky
  kroků v dobách (Wavestation „tempo“).
- (2026-12-10) Obálky VCA a filtru jsou ADSR; Prophet VS měl 5stupňové obálky
  (body s úrovněmi a časy) – případně rozšířit `TEnvelope`.
- (2026-12-10) Knoby přepisují hodnoty presetu absolutně (mimo X/Y, které se
  přičítají). Při změně presetu se knoby neprojeví, dokud se jimi nepohne.

## new features
- (2026-12-10) **Vlastní vlny ze SD karty** (jednocyklové WAV, např. 256–2048 vzorků,
  rozklad FFT na spektrum → stejné mipmapy) jako další banka vln (rešerše F2).
- (2026-12-10) Editace presetu z MIDI (výběr vln A–D, body vektoru) přes NRPN nebo
  SysEx a uložení uživatelských presetů na SD.
- (2026-12-10) Více řad vln na oscilátor B a D, „Performance“ Wavestationu (víc
  patchů přes sebe / rozdělení klávesnice).
- (2026-12-10) Vlny z Plaits / Braids (`external/eurorack`, MIT, wavetable banky)
  jako další banka.

## optimalization
- (2026-12-10) Na PC 15–24 ms / 1 s s 8 hlasy; při přetížení Pi snížit `voices`
  nebo vynechat druhé čtení tabulky mimo crossfade (už se vynechává), přepočet
  `tan()` filtru jen při změně cutoffu, NEON pro 4 oscilátory.

## deník
- (2026-12-10) Engine vytvořen (podsession, Windows selftest + host test OK, Pi 3
  neověřeno).
