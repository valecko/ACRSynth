# TODO – ACRSynth (společné věci)

Engine-specifické úkoly patří do `TODO_<ENGINE>.md` (např. `TODO_HAMMOND.md`).

## new features

- **Výběr enginu z menu** (navrženo 2026-12-06). Dnes tlačítko 1 enginy jen
  cyklicky přepíná (MT-32 → SoundFont → Hammond). Má to být výběr z menu, kde se
  vybraný engine celý inicializuje a ostatní uvolní. Přepnutí není časově
  kritické a aktivní engine má mít celý výkon i celou RAM.
- **Další enginy** (navrženo 2026-12-06): pořadí a popis kandidátů je v
  `docs/NAVRH_MT32PI_SETBFREE.md`, sekce „Kandidáti na další enginy“
  (MiniDexed → OPL3 přes ymfm → MiniSynth Pi / Open303 → Plaits, AMY).

## bugs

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
    `libglib2.0-dev`). **Čeká na push a ověření.**

## recommended

- **README pro ACRSynth** (navrženo 2026-12-06). Na GitHubu se zobrazuje README
  převzaté z mt32-pi. Napsat vlastní (co je ACRSynth, enginy, build, SD karta) a
  upstream README ponechat odkazem.
- **Evidence podle CLAUDE.md** (navrženo 2026-12-06): `TODO_HAMMOND.md`,
  `TESTS_HAMMOND.md`, přesun `wintest/` do `tests/hammond/`, převzetí
  `tools/tests_index.py` z ACRComp, `ACRSynth_changes.md` (klíče cfg, SysEx,
  tlačítka).
- **Release balíček** (navrženo 2026-12-06): `ci.yml` balí `mt32-pi-*.zip` a
  stahuje GeneralUser GS z Google Drive (gdown), přejmenovat na ACRSynth a
  zvážit, jestli SoundFont stahovat jinak.

## deník

- 2026-12-06: build v Dockeru po přesunu do `D:\Sources\CPP\ACRSynth` ověřen
  (0 varování, `out/kernel8.img` 586 217 B, zkopírováno do `out/sdcard/`).
