# TODO – DEXED (engine DX7 / Synth_Dexed)

## bugs

- (žádné známé)

## new features

- **Výběr hlasu a banky z menu** (navrženo 2026-12-06): dnes jen program change,
  bank select (CC 0/32) a tlačítko 2 (další banka). Napojit na menu enginů
  (`TODO_ACRSynth.md`).
- **Více hlasových generátorů (TG)** (navrženo 2026-12-06): MiniDexed umí až 8 TG
  na různých kanálech (performance). Engine má celý výkon, Pi 3 by mělo zvládnout
  4–8 TG – změřit.
- **Ukládání hlasu přijatého SysExem** (navrženo 2026-12-06): banka přijatá přes
  SysEx žije jen v RAM do restartu.
- **Reverb / efekty** (navrženo 2026-12-06): MiniDexed má reverb (`effect_platervbstereo`);
  engine je dnes suchý a mono.

## recommended

- **Výchozí banky na SD** (navrženo 2026-12-06): `sdcard/dexed/` je prázdná (jen
  README). Najít banky s jasnou licencí k přibalení, originály do
  `archive\banks\dexed\` s README.
- **Ověření na Pi 3** (navrženo 2026-12-06): zvuk, zátěž CPU (16 not, engine MkI),
  LCD, tlačítko 2, SysEx banka 4104 B. Viz `TESTS_DEXED.md`, oddíl Neověřeno.

## optimalization

- **Mono výstup** (2026-12-06): render je mono a kopíruje se do obou kanálů.

## deník

- 2026-12-06: engine DX7 (Synth_Dexed `e3f524c`) zapojen jako 4. engine
  (`default_synth = dexed`, sekce `[dexed]`), build v Dockeru OK, test renderu OK.
  Opravena ztráta attacku po načtení hlasu (`CDexedEngine::LoadVoice`).
