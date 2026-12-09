# TODO – OPL4 (Yamaha YMF278B + YRW801, přehrávač GM z 86Boxu)

## bugs / neověřeno
- (2026-12-09) **Zvuk s ROM YRW801 neověřen:** uživatel zatím nemá `yrw801.rom`
  (2 MB, 2 097 152 B; Windows `out\win\opl4\`, karta `opl4/`). Až bude: spustit
  `tests/opl4` s `/roms` (ladění A4, bicí, demo WAV) a selftest; poslechem
  zkontrolovat úroveň (gain), stereo, bicí a srovnat s 86Boxem (OPL4-ML).
- (2026-12-09) **Pi 3 neověřeno** (kernel se nestavěl): překlad toolchainem
  aarch64-none-elf, zátěž z logu („Render load …“), zvuk, OLED, paměť (ROM 2 MB
  se kopíruje do jádra, při načtení krátce 2× 2 MB).

## recommended
- (2026-12-09) Start kernelu: engine při zapnutí vždy načte 2 MB ROM, i když se
  nepoužije. Zvážit odložený start (jako `TODO_SC55.md`, `TODO_SOUNDSCAPE.md`);
  `Initialize()` by mohl ROM předat jádru bez druhé kopie.
- (2026-12-09) Tabulka názvů programů GM je zkopírovaná ze `sscapecore.cpp`
  (SoundScape se v této podsession neměnil) – sloučit do společné tabulky GM.
- (2026-12-09) Přehrávač 86Boxu ignoruje aftertouch, CC 0/32 (banky), CC 93 a
  NRPN; YRW801 má jen GM sadu, takže banky nedávají smysl. Případně doplnit
  sostenuto (CC 66) a soft (CC 67).

## new features
- (2026-12-09) Varianty: jiné ROM pro OPL4 (např. YRW801 vs. vlastní banky
  v SRAM) – teď jen jedna ROM, varianty 0.
- (2026-12-09) FM část OPL4 (OPL3) je v čipu k dispozici: varianta „OPL3 + wavetable“
  (FM bicí / nástroje přes 86Box OPL3 přehrávač) – zatím nepoužito.

## optimalization
- (2026-12-09) `ymf278b::generate()` taktuje i FM engine (18 kanálů OPL3,
  ~49,5 kHz), přestože GM přehrávač FM nepoužívá. Na PC ~30–40 ms CPU / 1 s;
  na Pi 3 odhad 5–10× víc. Úspora: podtřída jako `CImfcCore::CChip`, která taktuje
  a míchá jen `m_pcm` (výstup DO2 bez FM).
