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
- (2026-12-15) **Nové banky ze sbírek neposlouchané a neověřené na Pi:**
  audrey_ii, phisem_shakers, three_kicks, fm_rhodes, bowed_string, moog_2osc,
  wavetable_bass. Host test je zkontroloval jen měřením (zní, bez klipů a
  kliků, ticho po doznění). WAVy: `csound_<banka>_<preset>.wav` z host testu.
  Na Pi změřit zátěž (PC 32 hlasů: fm_rhodes 37 %, bowed_string 35 %,
  moog_2osc 23 %, wavetable_bass 19 %). `wavetable_bass` při načtení počítá
  64×1024 vzorků tabulek v i-time smyčce: změřit dobu přepnutí presetu na Pi.
  Podle výsledku omezit polyfonii (`maxalloc 1, 8`).
- (2026-12-15) **Poslech:** demo WAVy `out/cstest/csound_*.wav` (worktree)
  nikdo neposlouchal. Ověřit vyrovnání hlasitostí presetů a znění pluck
  (streson) a bicích.

- (2026-12-15) **Sdílený `/work/win` znečištěný:** Windows build z worktree
  omylem běžel bez `WIN_WORK` a ~276 objektů v `/work/win/obj` (svazek
  `mt32pi-work`) přeložil ze zdrojů větve `claude/engine-csound-7c754b`.
  Build zastaven, smazání zablokované. Hlavní session musí před dalším
  Windows buildem z main udělat čistý build `/work/win/obj` nebo smazat
  soubory z 2026-12-15 lokálně kolem 19:20–19:30 (čas v kontejneru 18:20–18:30).
  Koordinátor informován.

## new features
- (2026-12-15) **Soubory z SD pro opcody** (`GEN01`, `soundin`, `diskin`):
  Csound teď neotevírá žádné soubory. Šlo by přes `csoundSetOpenSoundFileCallback`
  / `csoundSetFileOpenCallback` nad FatFs. Bez libsndfile ale umí jen raw/WAV
  přes vlastní kód.
- (2026-12-15) **SysEx do Csoundu** (`midiin` umí jen kanálové zprávy, SysEx se
  teď zahazuje) – jen pokud o to bude zájem.
- (2026-12-15) Další demo `.csd`: varhany (`tonewheel` styl), granulární pad
  (`partikkel`), fyzikální modely z jádra (`wguide2`, `barmodel`), vokodér.
- (2026-12-15) **Další kandidáti ze sbírek** (`archive/banks/csound/`, výsledky
  `tests/csound/scan_csd.py` a `csound_scan`). Z GPL zdrojů nejsou upravené
  ani tyto: csound-explore `reaktor/spacedrone.csd`, `sccode/sistres.csd`
  (potřebují UDO z `udo/`, vložit do souboru) a `udo/moogy.udo` (presety
  2osc syntezátoru). Z FLOSS kapitoly 04-D (FM), 04-E (waveshaping), 04-F
  (granulární bez souborů), 04-H (scanned synthesis, ověřit `scans` v knihovně),
  05-D (delay a feedback efekty). `barmodel` ladí tuhostí, ne frekvencí (pro
  klávesnici by potřeboval tabulku tuhost → výška). Manuál Csoundu a
  csound-live-code nemají licenci: použít jen jako inspiraci, nekopírovat.

## recommended
- (2026-12-15) Pi build: generování parseru přesunout do skriptu, který běží
  v `mt32pi-win` před `docker/build_hammond.sh` (dnes se spoléhá na dřívější
  Windows build nebo host test ve stejném svazku). Případně přibalit
  vygenerované soubory do `docker/csound/`.
- (2026-12-15) Přehled enginů `docs/PREHLED_ENGINU.html` uvádí „celkem 41“
  enginů, i když jich je i s Csound 44 (0–43). Opravit v hlavní session při
  slučování.

- (2026-12-15) **Poslat upstreamu** opravu `KOUT_ON` (`midion`, patch 1 v
  `docker/fetch_csound.sh`) – issue nebo PR na github.com/csound/csound.
  Jen se souhlasem uživatele (publikování).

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
- (2026-12-15) Sbírky `.csd` stažené a archivované (FLOSS Manual, csound-explore,
  manuál Csoundu, csound-live-code). Roztříděné nástroji `scan_csd.py` a
  `csound_scan`. 7 nástrojů z GPL sbírek upraveno do bank `drone`, `drums`,
  `keys`, `physical`, `synth`. Engine opravy: ignorované `<CsOptions>`, MIDI
  výstup zahozen, patch 1 (pád `midion`). Host test ALL OK.
