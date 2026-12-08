# TODO – IMFC (IBM Music Feature Card, Yamaha FB-01)

## new features
- (2026-12-08) Konfigurace jako druhá úroveň výběru (single / mono 8 / dual /
  split) z tlačítek – teď jen `[imfc] configuration` a SysEx `F0 43 75 00 10 22 nn F7`.
- (2026-12-08) Výběr hlasu tlačítky pro jiný nástroj než 1 (v dual / split mění
  jen nástroj 1).
- (2026-12-08) Uložení uživatelských bank / konfigurací (RAM karty, plní SysEx)
  na SD a jejich načtení po startu – karta měla RAM zálohovanou baterií.
- (2026-12-08) Stereo: YM2164 na kartě vede L/R do jednoho výstupu? Ověřit
  zapojení (registr 0x20 bity L/R z panoramy firmwaru) a případně sloučit na mono.

## bugs
- (2026-12-08) Banka hlasů SysExem (~6,3 kB) se na Pi nevejde do
  `SysExBufferSize` 4 104 B (`include/midiparser.h`); jednotlivé hlasy a parametry
  ano. Řešení: větší buffer (8 kB) – týká se všech enginů, rozhodnout v hlavní session.
- (2026-12-08) Hlas rom1 „Mars to“ v prvním průchodu host testu 1,5 s nezněl
  (0,000), v dalších ano – závisí na stavu LFO (AMS 3, AMD max). Ověřit proti
  skutečné kartě, zda je to vlastnost hlasu.

## recommended
- (2026-12-08) Úroveň: měřítko 0,37/32768 drží nejhlasitější akord 8 not v127
  ze všech 240 hlasů na ~0,8; běžný akord 4 not v100 má jen ~0,1 (selftest).
  Po poslechu na desce zvážit vyšší výchozí `gain` (limiter v obalu zachytí
  špičky).
- (2026-12-08) Aktivní snímání (`FE`) se ignoruje – odpočet originálu by s
  běžícím časovačem umlčel noty 32 tiků po posledním bajtu; zjistit z ROM, zda
  se odpočet má startovat až prvním `FE`.
- (2026-12-08) Režim THRU a rozhraní PC (9bitová data, odpovědi na dump SysEx)
  nejsou – stačí pro hru přes MIDI; pro dumpy by bylo potřeba MIDI OUT.

## optimalization
- (2026-12-08) Zátěž na PC 35–62 ms / 1 s (8 hlasů, Docker); čip běží na
  62,5 kHz a převzorkuje se. Změřit na Pi 3; případně čip na 3,58 MHz ×
  korekce tabulky key code, nebo ymfm s menším počtem aktivních kanálů.

## Deník
- 2026-12-08: engine IMFC (#17, SysEx `11`) – port firmwaru, YM2164 (ymfm),
  host test, Windows selftest; kernel nepřeložen (zákaz buildů pro Pi).
