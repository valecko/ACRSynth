# TODO – ACRSynth (společné věci)

Engine-specifické úkoly patří do `TODO_<ENGINE>.md` (např. `TODO_HAMMOND.md`).

## new features

- **Další enginy po Paule** (navrženo 2026-12-20): rešerše `docs\RESERSE_DALSI_ENGINY.md`.
  Pořadí: ~~Oberheim DMX (MAME, sestra LinnDrum)~~ – **hotovo 2026-12-20** (engine 48 DMX), D-50 / Korg M1 (PicoVintageSynthCollection, ROM),
  čipy bez ROM do Chips (VRC6, N163, FDS, WonderSwan, VSU, Lynx), řečový engine z ACRComp,
  SNES S-DSP, TR-707 / RZ-1, MKS-20 piano, Alesis MIDIverb jako efekt, YM2610/YM3526 do FM Chips.
- **Vše z PicoVintageSynthCollection** (navrženo 2026-12-20): tabulka 14 nástrojů v
  `docs\RESERSE_DALSI_ENGINY.md`, oddíl 4a. Nové enginy: **Korg M1** (ROM), **Solina** string
  ensemble (bez ROM, **hotovo 2026-12-20** – engine 57 Solina, PicoFaceSM), věrnější **Prophet VS** (bez ROM), lehčí **JV-880** pro Pi 3 (ROM). Varianty /
  vylepšení: Juno-6, reface DX (TX81Z), reface CP (ePiano), reface YC (Combo), OB-Xf (OB-Xd), nahrávky
  Mellotronu M400S pod CC BY 4.0 jako výchozí sada Tape. D-50 a RD/MKS-20 už běží v podsessions.
- **Čipy z vgmrips.net** (navrženo 2026-12-21): `docs\RESERSE_DALSI_ENGINY.md`, oddíl 3a.
  Do Chips bez ROM: **MSM5232**, **X1-010** (vlnová tabulka), **ES5503** a **RF5C68/RF5C164** (vzorky
  do RAM z SF2/WAV); do FM Chips FM část **YMF271** (*realizováno 2026-12-23: varianta 10 FM Chips, port z MAME bez PCM*). Nový engine „arkádový ADPCM sampler“: vlastní
  vzorky zakódované kodekem čipu, varianty **OKIM6295**, **uPD7759**, MSM5205/OKIM6258, K053260,
  C140, SegaPCM, YMZ280B.
- **Kandidáti z 86Box** (navrženo 2026-12-18): podrobnosti v `docs\NAVRH_MT32PI_SETBFREE.md`,
  „Další zvukové karty z 86Box“. Malé: ~~varianty enginu OPL3 Creative CQM (Nuked CQM) a ESS ESFM
  (ESFMu), obě LGPL-2.1+ bez dat~~ – **hotovo 2026-12-18** (varianty OPL3, host test a buildy OK,
  na desce neověřeno – viz „recommended“ níže); ~~bicí YM2608 ve FM Chips z ROM `ym2608_adpcm_rom.bin`~~ –
  **hotovo 2026-12-18** (volitelná ROM `fmchips/ym2608_adpcm_rom.bin`, bez ní beze změny; host test se
  syntetickou ROM a buildy OK; se skutečnou ROM a na desce neověřeno – `docs/TODO_FMCHIPS.md`).
  Větší (nové enginy s GM přehrávačem): ~~Sound Blaster AWE32/AWE64 (`snd_emu8k.c`, ROM
  `AWE32.RAW`)~~ – **hotovo 2026-12-18** (engine 44 AWE32: banky `.sf2` do RAM čipu, ROM volitelná;
  host test a buildy OK; se skutečnou ROM a na desce neověřeno – `docs/TODO_AWE32.md`), ~~Gravis UltraSound (`snd_gus.c`, patche `.pat`)~~ – **hotovo 2026-12-18** (engine 45 GUS: GF1 + patche `.pat` přes `ultrasnd.ini` / TiMidity `.cfg`; host test se syntetickými patchi a buildy OK; se skutečnou sadou a na desce neověřeno – `docs/TODO_GUS.md`); InterWave (rozšířený režim čipu) jako varianta `IW` **hotovo 2026-12-21**, zbývají sady `.FFF`/`.DAT` a `IWROM.BIN` (`docs/TODO_GUS.md`).
  Stažení ROM jen se schválením uživatele.
