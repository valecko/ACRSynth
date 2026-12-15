# TODO – Guitar (fyzikální model kytary)

## bugs / neověřeno
- (2026-12-15) **Pi 3 neověřeno.** Kernel se nestavěl, proběhl jen
  `tests/guitar/check_aarch64.sh`. Na desce ověřit:
  - **zátěž** z logu: PC 9–15 ms CPU na 1 s (12strunná + zesilovač + dozvuk),
    odhad Pi 3 8–15 % jádra (cíl < 20 %). Pozor na `std::tanh` v zesilovači
    (newlib může být pomalý) – případně racionální aproximace;
  - zvuk všech 4 typů a 20 kytar, OLED (řádek 2 = snímač + počet strun),
    varianta a preset tlačítky, program change dokola, SysEx `F0 7D 03 2A F7`,
    knoby K1–K8 a táhla F1–F9.
- (2026-12-15) **`out\sdcard\` neaktualizován** (kernel se nestavěl). Nová
  sekce `[guitar]` je v `sdcard/mt32-pi.cfg`; `out\sdcard\mt32-pi.cfg`
  uživatele se nepřepisuje, sekci si doplní ručně (bez ní platí výchozí
  hodnoty).
- (2026-12-15) **Windows exe nespuštěno** (GUI a zvuk jen se svolením
  uživatele).
- (2026-12-15) **Poslech:** demo WAVy `out/guitar/guitar_*.wav` nikdo
  neposlouchal. Ověřit hlavně: přirozenost úderu (šum trsátka), tělo
  akustických kytar (nepůsobí „krabicově“?), zkreslení Crunch / Lead
  (aliasing bez převzorkování), vyrovnání hlasitostí presetů (akustické mají
  RMS ~0,035, baskytary ~0,2 – vyrovnáno podle špičky).
- (2026-12-15) **Číslo 41 (SC-88) je v této větvi jen zástupce** (`synth.h`,
  `config.h`, prázdný profil v `controllermap.cpp`, „(SC-88)“ v
  `controllermap_test.cpp`). Při sloučení s větví SC-88 vzít její řádky.

## recommended
- (2026-12-15) Převzorkování zesilovače 2× (polyfázový půlpásmový filtr) proti
  aliasingu u Lead / Crunch, až bude změřená zátěž na Pi.
- (2026-12-15) Úroveň bez zesilovače (`amp = off`) je u basových presetů o
  ~3 dB vyšší než se zesilovačem (špička 1,4–1,5 při síle 120 před limiterem);
  případně kompenzovat úrovní podle `m_bAmp`.
- (2026-12-15) Disperze ocelových strun (neharmonicita, allpass řetězec
  ve smyčce) – hlavně baskytara a nízké struny akustické kytary.
- (2026-12-15) Sympatická rezonance volných strun přes kobylku (vazba smyček).
- (2026-12-15) Hammer-on / pull-off: legato (note on při držené notě na
  stejné struně) bez nového úderu, jen přeladění smyčky.

## new features
- (2026-12-15) **MIDI kytara** (režim „mono“): MIDI kanály 1–6 = struny 1–6
  (MIDI guitar controllery typu Roland GK / Fishman TriplePlay), ohyb po
  strunách.
- (2026-12-15) Tremolo / vibrato páka (Strat) a Bigsby: pomalý ohyb CC.
- (2026-12-15) Další kytary jen daty: Rickenbacker 12strunná, Gretsch,
  resofonická (dobro), ukulele, mandolína (chór, jiné ladění), 5strunná basa
  (stačí data, MaxStrings = 6).
- (2026-12-15) Alternativní ladění (Drop D, DADGAD, open G) jako parametr
  kytary nebo CC.

## optimalization
- (2026-12-15) Banka módů těla počítá až 12 bikvadů na vzorek; šlo by spočítat
  jednu krátkou IR těla (komutace s budičem, Karjalainen 1998) a tělo aplikovat
  jen na buzení – úspora u akustických kytar, ale ztratí se reakce na K1 bez
  přepočtu.
