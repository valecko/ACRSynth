# TESTS – DEXED (engine DX7 / Synth_Dexed)

<!-- INDEX:START -->
<!-- INDEX:END -->

## 2026-12-06 14-55-00 dexed_wav_test – render DX7 enginu na PC
- Stav: **OK** · Opakovat: ano · Prostředí: Docker · Klíče: DEXED, DX7, WAV, SYSEX, BANK

Spouští Synth_Dexed stejně jako `src/synth/dexedsynth.cpp` (stejná náhrada
`arm_math.h`, stejné `LoadVoice`) nativním g++ v kontejneru `mt32pi-build` a
zapisuje `out/dexed_test.wav` (19 s, 48 kHz stereo).

Spuštění (z kořene repozitáře, předtím musí proběhnout `docker/build_hammond.sh`,
který naklonuje Synth_Dexed do svazku `mt32pi-work`):

```powershell
docker run --rm -v mt32pi-work:/work -v "D:\Sources\CPP\ACRSynth:/src:ro" -v "D:\Sources\CPP\ACRSynth\out:/out" mt32pi-build sh /src/tests/dexed/build_dexed_test.sh
```

Soubory: `tests/dexed/dexed_wav_test.cpp`, `tests/dexed/build_dexed_test.sh`,
`tests/dexed/compat/circle/timer.h` (náhrada Circle pro PC).

Kontroly a výsledek (gain 0,5 jako výchozí `[dexed] gain`):

| Část | Výsledek |
|---|---|
| 1. vestavěný hlas FM-Piano, akord 4 not | špička 0,824, RMS 0,077, po uvolnění ticho |
| 2. hlasy 1–3 z banky (VMEM, `decodeVoice`) | FM-Rhodes 0,541 · FM-Rhodes2 0,629 · Meinecke 0,084 |
| 3. varianty enginu MSFA / MkI / OPL | 0,362 / 0,496 / 0,581 |
| 4. 16 not najednou | špička 0,962 (bez limiteru), max. blok 1,35 ms z 2,67 ms (x86 bez NEON, jen orientačně) |

Banka pro část 2 je z příkladu `examples/Banks/banks.h` v Synth_Dexed (jen pro
test, nešíří se).

První běh (stejný den) ukázal **ticho u všech načtených hlasů** – viz
diagnostika níže. Druhý běh ukázal přebuzení akordu (špička > 1) při gain 1,0 →
výchozí gain 0,5 a měkký limiter v enginu.

## 2026-12-06 14-40-00 diag_voice_groups / diag_voice_blocks – ticho po načtení hlasu
- Stav: **DIAGNOSTIKA** · Opakovat: ne · Prostředí: Docker · Klíče: DEXED, DX7, EG, REFRESH

`tests/dexed/diag_voice_blocks.cpp`: po `loadVoiceParameters()` a hned `keydown()`
(bez renderu mezi tím) nota „hraje“, ale výstup je 0.
`tests/dexed/diag_voice_groups.cpp`: prohazuje skupiny parametrů mezi init hlasem
a FM-Piano. Zvuk vrátí jen OP1 z init hlasu (L3 = 99).

Příčina: `loadVoiceParameters()` jen nastaví `refreshVoice`; první `getSamples()`
pak zavolá `Dx7Note::update()` a obálka živých not skočí do fáze 3. Operátory se
sustain level L3 = 0 jsou okamžitě potichu. Na desce by to postihlo notu přijatou
mezi program change a dalším renderem (typicky MIDI soubor).
Oprava: `CDexedEngine::LoadVoice()` provede obnovu hned (`lfo.reset`,
`refreshVoice = false`); `loadVoiceParameters()` stejně předtím zastaví všechny noty.

## 2026-12-06 14-50-00 build kernelu s Dexedem (Docker)
- Stav: **OK** · Opakovat: ano · Prostředí: Docker · Klíče: DEXED, BUILD, KERNEL, DOCKER

`docker/build_hammond.sh` (pi3-64): 0 varování, `kernel8.img` 616 481 B gzip
(bez Dexedu 586 217 B). Zdroje Synth_Dexed se překládají s `-w` (třetí strana),
vlastní kód s `-Werror -Wextra`.

## Neověřeno
- Běh na Pi 3 (zvuk, zátěž CPU při 16 notách s NEON, LCD, tlačítko 2, SysEx banka
  4104 B přes MIDI). Na desku jen po dotazu.
