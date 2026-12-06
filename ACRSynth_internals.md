# ACRSynth – změny implementace vůči mt32-pi

## Enginy

- **Hammond** (2026-12-05): `CHammondSynth` (`src/synth/hammondsynth.cpp`),
  setBfree jako submodul `external/setBfree` (`39a2106`), knihovna přes
  `setbfree.mk` (bez `-Werror`).
- **DX7** (2026-12-06): `CDexedSynth` (`src/synth/dexedsynth.cpp`), Synth_Dexed
  jako submodul `external/Synth_Dexed` (`e3f524c`, codeberg). Zdroje se překládají
  přímo v `Kernel.mk` (objekty musí být v `OBJS` před `include Rules.mk`) s `-w`.
  - `include/dexedcompat/arm_math.h`: náhrada CMSIS-DSP (jen funkce, které
    Synth_Dexed volá), místo celé knihovny CMSIS.
  - `CDexedEngine` (podtřída `Dexed`): zpřístupní chráněné `getSamples()` a
    `LoadVoice()` obnoví hlas hned po načtení (jinak první render resetuje obálky
    nových not do fáze 3 – viz `TESTS_DEXED.md`).
  - Banky `.syx` (4104 B) ze `SD:dexed`, max. 128 + 1 banka přijatá SysExem,
    drží se v RAM (~520 KB).

## Úpravy upstream kódu

- `include/midiparser.h`: `SysExBufferSize` 1000 → 4104 (banka DX7).
- `src/mt32pi.cpp`: inicializace a přepínání nových enginů, tlačítka 1/2,
  hlasitost hlášená na LCD pro všechny enginy mimo MT-32.
- `include/config.def`, `include/config.h`, `include/synth/synth.h`: sekce
  `[hammond]`, `[dexed]`, hodnoty `default_synth`, `TSynth`.
- `.github/workflows/ci.yml`: artefakty v4, CMake 4 (`CMAKE_POLICY_VERSION_MINIMUM`),
  glib, GeneralUser GS z autorova GitHubu.
