# TODO – AMY (engine AMY: Juno-6, DX7, bicí)

## bugs

- **Nota hned po program change se ztratí** (zjištěno 2026-12-06 v testu na PC):
  AMY načítá patch asynchronně; nota poslaná ve stejném okamžiku zazní až po
  ~0,1 s nebo vůbec. U MIDI souborů (PC + nota na stejném ticku) to bude slyšet.
  Možné řešení: po program change odložit noty daného kanálu o jeden blok AMY.

## new features

- **Volba syntezátorů a kanálů v mt32-pi.cfg** (navrženo 2026-12-06): dnes pevně
  výchozí sada AMY (Juno-6 ch 1, DX7 ch 2, bicí ch 10). AMY umí libovolné
  syntezátory na libovolných kanálech (události `synth`, `patch_number`).
- **Efekty AMY** (navrženo 2026-12-06): reverb, chorus, echo jsou v konfiguraci
  AMY (`features`) – zpřístupnit.
- **48 kHz přímo** (navrženo 2026-12-06): AMY má rate napevno (44,1 kHz mimo
  Daisy/web); převzorkování lineární interpolací – případně kvalitnější filtr.

## recommended

- **Ověření na Pi 3** (navrženo 2026-12-06): zvuk, zátěž CPU, start kernelu s
  `KERNEL_MAX_SIZE` 8 MB. Viz `TESTS_AMY.md`.

## deník

- 2026-12-06: engine AMY (`1f65265`, MIT) zapojen jako 9. engine (`default_synth =
  amy`, sekce `[amy]`), build v Dockeru OK, test na PC OK. Zvýšen
  `KERNEL_MAX_SIZE` Circle na 8 MB.
