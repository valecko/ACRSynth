# TODO – TG100 (Yamaha TG100; H8/520 + GEW8 + YM3413 z MAME)

## bugs / neověřeno
- (2026-12-11) **Pi 3 neověřeno.** Kernel se nestavěl, proběhl jen
  `tests/tg100/check_aarch64.sh`. Na desce ověřit:
  - start s ROM v `SD:tg100/` (log „TG100 running…“);
  - **zátěž** z logu („Render load …“ každých 10 s). Na PC je ~110 ms bez not a
    ~120 ms se 16 notami. Pi 3 je zhruba 5–10× pomalejší, odhad je 55–120 %
    jádra, takže **může nestíhat**. Emulace H8/520 na 10 MHz běží i v tichu.
  - zvuk, OLED (program, hlasy), preset tlačítky, SysEx `F0 7D 03 24 F7`, knoby
    K1–K5 a táhla F1–F9.
- (2026-12-11) **Náběh 1,95 s emulovaného času** (na PC ~0,25 s, na Pi 3 odhad
  1–2,5 s) blokuje start ACRSynth. Zjistit, na co firmware čeká (úvodní LCD
  „YAMAHA TG100“). Případně náběh zkrátit nebo TG100 startovat až při výběru.
- (2026-12-11) **Windows:** `ACRSynth 2026-12-11 19-46.exe` nespuštěn (GUI jen se
  svolením uživatele). Ověřit zvuk, menu, OLED a stav bez ROM: `Missing TG100 ROMs`
  / `TG100 ROMs -> tg100/`.
- (2026-12-11) **Poslech:** `out/tg100/tg100_demo.wav` nikdo neposlouchal. Host test
  měří ladění, bicí, pan, doznění a CC. MAME vede TG100 jako **IMPERFECT_SOUND**:
  - srovnat s MAME (`mame tg100`) a nahrávkami originálu;
  - zejména dozvuk YM3413 (program DSP je z firmwaru, emulace DSP je nová);
  - zkontrolovat obálky a úrovně GEW8.
- (2026-12-11) **Úroveň výstupu:** demo má špičku 0,75 při `gain` 2,0. Srovnat
  hlasitost s GZ-70SP a XG na desce a případně upravit výchozí `gain`.
- (2026-12-11) **SCI je zjednodušené na bajty** (bez bitového časování). Ověřit
  husté MIDI a dlouhé SysEx; počítadlo přetečení je `GetMIDIOverruns`.
- (2026-12-11) **EEPROM 93C46 startuje prázdná** (0xffff), uložená nastavení
  originálu se nepoužijí. Firmware se zatím chová normálně (výchozí GM). Ověřit,
  jestli nečeká inicializovaná data (master tune, MIDI kanály). Případně obsah
  EEPROM ukládat na SD.

## new features
- (2026-12-11) **LCD 1 × 16 znaků je jen pahýl HD44780.** Drží text, číst ho jde
  přes `GetLCDText`. Text TG100 by šel ukázat na informačním displeji.
- (2026-12-11) Přepínač HOST SELECT (MIDI / PC-1 / PC-2 / Mac na ADC1) je pevně
  na MIDI. Ostatní režimy nemají v ACRSynth smysl.
- (2026-12-11) MIDI OUT firmwaru (SCI TX) se zahazuje.

## optimalization
- (2026-12-11) Pokud Pi 3 nestíhá, nabízí se:
  - rychlejší čtení programu (8bitová sběrnice: 16bitový přístup = dva bajty);
  - přeskakování smyček nečinnosti firmwaru (idle skip);
  - méně častá synchronizace GEW8.

## recommended
- (2026-12-11) Chybu v MAME (zápis do `m_slots[-1]` pro sloty 7/15/23/31 v
  `multipcm_device::write`) nahlásit do MAME.
