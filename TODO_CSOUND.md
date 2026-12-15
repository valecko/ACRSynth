# TODO – Csound (Csound 7, soubory .csd)

## bugs / neověřeno
- (2026-12-15) **Kernel Pi se nestavěl** (build kernelu byl v podsession
  zakázaný). `Kernel.mk`, `Config.mk` a `docker/build_hammond.sh` jsou
  zapojené, ale neověřené. Proběhla jen kontrola `tests/csound/check_aarch64.sh`:
  celá knihovna, `csoundcore`, `csoundsynth` a `csoundcompat.c` s přepínači
  kernelu, `ld -r` bez chybějících symbolů. Při prvním buildu kernelu hlídat:
  - `external/csound-cfg` musí existovat (parser vygenerovaný v `mt32pi-win`,
    `fetch_csound.sh` v `mt32pi-build` bez flex selže při generování);
  - pravidla `$(CSOUND_C_OBJS)` / `$(CSOUND_CPP_OBJS)` v `Kernel.mk` jsou pod
    `Rules.mk` (aby přebila obecné `%.o: %.c`), `$(LD) -r` + `objcopy`;
  - velikost `kernel8.img` (+~3 MB, limit `KERNEL_MAX_SIZE` 8 MB, viz
    „Velikost kernelu“ v `ACRSynth_internals.md`).
- (2026-12-15) **Pi 3 neověřeno.** Na desce ověřit zvuk všech 5 demo `.csd`,
  OLED (řádek 1 preset, řádek 2 banka + hlasy), banku tlačítkem 1, preset
  tlačítky 3/4 a program change, SysEx `F0 7D 03 2B F7`, knoby K1–K8 a táhla
  F1–F9 a chybu `No Csound files` bez složky `csound/` na SD.
- (2026-12-15) **Zátěž na Pi 3 – odhad, neměřeno.** PC (% jádra, 8 hlasů):
  subtractive 5,3, fm_epiano 2,1, pluck 3,6, pad 7,5 (32 hlasů 29 %). Při
  poměru Pi 3 : PC ~8–10× vychází na 8 hlasů: fm_epiano ~20 %, pluck ~35 %,
  subtractive ~50 %, pad ~70 % jádra. Změřit z logu (`Render load`). Podle
  výsledku případně omezit polyfonii v demo `.csd` (`maxalloc`) nebo zvýšit
  `ksmps`.
- (2026-12-15) **Přepnutí presetu blokuje audio.** Kompilace `.csd` běží pod
  zámkem audia: na PC 7 ms (pad), na Pi odhadem 50–80 ms = výpadek zvuku
  při přepnutí. Pokud bude vadit: kompilovat novou instanci mimo zámek
  (dvě instance Csoundu, pod zámkem jen výměna ukazatele; paměť ×2).
- (2026-12-15) **`out\sdcard\` neaktualizován** (kernel se nestavěl). Na SD
  patří složka `csound/` (z `sdcard/csound/`). Nová sekce `[csound]` je
  v `sdcard/mt32-pi.cfg`. `out\sdcard\mt32-pi.cfg` uživatele se nepřepisuje,
  bez sekce platí výchozí hodnoty.
- (2026-12-15) **Windows exe nespuštěno** (GUI a zvuk jen se svolením
  uživatele). Ověřit hlavně načtení `.csd` ze složky `csound` vedle EXE.
- (2026-12-15) **Poslech:** demo WAVy `out/cstest/csound_*.wav` (worktree)
  nikdo neposlouchal. Ověřit vyrovnání hlasitostí presetů a znění pluck
  (streson) a bicích.

## new features
- (2026-12-15) **Soubory z SD pro opcody** (`GEN01`, `soundin`, `diskin`):
  Csound teď neotevírá žádné soubory. Šlo by přes `csoundSetOpenSoundFileCallback`
  / `csoundSetFileOpenCallback` nad FatFs. Bez libsndfile ale umí jen raw/WAV
  přes vlastní kód.
- (2026-12-15) **SysEx do Csoundu** (`midiin` umí jen kanálové zprávy, SysEx se
  teď zahazuje) – jen pokud o to bude zájem.
- (2026-12-15) Další demo `.csd`: varhany (`tonewheel` styl), granulární pad
  (`partikkel`), fyzikální modely z jádra (`wguide2`, `barmodel`), vokodér.

## recommended
- (2026-12-15) Pi build: generování parseru přesunout do skriptu, který běží
  v `mt32pi-win` před `docker/build_hammond.sh` (dnes se spoléhá na dřívější
  Windows build nebo host test ve stejném svazku). Případně přibalit
  vygenerované soubory do `docker/csound/`.
- (2026-12-15) Přehled enginů `docs/PREHLED_ENGINU.html` uvádí „celkem 41“
  enginů, i když jich je i s Csound 44 (0–43). Opravit v hlavní session při
  slučování.

## optimalization
- (2026-12-15) Knihovna je přeložená `-O2`. Na Pi zkusit `-O3` /
  `-ffast-math` pro `OOps/` a `Opcodes/` (pozor na `isnan` v Csoundu) a
  změřit rozdíl zátěže.
- (2026-12-15) Odstranit z `csound.mk` nepotřebné části (např. `Opcodes/control.c`,
  `pvsbasic` souborové opcody, server, ~3 MB kódu) – jen pokud bude chybět
  místo v kernelu.

## deník
- (2026-12-15) Engine 43 Csound: knihovna, `CCsoundCore`, `CCsoundSynth`,
  5 demo `.csd`, host test ALL OK, aarch64 kontrola OK, Windows build OK.
