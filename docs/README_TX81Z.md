# TX81Z – 4-operátorová FM Yamaha (engine 29)

Uživatelský popis (varianty, CC, nastavení) je v `README_ACRSynth.md`, kapitola
„32 · TX81Z“. Tady je stavba enginu a zdroje.

## Zdroje a licence
- **ymfm** (Aaron Giles, BSD-3), submodul `external/ymfm` (`81aec25`), stejná kopie
  jako OPL3, IMFC a FM Chips: `ymfm_opz.cpp` (YM2414) a `ymfm_opm.cpp` (YM2164).
- **Formát bank** podle editoru **Edisyn** (Sean Luke, Apache-2.0):
  `edisyn/synth/yamaha4op/Yamaha4Op.java` (VMEM, VCED, ACED) a
  `edisyn/synth/yamahafb01/YamahaFB01.java` (FB-01). Převzaty jen offsety a
  bitová pole, žádný kód; soubory se nestahovaly (čteno na GitHubu 2026-12-11).
- Vestavěné hlasy jsou vlastní (žádné tovární banky Yamaha).

## Soubory
| Soubor | Obsah |
|---|---|
| `include/synth/tx81zsynth.h`, `src/synth/tx81zsynth.cpp` | `CTX81ZSynth` (CSynthBase): banky ze `SD:tx81z/*.syx`, SysEx, varianta = banka, preset = hlas, LCD, zátěž |
| `include/synth/tx81z/tx81zcore.h`, `src/synth/tx81z/tx81zcore.cpp` | `CTX81ZCore`: čip (ymfm), MIDI vrstva, registry, převzorkování windowed-sinc |
| `include/synth/tx81z/tx81zvoice.h`, `src/synth/tx81z/tx81zvoice.cpp` | hlas v podobě registrů, čtení VMEM / VCED / ACED / FB-01, vestavěné hlasy |
| `src/synth/tx81z/tx81zymfm.cpp` | překlad `ymfm_opz.cpp` s opravou pevné frekvence |
| `tests/tx81z/` | host test (WAV, banky), kontrola překladu aarch64 |
| `sdcard/tx81z/README.txt` | složka bank na SD kartě |

## Jak to funguje
- **Hlas** (`TTX81ZVoice`) je uložený blízko registrům: operátory v pořadí slotů
  čipu M1, M2, C1, C2 (= TX OP4, OP2, OP3, OP1 = pořadí bloků ve VMEM), TL, SL
  v hodnotách čipu; CRS 0–63 se převádí na MUL + DT2 tabulkou (64 kombinací
  MUL × {1; 1,41; 1,57; 1,73} odpovídá tabulce poměrů TX81Z, chyba ≤ 0,06).
  Algoritmy TX81Z 1–8 = OPM 0–7, feedback má OP4 (M1).
- **OPZ v ymfm:** klíč (bit 6 registru 0x20+k) se zpracuje jen pro kanál zapsaný do
  0x08; zápis 0x08 zároveň obnoví SL/RR a EG shift / reverb z „presetové“ paměti
  čipu. Ta se plní zápisy E0 a C0 (bit 5) po alternativním zápisu 0x40 (bit 7 =
  vlna + FINE), proto se SL/RR píše vždy trojicí 0x40 alt → 0xC0 alt → 0xE0.
  Výstup: 0x30 bit 0 (levý + pravý) a 0x20 bit 7 (pravý); KF je v 0x30 bity 2–7.
- **OPP** (YM2164 = YM2151): klíč přes 0x08 (sloty 0x78), L+P v 0x20. Takt 4 MHz:
  tabulka kódů not OPM platí pro 3,579545 MHz, ladění se koriguje o −1,92 půltónu.
- **Výška:** u = MIDI nota + transpozice + bend − 13 (MIDI 69 → oktáva 4, nota A
  = 440 Hz); KC = oktáva << 4 | kód noty (C# … C = 0,1,2,4,5,6,8,9,10,12,13,14),
  KF = 1/64 půltónu.
- **Hlasitost:** TL nosičů + 40·log10(CC 7 · CC 11) v krocích 0,75 dB; velocity a
  level scaling na všechny operátory (vypnutý operátor FB-01 = TL 127).
- **Opakovaný úhoz:** vypnutí klíče a 2 vzorky čipu (do FIFO před převzorkovačem),
  pak zapnutí – čip musí vidět klíč vypnutý.
- **Převzorkování:** polyfázový filtr 32 odboček × 128 fází (lineární interpolace
  mezi fázemi), Kaiser β = 7, střed přechodu 0,43 × menší z kmitočtů (20,6 kHz při
  48 kHz). Zbytek po odečtení sinu A4 −51 dB (OPZ) / −53 dB (OPP), převážně
  kvantování čipu.
- **Oprava ymfm:** `opz_registers::compute_phase_step` v režimu pevné frekvence
  počítá krok fáze `(75·f) >> 12`, fáze má ale 10 desetinných bitů → tón 1024×
  nižší. `tx81zymfm.cpp` vloží `ymfm_opz.cpp` s makrem `op_fix_range(o) + 10`
  (ymfm se nemění ani nekopíruje; `ymfm_opz.cpp` se proto jinde nepřekládá).
