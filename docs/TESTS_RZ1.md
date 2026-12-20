# TESTS – RZ1 (Casio RZ-1, uPD934G z MAME)

ROM RZ-1 nejsou volně šiřitelné: nejsou v gitu, v `sdcard/` ani
v `out\sdcard\`. Test bez ROM používá syntetické ROM (v každém zvuku sinus
s jinou periodou), se složkou ROM se spustí i část 3 (mount jen pro čtení).

<!-- INDEX:START -->
<!-- INDEX:END -->

## 2026-12-20 11-40-00 rz1_wav_test – uPD934G, MIDI vrstva a WAV
- Stav: **ČÁSTEČNĚ** · Opakovat: ano · Prostředí: Docker · Klíče: RZ1, MAME, UPD934G, WAV, ZÁTĚŽ, ROM

Překládá `rz1audio.cpp`, `rz1core.cpp` (`-Wall -Wextra -Werror`) a
`tests/rz1/rz1_wav_test.cpp` nativním g++ v kontejneru `mt32pi-build`.
Výstup do `out/rz1/` (`rz1_synthetic.wav`, s ROM `rz1_roms.wav`).

```powershell
powershell -ExecutionPolicy Bypass -File tests\rz1\run_rz1_test.ps1
powershell -ExecutionPolicy Bypass -File tests\rz1\run_rz1_test.ps1 D:\Sources\CPP\ACRSynth\archive\roms\rz1
```

Části testu:
1. **Dekodér WAV:** 8 / 16 bitů, mono / stereo, převzorkování 44,1 kHz →
   20 kHz, oříznutí na 4096 vzorků, neplatné soubory odmítnuty.
2. **Syntetické ROM:** každý z 12 zvuků má vlastní periodu → výška ověří
   začáteční adresu z tabulky i takt 20 kHz; ladění (×2), konec vzorku (basový
   buben skončí po 1626 vzorcích = délka z tabulky), akcent / normál 2,5×,
   přerušení na kanálu čipu (tom 1 / tom 2), hlasitosti CC 110–117, master
   CC 118, panorama kitu 1, vzorek uživatele (500 Hz, 100 ms), kanál 10.
3. **Zátěž** 16 zvuků na 8 kanálech, 10 s.
4. **ROM** (jen se složkou): CRC32, 12 zvuků → `rz1_roms.wav`, výpis
   prvního vzorku zvuku (blízko nuly = adresa sedí).

| Část | Výsledek 2026-12-20 |
|---|---|
| 1 WAV | OK |
| 2 adresy a takt | OK – všech 12 zvuků se správnou periodou |
| 2 ostatní | OK – ladění ×2, konec po 1626 vzorcích, akcent 2,5×, master 1,25, panorama 1,667 |
| 2 úroveň | součet 8 plných sinusů 2,44 (limiter enginu); jeden akcent 0,39 |
| 3 zátěž | 0,42–0,63 % jádra PC → odhad Pi 3 3–9 % |
| 4 ROM | **neověřeno** – ROM nejsou k dispozici |

Poučení: kontrolu podílu hi-hatu je nutné dělat po CC 120 – tomy z předchozí
části ještě doznívají a zkreslí poměr.

## 2026-12-20 12-00-00 check_aarch64 – překlad RZ1 pro kernel Pi
- Stav: **OK** · Opakovat: ano · Prostředí: Docker · Klíče: RZ1, AARCH64, BUILD, PI3

`tests/rz1/check_aarch64.sh`: přeloží `rz1audio.cpp`, `rz1core.cpp` a
`rz1synth.cpp` přepínači kernelu (`-Werror`). Výsledek „aarch64 OK“,
.text 13 821 B. Zapojení do společných souborů viz `TESTS_TR707.md`
(`check_aarch64_integration`, `controllermap_test`, `build_win`).

```powershell
docker run --rm -v mt32pi-work:/work:ro -v "D:\Sources\CPP\ACRSynth\.claude\worktrees\engine-tr707-rz1-7e5b7b:/src:ro" mt32pi-build sh /src/tests/rz1/check_aarch64.sh
```