- **Skupiny SoundFontů jako samostatné enginy** (navrženo 2026-12-11, zadání
  uživatele): ~90 SoundFontů z archive.org (`free-soundfonts-sf2-2019-04`, rešerše
  v `docs\SOUNDFONTY.md`) rozdělit do podsložek `soundfonts/<skupina>/` (např.
  `Roland`, `GM`, `Cards`, `Merlin`, `Retro`, `Large`). Každá skupina je v menu
  **vlastní engine** (např. „SF Roland“), uvnitř zůstává varianta = SoundFont a
  preset = program jako dnes. Návrh: jedna instance `CSoundFontSynth` (jeden
  FluidSynth, RAM Pi 3) s filtrem skupiny, položky menu se vytvoří při startu podle
  podsložek; soubory přímo v `soundfonts/` = skupina „SoundFont“ (zpětná
  kompatibilita). Upřesnit: SysEx výběru skupiny, `default_synth`, profil knobů.
  Ověřit lze jen na Pi (FluidSynth ve Windows verzi není, buildy pro Pi zakázané).
  Soubory nad ~600 MB se do RAM Pi 3 nevejdou (DSoundFontV4, Tyros 4).
  2026-12-11: rozdělení do 7 skupin schváleno, `out\win\soundfonts` přerovnáno
  nástrojem `tests\soundfont\sort_soundfonts.py`. Dokud engine neumí podsložky,
  SoundFont engine na Pi ze skupin nic nenajde – kartu přerovnat až s novým kernelem.
  2026-12-11: **zrealizováno v kódu** (podsložky = skupiny, položky menu
  `SF <skupina>`, sdílený `CSoundFontSynth`), host testy OK, překlad změněných
  souborů pro aarch64 bez chyb. **Neověřeno na Pi** (build zatím zakázán): OLED
  s názvy skupin, přepínání skupin tlačítky 1 a 3/4, SysEx `F0 7D 02 xx`,
  `soundfont =` s novým pořadím, načtení velkých SoundFontů (DSoundFont 553 MB,
  Tyros 502 MB). Zbývá rozhodnout: SysEx výběru skupiny, `default_synth`.

- **Výběr enginu z menu** (navrženo 2026-12-06). Dnes tlačítko 1 enginy jen
  cyklicky přepíná (MT-32 → SoundFont → Hammond). Má to být výběr z menu, kde se
  vybraný engine celý inicializuje a ostatní uvolní. Přepnutí není časově
  kritické a aktivní engine má mít celý výkon i celou RAM.
- **Další enginy** (navrženo 2026-12-06): pořadí a popis kandidátů je v
  `docs/NAVRH_MT32PI_SETBFREE.md`, sekce „Kandidáti na další enginy“
  (MiniDexed → OPL3 přes ymfm → MiniSynth Pi / Open303 → Plaits, AMY).
  DX7 (MiniDexed/Synth_Dexed) hotový 2026-12-06 (`TODO_DEXED.md`), OPL3 přes
  ymfm hotový 2026-12-06 (`TODO_OPL3.md`), MiniSynth Pi hotový 2026-12-06
  (`TODO_MINISYNTH.md`), Open303 hotový 2026-12-06 (`TODO_OPEN303.md`),
  Plaits hotový 2026-12-06 (`TODO_PLAITS.md`), AMY hotový 2026-12-06
  (`TODO_AMY.md`), JV-880 hotový 2026-12-07 jen pro lokální build (`TODO_JV880.md`).
- **Inicializace jen vybraného enginu** (navrženo 2026-12-06): dnes se při startu
  inicializují všechny enginy (MT-32, SoundFont, Hammond, DX7, OPL3, MiniSynth, Open303, Plaits, AMY). S dalšími enginy
  to zdržuje start a drží paměť; patří k výběru z menu výše.

- **Přehrávač MIDI souborů – ověřit** (2026-12-24): v okně Windows a na desce (zvuk, plynulost
  tempa při plné zátěži jader, délka hledání souborů na SD, tlačítka, sloupce po 5 s). Možná
  rozšíření: automaticky další soubor, opakování, tempo.
- **Web** (2026-12-24): `site/build_site.py` (sekce Ovládání, všechny jazyky) ještě píše, že
  tlačítko 2 přepíná stránku OLED – nově otevírá přehrávač MIDI souborů.

