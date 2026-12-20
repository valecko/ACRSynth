# TESTS – MKS-20 (Roland SA piano, librdpiano)

ROM Rolandu nejsou v gitu ani v `out\sdcard\`. Test s ROM je čte z
`archive\roms\mks20\` (ve worktree z hlavní složky projektu), složka se
mountuje **jen pro čtení**. Bez ROM běží jen část 1–3.

<!-- INDEX:START -->
<!-- INDEX:END -->

## 2026-12-20 15-30-00 mks20_test – jádro, tabulka ROM a zátěž čipu SA
- Stav: **ČÁSTEČNĚ** · Opakovat: ano · Prostředí: Docker · Klíče: MKS20, RDPIANO, ROM, ZÁTĚŽ

Překládá převzaté `mcu.cpp`, `sound_chip.cpp`, `spaced.cpp` (`-w`), vlastní
`mks20core.cpp` (`-Wall -Wextra -Werror -Wno-missing-field-initializers`)
a `tests/mks20/mks20_test.cpp` nativním g++ (`-std=c++14`) v kontejneru
`mt32pi-build`. Výstup do `out/mks20/` (`mks20_<model>_demo.wav`, jen s ROM).
Návratový kód 0 = OK, 1 = chyba.

```powershell
powershell -ExecutionPolicy Bypass -File tests\mks20\run_mks20_test.ps1
powershell -ExecutionPolicy Bypass -File tests\mks20\run_mks20_test.ps1 D:\cesta\k\rom
```

Části testu:
1. **Tabulka ROM:** velikosti (8 kB program, 128 kB vlny a parametry), prázdná
   složka hlásí chybějící `RD200_B.bin`; chybová hláška „Missing MKS-20 ROMs“
   a nápověda `CPanel::NeedFor` „MKS-20 ROMs -> mks20/“ se vejdou na OLED
   (≤ 21 znaků); názvy 8 zvuků obou modelů.
2. **Emulace s nulovými ROM** (smoke test): `Start()`, 1 s renderu bez NaN,
   program change, CC 102, AllSoundOff; MEAS doby emulace a změny zvuku.
3. **Nejhorší případ čipu SA:** všech 16 hlasů × 10 částí aktivních (syntetické
   vlny), 1 s `update()` na 20 a 32 kHz; chorus SpaceD 1 s na 32 kHz.
4. **S ROM** (každý model, jehož ROM jsou ve složce): CRC32 souborů, pro každý
   zvuk A4 autokorelací ±15 centů, akord 16 not velocity 127 bez NaN a
   s peakem < 1 (+ MEAS doby renderu), sustain (držený dozvuk > 4× silnější
   než po puštění pedálu), ukázka `mks20_<model>_demo.wav`.

**Výsledek 2026-12-20 (bez ROM):** části 1–3 OK (`ALL OK`), část 4 přeskočena
– **ROM zatím nejsou k dispozici**, proto stav ČÁSTEČNĚ. Měření (PC v Dockeru,
tři běhy, rozptyl je velký – na PC běžely i jiné buildy):

| Měření | ms CPU na 1 s zvuku |
|---|---|
| emulace s nulovými ROM (CPU + čip s „náhodnými“ registry), s chorusem | 289–455 |
| totéž bez chorusu | 370 |
| čip SA, 160 aktivních částí, 20 kHz | 277–385 |
| čip SA, 160 aktivních částí, 32 kHz | 401–690 |
| chorus SpaceD, 32 kHz | 1,8 |
| `Start()` (dekódování vln, reset firmwaru, 1024 vzorků) | 112 ms jednorázově |
| 8 změn zvuku | 16 ms |

Odhad Pi 3 (A53 1,2 GHz, kód s náhodnými přístupy do 768 kB tabulek vzorků,
typicky 6–10× pomalejší než PC): nejhorší případ čipu **1,7–4 s na 1 s zvuku
= víc než jedno jádro**. Běžné hraní (doznívající noty, nečinné části se
přeskakují) změří až test s ROM a log „Render load“ na desce – viz
`TODO_MKS20.md`, sekce optimalization.

Poučení: pád s nulovými ROM – registry částí čipu nebyly inicializované a
`waverom_addr` četl mimo 128 kB pole; opraveno v převzatém `sound_chip`
(nulové registry, maska adresy, viz `ACRSynth_internals.md`).

## 2026-12-20 15-50-00 check_aarch64 – překlad MKS-20 pro kernel Pi
- Stav: **OK** · Opakovat: ano · Prostředí: Docker · Klíče: MKS20, AARCH64, KERNEL, BUILD

`tests/mks20/check_aarch64.sh` přeloží `src/synth/mks20/*.cpp`,
`src/synth/mks20synth.cpp` a společné soubory se zapojením enginu
(`mt32pi.cpp`, `controllermap.cpp`, `config.cpp`, `panel.cpp`) přepínači
kernelu (`aarch64-none-elf`, `-std=c++14`, `-Werror`), objekty do `/tmp`
(kernel se nestaví, svazek `mt32pi-work` jen pro čtení).

```powershell
docker run --rm -v mt32pi-work:/work:ro -v "D:\Sources\CPP\ACRSynth:/src:ro" mt32pi-build sh /src/tests/mks20/check_aarch64.sh
```

Výsledek 2026-12-20: OK, objekty MKS-20 106 kB (text 105 937 B, bss 0 –
emulátor se alokuje na haldě: Mcu ~0,3 MB, čip SA ~1,1 MB, SpaceD ~0,26 MB,
ROM jednoho modelu ~0,9 MB).

## 2026-12-20 15-45-00 infoscreen + controllermap s MKS-20 (55 profilů)
- Stav: **OK** · Opakovat: ano · Prostředí: Docker · Klíče: MKS20, CONTROLLERMAP, INFOSCREEN, KNOBY

`tests/infoscreen/build_infoscreen_test.sh` (bez svazku `mt32pi-work`, výstup
do `out` worktree): static_assert počtu profilů (55 = TSynth 0–54 včetně
rezervací 47–53), profil MKS-20 (K1 CC 102, K6 CC 74, F1 CC 7, F9 zahozeno).

```powershell
docker run --rm -v "D:\Sources\CPP\ACRSynth:/src:ro" -v "D:\Sources\CPP\ACRSynth\out:/out" mt32pi-build sh /src/tests/infoscreen/build_infoscreen_test.sh
```

Výsledek 2026-12-20: OK.
