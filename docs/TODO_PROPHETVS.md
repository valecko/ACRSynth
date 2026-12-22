# TODO – Prophet VS (Sequential Prophet VS, PicoFaceVS)

## integrace do enginu Pico (51)
- (2026-12-21) Jádro `CProphetVSCore` je hotové; obal dělá engine Pico (jiná
  podsession). Převzít: nástroj „Prophet VS“ jako variantu, presety přes
  `GetPreset…`, banky `.syx` ze složky na SD (`LoadBank`), profil knobů a
  táhel z `docs/README_PROPHETVS.md`, gain 1,0 + soft limiter, zátěž do logu,
  README složky bank na SD a `.gitignore` pro ni. Postup je v
  `docs/README_PICO.md` (větev `claude/engine-pico-b27326`), oddíl „Přidání
  nástroje (Prophet VS)“: krok 1 chce `CProphetVSSynth : CSynthBase` – ten je
  hotový ve větvi `backup/prophetvs-standalone` (a4552b8,
  `src/synth/prophetvssynth.cpp`), jen přepsat na nové rozhraní jádra
  (`Initialize(rate)`, `Render(L, R, n)`) a klíče `[prophetvs]` na `vs_…` v `[pico]`.
- (2026-12-21) Do Makefile / `Kernel.mk` a `win/` přidat `provs_engine.cpp`
  s `-std=gnu++17 -w -isystem src/synth/prophetvs/picofacevs` a
  `prophetvscore.cpp` s `-std=gnu++17` (hlavičky PicoFaceVS potřebují C++17).

## bugs / neověřeno
- (2026-12-21) **Pi 3 neověřeno:** zvuk, zátěž (odhad 25–40 % jádra při
  8 hlasech), přepnutí banky `.syx` – až po integraci do enginu Pico.
- (2026-12-21) Neposlechnuto; poslechnout vlastní programy
  (`out\prophetvs\prophetvs_presets.wav` z host testu) a úroveň proti
  enginu Vector (24).
- (2026-12-21) Tovární banky VS (`.syx` uživatele) neověřeny – test používá
  jen syntetickou banku 100 programů. Po dodání banky do `archive\banks\prophetvs\`
  projít všechny programy (ticho, NaN, špička, Split / Double s linked programem).

## new features
- (2026-12-21) Arpeggiátor VS: engine ho má (`Engine::setArp`, latch,
  clocks/step, MIDI clock `arpTick`), ACRSynth ho nezapíná. Návrh: CC 80 =
  off / on / latch, MIDI clock (0xF8) do `arpTick` při externím hodinovém
  signálu, volba v `mt32-pi.cfg` (internal / midi) podle enginu Pico.
- (2026-12-21) Vlny z vlastní ROM VS OS r1.2 (přesné místo harmonické
  tabulky): přečíst soubor ROM ze složky nástroje na SD (např. `vs_os12.bin`, 64 KiB nebo dvě EPROM), vlny
  na 0xA0C0 + n·0xC0, mip úrovně spočítat jako `Engine::buildUserWaves`; engine
  má `kWaveDataVS` jako `constexpr` – patch na RAM pole.
- (2026-12-21) NRPN parametrů VS (CC 98/99 + 6/38, tabulka 14-1) – PicoFaceVS
  to má ve `vs_params.cpp` (s editorem); převzít jen příjem.
- (2026-12-21) MIDI režimy VS 3 (dva kanály pro Split / Double) a 4 (kanál na
  hlas): `Engine::layerOn`, `voiceOn` existují.
- (2026-12-21) Dump banky a vln přes MIDI (16 405 / 12 293 B) – buffer SysExu
  mt32-pi má 6 400 B; řešit společně s M1 (větší buffer nebo příjem po částech).
- (2026-12-21) Informační displej: joystick (poloha v kosočtverci a podíly A–D
  jako PicoFaceVS), `CProphetVSCore::GetJoystickX/Y` už existují.

## recommended
- (2026-12-21) Doladit vlastní programy po poslechu (úrovně jsou −4 až
  −14 dBFS špička; WIND a VS BRASS nejtišší).

## optimalization
- (2026-12-21) Po měření na Pi: pokud zátěž > 50 %, zvážit `kControlSamples`
  (32) nebo levnější výpočet koeficientu filtru (`tan`/`sin`/`cos` za řídicí
  takt a hlas).
