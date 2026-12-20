# TODO – MIDIverb (engine 55)

## Ověření

- [ ] (2026-12-20) **Test se skutečnou ROM:** uživatel dodá
  `mvobj_2-6-86.u51` (a případně `midifex_7-17-86.u51`) do
  `archive\roms\midiverb\` (CRC v `sdcard/midiverb/README.txt`), pak
  `tests\midiverb\run_midiverb_test.ps1 D:\Sources\CPP\ACRSynth\archive\roms\midiverb`
  → část 4: impulsní odezvy všech 63 programů, tichý program 64, přetížení,
  `out\midiverb\midiverb_midiverb_rom.wav` k poslechu. Zapsat tabulku časů do
  `TESTS_MIDIVERB.md`.
- [ ] (2026-12-20) **Pi 3:** zátěž z logu („Render load“, odhad 16–50 %
  jádra), OLED (program, zdroj, mix, CLIP), přepínání programů bez lupanců,
  chybějící ROM → „Missing MIDIverb ROM“ v menu.
- [ ] (2026-12-20) Poslech ve Windows exe (s ROM v `out\win-midiverb\midiverb\`).

## Sloučení větve

- [x] (2026-12-20) Větev `claude/engine-midiverb-0d802f` má enum souvislý
  (MIDIverb = 47). **Hotovo 2026-12-20:** sloučeno do `main`, MIDIverb = 55
  (čísla 49 a 50 drží do sloučení Speech a SNES zástupci). Při sloučení vložit 47–54 před MIDIverb (`synth.h`,
  `config.h` ENUM, `Profiles` v `controllermap.cpp`, `Engines` v
  `tests/infoscreen/controllermap_test.cpp`, `mt32pi.cpp`, `win/hat.cpp`,
  `Kernel.mk`, `win/Makefile`, `sdcard/mt32-pi.cfg`, `README_ACRSynth.md`,
  `PREHLED_ENGINU.html`, `POPIS_ENGINU.html`, `site/engines_en.json`), ověřit
  `TSynth::MIDIverb == 55` a SysEx `F0 7D 03 37 F7`.

## New features

- [ ] (2026-12-20) **Řetězení efektu za jiný engine („MIDIverb insert“).**
  Návrh: globální volba `[midiverb] insert = off|on` a SysEx; `CMT32Pi` drží
  vlastní `CMidiverbFx` (mimo přepínání enginů, ROM se načte při startu) a
  v `AudioTask` za `m_pCurrentSynth->Render(FloatBuffer, nFrames)` zavolá
  `Fx.Process(FloatBuffer, nFrames)`; totéž v `win/hat.cpp` (`CHat::Render`).
  Ovládání bez kolize s CC enginu: program a mix přes SysEx `F0 7D 04 …` nebo
  vyhrazený MIDI kanál (`insert_channel`), na informačním displeji stav.
  Cena: RAM ~35 kB + 16 kB ROM, Pi 3 odhadem 15–30 % jádra navíc – enginy na
  hraně výkonu (SC-55, JV-880, XG) by s ním nemusely stihnout. Rozhodnutí
  patří hlavní session (sahá do `AudioTask` a hatu).
- [ ] (2026-12-20) Názvy 63 programů MIDIverbu a MIDIFEXu z uživatelského
  manuálu (stažení manuálu jen se svolením → `archive/doc/midiverb/`),
  tabulka do `midiverbsynth.cpp` místo „Program NN“.
- [ ] (2026-12-20) Volitelně MIDI kanál pro program change (originál ho má
  nastavitelný tlačítkem CHANNEL); teď reaguje každý kanál.
- [ ] (2026-12-20) Zdroj „vzorek“: krátké WAV ze SD jako suchý signál (bicí
  smyčka, hlas) – efekt by šlo slyšet na reálném materiálu.

## Recommended

- [ ] (2026-12-20) Soft-clipping 3. vstupního filtru (MAME ho neemuluje) –
  jen pokud se ukáže, že přebuzený vstup zní jinak než originál.

## Optimalization

- [ ] (2026-12-20) Pokud bude Pi 3 nad ~30 %: krok DSP v pevné řádové čárce je
  už celočíselný; zbývá rozbalit smyčku `run()` po 16 krocích nebo dekódovat
  program do dvojic (posun, operace) bez větvení podle `op & 2`.

## Deník

- 2026-12-20 – engine vytvořen (port DSP + analogové cesty z MAME, vestavěný
  zdroj, integrace, host test se syntetickým mikrokódem, kontrola aarch64).