## bugs

- **Poznámka o chybějící volitelné ROM ověřit v aplikaci** (2026-12-23): OLED
  (střídání spodního řádku po 2 s) a pruh na informačním displeji u FM Chips
  (YM2608), AWE32, Speech a Pico (D-50 / M1 / JV-880 / RD / Mellotron bez dat).
  Přeloženo pro aarch64 po souborech, Windows build ani deska zatím ne.
- **Jednotné presety ověřit na Pi** (2026-12-11): program change bez přechodné
  hlášky ve všech enginech, MT-32 presety (patch části 1, tlačítka 3/4,
  program change na kanál 2), Windows šipky ověřit v aplikaci (build
  `ACRSynth 2026-12-11 16-53.exe` nespuštěn). Číslo presetu MT-32 po resetu
  nebo SysExu hry neodpovídá (Munt program části nevrací) – případně číst
  z paměti patch temp.

- **GitHub Actions** (zjištěno 2026-12-06, běh #1 `dae5c87`): joby `build-*`
  GitHub automaticky shodil kvůli vypnutému `actions/upload-artifact@v3`.
  `lint` spadl na shellcheck SC2337 v `scripts/mt32pi_installer.sh` (grep -q v
  rouře s pipefail). Opraveno lokálně v `ci.yml` (artefakty v4 s názvy podle
  desky, checkout v4, setup-python v5, cache v4, `$GITHUB_OUTPUT`, bez Discord
  notifikace upstreamu) a ve skriptu.
  - Běh #2 (`f75dd49`): lint prošel, setBfree se přeložil (`libsetbfree.a`) na
    všech třech deskách. Build padl na prostředí runneru: CMake 4.5 odmítá
    `cmake_minimum_required` < 3.5 v Munt a FluidSynth nenašel `glib-2.0`.
    Opraveno v `ci.yml` (`CMAKE_POLICY_VERSION_MINIMUM=3.5`, instalace
    `libglib2.0-dev`).
  - Běh #3 (`338327b`, 2026-12-06): **lint i build pi2, pi3-64, pi4-64 prošly**,
    kernely jsou v artefaktech (`kernels-pi3-64` 573 KB atd.). Padá jen job
    `package`: `gdown` neumí stáhnout GeneralUser GS z Google Drive (odkaz
    upstreamu už není veřejně dostupný). Návrh: stahovat GeneralUser GS z
    oficiálního zdroje autora (GitHub S. Christian Collins), nebo SoundFont do
    balíčku nedávat a jen zapsat do README, odkud ho stáhnout.
  - Opraveno (2026-12-06): `package` stahuje GeneralUser GS **v2.0.3** curlem
    z autorova repozitáře `mrbumpy409/GeneralUser-GS`, který podle README slouží
    i pro automatické balení. Stahuje se z commitu `684543d` (repozitář nemá
    vydání). Do balíčku jde `soundfonts/GeneralUser-GS.sf2` (32,3 MB) a do
    `docs/` jeho CHANGELOG a LICENSE (licence v2.0 dovoluje volné šíření).
    Oproti upstreamu (v1.511) je SoundFont novější.
  - Běh #4 (`4e986e1`, 2026-12-06): **celý workflow prošel** včetně `package`.
    Zbývá jen varování GitHubu o Node.js 20 u akcí (zatím neškodí).
  - Běh #5 (`b90644d`, DX7 se submodulem z codeberg.org) prošel celý.

## recommended

- **OPL3 varianty CQM a ESFM ověřit na Pi 3** (navrženo 2026-12-18): poslech (`CQM …`,
  `ESFM …` tlačítkem 1), zátěž CPU při 18 hlasech (ESFM v host testu ~5–6× ymfm, odhad
  Pi 3 80–190 % jádra – může trhat). Pokud ESFM nestíhá: optimalizovat (ESFMu počítá i
  časovače a frontu zápisů každý vzorek; `-O3`), omezit polyfonii klonu nebo ESFM na Pi
  vynechat. Výsledek zapsat do `docs/TESTS_OPL3.md` a README (sekce OPL3, Výkon).

- **Složka ROM MT-32 `roms/` → `mt32/` ověřit** (navrženo 2026-12-11): změna v
  `src/rommanager.cpp` zatím nepřeložena (Windows ani Pi). Po buildu ověřit, že MT-32
  ve Windows najde ROM v `out\win\mt32\`; na SD kartě uživatele přejmenovat `roms/`
  na `mt32/` (jinak MT-32 hlásí `ROMs -> mt32/`).
- **MT-32 new chybí** (2026-12-11): uživatel nemá řídicí ROM v2.0x; Blue Ridge
  (`MT32_CONTROL.1988-09-30.vX.XX-patched.ROM`) mt32-pi řadí mezi „old“. Dvojice
  `a__m-9` / `b__m-9` v ZIPu v `archive\roms\mt32\` není identifikovaná.

- **Nedostupné a plánované enginy v menu ověřit na Pi** (navrženo 2026-12-09):
  kernel se kvůli zákazu buildů nepřekládal. Až to půjde: přeložit, na desce
  projít tlačítky 1 a 3/4 všechny položky (OLED `N/A`, důvod, co je potřeba),
  SysEx `F0 7D 03 13 F7` bez ROM SoundScape a informační displej.

- **České komentáře ve vlastním kódu** (navrženo 2026-12-08): podle `CLAUDE.md`
  (sekce Jazyk) mají komentáře ve vlastním kódu být česky, ale engine Physical,
  ePiano, OPL3 přepínání bank, `tools/*.py` a Windows verze (`win/`) mají
  komentáře anglicky. Přeložit do češtiny; identifikátory a vypisované texty
  zůstávají anglicky, komentáře v převzatém kódu se nemění.

- **Windows verze – SoundFont v GUI** (navrženo 2026-12-15): ověřit přepnutí
  SoundFontu za hry (FluidSynth běží bez zámku i během `fluid_synth_sfload`,
  stejně jako na Pi) a velké SoundFonty z `out\win\soundfonts\`. Render test ve
  Windows (`out\soundfont\soundfont_render_test.exe`) prošel 2026-12-15.
- **Windows verze – volby** (navrženo 2026-12-07): výběr MIDI vstupu a zvukového
  výstupu (dnes všechny MIDI vstupy a výchozí výstup), nižší latence (WASAPI místo
  waveOut, dnes 6 × 512 vzorků ≈ 64 ms; se 4 × 256 zvuk trhal), čeština s diakritikou v okně (W API).

- **GitHub Actions vypnuté** (2026-12-07, na přání uživatele): `ci.yml` se spouští
  jen ručně (Actions → ACRSynth CI → Run workflow). Zapnout zpět:
  `on: [push, pull_request, workflow_dispatch]`. Build s JV-880 (`JV880=1`) na
  GitHubu nedělat (licence).

- **README pro ACRSynth** (navrženo 2026-12-06): návod `README_ACRSynth.md` je
  hotový (2026-12-06); na GitHubu se pořád zobrazuje `README.md` z mt32-pi –
  zvážit odkaz na návod na jeho začátku.
- **Vyrovnat hlasitost enginů** (navrženo 2026-12-06, z ukázky `tests/demo`):
  Hammond s výchozím `[hammond] gain = 0.5` má špičku 0,23, ostatní 0,6–0,95
  (~10 dB rozdíl). Zvážit výchozí gain Hammondu kolem 1,5 a ověřit limiterem.
- **Evidence podle CLAUDE.md** (navrženo 2026-12-06): `TODO_HAMMOND.md`,
  `TESTS_HAMMOND.md`, přesun `wintest/` do `tests/hammond/`, převzetí
  `tools/tests_index.py` z ACRComp, `ACRSynth_changes.md` (klíče cfg, SysEx,
  tlačítka).
- **Release balíček** (navrženo 2026-12-06): `ci.yml` balí `mt32-pi-*.zip` a
  stahuje GeneralUser GS z Google Drive (gdown), přejmenovat na ACRSynth a
  zvážit, jestli SoundFont stahovat jinak.

- **Ověřit na desce kernel z 2026-12-17** (navrženo 2026-12-17): první kernel se všemi 44 enginy
  (JV-880, Pd, Csound, `KERNEL_MAX_SIZE` 24 MB). Start, zvuk a zátěž každého enginu, OLED,
  informační displej, paměť (velké enginy jako Sampler, Csound, JV-880).
- **Ověřit přečíslování enginů na desce** (navrženo 2026-12-17): po obnovení buildů Pi projít
  tlačítkem 1 celé menu (pořadí podle `TSynth`, skupiny `SF …` za SoundFontem), SysEx
  `F0 7D 03 xx F7` s novými čísly a `default_synth` z `mt32-pi.cfg`.

## deník

- 2026-12-06: build v Dockeru po přesunu do `D:\Sources\CPP\ACRSynth` ověřen
  (0 varování, `out/kernel8.img` 586 217 B, zkopírováno do `out/sdcard/`).
- 2026-12-06: GitHub Actions běh #4 prošel celý (oprava SoundFontu v `package`).
- 2026-12-06: přidán engine DX7 (Synth_Dexed), kernel 616 481 B, zkopírován do
  `out/sdcard/` (+ složka `dexed/`). Na desce neověřeno.
- 2026-12-06: GitHub Actions běh #5 (DX7, submodul z codeberg.org) prošel celý.
- 2026-12-06: přidán engine OPL3 (ymfm + banka DMXOPL3), kernel 633 263 B,
  zkopírován do `out/sdcard/` (+ složka `opl3/`). Na desce neověřeno.
- 2026-12-06: GitHub Actions běh #6 (OPL3, submodul ymfm) prošel celý.
- 2026-12-06: přidán engine MiniSynth (MiniSynth Pi), kernel 647 029 B,
  zkopírován do `out/sdcard/` (+ složka `minisynth/` s patchi). Na desce neověřeno.
- 2026-12-06: GitHub Actions běh #7 (MiniSynth) prošel celý.
- 2026-12-06: přidán engine Open303, kernel 664 482 B, zkopírován do
  `out/sdcard/`. Na desce neověřeno.
- 2026-12-06: GitHub Actions běh #8 (Open303) prošel celý.
- 2026-12-06: přidán engine Plaits, kernel 793 842 B, zkopírován do
  `out/sdcard/`. Na desce neověřeno.
- 2026-12-06: GitHub Actions běh #9 (Plaits) prošel celý.
- 2026-12-06: **kernel nad limitem Circle**: s Plaits ~2,05 MB, s AMY 2,66 MB
  (kód + data + BSS) > výchozí `KERNEL_MAX_SIZE` 2 MB → zvýšeno na 8 MB
  (`Makefile`, `docker/rebuild_circle.sh`). Kernel z commitu Plaits (`b5d1172`)
  proto na desku nedávat.
- 2026-12-06: přidán engine AMY, kernel 1 172 607 B gzip, zkopírován do
  `out/sdcard/`. Na desce neověřeno.
- 2026-12-06: GitHub Actions běh #10 (AMY, Circle s KERNEL_MAX_SIZE 8 MB) prošel celý.
- 2026-12-06: ukázka zvuků (`tests/demo`, `out/demo/ACRSynth_demo.wav`) a návod
  `README_ACRSynth.md`.
- 2026-12-07: GitHub Actions přepnuté na ruční spouštění.
- 2026-12-07: engine JV-880 (Mini-JV880, ROM uživatele) za přepínačem `JV880=1`,
  lokální kernel 1 194 252 B, bez JV-880 1 172 620 B. Na desce neověřeno.

- 2026-12-07: verze pro Windows (`win/`, `out/win/ACRSynth.exe`): stejné enginy,
  displej, tlačítka, MIDI IN a zvuk; selftest OK, okno zatím nespuštěno.
- 2026-12-07: Windows – trhaný zvuk opraven (buffery plněné v pořadí přehrávání,
  6 × 512 vzorků, vlákno s vysokou prioritou); OPL3 přepíná banky tlačítkem 2;
  staženo 41 bank DX7 a 13 bank OPL (`tools/install_banks.py`, `tools/wopl2op2.py`).
- 2026-12-07: rešerše Kronos / MOSS / Zynthian (`docs/RESERSE_KRONOS_MOSS_ZYNTHIAN.md`)
  a engine Physical (Elements + Rings), viz `TODO_PHYSICAL.md`.
- 2026-12-08: engine ePiano (Rhodes podle mda ePiano), viz `TODO_EPIANO.md`.
- 2026-12-08: engine STK (20 nástrojů Synthesis ToolKitu), viz `TODO_STK.md`.
- 2026-12-08: engine Aeolus (píšťalové varhany, manuál + pedál, 18 rejstříků), viz `TODO_AEOLUS.md`.
- 2026-12-08: engine JX10 (virtuální analog podle mda JX10, 52 programů), viz `TODO_JX10.md`.
- 2026-12-08: engine OB-Xd (Oberheim OB-X / OB-Xa, OB-Xd 2.10, 64 programů z OB-Xf), viz `TODO_OBXD.md`.
- 2026-12-08: engine Piano (akustické piano podle mda Piano, 10 programů, damper / sostenuto / soft pedál), viz `TODO_PIANO.md`.
- 2026-12-08: engine IMFC (IBM Music Feature Card = Yamaha FB-01, port firmwaru z DOSBox Staging + YM2164 z ymfm, 240 hlasů bez ROM, #17, SysEx `11`), viz `TODO_IMFC.md`. Kernel s IMFC nepřeložen (zákaz buildů pro Pi), ověřeno host testem a Windows selftestem.
- 2026-12-08: engine SC-55 (Nuked-SC55 `0410d61`, GPL-2.0-or-later: SC-55mk2, SC-55st, SC-55, CM-300/SCC-1, SC-155(mk2), SCB-55, RLP-3237, JV-880 jako varianty, #18, SysEx `12`), viz `TODO_SC55.md`. Kernel nepřeložen (zákaz buildů pro Pi); na PC náročný (mk2 ~550 ms CPU / 1 s) – na Pi 3 nejdřív změřit.
- 2026-12-08: informační displej 320×240 (video výstup Pi, okno Windows) a knoby / táhla klávesnice (CC 20–27 / 70–78) pro všechny enginy. Neověřeno na desce ani se skutečnou klávesnicí.
- 2026-12-09: engine SID (Commodore 64 MOS 6581 / CSG 8580, reSIDfp z libresidfp 1.3.0, GPL-2.0-or-later, 3 hlasy, 9 programů, #21, SysEx `15`), odebrán z plánovaných enginů v menu, viz `TODO_SID.md`. Kernel nepřeložen (zákaz buildů pro Pi), objekty ověřeny překladem s přepínači kernelu (`tests/sid/check_aarch64.sh`); na PC ~65–85 ms CPU / 1 s – na Pi 3 změřit.
- 2026-12-15: **Windows verze – SoundFont** (navrženo 2026-12-07) hotovo: FluidSynth
  2.3.1 bez glib (záplata kernelu + `patches/fluidsynth-2.3.1-win.patch`) přeložen
  MinGW ve `win/build_win.sh`, engine 1 ve `win/hat.cpp` se skupinami, variantami,
  presety a SysEx `02`. Render test do WAV `tests/soundfont/build_render_test.sh`
  OK (Linux v Dockeru), Windows build OK. TinySoundFont nebyl potřeba.
- 2026-12-17: enginy přečíslované podle druhu (0 MT-32, 1 SoundFont, …, 43 Pd); pořadí menu
  = `TSynth`, kód, dokumentace i web. Ověřeno host testem, aarch64 syntaxí a Windows buildem.
- 2026-12-17: první plný build kernelu Pi od 8. 12. (s JV-880): opraveny `.d` libpd, matematika C99,
  kolize symbolů a `KERNEL_MAX_SIZE` (8 → 24 MB). `out\sdcard` připraveno, na desce neověřeno.
- 2026-12-18: engine OPL3 – varianty čipů Creative CQM (Nuked CQM) a ESS ESFM (ESFMu, režim OPL3),
  kopie jader z 86Box `397e850f`. Host test (3 čipy) a Windows build OK; na desce neověřeno.
- 2026-12-23: chybějící volitelná ROM je vidět na OLED a informačním displeji
  (`GetOptionalRomNote`), sekce „ROM a data enginů“ v README_ACRSynth.md.
- 2026-12-23: opraveno – menu mělo limit 64 položek, s 60 enginy a 7 skupinami SoundFontů
  v něm chyběly Speech a SNES (Windows); `CPanel::MaxEngines` = 128.
- 2026-12-24: přehrávač MIDI souborů na tlačítku 2 (`CMIDIPlayer`), host test a překlad pro Pi
  i Windows OK; v aplikaci ani na desce neověřeno.
