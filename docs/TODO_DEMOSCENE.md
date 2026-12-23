# TODO – Demoscene (WaveSabre, Tunefish 4; engine 59)

## Ověřit (bugs / neověřeno)

- (2026-12-23) **Poslech** ve Windows exe: všech 286 patchů (hlasitost
  vyrovnaná kalibrací, efekty WaveSabre, dozvuky Tunefishe), přepínání patchů
  bez lupnutí, knoby.
- (2026-12-23) **Pi 3 – zátěž:** log „Render load“ při 8 hlasech pro těžké
  patche (Falcon „Trill 1“, „Garrix“, „SabreWulf 17“; Slaughter „Bass BIT“,
  „Zap“, „Riser 1 3“; Tunefish „Sharp organ“). Odhad ×10 z PC je 50–110 %;
  podle výsledku změnit výchozí strop (`DefaultVoiceLimit` v `demoscenecore.cpp`).
- (2026-12-23) **Pi 3 – paměť a doba výběru patche** (Tunefish chorus ~4,6 MB,
  efekty WaveSabre), log „ready in … ms“.
- (2026-12-23) Windows build: překlad převzatého kódu s mingw (`-w`), denormály
  přes `_mm_setcsr`.
- (2026-12-23) Po sloučení s ostatními větvemi ověřit, že `TSynth::Demoscene`
  = 59 a SysEx `F0 7D 03 3B F7` vybere Demoscene.

## Optimalization

- (2026-12-23) Falcon: `FastSin` (29 % času) a `Square35` (2× FastSin na
  vzorek) – tabulka s lineární interpolací nebo NEON přes 4 hlasy; vibrato a
  frekvence počítat po blocích místo po vzorku (`FalconVoice::Run`).
- (2026-12-23) Slaughter: `Oscillator::Next` (49 %) – BLEP / tabulky místo
  smyčky po vzorku, NEON přes hlasy.
- (2026-12-23) Patche s vysokou zátěží bez hlasů (dozvuky Chamber / Cathedral,
  Tunefish reverb) – měřit na Pi, případně zkrátit ocas při tichu.

## New features

- (2026-12-23) Velocity pro WaveSabre (originál ji nemá): volitelně jako
  hlasitost nebo míra FM / cutoff.
- (2026-12-23) Glide pro WaveSabre i v polyfonních patchích (originál jen mono).
- (2026-12-23) Uložení úprav knobů do vlastních patchů (SD karta).
- (2026-12-23) Specimen bez Windows: dekodér GSM 6.10 (např. libgsm, volná licence TU Berlin) místo
  ACM; Adultery potřebuje `gm.dls` (nešiřitelný) – jen jako ROM uživatele.
- (2026-12-23) Další demoscénové syntezátory: 4klang / Oidos (assembler x86,
  port náročný), Sointu (Go + asm, MIT).

## Recommended

- (2026-12-23) Výběr patchů: některé hrubé původní názvy („Fuck“, „Sex Arp“)
  případně přejmenovat (zatím ponechány podle zadání: původní názvy).
- (2026-12-23) Patche WaveSabre z projektů bez Falcon / Slaughter (Specimen,
  Adultery) chybí; kontrolovat, zda nové verze WaveSabre nepřidaly patche.

## Deník

- 2026-12-23: engine vytvořen (podsession ve worktree `engine-demoscene`),
  host test OK, kontrola překladu aarch64 OK, infoscreen OK.
