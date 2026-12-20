# TESTS – TR707 (Roland TR-707, obvody z MAME)

ROM TR-707 nejsou volně šiřitelné: nejsou v gitu, v `sdcard/` ani
v `out\sdcard\`. Test bez ROM používá syntetické vzorky (sinus) sestavené
v paměti; se složkou ROM (jména souborů z MAME, viz `sdcard/tr707/README.txt`)
se spustí i část 3. Složka ROM se mountuje **jen pro čtení**.

<!-- INDEX:START -->
<!-- INDEX:END -->

## 2026-12-20 11-30-00 tr707_wav_test – obvody TR-707 a MIDI vrstva
- Stav: **ČÁSTEČNĚ** · Opakovat: ano · Prostředí: Docker · Klíče: TR707, MAME, ZÁTĚŽ, ROM

Překládá `tr707audio.cpp` a `tr707core.cpp` (`-Wall -Wextra -Werror`) a
`tests/tr707/tr707_wav_test.cpp` nativním g++ v kontejneru `mt32pi-build`.
Výstup do `out/tr707/` (`tr707_synthetic.wav`, s ROM `tr707_roms.wav`).
Návratový kód 0 = OK.

```powershell
powershell -ExecutionPolicy Bypass -File tests\tr707\run_tr707_test.ps1
powershell -ExecutionPolicy Bypass -File tests\tr707\run_tr707_test.ps1 D:\Sources\CPP\ACRSynth\archive\roms\tr707
```

Části testu:
1. **Syntetické ROM** (sinus s periodou 32 vzorků v každé oblasti hlasu,
   poslední 2 bajty 0x80 = ticho, aby DAC na konci nedržel hodnotu): výška
   všech 10 hlasů = takt / 32 (25 kHz → 781 Hz, 12,5 kHz → 391 Hz), ladění
   CC 102–109 (×2 = oktáva), prokládané varianty (bit 0 adresy), konec vzorku
   (bas 4096 vzorků), akcent (velocity 127 / 1 = 1,95×), táhla CC 110–117
   a master CC 118, panorama kitu 0 / mono kitu 1, hi-hat (zavřený krátký,
   zavřený dusí otevřený), start činelu až po spouštěcím impulsu, kanál 10,
   CC 120, bez NaN.
2. **Zátěž** všech 10 hlasů naplno, 10 s při 48 kHz.
3. **ROM** (jen se složkou ROM): CRC32, všech 15 zvuků → `tr707_roms.wav`.

| Část | Výsledek 2026-12-20 |
|---|---|
| 1 výšky | OK – všechny hlasy do 0,5 % (781 / 391 Hz) |
| 1 ladění, varianty | OK – CC 127 ×2; varianta 2 / 1 = 0,444 (jiná oblast ROM) |
| 1 akcent, mix | OK – akcent 1,95×; táhlo 0 ztlumí, master; panorama L/P 2,136 |
| 1 hi-hat, činely | OK – zavřený doznívá rychleji, dusí otevřený; crash začne po 48 vzorcích |
| 1 úroveň | jeden plný bas při akcentu 1,116 (jako MAME); součet 10 sinusů ve fázi 4,32 – jen informace (limiter enginu) |
| 2 zátěž | 1,6–2,0 % jádra PC (48 kHz) → odhad Pi 3 12–30 % |
| 3 ROM | **neověřeno** – ROM nejsou k dispozici |

Poučení: syntetická ROM musí končit hodnotou 0x80 (nula DAC), jinak DAC po
konci čítače drží poslední vzorek a kontrola „hlas skončil“ selže – stejně se
chová originál (drží poslední bajt ROM, který je v originále ticho).

## 2026-12-20 11-50-00 controllermap_test – profily TR-707 a RZ-1
- Stav: **OK** · Opakovat: ano · Prostředí: Docker · Klíče: TR707, RZ1, CC, CONTROLLERMAP, INFOSCREEN

`tests/infoscreen/controllermap_test.cpp`: profily TR-707 a RZ-1 – K1–K8 →
CC 102–109, F1–F8 → CC 110–117, F9 → CC 118 (kanál zůstává); static_assert
počtu profilů podle `TSynth` prošel. Spuštěno bez sdíleného svazku (worktree
jako `/src`, výstup do `out\` worktree), příkaz v hlavičce
`tests/infoscreen/build_infoscreen_test.sh`.

## 2026-12-20 12-00-00 check_aarch64 – překlad TR707 pro kernel Pi
- Stav: **OK** · Opakovat: ano · Prostředí: Docker · Klíče: TR707, AARCH64, BUILD, PI3

`tests/tr707/check_aarch64.sh`: přeloží `tr707audio.cpp`, `tr707core.cpp` a
`tr707synth.cpp` přepínači kernelu (aarch64-none-elf, `-Werror`), bez buildu
kernelu – sdílený svazek `mt32pi-work` jen ke čtení. Výsledek „aarch64 OK“,
.text 15 241 B.

```powershell
docker run --rm -v mt32pi-work:/work:ro -v "D:\Sources\CPP\ACRSynth\.claude\worktrees\engine-tr707-rz1-7e5b7b:/src:ro" mt32pi-build sh /src/tests/tr707/check_aarch64.sh
```

## 2026-12-20 12-15-00 check_aarch64_integration – společné soubory pro Pi
- Stav: **OK** · Opakovat: ano · Prostředí: Docker · Klíče: TR707, RZ1, AARCH64, BUILD, PI3

`tests/tr707/check_aarch64_integration.sh`: přeloží `mt32pi.cpp`, `panel.cpp`,
`controllermap.cpp` a `config.cpp` (zapojení enginů TR707 a RZ1) přepínači
kernelu Pi s `-Werror`, objekty do `/tmp` kontejneru. Náhrada plného buildu
kernelu, který podsession nesmí dělat. Výsledek „aarch64 integration OK“.
**Plný build kernelu (link, velikost) neověřen** – udělá hlavní session.

## 2026-12-20 12-30-00 build_win – Windows exe s TR707 a RZ1
- Stav: **ZASTARALÉ** · Opakovat: ne · Prostředí: Docker · Klíče: TR707, RZ1, WIN, BUILD

Spuštěný build (`WIN_WORK=/work/win-drums`) byl ukončen před dokončením:
podle pravidla v `CLAUDE.md` podsession nedělá Windows ani Pi build. Build
Windows exe s TR707 a RZ1 udělá hlavní session ze sloučené větve `main`.
Náhradou v podsession je `check_aarch64_integration` (zapojení do společných
souborů) a host testy.
