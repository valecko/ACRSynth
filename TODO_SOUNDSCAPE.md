# TODO – SoundScape (Ensoniq SoundScape S-2000, 86Box)

## bugs / neověřeno
- (2026-12-09) **Zvuk se vzorkovou ROM neověřen:** uživatel zatím nemá
  `ensoniq.2m` (2 MB). V `out\win\soundscape\` je jen `ssromdmp.bin` (256 B =
  program 68000 dumperu ROM, ne ROM samotná). Až bude ROM: spustit
  `tests/soundscape` s `/roms` (ladění A4, bicí, demo WAV, all notes off, restart)
  a selftest; zkontrolovat úroveň (gain), stereo a ladění.
- (2026-12-09) Verze kódu: bootblock `scope.cod` čte bajt 0x12 ROM; s prázdnou ROM
  (0x12 = 0x00) vybral `SNDSCAPE.CO4`. Se skutečnou ROM ověřit, kterou verzi vybere
  a že `sndscape.co<verze>` hraje (test vypíše „code … (version n)“).
- (2026-12-09) **Pi 3 neověřeno** (kernel se nestavěl): překlad Musashi / softfloat
  / es5506 toolchainem aarch64-none-elf v Circle (setjmp z newlib, `-w`),
  zátěž z logu („Render load …“), čas startu (nahrání firmwaru ~0,3 s emulovaného
  času), zvuk, OLED.

## recommended
- (2026-12-09) Start kernelu: engine při zapnutí vždy načte 2 MB ROM a nabootuje
  firmware, i když se nepoužije. Zvážit odložený start (jako `TODO_SC55.md`).
- (2026-12-09) Hostitelské příkazy firmwaru: hlasitost MIDI (`0x84`/`0x86`) by mohla
  nahradit softwarovou hlasitost (`SetMasterVolume`), ale význam hodnot není
  dokumentovaný – teď se posílá 127 jen při startu.
- (2026-12-09) Firmware posílá i bajty hostiteli (MIDI IN karty, odpovědi); teď se
  zahazují. MIDI OUT desky (UART) se také zahazuje.

## new features
- (2026-12-09) SoundScape Elite / OPUS (efekty, jiný ODIE) – 86Box emuluje jen
  S-2000 (ODIE); ovladač ALSA zná i OPUS a VIVO.
- (2026-12-09) Varianty: případně výběr verze kódu (`sndscape.co0`–`co4`) ručně,
  pokud by bootblock vybral špatně.

## optimalization
- (2026-12-09) Na PC ~45–55 ms CPU na 1 s (68000 + OTTO, bez ROM). Na Pi 3 odhad
  5–10× víc (~250–500 ms) – mělo by stačit jedno jádro. Možnosti: 68000 spouštět po
  větších dávkách (teď 2× na vzorek kvůli MIDI frontě), OTTO jen pro aktivní hlasy.
