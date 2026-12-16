# TODO – CZ-101 (Casio CZ-101 / CZ-1000 / CZ-230S; port uPD933 z MAME)

## bugs / neověřeno
- (2026-12-11) **Pi 3 neověřeno** (kernel se nestavěl, jen `tests/cz101/check_aarch64.sh`):
  start (log „N banks, CZ built-in, uPD933 at 40000 Hz“), zátěž z logu („Render load …“
  každých 10 s; PC 13 ms / 1 s s 8 hlasy, bez not 8 ms), zvuk vestavěných tónů,
  OLED (tón, banka, hlasy `3/8`), tlačítko 1 (banky) a preset, SysEx
  `F0 7D 03 21 F7`, knoby K1–K8 a táhla F1–F3 z klávesnice, banky ze `SD:cz101`
  (zkušební `out/cz101/cz101_test_bank.syx`).
- (2026-12-11) **Poslech:** host test měří ladění, úrovně a ticho; vestavěné tóny
  ani převod skutečných bank nikdo neposlouchal (`out/cz101/cz101_demo.wav`).
  Ověřit s reálnými tóny CZ-101 (tovární banky A/B se nepřibalují).
- (2026-12-11) **Odhady místo firmwaru** – srovnat s nahrávkou originálu nebo s MAME
  `cz101` s ROM (jen pro měření, ROM nikdy do repozitáře):
  - vibrato: kmitočet = hodnota16 · 5/1024 Hz, hloubka = hodnota16 v 1/512 půltónu,
    zpoždění = hodnota16 · 8 ms (hodnota16 z tabulek Edisyn);
  - mod wheel přidá až 254 jednotek hloubky vibrata;
  - key follow DCA: rate += strmost · (nota − 36) / 192, level −= strmost · (nota − 36)
    / 384 nad C2; DCW: měřítko 1 − strmost · (nota − 36) / (256 · 48), omezeno 0–1,25;
  - velocity: citlivost 127 (knob) / 15 (CZ-1) = −40 kroků úrovně DCA při velocity 0;
  - uvolnění bez kroku za sustainem: DCA na 0 rychlostí END kroku.
- (2026-12-11) Obal `CCZ101Synth` (čtení `SD:cz101/*.syx`, SysEx slot, LCD) host
  test nepokrývá – ověřit ve Windows (`ACRSynth.exe`, složka `cz101` u EXE) a na Pi.

## new features
- (2026-12-11) Tóny CZ-1: čte se název a citlivost DCA na velocity; citlivost DCW a
  výšky na velocity, aftertouch a další parametry CZ-1 se ignorují.
- (2026-12-11) Multitimbrální režim CZ (4 kanály CZ-101 / CZ-1000 v „multi“) není.
- (2026-12-11) Portamento, glide a „solo“ (mono) režim nejsou.
- (2026-12-11) Odeslání tónu SysExem (odpověď na „send request“) – kodér existuje
  (`CZ101Tone::Encode`), engine ho zatím nepoužívá.
- (2026-12-11) CZ-230S (PCM bicí, rytmy) – jen čip uPD933, bez bicí části.

## recommended
- (2026-12-11) Vestavěné tóny jsou vlastní a krátce vyladěné podle testu „zní /
  utichne“; po poslechu na Pi doladit (úrovně mezi tóny se liší RMS 0,03–0,27).

## optimalization
- (2026-12-11) Čip běží i bez not (8 ms / 1 s na PC); při nule aktivních hlasů a
  utlumeném DC blockeru by šlo render přeskočit.
