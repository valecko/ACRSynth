# TODO – THEREMIN (monofonní theremin, vlastní DSP)

## bugs / neověřeno
- (2026-12-09) **Pi 3 neověřeno** (kernel se v podsession nestavěl – zákaz):
  překlad toolchainem aarch64-none-elf, zvuk, OLED (řádek s notou a centy), zátěž
  (na PC ~2–3 ms / 1 s, na Pi 3 čekáme do ~30 ms / 1 s), knoby a táhla klávesnice
  (K1 délka klouzání, F1 anténa hlasitosti).
- (2026-12-09) **Poslech presetů** – hodnoty presetů jsou navržené od stolu
  a ověřené jen měřením (ladění, špička, harmonické). Poslechem doladit hlavně
  Vocal (formant), Martian a Deep Bass (úroveň vůči ostatním enginům, `gain`).

## recommended
- (2026-12-09) Knob K8 je volný – kandidát např. náběh vibrata nebo síla formantu
  (teď jen na táhlech F7 / F6).
- (2026-12-09) Program change vrací knoby na hodnoty presetu; po změně presetu se
  fyzická poloha knobů od zvuku liší (jako u ostatních enginů). Případně
  „soft takeover“ v `CControllerMap`.
- (2026-12-09) Panel: varianta = model jen pro aktuální zvuk – po výběru presetu
  se model vrátí na model presetu. Uživatel může chtít model „zamknout“.

## new features
- (2026-12-09) Lehký dozvuk (allpass/comb, např. Schroeder 4+2) jako alternativa
  k echu – teď je jen echo (stereo dvě odbočky jedné linky).
- (2026-12-09) Breath controller (CC 2 už je anténa hlasitosti) – ověřit
  s dechovým ovladačem, případně křivku citlivosti.
- (2026-12-09) Uživatelské presety (uložení hodnot knobů na SD).

## optimalization
- (2026-12-09) Oscilátor a filtry počítají každý vzorek i v tichu (obálka 0);
  když `IsSounding()` = false a echo je prázdné, šlo by blok přeskočit
  (výstup nuly). Při ~2–3 ms / 1 s na PC zatím netřeba.

## deník
- (2026-12-09) Engine č. 23 vytvořen v podsession `engine-theremin` (worktree,
  větev `claude/engine-theremin-309c15`): jádro, wrapper, menu, cfg, profil
  knobů, host test, Windows selftest.
- (2026-12-09) Změna zadání: výška jen z MIDI kláves, anténa výšky (CC 16) odebrána,
  K1 = délka klouzání (CC 5), pitch bend výchozí ±2 (dříve ±12).
