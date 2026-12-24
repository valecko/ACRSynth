# ACRSynth – návod k použití

ACRSynth je MIDI syntezátor pro **Raspberry Pi 3** (s MT32 hatem: MIDI IN, DAC na
I2S, OLED displej 128×32). Vychází z projektu
[mt32-pi](https://github.com/dwhinham/mt32-pi) a k jeho dvěma enginům (MT-32 a
SoundFont) přidává dalších dvacet. Najednou hraje vždy **jeden engine**; mezi enginy
se přepíná tlačítkem nebo SysExem.

| # | Engine | Co to je | Hlasy | Potřebuje |
|---|---|---|---|---|
| 0 | **MT-32** (`mt32`) | emulace Roland MT-32 / CM-32L (Munt) | 32 částí | ROM Roland na SD |
| 1 | **SoundFont** (`soundfont`) | General MIDI přehrávač SoundFontů (FluidSynth) | 256 | soubor `.sf2` na SD |
| 2 | **Hammond** (`hammond`) | tónové varhany s Leslie (setBfree) | všechny klávesy | nic (cfg/pgm volitelně) |
| 3 | **DX7** (`dexed`) | 6operátorová FM syntéza, Yamaha DX7 (Synth_Dexed) | 16 | banky `.syx` (volitelně) |
| 4 | **OPL3** (`opl3`) | General MIDI na čipu Yamaha OPL3 – AdLib/Sound Blaster (ymfm; varianty Creative CQM a ESS ESFM) | 18 | nic (banka vestavěná) |
| 5 | **MiniSynth** (`minisynth`) | polyfonní virtuální analog (MiniSynth Pi) | 8 | patche na SD (6 přibaleno) |
| 6 | **Open303** (`open303`) | basový syntezátor TB-303 | 1 | nic |
| 7 | **Plaits** (`plaits`) | makrooscilátor Mutable Instruments, 24 modelů | 4 | nic |
| 8 | **AMY** (`amy`) | Juno-6 + DX7 + GM bicí v jedné knihovně | 6 + 6 | nic |
| 9 | **JV-880** (`jv880`) | emulace Roland JV-880 (Mini-JV880) – **jen lokální build** | 28 | ROM Roland na SD |
| 10 | **Physical** (`physical`) | fyzikální modely: smyčec, dech, úder, struny (Mutable Instruments Elements + Rings), meta-modulátor Warps a oscilátor Tides | 4 | nic |
| 11 | **ePiano** (`epiano`) | elektrické piano Fender Rhodes (vzorky, podle mda ePiano) | 16 | nic |
| 12 | **STK** (`stk`) | 20 nástrojů Synthesis ToolKitu: dechy, smyčec, struny, marimba, FM piana a varhany, chrastítka | 8 | nic |
| 13 | **Aeolus** (`aeolus`) | syntetizované píšťalové varhany (Aeolus): manuál + pedál, 18 rejstříků, 11 registrací | bez omezení | nic |
| 14 | **JX10** (`jx10`) | virtuální analogový polysyntezátor (podle mda JX10): 2 oscilátory, filtr, 52 programů | 8 (max 16) | nic |
| 15 | **OB-Xd** (`obxd`) | analogový polysyntezátor Oberheim OB-X / OB-Xa (OB-Xd 2.10): 2 oscilátory, filtr 12/24 dB na hlas, 64 programů | 6 (max 8) | nic |
| 16 | **Piano** (`piano`) | akustické piano ze vzorků (podle mda Piano): 15 skupin kláves, damper / sostenuto / soft pedál, 10 programů | 32 (max 64) | nic |
| 17 | **IMFC** (`imfc`) | IBM Music Feature Card – FM modul her Sierra s jádrem Yamaha FB-01 (firmware z DOSBox Staging, čip YM2164 přes ymfm): 240 hlasů v ROM, konfigurace single / mono 8 / dual / split | 8 | nic |
| 18 | **SC-55** (`sc55`) | emulace Roland Sound Canvas SC-55 / SC-55mk2 / CM-300 (SCC-1) / SC-155 a JV-880 (Nuked-SC55, GPL-2+): GS modul s vlastním firmwarem, model = varianta | 24–28 | ROM Roland na SD |
| 19 | **SoundScape** (`soundscape`) | emulace zvukové karty Ensoniq SoundScape S-2000 (86Box, GPL-2+): General MIDI wavetable z originálního firmwaru (68000 + čip OTTO ES5506) | 32 | ROM a firmware Ensoniq na SD |
| 20 | **OPL4** (`opl4`) | General MIDI modul na čipu Yamaha OPL4 YMF278B s ROM YRW801 (karty SW20 / SoundMan Wave, OPL4-ML): přehrávač GM z 86Boxu (GPL-2+), čip ymfm (BSD-3) | 24 | ROM `yrw801.rom` na SD |
| 21 | **SID** (`sid`) | zvukový čip Commodore 64 – MOS 6581 / CSG 8580 (reSIDfp, GPL-2+) s MIDI vrstvou jako hudební přehrávač C64: PWM, sync, kruhová modulace, filtr, bicí, arpeggio; model = varianta | 3 | nic |
| 22 | **Chips** (`chips`) | zvukové čipy 8bitových počítačů a konzolí (emulace z ACRComp): AY-3-8910, YM2149, SN76489, SAA1099, POKEY, NES APU, Game Boy, Konami SCC, HuC6280 – čip = varianta, nástroje s obálkou, arpeggiem a echem, bicí na šumu | 2–6 podle čipu | nic |
| 23 | **Theremin** (`theremin`) | monofonní theremin z klávesnice (vlastní DSP): výška z MIDI not s plynulým glissandem (délka knobem K1), vibrato s náběhem, anténa hlasitosti na táhle, modely RCA / Etherwave / Sci-Fi, formant, echo | 1 | nic |
| 24 | **Sampler** (`sampler`) | přehrávač obrazů CD / disků samplerů **Akai S1000/S3000** a **E-mu EIII / EIV (EOS)**: keygroupy / zóny, velocity vrstvy, smyčky, obálky, filtr, LFO; interpolace jako čip Akai L7A1045 (MAME) | 32 | obrazy CD / disků na SD |
| 25 | **AudioPCI** (`audiopci`) | softwarový GM wavetable syntezátor ovladače **Ensoniq AudioPCI / Creative SB PCI64 / SB128** – hraje přímo banky ECW ovladače (2 / 4 / 8 MB, banka = varianta), vlastní přehrávač | 32 | banky `eapci*.ecw` na SD |
| 26 | **FM Chips** (`fmchips`) | FM čipy Yamaha konzolí, automatů a počítačů (ymfm, BSD-3): YM2612 / YM3438 (Mega Drive), YM2151 (arkády, X68000), YM2413 (MSX, Master System), YM2203 (PC-88), YM2608 (PC-98), Y8950 (MSX-AUDIO), YM2610 (Neo Geo), YM3526 (OPL), YMF271 (OPX, arkády; port z MAME, jen FM) – čip = varianta, vlastní FM nástroje (YM2413 jeho 15 vestavěných), bicí z rytmu čipu / FM / šumu SSG | 3–12 podle čipu | nic (volitelně ROM rytmu YM2608, sada ADPCM-A YM2610) |
| 27 | **Granular** (`granular`) | granulární syntéza z bloků **Mutable Instruments Beads** (MIT): mrak zrn z WAV ze SD karty nebo z vestavěných zdrojů (akord, samohlásky, vítr, vlny Beads), nota = výška zrn, freeze, zpětná vazba, reverb; zdroj = varianta, sada nastavení = preset | 4 granulátory | nic (WAV volitelně) |
| 28 | **Vector** (`vector`) | vektorová syntéza ve stylu **Sequential Prophet VS** a **Korg Wavestation** (vlastní kód): 4 oscilátory s 32 jednocyklovými vlnami bez aliasingu míchané polohou X/Y („diamant“ VS), obálka vektoru se smyčkou, **wave sequencing**, 4pólový rezonanční filtr, chorus; režim = varianta, zvuk = preset | 8 | nic |
| 29 | **Faust** (`faust`) | **fyzikální modely nástrojů** napsané ve **Faustu** (GRAME / CCRMA, `physmodels.lib`) a předgenerované do C++: smyčce (housle až kontrabas), flétna, klarinet, žestě, kostelní zvony, hrací strojek a paličkové nástroje (vlastní modální model), kytary a harfa; nástroj = varianta, sada parametrů = preset | mono / legato (dechy, smyčce), jinak 6–8 | nic |
| 30 | **Tape** (`tape`) | klávesy s pásky ve stylu **Mellotronu / Chamberlinu** (vlastní kód) nad sadami vzorků (jeden WAV na klávesu): délka pásku 8 s, náběh hlavy, wow & flutter, nestejné ladění kláves, saturace, šum, tón, rychlost motoru; sada = varianta, charakter pásku = preset | 35 | přibaleno 10 pásků M400S (Taijiguy, CC BY 4.0, `tools/install_banks.py`), další sady WAV uživatele |
| 31 | **Bristol** (`bristol`) | emulace klasických analogových syntezátorů z projektu **Bristol** (Nick Copeland, GPLv3+): **Minimoog, Moog Voyager, Prophet-5, OB-X, Juno-60, ARP Odyssey** – převzaté jádro syntézy a GUI emulací (bez oken) převádějící panel a paměti; nástroj = varianta, paměť Bristolu = preset (165) | 8 (poly) / 1 (mono) | nic |
| 32 | **TX81Z** (`tx81z`) | 4-operátorová FM **Yamaha TX81Z / DX11** (čip YM2414 OPZ: 8 vln, pevné frekvence, jemné poměry) a **FB-01** (YM2164 OPP), emulace čipů **ymfm** (BSD-3) s MIDI vrstvou; banky SysEx TX81Z / DX21 / DX27 / DX100 (VMEM 32 hlasů) a FB-01 (48 hlasů) ze SD karty nebo ze SysExu, vestavěné vlastní hlasy; banka = varianta, hlas = preset | 8 | nic (banky `.syx` volitelně) |
| 33 | **CZ-101** (`cz101`) | **fázové zkreslení Casio CZ-101 / CZ-1000 / CZ-230S**: port čipu **NEC/Casio uPD933** z MAME (Devin Acker, BSD-3) s vlastní MIDI vrstvou místo firmwaru, bez ROM; tóny CZ (DCO/DCW/DCA obálky po 8 krocích, 2 linky, ring / noise modulace) ze SysEx bank na SD kartě nebo ze SysExu, vestavěné vlastní tóny; banka = varianta, tón = preset | 8 (linka 1+2' 4) | nic (banky `.syx` volitelně) |
| 34 | **GZ-70SP** (`gz70sp`) | **GM modul Casio GZ-70SP** (1996): emulace celého stroje z MAME (BSD-3) – CPU **Casio GT913** (jádro H8/300, 15 MHz) s původním firmwarem a 24hlasý zvuk DPCM; General MIDI, 16 kanálů, bicí na kanálu 10, bez efektů | 24 | ROM `romsxgm.bin` (softsynth Casio SW-10) na SD |
| 35 | **XG** (`xg`) | **XG moduly Yamaha DB50XG, MU10 a MU50** (1995): emulace celého stroje z MAME (BSD-3) – CPU **H8/300H** (H83002 / H83003) s původním firmwarem a zvukový čip **SWP00** (AWM2, 32 hlasů, dozvuk, chorus, variační efekt); XG a General MIDI, 16 kanálů, bicí na kanálu 10; model = varianta | 32 | firmware a vlnová ROM na SD |
| 36 | **TG100** (`tg100`) | **GM modul Yamaha TG100** (1991): emulace celého stroje z MAME (BSD-3, v MAME „imperfect sound“) – CPU **H8/520** (H8/500) s původním firmwarem, zvukový čip **GEW8 / YMW258-F** (AWM, 28 hlasů) a efektový DSP **YM3413** (dozvuk); General MIDI, 16 kanálů, bicí na kanálu 10 | 28 | firmware a vzorky na SD |
| 37 | **Pd** (`pd`) | **Pure Data** (libpd 0.16.1, pure-data 0.56-5, BSD-3): hraje **vlastní patche** `.pd` ze SD karty (jen vanilla objekty, bez externals a GUI); MIDI do patche přes `[notein]`, `[ctlin]`, `[bendin]`…, výstup `[dac~]`; podsložka = varianta (banka), patch = preset; 4 demo patche (subtraktivní, FM, pad s dozvukem `rev3~`, bicí) | podle patche (demo 8) | patche na SD (demo přibalené) |
| 38 | **Combo** (`combo`) | **tranzistorové combo varhany** 60. let (vlastní kód): **Vox Continental, Farfisa Compact, Ace Tone, Yamaha YC** – 12 generátorů horní oktávy s děliči (pásmově omezené obdélníky), tvarovací filtry spočítané z hodnot součástek ze schémat, rychlé klíčování s kliknutím, vibrato hlavních oscilátorů, předzesilovač s mírnou saturací, jednoduchý Leslie a dozvuk; model = varianta, registrace = preset | všechny klávesy | nic |
| 39 | **Home Keys** (`homekeys`) | **levné domácí klávesy Casio a Yamaha** s původním firmwarem (MAME, BSD-3): Casio GT913 **CTK-551, CTK-601, CTK-630, CTK-530, Celviano AP-10** – CPU H8/300 a 24hlasé přehrávání vzorků (jádro sdílené s GZ-70SP), MIDI na všech kanálech; Yamaha **PSR-11, PSS-170** (HD6301 + FM z ymfm) a rodina GEW7 **PSR-150, PSR-110, PSR-75, PSR-180, PSR-76, PSS-12, PSS-6, PSR-190, PSR-78** bez MIDI – noty a program change přes klávesovou matici; model = varianta, hlas = preset | 24 (Casio) | ROM kláves na SD |
| 40 | **Ensoniq** (`ensoniq`) | **Ensoniq VFX, VFX-SD, SD-1 a SD-1 32** (1989–1991): emulace celého stroje z MAME (BSD-3, „imperfect sound“) – CPU **68000** (Musashi) s původním firmwarem, vzorkovací čip **ES5505 OTIS** a efektový DSP **ES5510 ESP** (výchozí vypnutý kvůli zátěži); 60 interních programů s názvy z VFD; model = varianta, program = preset | 21 (SD-1 32: 32) | firmware a vzorky na SD |
| 41 | **SC-88** (`sc88`) | **GS moduly Roland SC-88 a SC-88Pro** (1994 / 1996): emulace celého stroje z MAME (BSD-3) – CPU **H8/510** s původním firmwarem, PCM čip **XP** (64 hlasů, dozvuk, chorus, delay) a na Pro inzertní efekty **LSP**; GS a General MIDI, 16 kanálů, bicí na kanálu 10; model = varianta. **Jen Windows** (na Pi 3 příliš pomalé) | 64 | firmware a vlnové ROM na SD |
| 42 | **Guitar** (`guitar`) | **fyzikální model kytary** (vlastní kód): struny jako smyčky se zpožděním (rozšířený Karplus-Strong, přesné ladění allpassem), úder trsátkem / prsty se silou a místem úderu, **rezonance těla** (dreadnought, klasická, jumbo, archtop, semi, solid), **snímače na své poloze** (single coil, P90, humbucker, piezo, mikrofon), volitelně **zesilovač** s reprobednou a dozvuk; 6 strun E A D G H E (12strunná, basa 4), strum; typ = varianta (Acoustic, Archtop, Electric, Bass), kytara = preset (20) | 6 strun (12strunná 12) | nic |
| 43 | **Csound** (`csound`) | **Csound 7** (LGPL 2.1+): hraje **vlastní nástroje** v textových souborech `.csd` ze SD karty (bez souborových opcodů, pluginů a GUI); MIDI do Csoundu (`massign`, `midinoteon`, `ctrl7`…), knoby a táhla jako kanály `k1`–`k8`, `f1`–`f8` (`chnget`); podsložka = varianta (banka), `.csd` = preset; 12 nástrojů v 5 bankách (vlastní demo a upravené ze sbírek FLOSS Manual a csound-explore: syntezátory, FM piana, smyčec, bicí, dron) | podle `.csd` (demo bez omezení) | `.csd` na SD (demo přibalené) |
| 44 | **AWE32** (`awe32`) | **Creative Sound Blaster AWE32 / AWE64** – wavetable čip **E-mu EMU8000** (emulace z 86Boxu / PCem, GPL-2.0+: 32 hlasů, rezonanční filtr, 2 LFO, 2 obálky, chorus a reverb čipu) jako GM modul: hraje **SoundFont 2 banky** (`.sf2`) jako ovladač AWE32 – banky s vlastními vzorky do RAM čipu (až 28 MB), GM banku karty (`SYNTHGM.SF2`) z 1 MB ROM `AWE32.RAW`; banka = varianta, program kanálu 1 = preset | 32 | `.sf2` (a pro GM ROM `AWE32.RAW`) na SD |
| 45 | **GUS** (`gus`) | **Gravis UltraSound** – wavetable čip **GF1** (emulace z 86Boxu, GPL-2.0+: 14–32 hlasů z 1 MB RAM karty, smyčky, rampy hlasitosti, 16 poloh panoramy; víc hlasů = nižší vzorkovací kmitočet čipu jako na kartě) jako GM modul: hraje **patche Gravis** (`.pat`, GF1PATCH110) jako ovladač – sada podle `ultrasnd.ini` nebo konfigurace TiMidity (`.cfg`, např. freepats), patche se nahrávají do 1 MB RAM podle potřeby; varianta `IW <sada>` = čip **InterWave** (GUS PnP) v rozšířeném režimu: 32 hlasů při 44,1 kHz, 8 MB RAM, LFO; sada × čip = varianta, program kanálu 1 = preset | 14–32 (24), IW 32 | sada `.pat` + `.cfg`/`ultrasnd.ini` na SD |
| 46 | **Paula** (`paula`) | **Amiga** – zvukový čip **8364 Paula** (vlastní emulace z ACRComp podle Amiga HRM: 4 kanály DMA s 8bitovými vzorky, hlasitost 0–64, perioda v taktech PAL, pevné stereo 0+3 / 1+2, dolní propust A500 a filtr LED) hraje **vzorky z modulů MOD** (ProTracker / Soundtracker): složka modulů = varianta (načtou se vzorky všech modulů v ní), vzorek = preset (bank select × 128 + program), kanál 10 = bicí sada ze vzorků | 4 (8/12/16 = víc čipů) | moduly `.mod` v `paula/<složka>/` na SD |
| 47 | **LinnDrum** (`linndrum`) | **Linn LM-2 LinnDrum** (1982), bicí automat s 8bitovými vzorky: **zvukové obvody z MAME** (BSD-3, „imperfect sound“) – kompandovaný DAC-76, takty jader podle trimrů, filtry CEM3320 basu a tomů s obálkou, VCA hi-hatu, mixpult 15 kanálů – bez firmwaru, hraný z MIDI (GM mapa bicích na kanálu 10); sada EPROM = varianta, kit = preset (GM, GM stereo, tlačítka panelu); trimry ladění na knobech, mixpult na táhlech | 10 jader (23 zvuků) | vzorkové EPROM na SD |
| 48 | **DMX** (`dmx`) | **Oberheim DMX** (1981), bicí automat s 8bitovými vzorky: **zvukové obvody z MAME** (BSD-3) – 8 hlasových karet s taktem 555, kompandovaný DAC-76, obálka doznění, tři filtry Sallen-Key a pevné stereo mixu – bez firmwaru, hraný z MIDI (GM mapa bicích na kanálu 10); spouštění karty v režimu 1–3 mění hlasitost, výšku tomů a polovinu EPROM (ride / crash); kit = preset (GM, GM stereo, tlačítka panelu); trimry PITCH ADJ. na knobech, táhla hlasitosti na táhlech | 8 karet (24 zvuků) | vzorkové EPROM na SD |
| 49 | **Speech** (`speech`) | **zpívající řečové čipy** 80. let (porty z MAME, BSD-3): **GI SP0256-AL2** (Narrator), **Votrax SC-01-A**, **TMS5220**, **TMS5100** (Speak & Spell) a **Philips MEA 8000**; každá nota zazpívá další slabiku fráze ve výšce noty (mono, legato, pitch bend, vibrato, glide), samohláska zní, dokud je klávesa dole; text ve fonémech SAM z presetů nebo SysExem; čip = varianta, fráze = preset (11) | 1 (mono) | ROM SP0256-AL2 a SC-01-A na SD (TMS a MEA bez souborů) |
| 50 | **SNES** (`snes`) | **Super Nintendo** – zvukový čip **S-DSP** (emulace blargg snes_spc 0.9.0, LGPL-2.1+, bez procesoru SPC700: 8 hlasů se vzorky **BRR** v 64 KB ARAM, obálky ADSR / GAIN, šum, echo s 8krokovým filtrem FIR, 32 kHz) jako GM modul: varianta = zdroj vzorků – **vestavěná sada** (syntetické vlny a bicí) nebo **SoundFont** (`.sf2`) převedený do BRR tak, aby se celá sada GM vešla do 64 KB (vzorek na rodinu GM, 11 skupin bicích); program kanálu 1 = preset | 8 | nic (SoundFonty volitelně v `snes/` nebo `soundfonts/`) |
| 51 | **Pico** (`pico`) | nástroje **PicoVintageSynthCollection** (Michi71, GPL-3.0+), varianta = nástroj (vybraný rozvinutý do svých variant), v paměti jen vybraný: **Roland D-50** (LA syntéza, PicoFaceD5: 4 parciály na hlas, 7 struktur, chorus a 32 reverbů; banka `.syx` = varianta, patch = preset), **Korg M1** (syntéza AI, PicoFaceM1: PCM 4 MB, VDF/VDA, 33 efektů, kombinace; banka = varianta, P00–P99 / C00–C99 = preset) **ARP Solina String Ensemble** (PicoFaceSM: dělička, 6 registrů, ensemble; charakter = varianta, registrace = preset) **Sequential Prophet VS** (PicoFaceVS: vektorová syntéza, 4 oscilátory s vlnami VS, joystick a obálka mixu, filtr CEM3379, chorus; banka `.syx` = varianta, program = preset) **Roland JV-880** (PicoFaceJV: vlastní engine nad PCM a patchi ROM JV-880, ne emulace CPU – lehčí alternativa k enginu JV-880; Preset A / B / Internal = varianta, patch = preset) **Roland Juno-60** (PicoFaceJ6: DCO, filtr IR3109, ADSR, HPF a chorus BBD; 56 továrních patchů = preset, bez variant), **Yamaha reface DX** (PicoFaceDX: 4operátorové FM, 12 algoritmů, zpětná vazba pila / obdélník, efekty; banka `.syx` = varianta, hlas = preset) a **Yamaha reface CP** (PicoFaceCP: vzorky mda-EPiano, 6 typů piana a řetězec efektů reface CP; typy a kombinace efektů = preset, bez variant) a **Oberheim OB-X** (PicoFaceOB: port hlasu OB-Xf, 2 oscilátory, 2pólový filtr, slop; kategorie = varianta, 351 patchů OB-Xf = preset) a **Yamaha reface YC** (PicoFaceYC: combo varhany, 9 stop, vlny H / V / F / A / Y, perkuse, vibrato / chorus, rotary, dozvuk; registrace = preset) a **Mellotron M400S** (PicoFaceMT: smyčkované pásky, 3 stopy s voličem, wow / flutter, cvaknutí; pásek na stopě A = preset), **Roland MKS-20 / MK-80** (RD, PicoFaceRD: přehrávač částí SA z ROM, phaser, chorus, tremolo; patch = preset), **Moog Minimoog Model D** (PicoFaceMD: mono podle manuálu, přebuzený mixér, ladder; panel = preset); bez ROM hraje Solina | D-50 16, M1 16, Solina 49 kláves, VS 8, JV-880 28, Juno-60 6, reface DX 8, reface CP 64, OB-X 8, reface YC 16, Mellotron 16, RD 16 / 10, Minimoog 1 | D-50: PCM ROM v `d50/`, M1: `m1rom.bin` v `m1/`, JV-880: `jv880_rom2.bin` + wave ROM v `jv880/`, reface CP: sady vzorků v `refacecp/` (bez nich jen Rd I), Mellotron: pásky (sady WAV enginu Tape) v `tape/`, RD: ROM MKS-20 / MK-80 v `mks20/` (jako engine MKS-20), Solina, VS, Juno-60, OB-X, reface YC a Minimoog nic |
| 52 | **TR-707** (`tr707`) | **Roland TR-707** (1985) – zvukové obvody z MAME (BSD-3, bez firmwaru): 8 multiplexovaných hlasů z 64 KB ROM s RC obálkami (VCA na referenci DAC), crash a ride z vlastních ROM přes 6bitový DAC, VCA hi-hatu, mix s 10 táhly a pevnou panoramou; velocity = úroveň akcentu, kit = preset (GM, GM mono, 16 padů) | 10 | ROM hlasů na SD (`tr707/`) |
| 53 | **RZ-1** (`rz1`) | **Casio RZ-1** (1986) – dva PCM čipy **uPD934G** z MAME (BSD-3, bez firmwaru): 12 zvuků z dvou 32 KB ROM (8 bitů, 20 kHz) + 4 vlastní vzorky (sampling) z WAV na SD, akcent, zvuky jednoho kanálu čipu se přerušují; kit = preset (GM mono, GM stereo, tlačítka) | 8 | ROM zvuků na SD (`rz1/`) |
| 54 | **MKS-20** (`mks20`) | **Roland MKS-20 / RD-1000** (a Rhodes MK-80) – pianový modul se syntézou **SA** (1986) emulovaný z **originálních ROM** (librdpiano, GPL-3.0: procesor HD63701 s firmwarem a zvukový čip SA podle křemíku), chorus a tremolo jednotky; model = varianta (podle ROM na SD), 8 zvuků = presety (Piano 1–3, Harpsichord, Clavi, Vibraphone, E-Piano 1–2) | 16 | vlastní ROM v `mks20/` na SD |
| 55 | **MIDIverb** (`midiverb`) | **Alesis MIDIverb** (1986) – digitální dozvuk / zpoždění, **efekt**: DSP z diskrétní logiky (128 kroků mikrokódu na vzorek při 23,4 kHz, 16K × 16 bit RAM, 12bitové převodníky) a analogová cesta **z MAME** (BSD-3); protože enginy neběží souběžně, efekt krmí **vestavěný zdroj** hraný z MIDI (drnknutí, pad, zvon, perkuse); program efektu 1–63 = preset, sada ROM (MIDIverb / MIDIFEX) = varianta | 8 (zdroj) | ROM mikrokódu DSP v `midiverb/` na SD |
| 56 | **Prophet-5** (`prophet5`) | **Sequential Circuits Prophet-5 rev 3** (1980) a **Six-Trak** (1984) – analogové hlasy **z MAME** (BSD-3) buzené přímo z MIDI bez firmwaru: Prophet-5 se 2 VCO CEM3340, filtrem CEM3320, obálkami CEM3310, poly-mod, LFO a wheel-mod; Six-Trak s čipem CEM3394; unison, glide; model = varianta, patch = preset (11 / 9) | 5 / 6 | nic |
| 57 | **Geonkick** (`geonkick`) | **perkusní syntéza Geonkick** (Iurie Nistor, GPL-3): DSP Geonkicku 3.9.3 bez GUI – až 9 oscilátorů ve 3 vrstvách s obálkami, FM, filtry a distorzí; perkuse se jednou syntetizují do tabulek a hrají z MIDI (GM mapa, kanál 10, velocity, dusení hi-hatu); 9 kitů ze 102 presetů Geonkicku (CC0 / CC-BY / CC-BY-SA), kit = varianta, perkuse = preset | 32 | nic |
| 58 | **ADPCM** (`adpcm`) | **arkádový lo-fi sampler** – ADPCM / PCM čipy automatů **z MAME** (BSD-3): **OKI MSM6295** (tabulka frází, 4 hlasy na čip), **NEC uPD7759** (tabulka v hlavičce), **MSM5205 / MSM6258, YMZ280B, K053260, Sega PCM** (vzorky ze `samples.txt`); polyfonie = víc instancí čipu, sada ROM = varianta, mapa not = preset; takt čipu, bit crush, filtr | 1–32 (8) | ROM her |
| 59 | **Demoscene** (`demoscene`) | **syntezátory z demoscény** (64k intra): **WaveSabre** (logicoma, MIT) **Falcon** (2 operátory FM) a **Slaughter** (subtraktivní) s řetězcem efektů WaveSabre (Smasher, Twister, Crusher, Echo, Leveller, Scissor, Chamber, Cathedral) a **Tunefish 4** (Brain Control, GPL-3: aditivní generátor přes IFFT, filtry, mod matrix, efekty); syntezátor = varianta, patch = preset (72 + 123 stop testovacích projektů WaveSabre, 91 továrních patchů Tunefish) | 8 (1–64) | nic |

Číslo v prvním sloupci je parametr SysExu pro přepnutí enginu (viz níže), název
v závorce je hodnota `default_synth` v `mt32-pi.cfg`.

> **Stav:** enginy 2–8 jsou ověřené v Dockeru (build) a testy na PC (render do
> WAV), **na desce Pi 3 zatím ne**. Kernel z commitu `b5d1172` (Plaits) na desku
> nedávat – překračoval limit velikosti Circle, opraveno v `9d6fb05`.

## ROM a data enginů

ROM nejsou volně šiřitelné, a proto **nejsou na SD kartě ani v repozitáři**. Každý si
je nahraje sám z vlastního přístroje. Přesné názvy souborů a kontrolní součty jsou
v `README.txt` v příslušné složce na SD kartě. Ve Windows se stejné složky kladou
vedle `ACRSynth.exe`. Engine bez potřebných souborů zůstane v menu jako nedostupný a
na OLED napíše, co a kam nahrát (např. `ROMs -> sc55/`).

Engine s **volitelnou** ROM hraje i bez ní, ale chybějící ROM je vidět také: spodní
řádek OLED se po 2 s střídá mezi pozicí („3/4: Preset 1/16“), poznámkou inverzně
(např. `No YM2608 rhythm ROM`) a tím, co kam nahrát (`ROM -> fmchips/`). Na
informačním displeji je nad sloupci kanálů žlutý pruh `ROM optional: …`. U FM Chips
se poznámka ukazuje jen u čipů, které ROM používají (YM2608, YM2610), u Pico jen u
nástroje bez svých dat.

**ROM povinná** – bez ROM engine nehraje:

| # | Engine | Složka na SD | Co nahrát |
|---|---|---|---|
| 0 | MT-32 | `mt32/` | control a PCM ROM MT-32 / CM-32L (názvy libovolné) |
| 2 | AudioPCI | `audiopci/` | banky `eapci*.ecw` z ovladače karty (nejsou to ROM, ale také nešiřitelné) |
| 3 | GZ-70SP | `gz70sp/` | `romsxgm.bin` (softsynth Casio SW-10) |
| 4 | OPL4 | `opl4/` | `yrw801.rom` |
| 5 | SC-55 | `sc55/` | ROM SC-55 / mk2 / CM-300 |
| 6 | SC-88 | `sc88/` | firmware a 4 vlnové ROM SC-88 / SC-88Pro (jen Windows) |
| 7 | SoundScape | `soundscape/` | `ensoniq.2m` a kód procesoru z ovladače |
| 8 | TG100 | `tg100/` | firmware a vlnová ROM |
| 9 | XG | `xg/` | firmware DB50XG / MU10 / MU50 a vlnová ROM |
| 10 | Ensoniq | `ensoniq/<model>/` | firmware a vlnové ROM VFX / VFX-SD / SD-1 |
| 11 | Home Keys | `homekeys/` | ROM kláves Casio / Yamaha |
| 12 | JV-880 | `jv880/` | `jv880_rom1.bin`, `jv880_rom2.bin`, 2 vlnové ROM (`jv880_nvram.bin` volitelně) |
| 47 | LinnDrum | `linndrum/` | vzorkové EPROM |
| 48 | DMX | `dmx/` | vzorkové EPROM |
| 52 | TR-707 | `tr707/` | 4 ROM hlasů |
| 53 | RZ-1 | `rz1/` | 2 ROM zvuků |
| 54 | MKS-20 | `mks20/` | program CPU a vlnové ROM MKS-20 (a MK-80) |
| 55 | MIDIverb | `midiverb/` | ROM mikrokódu DSP (`.u51`) |
| 58 | ADPCM | `adpcm/<sada>/` | zvukové ROM automatů |

**ROM volitelná** – engine hraje i bez ROM, s ROM umí víc:

| # | Engine | Složka na SD | Co ROM přidá |
|---|---|---|---|
| 26 | FM Chips | `fmchips/` | `ym2608_adpcm_rom.bin`: bicí z vnitřní ROM rytmu YM2608 (bez ní FM / šum) |
| 44 | AWE32 | `awe32/` | `AWE32.RAW`: GM ROM karty pro banky se vzorky v ROM (SoundFont `.sf2` je potřeba vždy) |
| 49 | Speech | `speech/` | `sp0256-al2.bin` a `sc01a.bin`: čipy SP0256-AL2 a Votrax SC-01-A (TMS5220, TMS5100 a MEA 8000 hrají bez ROM) |
| 51 | Pico | `d50/`, `m1/`, `jv880/`, `mks20/` | nástroje D-50 (PCM ROM), M1 (ROM a preload), JV-880 (stejné ROM jako engine 12) a RD (stejné ROM jako engine 54); ostatní nástroje hrají bez ROM |

**Vlastní data, ne ROM** – engine potřebuje soubory uživatele, ale nejde o ROM:
SoundFont (`.sf2` v `soundfonts/`), Sampler (obrazy CD / disků v `sampler/`), GUS
(patche `.pat` v `gus/`), Paula (moduly `.mod` v `paula/`), Pico reface CP (sady
vzorků v `refacecp/`). Volitelně banky `.syx` (DX7, TX81Z, CZ-101, D-50, M1,
reface DX), WAV (Granular, Tape) a SoundFonty (SNES). Tape a Pico Mellotron mají
přibalené pásky Mellotronu pod licencí CC BY 4.0 (`tools/install_banks.py`).

Ostatní enginy nepotřebují žádné soubory.

## Ukázky zvuků

`out/demo/` (vytváří `tests/demo/build_demo.sh`, spojuje `tests/demo/concat_demo.py`):

- `ACRSynth_demo.wav` – všech 7 nových enginů za sebou (5 minut), seznam zvuků s
  časy v `ACRSynth_demo.txt`
- `hammond.wav`, `dexed.wav`, `opl3.wav`, `minisynth.wav`, `open303.wav`,
  `plaits.wav`, `amy.wav` – každý engine zvlášť (10–13 zvuků), seznam v `<engine>.txt`

Ukázky hrají přes stejné jádro enginu jako kernel, s výchozím zesílením a
limiterem. MT-32 a SoundFont v ukázce nejsou (MT-32 potřebuje ROM, SoundFont je
původní engine mt32-pi). Hlasy DX7 v ukázce jsou z továrních bank v příkladu
Synth_Dexed – na SD kartě ACRSynth nejsou.

## Verze pro Windows

`out/win/ACRSynth.exe` dělá na PC totéž co Pi s hatem: stejné enginy (stejný kód),
**stejný displej** (OLED 128×32 – kreslí ho skutečné UI mt32-pi a driver SSD1306,
jehož výstup na I2C se zobrazí v okně), **4 tlačítka hatu** se stejnými funkcemi,
**MIDI IN** (všechny MIDI vstupy Windows najednou) a **zvuk** na výchozí výstup
Windows.

- **Ovládání:** tlačítka v okně myší nebo klávesy **1–4** (3 a 4 se při držení
  opakují jako na hatu). Navíc šipky (hat je nemá): **→** = tlačítko 1,
  **←** = tlačítko 1 opačným směrem (preset → varianta → engine), **↓ / ↑** =
  tlačítka 3 / 4. Bez MIDI klávesnice lze hrát z klávesnice PC: řada
  **A W S E D F T G Y H U J K** je oktáva od C4, **Z / X** oktáva dolů / nahoru,
  **Esc** zastaví všechny noty.
- **„SD karta“ = složka s EXE:** `mt32-pi.cfg`, `hammond/`, `dexed/`, `opl3/`,
  `minisynth/`, `jv880/`, `mt32/`, `soundfonts/` (build je tam zkopíruje). ROM
  (MT-32, JV-880) si do složek `mt32/` a `jv880/` a SoundFonty (`.sf2`, i ve
  skupinách `soundfonts/<skupina>/`) do `soundfonts/` zkopíruj sám, stejně jako na SD kartu.
- **Log:** `ACRSynth.log` vedle EXE. **Test bez okna:** `ACRSynth.exe --selftest`
  (projde všechny enginy, uloží WAV a snímky displeje do `selftest/`).
- **SoundFont:** stejný FluidSynth 2.3.1 bez glib jako na Pi (zvuk i chování
  shodné), skupiny, varianty, presety i SysEx `F0 7D 02 xx F7` jako na desce.
- **Chybí:** síť, USB a úsporný režim (nejsou potřeba).
- **JV-880:** EXE obsahuje i JV-880 (lokální build) – stejně jako kernel se
  nesmí dál šířit.
- **Build:** Docker obraz `mt32pi-win` (MinGW-w64, `docker/win/Dockerfile`),
  skript `win/build_win.sh`, viz `TESTS_ACRSynth.md`.

## Instalace na SD kartu

1. SD karta s jedním oddílem FAT32.
2. Zkopírovat obsah `out/sdcard/` (kernel, boot soubory, `mt32-pi.cfg`, složky
   `hammond/`, `dexed/`, `opl3/`, `minisynth/`).
3. Pro MT-32 přidat ROM do `mt32/`, pro SoundFont soubor `.sf2` do `soundfonts/`.
   Banky DX7 a OPL stažené z internetu (viz níže) se do `out/sdcard` a `out/win`
   dostanou příkazem `python tools/install_banks.py`.
4. V `mt32-pi.cfg` nastavit `default_synth` (engine po zapnutí) a výstup zvuku
   (`[audio] output_device`). **MiniSynth a Plaits potřebují `sample_rate = 48000`**
   (výchozí hodnota).

## Společné ovládání

### Tlačítka (`[control] scheme = simple_buttons`)

| Tlačítko | Funkce |
|---|---|
| 1 | co se vybírá: **engine → varianta → preset** → engine (varianta / preset se přeskočí, když je engine nemá) |
| 2 | **přehrávač MIDI souborů**: výběr složky → výběr souboru → spustit / pauza → složka … (tlačítko 1 se vrátí k enginům) |
| 3 / 4 | **dolů / nahoru** (předchozí / další) ve vybíraném seznamu; preset opakuje při držení |

**Program change** (MIDI) ve všech enginech jen změní preset: OLED ukáže nový
preset stejně jako po tlačítkách 3/4, bez přechodné hlášky. Číslo nad počtem
presetů enginu se bere dokola (např. 12 presetů: PC 12 = preset 1).
Multitimbrální GM enginy (SoundFont, SC-55, OPL3, …) mají jako preset program
kanálu 1; program change na jiném kanálu mění jen zvuk toho kanálu. Enginy
s nastaveným MIDI kanálem (`…_channel` v `mt32-pi.cfg`) reagují jen na něm.

Pořadí enginů (číslo = SysEx, od 0): MT-32 → SoundFont (a skupiny `SF …`) → AudioPCI → GZ-70SP → OPL4 → SC-55 → SC-88 → SoundScape → TG100 → XG → Ensoniq → Home Keys → JV-880 → ePiano → Piano → Aeolus → Combo → Hammond → Bristol → CZ-101 → JX10 → MiniSynth → OB-Xd → Open303 → Vector → DX7 → FM Chips → IMFC → OPL3 → TX81Z → Chips → SID → Faust → Guitar → Physical → STK → AMY → Plaits → Granular → Sampler → Tape → Theremin → Csound → Pd → AWE32 → GUS → Paula → LinnDrum → DMX → Speech → SNES → Pico → TR-707 → RZ-1 → MKS-20 → MIDIverb → Prophet-5 → Geonkick → ADPCM → Demoscene (59; 57 = Geonkick).
**Nedostupné enginy** (chybí ROM nebo SoundFont, selhal start, engine není v tomto
buildu – JV-880 bez `JV880=1`) se nepřeskakují: dají se
vybrat, hrají ticho a OLED ukáže `N/A`, důvod (např. `Missing yrw801.rom`) a co je
potřeba (`yrw801.rom -> opl4/`); informační displej totéž místo sloupců kanálů.
Stejně se na ně přepne SysEx `F0 7D 03 xx F7`. Na konci by byly **plánované
enginy** z rešerše (teď žádný)
s `Not implemented yet` a tím, co je k realizaci potřeba; SysEx číslo nemají. **Varianta** = sada ROM (MT-32), SoundFont, banka (DX7,
OPL3, IMFC), model (SC-55, SID, XG) nebo režim (JV-880 patch / performance); **preset** = program, patch, hlas,
model nebo registrace enginu. Hlasitost tlačítka nemění (otočný enkodér ano,
jinak CC 7 / táhlo F1).

**OLED** (hlavní displej) ukazuje vždy název presetu. Stránka *engine + preset*:
nahoře engine a varianta, uprostřed číslo a název presetu, dole co mění tlačítka
3/4 a pozice („3/4: Preset 12/32“); vybírané pole je inverzní. Ve Windows verzi jsou tlačítka
také na klávesách 1–4 a na numerické klávesnici 1–4.

> Popisy „Displej:“ u jednotlivých enginů níže platí pro jejich vlastní stránku,
> kterou na OLED od 2026-12-08 nahradila společná stránka engine + preset (vlastní
> stránky enginů, např. táhla Hammondu, zatím nejsou vidět).

### Přehrávač MIDI souborů (tlačítko 2)

Soubory patří do složek `midi/<složka>/` na SD kartě (Windows: vedle EXE) nebo na
USB disku; soubory přímo v `midi/` jsou v seznamu jako složka `midi/`. Přípony
`.mid`, `.midi`, `.kar`, `.rmi` (SMF formát 0 a 1), max. 8 MB, 128 složek po 512 souborech.

| Stisk tlačítka 2 | Tlačítka 3 / 4 | OLED |
|---|---|---|
| 1. | předchozí / další **složka** | složka inverzně, pod ní první soubor |
| 2. | předchozí / další **soubor** | soubor inverzně |
| 3. | **3 = spustit, 4 = pauza** (4 podruhé = na začátek) | stav a čas, soubor |
| 4. | znovu složka | |

- Asi **5 s po spuštění** se místo stránky přehrávače ukáže jméno souboru a
  **sloupce 16 MIDI kanálů**. Stisk 3 / 4 vrátí na 5 s stránku přehrávače.
- Hraje **engine vybraný tlačítkem 1**. Tlačítko 1 se z přehrávače vrátí na stránku
  enginu a skladba hraje dál, takže lze engine, variantu i preset měnit za hraní.
  Nový engine dostane programy a ovladače kanálů, které skladba do té doby poslala.
- Při hraní jde vybrat jiný soubor; starý hraje, dokud se nový nespustí tlačítkem 3.
  Na konci skladby se přehrávání zastaví.
- **Multitimbrální enginy** (MT-32, SoundFont, SC-55, XG, OPL3 …) dostanou celý
  soubor. **Enginy s jedním zvukem** (piana, varhany, analogy, DX7, Pico …) hrají
  noty všech kanálů kromě bicích (10) **vybraným presetem**: program change,
  hlasitosti a ostatní CC ze souboru se jim neposílají, jen bend, modulace, pedál
  a aftertouch.
- CC ze souboru nejsou knoby a táhla klávesnice (převod `CControllerMap` se vynechá)
  a vlastní SysEx `F0 7D` ze souboru se neprovede. Živá hra z klávesnice funguje i při přehrávání.

### Vlastní SysEx (`F0 7D …`)

| Zpráva | Funkce |
|---|---|
| `F0 7D 00 F7` | restart |
| `F0 7D 01 xx F7` | sada ROM MT-32 (00 = MT-32 old, 01 = MT-32 new, 02 = CM-32L) |
| `F0 7D 02 xx F7` | SoundFont číslo `xx` |
| `F0 7D 03 xx F7` | přepnout engine `xx` (MT-32 = `00`, SoundFont = `01`, AudioPCI = `02`, GZ-70SP = `03`, OPL4 = `04`, SC-55 = `05`, SC-88 = `06`, SoundScape = `07`, TG100 = `08`, XG = `09`, Ensoniq = `0A`, Home Keys = `0B`, JV-880 = `0C`, ePiano = `0D`, Piano = `0E`, Aeolus = `0F`, Combo = `10`, Hammond = `11`, Bristol = `12`, CZ-101 = `13`, JX10 = `14`, MiniSynth = `15`, OB-Xd = `16`, Open303 = `17`, Vector = `18`, DX7 = `19`, FM Chips = `1A`, IMFC = `1B`, OPL3 = `1C`, TX81Z = `1D`, Chips = `1E`, SID = `1F`, Faust = `20`, Guitar = `21`, Physical = `22`, STK = `23`, AMY = `24`, Plaits = `25`, Granular = `26`, Sampler = `27`, Tape = `28`, Theremin = `29`, Csound = `2A`, Pd = `2B`, AWE32 = `2C`, GUS = `2D`, Paula = `2E`, LinnDrum = `2F`, DMX = `30`, Speech = `31`, SNES = `32`, Pico = `33`, TR-707 = `34`, RZ-1 = `35`, MKS-20 = `36`, MIDIverb = `37`, Prophet-5 = `38`, Geonkick = `39`, ADPCM = `3A`, Demoscene = `3B`) |
| `F0 7D 04 xx F7` | MT-32: prohodit stereo kanály (00/01) |

### Co platí pro všechny nové enginy

- Hlasitost z tlačítek a enkodéru se násobí s `gain` v sekci enginu.
- Výstup prochází měkkým limiterem: husté akordy se nezkreslí tvrdým ořezem.
- **CC 120 / 123** (all sound off / all notes off) zastaví všechny noty.
- Zpráva System Reset (`FF`) zastaví zvuk.

### Knoby a táhla MIDI klávesnice (`[midi] controller_map`)

Klávesnice posílá **8 knobů na CC 20–27** (hex 14–1B) a **9 táhel na CC 70–78**
(hex 46–4E). Jiná čísla nastaví `controller_knobs` a `controller_faders` (první CC).
Každý engine je převede na své parametry (CC, kterým rozumí, viz jeho sekce).
Knob nebo táhlo, které engine nepoužívá, se ignoruje. Ostatní CC projdou beze změny,
`controller_map = off` převod vypne. Na informačním displeji se změna ukáže
na 2,5 s (např. „K1 Cutoff 96“).

| Engine | Knoby K1–K8 | Táhla F1–F9 |
|---|---|---|
| MT-32 | modulace, panorama, expression, hlasitost | hlasitost částí 1–8 (kanály 2–9), F9 rytmus (kanál 10) |
| SoundFont | modulace, panorama, dozvuk, chorus, expression | hlasitost kanálů 1–8, F9 bicí (kanál 10) |
| Hammond | rychlost Leslie, perkuse, vibrato/chorus, overdrive, dozvuk, swell | **rejstříky 16' … 1' horního manuálu** (nahoře = naplno) |
| DX7 | cutoff, rezonance, portamento, modulace, breath, foot | hlasitost, expression |
| OPL3 | panorama, expression | hlasitost kanálů 1–8, F9 bicí |
| MiniSynth | cutoff, rezonance, rozladění, dozvuk | hlasitost |
| Open303 | cutoff, rezonance, env mod, decay, accent, tvar vlny, slide | hlasitost, expression |
| Plaits | harmonics, timbre, morph, decay, barva LPG | hlasitost, expression |
| AMY | cutoff, rezonance (Juno, kanál 1) | hlasitost |
| JV-880 | modulace, panorama, dozvuk, chorus, expression | hlasitost kanálů 1–8, F9 bicí |
| Physical (Elements, Rings) | geometrie, jas, tlumení, poloha, barva budiče, prostor, vibrato, tlak | hlasitost, expression |
| Physical: Warps | **algoritmus** (CC 102), **timbre** (CC 103), **level 1** (CC 104, vybuzení nosné / hloubka FM), **level 2** (CC 105, vybuzení modulátoru), **ladění modulátoru** (CC 106, −24…+24 půltónů), **vlna modulátoru** (CC 107), náběh (CC 73), doznění (CC 72) | F1 hlasitost, F2 expression, F3 nosná (CC 108), F4 rozladění modulátoru (CC 109), F5 pokles (CC 75), F6 držení (CC 110), F7 vibrato (CC 1) |
| Physical: Tides | **shape** (CC 102), **slope** (CC 103), **smoothness** (CC 104), **shift** (CC 105), **režim výstupů** (CC 106), **režim obálky** AD / AR / smyčka (CC 107), **čas obálky** (CC 108), **sklon obálky** (CC 109) | F1 hlasitost, F2 expression, F3 tvar obálky (CC 110), F4 oktáva (CC 111), F5 stereo šíře (CC 112), F6 vibrato (CC 1) |
| ePiano | výšky, tvrdost, doznívání, uvolnění, režim tremolo/autopan, rychlost LFO, overdrive, hloubka modulace | hlasitost, expression |
| STK | parametr A–D (CC 70–73 podle nástroje), vibrato, dech | hlasitost, expression |
| Aeolus | swell, dozvuk, tremulant, spojka pedálu, Principal 4', Quint 2 2/3', Krumhorn 8', pedál Octave 8' | rejstříky Principal 8', Rohrflöte 8', Gemshorn 8', Flute 4', Octave 2', Mixtur, Trumpet 8', Oboe 8', pedál Subbass 16' (nad polovinou zapnuto) |
| JX10 | cutoff, rezonance, obálka filtru, glide, náběh, pokles, uvolnění, rychlost LFO | hlasitost, expression, vibrato/PWM, modulace |
| OB-Xd | cutoff, rezonance, obálka filtru, glide, náběh, pokles, uvolnění, rychlost LFO | hlasitost, expression, hloubka LFO, rozladění osc. 2, vibrato |
| Piano | jas, tvrdost, doznívání, uvolnění, stereo šířka, jemné ladění, natažené ladění, náhodné ladění | hlasitost, expression |
| IMFC | modulace, breath, foot, čas portamenta, panorama, portamento (0 / 127) | hlasitost kanálů 1–8 (konfigurace mono 8 a hry Sierra), F9 kanál 10 |
| SC-55 | modulace, panorama, dozvuk, chorus, expression, čas portamenta, portamento | hlasitost kanálů 1–8, F9 bicí (kanál 10) |
| SoundScape | modulace, panorama, expression, sustain | hlasitost kanálů 1–8, F9 bicí (kanál 10) |
| OPL4 | modulace (hloubka vibrata), panorama, expression, sustain, pseudo-reverb (CC 91 ≥ 64) | hlasitost kanálů 1–8, F9 bicí (kanál 10) |
| SID | cutoff, rezonance, šířka pulzu, typ filtru, náběh, pokles, výdrž, uvolnění (ADSR) | hlasitost, expression, vibrato/PWM (mod wheel), rychlost LFO, hloubka PWM, rychlost arpeggia |
| Chips | vibrato (CC 1), panorama (SAA1099, HuC6280), expression, sustain | hlasitost kanálů 1–8, F9 bicí (kanál 10) |
| Theremin | **délka klouzání (glide)**, rychlost vibrata, hloubka vibrata, tvar vlny, formant, šum / nestabilita, mix echa | **anténa hlasitosti**, hlasitost, expression, čas echa, zpětná vazba echa, síla formantu, náběh vibrata |
| Sampler | cutoff, rezonance, obálka filtru, náběh, pokles, uvolnění, rychlost LFO, hloubka LFO (vše relativně k programu, střed = beze změny) | hlasitost, expression, mod wheel, panorama |
| AudioPCI | modulace (vibrato podle patche), panorama, expression, sustain | hlasitost kanálů 1–8, F9 bicí (kanál 10) |
| AWE32 | modulace (vibrato), panorama, **dozvuk (CC 91)**, **chorus (CC 93)**, expression, sustain | hlasitost kanálů 1–8, F9 bicí (kanál 10) |
| GUS | modulace (vibrato), panorama, expression, hlasitost kanálu 1, sustain | hlasitost kanálů 1–8, F9 bicí (kanál 10) |
| Paula | **filtr LED** (CC 80, nad polovinou zapnuto), strana kanálů čipu (CC 10: vlevo 0+3 / vpravo 1+2), expression, hlasitost kanálu 1, sustain | hlasitost kanálů 1–8, F9 bicí (kanál 10) |
| LinnDrum | **trimry ladění** (CC 102–109): snare, hi / mid / lo tom, hi / lo konga, **délka hi-hatu**, ladění ostatních zvuků (takt mux) | hlasitosti mixpultu (CC 110–117): bass, snare, sidestick, hi-hat, tomy, činely, kongy, perkuse; F9 master (CC 118) |
| DMX | **trimry PITCH ADJ.** (CC 102–109): bas, snare, hi-hat, tom 1 (malé tomy), tom 2 (velké tomy), činel, perkuse 1, perkuse 2 | táhla hlasitosti (CC 110–117) ve stejném pořadí; F9 master (CC 118) |
| Speech | **glide** (CC 5), posun formantů (CC 74, střed = beze změny), rychlost / hloubka / zpoždění vibrata (CC 76 / 77 / 78), **zpěv / věta** (CC 102, nad polovinou věta), **restart fráze** (CC 103), jas (CC 71, max = bez filtru) | F1 hlasitost, F2 expression |
| SNES | **echo** (CC 91 poslání), **zpoždění echa** (CC 80), **zpětná vazba echa** (CC 81), **filtr echa** (CC 82: flat / low / high / band), modulace (vibrato), panorama, hlasitost kanálu 1, sustain | hlasitost kanálů 1–8, F9 bicí (kanál 10) |
| Pico: D-50 | **cutoff** (CC 74), **rezonance** (CC 71, střed = patch), balance horní / dolní tón (CC 8), chorus, dozvuk, typ dozvuku (32), čas portamenta, rychlost chorusu | hlasitost, expression, modulace |
| TR-707 | **ladění**: basový buben, virbl, tomy, rimshot / zvon, tleskání / tamburína, hi-hat, crash, ride (střed = originál, ±12 půltónů; CC 102–109) | **táhla mixu** (CC 110–117): bas, virbl, tomy, rimshot / zvon, tleskání / tamburína, hi-hat, crash, ride; F9 master (CC 118) |
| RZ-1 | **ladění**: basový buben, virbl, rimshot, tomy, hi-hat, tleskání, zvon, činely (střed = originál, ±12 půltónů; CC 102–109) | **hlasitosti** (CC 110–117): bas, virbl, rimshot, tomy, hi-hat, tleskání + zvon, činely, vzorky 1–4; F9 master (CC 118) |
| MKS-20 | **zvuk** (CC 102, 8 zvuků), hloubka a rychlost chorusu (CC 93 / 76, hloubka 0 = vypnuto), hloubka a rychlost tremola (CC 92 / 77), jas (CC 74), sustain | F1 hlasitost, F2 expression |
| MIDIverb | **mix dry/wet** (CC 91), **program 1–63** (CC 106), zdroj (CC 102), délka tónu (CC 103), barva (CC 104), vstupní úroveň (CC 105) | F1 hlasitost, F2 expression (zdroj před efektem) |
| Prophet-5 | **cutoff** (CC 74), **rezonance** (CC 71), **obálka filtru** (CC 79), náběh / pokles / uvolnění obou obálek (CC 73 / 75 / 72), **poly-mod** osc B (CC 77; Six-Trak modulace filtru VCO), glide (CC 5) – střed = patch | F1 hlasitost, F2 expression, F3 mod wheel (CC 1), F4 šum (CC 78), F5 rychlost LFO (CC 76), F6 rozladění osc B (CC 94; Six-Trak rozladění unisonu) |
| Geonkick | vybraná perkuse: **ladění** (CC 102, ±12 půltónů), **délka** (CC 103), **tón** (CC 104, střed = vypnuto, níž LP, výš HP), **drive** (CC 105), úroveň (CC 106), panorama (CC 107); ladění kitu (CC 108), **výběr perkuse** (CC 109) | **hlasitost skupin** (CC 110–117): kopák, virbl, tleskání / rim, hi-hat, tomy, činely, perkuse, ostatní; F9 master (CC 118) |
| ADPCM | **filtr** (CC 74, 127 = vypnutý), **takt čipu** (CC 76, výška a rychlost ±1 oktáva), **bit crush** (CC 77), uvolnění (CC 72, 0 = one-shot), náběh (CC 73), posun frází (CC 102), banka ROM (CC 103), fráze presetu Pitched (CC 104) | F1 hlasitost, F2 expression |
| Demoscene: Falcon | **míra FM** (CC 102), **poměr modulátoru** (CC 103), zpětná vazba modulátoru / nosné (CC 104 / 105), **pokles modulátoru** (CC 106), náběh (CC 107), uvolnění (CC 108), rozladění unisona (CC 109) | F1 hlasitost, F2 expression, F3 mod wheel (vibrato), F4 rychlost vibrata (CC 76), F5 glide (CC 5) |
| Demoscene: Slaughter | **cutoff** (CC 102), **rezonance** (CC 103), **obálka filtru** (CC 104), pokles obálky filtru (CC 105), vlna osc. 1 (CC 106), úroveň osc. 2 (CC 107), náběh (CC 108), uvolnění (CC 109) | F1 hlasitost, F2 expression, F3 mod wheel (vibrato), F4 rychlost vibrata (CC 76), F5 glide (CC 5) |
| Demoscene: Tunefish 4 | **LP cutoff** (CC 102), **LP rezonance** (CC 103), **šířka pásma** (CC 104), **počet harmonických** (CC 105), tlumení (CC 106), drive (CC 107), náběh / uvolnění obálky 1 (CC 108 / 109) | F1 hlasitost, F2 expression, F3 mod wheel (zdroj mod matrix), F4 rychlost LFO 1 (CC 76), F5 glide (CC 5) |
| Pico: M1 | **cutoff**, **VDF EG intensity**, **náběh**, **uvolnění** (posun kolem hodnoty programu, střed = beze změny; jen režim programu), joystick +Y (vibrato, CC 1), joystick −Y (VDF MG, CC 2), rotary pomalu / rychle (CC 65) | F1 hlasitost |
| Pico: Solina | **crescendo** (CC 73), **sustain** (CC 72), **hloubka ensemble** (CC 93, 0 = ensemble vypnutý), rychlost ensemble (CC 76), hloubka tremola (CC 92), **tón** (CC 74, střed = originál), šíře sterea (CC 94), phaser (CC 95, 0 = vypnutý) | **úrovně registrů** Contrabass, Cello, Viola, Violin, Trumpet, Horn (CC 102–107), F7 Bass Volume (CC 108), F8 expression, F9 hlasitost |
| Pico: Prophet VS | **vektor X / Y** (joystick, CC 16 / 17, střed = 64), **cutoff** (CC 74), **rezonance** (CC 71), hloubka obálky filtru (CC 79), náběh (CC 73), doznění (CC 72), čas obálky mixu (CC 18); knoby 3–8 posouvají parametry programu (střed = beze změny) | F1 hlasitost, F2 mod wheel, F3 chorus (CC 93), F4 rychlost LFO (CC 76), F5 glide (CC 5) |
| Pico: JV-880 | **cutoff** (CC 74), **rezonance** (CC 71), **náběh** (CC 73), **pokles** (CC 75), **doznění** (CC 72) – posun všech tónů patche (střed = beze změny, od další noty); podíl dozvuku (CC 91) a chorusu (CC 93) patche (127 = jak v patchi), čas portamenta (CC 5) | F1 hlasitost, F2 expression, F3 modulace |
| Pico: Juno-60 | ovladače panelu Juna (hodnota přímo, ne posun): **cutoff** (CC 74), **rezonance** (CC 71), **obálka VCF** (CC 31), **attack**, **decay**, **sustain**, **release** (CC 73 / 75 / 76 / 72), **chorus** vypnuto / I / II / I+II (CC 93) | F1 rychlost LFO (CC 3), F2 zpoždění LFO (CC 9), F3 LFO na DCO (CC 22), F4 PWM (CC 23), F5 sub (CC 28), F6 šum (CC 29), F7 LFO na VCF (CC 85), F8 HPF (CC 30), F9 hlasitost (CC 7) |
| Pico: reface DX | **úroveň OP1–4** (CC 85 / 102 / 108 / 114), **zpětná vazba OP1–4 ±** (CC 12–15: střed = žádná, nahoru pila, dolů obdélník) | F1 hlasitost, F2 expression, F3 mod wheel, **F4 algoritmus** (CC 80, 1–12), F5 čas portamenta, **F6–F9 ladění OP1–4** (CC 16–19, poměr 0,5–31, od další noty) |
| Pico: reface CP | CC reface CP: **typ piana** v 6 zónách (CC 80), **drive** (CC 81), hloubka / rychlost **tremolo-wah** (CC 18 / 19), hloubka / rychlost **chorus-phaser** (CC 86 / 87), hloubka **delaye** (CC 89), **dozvuk** (CC 91) | F1–F3 přepínače trem/wah, chorus/phaser, digitální/analogový delay (CC 17 / 85 / 88; vypnuto / A / B), F4 čas delaye (CC 90), F5 treble (CC 74), F6 hardness (CC 71), F7 decay (CC 75), F8 release (CC 72), F9 hlasitost (CC 7) |
| Pico: OB-X | **cutoff** (CC 74), **rezonance** (CC 71), **obálka filtru** (CC 115, střed = 0), **decay filtru** (CC 77), **attack** (CC 73), **release** (CC 72), **rozladění** osc 2 (CC 104), **rychlost LFO** (CC 92) | F1 / F2 úroveň osc 1 / 2 (CC 102 / 103), F3 šum (CC 111), F4 šířka pulzu (CC 70), F5 multimode (CC 117), F6 LFO → výška (CC 94), F7 LFO → cutoff (CC 119), F8 portamento (CC 5), F9 hlasitost (CC 7) |
| Pico: reface YC | **vlna** H / V / F / A / Y (CC 80), **vibrato / chorus** (CC 79), jeho **hloubka** (CC 77), **perkuse** zap. (CC 111), **typ perkuse** (CC 112), **rotary** vyp. / stop / pomalu / rychle (CC 19), **zkreslení** (CC 18), **dozvuk** (CC 91) | F1–F9 **stopy** 16', 5 1/3', 8', 4', 2 2/3', 2', 1 3/5', 1 1/3', 1' (CC 102–110, jako Hammond) |
| Pico: Mellotron | **volič stop** A / A+B / B / B+C / C (CC 3), **tón** (CC 74), **saturace** pásku (CC 71), **wow** (CC 12), **flutter** (CC 13), **náběh** (CC 73), **doznění** (CC 72), **cvaknutí** klávesy (CC 75) | F1–F3 **pásek na stopě A / B / C** (CC 14–16), F4 tah pásku (CC 76), F5 velocity (CC 77), F6 návrat pásku (CC 79), F7 délka pásku 8 s (CC 78), F9 hlasitost (CC 7) |
| Pico: RD | **basy** (CC 106), **výšky** (CC 107), **chorus** zap. (CC 93), rychlost a hloubka chorusu (CC 102 / 103), **tremolo** zap. (CC 92), rychlost a hloubka tremola (CC 104 / 105) | F1 **phaser** zap. (CC 95), F2 / F3 rychlost / hloubka phaseru (CC 110 / 111), F4 filtr DAC (CC 109), F5 ladění ±50 centů (CC 94), F9 hlasitost (CC 7) |
| Pico: Minimoog | **cutoff** (CC 74), **emphasis** (CC 71), **contour** (CC 87), kontura filtru **attack / decay / sustain** (CC 88 / 89 / 90), **glide** (CC 5), **drive** (CC 70) | F1–F3 **hlasitost osc 1–3** (CC 29–31), F4 šum (CC 85), F5–F7 kontura hlasitosti A / D / S (CC 73 / 75 / 76), F8 mod mix (CC 9), F9 hlasitost (CC 7) |
| FM Chips | modulační index (TL modulátorů), feedback, algoritmus, náběh, pokles, uvolnění (relativně k nástroji, střed = beze změny), vibrato, rychlost vibrata | hlasitost kanálů 1–8, F9 bicí (kanál 10) |
| Granular | pozice, velikost zrn, hustota, textura, výška zrn (střed = 0, ±24 půltónů), rozptyl, zpětná vazba (u vln Beads banka), reverb | F1 hlasitost, F2 dry/wet, F3 freeze (nad polovinou), F4 náběh, F5 uvolnění, F6 expression |
| Vector | **joystick X, Y** (střed = poloha z presetu), cutoff, rezonance, rychlost obálky vektoru a řad vln (střed = jak v presetu), náběh, uvolnění, rychlost LFO | F1 hlasitost, F2 expression, F3 obálka filtru, F4 pokles (decay), F5 chorus, F6 LFO na vektor (kruh), F7 vibrato |
| Faust | **tlak** smyčce / dechu, **místo** smyčce / úderu / drnknutí, jas, charakter (rychlost smyčce, plátek, šum dechu, útlum vyšších módů), náběh, uvolnění (dusítko), doznění, rychlost vibrata | F1 hlasitost, F2 expression, F3 dozvuk, F4 hloubka vibrata / tremola |
| Tape | **wow**, **flutter**, délka pásku, náběh hlavy, tón, saturace, šum, rychlost motoru (střed = jmenovitá) | F1 hlasitost, F2 expression, F3 uvolnění, F4 nestejné ladění kláves |
| Bristol | ovladače panelu emulace: cutoff, rezonance, obálka filtru, náběh, pokles, uvolnění (VCA; Minimoog nemá), rychlost LFO (Minimoog: ladění osc. 3), glide | F1 hlasitost, F2 expression, F3 mod wheel, F4 ladění oscilátoru 2 (Juno nemá) |
| TX81Z | algoritmus, feedback, úroveň modulátorů (jas), náběh, pokles, uvolnění (všech operátorů), rychlost LFO, hloubka LFO (vše relativně k hlasu, střed = beze změny) | F1 hlasitost, F2 expression, F3 mod wheel (LFO podle hlasu) |
| CZ-101 | hloubka DCW (jas), rychlost obálky DCW, náběh, uvolnění (DCA), rozladění linky 2, rychlost vibrata, hloubka vibrata (vše relativně k tónu, střed = beze změny), K8 citlivost na velocity (absolutně, 0 = bez, jako CZ-101) | F1 hlasitost, F2 expression, F3 mod wheel (vibrato) |
| GZ-70SP | modulace, panorama, expression, sustain (GT913 nemá dozvuk ani chorus) | hlasitost kanálů 1–8, F9 bicí (kanál 10) |
| XG | modulace, panorama, dozvuk, chorus, jas, rezonance, náběh, uvolnění (CC GM/XG na kanálu klávesnice, zpracuje je firmware) | hlasitost kanálů 1–8, F9 bicí (kanál 10) |
| TG100 | modulace, panorama, expression, sustain, dozvuk (jen CC, které firmware TG100 zpracuje; CC 71–74 a chorus ignoruje) | hlasitost kanálů 1–8, F9 bicí (kanál 10) |
| Pd | **beze změny CC 20–27** – význam určí patch (`[ctlin]`); demo: cutoff, rezonance, náběh, uvolnění, rozladění, dozvuk… | F1–F8 beze změny CC 70–77 (pro patch), **F9 hlasitost** (CC 7) |
| Combo | rychlost vibrata, hloubka vibrata, jas, saturace (drive), rychlost Leslie (pomalu / rychle), mix Leslie, dozvuk, ladění ±50 centů | **F1–F8 rejstříky aktuálního modelu** (CC 102–109), **F9 expression** (CC 11) |
| Home Keys | modulace, panorama, expression, sustain, dozvuk, chorus (CC na kanálu klávesnice, zpracuje je firmware kláves) | hlasitost kanálů 1–8, **F9 hlasitost** (CC 7) |
| Ensoniq | mod wheel (CC 1), breath (CC 2), foot (CC 4), sustain (CC 64); zpracuje firmware podle programu | F9 hlasitost (CC 7) |
| SC-88 | modulace, panorama, dozvuk, chorus (GS), cutoff, rezonance, náběh, uvolnění (CC 74 / 71 / 73 / 72 převede engine na GS NRPN) | hlasitost kanálů 1–8, **F9 hlasitost** (CC 7) |
| Guitar | tělo, přepínač snímačů, místo úderu, jas, tlumení dlaní, typ snímače, strum, zkreslení (CC 102–108, 74) | **F1 hlasitost** (CC 7), tón, zisk zesilovače, mix těla, dozvuk, mix zesilovače, sustain, doznění, **F9 expression** (CC 11) |
| Csound | **beze změny CC 20–27** a navíc kanály `k1`–`k8` (0–1); význam určí `.csd`; demo: cutoff, rezonance, obálka filtru, náběh, uvolnění, rozladění… | F1–F8 beze změny CC 70–77 a kanály `f1`–`f8`, **F9 hlasitost** (CC 7) |

### Informační displej (`[lcd] info_screen`)

Větší displej 320 × 240 vedle OLED (OLED zůstává beze změny). Na Raspberry Pi
jde na **video výstup** (HDMI; kompozit s `enable_tvout=1` v `config.txt`) –
GPU obraz zvětší na rozlišení připojeného displeje, hodí se malé HDMI LCD
(3,5"–7") připojené přímo k Pi. Ve Windows verzi je vpravo vedle hatu.

Ukazuje: číslo a název enginu, zátěž CPU, kopii OLED, výstupní úroveň L/R
(dB, špička, CLIP), aktivitu 16 MIDI kanálů, klávesnici se znějícími notami
(barva = kanál), posledních 5 MIDI zpráv, poslední knob / táhlo, vzorkovací
kmitočet, hlasitost, MIDI zprávy za sekundu, teplotu a dobu běhu.
Zapíná se `info_screen = on` (výchozí vypnuto).

---

## 0 · MT-32 (Munt)

**Co to je:** emulace zvukových modulů Roland MT-32 a CM-32L, které používala
většina DOSových her. Původní engine mt32-pi.

**Potřebuje:** soubory ROM (control + PCM) MT-32 nebo CM-32L ve složce `mt32/` (v mt32-pi to byla složka `roms/`).
ROM nejsou volně šiřitelné, musíte je mít vlastní.

**MIDI:** kanály 2–10 (výchozí rozložení MT-32), program change, pitch bend,
CC 1 modulace, 7 hlasitost, 10 panorama, 11 expression, 64 sustain, RPN 0
(rozsah pitch bendu), 121 reset ovladačů, 123 all notes off. Zvuky, dozvuk a
další nastavení se řídí SysExem Roland – ten posílá hra nebo MIDI soubor.

**Varianta** = sada ROM (MT-32 old → MT-32 new → CM-32L), **preset** = patch
části 1 (128 patchů, název z paměti MT-32). Tlačítka 3/4 posílají program change
na kanál části 1 (výchozí rozložení kanál 2, alternativní kanál 1); číslo presetu
sleduje program change na tomto kanálu (po resetu nebo SysExu hry ukazuje název
správně, číslo až po dalším program change).

**Nastavení:** sekce `[mt32emu]` v `mt32-pi.cfg` (sada ROM, zesílení, převzorkování…).

## 1 · SoundFont (FluidSynth)

**Co to je:** General MIDI / GS přehrávač SoundFontů (`.sf2`). Původní engine mt32-pi.

**Potřebuje:** aspoň jeden `.sf2` ve složce `soundfonts/` (SD nebo USB). Balíček SD
karty z GitHub Actions obsahuje GeneralUser GS v2.0.3.

**Skupiny SoundFontů:** SoundFonty lze rozdělit do podsložek `soundfonts/<skupina>/`
(jedna úroveň). Každá skupina je v menu **samostatný engine** `SF <skupina>`
(např. `SF GM`, `SF Roland`), soubory přímo v `soundfonts/` jsou engine `SoundFont`.
Varianta (tlačítko 1, 3/4) je SoundFont ze skupiny, preset program kanálu 1. Skupiny
sdílejí jeden FluidSynth, přepnutí skupiny načte její první SoundFont. Stejná
složka na SD a USB je jedna skupina; nejvýš 16 skupin, prázdné složky a složky
začínající tečkou se přeskakují. Skupiny se zjistí při startu (nové složky až po
restartu). Číslo SoundFontu (`soundfont =` v `mt32-pi.cfg`, SysEx `F0 7D 02 xx F7`)
se počítá přes všechny skupiny: nejdřív kořen, pak složky A–Z, uvnitř podle názvu
souboru. Rešerše a návrh skupin pro sbírku z archive.org jsou v
`docs/SOUNDFONTY.md`, přerovnání souborů `tests/soundfont/sort_soundfonts.py`.

**MIDI:** 16 kanálů, kanál 10 bicí. Program change, bank select (CC 0/32), pitch
bend, CC 1 modulace, 7 hlasitost, 10 panorama, 11 expression, 64 sustain,
91 dozvuk, 93 chorus, RPN (rozsah pitch bendu, ladění), GM/GS reset. Další CC podle
modulátorů v SoundFontu.

**Tlačítka 3/4** (dříve tlačítko 2): další SoundFont ve skupině.

**Nastavení:** sekce `[fluidsynth]` (zesílení, polyfonie, dozvuk, chorus).

**Windows:** `ACRSynth.exe` má stejný engine – FluidSynth 2.3.1 přeložený MinGW se
stejnou záplatou bez glib jako kernel (navíc jen `snprintf` místo `g_snprintf`,
`patches/fluidsynth-2.3.1-win.patch`). SoundFonty jsou v `soundfonts/` vedle EXE.
Rozdíly proti Pi: paměť pro FluidSynth je z haldy Windows (na Pi zónový alokátor,
tedy bez limitu velikosti SoundFontu daného RAM Pi), SoundFonty z USB nejsou.
Render test `tests/soundfont/build_render_test.sh` (A4, úroveň, ticho, CC, pitch
bend, bicí, přepnutí SoundFontu), viz `TESTS_ACRSynth.md`.

## 2 · AudioPCI (Ensoniq AudioPCI / Creative SB PCI64 / SB128)

**Co to je:** General MIDI syntezátor zvukových karet Ensoniq AudioPCI (ES1370 /
ES1371), Sound Blaster PCI64 / PCI128 a SB128. Karta sama syntezátor neměla – MIDI
hrál **softwarový wavetable syntezátor v ovladači** (na CPU počítače) z bank ve
formátu **ECW** (Ensoniq Concert Wavetable) o velikosti 2, 4 nebo 8 MB. ACRSynth
hraje **přímo tyto banky**, nic se nepřevádí. Parser ECW je vlastní, podle
specifikace J. N. Engelmanna z projektu ecw2sfz (public domain), doplněné
měřením skutečných bank: ladění vzorků, smyčky se zlomkem vzorku, „rámce“
smyček (EP, kytary: smyčka hraje poslední, nejtmavší rámec). Přehrávač je vlastní:
32 hlasů, lineární interpolace, nástroje s 1–2 vrstvami (stereo / split / rozdělení
klaviatury), obálky amplitudy a výšky tónu z banky, vibrato s náběhem, exkluzivní
skupiny bicích (hi-hat), GS variace (CC 0) a bicí sady (program na kanálu 10)
podle map banky. **Věrnost:** výška tónu je ověřená měřením (A4 = 440 Hz ±13 centů
u 10 programů všech tří bank), **jednotky časů a úrovní obálek ECW nejsou nikde
popsané – převod je odhad** (krok úrovně 0,75 dB, čas 12 ms·2^(t/8)); reverb /
chorus ovladače a „wavetable obálka“ zatím nejsou – seznam v `TODO_AUDIOPCI.md`.

**Potřebuje:** banky z ovladače ve složce `audiopci/` na SD kartě (`[audiopci]
path`), viz `audiopci/README.txt`:

| Soubor | Co to je |
|---|---|
| `eapci2m.ecw` | „2 MB Waveset ver 3“ (2,2 MB, © 1999 Creative) |
| `eapci4m.ecw` | „4 Megabyte Waveset Version 3“ (5,0 MB, © 1997 ENSONIQ), 14 map programů (GS variace) |
| `eapci8m.ecw` | „8 MB GM/GS Waveset ver 5“ (8,3 MB, © 1999 Creative), 14 map programů, 9 bicích sad |

Stačí kterákoli z nich (jakýkoli soubor `*.ecw`, na velikosti písmen nezáleží).
Banky jsou součástí ovladačů Ensoniq / Creative: **nikdy do gitu ani do
`sdcard\`**. Bez banky engine zůstane v menu jako „Missing eapci*.ecw“
(„.ecw -> audiopci/“). Ve Windows patří banky do `out\win\audiopci\`.

**Tlačítka:** varianta = **banka** (řazené podle velikosti, při startu se načte
největší; přepnutí načte celou banku do paměti – 8 MB, chvíli to trvá), preset =
program na **kanálu 1** (128 programů GM).

**Displej:** číslo a název programu kanálu 1, pod ním banka (`eapci8m`) s počtem
znějících hlasů (x/32), vpravo úroveň výstupu.

**MIDI:** note on/off, program change, bank select (CC 0 → mapa banky), pitch bend
(RPN 0 rozsah, výchozí ±2), RPN 1 / 2 (jemné / hrubé ladění), CC 1 (vibrato podle
citlivosti patche), 7, 10, 11, 64 (sustain), 120, 121, 123; bicí na **kanálu 10**;
SysEx GM reset, GS reset a GM master volume. CC 91 / 93 (dozvuk, chorus) zatím
bez účinku.

**Nastavení:** `[audiopci] gain` (1,0), `path` (`audiopci`).

> **Stav (2026-12-09):** ověřeno host testem se **skutečnými bankami** 2M / 4M / 8M
> (`tests/audiopci`): parser, všech 128 programů a bicí sada zní, výška A4,
> smyčky, uvolnění, 32 hlasů ~10–13 ms CPU na 1 s zvuku na PC, paměť = velikost
> banky (max. 8,3 MB). **Srovnání s ovladačem a Pi 3 zatím neověřeny**; engine
> každých 10 s (při hraní) zapíše zátěž do logu.

---

## 3 · GZ-70SP (Casio GZ-70SP, GM modul)

**Co to je:** levný General MIDI modul Casio z roku 1996 (24 hlasů, 16 kanálů,
bicí na kanálu 10, bez efektů). Emuluje se **celý stroj** podle MAME
(`src/mame/casio/ctk551.cpp`, stroj `gz70sp`, BSD-3-Clause): CPU **Casio GT913**
(jádro Hitachi H8/300 na 15 MHz, časovače, sériový port – Olivier Galibert, Devin
Acker) s **původním firmwarem** a zvukovou částí GT913 (24 hlasů DPCM, 144,2 kHz
stereo). MIDI jde jako u originálu do sériového vstupu, GM zprávy (noty, program
change, kontrolery, pitch bend, GM reset) zpracuje firmware sám. Výstup se
převzorkuje na výstupní kmitočet polyfázovým filtrem windowed-sinc.

**Potřebuje:** soubor `romsxgm.bin` ve složce `gz70sp/` na SD kartě
(`[gz70sp] rom_path`): 2 097 152 B, CRC32 `c392cf89` – ROM ze softwarového
syntezátoru **Casio SW-10** (karaoke LANA Lite, 1997), v níž je firmware GZ-70SP i
všechny vzorky; MAME ji používá pro `gz70sp`. ROM se nepřibaluje (autorská práva,
`gz70sp/README.txt`). Bez ní zůstane engine v menu jako `Missing gz70sp rom`
(`romsxgm.bin -> gz70sp/`); jiný soubor správné velikosti s jiným CRC se zkusí
(varování v logu).

**Preset** = GM program na kanálu 1 (128 názvů GM), program change z MIDI se
sleduje. Varianty nejsou.

**Knoby / táhla:** K1 modulace, K2 panorama, K3 expression, K4 sustain; táhla =
hlasitost kanálů 1–8, F9 bicí (kanál 10).

**Displej:** řádek 1 číslo a název programu kanálu 1, řádek 2 `GZ-70SP` a počet
znějících hlasů čipu, vpravo úroveň výstupu.

**Nastavení:** `[gz70sp] gain` (2,0), `rom_path` (`gz70sp`).

**Výběr enginu SysExem:** `F0 7D 03 03 F7`.

> **Stav (2026-12-11):** host test `tests/gz70sp` (náběh firmwaru 0,5 s
> emulovaného času, ticho, A4 = 440 Hz, program change, bicí na kanálu 10, pan,
> 16 hlasů a dozvuk, test bez ROM) a Windows build. Zátěž na PC ~110–125 ms CPU na
> 1 s zvuku (asi třetina SC-55 mk2, emulace běží i v tichu). **Pi 3 neověřen** –
> interpretovaný H8 na 15 MHz může být na hraně výkonu (viz `TODO_GZ70SP.md`).
> Engine každých 10 s zapíše zátěž do logu. Podrobnosti: `README_GZ70SP.md`.

---

## 4 · OPL4 (Yamaha YMF278B + YRW801)

**Co to je:** General MIDI modul na wavetable čipu Yamaha OPL4 (YMF278B) s GM ROM
YRW801 (2 MB), jak ho měly karty SW20, SoundMan Wave nebo daughterboard OPL4-ML.
Taková karta neměla vlastní procesor – GM přehrávač běžel v ovladači. Ten je
převzatý z emulátoru 86Box (`midi_opl4.c`, **GPL-2.0-or-later**, podle přehrávače
RoboPlay, Simplified BSD) včetně tabulek nástrojů YRW801 (`midi_opl4_yrw801.c`,
z ovladače Linux `opl4`, ověřené proti Mediatrix PLAYMIDI). Čip emuluje **ymfm**
(BSD-3) na 44,1 kHz, převzorkováno na výstupní frekvenci. 24 hlasů (nástroj má
1–2 vrstvy), bicí na kanálu 10, bez efektů – CC 91 ≥ 64 jen zapne pseudo-reverb
čipu.

**Potřebuje:** vlastní ROM ve složce `opl4/` na SD kartě (`[opl4] rom_path`),
viz `opl4/README.txt`:

| Soubor | Co to je |
|---|---|
| `yrw801.rom` | GM ROM YRW801-M, přesně 2 MB (2 097 152 B) – stejný soubor jako v 86Boxu `roms/sound/yamaha/yrw801.rom` (dump z karty) |

Bez ROM (nebo s jinou velikostí) engine zůstane vypnutý (log „OPL4 init failed“),
ostatní enginy hrají dál. Na velikosti písmen nezáleží. Ve Windows patří ROM do
`out\win\opl4\`.

**Tlačítka:** varianty nejsou (jedna ROM), preset = program na **kanálu 1** (128
programů GM). **Displej:** číslo a název programu kanálu 1, pod ním
„OPL4 YRW801“ s počtem znějících hlasů (x/24) a úroveň výstupu.

**MIDI:** přehrávač zpracuje note on/off, program change, pitch bend, CC 1
(vibrato), 6/38 + 100/101 (RPN: rozsah pitch bendu, jemné a hrubé ladění), 7, 10,
11, 64, 91, 120, 121, 123–127; SysEx GM reset, XG system on, GM master volume
a XG master tune. Aftertouch a ostatní CC se ignorují (jako v 86Boxu).

**Nastavení:** `[opl4] gain` (1,0), `rom_path` (`opl4`).

> **Výkon:** čip běží pořád. Na PC (Docker) ~30–40 ms CPU na 1 s zvuku při 16
> notách (měřeno se syntetickou ROM, `tests/opl4`). **Zvuk s ROM YRW801 a Pi 3
> zatím neověřeny**; engine každých 10 s zapíše zátěž do logu.

## 5 · SC-55 (Nuked-SC55)

**Co to je:** emulace zvukových modulů Roland Sound Canvas (SC-55 1991, SC-55mk2
1993, CM-300 / SCC-1, SC-155) a ROMpleru JV-880 – emulátor Nuked-SC55 (nukeykt,
**GPL-2.0-or-later** od 2026-09) spouští originální procesor H8/532, pomocný
procesor MIDI (mk2) a zvukový čip PCM z ROM. Hraje tedy jako hardware: GS mapa
(capital tones, variace, bicí sady), dozvuk a chorus jednotky, LCD. Kernel s tímto
enginem se smí šířit (na rozdíl od enginu JV-880 nad starším mini-jv880); ROM
dodává uživatel.

**Potřebuje:** vlastní ROM ve složce `sc55/` na SD kartě (`[sc55] rom_path`), názvy
podle README Nuked-SC55 (sekce Install). Každý model s kompletní sadou je
**varianta**:

| Model (`[sc55] model`) | Soubory |
|---|---|
| SC-55mk2 v1.01 (`mk2`), SC-155mk2 (`sc155mk2`, stejné ROM) | `rom1.bin` (R15199858), `rom2.bin` (R00233567), `rom_sm.bin` (R15199880), `waverom1.bin` (R15209359), `waverom2.bin` (R15279813) |
| SC-55st v1.01 (`st`) | `rom1.bin`, `rom2_st.bin` (R00561413), `rom_sm.bin`, `waverom1.bin`, `waverom2.bin` |
| SC-55 v1.00 / v1.21 / v2.0 (`mk1`) | `sc55_rom1.bin` (R15199748 / R15199778 / R15199799), `sc55_rom2.bin` (R1544925800 / R15209363 / R15209387), `sc55_waverom1.bin` (R15209276), `sc55_waverom2.bin` (R15209277), `sc55_waverom3.bin` (R15209281) |
| CM-300 / SCC-1 v1.10 / v1.20, SCC-1A (`cm300`) | `cm300_rom1.bin` (R15199774; SCC-1A R00128523), `cm300_rom2.bin` (R15279809 / R15279812; SCC-1A R00128567), `cm300_waverom1.bin` (R15279806), `cm300_waverom2.bin` (R15279807), `cm300_waverom3.bin` (R15279808) |
| SC-155 rev 1 / rev 2 (`sc155`) | `sc155_rom1.bin` (R15199799), `sc155_rom2.bin` (R15209361 / R15209400), `sc155_waverom1-3.bin` (jako SC-55) |
| SCB-55 / RLP-3194 (`scb55`) | `scb55_rom1.bin` (R15199827), `scb55_rom2.bin` (R15279828), `scb55_waverom1.bin` (R15209359), `scb55_waverom2.bin` (R15279813) |
| RLP-3237 (`rlp3237`) | `rlp3237_rom1.bin` (R15199827), `rlp3237_rom2.bin` (R15209486), `rlp3237_waverom1.bin` (R15279824) |
| JV-880 v1.0.0 (`jv880`) | `jv880_rom1.bin` (R15199810), `jv880_rom2.bin` (R15209386), `jv880_waverom1.bin` (R15209312), `jv880_waverom2.bin` (R15209313); volitelně `jv880_waverom_expansion.bin`, `jv880_waverom_pcmcard.bin`. Hledá se v `sc55/` i v `jv880/` |

JV-880: `jv880_nvram.bin` (32 KB) vedle ROM je volitelný – bez něj engine při
prvním startu modelu provede Utility → Factory preset a soubor uloží (stejný
formát jako engine JV-880).

**Tlačítka:** varianta = model (přepnutí = nové načtení ROM a restart emulované
jednotky, několik sekund), preset = program na **kanálu 1** (128 programů GS,
názvy z LCD jednotky nebo z tabulky capital tones), u JV-880 vnitřní patch
(64, režim Patch, název z LCD). **Displej:** SC-55 – řádek LCD jednotky (part,
číslo a název nástroje), pod ním model a úroveň výstupu; modely bez displeje
(CM-300, SC-55st, SCB-55) číslo a název programu; JV-880 – oba řádky jeho displeje.

**MIDI:** vše jde nezměněně do emulované jednotky: 16 kanálů GS (bicí na kanálu
10), program change, bank select (variace), kontrolery (modulace, hlasitost,
panorama, expression, sustain, portamento, dozvuk CC 91, chorus CC 93, NRPN,
RPN), GM / GS reset a Roland SysEx (GS, JV-880). Mk2 po zapnutí ukazuje úvodní
animaci a MIDI přijímá zhruba po 3,5 s emulovaného času (engine na start čeká 4 s).

**Nastavení:** `[sc55] gain` (1,0), `model` (`auto` = první kompletní sada v pořadí
tabulky), `rom_path` (`sc55`).

> **Výkon:** emulace běží pořád, i v tichu (procesor, časovače a PCM čip po
> instrukcích). Na PC (Docker) ~550 ms CPU na 1 s zvuku u SC-55mk2 (s pomocným
> procesorem MIDI), ~330–360 ms u SC-55 / CM-300 a JV-880 (Mini-JV880 ~230 ms).
> **Na Pi 3 zatím neověřeno – pravděpodobně nestíhá v reálném čase**; engine
> každých 10 s zapíše zátěž do logu. Ladění A4: mk2 +2, SC-55 +7 (Square Wave),
> CM-300 0, JV-880 +4 centy.

## 6 · SC-88 (Roland SC-88 / SC-88Pro)

**Co to je:** emulace GS modulů Roland Sound Canvas **SC-88** (1994) a
**SC-88Pro** (1996) s původním firmwarem, port z MAME (`roland/roland_sc88.cpp`,
AJR, superctr, BSD-3): CPU **H8/510** (jádro H8/500 společné s TG100), PCM čip
**XP** (64 hlasů, filtr, efekty dozvuk / chorus / delay) a na Pro procesor
inzertních efektů **LSP**. Sub-CPU modulu (příjem MIDI) je v MAME i tady nahrazen
HLE. GS a General MIDI, 16 kanálů, bicí na kanálu 10, GS SysEx.

**Jen Windows:** emulace potřebuje 0,4–0,7 jádra PC, na Raspberry Pi 3 odhadem
150–400 % jádra. Na Pi je engine v menu jako `Too slow for Pi 3`.

**Ovládání:** varianta (tlačítko 1) = model, pro který jsou na SD ROM (přepnutí =
nové načtení ROM a náběh firmwaru). Preset = GM program na MIDI kanálu 1 (čísla
mimo rozsah se zabalí); název je z tabulky GM.

**Knoby a táhla:** K1–K8 modulace, panorama, dozvuk (CC 91), chorus (CC 93),
cutoff, rezonance, náběh, uvolnění (CC 74, 71, 73, 72 – GS moduly této generace je nemají, engine je
převede na GS NRPN 01 20 / 21 / 63 / 66); F1–F8 hlasitost kanálů 1–8, F9
hlasitost (CC 7).

**ROM** (sady MAME `sc88` a `sc88pro`, do složky `sc88/` na SD, poznají se podle
CRC32, viz `sdcard/sc88/README.txt`): SC-88 = firmware 512 KB (1.04, 1.03, 1.02
nebo VL) + 4 vlnové ROM po 2 MB; SC-88Pro = firmware 1 MB (1.04 nebo 1.02) + 5
vlnových ROM po 4 MB. Bez úplné sady je engine v menu jako `Missing SC-88 ROMs`
(`SC-88 ROMs -> sc88/`).

**Nastavení:** `[sc88] gain` (2,0), `model` (`auto` = Pro, když má ROM; `sc88`,
`sc88pro`), `rom_path` (`sc88`). Jako výchozí engine `default_synth = sc88`.

**Výběr enginu SysExem:** `F0 7D 03 06 F7`.

> **Stav (2026-12-15):** host test s ROM: **všech 6 firmwarů (SC-88 1.02 / 1.03 /
> 1.04 / VL, SC-88Pro 1.02 / 1.04) nabíhá za 0,5–0,7 s a hraje z MIDI** (A4
> 440,1 Hz); zátěž na PC SC-88 0,36–0,45 s, Pro 0,6–0,7 s CPU na 1 s zvuku.
> Kontrola překladu pro aarch64, Windows build a regrese TG100 / XG / GZ-70SP /
> Home Keys prošly. Windows verze nespuštěna, nikdo neposlouchal. Podrobnosti:
> `README_SC88.md`.

---

## 7 · SoundScape (Ensoniq SoundScape S-2000)

**Co to je:** emulace zvukové karty Ensoniq SoundScape S-2000 (1994) z emulátoru
86Box (`snd_sscape.c`, **GPL-2.0-or-later**): hradlové pole ODIE, procesor 68EC000
(Musashi) s originálním firmwarem z ovladače Ensoniq a wavetable čip OTTO ES5506
(port z MAME) se vzorkovou ROM 2 MB. Hraje tedy jako karta: General MIDI, 32 hlasů,
bicí na kanálu 10, bez efektů (dozvuk měla až SoundScape Elite). Firmware se do
karty nahrává stejně jako v ovladači Linux ALSA (`sound/isa/sscape.c`): bootblock
`scope.cod` podle ROM určí verzi kódu a nahraje se `sndscape.co<verze>`, MIDI jde
přes port MPU-401 karty.

**Potřebuje:** vlastní soubory ve složce `soundscape/` na SD kartě
(`[soundscape] rom_path`), viz `soundscape/README.txt`:

| Soubor | Co to je |
|---|---|
| `ensoniq.2m` | vzorková ROM karty, přesně 2 MB (2 097 152 B) – stejný soubor jako v 86Boxu `roms/sound/ensoniq/soundscape/ensoniq.2m` (dump z karty) |
| `scope.cod` | bootblock z ovladače (256 B), vybere verzi kódu podle ROM |
| `sndscape.co0` … `sndscape.co4` | kód procesoru z oficiálního ovladače (DOS `sndscape.zip`), bootblock vybere jeden |
| `sndscape.cod` | volitelný jediný soubor kódu – použije se bez `scope.cod`, nebo když chybí `sndscape.co<verze>` |

Nutné jsou `ensoniq.2m` a aspoň jeden `sndscape.co?` / `sndscape.cod`. Bez nich
engine zůstane vypnutý (log „SoundScape init failed“), ostatní enginy hrají dál.
Na velikosti písmen nezáleží.

**Tlačítka:** varianty nejsou (jedna karta, jeden firmware), preset = program na
**kanálu 1** (128 programů GM, názvy z tabulky GM). **Displej:** číslo a název
programu kanálu 1, pod ním „SoundScape S-2000“ a úroveň výstupu.

**MIDI:** vše jde nezměněně do firmwaru karty (16 kanálů GM, program change,
kontrolery, pitch bend, SysEx). Firmware sám rozhoduje, co přijímá; knoby posílají
základní CC GM (modulace, panorama, expression, sustain).

**Nastavení:** `[soundscape] gain` (1,0), `rom_path` (`soundscape`).

> **Výkon:** emulace běží pořád (68000 na 8 MHz a OTTO na 31,25 kHz při 32
> hlasech, převzorkováno na výstupní frekvenci). Na PC (Docker) ~45–55 ms CPU na
> 1 s zvuku s originálním firmwarem (měřeno bez vzorkové ROM). **Zvuk s ROM
> a Pi 3 zatím neověřeny**; engine každých 10 s zapíše zátěž do logu.

## 8 · TG100 (Yamaha TG100, GM modul)

**Co to je:** General MIDI modul Yamaha z roku 1991. Má 28 hlasů AWM, 16 kanálů,
bicí na kanálu 10 a efektový procesor s dozvukem.

Emuluje se **celý stroj** podle MAME (`src/mame/yamaha/tg100.cpp`, BSD-3-Clause)
s **původním firmwarem**:
- CPU **Hitachi H8/520** (H8/500 na 10 MHz – R. Belmont, AJR, Olivier Galibert);
- zvukový čip **GEW8 / YMW258-F** (MultiPCM, 28 hlasů, 12bitové vzorky, 41,96 kHz);
- efektový DSP **YM3413** (superctr);
- EEPROM 93C46.

MIDI jde jako u originálu do sériového vstupu a GM zprávy zpracuje firmware sám.
Výstup se převzorkuje na výstupní kmitočet polyfázovým filtrem windowed-sinc.

MAME vede TG100 jako „imperfect sound“: zvuk nemusí přesně odpovídat originálu.

**Potřebuje:** ve složce `tg100/` na SD kartě (`[tg100] rom_path`) dva soubory s
názvy jako v MAME (`tg100/README.txt`):
- `xk731c0.ic4` – firmware, 131 072 B, CRC32 `8fb6139c`;
- `xk992a0.ic6` – vzorky, 2 097 152 B, CRC32 `01dc6954`.

ROM se nepřibalují (autorská práva). Bez nich zůstane engine v menu jako
`Missing TG100 ROMs` (`TG100 ROMs -> tg100/`). Soubor se špatnou velikostí
odmítne s hláškou `Wrong TG100 ROM size`. Soubor se správnou velikostí, ale
jiným CRC zkusí a do logu zapíše varování.

**Preset** = GM program na kanálu 1 (128 názvů GM). Program change z MIDI se
sleduje. Varianty nejsou.

**Knoby / táhla:** K1 modulace, K2 panorama, K3 expression, K4 sustain, K5
dozvuk; K6–K8 nic.
- Na knobech jsou jen CC, které firmware podle testu zpracuje.
- CC 71–74 (filtr, obálka) a CC 93 (chorus) TG100 ignoruje.
- Táhla = hlasitost kanálů 1–8, F9 bicí (kanál 10).

**Displej:** řádek 1 číslo a název programu kanálu 1, řádek 2 `TG100` a počet
znějících hlasů čipu, vpravo úroveň výstupu.

**Nastavení:** `[tg100] gain` (2,0), `rom_path` (`tg100`).

**Výběr enginu SysExem:** `F0 7D 03 08 F7`.

> **Stav (2026-12-11):** ověřeno host testem `tests/tg100`:
> - náběh firmwaru (1,95 s emulovaného času, ~0,25 s na PC) a ticho;
> - A4 = 440 Hz, program change, bicí na kanálu 10;
> - pan s vypnutým dozvukem, 16 hlasů a doznění;
> - zpracování CC a test bez ROM.
>
> Hotová je i kontrola překladu pro aarch64 a Windows build. Zátěž na PC je
> ~110 ms CPU na 1 s zvuku bez not a ~120 ms se 16 notami. **Pi 3 neověřen**
> (viz `TODO_TG100.md`). Engine každých 10 s zapíše zátěž do logu.
> Podrobnosti: `README_TG100.md`.

## 9 · XG (Yamaha DB50XG / MU10 / MU50)

**Co to je:** XG moduly Yamaha z roku 1995 – zvuková karta **DB50XG** (dceřiná
deska pro wavetable konektor) a stolní moduly **MU10** a **MU50**. Všechny mají
stejný zvukový čip **SWP00** (AWM2, 32 hlasů, filtr, dozvuk, chorus a variační
efekt) a stejnou 4MB vlnovou ROM, liší se firmwarem a ovládáním. Emuluje se
**celý stroj** podle MAME (`src/mame/yamaha/ymmu10.cpp`, `ymmu50.cpp`,
`src/devices/sound/swp00.cpp`, BSD-3-Clause): CPU **Hitachi H8/300H** (H83002 na
12 MHz, MU50 H83003 na 10 MHz – Olivier Galibert) s **původním firmwarem**. MIDI
jde jako u originálu do sériového vstupu, XG / GM zprávy a SysEx (XG System On,
GM reset, parametry XG) zpracuje firmware sám. Výstup čipu (44,1 kHz) se
převzorkuje na výstupní kmitočet polyfázovým filtrem windowed-sinc.

**Potřebuje:** ve složce `xg/` na SD kartě (`[xg] rom_path`) firmware aspoň
jednoho modelu a vlnovou ROM (názvy souborů jako v MAME, `xg/README.txt`):

| Model | Firmware (512 KB) | Vlnová ROM (4 MB, obsah stejný) |
|---|---|---|
| DB50XG | `xr253a0.ic7` (CRC32 `6c2a2c49`) | `xq730b0.ic9` + `xq731b0.ic10` |
| MU10 | `xs289a0.ic07` (`6438c5a7`) | `xr709a0.ic11` |
| MU50 | `xr174c0.ic7` (`902520a4`) | `xq057c0.ic18` + `xq058c0.ic19` |

Stačí jedna sada vlnové ROM pro všechny modely. ROM se nepřibalují (autorská
práva). Bez nich zůstane engine v menu jako `Missing XG ROMs` (`XG ROMs -> xg/`).

**Varianta** = model, pro který je na SD firmware (tlačítko 1; přepnutí znamená
nové načtení ROM a náběh firmwaru: DB50XG a MU10 ~0,1 s, **MU50 ~7 s emulovaného
času** – firmware MU50 při startu dlouho čeká). **Preset** = GM program na kanálu
1 (128 názvů GM), program change z MIDI se sleduje.

**Knoby / táhla:** K1 modulace, K2 panorama, K3 dozvuk, K4 chorus, K5 jas, K6
rezonance, K7 náběh, K8 uvolnění (CC GM / XG, zpracuje je firmware); táhla =
hlasitost kanálů 1–8, F9 bicí (kanál 10).

**Displej:** řádek 1 číslo a název programu kanálu 1, řádek 2 model a počet
znějících hlasů čipu, vpravo úroveň výstupu.

**Nastavení:** `[xg] gain` (4,0 – čip je tichý, jedna nota má špičku ~0,03),
`model` (`auto` = první model s ROM, `db50xg`, `mu10`, `mu50`), `rom_path` (`xg`).

**Výběr enginu SysExem:** `F0 7D 03 09 F7`.

> **Stav (2026-12-11):** host test `tests/xg` pro všechny tři modely (náběh
> firmwaru, ticho, XG System On, A4 = 440 Hz ± 1,5 Hz, program change, bicí na
> kanálu 10, pan, 16 hlasů a doznění, test bez ROM), kontrola překladu pro aarch64
> a Windows build. Zátěž na PC ~90 ms CPU na 1 s zvuku bez not, ~135–160 ms se 16
> notami. **Pi 3 neověřen** (viz `TODO_XG.md`). Engine každých 10 s zapíše zátěž
> do logu. Podrobnosti: `README_XG.md`.

---

## 10 · Ensoniq (VFX / VFX-SD / SD-1 / SD-1 32)

**Co to je:** syntezátory Ensoniq z let 1989–1991. Mají vzorkované a
syntetické vlny („Transwave“), 6 vln na program, filtry, obálky a efektový
procesor; 21 hlasů, SD-1 32 má 32. Číslo 39 patří enginu Home Keys.

Emuluje se **celý stroj** podle MAME (`src/mame/ensoniq/esq5505.cpp`,
BSD-3-Clause) s **původním firmwarem**:
- CPU **68000** (Musashi z 86Box, MIT; druhá kopie s přejmenovanými symboly);
- vzorkovací čip **ES5505 OTIS** (Aaron Giles), 29 762 Hz;
- efektový DSP **ES5510 ESP** (Christian Brunschen): dozvuk, chorus, delay;
- **MC68681 DUART**: MIDI, časovač, panel s VFD 2 × 40 znaků.

MIDI jde jako u originálu do sériového vstupu, zpracuje ho firmware. Výstup se
převzorkuje polyfázovým filtrem windowed-sinc. MAME vede všechny modely jako
„imperfect sound“. Disketa a sekvencer modelů SD chybí, NVRAM se neukládá (po
startu jsou v paměti tovární programy).

**Potřebuje:** ROM ve složce `ensoniq/<model>/` na SD kartě (`[ensoniq]
rom_path`), názvy jako v sadách MAME `vfx`, `vfxsd`, `sd1`, `sd132`; seznam je v
`ensoniq/README.txt`. ROM se nepřibalují. Bez nich zůstane engine v menu jako
`Missing Ensoniq ROMs` (`ROMs -> ensoniq/<mod>/`).

**Varianta** = model, jehož ROM jsou na SD. Přepnutí znamená nový náběh firmwaru
(~9 s emulovaného času, na PC 0,25 s, na Pi odhadem 2–3 s), mezitím ticho.

**Preset** = jeden z 60 interních programů `INT0-1` až `INT9-6`. Názvy čte engine
při náběhu z displeje. Program change vybírá program, čísla nad 59 se berou
dokola.

**MIDI:** všechny kanály se přemapují na základní kanál firmwaru 1 (`channel` =
jen jeden kanál). SysEx jde do firmwaru beze změny.

**Knoby / táhla:** K1 mod wheel, K2 breath, K3 foot, K4 sustain; F9 hlasitost.
Zbytek nic.

**Displej:**
- řádek 1: banka, číslo a název programu;
- řádek 2: model a počet znějících hlasů;
- vpravo: úroveň výstupu.

**Nastavení:** `[ensoniq]`:
- `gain` (2,0);
- `channel` (0 = všechny);
- `model` (`auto`, `vfx`, `vfxsd`, `sd1`, `sd132`);
- `effects` (`off`; ESP zhruba ztrojnásobí zátěž);
- `rom_path` (`ensoniq`).

**Výběr enginu SysExem:** `F0 7D 03 0A F7`.

> **Stav (2026-12-15):** ověřeno host testem `tests/ensoniq` u všech 4 modelů:
> - náběh firmwaru, obnova továrních programů, 60 názvů programů;
> - program change vybere správný program (podtržení na VFD);
> - A4 laděná, bez ořezu, s ESP i bez.
>
> Hotové jsou také kontrola překladu pro aarch64 a Windows build. Zátěž na PC je
> bez ESP ~5 % reálného času (SD-1 32 6–20 %), s ESP 13–29 %. Odhad pro Pi 3 je
> bez ESP 35–65 % jádra, s ESP nereálné. **Pi 3 neověřeno** (viz
> `TODO_ENSONIQ.md`). Podrobnosti: `README_ENSONIQ.md`.

## 11 · Home Keys (domácí klávesy Casio GT913 a Yamaha)

**Co to je:** emulace levných domácích kláves Casio z let 1995–2000 s čipem
**GT913** (CPU H8/300 a 24hlasé přehrávání vzorků na jednom čipu) a jejich
původním firmwarem, port z MAME (`casio/ctk551.cpp`, Devin Acker, BSD-3). Jádro
GT913 je **společné s enginem GZ-70SP**. Modely: **CTK-551** (2000), **CTK-601**
(1997), **CTK-630** (1995), **CTK-530** (1995) a **Celviano AP-10** (1995).
Od 2026-12-15 i klávesy **Yamaha bez MIDI**: **PSR-11** (1986, HD6301Y0 + YM3812),
**PSS-170** (1986, HD6301Y0 + YM2413; FM čipy z ymfm) a rodina GEW7 (W65C02 +
12hlasé PCM): **PSR-150** (1992), **PSR-75** (1992), **PSR-110** (1993),
**PSR-180**, **PSR-76**, **PSS-12**, **PSS-6** (1994), **PSR-190** a **PSR-78**
(1996). Noty mačkají klávesy emulované matice (**bez dynamiky**,
jeden zvuk na všech kanálech, polyfonii omezuje firmware), program change mačká
tlačítka hlasů (PSR-11, PSS-12, PSS-6) nebo dvě číslice 00–99 (ostatní, u
PSR-180 / 76 / 190 / 78 po tlačítku Voice). CC a knoby
na Yamaha nefungují.

**Ovládání:** varianta (tlačítko 1) = model, pro který je na SD ROM (přepnutí =
nové načtení ROM a náběh firmwaru). Preset = hlas na MIDI kanálu 1, program change
přepíná hlas (čísla mimo rozsah se zabalí). Klávesy přijímají MIDI na všech
kanálech; `[homekeys] channel` 1–16 propustí jen jeden kanál (hraje jako kanál 1).

**Knoby a táhla:** K1–K6 modulace, panorama, expression, sustain, dozvuk, chorus;
F1–F8 hlasitost kanálů 1–8, F9 hlasitost (CC 7).

**ROM** (názvy jako v MAME, do složky `homekeys/` na SD, viz
`sdcard/homekeys/README.txt`): `msm538002e-t6gs.lsi2` (CTK-551, `66fc34cd`),
`mx23c1610mc-12ca62.lsi3` (CTK-601, `23ae6ab1`), `mx23c1610mc-12ca20.lsi104`
(CTK-630, `69ebc7e5`), `mx23c8100pc-12ca19.lsi102` (CTK-530, `961bff85`),
`mx23c8100mc-12ca17.lsi303` (AP-10, `39caa214`); berou se i starší názvy ze sad
MAME (`ctk551.lsi2`, `ctk601.lsi3`, `ctk630.lsi104`, `ctk530.lsi102`, `ap10.lsi303`).
Yamaha: `yamaha6301y0a72.ic1` (PSR-11, 16 KB, `83937c8a`),
`xc194a0_31y0b61p.ic1` (PSS-170, 16 KB, `b7601a8f`), `xl561a00.ic4` (PSR-150,
512 KB, `ccb11ccf`), `xm041a00.ic2` (PSR-110, `b2db9672`), `xl437a00.ic4`
(PSR-75, `75fba08f`), `xp687a00.ic6` (PSR-180, `df3a568d`), `xp686a00.ic6`
(PSR-76, `0d5299fc`), `xp598a00.ic2` (PSS-12, `7e05f1cb`), `xp733a00.ic2`
(PSS-6, `5a7ad160`), `xr814100.ic6` (PSR-190, `91743a1d`), `xr813100.ic6`
(PSR-78, `cf1b959c`). Bez ROM je engine v menu jako
`No Home Keys ROM`.

**Nastavení:** `[homekeys] gain` (2,0), `channel` (0), `model` (`auto`, `ctk551`,
`ctk601`, `ctk630`, `ctk530`, `ap10`, `psr11`, `pss170`, `psr150`, `psr110`,
`psr75`, `psr180`, `psr76`, `pss12`, `pss6`, `psr190`, `psr78`), `rom_path`
(`homekeys`).

**Výběr enginu SysExem:** `F0 7D 03 0B F7`.

> **Stav (2026-12-15):** host test s ROM: **CTK-551, CTK-601, CTK-530 a AP-10
> hrají z MIDI**, s ROM z MAME 0.290 i CTK-630 (A4 439,65–440,10 Hz, zátěž na PC
> 71–111 ms CPU na 1 s zvuku); hlasy přes MIDI: CTK-551 100 (s názvy), CTK-601
> 128 GM (s názvy), CTK-630 100, CTK-530 64, AP-10 5. Regrese GZ-70SP,
> `tests\infoscreen`, kontrola překladu pro aarch64 a Windows build prošly.
> **Pi 3 neověřeno**. Yamaha: **PSR-11 a všech 9 modelů GEW7 hraje s firmwarem**
> (host test, A4 = 440 Hz, zátěž na PC 30 / 64–89 ms CPU na 1 s zvuku); PSS-170
> jen se syntetickou ROM (ROM nestažena), bicí automat DD-9 vynechán.
> Průzkum dalších rodin (Casio WK-1800, CT-8000) a
> jejich ROM: `README_HOMEKEYS.md`, plán `TODO_HOMEKEYS.md`.

---

## 12 · JV-880 (Mini-JV880) – jen lokální build

**Co to je:** emulace ROMpleru Roland JV-880 (1992) včetně jeho vlastního
firmwaru – emulátor Mini-JV880 (na bázi Nuked-SC55) spouští originální procesor a
zvukový čip z ROM. Hraje tedy přesně jako JV-880: 64 vnitřních patchů, 2 banky
presetů, režim Performance (multitimbrální, 8 částí + bicí), efekty.

**Licence:** emulátor je pod licencí Nuked-SC55 (zákaz prodeje a komerčního
použití), která není slučitelná s GPLv3. Engine se proto překládá jen
v lokálním buildu (`make JV880=1`, výchozí v `docker/build_hammond.sh`), ne na
GitHubu, a **kernel s JV-880 se nesmí dál šířit**.

**Potřebuje:** vlastní ROM Roland ve složce `jv880/` na SD kartě:
`jv880_rom1.bin` (32 KB), `jv880_rom2.bin` (256 KB, **firmware 1.0.0**),
`jv880_waverom1.bin` a `jv880_waverom2.bin` (2× 2 MB). `jv880_nvram.bin` je
volitelný: bez něj engine při prvním startu sám provede Utility → Factory preset
(jako skutečný JV-880) a soubor na SD uloží.

**MIDI:** vše jde nezměněně do emulovaného JV-880 – kanály, program change,
kontrolery a Roland SysEx podle MIDI implementace JV-880. Po startu je v režimu
Performance; na kterých kanálech části hrají, určuje nastavení Performance
(MIDI kanál jednotlivých částí). V testu hraje kanál 1. Změny patchů se ukládají
jen do emulované paměti (do restartu).

**Tlačítka 3/4** (dříve tlačítko 2): tlačítko PATCH/PERFORM předního panelu. **Displej:** zrcadlí
displej JV-880 (zkrácený na šířku OLED).

**Nastavení:** `[jv880] gain` (1,0).

> **Výkon:** emulace je náročná (na PC 0,23 s CPU na 1 s zvuku). Na Pi 3 zatím
> neověřeno – může nestíhat (Mini-JV880 sám rozkládá emulaci na dvě jádra).

## 13 · ePiano (podle mda ePiano)

**Co to je:** elektrické piano **Fender Rhodes** ze vzorků – klasický plugin
mda ePiano (Paul Kellett), převzatý z LV2 portu mda-lv2 (David Robillard,
GPLv3+). Odpovídá enginu EP-1 Korg Kronos (jen Rhodes, ne Wurlitzer). 11 skupin
kláves × 3 vrstvy síly úhozu, zesílení výšek, tremolo / autopan, overdrive.

**Potřebuje:** nic – vzorky (845 KB) jsou v kernelu.

**Programy** (program change 0–7 nebo tlačítka 3/4): 1 Default, 2 Bright,
3 Mellow, 4 Autopan, 5 Tremolo (původní z mda ePiano), 6 Overdrive, 7 Suitcase
(stereo autopan, měkčí), 8 Dyno (tvrdý, jasný, citlivější na úhoz).

**MIDI:** kanál `[epiano] channel` (0 = všechny).

| Zpráva | Funkce |
|---|---|
| program change 0–7 | program (přepnutí vrátí parametry na hodnoty programu) |
| velocity | hlasitost a jedna ze 3 vrstev vzorků (do 48 / do 80 / nad 80) |
| CC 1 | hloubka tremola / autopanu (mod wheel, přepíše program) |
| CC 71 | tvrdost (posun skupin vzorků) |
| CC 74 | zesílení výšek |
| CC 73 / 72 | délka doznívání / uvolnění |
| CC 77 | modulace: pod 64 autopan, nad 64 tremolo |
| CC 76 | rychlost LFO |
| CC 70 | overdrive |
| CC 7 / 11 | hlasitost / expression |
| CC 64 / 66 | sustain (sostenuto se chová jako sustain) |
| pitch bend | ± `pitch_bend_range` půltónů |

**Tlačítka 3/4** (dříve tlačítko 2): další program. **Displej:** číslo a název programu, počet
znějících hlasů a úroveň.

**Nastavení:** `[epiano] gain` (1,0), `channel`, `polyphony` (16, max 32),
`program` (1–8), `pitch_bend_range` (2).

> **Výkon:** nejlehčí engine – na PC 1–5 ms CPU na 1 s zvuku (16 hlasů).

## 14 · Piano (podle mda Piano)

**Co to je:** akustické piano ze vzorků – plugin mda Piano (Paul Kellett),
sourozenec mda ePiano, z LV2 portu mda-lv2 (David Robillard, GPLv3+). 15 skupin
kláves (jedna vrstva vzorků; síla úhozu mění hlasitost, tvrdost – posun skupin
vzorků – a filtr „muffle“), obálky doznívání a uvolnění, natažené (stretch) a
náhodné ladění, stereo simulátor (hřebenový filtr). Zvuk „ROM piano z 90. let“:
tenčí, ale lehký.

**Potřebuje:** nic – vzorky (1,17 MB) jsou v kernelu.

**Programy** (program change 0–9 nebo tlačítka 3/4): 1 MDA Piano, 2 Plain Piano,
3 Compressed Piano, 4 Dance Piano, 5 Concert Piano, 6 Dark Piano, 7 School Piano,
8 Broken Piano (původních 8 z mda Piano), 9 Bright Piano, 10 Wide Grand (navíc).

**MIDI:** kanál `[piano] channel` (0 = všechny).

| Zpráva | Funkce |
|---|---|
| program change 0–9 | program (přepnutí vrátí parametry na hodnoty programu) |
| velocity | hlasitost, tvrdost (skupina vzorků) a jas |
| CC 64 | damper (sustain) pedál – opakovaný úhoz stejné klávesy pod pedálem ztlumí předchozí úhoz (hlasy se nehromadí) |
| CC 66 | sostenuto – drží jen klávesy stisknuté v okamžiku sešlápnutí |
| CC 67 | soft pedál (ztlumí nové noty) |
| CC 74 | jas (filtr muffle; 127 = otevřený) |
| CC 71 | tvrdost (posun skupin vzorků) |
| CC 73 / 72 | délka doznívání / uvolnění |
| CC 76 | stereo šířka |
| CC 77 | ladění ±50 centů (64 = 0), i pro znějící noty |
| CC 78 / 94 | natažené / náhodné ladění |
| CC 7 / 11 | hlasitost / expression |
| CC 120 / 121 / 123 | all sound off / reset ovladačů / all notes off (pedály dál drží) |
| pitch bend | ± `pitch_bend_range` půltónů |

Klávesy od D6 (MIDI 94) výš nemají dusítka jako u skutečného piana – doznívají
i po uvolnění klávesy. Vzorky originálu hrají o 2,6–8,7 centu výš; engine je
po skupinách kláves dolaďuje (A4 = 440 Hz, odchylka do 4 centů).

**Tlačítka 3/4** (dříve tlačítko 2): další program. **Displej:** číslo a název programu, počet
znějících hlasů a úroveň.

**Nastavení:** `[piano] gain` (1,0), `channel` (0), `polyphony` (32, max 64),
`program` (1–10), `pitch_bend_range` (2).

> **Výkon:** lehký engine – na PC ~0,45 ms CPU na hlas a 1 s zvuku (64 hlasů
> 21–29 ms, běžná hra 2–4 ms).

## 15 · Aeolus (píšťalové varhany)

**Co to je:** syntetizované píšťalové varhany podle **Aeolus** od Fonse
Adriaensena (GPLv3+). Každý rejstřík je aditivní model píšťaly (až 64
harmonických s náběhem, náhodným rozladěním a nestabilitou), z něhož se při
startu spočítá vlnová tabulka každé píšťaly; k tomu prostorová sekce a dozvuk
Aeolus. Doplňuje Hammond (tónové kolo) o klasické chrámové varhany.

**Potřebuje:** nic – definice rejstříků (`*.ae0` z dat „stops“, GPLv2+) jsou v
kernelu. Tabulky píšťal se počítají při startu ACRSynth (na PC 0,6 s, ~18 MB RAM).

**Varhany:** jeden manuál (C2–C7, MIDI 36–96) a pedál (C2–G4, MIDI 36–67),
ladění A4 = 440 Hz, temperatura z `mt32-pi.cfg` (výchozí rovnoměrná).

| CC | Rejstřík manuálu | CC | Rejstřík manuálu / pedálu |
|---|---|---|---|
| 102 | Principal 8' | 111 | Mixtur V (mixtura) |
| 103 | Rohrflöte 8' | 112 | Cymbel VI (cimbál) |
| 104 | Gemshorn 8' | 113 | Trumpet 8' (trompeta) |
| 105 | Harmonic Flute 8' | 114 | Oboe 8' (hoboj) |
| 106 | Principal 4' | 115 | Krumhorn 8' (krumhorna) |
| 107 | Flute 4' | 116 | pedál: Subbass 16' |
| 108 | Quint 2 2/3' | 117 | pedál: Principal 16' |
| 109 | Octave 2' | 118 | pedál: Octave 8' |
| 110 | Tertia 1 3/5' | 119 | pedál: Trombone 16' (pozoun) |

Hodnota 64–127 rejstřík zapne, 0–63 vypne.

**Registrace** (program change 0–10 nebo tlačítka 3/4; každá zapne rejstříky
manuálu i pedálu a má vyrovnanou hlasitost):

| # | Registrace | Manuál | Pedál |
|---|---|---|---|
| 1 | Principal 8 | Principal 8' | Subbass 16' |
| 2 | Gemshorn 8 | Gemshorn 8' | Subbass 16' |
| 3 | Flutes 8 4 | Rohrflöte 8', Flute 4' | Subbass 16' |
| 4 | Harmonic Flute | Harmonic Flute 8' | Subbass 16' |
| 5 | Principals 8 4 2 | Principal 8', 4', Octave 2' | Subbass 16', Octave 8' |
| 6 | Cornet | Rohrflöte 8', Flute 4', Quint 2 2/3', Octave 2', Tertia 1 3/5' | Subbass 16' |
| 7 | Oboe | Oboe 8', Rohrflöte 8' | Subbass 16' |
| 8 | Krumhorn | Krumhorn 8', Flute 4' | Subbass 16' |
| 9 | Trumpet | Trumpet 8', Rohrflöte 8' | Subbass 16', Octave 8' |
| 10 | Plenum | Principal 8', 4', Quint 2 2/3', Octave 2', Mixtur | Subbass 16', Principal 16', Octave 8' |
| 11 | Full Organ | Plenum + Rohrflöte 8', Cymbel, Trumpet 8' | Plenum + Trombone 16' |

**MIDI:** manuál na kanálu `[aeolus] channel` (0 = všechny), pedál na kanálu
`pedal_channel` (např. MIDI pedálnice), nebo nejnižší klávesy manuálu pod
`split_pedals`. Bez pedálového kanálu a dělení hraje jen manuál.

| Zpráva | Funkce |
|---|---|
| program change 0–10 | registrace |
| CC 102–119 | rejstříky (tabulka nahoře) |
| CC 1 (mod wheel) | tremolo (tremulant) manuálu: 64–127 zapnuto |
| CC 7 | hlasitost |
| CC 11 | žaluzie (swell) – manuál i pedál, zavřená ≈ −15 dB |
| CC 64 | sustain (Aeolus ho nemá, doplněno) |
| CC 90 | spojka manuál → pedál (pedál hraje i rejstříky manuálu): 64–127 zapnuto |
| CC 91 | množství dozvuku (výchozí ≈ 41) |
| CC 120 / 121 / 123 | all sound off / reset ovladačů / all notes off |

Velocity ani pitch bend varhany nemají.

**Tlačítka 3/4** (dříve tlačítko 2): další registrace. **Displej:** číslo a název registrace, počet
zapnutých rejstříků a znějících píšťal (`T` = tremulant) a úroveň.

**Nastavení:** `[aeolus] gain` (1,0), `channel` (0), `pedal_channel` (0 = žádný),
`split_pedals` (0 = vypnuto, např. 48 = nejnižší oktáva 61klávesové klaviatury
hraje pedál), `program` (1–11), `temperament` (0–10: 0 Pythagorean, 1 Meantone
1/4, 2 Werckmeister III, 3 Kirnberger III, 4 Well Tempered, **5 Equally
Tempered**, 6 Vogel/Ahrend, 7 Vallotti, 8 Kellner, 9 Lehman, 10 Pure C/F/G).

> **Výkon:** na PC 13–17 ms CPU na 1 s zvuku (akord 4 not + pedál), plné varhany
> s 10 klávesami, 2 pedály a spojkou (104 píšťal) 28 ms. Polyfonie není omezená:
> každá držená klávesa × zapnutý rejstřík = jedna píšťala. Na Pi 3 zatím neověřeno
> (log ukáže čas výpočtu tabulek „pipe waves in … ms“).

## 16 · Combo (tranzistorové combo varhany)

**Co to je:** vlastní model tranzistorových varhan 60. let. Generuje zvuk tak,
jak ho vyráběly původní obvody, s hodnotami součástek z veřejně popsaných
servisních údajů (modely jsou **přiblížení**, po dodání schémat se zpřesní;
nový model se přidává jen daty, viz `README_COMBO.md`):
- 12 oscilátorů nejvyšší oktávy, ostatní oktávy jsou děliče (flip-flopy) se
  správnou fází, jako pásmově omezené obdélníky (PolyBLEP);
- tvarovací RC/LC filtry spočítané z hodnot součástek (přenos → bilineární
  transformace → bikvady), ověřené analyticky proti analogovému přenosu;
- klíčování skoro okamžité, se zákmity kontaktu (Vox kliká);
- vibrato = kmitočtová modulace hlavních oscilátorů (RC fázový oscilátor);
- předzesilovač s mírnou saturací, jednoduchý **Leslie** a **dozvuk** (vlastní,
  ne ze setBfree).

Polyfonie: **všechny klávesy** (generátory jsou společné). Bez ROM a souborů.

**Varianty (modely):**
1. **Vox Continental**: táhla 16', 8', 4', IV, II, 2' a tónová táhla
   flétna `~` a jazýček `M`, tvarování na kartách generátoru podle Thomas V301H.
2. **Farfisa Compact**: flétny 16'/8'/4' s filtrem po oktávách, hoboj, trumpeta,
   smyčce, piccolo, perkuse a basový manuál (klávesy pod C3).
3. **Ace Tone**: jasnější hlasy (tibie, piccolo, hoboj, roh, violy) a vlastní
   vibrato.
4. **Yamaha YC**: měkká flétna 16'…2' s kvintami, brass a string, perkuse.

Presety jsou registrace aktuálního modelu (9–10 na model, např. „Full Reed“,
„Mellow Flute“). Seznam je v `README_COMBO.md`.

**MIDI:**

| Zpráva | Funkce |
|---|---|
| CC 102–109 | rejstříky F1–F8 modelu |
| CC 76 / 77 | rychlost / hloubka vibrata |
| CC 74 | jas |
| CC 19 | saturace |
| CC 1 | Leslie pomalu / rychle |
| CC 92 | mix Leslie |
| CC 91 | dozvuk |
| CC 94 | ladění ±50 centů |
| CC 80 | perkuse (Farfisa, Yamaha) |
| CC 81 | basový manuál (Farfisa) |
| CC 7, CC 11 | hlasitost, expression |
| pitch bend | ohyb výšky |

**Program change** vybere registraci (dokola, bez hlášky).

**Knoby / táhla:**
- K1–K8: vibrato rychlost / hloubka, jas, saturace, Leslie rychlost / mix,
  dozvuk, ladění;
- F1–F8: rejstříky;
- F9: expression.

**Displej:**
- řádek 1: číslo a název registrace;
- řádek 2: model a počet znějících kláves;
- vpravo: úroveň výstupu.

**Nastavení:** `[combo]`:
- `gain` (1,0);
- `channel` (0 = všechny);
- `model` (1–4);
- `preset`;
- `pitch_bend_range` (2);
- `reverb` (20);
- `leslie` (0).

**Výběr enginu SysExem:** `F0 7D 03 10 F7`.

> **Stav (2026-12-14):** ověřeno host testem `tests/combo`:
> - A4 = 440,000 Hz u všech modelů, oktávy přesně 2 : 1;
> - 48 filtrů: číslicový návrh do 1 dB od analogového přenosu (30 Hz–5 kHz);
> - vibrato 5,8 / 6,5 / 7,0 / 6,0 Hz podle modelu;
> - 61 kláves najednou.
>
> Hotové jsou také:
> - kontrola překladu pro aarch64;
> - Windows build;
> - demo WAVy v `out/combo/`.
>
> Zátěž na PC je 35–53 ms CPU na 1 s zvuku (61 kláves, Leslie a dozvuk).
> **Pi 3 neověřeno** (viz `TODO_COMBO.md`). Podrobnosti: `README_COMBO.md`.

## 17 · Hammond (setBfree)

**Co to je:** model tónových varhan Hammond B-3 s Leslie reproduktorem, perkusí,
vibratem/chorusem a overdrivem (setBfree, nástupce Beatrix).

**Potřebuje:** nic. Volitelně `hammond/default.cfg` (mapování CC, ladění modelu) a
`hammond/default.pgm` (128 registrací pro program change) – obojí je přibalené.

**MIDI kanály:** horní manuál 1, dolní 2, pedál 3 (`[hammond] upper_channel`,
`lower_channel`, `pedal_channel`). Pro hru z jedné klávesnice lze nastavit split
(`split_pedals`, `split_lower` = MIDI číslo noty): pod `split_pedals` hraje pedál,
pod `split_lower` dolní manuál, výš horní.

**MIDI kontrolery** (na kanálu horního manuálu, podle `hammond/default.cfg`):

| CC | Funkce |
|---|---|
| 70–78 | táhla horního manuálu 16′ 5⅓′ 8′ 4′ 2⅔′ 2′ 1⅗′ 1⅓′ 1′ (0 = vytažené naplno, 127 = zasunuté) |
| 102–110 | táhla dolního manuálu (stejné pořadí) |
| 111 / 112 | táhla pedálu 16′ / 8′ |
| 1 | Leslie: 0–42 pomalu, 43–85 stop, 86–127 rychle |
| 64 | Leslie pomalu/rychle (sustain pedál) |
| 80 / 81 / 82 / 83 | perkuse: zapnout, hlasitost, doznívání, harmonická (2./3.) |
| 92 | vibrato/chorus V1 C1 V2 C2 V3 C3 |
| 30 / 31 | vibrato na dolním / horním manuálu |
| 65 / 93 | overdrive zap/vyp, charakter overdrivu |
| 91 | dozvuk |
| 7 / 11 | hlasitost / swell pedál |
| program change | registrace z `default.pgm` (PC 0 = registrace 1) |

**Tlačítka 3/4** (dříve tlačítko 2): zobrazí číslo programu. **Displej:** 9 sloupců táhel horního
manuálu, rychlost Leslie, perkuse a vibrato.

**Nastavení:** `[hammond] gain` (0,5), kanály, split, `config_file`, `program_file`.
Pozn.: s výchozím `gain = 0.5` je Hammond asi o 10 dB tišší než ostatní enginy
(viz ukázka) – zesílení lze zvýšit.

## 18 · Bristol (Minimoog, Prophet-5, OB-X, Juno-60, Odyssey…)

**Co to je:** emulace klasických analogových syntezátorů z projektu **Bristol**
(Nick Copeland, 1996–2012, GPLv3+, https://bristol.sourceforge.net, vydání 0.60.11).
Bristol je linuxový program (JACK/ALSA, X11 GUI „brighton“, vlákna); převzaté je
jen **jádro syntézy** – operátory (oscilátory, filtry Huovilainen / Chamberlin,
obálky, LFO, šum, chorus) a algoritmy jednotlivých nástrojů – a **originální GUI
soubory emulací bez oken**: panel každého nástroje převádí polohy ovladačů a
**paměti** na parametry enginu přesně jako v Bristolu.

**Varianty (tlačítko 1 → varianta) = emulovaný nástroj:**

| Varianta | Originál | Hlasy | Presety |
|---|---|---|---|
| Minimoog | Moog Minimoog Model D | mono (vyšší nota má přednost) | 60 (`Mini 0`–`Mini 99`) |
| Moog Voyager | Moog Voyager Electric Blue (Bristol „Explorer“) | mono | 1 (`Voyager 0`) |
| Prophet-5 | Sequential Circuits Prophet-5 | `voices` (8) | 66 (`Prophet 11`–`Prophet 223`) |
| OB-X | Oberheim OB-X | `voices` (8) | 21 (`OB-X 0`–`OB-X 41`) |
| Juno-60 | Roland Juno-6 / Juno-60 (s chorusem) | `voices` (8) | 9 (`Juno 0`–`Juno 100`) |
| ARP Odyssey | ARP Odyssey | mono | 8 (`Odyssey 1`–`Odyssey 88`) |

**Presety** jsou paměti z distribuce Bristolu (`memory/<nástroj>/`) – bez jmen,
proto `<nástroj> <číslo paměti>`. Některé jsou perkusivní nebo jen šum (OB-X 0, 13–15
nemají v mixu oscilátor); výchozí preset varianty je znějící (Mini 1, OB-X 5,
Juno 1, Odyssey 11). Prázdné paměti (Mini 3, 12) jsou vynechané.

**Hra:** velocity (křivka Bristolu, kvadratická), CC 1 mod wheel (podle nástroje
vibrato / modulace), CC 64 sustain, channel aftertouch, pitch bend ±2 půltóny
(`pitch_bend_range`), program change = preset aktuální varianty. Mono nástroje
hrají s prioritou vyšší noty a novým spuštěním obálek (jako Bristol s jedním
hlasem: `-hnp -retrig -lvel`). Každá nota má malý náhodný
**drift** ladění (`detune`, Bristol „-detune“; 25 = ±2,6 centu, 0 = přesně).
SysEx se ignoruje.

**MIDI CC (absolutně 0–127) = pohyb ovladače panelu:** **74** cutoff, **71**
rezonance, **79** obálka filtru (contour / env amount), **73 / 75 / 72** náběh /
pokles / uvolnění VCA (Minimoog: uvolnění je jen přepínač, CC 72 nic nedělá),
**76** rychlost LFO (Minimoog: ladění oscilátoru 3), **5** glide, **94** ladění
oscilátoru 2 (Juno nemá), 1, 7, 11, 64, 120, 121, 123. Knoby přepíšou hodnotu z
paměti, další program change ji vrátí.

**Displej:** řádek 1 preset (`Prophet 11`), řádek 2 nástroj a znějící hlasy /
polyfonie (`Prophet-5  3/8`), vpravo úroveň výstupu.

**Nastavení:** `[bristol] gain` (1,0), `voices` (1–16, 8; jen Prophet-5, OB-X,
Juno-60), `channel` (0 = všechny), `pitch_bend_range` (2), `detune` (0–1000, 25),
`variant` (`minimoog`, `voyager`, `prophet5`, `obx`, `juno60`, `odyssey`),
`preset` (0 = výchozí preset varianty, jinak pořadí 1–66).

> **Stav (2026-12-10):** host test `tests/bristol` (všech 165 presetů 6 nástrojů
> zní, ladění A4, pitch bend, knoby, přepínání za hry, po startu žádná alokace) a
> Windows build. Zátěž na PC ~4,7 ms CPU na 1 s zvuku na polyfonní hlas, mono
> 7–16 ms (odhad Pi 3 ~5 % jádra na hlas, 8 hlasů ~40 %). **Pi 3 zatím
> neověřeno**; engine každých 10 s hry zapíše zátěž do logu.

## 19 · CZ-101 (Casio CZ-101 / CZ-1000 / CZ-230S)

**Co to je:** syntéza fázovým zkreslením (Phase Distortion) Casio z let 1984–85.
Zvukový čip **NEC/Casio uPD933** je portovaný z MAME (`src/devices/sound/upd933.cpp`,
Devin Acker, BSD-3-Clause) bez rozhraní MAME: 8 hlasů, nativní kmitočet 40 kHz,
8 vln (pila, čtverec, puls, dvojitá sinusovka, „saw-pulse“ a 3 rezonanční s okny),
obálky DCO / DCW / DCA v čipu, ring modulace a šumová modulace mezi hlasy.
Firmware CZ (procesor uPD7810) se **neemuluje a ROM se nepoužívá**: převod tónu na
registry čipu, osmikrokové obálky (sustain, end, uvolnění), vibrato, key follow,
alokaci hlasů a MIDI dělá vlastní vrstva (`src/synth/cz101/cz101core.cpp`). Výstup
čipu se převzorkuje na výstup polyfázovým filtrem windowed-sinc (jako TX81Z).

**Varianty (tlačítko 1) = banky tónů:**

| Varianta | Tóny |
|---|---|
| `CZ built-in` | 16 vlastních tónů (Brass, Strings, E.Piano, Synth Bass, Organ, Bell, Reso Lead, Clav, Sweep Pad, Noise Hit, Harpsichord, Flute, Choir, Sync Lead, Vibes, Pluck Bass) |
| soubory `SD:cz101/*.syx` (podle názvu, max. 32) | až 64 tónů na soubor (libovolný počet zpráv za sebou) |
| `SysEx tones` | tóny přijaté SysExem (na číslo podle `pp`, díry doplní výchozí tón) |

Tovární tóny Casio se nepřibalují (autorská práva); vlastní banky se kopírují do
`cz101/` na SD kartě (`cz101/README.txt`).

**Formát SysEx:** tón CZ-101 / CZ-1000 / CZ-3000 / CZ-5000 `F0 44 00 00 7n 20 pp`
+ 256 nibblů + `F7` (264 B) nebo odpověď na „send“ `F0 44 00 00 7n 30` (263 B);
tón **CZ-1** (`… 7n 21 pp` / `30`, 295–296 B) navíc s názvem 16 znaků a citlivostí
na velocity. Tóny bez názvu dostanou `Tone 01`… (soubor) nebo `SysEx 01`… (SysEx).
Rozložení dat a převodní tabulky (rate, level, vibrato) podle editoru Edisyn
(Sean Luke, Apache-2.0). Kodér zpět do SysExu je jen pro test.

**Hra:** monotimbrálně (jeden tón pro všechny noty, `channel` 0 = všechny kanály).
Tón s výběrem linek **1, 2 nebo 1+1'** hraje 8 not (jeden hlas čipu na notu), tón
**1+2'** 4 noty (dva hlasy na notu, linka 2 s rozladěním). Krade se nejdříve
uvolněná, pak nejstarší nota. Pitch bend (`pitch_bend_range`), **mod wheel** přidá
hloubku vibrata, CC 64 sustain, CC 7 / 11, program change = tón banky. Velocity
CZ-101 neměl: citlivost zapne až knob K8 (CC 70) nebo tón CZ-1.

**MIDI CC (relativně k tónu, 64 = hodnota tónu):** **74** hloubka DCW (jas),
**71** rychlost obálky DCW, **73 / 72** náběh / uvolnění DCA, **94** rozladění
linky 2 (±½ půltónu), **76 / 77** rychlost / hloubka vibrata; **70** citlivost na
velocity (absolutně, 0 = bez); 1, 7, 11, 64, 120, 121, 123.

**Displej:** řádek 1 číslo a název tónu (`01 Brass`), řádek 2 banka a znějící
hlasy čipu (`CZ built-in  3/8`), vpravo úroveň výstupu.

**Nastavení:** `[cz101] gain` (1,0), `channel` (0 = všechny), `bank` (`builtin`
nebo název souboru banky bez `.syx`), `preset` (1–64), `pitch_bend_range` (2).

**Výběr enginu SysExem:** `F0 7D 03 13 F7`.

> **Stav (2026-12-11):** host test `tests/cz101` (SysEx všech formátů vč. CZ-1 a
> zkrácené zprávy, ladění A4 = 440,00 Hz, pitch bend, všech 16 vestavěných tónů
> zní a po uvolnění utichne, polyfonie 8 / 4, kradení, sustain, velocity) a Windows
> build. Zátěž na PC ~13 ms CPU na 1 s zvuku s 8 hlasy, bez not ~8 ms. **Pi 3 ani
> zvuk proti originálu zatím neověřeny**; obálky, vibrato a key follow mimo čip
> jsou odhadem (viz `TODO_CZ101.md`). Engine každých 10 s zapíše zátěž do logu.
> Podrobnosti: `README_CZ101.md`.

---

## 20 · JX10 (virtuální analog podle mda JX10)

**Co to je:** polyfonní virtuální analogový syntezátor – plugin **mda JX10**
(Paul Kellett), převzatý z LV2 portu mda-lv2 (David Robillard, GPLv3+). Náhrada
enginů AL-1 / PolysixEX Korg Kronos v malém: na hlas 2 oscilátory (pila, puls s
PWM, rozladění, druhý v intervalu), šum, rezonanční filtr se svou obálkou,
obálka hlasitosti, LFO (vibrato / PWM / filtr), glide a režimy mono / legato.

**Potřebuje:** nic.

**Programy** (program change 0–51 nebo tlačítka 3/4) – všech 52 originálních:

| # | Program | # | Program | # | Program | # | Program |
|---|---|---|---|---|---|---|---|
| 1 | 5th Sweep Pad | 14 | Gangsta Whine | 27 | Whistler | 40 | Detuned Syn Brass |
| 2 | Echo Pad | 15 | Higher Synth | 28 | Very Soft Pad | 41 | Power PWM |
| 3 | Space Chimes | 16 | 303 Saw Bass | 29 | Pizzicato | 42 | Water Velocity |
| 4 | Solid Backing | 17 | 303 Square Bass | 30 | Synth Strings | 43 | Ghost |
| 5 | Velocity Backing | 18 | Analog Bass | 31 | Synth Strings 2 | 44 | Soft E.Piano |
| 6 | Rubber Backing | 19 | Analog Bass 2 | 32 | Leslie Organ | 45 | Thumb Piano |
| 7 | 808 State Lead | 20 | Low Pulses | 33 | Click Organ | 46 | Steel Drums |
| 8 | Mono Glide | 21 | Sine Infra-Bass | 34 | Hard Organ | 47 | Car Horn |
| 9 | Detuned Techno Lead | 22 | Wobble Bass | 35 | Bass Clarinet | 48 | Helicopter |
| 10 | Hard Lead | 23 | Squelch Bass | 36 | Trumpet | 49 | Arctic Wind |
| 11 | Bubble | 24 | Rubber Bass | 37 | Soft Horn | 50 | Thip |
| 12 | Monosynth | 25 | Soft Pick Bass | 38 | Brass Section | 51 | Synth Tom |
| 13 | Moogcury Lite | 26 | Fretless Bass | 39 | Synth Brass | 52 | Squelchy Frog |

Programy 47–52 jsou zvukové efekty. Mono programy (8, 12–14, 16–19, 21–26 a 36)
hrají jedním hlasem (legato / glide), ostatní polyfonně. Názvy mají v originále
značku autora (`[SA]`, `[ZF]`), displej ji vynechává.

**MIDI:** kanál `[jx10] channel` (0 = všechny).

| Zpráva | Funkce |
|---|---|
| program change 0–51 | program (znějící noty doznějí s původním nastavením, jako v originále) |
| velocity | hlasitost a podle programu i otevření filtru |
| CC 1 | hloubka vibrata / PWM (mod wheel) |
| CC 74 (nebo 2) / CC 3 | filtr otevřít / zavřít (0 = podle programu, jako mda JX10) |
| CC 71 (nebo 16) | přidat rezonanci (0 = podle programu) |
| CC 79 | hloubka obálky filtru |
| CC 5 | rychlost glide |
| CC 73 / 75 / 72 | náběh / pokles / uvolnění obálky hlasitosti |
| CC 76 / 77 | rychlost LFO / vibrato (pod 64 PWM, nad 64 vibrato) |
| CC 7 / 11 | hlasitost (působí i na znějící noty) / expression |
| CC 64 | sustain |
| aftertouch kanálu | modulace filtru LFO |
| pitch bend | ± `pitch_bend_range` půltónů, filtr se posouvá s ním |
| CC 120 / 121 / 123 | all sound off / reset ovladačů / all notes off |

CC 5, 72–77 a 79 mění parametr aktuálního programu; změna programu je vrátí.

**Tlačítka 3/4** (dříve tlačítko 2): další program. **Displej:** číslo a název programu, počet
znějících hlasů a úroveň.

**Nastavení:** `[jx10] gain` (1,0), `channel` (0), `polyphony` (8, max 16),
`program` (1–52), `pitch_bend_range` (2).

> **Výkon:** na PC 1–11 ms CPU na 1 s zvuku (akord 6 not), 8 hlasů ~5 ms. Na Pi 3
> zatím neověřeno.

## 21 · MiniSynth (MiniSynth Pi)

**Co to je:** polyfonní virtuálně analogový syntezátor (VCO s LFO, filtr s obálkou,
VCA s obálkou, dozvuk) z projektu MiniSynth Pi.

**Potřebuje:** patche `patch0.txt` … `patch47.txt` ve složce `minisynth/` (formát
MiniSynth Pi). Přibaleno 6 ukázkových (DIGI-PIANO, CHIPTUNE80, POLY-BRASS,
PIPE-ORGAN, STRNG-MACH, SPACE-PAD), chybějící čísla mají výchozí parametry.
**Vyžaduje `sample_rate = 48000`.**

| Zpráva | Funkce |
|---|---|
| program change 0–47 | patch |
| CC 74 / 71 | cutoff / rezonance filtru |
| CC 94 | rozladění oscilátorů |
| CC 91 | hlasitost dozvuku |
| CC 7 | hlasitost patche |
| CC 64 | sustain |

Změny přes CC platí pro aktivní patch do jeho dalšího výběru (neukládají se).
Pitch bend a mod wheel MiniSynth nemá.

**Tlačítka 3/4** (dříve tlačítko 2): další patch. **Displej:** číslo a název patche, počet hlasů, úroveň.

**Nastavení:** `[minisynth] gain` (0,5), `channel` (0 = všechny), `polyphony` (8 –
každý hlas je na CPU znatelný).

## 22 · OB-Xd (Oberheim OB-X / OB-Xa)

**Co to je:** emulace analogového polysyntezátoru **Oberheim OB-X / OB-Xa** –
DSP pluginu **OB-Xd 2.10** (Filatov Vadim „2DaT“, discoDSP, GPLv3), náhrada
enginu AL-1 Korg Kronos „po oberheimovsku“. Na hlas 2 oscilátory (pila, puls s
PWM, trojúhelník, hard sync, křížová modulace, obálka na výšku), šum, filtr na
hlas – 12 dB multimode (dolní → pásmová → horní propust) nebo 24 dB (4 až 1
pól) – se svou obálkou, obálka hlasitosti, LFO (sinus / čtverec / S&H na výšku,
filtr, PWM), vibrato z mod wheelu, glide, mono a unison. Každý hlas se trochu
liší („slop“: rozladění, filtr, obálky, hlasitost) a má svou polohu ve stereu –
odtud „analogový“ zvuk.

**Potřebuje:** nic.

**Programy** (program change 0–63 nebo tlačítka 3/4) – tovární patche **OB-Xf**
(nástupce OB-Xd od Surge Synth Team, patche CC0) převedené na parametry OB-Xd:

| # | Program | # | Program | # | Program | # | Program |
|---|---|---|---|---|---|---|---|
| 1 | Obright Original | 17 | Pad 3 (Polysynth) | 33 | MelloWow | 49 | Xmod Stack |
| 2 | Obright Stereo | 18 | Pad 7 (Halo) | 34 | Celesta | 50 | Slim Jim |
| 3 | ProphOBe | 19 | Pad 8 (Sweep) | 35 | Mean Lead | 51 | Pizzi |
| 4 | Prophet | 20 | String Machine | 36 | Heverly Bills | 52 | Simple Saw Pluck |
| 5 | J60 Brass | 21 | Soft Strings | 37 | Shadow Sync | 53 | J60 PWM Pluck |
| 6 | J106 Brass | 22 | Fast Strings | 38 | Super-Saw | 54 | Bright Side |
| 7 | Triumpher | 23 | Low Strings | 39 | Street Hawk | 55 | Pacer |
| 8 | French Horn | 24 | Swept Tremolo Strings | 40 | Skreecher | 56 | Rotary Organ |
| 9 | Warmth | 25 | It's an OB-X! | 41 | Recorders | 57 | Continental |
| 10 | Rich | 26 | OB Piano | 42 | Halogenic | 58 | Church Organ |
| 11 | Sun Ray | 27 | CP Seventy | 43 | OBX Bass 1 | 59 | Tubular Bells |
| 12 | Pad 1 (New Age) | 28 | E. Piano 2 | 44 | OBX Bass 2 | 60 | Glockenspiel |
| 13 | Dark Future | 29 | JX E. Piano 2 | 45 | '32 Rez Bass | 61 | OBX Jet |
| 14 | Sadness Radio | 30 | OBX Clavinet | 46 | Back To The Future | 62 | Psy Pow 1 |
| 15 | Tremolo | 31 | Harpsichord | 47 | Rolling Bass | 63 | Electrons |
| 16 | Pad 2 (Warm) | 32 | J60 Neon Main | 48 | Diver | 64 | Bubbler |

Skupiny: 1–8 dechy (brass), 9–19 plochy (pady), 20–24 smyčce, 25–34 klávesy,
35–42 sóla (leady), 43–50 basy, 51–55 pizzicato / plucky, 56–58 varhany, 59–60
zvonky, 61–64 efekty. Sóla, některé basy a efekty jsou **unison**: všechny hlasy
hrají jednu klávesu (mono, plný zvuk), Back To The Future je mono s jedním
hlasem. Hlasitost programů je vyrovnaná (akord ~0,65).

Převod z OB-Xf: OB-Xf umí víc než OB-Xd (druhé LFO, ring modulace, filtr
Xpander, unison po skupinách hlasů, tvar náběhu obálek, barva šumu…). Vybrané
patche na těchto funkcích nestojí; co OB-Xd nemá (tvar náběhu, barva šumu,
unison po skupinách → polyfonně), se vynechá. Seznam a převod jsou v
`tests/obxd/gen_programs.py`.

**MIDI:** kanál `[obxd] channel` (0 = všechny).

| Zpráva | Funkce |
|---|---|
| program change 0–63 | program |
| velocity | podle programu hlasitost a / nebo otevření filtru |
| CC 1 | hloubka vibrata (mod wheel; rychlost je v programu) |
| CC 74 | cutoff filtru |
| CC 71 | rezonance |
| CC 79 | hloubka obálky filtru |
| CC 5 | glide (portamento) |
| CC 73 / 75 / 72 | náběh / pokles / uvolnění obálky hlasitosti |
| CC 76 / 78 | rychlost / hloubka LFO (na výšku a filtr podle programu) |
| CC 94 | rozladění oscilátoru 2 |
| CC 7 / 11 | hlasitost / expression (působí i na znějící noty) |
| CC 64 | sustain |
| pitch bend | ± `pitch_bend_range` půltónů (u některých programů jen oscilátor 2) |
| CC 120 / 121 / 123 | all sound off / reset ovladačů / all notes off |

CC 5, 71–79 a 94 mění parametr aktuálního programu; změna programu je vrátí.
Když dojdou hlasy, programy „as played“ (většina) kradou nejstarší notu, ostatní
dávají přednost nejnižší (jako OB-X) a vyšší noty čekají, až se hlas uvolní.

**Tlačítka 3/4** (dříve tlačítko 2): další program. **Displej:** číslo a název programu, „OB-Xd
držené / dostupné hlasy“ a úroveň.

**Nastavení:** `[obxd] gain` (1,0), `channel` (0), `polyphony` (6, max 8),
`program` (1–64), `pitch_bend_range` (2).

> **Výkon:** OB-Xd je nejnáročnější engine. Na PC (i5-3570) ~8 ms CPU na hlas a
> 1 s zvuku: 6 hlasů 40–55 ms, 8 hlasů 55–80 ms (podle programu, měření v Dockeru
> kolísá). Na Pi 3 odhad 7–10× víc, tj. 6 hlasů ~30–50 % jednoho jádra – proto
> výchozí polyfonie 6. Neověřeno; engine při hře každých 10 s zapíše zátěž do
> logu („Render load …“). Rychlé aproximace tan / exp / atan v enginu ušetří
> ~15 % instrukcí (na PC), výstup se liší o −66 dB.

## 23 · Open303 (TB-303)

**Co to je:** emulace basového syntezátoru Roland TB-303 (acid). Jednohlasý:
**překrývající se noty (legato) dělají slide**, **velocity 100 a víc hraje accent**.

**Potřebuje:** nic. 6 vestavěných presetů: Classic, Acid Squelch, Square Bass,
Soft Saw, Resonant Pluck, Band Pass.

| Zpráva | Funkce |
|---|---|
| program change 0–5 | preset |
| CC 74 | cutoff filtru (314–2394 Hz) |
| CC 71 | rezonance |
| CC 1 nebo 12 | envelope mod (jak moc obálka otvírá filtr) |
| CC 75 | decay obálky filtru (200–2000 ms) |
| CC 16 | síla accentu |
| CC 70 | tvar vlny: pila (0) → čtverec (127) |
| CC 5 | délka slidu (10–500 ms) |
| CC 7 / 11 | hlasitost / expression |
| CC 64 | sustain (drží noty, i slide mezi nimi) |
| pitch bend | ± `pitch_bend_range` |

**Tlačítka 3/4** (dříve tlačítko 2): další preset. **Displej:** preset, cutoff, rezonance, úroveň.

**Nastavení:** `[open303] gain` (1,0), `channel` (0), `pitch_bend_range` (2).

## 24 · Vector (Prophet VS / Wavestation)

**Co to je:** vektorová syntéza ve stylu **Sequential Prophet VS** (1986) a **Korg
Wavestation** – vlastní kód bez ROM (otevřená emulace těchto nástrojů neexistuje).
Každý hlas má **4 oscilátory A–D** s jednocyklovými vlnami a mísí je podle polohy
**X/Y** v „diamantu“ VS: **A vlevo, B nahoře, C vpravo, D dole**, ve středu všechny
čtyři stejně. Poloha se skládá z **obálky vektoru** presetu, joysticku (knoby X/Y),
mod wheelu (posun k C), aftertouche (posun k B) a LFO (krouží kolem středu). Pak
4pólová rezonanční dolní propust s obálkou (jako VS), VCA s ADSR a stereo chorus.

**Vlny (32, vlastní):** Sine, Triangle, Saw, Square, Pulse 25/10, Organ 1/2,
Clarinet, Vox A/E/I/O/U (formanty), Glass 1/2, Bell, Digital 1/2, Metal, Brass,
Strings, Reed, Clav, Bass, Saw octave, Quint, Comb, Air, Pad, Spectral, Grit.
Generují se aditivně při startu (~30 ms) jako tabulky s **mipmapami po oktávách** –
bez aliasingu i v nejvyšších polohách.

**Obálka vektoru:** body 0–4 s časy přechodu. Po stisku jde poloha z bodu 0 přes 1
a 2 do 3, při držení se může **opakovat smyčka** (od bodu 1 nebo 0 do 3, skokem nebo
tam a zpět), po puštění jde do **bodu 4**. Knob *vector rate* zrychlí / zpomalí
celou obálku i řady vln (¼× až 4×).

**Varianty (tlačítko 1 → varianta) = režim:**

| Varianta | Presety |
|---|---|
| Vector VS | VS Pad, Glass Choir, Evolution, Vox Sweep, Digital Bell, VS Bass, Brass Vector, Strings Vector, Spin Pad (LFO krouží), Organ Morph, Glass Harp, Metal Drift, Pluck Vector, Air Voices |
| Wave sequence | oscilátory A a C hrají **řady vln** ve stylu Wavestation (krok = vlna, transpozice, délka a crossfade, smyčka): Glass Steps, Vowel Morph, Digi Arp, Organ Pulse, Bass Seq, Spectral Drift, Gamelan, Pulse Rhythm |

**Hra:** 8 hlasů (`voices`, kradení: stejná nota, volný, nejstarší uvolněný,
nejstarší), velocity = hlasitost a hloubka obálky filtru (podle presetu), CC 64
sustain, pitch bend ±2 půltóny (`pitch_bend_range`), channel aftertouch = osa Y,
program change = preset aktuálního režimu. SysEx se ignoruje.

**MIDI CC (absolutně 0–127):** **16** joystick X, **17** joystick Y (64 = střed,
přičte se k obálce vektoru), **18** rychlost obálky vektoru a řad vln (64 = jak v
presetu), **74** cutoff, **71** rezonance, **73** náběh, **75** pokles (VCA i
filtr), **72** uvolnění, **76** rychlost LFO (0,05–20 Hz), **79** obálka filtru
(0–8 oktáv), **19** LFO na vektor (kruh), **77** vibrato (0–50 centů), **93**
chorus, 1 mod wheel (X), 7, 11, 64, 120, 121, 123. Knoby přepíšou hodnoty presetu,
program change je vrátí.

**Displej:** řádek 1 název presetu, řádek 2 režim (`VS` / `WaveSeq`) a poloha
vektoru naposledy zahrané noty (`X+0 Y-9`, −9 až +9), vpravo úroveň výstupu.

**Nastavení:** `[vector] gain` (1,0), `voices` (1–8, 8), `channel` (0 = všechny),
`pitch_bend_range` (2), `mode` (`vs` / `wavesequence`), `preset` (po startu, 1–14
resp. 1–8).

> **Stav (2026-12-10):** host test `tests/vector` (ladění, mipmapy bez aliasu,
> vektor X/Y, obálka vektoru a smyčka, mod wheel, aftertouch, LFO, řady vln, všech
> 22 presetů, velocity, sustain, kradení hlasů) a selftest Windows verze. Zátěž
> na PC ~15–24 ms CPU na 1 s zvuku s 8 znějícími hlasy (odhad Pi 3 10–25 % jádra).
> **Pi 3 zatím neověřeno**; engine každých 10 s hry zapíše zátěž do logu.

## 25 · DX7 (Synth_Dexed)

**Co to je:** 6operátorová FM syntéza kompatibilní s Yamaha DX7 (jádro Dexed,
stejné jako v MiniDexed). Elektrická piana, zvony, basy, žestě…

**Potřebuje:** volitelně banky DX7 – soubory `.syx` (32 hlasů, přesně 4104 B) ve
složce `dexed/`, řazené podle názvu. Bez bank hraje vestavěné FM piano.
`tools/install_banks.py` nainstaluje 41 bank (1 312 hlasů): tovární cartridge
Yamaha DX7 ROM1A–ROM4B (`DX7_ROM…`) a banky přibalené k Dexedu (`Dexed_01`,
`SynprezFM_01`–`32`). Zdroje a licence: `archive/banks/dexed/README.md`.

**MIDI:** kanál `[dexed] channel` (0 = všechny).

| Zpráva | Funkce |
|---|---|
| program change 0–31 | hlas v aktuální bance (32–127 = hlasy dalších tří bank) |
| CC 0 / 32 | bank select (MSB × 128 + LSB) |
| CC 1 / 2 / 4 | mod wheel / breath / foot controller (modulace podle hlasu) |
| aftertouch (kanálový) | modulace podle hlasu |
| pitch bend | ± `pitch_bend_range` půltónů |
| CC 5 / 65 | délka / zapnutí portamenta |
| CC 64 / 66 | sustain / sostenuto |
| CC 74 / 71 | cutoff / rezonance výstupního filtru |
| CC 7 / 11 | hlasitost / expression |
| SysEx Yamaha | změna parametru, hlas (163 B), banka 32 hlasů (4104 B) – banka se stane bankou „SysEx“ |

**Tlačítka 3/4** (dříve tlačítko 2): další banka. **Displej:** číslo a název hlasu, název banky, úroveň.

**Nastavení:** `[dexed] gain` (0,5), `channel`, `polyphony` (16), `engine`
(0 moderní MSFA, 1 Mark I, 2 OPL), `pitch_bend_range` (2).

## 26 · FM Chips (FM čipy Yamaha)

**Co to je:** FM syntezátorové čipy Yamaha z konzolí, herních automatů a japonských
počítačů hrané z MIDI. Čipy emuluje knihovna **ymfm** (Aaron Giles, BSD-3; stejná
kopie `external/ymfm` jako u OPL3, IMFC a OPL4), obal čipu vychází z `ChipFm`
z projektu ACRComp. Nad registry je MIDI vrstva (`src/synth/fmchips/`): noty se
rozdělují na FM kanály čipu, každý MIDI kanál má vlastní nástroj, velocity a
hlasitost řídí úroveň nosičů (total level), knoby mění parametry FM nástroje.
Obálky, LFO a modulace počítá čip – zvuk je tedy zvuk čipu. Výjimka: **YMF271**
ymfm nemá, je to port FM části z **MAME** (`src/synth/fmchips/ymf271.cpp`, superctr,
BSD-3) bez frameworku MAME.

**Varianty (tlačítko 1 → varianta) = čip:**

| Varianta | Kde byl | Takt | Kanály | Bicí (kanál 10) |
|---|---|---|---|---|
| YM2612 | Sega Mega Drive / Genesis (OPN2) | 7,67 MHz | 6 FM (4op), stereo | FM bicí na FM kanálech |
| YM3438 | Mega Drive 2, CMOS OPN2 (čistší DAC) | 7,67 MHz | 6 FM, stereo | FM bicí |
| YM2151 | arkády (Capcom, Sega, Konami…), Sharp X68000 (OPM) | 3,58 MHz | 8 FM (4op), stereo | FM bicí |
| YM2413 | MSX-MUSIC, Sega Master System FM (OPLL) | 3,58 MHz | 6 FM (2op, ROM nástroje) | **rytmus čipu** (5 bicích) |
| YM2203 | NEC PC-88 (OPN) | 3,99 MHz | 3 FM + 3 SSG (obdélník) | kopák a tomy FM, snare, hi-hat a činely **šum SSG** |
| YM2608 | NEC PC-98, PC-9801-86 (OPNA) | 7,99 MHz | 6 FM + 3 SSG, stereo | s ROM **rytmus čipu** (6 bicích ADPCM-A), bez ROM jako YM2203 |
| Y8950 | MSX-AUDIO (OPL + ADPCM) | 3,58 MHz | 6 FM (2op) | **rytmus čipu** (5 bicích) |
| YM2610 | SNK Neo Geo (OPNB) | 8 MHz | 4 FM + 3 SSG, stereo | s vlastní sadou nebo ROM rytmu YM2608 **ADPCM-A** (6 bicích), jinak jako YM2203 |
| YM3526 | první OPL: arkády (Bubble Bobble, Terra Cresta), C64 Sound Expander | 3,58 MHz | 6 FM (2op, jen sinus) | **rytmus čipu** (5 bicích) |
| YMF271 | OPX: arkády Seibu SPI (Raiden Fighters), Jaleco, Seta (1994–) | 16,93 MHz (44,1 kHz) | 12 FM (4op, 8 vln), stereo | FM bicí |

OPL2 / OPL3 hraje engine OPL3, YMF278B (OPL4) engine OPL4. Y8950 nemá vzorky
ADPCM (bez RAM s daty).

**YM3526 proti OPL2:** YM3526 (OPL) je předchůdce YM3812 (OPL2) a nemá výběr
vlny operátoru (registry 0xE0–0xF5 a povolení bitem 5 registru 0x01): všechny operátory hrají
sinus. Banky OPL2 (GENMIDI apod. v enginu OPL3) vlny používají, proto je FM
Chips nepoužívá – YM3526 hraje stejné vlastní 2op nástroje jako Y8950 (napsané jen
se sinusem) a stejný rytmus čipu (5 bicích, kanály 7–9). Od Y8950 se liší jen
tím, že nemá ADPCM a vstupy/výstupy (v enginu se nepoužívají), zvuk je tedy
stejný; varianta je pro úplnost řady OPL.

**YMF271 (OPX):** 48 slotů ve 12 skupinách po 4; skupina hraje 4op, 2× 2op, 3op + PCM
nebo 4× PCM. Engine používá všech 12 skupin ve **4op** (12 hlasů). 16 algoritmů 4op
(z toho 4 se smyčkou zpětné vazby S3 → S1), každý operátor má vlastní **vlnový tvar**
(sinus, ±sin², |sin|, půlsinus, sin 2ωt a |sin 2ωt| v první půlce periody, lineární /
DC), vlastní **hloubku modulace** (π … 128π), LFO (pila / obdélník / trojúhelník, PMS,
AMS) a **akumulátor** (výstup slotu se sčítá a saturuje – „zkreslený“ obdélník). Čip
počítá 44,1 kHz, výstup se lineárně interpoluje na 48 kHz. Osmý tvar (externí PCM
z wave ROM) a celá PCM část, časovače a externí paměť jsou z portu vyříznuté – bez
ROM, vlna 7 mlčí. Výstup DO1 (L/P); úrovně L/P mají 14 kroků, panorama CC 10 je
proto plynulá. Bicí kanálu 10 jsou FM (4op bicí ostatních čipů převedené na OPX).

**YM2610 (Neo Geo):** čip OPNB má jen 4 FM kanály ze šesti OPNA (kanály 1, 2, 4,
5), 3 SSG a vzorky ADPCM-A (6 kanálů) a ADPCM-B (1 kanál) z ROM na desce hry.
ROM her nemají pevné rozložení bicích, engine je proto nepoužívá; bicí ADPCM-A
na kanálu 10 bere (v tomto pořadí):
1. vlastní sadu **`fmchips/ym2610_adpcma.bin`** – 6 vzorků v pořadí BD, SD, TOP,
   HH, TOM, RIM (mapování GM jako u rytmu YM2608 níže), vyrobenou z WAV nástrojem
   `tests/fmchips/wav2adpcma.py` (převzorkuje na 18 518 Hz, normalizuje,
   zakóduje do ADPCM-A; nejvýš 1 MB);
2. jinak **ROM rytmu YM2608** `fmchips/ym2608_adpcm_rom.bin` (viz níže), převedenou
   při startu (TOM a RIM hraje YM2608 poloviční rychlostí – převzorkují se 2×);
3. jinak FM + šum SSG jako YM2203 (s jen 4 FM kanály pro melodii i kopák a tomy).

ADPCM-B se nepoužívá (melodický vzorek – viz TODO). Hlasitost a panorama bicích
jako u YM2608.

**Rytmus YM2608 (volitelná ROM):** YM2608 má vnitřní ROM se 6 bicími ADPCM-A
(bass drum, snare, top cymbal, hi-hat, tom, rim shot); ymfm ji neobsahuje a ROM
není volně šiřitelná. Když ji uživatel nahraje na SD kartu do
**`fmchips/ym2608_adpcm_rom.bin`** (ve Windows vedle `ACRSynth.exe` do
`fmchips\`; přesně 8192 B, stejný soubor jako v 86Boxu
`roms/sound/yamaha/ym2608_adpcm_rom.bin` a v MAME, CRC32 `23C9E0D8`), hraje
varianta YM2608 kanál 10 vlastním rytmem čipu (kanály FM a SSG zůstanou volné pro
melodii). Bez ROM (nebo s jinou velikostí) jsou bicí YM2608 jako u YM2203 (FM +
šum SSG) a nic jiného se nemění; jiný dump se stejnou velikostí se použije a
log ohlásí neznámé CRC32. Klíč v `mt32-pi.cfg` není. Mapování GM not na 6
nástrojů čipu: 35/36 → BD; 38/39/40 → SD; 37 a 56 (kravský zvon) → RIM; 41, 43,
45, 47, 48, 50 → TOM (čip má jednu výšku tomu, všechny tomy znějí stejně); 42, 44,
46 a 54 (tamburína) → HH (jeden vzorek, otevřený hi-hat zní jako zavřený); 49,
51, 52, 53, 55, 57, 59 → TOP (činel). Velocity, CC 7 a CC 11 řídí hlasitost
nástroje (32 kroků po 0,75 dB), CC 10 panorama (vlevo / oba / vpravo).

**Presety (nástroje):**

| Čipy | Presety |
|---|---|
| YM2612, YM3438, YM2151, YM2203, YM2608, YM2610 (4op) | MD Bass, Slap Bass, Synth Bass, Brass, E.Piano, Strings, Saw Lead, Pulse Lead, Organ, Bell, Marimba, Guitar, Soft Pad, FM Drums |
| YM2203, YM2608, YM2610 navíc | SSG Square (obdélník SSG s obálkou), SSG Blip (krátký obdélník o oktávu výš) – hrají na 3 kanálech SSG |
| YM2413 | 15 vestavěných nástrojů čipu: Violin, Guitar, Piano, Flute, Clarinet, Oboe, Trumpet, Organ, Horn, Synthesizer, Harpsichord, Vibraphone, Synth Bass, Acoustic Bass, E.Guitar + FM Drums |
| Y8950, YM3526 (2op) | Piano, E.Piano, Organ, Bass, Synth Bass, Brass, Strings, Flute, Clarinet, Square Lead, Bell, Vibraphone, Guitar, FM Drums |
| YMF271 (4op OPX) | OPX Bass, Fuzz Bass (akumulátor), Synth Bass (sin²), Brass (|sin|, vibrato LFO), E.Piano, Strings (sin², vibrato), Saw Lead, Pulse Lead (půlsinus), Organ (4 nosiče, různé vlny), Bell, Marimba, Clav (sin 2ωt), Choir Pad (sin², tremolo), FM Drums |

Nástroje jsou napsané pro tento engine (žádná převzatá banka), basy hrají o oktávu
níž, zvony výš. *FM Drums* = celá klávesnice jako sada bicích (jako kanál 10).

**Tlačítka:** varianta = čip, preset = nástroj na **kanálu 1**. Každý MIDI kanál má
vlastní nástroj (program change modulo počet presetů), kanál 10 jsou vždy bicí.
**Displej:** číslo a název nástroje kanálu 1, pod ním čip a počet znějících
kanálů (např. `YM2612 3/6`), vpravo úroveň výstupu.

**Bicí (kanál 10):** 35/36 kopák, 37 obruč, 38/39/40 snare, 41/43 nízký, 45/47
střední a 48/50 vysoký tom, 42/44 zavřený a 46 otevřený hi-hat, 49/52/55/57 crash,
51/53/59 ride, 54 tamburína (hi-hat), 56 kravský zvon (obruč). YM2413, Y8950 a
YM3526 hrají rytmickou sekci čipu (kopák, snare, tom, činel, hi-hat; výška tomů
podle noty), YM2608 s ROM a YM2610 se sadou (nebo ROM YM2608) 6 bicích ADPCM-A
(mapování výše).

**MIDI:** note on/off (velocity → úroveň nosičů), program change, pitch bend ±2
půltóny, CC 1 (vibrato, softwarové ±0,5 půltónu), 7, 10 (panorama vlevo / oba /
vpravo; YM2612, YM3438, YM2151, YM2608, YM2610; YMF271 plynule), 11, 64, 120, 121, 123, system reset a
knoby relativně k nástroji (64 = beze změny): **CC 74** modulační index (TL
modulátorů), **71** feedback, **70** algoritmus (Y8950, YM3526: FM / aditivní; YMF271: 16 algoritmů, krok 8), **73** náběh,
**75** pokles, **72** uvolnění, **76** rychlost vibrata (2,75–11 Hz). YM2413 má jen
ROM nástroje: knoby nepůsobí. SysEx se ignoruje.

**Nastavení:** `[fmchips] gain` (1,0), `chip` (čip po startu: `ym2612`, `ym3438`,
`ym2151`, `ym2413`, `ym2203`, `ym2608`, `y8950`, `ym2610`, `ym3526`, `ymf271`).

> **Stav (2026-12-09):** host test `tests/fmchips` (ladění, bicí, pitch bend,
> velocity, knob CC 74, polyfonie, AllSoundOff) a selftest Windows verze. Zátěž
> na PC 7–28 ms CPU na 1 s zvuku (všechny kanály; nejvíc YM2608, nejméně Y8950).
> **Pi 3 zatím neověřeno**; engine každých 10 s zapíše zátěž do logu.
> **Rytmus YM2608 (2026-12-18):** host test se syntetickou ROM (mapování 6
> nástrojů, velocity, fallback bez ROM) a Windows build; se skutečnou ROM a na
> desce zatím neověřeno (hlasitost rytmu proti FM je nastavená odhadem).
> **YM2610 a YM3526 (2026-12-20):** host test obou variant (ladění, bicí,
> polyfonie, zátěž – YM2610 levnější než YM2608, YM3526 jako Y8950), bicí YM2610
> s vlastní sadou, se syntetickou i skutečnou ROM YM2608 (převedenou) a bez nich;
> skutečná ROM YM2608 prošla i na YM2608 (CRC32 `23C9E0D8`), překlad pro aarch64
> (`check_aarch64.sh`); **na desce a poslechem neověřeno** (build dělá hlavní session).
> **YMF271 (2026-12-23):** host test (vlnové tvary, 16 algoritmů, zpětná vazba,
> hloubka modulace, akumulátor, LFO, ladění A2–A6 ±0,19 %, WAV každého patche, bez
> NaN), překlad pro aarch64. Zátěž na PC 52 ms na 1 s při 12 hlasech (nejdražší čip,
> odhad ~35 % jádra Pi 3); **na desce a poslechem neověřeno**.

## 27 · IMFC (IBM Music Feature Card)

**Co to je:** FM karta IBM Music Feature Card (1987) – zvukový modul her Sierra
(King's Quest IV, Space Quest III …). Jádrem je Yamaha FB-01: čip YM2164 (OPP,
8 hlasů po 4 operátorech) a firmware Z80, který spravuje 8 nástrojů, konfigurace
a banky hlasů. Engine používá C++ port firmwaru od Lorise Chiocca z DOSBox
Staging (GPL-2+, tabulky presetů včetně 240 hlasů jsou v kódu – **žádná ROM**)
a čip YM2164 z ymfm. MIDI jde přímo do interpretu firmwaru jako z MIDI IN karty.

**Potřebuje:** nic.

**Konfigurace** (`[imfc] configuration`): 8 nástrojů karty sdílí 8 hlasů čipu;
konfigurace určuje, kolik not, jaký MIDI kanál, rozsah kláves a hlas má každý
nástroj. V ROM jsou 4: **17 single** (nástroj 1: 8 not na kanálu 1 – výchozí),
**18 mono 8** (nástroje 1–8: po 1 notě na kanálech 1–8, jako hry Sierra),
**19 dual** (dvě vrstvy po 4 notách na kanálu 1, druhá rozladěná),
**20 split** (dvě poloviny po 4 notách, dělení u C4). 1–16 jsou uživatelské
(po zapnutí kopie single; mění je SysEx). Konfiguraci lze přepnout i SysExem
`F0 43 75 00 10 22 nn F7` (`nn` = 0–19).

**Banky a hlasy:** rom1–rom5 po 48 hlasech (rom1: Brass,
Strings, Piano, EOrgan, Flute, Vibes …; rom2 piana a klávesy, rom3 dechy a
smyčce, rom4 syntezátory, basy a perkuse, rom5 varhany, kytary a efekty) a
user 1–2 (RAM, po zapnutí kopie rom1, plní je SysEx).

**Tlačítka:** varianta = banka (rom1 … rom5, user 1, user 2), preset = hlas banky
(48) – obojí pro **nástroj 1** aktivní konfigurace (v dual / split druhý nástroj
hlas nemění; program change na kanálu 1 změní oba). **Displej:** banka:hlas
a název, konfigurace a počet znějících hlasů.

**MIDI** (podle firmwaru karty; kanály určuje konfigurace):

| Zpráva | Funkce |
|---|---|
| program change 0–47 | hlas z banky nástroje |
| velocity | hlasitost (citlivost podle hlasu) |
| pitch bend | rozsah podle hlasu (v single se bere z dat hlasu – např. SineWav 0, Flute 2 půltóny) |
| CC 1 / 2 / 4 | modulační kolo / breath / foot (hloubka LFO podle hlasu) |
| CC 5 / 65 | čas portamenta / portamento zap (127) a vyp (0) |
| CC 7 / 10 | hlasitost / panorama |
| CC 64 / 66 | sustain / sostenuto |
| CC 123 | all notes off |
| CC 126 / 127 | mono / poly |
| aftertouch | podle hlasu |
| SysEx Yamaha `F0 43 75 …` | parametry uzlu a nástrojů, hlasy, konfigurace (formát IMFC / FB-01) |

Odchylky od karty: nic se neposílá zpět (MIDI OUT ani rozhraní PC nejsou),
aktivní snímání (`FE`) se ignoruje, celá banka hlasů SysExem (~6,3 kB) se na
Pi nevejde do bufferu SysEx (4 104 B, jednotlivé hlasy a parametry ano).
Opraven pitch bend (v portu DOSBoxu ohýbal jen o pár centů) a zapnuté časovače
YM, takže funguje portamento (v DOSBoxu chybělo).

**Nastavení:** `[imfc] gain` (1,0), `configuration` (17 = single, 1–20),
`bank` (0 = podle konfigurace, 1–5 rom1–rom5, 6–7 user), `program` (0 = podle
konfigurace, 1–48).

> **Výkon:** lehký engine – čip YM2164 běží na 62,5 kHz (4 MHz / 64), na PC
> ~35–60 ms CPU na 1 s zvuku při 8 hlasech (Docker, kolísá). Úroveň: nejhlasitější
> akord 8 not (v127) ze všech 240 hlasů ~0,8, průměr ~0,37. A4 = 440 Hz (−0,5 centu).

## 28 · OPL3 (ymfm)

**Co to je:** General MIDI na emulovaném čipu Yamaha YMF262 (OPL3) – zvuk karet
AdLib a Sound Blaster z DOSových her a Doomu. 18 dvouoperátorových hlasů.

**Potřebuje:** nic – banka nástrojů DMXOPL3 (licence MIT) je vestavěná. Další
banky DMX GENMIDI (`.op2`, 11 908 B) ve složce `opl3/` se přepínají tlačítky 3/4 (varianta).
`tools/install_banks.py` nainstaluje 13 bank: Doom, Doom1, Heretic, Raptor, Strife
(originální `.op2`) a převedené z formátu WOPL (libADLMIDI) – Apogee, FatMan,
FatManMod, NguyenWohlstand, MSAdLib, DMXOPL3-GS, MasterOfMagic, Monopoly. Vlastní
banky WOPL (OPL3 Bank Editor) převede `tools/wopl2op2.py vstup.wopl výstup.op2`
(4operátorové nástroje se zjednoduší na 2 operátory).

**MIDI:** 16 kanálů, kanál 10 bicí (noty 35–81).

| Zpráva | Funkce |
|---|---|
| program change | nástroj GM |
| pitch bend | ± `pitch_bend_range` (RPN 0 mění rozsah po kanálech) |
| CC 7 / 11 | hlasitost / expression |
| CC 10 | panorama (OPL3 umí jen vlevo / obě / vpravo) |
| CC 64 | sustain |
| CC 100 / 101 / 6 | RPN (rozsah pitch bendu) |
| CC 121 | reset ovladačů |
| SysEx GM / GS reset | vynuluje všechny kanály |

**Tlačítka 3/4** (dříve tlačítko 2): další banka (vestavěná DMXOPL3, pak soubory `opl3/*.op2` podle
názvu; na displeji „OPL <název>“). **Displej:** 16 sloupců úrovně kanálů.

**Varianty (tlačítko 1) = čip × banka** (od 2026-12-18). Stejný GM přehrávač a stejné
banky, jen jiný emulovaný čip pod nimi. Nejdřív všechny banky na OPL3 (pořadí jako dřív),
pak tytéž banky na CQM a nakonec na ESFM; přepnutí čipu zastaví znějící noty, programy
a ovladače kanálů zůstanou.

| Varianty (název na displeji) | Čip | Emulace |
|---|---|---|
| `DMXOPL3`, `<banka>` | Yamaha YMF262 (OPL3) – AdLib, Sound Blaster 16 | ymfm (BSD-3) |
| `CQM DMXOPL3`, `CQM <banka>` | Creative CQM – klon OPL3 v pozdních Sound Blasterech (ViBRA 16XV, AWE64) | Nuked CQM 0.9 beta (LGPL-2.1+, kopie z 86Box) |
| `ESFM DMXOPL3`, `ESFM <banka>` | ESS ESFM v režimu kompatibilním s OPL3 (ES1688, ES1788, ES1868) | ESFMu (LGPL-2.1+, kopie z 86Box) |

Všechny tři čipy běží na 49 716 Hz; CQM a ESFM mají na výstupu +6 dB, aby hrály stejně
hlasitě jako ymfm. Vlastní režim ESFM (4 operátory, banky z ovladačů ESS) se nepoužívá.

> **Výkon (host test, PC x86):** ymfm 23–29 ms, CQM 86–102 ms, ESFM 118–186 ms CPU na
> 1 s zvuku (CQM ~3,5×, ESFM ~5–6× víc než ymfm). Odhad Pi 3 (7–10× PC): ymfm 16–29 %,
> CQM 60–100 %, **ESFM 80–190 % jednoho jádra** – na desce zatím neověřeno, ESFM může
> na Pi 3 trhat.

**Nastavení:** `[opl3] gain` (1,0), `bank_file` (banka po zapnutí),
`pitch_bend_range` (2).

## 29 · TX81Z (Yamaha TX81Z / DX11, FB-01)

**Co to je:** 4-operátorové FM syntezátory Yamaha konce 80. let. Zvukový čip
emuluje knihovna **ymfm** (Aaron Giles, BSD-3, stejná kopie jako engine OPL3 /
FM Chips): **YM2414 (OPZ)** z TX81Z a DX11 – 8 kanálů, 8 vln operátoru (W1–W8),
pevná frekvence operátoru, jemné poměry (FINE), EG shift a „reverb rate“ – a
**YM2164 (OPP)** z FB-01 (funkčně YM2151). Firmware originálů se neemuluje:
převod hlasů na registry, alokaci not a ovladače dělá vlastní MIDI vrstva.
Nativní kmitočet čipu (55,93 kHz OPZ při 3,579545 MHz, 62,5 kHz OPP při 4 MHz)
se převzorkuje na výstup polyfázovým filtrem windowed-sinc (32 odboček, Kaiser).

**Varianty (tlačítko 1) = banky hlasů**, čip podle banky:

| Varianta | Čip | Hlasy |
|---|---|---|
| `TX81Z built-in` | OPZ | 10 vlastních hlasů (E.Piano, Wave Bass, Brass, Strings, Organ, Bell, Clav, Marimba, Sync Lead, Fix Tom) |
| `FB-01 built-in` | OPP | stejné hlasy bez Fix Tom (OPP nemá pevnou frekvenci; vlny se ignorují) |
| soubory `SD:tx81z/*.syx` (podle názvu, max. 32) | TX81Z / DX → OPZ, FB-01 → OPP | 32 (VMEM) / 48 (FB-01) |
| `SysEx bank` / `SysEx voice` | podle zprávy | poslední banka nebo hlas přijatý SysExem |

Tovární banky Yamaha (např. TX81Z ROM) se nepřibalují (autorská práva); vlastní
banky se kopírují do `tx81z/` na SD kartě (`tx81z/README.txt`).

**Banky SysEx:** TX81Z / DX11 / DX21 / DX27 / DX100 32hlasý bulk dump **VMEM**
(`F0 43 0n 04 20 00`, 4104 B, kontrolní součet se ověřuje) – rozšíření TX81Z
(**ACED**: vlna, pevná frekvence a rozsah, FINE, EG shift, reverb) je v bajtech
73–81 každého hlasu, u bank DX21/27/100 nulové = sinus a výchozí hodnoty;
**FB-01** banka 48 hlasů (`F0 43 75 0n 00 00 0m`, 6363 B, nebo forma bez `75`,
6360 B; nibbly). Přes MIDI navíc jeden hlas **VCED** (101 B) s předcházejícím
**ACED** (41 B, „LM  8976AE“) a jeden hlas FB-01 (139 B). Rozložení dat podle
editoru Edisyn (Sean Luke, Apache-2.0).

**Hra:** monotimbrálně (jeden hlas pro všechny noty, `channel` 0 = všechny
kanály), 8 not = 8 kanálů čipu (krade se nejdříve uvolněná, pak nejstarší nota);
velocity podle citlivosti operátorů (KVS), level scaling, transpozice a rozsah
pitch bendu podle hlasu, **mod wheel** přidá hloubku LFO podle hlasu (MW PITCH /
MW AMPLI; FB-01 jen vibrato), CC 64 sustain, CC 7 / 11, program change = hlas
banky. Mono hlasy (příznak MONO) hrají poslední notu, po uvolnění se legato
vrátí na drženou.

**MIDI CC (relativně k hlasu, 64 = hodnota hlasu):** **70** algoritmus (±4),
**71** feedback, **74** úroveň modulátorů (jas), **73 / 75 / 72** náběh / pokles
(D1R i D2R) / uvolnění všech operátorů, **76** rychlost LFO, **77** hloubka LFO
(PMD); 1, 7, 11, 64, 120, 121, 123.

**Displej:** řádek 1 číslo a název hlasu (`01 E.Piano`), řádek 2 banka a znějící
noty (`TX81Z built-in  3/8`), vpravo úroveň výstupu.

**Nastavení:** `[tx81z] gain` (1,0), `channel` (0 = všechny), `bank` (`tx81z`,
`fb01` nebo název souboru banky bez `.syx`), `preset` (1–48).

**Výběr enginu SysExem:** `F0 7D 03 1D F7`.

> **Stav (2026-12-11):** host test `tests/tx81z` (banky VMEM / VCED + ACED / FB-01,
> ladění A4 obou čipů ±0,3 %, pevná frekvence, čistota převzorkování, všechny
> vestavěné hlasy, velocity, pitch bend, knoby, polyfonie, mono) a Windows build.
> Zátěž na PC ~25 ms CPU na 1 s zvuku s 8 notami, bez not ~8–9 ms (čip běží
> pořád; odhad Pi 3 ~25–30 % jádra). **Pi 3 zatím neověřeno**; engine každých 10 s
> zapíše zátěž do logu.

---

## 30 · Chips (8bitové zvukové čipy)

**Co to je:** zvukové čipy 8bitových počítačů a konzolí hrané z MIDI. Emulace čipů
jsou z projektu ACRComp (vlastní kód, `src/synth/chips/Chip*.cpp`), nad registry je
MIDI vrstva jako v chiptune přehrávačích: noty se rozdělují na tónové kanály čipu,
bicí jdou na kanál šumu, čipy bez obálky dostanou softwarovou obálku, vibrato,
arpeggio akordů, echo a pitch bend. Registry se zapisují 240× za sekundu (jen
změněné hodnoty), mezi tím čip počítá sám – zvuk je tedy zvuk čipu, včetně jeho
omezení (rozsah, kroky hlasitosti, sdílený šum).

**Varianty (tlačítko 1 → varianta) = čip:**

| Varianta | Čip a takt | Tónové kanály | Bicí | Poznámky |
|---|---|---|---|---|
| AY-3-8910 | General Instrument, 1,7734 MHz (ZX Spectrum 128) | 3 obdélníky | šum na kanálu C (krade notu) | presety *Buzzer* = obálka čipu jako pila / trojúhelník, jen kanál A (mono), bez dynamiky |
| YM2149 | Yamaha, 2 MHz (Atari ST, MSX) | 3 | jako AY | obálka 32 kroků, jiná tabulka hlasitosti |
| SN76489 | Texas Instruments, 3,58 MHz (ColecoVision, BBC Micro, Sega PSG) | 3 | vlastní kanál šumu | tóny pod A2 (110 Hz) čip neumí – zahrají se o oktávu výš |
| SAA1099 | Philips, 8 MHz (SAM Coupé, Game Blaster) | 6 | šum na kanálu 6 (krade) | **stereo** podle CC 10 |
| POKEY | Atari, 1,79 MHz (Atari 800) | 2 (kanály spojené do 16 bitů) | šum na hlasu 2 (krade) | presety *Poly4 Buzz Bass* / *Poly5 Metal* = zkreslení polynomy čipu |
| NES APU | Ricoh 2A03, 1,79 MHz | 2 pulzy (12,5 / 25 / 50 %) + trojúhelník | šum + vzorek kopáku DMC | trojúhelník (*Triangle Bass*) nemá hlasitost; pulzní presety hrají jen na 2 pulzech |
| Game Boy | DMG, 4,19 MHz | 2 pulzy + kanál vlny | vlastní kanál šumu | hlasitost pulzů a šumu jen obálkou čipu: nastaví se při úderu, CC 7 / 11 během tónu nepůsobí; vlny (*Triangle / Saw / Sine / Organ*) jen na kanálu vlny (mono), 4 kroky hlasitosti |
| Konami SCC | K051649, 1,79 MHz (MSX) | 5 vlnových | náhodná vlna na kanálu 5 (krade) | vlny zapisuje jako SCC+ (každý kanál vlastní vlnu; původní SCC má kanály 4 a 5 se společnou vlnou) |
| HuC6280 | Hudson, 3,58 MHz (PC Engine) | 6 vlnových | šum na kanálu 6 (krade) | **stereo** podle CC 10 |
| NES+VRC6 | NES APU + Konami VRC6 (Castlevania III JP), 1,79 MHz | NES 2 pulzy + trojúhelník, VRC6 2 pulzy (8 šířek) + pila | jako NES | presety *Pulse 6% / 37%* jen na pulzech VRC6, *Saw Lead* jen na pile VRC6 |
| NES+N163 | NES APU + Namco 163, 1,79 MHz | NES 3 + 8 vlnových (16 vzorků, 4 bity) | jako NES | vlny v RAM čipu jako sada presetů (obdélník, pulzy, trojúhelník, pila, sinus, varhany); všech 8 kanálů je zapnuto, čip je obsluhuje po řadě (vyšší kmitočet zápisu, ale bez pískání multiplexu) |
| NES+FDS | NES APU + Famicom Disk System, 1,79 MHz | NES 3 + 1 vlnový (64 vzorků, 6 bitů) | jako NES | vlna s modulátorem: preset *FM Bell* = FM zvon modulátorem čipu; nejvyšší tón ~1 750 Hz |
| NES+MMC5 | NES APU + Nintendo MMC5, 1,79 MHz | NES 3 + 2 pulzy MMC5 | jako NES | pulzy jako NES bez sweepu |
| WonderSwan | Bandai, 3,072 MHz | 4 vlnové (32 vzorků, 4 bity) | šum na kanálu 4 (krade) | **stereo** podle CC 10, tóny pod 47 Hz o oktávu výš |
| Virtual Boy | Nintendo VSU, 5 MHz | 5 vlnových (32 vzorků, 6 bitů) | vlastní kanál šumu | **stereo** podle CC 10, tóny pod 77 Hz o oktávu výš |
| Atari Lynx | Mikey, 1 MHz (posuvné registry s polynomem) | 4 | šum na kanálu 4 (krade) | **stereo** podle CC 10; tón = obdélník z registru, *Poly4 / Poly5* = krátké polynomy (bzučivý / kovový zvuk) |
| MSM5232 | OKI, 2,12 MHz (arkády Taito) | 8 hlasů ve 2 skupinách po 4, každý obdélníkové stopy 16′ / 8′ / 4′ / 2′ | šum čipu na hlasu 8 (krade) | **varhany**: jen presety *MSM*; výška jen po půltónech (vibrato a pitch bend skáčou), hlasitost jen obálkou čipu (bez dynamiky, CC 7 / 11 nepůsobí); registrace a obálka platí pro celou skupinu – jiný preset jen do skupiny bez znějících not |
| X1-010 | Seta, 16 MHz (arkády Seta) | 16 vlnových (128 B, 8 bitů) | náhodná vlna na kanálu 16 (krade) | **stereo** podle CC 10; jen režim vlnové tabulky (PCM potřebuje ROM her), výstup 31,25 kHz |
| ES5503 DOC | Ensoniq, 7,16 MHz (Apple IIGS) | 16 oscilátorů z 32 (vlny 256 B v RAM) | šumová vlna 8 KB na kanálu 16 (krade) | 32 zapnutých oscilátorů jako IIGS → výstup 26,3 kHz; mono |
| RF5C164 | Ricoh (rodina RF5C68), 12,5 MHz (Mega-CD) | 8 kanálů PCM z 64 KB RAM | šumový vzorek na kanálu 8 (krade) | **stereo** podle CC 10; vzorky = smyčky vln 256 vzorků vygenerované při startu, výstup 32,6 kHz |
| K005289 | Konami, 1,79 MHz (Bubble System) | 2 vlnové (32 × 4 bity z PROM) | šumová vlna na kanálu 2 (krade) | PROM s vlastními vlnami (obdélníky, trojúhelník, pila, sinus, varhany, šum) |

„Krade“ = čip nemá samostatný kanál šumu, bicí použijí poslední tónový kanál a
znějící notu na něm ukončí (noty ho dostanou až nakonec).

**Presety (nástroje)** – čip ukáže jen ty, které umí (AY a YM 15, SN76489 10,
SAA1099 12, POKEY 12, NES 15, Game Boy, SCC a HuC6280 16, NES+VRC6 18,
NES+N163 18, NES+FDS 19, NES+MMC5 15, WonderSwan 16, Virtual Boy 14, Atari Lynx 12,
MSM5232 9, X1-010, ES5503 DOC, RF5C164 a K005289 16):

| Preset | Zvuk | Čipy |
|---|---|---|
| Square Lead | obdélník, obálka, zpožděné vibrato | všechny kromě MSM5232 |
| Square Pluck | krátký obdélník bez sustainu | všechny kromě MSM5232 |
| Pulse 25% Lead / Pulse 12.5% Lead | užší pulz (tenčí zvuk) | NES a jeho rozšíření, Game Boy, SCC, HuC6280, WonderSwan, X1-010, ES5503, RF5C164, K005289 (25 % i Virtual Boy) |
| Pulse 6% Lead / Pulse 37% Lead | nejužší / široký pulz VRC6 | NES+VRC6 (pulzy VRC6) |
| Square Bass | obdélník s krátkým poklesem | všechny kromě MSM5232 |
| Echo Lead | nota + zpožděná tišší kopie (180 ms) na volném kanálu | všechny kromě MSM5232 |
| Chord Arp | držené noty akordu se střídají na **jednom** kanálu (60 Hz) | všechny kromě MSM5232 |
| Octave Arp / Major Arp / Minor Arp | jedna nota → rychlé arpeggio oktáva / dur / moll | všechny kromě MSM5232 |
| Laser Zap | sestup o 2 oktávy za 150 ms | všechny kromě MSM5232 |
| Triangle Bass | trojúhelník | NES a jeho rozšíření, Game Boy, SCC, HuC6280, WonderSwan, Virtual Boy, X1-010, ES5503, RF5C164, K005289 |
| Saw Lead / Sine Flute / Organ | vlna pila / sinus s vibratem / varhanní vlna | Game Boy (kanál vlny), SCC, HuC6280, NES+N163, NES+FDS, WonderSwan, X1-010, ES5503, RF5C164, K005289; Virtual Boy bez Organ; NES+VRC6 jen Saw Lead (pila VRC6) |
| FM Bell | FM zvon: modulátor čipu FDS, hloubka klesá s obálkou | NES+FDS |
| Buzzer Bass / Buzzer Tri | obálka AY jako zvukový průběh | AY-3-8910, YM2149 |
| Poly4 Buzz Bass / Poly5 Metal | zkreslení polynomem čipu | POKEY, Atari Lynx |
| HW Pluck / HW Stutter | **hardwarová obálka čipu**: jeden pokles 250 ms / pokles opakovaný po 125 ms | AY a YM (jen kanál A, mono), SAA1099 (kanály 3 a 6), NES a jeho rozšíření (2 pulzy APU) |
| HW Swell | hardwarová obálka AY: náběh 500 ms a držení | AY-3-8910, YM2149 (jen kanál A, mono) |
| MSM Organ / Flute / Full Organ / Brass / Bass | **registrace stop MSM5232** (16′+8′+4′ / 8′ / všechny / 8′+4′+2′ / 16′), drží do puštění klávesy, pak pokles čipu | MSM5232 |
| MSM Strings | 16′+8′, pomalý náběh (64 ms) a dlouhý dozvuk obálky čipu | MSM5232 |
| MSM Harpsichord / MSM Bell | obálka čipu sama doznívá (ARM 0): 8′+4′+2′ za 0,5 s / 4′+2′ za 1 s | MSM5232 |
| Noise Drums | celá klávesnice = sada bicích (jako kanál 10) | všechny |

Ostatní presety mají softwarovou obálku (hlasitost 240× za sekundu do registru
čipu, jako přehrávače her), protože obálky čipů neumí sustain ani uvolnění po
puštění klávesy a u AY je jedna pro celý čip. Presety *HW* nechají hlasitost na
obálce čipu, po puštění klávesy přejdou na softwarové uvolnění. Na AY a NES hrají
plnou hlasitostí (velocity ani CC 7 / 11 se neprojeví), SAA1099 je zesílí
hlasitostí kanálu. SN76489, POKEY, SCC a HuC6280 obálku nemají, Game Boy ji
používá vždy.

**Tlačítka:** varianta = čip, preset = nástroj na **kanálu 1**. Každý MIDI kanál má
vlastní nástroj (program change 0 … počet presetů − 1, vyšší se ignoruje), kanál 10
jsou vždy bicí. **Displej:** číslo a název nástroje kanálu 1, pod ním čip a počet
znějících kanálů (např. `AY-3-8910 2/3`), vpravo úroveň výstupu.

**Bicí (kanál 10):** 35/36 kopák, 38/40 malý buben, 39 tlesknutí, 37 obruč, 42/44/46
hi-hat zavřený / pedál / otevřený, 49/52/55/57 crash, 51/53/59 ride, 41–50 tomy,
ostatní krátký šum. Kopák a tomy = tón klesající výšky, malý buben = krátký tón a
šum. Čipy jen se šumem (SN76489, NES, Game Boy) hrají tón jako hluboký periodický
šum; NES k tomu pustí vzorek kopáku z DMC.

**MIDI:** note on/off (velocity = hlasitost), program change, pitch bend ±2 půltóny,
CC 1 (vibrato), 7, 10 (jen SAA1099, HuC6280, WonderSwan, Virtual Boy, Atari Lynx, X1-010, RF5C164), 11, 64, 120, 121, 123, system reset.
U MSM5232 velocity, CC 7 a CC 11 nepůsobí (čip nemá hlasitost hlasu) a CC 120 čip resetuje.
SysEx se ignoruje. Knoby: CC 1, 10, 11, 64; táhla hlasitost kanálů 1–8 a 10.

**Nastavení:** `[chips] gain` (1,0), `chip` (čip po startu: `ay8910`, `ym2149`,
`sn76489`, `saa1099`, `pokey`, `nes`, `gameboy`, `scc`, `huc6280`, `vrc6`, `n163`,
`fds`, `mmc5`, `wonderswan`, `virtualboy`, `lynx`, `msm5232`, `x1010`, `es5503`, `rf5c164`,
`k005289`).

Rozšiřující čipy Famicomu (VRC6, N163, FDS, MMC5) hrají vždy **spolu s NES APU**:
noty dostanou nejdřív kanály APU, potom kanály rozšíření; bicí jsou jako u NES
(šum + DMC). Nové čipy jsou napsané ručně podle dokumentace (nesdev.org,
ws.nesdev.org), Virtual Boy a Lynx podle známého chování (dokumentaci se nepodařilo
stáhnout) – viz `docs/TODO_CHIPS.md`. Arkádové čipy (MSM5232, X1-010, ES5503, RF5C164,
K005289, 2026-12-23) vycházejí z emulací MAME (MSM5232 port, ostatní přepsané podle
MAME); paměť vln a vzorků plní engine vlastními vlnami, **žádné ROM**.

> **Výkon:** na PC (Docker) 2–9 ms CPU na 1 s zvuku podle čipu (akord 6 not +
> bicí, `tests/chips`; NES APU a rozšíření až ~14 ms při zatíženém PC). Nejdražší je
> MSM5232 (~15 ms, obálky a stopy se počítají 132 000× za sekundu), arkádové vlnové
> čipy ~1,5–2 ms.
> **Pi 3 zatím neověřeno**; engine každých 10 s zapíše zátěž do logu.

---

## 31 · SID (Commodore 64, reSIDfp)

**Co to je:** zvukový čip **SID** počítače Commodore 64 – model **MOS 6581**
(původní, „špinavější“ filtr) nebo **CSG 8580** (C64C, čistší filtr, jiné
kombinované vlny). Čip emuluje **reSIDfp** z knihovny libresidfp 1.3.0 (Dag Lem,
Antti Lankila, Leandro Nini; **GPL-2.0-or-later**) cyklus po cyklu (PAL 985 kHz),
převzorkováno na výstup. Nad registry čipu je vlastní MIDI vrstva, která hraje
jako hudební přehrávač C64: **3 hlasy** (čip má tři oscilátory), každý s vlnou
trojúhelník / pila / puls / šum, obálkou ADSR, synchronizací a kruhovou modulací;
jeden multimode filtr (LP / BP / HP / notch) společný pro hlasy.

**Potřebuje:** nic (žádná ROM). Tabulky filtru obou modelů se počítají při startu
(na PC ~0,5 s, na Pi 3 odhadem několik sekund; log „SID … tables N ms“).

**Tlačítka:** varianta = model čipu (MOS 6581 / CSG 8580, přepne se hned, noty se
utnou), preset = program. **Displej:** číslo a název programu, pod ním „SID 6581“
nebo „SID 8580“ s počtem znějících hlasů (x/3) a úroveň výstupu.

**Programy** (program change 0–8 nebo tlačítka 3/4):

| # | Program | Režim | Co to je |
|---|---|---|---|
| 1 | Pulse Lead | 3 hlasy | puls s PWM (každý hlas s posunutou fází), zpožděné vibrato |
| 2 | Saw Bass | 3 hlasy | pila přes dolní propust s rezonancí, filtr se při každé notě otevře a zavře |
| 3 | Sync Lead | mono | hlas 1 synchronizovaný hlasem 3 (výška = nota, poměr slave 3,0 → 1,3 za 0,8 s) |
| 4 | Ring Bell | mono | trojúhelník kruhově modulovaný hlasem 3 (poměr 2,83) – zvon / kov |
| 5 | Filter Pad | 3 hlasy | puls s pomalou PWM, dolní propust s rezonancí a pomalým LFO, pomalý náběh |
| 6 | Drum Kit | 3 hlasy | bicí podle čísla noty jako GM: 35/36 kopák, 37/38/40 virbl, 39 tlesk, 42/44 zavřený a 46 otevřený hi-hat, 41–50 tomy (výška podle noty), 49–59 činely, ostatní noty krátký „blip“ |
| 7 | Arp Chords | mono | držené noty hraje jeden hlas jako rychlé arpeggio (krok 1 snímek = 20 ms, vzestupně), typický akord C64 |
| 8 | Saw Brass | 3 hlasy | pila, filtr se při náběhu otevře |
| 9 | Tri Flute | 3 hlasy | trojúhelník se zpožděným vibratem |

V režimu **mono** (Sync, Ring, Arp) hraje hlas 1, u Sync a Ring je hlas 3 jen
modulátor (neslyšet). Nová nota při držené předchozí jde legato (bez nového
náběhu obálky). Bicí se hrají po snímcích 50 Hz (šum → pokles výšky jako v hudbě
C64), note off je neovlivní.

**MIDI:** kanál `[sid] channel` (0 = všechny).

| Zpráva | Funkce |
|---|---|
| program change 0–8 | program (vrátí i parametry změněné knoby) |
| velocity | výdrž obálky (sustain) a hloubka otevření filtru při náběhu – SID nemá hlasitost hlasu |
| CC 1 | mod wheel: vibrato (až ±½ půltónu) nebo hloubka PWM, podle programu (Filter Pad a Arp Chords PWM) |
| CC 74 / 71 | cutoff (11 bitů) / rezonance (0–15) |
| CC 70 | šířka pulzu |
| CC 80 | typ filtru: vypnutý / LP / BP / HP / notch (pět pásem 0–127) |
| CC 73 / 75 / 79 / 72 | náběh / pokles / výdrž / uvolnění (ADSR 0–15, platí i pro znějící hlasy; Drum Kit má obálky bicích) |
| CC 76 | rychlost LFO (vibrato, PWM, filtr) ¼× až 4× |
| CC 77 | hloubka PWM |
| CC 78 | rychlost arpeggia (127 = každý snímek, 0 = 8 snímků) |
| CC 7 / 11 | hlasitost / expression (digitálně za čipem) |
| CC 64 | sustain |
| pitch bend | ± `pitch_bend_range` půltónů |
| CC 120 / 121 / 123 | all sound off / reset ovladačů / all notes off |

> **Pozn. „ADSR bug“:** skutečný SID (a reSIDfp věrně) někdy začne notu až o
> ~33 ms později, když se obálka přepne na rychlejší rychlost, než měla. Hudba C64
> to řeší „hard restartem“ předem. Engine proto hlasu po doznění nastaví ADSR 0000
> a vypne oscilátor; takový **připravený hlas** nabíhá hned (test ≤ 0,2 ms). Hlasy
> se přidělují nejdřív připravené. Zpoždění může nastat jen u hlasu, který ještě
> doznívá (rychlé opakování not, ukradený hlas).

**Nastavení:** `[sid] gain` (1,0), `channel` (0), `model` (`6581` / `8580`),
`program` (1–9), `pitch_bend_range` (2).

> **Výkon:** čip se taktuje pořád (985 tis. cyklů/s i v tichu). Na PC (Docker,
> i5-3570) 6581 ~85 ms, 8580 ~65 ms CPU na 1 s – **nejnáročnější z „malých“ enginů**;
> na Pi 3 odhadem 45–70 % jednoho jádra, proto **jen jeden čip** (varianta 2× SID
> není). Převzorkování lineární (DECIMATE), sinc (RESAMPLE) by stál o ~30 ms
> víc. **Pi 3 zatím neověřeno**; engine každých 10 s zapíše zátěž do logu.

---

## 32 · Faust (fyzikální modely nástrojů)

**Co to je:** nástroje jako **fyzikální modely** – vlnovody strun a trubic, modální
rezonátory – napsané v jazyce **Faust** (GRAME, Lyon / CCRMA, Stanford). Modely
pocházejí z knihovny `physmodels.lib` (Romain Michon); pro hrací strojek a paličkové
nástroje je vlastní modální model. Zdrojové `.dsp` (`src/synth/faust/dsp/`) se
kompilátorem Faust **předem přeloží do C++** (`tests/faust/generate.sh`) a ten je
součástí kernelu – v kernelu žádný kompilátor Faustu není. Vše je bez ROM a souborů.

**Varianty (tlačítko 1 → varianta) = nástroj, presety = sady parametrů:**

| Varianta | Model | Presety | Hlasy |
|---|---|---|---|
| Strings | smyčcem buzená struna (`pm.violinModel`) s delším vlnovodem (do 38 Hz) | Violin solo, Viola, Cello, Double bass, Fiddle, String ensemble | mono / legato, ensemble 6 |
| Flute | `pm.fluteModel` + vlastní dmychadlo (šum dechu) | Flute, Flute breathy, Piccolo, Flute mellow, Pan flute | mono / legato |
| Clarinet | `pm.clarinetModel` (plátek, ozvučník) | Clarinet, Bass clarinet, Soft reed, Hard reed | mono / legato |
| Brass | `pm.brassModel` (rty, dusítko) | Trumpet, Muted trumpet, Trombone, French horn | mono / legato |
| Bells | modální model anglického kostelního zvonu (`englishBell`, 50 módů z MKP modelu) laděný na hranou notu | Church bell, Carillon, Handbells, Soft bell | 6 |
| Music box & mallets | vlastní modální model (6 módů, rezonanční trubice, „hřebínek“, tremolo) | Music box, Music box soft, Celesta, Kalimba, Marimba, Vibraphone, Xylophone, Glockenspiel, Tubular bells | 8 |
| Guitar & harp | vlnovodové kytary (`pm.nylonGuitarModel`, `pm.guitarModel`), struna Karplus-Strong (`pm.ks`) | Nylon guitar, Steel guitar, Harp, Koto, Banjo | 6 (kytary), 8 |

**Proč tyto nástroje:** smyčce, dechy a žestě jsou to, co jiné enginy ACRSynth
(samply, FM) hrají nejhůř – fyzikální model reaguje na tlak smyčce / dechu a hraje
legato. Zvony a hrací strojek / paličky jsou levné modální modely s přesným laděním.
Kytary jsou v `physmodels.lib` vyladěné do centu. Vynechány: `pm.marimbaModel`
(v knihovně označený jako nedokončený – nahrazen vlastním modálním modelem),
`djembe`, `elecGuitar` a hlasové modely (`vocal*`).

**Hra:** smyčce, flétna, klarinet a žestě hrají **mono / legato** (nová nota přes
drženou jen změní výšku s klouzáním ~20 ms, po puštění se vrátí na drženou); ostatní
polyfonně (`voices`, kradení: stejná nota, volný, nejstarší uvolněný, nejstarší).
Velocity = rychlost smyčce / síla úderu / drnknutí (flétna: hlasitost), CC 64
sustain, pitch bend ±2 (`pitch_bend_range`), **channel aftertouch přidává tlak**
smyčce / dechu, program change = preset nástroje. Společný stereo **dozvuk**
(freeverb), polyfonní nástroje jsou rozložené ve stereu podle výšky. SysEx se
ignoruje.

**MIDI CC (absolutně 0–127, preset nastaví výchozí hodnoty, program change je
vrátí):** **2** tlak (smyčec, dech; hrací strojek: cvaknutí hřebínku), **16** místo
(smyčec od kobylky, úder, drnknutí; žestě: dusítko), **74** jas (výstupní propust,
tvrdost paličky / trsátka), **17** charakter (rychlost smyčce, tuhost plátku, šum
dechu, útlum vyšších módů zvonu / paliček), **73** náběh, **72** uvolnění / dusítko,
**75** doznění (zvony, paličky, harfa), **1** hloubka vibrata (vibrafon: tremolo),
**76** rychlost vibrata, **91** dozvuk, 7, 11, 120, 121, 123. Flétna nepoužívá
místo (poloha embouchure je pevná kvůli ladění), žestě charakter.

**Displej:** řádek 1 název presetu, řádek 2 nástroj a počet znějících hlasů
(`Strings 1v`), vpravo úroveň výstupu.

**Nastavení:** `[faust] gain` (1,0), `voices` (1–8, 8; max. hlasů polyfonních
presetů), `channel` (0 = všechny), `pitch_bend_range` (2), `instrument` (`strings`,
`flute`, `clarinet`, `brass`, `bells`, `mallets`, `guitar`), `preset` (po startu).

**Rozsahy:** flétna B3–C7 (níž model přeskakuje do vyšších módů), smyčce od
kontrabasu E1 (41 Hz), kytary od E2, harfa od C1. Žestě mají ve středních polohách
odchylku až ~20 centů (vlastnost modelu, viz `TODO_FAUST.md`).

> **Stav (2026-12-10):** host test `tests/faust` (ladění A4 a nejnižší noty, všech
> 37 presetů: zvuk, bez NaN, ticho po uvolnění; legato, pitch bend, velocity,
> sustain, CC 120) a selftest Windows verze. Zátěž na PC (s dozvukem): 1 hlas smyčce
> / dechu / žestě 8–23 ms CPU na 1 s zvuku, String ensemble 6 hlasů ~41 ms, zvony
> 6 hlasů ~63 ms, paličky 8 hlasů ~21 ms, kytary 6 hlasů ~34 ms, harfa 8 hlasů
> ~37 ms; odhad Pi 3 (5–10× PC): mono nástroje 5–20 %, zvony 30–65 % jádra.
> **Pi 3 zatím neověřeno**; engine každých 10 s hry zapíše zátěž do logu – při
> přetížení snížit `voices`.

## 33 · Guitar (fyzikální model kytary)

**Co to je:** vlastní fyzikální model akustických a elektrických kytar (žádný
kód ze STK, Rings ani Guitarix):
- každá struna je smyčka se zpožděním (rozšířený Karplus-Strong podle
  J. O. Smitha) se ztrátovou dolní propustí a allpassem pro přesné ladění;
  doznění podle výšky tónu a sady strun;
- úder trsátkem nebo prsty: síla řídí hlasitost i jas, místo úderu (K3) tvoří
  hřeben harmonických;
- **tělo** = banka rezonancí podle měřených módů (dreadnought 103 Hz…,
  klasická, jumbo, archtop, semi-hollow, solid);
- **snímače** jsou odbočky na struně v místě snímače (hřeben polohy),
  humbucker = dvě cívky, rezonance cívky s kabelem; piezo a mikrofon;
- volitelně **zesilovač** (asymetrická saturace, korektor, reprobedna) a dozvuk.

Bez ROM a souborů. Ladění E A D G H E (basa E A D G, 12strunná s oktávovými a
unisono strunami). Nota jde na nejnižší volnou strunu, nová nota na znějící
struně ji nejdřív ztlumí. Nový nástroj se přidává jen daty, viz `README_GUITAR.md`.

**Varianty (typy) a presety (kytary):**
1. **Acoustic**: Dreadnought steel, Classical nylon, Jumbo steel, 12-string,
   Folk fingerstyle;
2. **Archtop**: Jazz archtop, Archtop acoustic, Semi-hollow clean, Semi-hollow
   blues;
3. **Electric**: Strat neck, Strat quack, Strat bridge, Tele bridge, LP
   humbucker clean, LP humbucker crunch, Lead humbucker, Piezo stage;
4. **Bass**: P-bass finger, J-bass, Bass pick.

**MIDI:**

| Zpráva | Funkce |
|---|---|
| CC 102 / 103 | tělo / přepínač snímačů |
| CC 104 | místo úderu |
| CC 74 | jas úderu |
| CC 105 | tlumení dlaní |
| CC 106 | typ snímače (preset, SC, P90, HB, piezo) |
| CC 107 | strum (0 = vypnuto, 3–60 ms) |
| CC 108 | zkreslení (drive) |
| CC 109 / 110 | tón / zisk zesilovače |
| CC 111 / 112 | mix těla / mix zesilovače |
| CC 113 / 72 | sustain / doznění po note off |
| CC 91 | dozvuk |
| CC 1 | vibrato |
| CC 7, CC 11 | hlasitost, expression |
| CC 64 | sustain pedál (struny znějí dál) |
| pitch bend | ohyb strun |

**Program change** vybere kytaru aktuálního typu (dokola, bez hlášky). Síla
úderu řídí hlasitost a jas, note off struny ztlumí. Strum rozehraje akord od
nejhlubší struny, akord zopakovaný do 350 ms jde nahoru.

**Knoby / táhla:**
- K1–K8: tělo, přepínač snímačů, místo úderu, jas, tlumení dlaní, typ snímače,
  strum, zkreslení;
- F1 hlasitost, F2 tón, F3 zisk zesilovače, F4 mix těla, F5 dozvuk, F6 mix
  zesilovače, F7 sustain, F8 doznění, F9 expression.

**Displej:**
- řádek 1: číslo a název kytary;
- řádek 2: snímač (např. `Neck SC`, `Bridge HB`, `Mic`, `Piezo`) a počet
  znějících strun;
- vpravo: úroveň výstupu.

**Nastavení:** `[guitar]`:
- `gain` (1,0);
- `channel` (0 = všechny);
- `variant` (1–4);
- `preset`;
- `pitch_bend_range` (2);
- `strum` (0–100 ms, 0 = vypnuto);
- `amp` (on / off – zesilovač elektrických a basových presetů);
- `reverb` (20).

**Výběr enginu SysExem:** `F0 7D 03 21 F7`.

> **Stav (2026-12-15):** ověřeno host testem `tests/guitar` u všech 20 kytar:
> - ladění každé struny (prázdná a 7. pražec) 0,0 centu, ohyb +2 půltóny přesně;
> - síla úderu mění hlasitost i jas, ticho po note off, tlumení dlaní;
> - strum dolů i nahoru s roztečí ±1,5 ms, akordy v libovolném pořadí na
>   správných strunách;
> - odezvy těl a snímačů ověřené analyticky (`analyze_response.py`).
>
> Hotové jsou také kontrola překladu pro aarch64, Windows build a demo WAVy
> v `out/guitar/`. Zátěž na PC 9–15 ms CPU na 1 s zvuku (12strunná +
> zesilovač + dozvuk), odhad Pi 3 8–15 % jádra. **Pi 3 neověřeno** (viz
> `TODO_GUITAR.md`). Podrobnosti: `README_GUITAR.md`.

---

## 34 · Physical (Elements + Rings + Warps + Tides)

**Co to je:** fyzikální modelování – zvuk vzniká tak, že **budič** (smyčec, dech,
úder, drnknutí) rozkmitá **rezonátor** (struna, deska, trubice, zvon). Odpovídá
oscilátorům Brass / Reed / Bowed / Plucked String syntezátorů Korg MOSS (Z1,
Prophecy) a enginu STR-1 Korg Kronos. Jádro tvoří moduly Mutable
Instruments (licence MIT): **Elements** (modely 1–6) a **Rings** (modely 7–12),
k nim od 2026-12-23 **Warps** (meta-modulátor, modely 13–24) a **Tides 2**
(generátor sklonů jako oscilátor, modely 25–36). Moduly jsou **varianty** enginu
(tlačítko 1), modely jejich presety.

**Potřebuje:** nic. `sample_rate = 48000` (výchozí).

**Modely Elements a Rings** (program change 0–11 nebo tlačítka 3/4):

| # | Model | Modul | Jak hraje |
|---|---|---|---|
| 1 | Bowed Str – smyčcová struna | Elements | zní, dokud držíš klávesu |
| 2 | Flute – flétna (dech) | Elements | zní, dokud držíš klávesu |
| 3 | Reed Brass – plátek / žestě (dech + trubice) | Elements | zní, dokud držíš klávesu |
| 4 | Mallet – palička (marimba, vibrafon) | Elements | úder, doznívá |
| 5 | Plucked Str – drnkaná struna | Elements | drnknutí, doznívá |
| 6 | Bell – zvon | Elements | úder, dlouhé doznívání |
| 7 | Modal Res – modální rezonátor | Rings | každá nota drnkne další strunu, struny doznívají |
| 8 | Sympath Str – struna se sympatickými strunami | Rings | dtto |
| 9 | Inharm Str – neharmonická struna | Rings | dtto |
| 10 | FM Voice – FM hlas | Rings | dtto |
| 11 | Sympath Chrd – sympatické struny laděné do akordu | Rings | dtto (akord volí CC 71) |
| 12 | String Verb – struna s dozvukem | Rings | dtto |

**MIDI:** kanál `[physical] channel` (0 = všechny).

| Zpráva | Funkce |
|---|---|
| program change 0–35 | model napříč moduly (přepnutí vrátí parametry na hodnoty modelu) |
| velocity | síla úderu / smyčce (Elements) |
| CC 71 | geometrie rezonátoru (Elements: materiál od struny po zvon; Rings: struktura / akord) |
| CC 74 | jas |
| CC 72 | tlumení (délka doznívání) |
| CC 70 | poloha budiče na rezonátoru |
| CC 73 | barva budiče (Elements) |
| CC 91 | prostor: stereo šířka a dozvuk (Elements) |
| CC 1 | vibrato (mod wheel) |
| CC 2 | tlak smyčce / dechu (breath controller, Elements) |
| CC 7 / 11 | hlasitost / expression |
| CC 64 | sustain (Elements) |
| pitch bend | ± `pitch_bend_range` půltónů |

**Warps** (meta-modulátor): modul zpracovává dva audio vstupy. Každý hlas má
vlastní `warps::Modulator` a dva oscilátory: **nosnou** (vnitřní oscilátor Warps
laděný podle noty – sinus / trojúhelník / pila, ve vocoderu pila / puls / šum –
nebo vlastní pila do vstupu 1) a **modulátor** (sinus, trojúhelník, pila,
obdélník nebo šum, transponovaný proti notě) do vstupu 2. **Algoritmus** (CC 102)
plynule prochází prolínání → wavefolder → analogový (diodový) ring →
digitální ring → XOR → komparátor → vocoder (od ~0,73, dál delší doznění pásem).
Level 1 je u vnitřní nosné hloubka FM z modulátoru, u vlastní nosné její
vybuzení. Hlasitost hlasu řídí obálka ADSR (Warps VCA nemá). Velocity = hlasitost.

| # | Model | Algoritmus | Nosná / modulátor |
|---|---|---|---|
| 13 | Xfade Pad | prolínání | pila / pila +7 |
| 14 | Wavefolder | wavefolder | trojúhelník / sinus |
| 15 | Ring Bell | analogový ring | sinus / sinus +14 a 31 c (zvon) |
| 16 | Diode Ring | analogový ring | pila / trojúhelník +7 |
| 17 | Digital Ring | digitální ring | sinus / obdélník −12 |
| 18 | XOR Grit | XOR | pila / obdélník +5 |
| 19 | Comparator | komparátor | trojúhelník / pila +12 |
| 20 | Vocoder Saw | vocoder | pila / obdélník |
| 21 | Whisper | vocoder (dlouhé pásmo) | šum / pila |
| 22 | Dual Osc | prolínání | vlastní pila / pila +7 c |
| 23 | FM Fold | wavefolder + FM | sinus / sinus +12 |
| 24 | Noise Ring | analogový ring | sinus / šum |

**Tides** (Tides 2, generátor sklonů): každý hlas jsou dva Tides propojené jako
v racku – **oscilátor** (smyčková rampa, rozsah audio, frekvence podle noty; 4
výstupy smíchané do sterea) a **obálka** (druhý Tides v režimu AD = one-shot,
AR = drží s klávesou, nebo smyčka = tremolo; rozsah control, počítaná na 1/8
vzorkovací frekvence) jako VCA. **Režim výstupů** (CC 106) mění význam shiftu
(CC 105): *gates* – úroveň tvarovaného výstupu, další výstupy trojúhelník / pila
a pulzy konce náběhu / doběhu; *amplitude* – shift posouvá vlnu mezi výstupy
(panoramování); *slope / phase* – fázové posuny výstupů 2–4 (chorus); *frequency*
– sady poměrů frekvencí výstupů (akordy, harmonické). V AR se note-off během
náběhu odloží, dokud náběh nedoběhne (Tides by jinak skočil na vrchol obálky).

| # | Model | Výstupy | Obálka |
|---|---|---|---|
| 25 | Ramp Lead | gates, pila | AR krátká |
| 26 | Soft Tri | gates, trojúhelník s dolní propustí | AR |
| 27 | Fold Pluck | gates, wavefolder | AD (drnk) |
| 28 | Phase Chorus | slope / phase | AR |
| 29 | Ratio Chord | frequency (akord) | AR pomalá |
| 30 | Harm Bell | frequency (harmonické) | AD dlouhá |
| 31 | Pan Sweep | amplitude | AR |
| 32 | Square Bass | gates, o oktávu níž | AD |
| 33 | Tremolo | gates | smyčka (tremolo) |
| 34 | Slow Swell | slope / phase | AR, náběh 3 s |
| 35 | Sub Smooth | gates, o 2 oktávy níž | AR |
| 36 | Shape Morph | frequency | AR |

| CC | Warps | Tides |
|---|---|---|
| 102 | algoritmus | shape (tvar vlny) |
| 103 | timbre (parametr algoritmu; vocoder: posun formantů) | slope (rampa → trojúhelník → pila) |
| 104 | level 1 (vybuzení vlastní nosné / hloubka FM vnitřní nosné) | smoothness (< 64 dolní propust, > 64 wavefolder) |
| 105 | level 2 (vybuzení modulátoru) | shift (podle režimu výstupů) |
| 106 | ladění modulátoru −24…+24 půltónů | režim výstupů: gates / amplitude / slope-phase / frequency |
| 107 | vlna modulátoru: sinus / trojúhelník / pila / obdélník / šum | obálka: AD / AR / smyčka |
| 108 | nosná: vlastní pila / vnitřní 1–3 | čas obálky 2 ms – 10 s |
| 109 | rozladění modulátoru ±50 centů | sklon obálky (náběh vs. doběh) |
| 110 | držení (sustain) | tvar obálky |
| 111 | – | oktáva −2…+2 |
| 112 | – | stereo šíře výstupů |
| 73 / 75 / 72 | náběh / pokles / doznění (1 ms – 10 s) | – |

CC 1 (vibrato), 7, 11, 64 (sustain) a pitch bend platí pro všechny moduly.
Knoby a táhla mají u Warps a Tides vlastní profil (tabulka „Knoby a táhla“).

**Tlačítka:** 1 volí engine, modul (Elements, Rings, Warps, Tides) a model;
3/4 další / předchozí model modulu. **Displej:** číslo a název modelu, modul,
počet znějících hlasů a úroveň.

**Nastavení:** `[physical] gain` (1,0), `channel`, `polyphony` (hlasy Elements,
4), `rings_polyphony` (struny Rings, 1–4), `warps_polyphony` (hlasy Warps, 1–8, 4),
`tides_polyphony` (hlasy Tides, 1–12, 6), `model` (1–36), `pitch_bend_range` (2).

> **Výkon:** na PC se 4 hlasy nejvýš 0,05 s CPU na 1 s zvuku (Reed Brass),
> ostatní modely 0,01–0,04 s. Warps se 4 hlasy 0,026–0,031 s (vocoder 0,049 s),
> Tides se 6 hlasy 0,013–0,027 s (host test 2026-12-23). Na Pi 3 zatím neověřeno
> (bývá zhruba 10× pomalejší než PC, vocoder Warps je nejtěžší) – engine každých
> 10 s hry zapisuje do logu zátěž („Render load …“); kdyby nestíhal, sniž
> `polyphony`, `warps_polyphony` nebo `tides_polyphony`.

## 35 · STK (Synthesis ToolKit)

**Co to je:** nástroje z knihovny **STK – Synthesis ToolKit in C++** (Perry R.
Cook, Gary P. Scavone, licence MIT): fyzikální modely dechových a smyčcových
nástrojů a strun (vlnovody), modální tyče a 4operátorová FM. Odpovídá
oscilátorům Brass / Reed / Bowed / Plucked Korg MOSS (Z1, Prophecy, Kronos) a FM
pianům EP-1 (Rhodes / Wurlitzer). Hraje vždy jeden nástroj, polyfonie je z více
instancí téhož nástroje.

**Potřebuje:** nic – vlnové tabulky STK (`rawwaves`, 37 KB) jsou v kernelu.

**Nástroje** (program change 0–19 nebo tlačítka 3/4):

| # | Nástroj | Třída STK | Jak hraje |
|---|---|---|---|
| 1 | Clarinet – klarinet | `Clarinet` | dech, zní, dokud držíš klávesu |
| 2 | Saxophone – saxofon | `Saxofony` | dech |
| 3 | Flute – flétna | `Flute` | dech |
| 4 | Blow Bottle – foukání do láhve | `BlowBotl` | dech (Helmholtzův rezonátor) |
| 5 | Bowed String – smyčcová struna | `Bowed` | smyčec, zní, dokud držíš klávesu |
| 6 | Stiff String – tuhá struna (klavírní) | `StifKarp` | drnknutí, uvolnění tlumí |
| 7 | Sitar – sitár | `Sitar` | drnknutí |
| 8 | Mandolin – mandolína | `Mandolin` | drnknutí 2 strun + vzorek těla, uvolnění tlumí |
| 9 | Marimba | `ModalBar` 0 | úder, doznívá |
| 10 | Vibraphone – vibrafon | `ModalBar` 1 | úder, doznívá |
| 11 | Rhodes | `Rhodey` (FM) | elektrické piano |
| 12 | Wurlitzer | `Wurley` (FM) | elektrické piano |
| 13 | Tubular Bell – trubicový zvon | `TubeBell` (FM) | úder, dlouhé doznívání |
| 14 | B3 Organ – varhany | `BeeThree` (FM) | zní, dokud držíš klávesu |
| 15 | FM Voices – zpěv (samohlásky) | `FMVoices` (FM) | zní, dokud držíš klávesu |
| 16 | Perc Flute – perkusivní flétna | `PercFlut` (FM) | zní, dokud držíš klávesu |
| 17 | Heavy Metal – kovový FM zvuk | `HevyMetl` (FM) | zní, dokud držíš klávesu |
| 18 | Tibetan Bowl – tibetská mísa | `BandedWG` 3 | úder; po uvolnění dozní během 2 s |
| 19 | Moog – analogový syntezátor | `Moog` | zní, dokud držíš klávesu |
| 20 | Shakers – chrastítka | `Shakers` | každá klávesa jiné chrastítko (maracas, kabasa, tamburína, rolničky, …) |

STK Brass (žestě) chybí: při 48 kHz pod tónem A4 nezní (TODO_STK.md).

**MIDI:** kanál `[stk] channel` (0 = všechny). STK má vlastní čísla ovladačů;
ACRSynth je převádí takto:

| Zpráva | → STK | Funkce |
|---|---|---|
| program change 0–19 | – | nástroj (nové hlasy, ovladače CC 1 / 70–73 zůstanou) |
| velocity | – | síla tónu (dech, smyčec, úder) |
| CC 1 (mod wheel) | 1 | hloubka vibrata / LFO (Stiff String: roztažení alikvót, Mandolin: rozladění strun) |
| CC 2 (breath) a channel pressure | 128 | tlak dechu / rychlost smyčce / hlasitost **znějících** not |
| CC 70 | 2 | tuhost plátku (klarinet, saxofon), zpoždění trysky (flétna), tlak smyčce, tvrdost paličky, velikost těla (mandolína), index modulace (FM), samohláska (FM Voices), rezonance filtru (Moog), energie (Shakers); u Tibetan Bowl hodnota > 0 přepne úder na smyčec |
| CC 71 | 4 | šum dechu, poloha smyčce / paličky / snímače / drnknutí, prolnutí operátorů (FM), rychlost filtru (Moog), tlumení (Shakers) |
| CC 72 | 11 | rychlost vibrata / LFO, doznívání struny (Stiff String, Mandolin), poloha nátrubku (saxofon), počet zrnek (Shakers) |
| CC 73 | 26 / 8 | Saxophone: otevření plátku; Marimba, Vibraphone: přímý zvuk paličky |
| CC 7 / 11 | – | hlasitost / expression |
| CC 64 | – | sustain |
| CC 120 / 121 / 123 | – | all sound off / reset ovladačů / all notes off |
| pitch bend | – | ± `pitch_bend_range` půltónů (ne Shakers) |

**Tlačítka 3/4** (dříve tlačítko 2): další nástroj. **Displej:** číslo a název nástroje, počet
znějících hlasů a úroveň.

**Nastavení:** `[stk] gain` (1,0), `channel`, `polyphony` (8, max 16),
`program` (1–20), `pitch_bend_range` (2).

> **Ladění:** nástroje se zpožďovací linkou (saxofon, flétna, struny, mandolína)
> STK ladí o 10–40 centů vedle; ACRSynth to koriguje (A4 do ±3 centů). Hlasitosti
> nástrojů jsou vyrovnané (akord 8 not ≈ 0,6).
>
> **Výkon:** na PC (i5-3570) 12–65 ms CPU na 1 s zvuku s 8 hlasy (nejtěžší FM,
> Tibetan Bowl, Bowed), STK počítá v `double`. Na Pi 3 zatím neověřeno – engine
> každých 10 s hry zapisuje do logu zátěž („Render load …“); kdyby nestíhal,
> sniž `polyphony`.

## 36 · AMY

**Co to je:** syntezátorová knihovna AMY – multitimbrálně **Juno-6 na kanálu 1**,
**DX7 na kanálu 2** a **GM bicí na kanálu 10**, každý s vlastní sadou 128 patchů.

**Potřebuje:** nic (patche i vzorky bicích jsou vestavěné).

| Zpráva | Funkce |
|---|---|
| program change (kanál 1) | patch Juno-6 0–127 |
| program change (kanál 2) | patch DX7 0–127 |
| CC 70 / 71 (kanál 1) | cutoff / rezonance filtru Juno-6 |
| CC 64 | sustain |
| pitch bend | podle patche |
| SysEx | wire protokol AMY (pokročilé nastavení syntezátorů) |

Nota poslaná přesně se změnou programu se může ztratit (AMY ještě načítá patch) –
viz `TODO_AMY.md`.

**Tlačítka 3/4** (dříve tlačítko 2): zobrazí patche kanálů 1 a 2. **Displej:** 16 sloupců úrovně kanálů.

**Nastavení:** `[amy] gain` (1,0), `juno_voices` (6), `dx7_voices` (6).

## 37 · Plaits (Mutable Instruments)

**Co to je:** makrooscilátor z modulu Plaits pro Eurorack – 24 syntézních modelů
v jednom, tady polyfonně (každý hlas je celý Plaits). Klávesa = vstup TRIG,
velocity = vstup LEVEL (u bicích síla úderu).
**Vyžaduje `sample_rate = 48000`.**

Modely (program change 0–23, v `mt32-pi.cfg` a na displeji 1–24):

| | | | |
|---|---|---|---|
| 1 VA + filtr | 2 phase distortion | 3–5 six-op FM (3 banky) | 6 wave terrain |
| 7 string machine | 8 chiptune | 9 virtuální analog | 10 waveshaping |
| 11 dvouoperátorové FM | 12 granulární | 13 aditivní | 14 wavetable |
| 15 akordy | 16 řeč | 17 swarm | 18 filtrovaný šum |
| 19 částice | 20 struna | 21 modální rezonátor | 22–24 kick, snare, hi-hat |

| Zpráva | Funkce |
|---|---|
| program change 0–23 | model |
| CC 70 | HARMONICS (význam podle modelu) |
| CC 74 | TIMBRE (jas, index modulace…) |
| CC 71 nebo 1 | MORPH (tvar, varianta…) |
| CC 72 | DECAY – délka doznění |
| CC 73 | barva low-pass gate (VCA → VCF) |
| CC 7 / 11 | hlasitost / expression |
| CC 64 | sustain |
| pitch bend | ± `pitch_bend_range` |

Modely 19–23 (částice, struna, modální, kick, snare) jsou výpočetně náročné a
mají nejvýš 2 hlasy.

**Tlačítka 3/4** (dříve tlačítko 2): další model. **Displej:** číslo a název modelu, počet hlasů, úroveň.

**Nastavení:** `[plaits] gain` (1,0), `channel` (0), `polyphony` (4), `model` (9 =
virtuální analog), `pitch_bend_range` (2).

## 38 · Granular (Mutable Instruments Beads)

**Co to je:** granulární syntéza – zvuk se skládá z mnoha krátkých „zrn“ vybraných
ze zdrojového zvuku. Bloky DSP jsou beze změny z modulu **Mutable Instruments
Beads** (nástupce Clouds, kód MIT, `external/eurorack/beads`): zpožďovací linka se
zdrojem, přehrávače zrn (32 zrn na granulátor, obálka zrna podle textury,
pozpátku, náhodnost), generátor spouštění zrn (pravidelně / náhodně), reverb a
limitery. Vlastní je hra z klávesnice: **každá nota je granulátor** s výškou zrn
podle noty, obálkou (náběh / uvolnění) a suchou cestou. Hat nemá audio vstup –
zdrojem je zvuk ze SD karty nebo vestavěný zdroj, engine hraje i bez souborů.

**Varianty (tlačítko 1 → varianta) = zdroj zrn:**

| Varianta | Zdroj | Kořenová nota |
|---|---|---|
| Saw chord | generovaný akord Cmaj9 z rozladěných pil s pomalu se otevírajícím filtrem (4 s, smyčka) | C3 (48) |
| Vowels | generovaný hlas – samohlásky a-e-i-o-u (pulzy hlasivek + formanty, 4 s) | C3 (48) |
| Noise wind | generovaný vítr – šum přes bloudící rezonanční filtry, L a P jinak (4 s) | C4 (60) |
| Beads waves | vestavěné vlny Beads (12 bank po 16 vlnách, zrna přímo z tabulek); **banku vybírá knob feedback**, pozice = vlna v bance | C3 (48) |
| *soubory WAV* | `granular/*.wav` na SD kartě (Windows `out\win\granular\`) podle abecedy: PCM 8/16/24/32 bitů nebo float, mono / stereo, libovolný kmitočet (převzorkuje se na 48 kHz), nejvýš 10 s (delší = začátek), normalizace na -1 dB | blok `smpl` souboru, jinak C4 (60) |

Zdroj (kromě vln Beads) se hraje jako smyčka do zpožďovací linky (10 s, 16 bitů
stereo) – jako živý vstup Beads; **freeze** zápis zastaví a zrna pak čtou celý
uložený zdroj (pozice 0 = začátek souboru). Bez freeze je pozice zpoždění za
zapisovací hlavou a zpětná vazba vrací výstup zrn do linky.

**Presety (sada nastavení):** Cloud pad, Shimmer (zrna o oktávu výš, zpětná vazba,
velký reverb), Glitch (krátká pravidelná zrna, skoky výšky), Freeze, Texture
(nejhustší náhodná zrna, velký rozptyl), Reverse (zrna pozpátku), Stutter
(pravidelné opakování), Drone (dlouhá zrna o oktávu níž), Dry source (jen zdroj
s výškou noty – kontrola zdroje). Preset nastaví všechny parametry; knoby je pak
přepíšou absolutně.

**Hra:** nota = výška zrn proti kořenové notě zdroje (kořen = původní výška),
velocity = hlasitost a hustota zrn, CC 64 sustain, pitch bend ±2 půltóny
(`pitch_bend_range`), 4 granulátory (`voices`, kradení nejtiššího uvolněného /
nejstaršího). Suchá cesta (dry/wet) = zdroj přehrávaný s výškou noty (u vln Beads
oscilátor Beads).

**MIDI CC (absolutně 0–127):** **70** pozice, **71** velikost zrn (~8 ms až 4 s),
**72** hustota, **73** textura (tvar obálky zrna), **74** výška zrn (64 = 0, ±24
půltónů po půltónech), **75** rozptyl (náhodnost pozice a velikosti, šíře sterea),
**76** zpětná vazba (vlny Beads: banka), **91** reverb, **77** dry/wet, **78** náběh
(2 ms–4 s), **79** uvolnění (20 ms–8 s), **69** freeze (≥ 64 zapnuto), 7, 11, 120,
121, 123; program change = preset. SysEx se ignoruje.

**Displej:** řádek 1 název presetu a `FRZ` při freeze, řádek 2 zdroj (nebo chyba
načtení WAV) a počet znějících zrn, vpravo úroveň výstupu.

**Nastavení:** `[granular] gain` (1,0), `voices` (1–4, 4), `channel` (0 = všechny),
`pitch_bend_range` (2), `path` (`granular`), `source` (zdroj po startu – název
vestavěného zdroje nebo souboru, prázdné = Saw chord), `preset` (1–9).

> **Stav (2026-12-10):** host test `tests/granular` (loader WAV, všechny zdroje ×
> presety, ladění suché cesty i zrn, pitch bend, velocity, sustain, freeze,
> kradení hlasů) a selftest Windows verze. Zátěž na PC ~43–65 ms CPU na 1 s
> zvuku se 4 znějícími granulátory (odhad Pi 3 25–60 % jádra). **Pi 3 zatím
> neověřeno**; engine každých 10 s hry zapíše zátěž do logu – při přetížení
> snížit `voices`.

## 39 · Sampler (Akai S1000/S3000, E-mu EIII / EIV)

**Co to je:** přehrávač zvukových knihoven hardwarových samplerů – obrazů sample CD
a disků **Akai S1000 / S3000** a **E-mu Emulator III (EIII / EIIIX / ESI)** a
**Emulator IV / EOS** (E4, E64, E4X, E6400, E-Synth…). Obrazy se čtou přímo ze SD
karty, nic se nepřevádí. Formáty podle open-source převodníku ConvertWithMoss
(LGPL-3); přehrávač je vlastní: 32 hlasů, **8bodová okénková sinc interpolace
podle čipu Akai L7A1045** ze S3000 (MAME, BSD-3), u S3000 jeho stavový filtr
s rezonancí, u S1000 tři jednopólové stupně, obálky a filtr podle tabulek převzatých
z firmwaru (časy obálek, mezní kmitočty, stupnice hlasitosti), LFO, smyčky
(i se zlomkem vzorku), keygroupy / zóny a velocity vrstvy. E-mu: nativní 6úsekové
obálky EOS, filtry LP / HP / BP, modulační kabely (rychlost, klávesa, LFO, obálky,
mod wheel). **Věrnost:** efekty, Z-plane filtry E-mu, křížové prolínání vrstev
a další detaily zatím nejsou – seznam v `TODO_SAMPLER.md`. Emulace celého S3000
z MAME (cesta 2, s ROM přístroje) je budoucí položka tamtéž.

**Potřebuje:** vlastní obrazy ve složce `sampler/` na SD kartě (`[sampler] path`),
viz `sampler/README.txt`:

| Formát | Soubory |
|---|---|
| Akai S1000 / S3000 | obraz CD / pevného disku `.iso`, `.img`, `.hda`, `.bin` (všechny oddíly A, B, …) |
| E-mu EOS (EIV) | obraz CD / disku `.iso`, `.img`, `.hda` (souborový systém EMU3), samostatné banky `.e4b` |
| E-mu EIII / EIIIX / ESI | obraz disku `.iso`, `.img`, `.hda`, samostatné banky `.e3b`, `.e3x`, `.esi` |

**Jak připravit obraz sample CD:** Windows CD Akai ani E-mu nepřečte (vlastní
souborový systém), proto se kopíruje **celý disk jako datový obraz se sektory
2048 B**: např. ImgBurn → „Create image file from disc“ (ISO), v Linuxu
`dd if=/dev/cdrom of=disk.iso bs=2048`. Obraz `.bin` / `.cue` se sektory 2352 B
nefunguje – uložte ISO. Soubor zkopírujte do `sampler/` na SD kartě (ve Windows
`out\win\sampler\`). Jeden obraz CD má 650–700 MB, FAT32 unese soubory do 4 GB.
Obrazy jsou chráněná data: **nikdy do gitu ani do `sdcard\`**.

**Tlačítka:** varianta = **svazek Akai** („A:STRINGS 1“ = oddíl A, svazek) / **banka
E-mu**; s více obrazy je před názvem zkratka souboru. Preset = **program Akai /
preset E-mu** s názvem z obrazu. Výběr presetu (tlačítko nebo program change)
**načte jeho vzorky** do paměti – chvíli to trvá (čtení ze SD), starý program se
uvolní předem. Program větší než `max_memory` se nenačte, OLED ukáže
„Program too large“. Seznam svazků se čte při startu, seznam programů při výběru
svazku, vzorky až při výběru programu.

**Displej:** řádek 1 číslo a název programu, řádek 2 svazek / banka (nebo chyba
načtení), vpravo úroveň výstupu.

**MIDI:** note on/off (velocity vrstvy), program change (preset vybraného svazku),
pitch bend (rozsah z programu), CC 1 (mod wheel → hloubka LFO podle programu),
7, 10, 11, 64 (sustain), 120, 121, 123 a zvukové ovladače relativně k programu
(64 = beze změny): CC 74 cutoff (±4 okt.), 71 rezonance, 79 hloubka obálky filtru,
73 / 75 / 72 časy náběhu / poklesu / uvolnění (×1/8 … ×8), 76 rychlost LFO,
77 hloubka LFO. Kanál `[sampler] midi_channel` (0 = všechny).

**Nastavení:** `[sampler] gain` (1,0), `path` (`sampler`), `max_memory` (192 MB
na jeden program), `midi_channel` (0).

> **Stav (2026-12-09):** ověřeno host testem se **syntetickými obrazy** (Akai
> S1000 / S3000, E-mu EOS na disku EMU3 i samostatná `.e4b`, EIIIX): názvy,
> mapování not, vrstvy, smyčky, výška tónu, filtr, stereo. 32 hlasů ~55–60 ms CPU
> na 1 s zvuku na PC. **Skutečná sample CD a Pi 3 zatím neověřeny**; engine
> každých 10 s (při hraní) zapíše zátěž do logu.

## 40 · Tape (Mellotron / Chamberlin)

**Co to je:** klávesy s pásky ve stylu **Mellotronu** a **Chamberlinu** – vlastní
kód, otevřená emulace neexistuje. Každá klávesa má svůj „pásek“ = soubor WAV ze
sady vzorků uživatele a přes něj **simulaci pásku**: omezená délka pásku (Mellotron
8 s, pak nota utichne i s drženou klávesou), náběh hlavy (rampa a krátké podladění,
než se pásek po přitlačení rozjede), **wow** (pomalé kolísání rychlosti – společný
capstan + vlastní pásek každé klávesy), **flutter** (rychlé kolísání), nestejné
ladění kláves (stálé pro klávesu), mírná saturace, šum pásku (roste s počtem
hrajících pásků), tón (dolní propust hlavy) a rychlost motoru (±1 půltón).
Přibaleno je **10 pásků Mellotronu M400S** (nahrávky Taijiguy, **CC BY 4.0**, přes
PicoFaceMT; do `out\sdcard\tape\` a `out\win\tape\` je dá `tools/install_banks.py`),
výchozí sada `MKII Flute` (`[tape] set`). Jiné nahrávky Mellotronu jsou chráněné –
vlastní sady si uživatel dá vedle; bez jakékoli sady je engine v menu jako nedostupný
(`No tape samples`, `WAV -> tape/<set>/`).
Podrobnosti o sadách a modelu pásku: `README_TAPE.md`.

**Varianty (tlačítko 1 → varianta) = sady pásků:** podsložky `tape/` na SD kartě
(Windows `out\win\tape\`), např. `tape/M400 Strings/`, `tape/MkII Flute/`; název
složky je název varianty. V sadě jeden WAV na klávesu, **nota z názvu souboru**
(poslední název noty: `C3`, `F#4`, `Bb2`, `Fs3`, `Flute G2`, `fl_g2`, nebo číslo
MIDI `043`), jinak z bloku `smpl`. Klávesa bez vzorku hraje nejbližší vzorek
transponovaný. PCM 8–32 bitů / float, mono / stereo (smíchá se do mono), libovolný
kmitočet (převzorkuje se na 48 kHz), nejvýš 12 s na soubor; sada se normalizuje
společně (poměry hlasitostí kláves zůstanou). Přepnutí sady ji načte z karty
(sekundy; 35 kláves × 8 s ≈ 27 MB RAM).

**Presety (charakter pásku):** M400 Classic, MkII Vintage, Clean Tape, Worn Tapes,
Seasick (silné wow), Short Tape (4 s), Chamberlin, Slow Motor, Fast Motor, Long
Tape (12 s), Lo-Fi, Soft Attack. Preset nastaví všechny parametry, knoby je pak
přepíšou absolutně, program change je vrátí.

**Hra:** 35 hlasů (`voices`, jako 35 kláves M400), znovu stisknutá klávesa svůj
pásek rychle dohraje a spustí od začátku, kradení nejstaršího (přednost mají
doznívající). Velocity jen mírně (Mellotron dynamiku nemá: 75–100 %), CC 64 sustain
(pásek stejně skončí), pitch bend ±2 půltóny (`pitch_bend_range`). SysEx se
ignoruje.

**MIDI CC (absolutně 0–127):** **16** wow (0–1 %), **17** flutter (0–0,3 %), **18**
délka pásku (1–12 s, 81 ≈ 8 s), **73** náběh hlavy (1–150 ms), **74** tón
(1,2–20 kHz, 127 = bez filtru), **19** saturace, **80** šum, **81** rychlost motoru
(64 = jmenovitá, ±1 půltón), **72** uvolnění (10–600 ms), **82** nestejné ladění
kláves (0–±25 centů), 7, 11, 64, 120, 121, 123; program change = preset.

**Displej:** řádek 1 název presetu, řádek 2 sada a zbývající pásek nejdéle držené
klávesy (při hře) nebo délka pásku (`Test Flute  8.0s`), vpravo úroveň výstupu.

**Nastavení:** `[tape] gain` (1,0), `voices` (1–35, 35), `channel` (0 = všechny),
`pitch_bend_range` (2), `path` (`tape`), `set` (sada po startu, prázdné = první),
`preset` (1–12), `middle_c_octave` (4 = `C4` je nota 60, 3 = `C3` je nota 60).

> **Stav (2026-12-10):** host test `tests/tape` (názvy not, loader, ladění, délka
> pásku, wow / flutter, náběh, uvolnění, sustain, šum, saturace, tón, 12 presetů,
> 35 hlasů) a selftest Windows verze se syntetickými sadami
> (`tests/tape/make_tape_samples.py`) i bez sad (N/A). Zátěž na PC ~19 ms CPU na
> 1 s zvuku s 35 znějícími pásky. **Pi 3 zatím neověřeno**, skutečné vzorky
> Mellotronu nevyzkoušeny; engine každých 10 s hry zapíše zátěž do logu.

## 41 · Theremin

**Co to je:** monofonní theremin hratelný z MIDI klávesnice, vlastní DSP bez ROM
(`src/synth/theremin/theremincore.cpp`, GPLv3+). Oscilátor napodobuje vlnu
heterodynního thereminu (rozdíl dvou vysokofrekvenčních oscilátorů): sinus
s vlastní fázovou modulací, od téměř čistého sinu po ostřejší tvar. Dál
formantový filtr, jemný šum dechu a pomalá nestabilita výšky a lehké stereo echo.

**Hraní:** výška je **jen z MIDI not** (plynulé ladění knobem engine nemá), mezi
notami je vždy **glissando** – jeho délku nastavuje knob K1. Vede **poslední
stisknutá klávesa** – nová nota během držení staré je legato, po uvolnění se výška
vrátí na drženou notu. Vibrato pomalu nabíhá od začátku fráze (náběh táhlem F7).
Velocity určuje hlasitost, aftertouch ji zvedne a prohloubí vibrato, modulační
kolo přidá vibrato. **Pitch bend** má běžný rozsah ±2 půltóny
(`pitch_bend_range`, RPN 0). **Anténa hlasitosti** = táhlo F1 (CC 2): podrž notu
(nebo sustain pedál) a hlasitost hraj táhlem.

**Varianty (modely):** **RCA** (klasický čistý, téměř sinus, teplý), **Etherwave**
(podle Moog Etherwave: ostřejší, nesymetrický waveshaper), **Sci-Fi** (50. léta:
druhý rozladěný oscilátor dává záznějovou „heterodynní“ vlnu). Změna varianty
změní jen model aktuálního zvuku.

**Presety** (program change 0–11, preset vybere i svůj model):

| # | Preset | Model | Charakter |
|---|---|---|---|
| 1 | Clara Rockmore | RCA | čistý, výrazné zpožděné vibrato, malé echo |
| 2 | Classic RCA | RCA | téměř sinus, bez echa |
| 3 | Cello-like | RCA | o oktávu níž, tmavý formant |
| 4 | Vocal | RCA | silný formant („á“) |
| 5 | Etherwave | Etherwave | jasnější klasika |
| 6 | Bright Lead | Etherwave | ostrý sólový zvuk s echem |
| 7 | Tannerin Pop | Etherwave | o oktávu výš, rychlý nástup, mělké vibrato |
| 8 | Deep Bass | Etherwave | o dvě oktávy níž |
| 9 | Spooky | Sci-Fi | pomalý nástup, hluboké vibrato, echo |
| 10 | UFO | Sci-Fi | rychlé hluboké vibrato, dlouhé glissando, echo |
| 11 | Space Echo | Sci-Fi | dlouhé echo s vysokou zpětnou vazbou |
| 12 | Martian | Sci-Fi | ostrý, šum, výrazný formant |

**Displej:** číslo a název presetu, pod ním model a aktuální výška (nota a centy,
např. `A4+3`) a úroveň výstupu.

**MIDI:** kanál `[theremin] channel` (0 = všechny). CC 1 vibrato navíc, 2 anténa
hlasitosti (výchozí 127), 5 čas glissanda (5 ms–2 s), 7 hlasitost, 11 expression,
17 šum a nestabilita, 18 čas echa (50–600 ms),
19 zpětná vazba echa, 64 sustain, 70 tvar vlny, 71 síla formantu, 74 kmitočet
formantu (200 Hz–4 kHz), 76 / 77 / 78 rychlost (2–10 Hz) / hloubka (0–100 centů) /
náběh (0–2 s) vibrata, 91 mix echa, 6 + 100/101 (RPN 0 rozsah pitch bendu), 120,
121, 123. Pitch bend, channel i polyfonní aftertouch (vedoucí nota). Program
change vrátí knoby na hodnoty presetu.

**Nastavení:** `[theremin] gain` (1,0), `channel` (0), `program` (1–12),
`pitch_bend_range` (2, max 48).

> **Výkon:** jeden hlas, výška se počítá jednou za 16 vzorků. Na PC (Docker)
> ~2–3 ms CPU na 1 s zvuku včetně echa (`tests/theremin`). **Na Pi 3 zatím
> neověřeno.**

---

## 42 · Csound (vlastní nástroje v souborech .csd)

**Co to je:** knihovna [Csound](https://csound.com) 7.0.0 (LGPL 2.1+) bez
pluginů, s jedinou opravou pádu opcodu `midion`. Hraje nástroje napsané v jazyce Csound jako textové soubory
`.csd` na SD kartě. Nástroj jde upravit v textovém editoru bez překladu
kernelu (podobně jako patche v enginu Pd).
- MIDI jde do Csoundu (`massign`, `cpsmidi`, `ampmidi`, `ctrl7`, `pchbend`…).
  Program change vybírá preset a do Csoundu nejde. SysEx se zahazuje.
- Knoby K1–K8 a táhla F1–F8 nastaví řídicí kanály `k1`–`k8` a `f1`–`f8`
  (`chnget`, rozsah 0–1) a jdou do Csoundu i jako CC 20–27 / 70–77. F9 (CC 7)
  = hlasitost enginu.
- Engine přebije `sr` v `.csd` frekvencí výstupu a ignoruje `<CsOptions>`.
  MIDI výstup z `.csd` se zahazuje. Csound neotevírá soubory,
  zařízení ani síť: opcody se soubory, Python, Tcl/Tk a pluginy nejsou.

**Banky a presety:** podsložka `csound/` = banka (varianta, tlačítko 1),
`.csd` = preset (tlačítka 3/4, program change dokola). Přibalené
nástroje: vlastní demo (GPLv3+) a nástroje upravené ze sbírek FLOSS Manual a
csound-explore (GPLv3, původ v hlavičce souboru):
1. **drone**: audrey_ii (zpětnovazební dron);
2. **drums**: drum_kit (syntetické bicí, GM čísla not), phisem_shakers
   (tamburína, bambus, rolničky), three_kicks (3 kopáky);
3. **keys**: fm_rhodes (4op FM elektrické piano);
4. **physical**: bowed_string (smyčec `wgbow`);
5. **synth**: fm_epiano, moog_2osc, pad_strings (s dozvukem `reverbsc`),
   pluck_guitar (`streson`), subtractive, wavetable_bass.

Význam knobů a táhel určí `.csd` (popis v hlavičce každého souboru). Melodické
demo nástroje: pitch bend ±2 půltóny, CC 64 sustain.

**Displej:**
- řádek 1: název presetu;
- řádek 2: banka a počet hlasů (kanál `voices`);
- vpravo: úroveň výstupu.

**Nastavení:** `[csound]`:
- `gain` (1,0);
- `path` (`csound`);
- `bank`, `preset` (po startu, prázdné = první).

**Výběr enginu SysExem:** `F0 7D 03 2A F7`.

> **Stav (2026-12-15):** ověřeno host testem `tests/csound`:
> - všech 12 přibalených `.csd` se přeloží, hraje a utichne;
> - bez kliků, ladění pluck A3 = 220,00 Hz;
> - chybný `.csd` engine nezastaví.
> - hromadná zkouška ~80 kandidátů ze sbírek: žádný pád (opravený `midion`,
>   ignorované `<CsOptions>`).
>
> Zátěž na PC 2–7,5 % jádra na 8 hlasů (pad s dozvukem nejvíc). Přepnutí
> presetu = kompilace ~7 ms (PC). Hotová je také kontrola překladu pro aarch64
> (~2,9 MB kódu) a Windows build. **Kernel Pi se nestavěl, Pi 3 neověřeno**
> (viz `TODO_CSOUND.md`). Podrobnosti a psaní vlastních `.csd`:
> `README_CSOUND.md`.

---

## 43 · Pd (Pure Data, libpd)

**Co to je:** Pure Data (Miller Puckette) je vizuální jazyk pro syntézu zvuku.
Engine hraje **vlastní patche** `.pd` ze SD karty přes **libpd** 0.16.1 s jádrem
**pure-data 0.56-5** (obojí BSD-3-Clause). Jádro Pd je přeložené beze změny, bez
GUI a bez externals: patch smí používat jen **vanilla objekty**. Patch lze
připravit a vyzkoušet v desktopovém Pure Data a zkopírovat na SD kartu.

**Složky:** `pd/<banka>/<patch>.pd` (`[pd] path`). Podsložka = **varianta**
(banka), soubor = **preset** (patch). Soubory začínající `_` jsou abstrakce (ne
presety), `pd/lib/` jsou sdílené abstrakce (např. dozvuk `rev3~`). Přibalená
dema: `synth/poly_saw` (subtraktivní, 8 hlasů), `synth/fm_bell` (FM),
`synth/pad_reverb` (pad + `rev3~`), `drums/drums` (bicí na notách 35–46).

**MIDI:** všechny zprávy jdou do patche (`[notein]`, `[ctlin]`, `[bendin]`
0–16383, `[touchin]`, `[polytouchin]`, `[midiin]`, `[sysexin]`). **Program
change** přepne patch v bance (dokola) a do patche nejde. CC 120 / 123 uvolní
držené noty. Bez patche je engine `No Pd patches` (`.pd patches -> pd/<bank>/`).

**Knoby / táhla:** K1–K8 posílají CC 20–27 a F1–F8 CC 70–77 beze změny, význam
určí patch přes `[ctlin]`. **F9 = CC 7** = hlasitost enginu. Knoby dem viz
`README_PD.md`.

**Displej:** řádek 1 název patche, řádek 2 banka (a `E<n>`, když n objektů
patche nešlo vytvořit), vpravo úroveň výstupu.

**Nastavení:** `[pd] gain` (1,0), `path` (`pd`), `bank`, `patch` (výchozí banka a
patch, prázdné = první).

**Výběr enginu SysExem:** `F0 7D 03 2B F7`.

**Nefunguje:** externals, `[readsf~]` / `[writesf~]` (vlákna), síť, `[adc~]`,
výstup MIDI, GUI okna (GUI objekty fungují jako ovladače bez okna).

> **Stav (2026-12-11):** ověřeno host testem `tests/pd`:
> - A4 = 440 Hz (poly_saw, fm_bell), pitch bend +2 = 493,9 Hz;
> - CC 20 mění jas, CC 123 a přepnutí patche uvolní noty, ticho po uvolnění;
> - dozvuk doznívá, bicí hrají, bez ořezu; chyby (chybí soubor, není patch,
>   neznámý objekt).
>
> Hotová je kontrola překladu pro aarch64 (jádro Pd ~764 KB kódu) a Windows build.
> Zátěž na PC 2–13 ms CPU na 1 s zvuku podle patche. **Pi 3 ani Windows exe
> neověřeny** (viz `TODO_PD.md`). Podrobnosti: `README_PD.md`.

## 44 · AWE32 (Creative Sound Blaster AWE32 / AWE64, EMU8000)

**Co to je:** zvuková karta Sound Blaster AWE32 (1994) a AWE64 měla wavetable čip
**E-mu EMU8000**: 32 hlasů, interpolace vzorků, rezonanční filtr na hlas, 2 LFO,
2 obálky (hlasitost a filtr/výška), chorus a reverb v čipu. Čip sám hraje jen
vzorky; General MIDI dělal **ovladač**, který do čipu nahrál **SoundFont** banku.
ACRSynth to dělá stejně: emulace čipu je **`snd_emu8k.c` z 86Boxu** (původně PCem,
GPL-2.0+, commit `397e850f`), převzatá beze změny kromě jedné úpravy výkonu
(koeficienty filtru z tabulky místo `pow`/`sin` pro každý vzorek, odchylka
< 0,1 centu). Nad čipem je vlastní přehrávač GM: parser **SF2** (generátory
nástrojů a presetů, zóny podle klávesy a velocity), přidělování 32 hlasů s
kradením, obálky a LFO převedené na registry čipu, exkluzivní třídy (hi-hat),
pitch bend, bicí na kanálu 10 (banka 128).

**Potřebuje:** složku `awe32/` na SD kartě (`[awe32] path`), viz
`awe32/README.txt`:

| Soubor | Co to je |
|---|---|
| `*.sf2` | SoundFont 2 banka. **S vlastními vzorky** jde do RAM čipu (max. 28 MB jako na kartě) a nic dalšího nepotřebuje – např. 1MB GM banka pro AWE (`Creative_1mgm.sf2` ve `soundfonts\Cards`) |
| `AWE32.RAW` | dump 1 MB GM ROM karty (1 048 576 B, dump AWE-DUMP 1 048 574 B také). Potřeba jen pro banky se vzorky v ROM, tj. `SYNTHGM.SF2` z ovladače (původní GM zvuk karty) |

ROM ani banky se **nikdy nedávají do gitu ani do `sdcard\`**. SoundFont 1
(`*.SBK` prvních ovladačů) zatím není – převést na `.sf2`. Bez hratelné banky
zůstane engine v menu jako „Missing AWE32.RAW“ (jen ROM bez banky: „Missing SF2
bank“), hint „.sf2/ROM -> awe32/“. Ve Windows patří soubory do `out\win\awe32\`.

**Tlačítka:** varianta = **banka** (`.sf2` řazené podle názvu, při startu se
načte první, která jde načíst; banka ROM bez `AWE32.RAW` se odmítne), preset =
program na **kanálu 1** (128 programů GM).

**Displej:** číslo a název programu kanálu 1, pod ním banka s počtem znějících
hlasů (x/32), vpravo úroveň výstupu.

**MIDI:** note on/off, program change, bank select (CC 0, chybějící banka → 0),
pitch bend (RPN 0 rozsah), CC 1 (vibrato), 7, 10, 11, 64, 91 (dozvuk), 93
(chorus), 120, 121, 123; bicí na **kanálu 10**; GM reset a GM master volume.

**Nastavení:** `[awe32] gain` (1,0), `path` (`awe32`), `reverb` (typ 0–7, výchozí
4 Hall 2), `chorus` (typ 0–7, výchozí 2 Chorus 3) – presety ovladače AWE32.

**Výběr enginu SysExem:** `F0 7D 03 2C F7`.

> **Stav (2026-12-18):** ověřeno host testem `tests/awe32` (čip 86Boxu +
> přehrávač, syntetická banka v RAM i syntetická ROM): A4 = 440,0 Hz, pitch bend
> +2 = 493,6 Hz, ticho po uvolnění, 32 hlasů s kradením; s bankou
> `Creative_1mgm.sf2` hraje demo GM (piano, smyčce, flétna, bas, bicí), flétna
> A4 = 440,7 Hz, 32 hlasů smyčců ~8 % reálného času na PC → **odhad Pi 3 55–80 %
> jádra** (neověřeno). **Neověřeno: skutečná `AWE32.RAW` + `SYNTHGM.SF2`, Pi 3,
> poslech ve Windows exe** (viz `TODO_AWE32.md`).

## 45 · GUS (Gravis UltraSound, GF1 a InterWave)

**Co to je:** zvuková karta Gravis UltraSound (1992, GUS MAX 1994) měla wavetable
čip **GF1**: 14–32 hlasů ze vzorků v RAM karty (max. 1 MB), smyčky (i
obousměrné), rampy hlasitosti (obálky) a 16 poloh panoramy, bez filtru a efektů.
Čím víc aktivních hlasů, tím nižší vzorkovací kmitočet čipu (14 hlasů 44,1 kHz,
32 hlasů 19,3 kHz). Čip sám hraje jen vzorky; General MIDI dělal **ovladač**,
který do RAM nahrával **patche Gravis** (`.pat`) podle tabulky `ultrasnd.ini`.
ACRSynth to dělá stejně: hlasy GF1 jsou z **`snd_gus.c` z 86Boxu** (GPL-2.0+,
commit `397e850f`, jen syntéza hlasů bez ISA/DMA/IRQ, s úpravou pro plných
16 bitů vzorků), nad nimi vlastní přehrávač GM: parser patchů GF1PATCH110
(vzorky podle rozsahu kmitočtů, smyčky, 6bodová obálka, tremolo a vibrato),
pravidla TiMidity pro obálky a bicí, správa 1 MB RAM jako ovladač (vzorky se
nahrávají podle potřeby, nejdéle nepoužité se uvolní; po jednotlivých vzorcích,
ne celých patchích, protože patche sad pro TiMidity mívají přes 1 MB).

**InterWave** (AMD AM78C201, Gravis UltraSound PnP 1995): nástupce GF1, který
umí režim GF1 i **rozšířený režim** – vždy 32 hlasů při 44,1 kHz, až 16 MB
paměti (ACRSynth 8 MB), panorama útlumem L/P s plynulou změnou, dvě LFO na hlas
(vibrato, tremolo), vzorky z ROM a u-law. V ACRSynth je to tentýž čip z 86Boxu
v rozšířeném režimu (s opravami chyb LFO) a tytéž patche `.pat`: varianty
`IW <sada>` za variantami GF1. Vibrato a tremolo patchů i modulační kolečko
dělají LFO čipu. Ovladačové sady InterWave (`.FFF`/`.DAT`) a GM sada z ROM
karty `IWROM.BIN` zatím **nejsou** (chybí popis formátu).

**Potřebuje:** složku `gus/` na SD kartě (`[gus] path`), viz `gus/README.txt`:

| Soubor | Co to je |
|---|---|
| `*.cfg` | konfigurace TiMidity (`bank 0`, `drumset 0`, `dir`, `source`, volby `amp=`, `pan=`, `note=`, `keep=`, `strip=`). Doporučená sada **freepats** 2006-02-19 (GPL-2.0+, 26 MB archiv z Debianu `freepats_20060219.orig.tar.gz`, rozbaleno 33 MB): složka `freepats/` celá – `crude.cfg` (všechny programy GM, chybějící nahrazené podobnými) a `freepats.cfg` (jen 72 vlastních nástrojů), složky `Tone_000`, `Drum_000` |
| `ultrasnd.ini` | sada ovladače Gravis (`[Melodic Patches]`, `[Drum Patches]`), patche vedle nebo ve složce `midi/` – např. původní patche `ULTRASND\MIDI` vlastní karty |

Patche se **nikdy nedávají do gitu ani do `sdcard\`** (kromě sad s volnou
licencí, ani ty ale ACRSynth nedistribuuje). Bez sady zůstane engine v menu
jako „Missing GUS patches“, hint „.pat+cfg -> gus/“. Ve Windows patří soubory
do `out\win\gus\`.

**Tlačítka:** varianta = **sada patchů** (soubory `.cfg` / `.ini` řazené podle
názvu, při startu se načte první, která jde načíst) s čipem GF1, za nimi tytéž
sady s InterWave (`IW freepats` …); preset = program na **kanálu 1** (128
programů GM).

**Displej:** číslo a název programu kanálu 1, pod ním sada s počtem znějících
hlasů (x/hlasů čipu), vpravo úroveň výstupu.

**MIDI:** note on/off, program change, pitch bend (RPN 0 rozsah, RPN 1/2 jemné
a hrubé ladění), CC 1 (vibrato), 7, 10, 11, 64, 120, 121, 123; bicí na
**kanálu 10** (hrají na kořeni vzorku, pokud sada neurčí `note=`); GM / GS
reset a GM master volume. Banky (CC 0) se nepoužívají – jako ovladač Gravis.

**Nastavení:** `[gus] gain` (1,0), `path` (`gus`), `voices` (14–32, výchozí
24 = 25,7 kHz; jen GF1), `interwave` (`off`; `on` = při startu InterWave).

**Výběr enginu SysExem:** `F0 7D 03 2D F7`.

> **Stav (2026-12-19):** ověřeno host testem `tests/gus` se syntetickými
> patchi (GF1 86Boxu + přehrávač): A4 = 440 Hz ±0,4 Hz pro 14, 24 i 32 hlasů,
> smyčka, náběh a uvolnění obálky (ticho, volné hlasy), pitch bend, 8bitový
> vzorek bez znaménka s obousměrnou smyčkou, bicí, `ultrasnd.ini` i TiMidity
> `.cfg`, správa 1 MB RAM. **S freepats** (`freepats.cfg` i `crude.cfg`) zní
> všech 128 / 170 programů a bicích, demo GM má úroveň jako AWE32 (RMS 0,035).
> 32 hlasů < 1 % reálného času na PC → **odhad Pi 3 5–10 % jádra**
> (neověřeno). **Neověřeno: původní sada Gravis, Pi 3, poslech** (viz
> `TODO_GUS.md`).
>
> **InterWave (2026-12-21):** host test – 32 hlasů při 44,1 kHz, A4 440,14 Hz,
> úroveň jako GF1 (−0,6 dB), plynulé panorama, vibrato / kolečko ±46 centů a
> tremolo 5,7 dB z LFO čipu, 8 MB RAM; freepats zní celá (128/128). Zátěž
> 32 hlasů 2,1 % reálného času na PC (GF1 0,7 %) → **odhad Pi 3 15–25 %
> jádra**. Neověřeno na Pi ani poslechem.

---

## 46 · Paula (Amiga, vzorky z modulů MOD)

**Co to je:** Amiga (1985) měla zvukový čip **8364 Paula**: 4 kanály, které
přes DMA čtou 8bitové vzorky se znaménkem z chip RAM, hlasitost 0–64 a výšku
danou periodou v taktech barvy (PAL 3 546 895 Hz). Kanály 0 a 3 hrají vlevo,
1 a 2 vpravo, za výstupem je dolní propust (A500 RC 4,4 kHz) a přepínatelný
filtr „LED“ (3,3 kHz, 12 dB/okt.). Hudba na Amize se psala v trackerech
(ProTracker) do **modulů MOD**, které nesou skladbu i vzorky nástrojů. Engine
z nich bere **jen vzorky** a hraje je z MIDI: čip je vlastní emulace uživatele
z ACRComp (`ChipPaula`, podle Amiga Hardware Reference Manual), přehrávač
zapisuje registry jako replayer ProTrackeru (start vzorku, pak LC/LEN na
smyčku nebo ticho – smyčky hrají jako na Amize).

**Potřebuje:** podsložky ve složce `paula/` na SD kartě (`[paula] path`), viz
`paula/README.txt`: každá podsložka s moduly `*.mod` (nebo amigovské
`mod.*`) je jedna varianta. Načtou se **všechny vzorky všech modulů** složky
(až 256 modulů, 16 MB): prázdné a tiché vzorky se vynechají, stejné (data,
smyčka, finetune, hlasitost) se sloučí. Formáty: 31 vzorků se značkou `M.K.`,
`M!K!`, `FLT4`, `4CHN`, `xCHN`, `xxCH`, `OKTA`, `CD81` (vzorky mají všechny
stejný formát, 6/8kanálové moduly se liší jen šířkou vzorů) a staré moduly
Soundtrackeru s 15 vzorky. Moduly jsou autorská díla – **nikdy do gitu ani do
`sdcard\`**. Bez nich zůstane engine v menu jako „Missing MOD files“, hint
„.mod -> paula/<dir>/“. Ve Windows patří do `out\win\paula\<složka>\`.

**Tlačítka:** varianta = **složka modulů** (řazené podle názvu, při startu se
načte první se vzorky), preset = **vzorek** na kanálu 1 s názvem
„<modul>: <název vzorku>“ (název modulu zkrácený na 8 znaků, bez názvu vzorku
„#nn“). Názvy vzorků v modulech často nesou pozdravy a adresy autorů – tak to
na Amize bylo.

**Hraní:**
- Kanál MIDI hraje vzorek **bank select (CC 0) × 128 + program** – víc než
  128 vzorků je v dalších bankách.
- **Kanál 10 = bicí sada:** nota 36 (C2) = vzorek banky/programu kanálu 10,
  každá další klávesa další vzorek, vše v nativní výšce (perioda 428); vzorky
  bez smyčky dohrají celé.
- **Ladění:** vzorek s finetune 0 hraje svou nativní výšku (C-2 ProTrackeru,
  perioda 428 = 8 287 Hz) na notě `[paula] base_note` (výchozí **60 = C4**,
  jako C-5 FastTrackeru / OpenMPT). Hodnota 36 odpovídá názvům not
  ProTrackeru (C-1 = MIDI 24), ale pak se hraje hluboko na klaviatuře a nad
  ~MIDI 57 už výška neroste. Perioda je celé číslo jako v registru (vysoké
  noty mírně rozladěné) a pod 124 (limit DMA) výška neroste – jako na Amize.
- **Hlasitost** = hlasitost vzorku z modulu × velocity × CC 7 × CC 11,
  zaokrouhlená na registr VOL 0–64. Vzorky s hlasitostí 0 (skladba ji
  nastavuje efektem Cxx) hrají naplno.
- **Hlasy:** `[paula] voices` 4 = jedna Paula (věrně), 8/12/16 = víc čipů.
  Volný hlas, jinak se krade nejstarší. CC 10 (pan) pod 43 / nad 85 vybere
  levé (0+3) / pravé (1+2) kanály, jinak kterýkoli – stereo jako v trackeru.
- Paula nemá obálku: **note off vypne kanál hned** (cvaknutí patří k věci),
  CC 64 drží noty. Vzorek bez smyčky skončí sám a uvolní hlas.

**Displej:** název vzorku kanálu 1, pod ním složka, „LED“ při zapnutém filtru
a počet znějících hlasů / hlasů, vpravo úroveň výstupu.

**MIDI:** note on/off, program change, bank select (CC 0), pitch bend (RPN 0
rozsah, výchozí 2), CC 7, 10, 11, 64, **80 (filtr LED ≥ 64)**, 120, 121, 123;
GM / GS reset.

**Nastavení:** `[paula] gain` (1,0), `path` (`paula`), `voices` (4, 8, 12,
16; výchozí 4), `base_note` (60).

**Výběr enginu SysExem:** `F0 7D 03 2E F7`.

> **Stav (2026-12-20):** ověřeno host testem `tests/paula` (syntetické moduly
> M.K. / 15 vzorků / 8CHN, sloučení a vynechání vzorků, A4 = 440,9 Hz
> s periodou 254, oktáva, finetune, pitch bend, smyčka a konec vzorku bez
> smyčky, 4 hlasy s krádeží, strana podle CC 10, 16 hlasů, bicí, filtr LED
> −14,8 dB na 7 kHz) a se 4 testovacími moduly z modarchive.org (61 vzorků,
> 614 kB, ukázka `paula_demo.wav` RMS 0,06). 16 hlasů 0,7 % reálného času na
> PC → **odhad Pi 3 pod 5 % jádra** (neověřeno). **Neověřeno: Pi 3, poslech
> ve Windows exe** (viz `TODO_PAULA.md`).

---

## 47 · LinnDrum (Linn LM-2, obvody z MAME)

**Co to je:** LinnDrum LM-2 (1982) od Rogera Linna, bicí automat se
vzorky skutečných bicích v EPROM (8 bitů, kompandovaný DAC-76). Každá
skupina zvuků má vlastní obvod: osm „mux“ zvuků (basový buben, hi-hat, ride,
crash, cabasa, tamburína, tleskání, kravský zvon) sdílí jeden takt, virbl a
sidestick mají vlastní laditelný takt, tomy a kongy pět výšek a napětím
řízený filtr CEM3320 s obálkou (stejně jako basový buben), hi-hat VCA
CEM3360 s nastavitelnou délkou. Engine je **port zvukové části z MAME**
(`linndrum_audio_device`, BSD-3, „imperfect sound“) – firmware a sekvencer
se neemulují, noty z MIDI zapisují přímo do latchů obvodů.

**Potřebuje:** vlastní dumpy **vzorkových EPROM** ve složce `linndrum/` na
SD kartě (`[linndrum] path`), jména souborů a CRC32 podle sady `linndrum`
v MAME, viz `linndrum/README.txt` (28 souborů po 4 kB; cabasa, tleskání a
basový buben nemají v MAME dump – bez nich mlčí). Firmware není potřeba.
EPROM nejsou volně šiřitelné – **nikdy do gitu ani do `sdcard\`**. Bez nich
zůstane engine v menu jako „Missing LinnDrum ROMs“, hint „EPROMs ->
linndrum/“; log vypíše chybějící soubory. Ve Windows patří do
`out\win\linndrum\`.

**Tlačítka:** varianta = sada EPROM (jedna, „LM-2 ROMs“), preset = **kit**:
0 „GM kit“ (GM mapa bicích, vše uprostřed), 1 „GM stereo kit“ (totéž
rozestavené ve stereu z pohledu bubeníka), 2 „LinnDrum keys“ (nota 36 + n =
n-tý zvuk panelu: Bass 1/2, Snare 1–3, Sidestick, Hihat 1/2/open, tomy,
Ride 1/2, Crash, Cabasa 1/2, Tamb 1/2, kongy, Cowbell, Claps).

**Hraní:**
- Kanál `[linndrum] channel` (výchozí **10**, 0 = všechny kanály).
- **Velocity** jako na originálu jen ve stupních: ≥ 64 hlasitější varianta
  („1“), méně tišší („2“, dělič hlasitosti v obvodu); virbl má 3 úrovně
  (≥ 96 / ≥ 48 / méně). Tleskání a zvon mají jednu hlasitost.
- GM mapa: 35/36 bass, 37 sidestick, 38/40 snare, 39 claps, 41/43 lo tom,
  45/47 mid tom, 48/50 hi tom, 42 hi-hat zavřený, 44 pedál, 46 otevřený,
  49/52/55/57 crash, 51/53/59 ride, 54 tamburína, 56 zvon, 62/63 hi konga,
  64 lo konga, 69/70 cabasa.
- Úder znovu spustí vzorek od začátku; zavřený hi-hat dusí otevřený.

**Displej:** kit, pod ním poslední zahraný zvuk a počet hrajících jader
(z 10), vpravo úroveň výstupu.

**MIDI:** note on, program change (kit), CC 7 (master), 120; na všech
kanálech CC 102–109 trimry (snare, hi / mid / lo tom, hi / lo konga, délka
hi-hatu, takt mux = ladění ostatních zvuků), CC 110–117 hlasitosti
skupin mixpultu (bass, snare, sidestick, hi-hat, tomy, činely, kongy,
perkuse), CC 118 master; GM / GS reset vrátí trimry a mixpult.

**Nastavení:** `[linndrum] gain` (1,0), `path` (`linndrum`), `channel`
(10), `preset` (0).

**Výběr enginu SysExem:** `F0 7D 03 2F F7`.

> **Stav (2026-12-20):** ověřeno host testem `tests/linndrum` se
> syntetickými vzorky (DAC-76, takty jader jako v MAME – mux 24,8 kHz,
> snare 23,3 kHz –, výšky, konce vzorků, dělič hlasitosti, 3 úrovně virblu,
> hi-hat a jeho dušení, VCF basu, kity, táhla). Všech 10 jader 2,1 % jádra
> PC → **odhad Pi 3 15–30 %** při všech hlasech najednou. **Neověřeno:
> skutečné EPROM, Pi 3, poslech ve Windows exe** (viz `TODO_LINNDRUM.md`).

---

## 48 · DMX (Oberheim DMX, obvody z MAME)

**Co to je:** Oberheim DMX (1981), bicí automat se vzorky skutečných bicích
v EPROM (8 bitů, kompandovaný DAC-76). Osm hlasových karet (bas, virbl,
hi-hat, malé tomy, velké tomy, perkuse 1, perkuse 2, činel) má každá vlastní
EPROM, takt 555, obálku doznění a trojici filtrů Sallen-Key. Karta se
spouští ve třech režimech: ty mění hlasitost (proud DAC), výšku tomů, délku
hi-hatu a u perkusí a činelu polovinu EPROM (rimshot / tamburína, crash /
ride). Engine je **port zvukové části z MAME** (`dmx_voice_card_device`,
BSD-3) – firmware a sekvencer se neemulují, noty z MIDI spouštějí karty
přímo.

**Potřebuje:** vlastní dumpy **15 vzorkových EPROM** ve složce `dmx/` na SD
kartě (`[dmx] path`), jména souborů a CRC32 podle sady `obdmx` v MAME, viz
`dmx/README.txt` (15 souborů po 4 kB, činel z 8 čipů). Firmware není potřeba.
EPROM nejsou volně šiřitelné – **nikdy do gitu ani do `sdcard\`**. Bez nich
zůstane engine v menu jako „Missing DMX ROMs“, hint „EPROMs -> dmx/“; log
vypíše chybějící soubory. Ve Windows patří do `out\win\dmx\`.

**Tlačítka:** varianta = sada EPROM (jedna, „DMX ROMs“), preset = **kit**:
0 „GM kit“ (GM mapa bicích, mono výstup), 1 „GM stereo kit“ (totéž s pevným
panoramatem karet DMX), 2 „DMX keys“ (nota 36 + n = n-tý zvuk panelu: Bass
1–3, Snare 1–3, Hihat Closed / Accent / Open, Tom 1–6, Ride 1/2, Crash,
Tamb 1/2, Rimshot, Shake 1/2, Claps).

**Hraní:**
- Kanál `[dmx] channel` (výchozí **10**, 0 = všechny kanály).
- **Velocity** jen ve stupních jako na originálu: bas a virbl ≥ 96 → „3“
  (plná hlasitost), ≥ 48 → „2“, jinak „1“; zavřený hi-hat ≥ 96 Accent (delší);
  ride, tamburína a shaker ≥ 64 varianta „2“.
- GM mapa: 35/36 bass, 37 rimshot, 38/40 snare, 39 claps, tomy 50/48/47/45/
  43/41 = Tom 1–6 (1 nejvyšší), 42 hi-hat zavřený, 44 pedál, 46 otevřený,
  49/52/55/57 crash, 51/59 ride, 53 Ride 2, 54 tamburína, 69/70/82 shaker.
- Karty jsou jednohlasé: úder znovu spustí vzorek od začátku, zavřený
  hi-hat utne otevřený, tom téže karty utne předchozí.
- **Předpoklad:** číslo tlačítka = režim spuštění karty (1 nejtišší, 3 plná
  hlasitost); u firmwaru neověřeno.

**Displej:** kit, pod ním poslední zahraný zvuk a počet hrajících karet
(z 8), vpravo úroveň výstupu.

**MIDI:** note on, program change (kit), CC 7 (master), 120; na všech
kanálech CC 102–109 trimry PITCH ADJ. (bas, snare, hi-hat, tom 1, tom 2,
činel, perkuse 1, perkuse 2), CC 110–117 táhla hlasitosti ve stejném pořadí,
CC 118 master; GM / GS reset vrátí trimry a táhla.

**Nastavení:** `[dmx] gain` (1,0), `path` (`dmx`), `channel` (10),
`preset` (0).

**Výběr enginu SysExem:** `F0 7D 03 30 F7`.

> **Stav (2026-12-20):** ověřeno host testem `tests/dmx` se syntetickými
> vzorky (takty 555 jako v MAME – 27,2 kHz, virbl 40,8 kHz –, výšky tomů
> podle režimu, hlasitosti režimů v poměru proudu DAC, doznění basu a
> hi-hatu, poloviny EPROM, konce vzorků, stereo, táhla). Všech 8 karet 2,0 %
> jádra PC → **odhad Pi 3 15–30 %** při všech kartách najednou.
> **Neověřeno: skutečné EPROM, Pi 3, poslech ve Windows exe** (viz
> `TODO_DMX.md`).

---

## 49 · Speech (zpívající řečové čipy)

**Co to je:** Na začátku 80. let mluvily hračky, počítače a automaty pomocí
řečových čipů. Engine je nechává **zpívat z MIDI**: každá nota zazpívá další
slabiku fráze ve výšce noty. Čipy jsou porty z MAME (BSD-3, přes ACRComp):
- **GI SP0256-AL2** (Narrator, Intellivoice, Currah µSpeech): 59 alofonů
  z vnitřní ROM, LPC filtr 12 pólů, 10 kHz;
- **Votrax SC-01-A** (Votrax Type 'N Talk, automaty Gottlieb): 64 fonémů,
  analogový formantový model, 40 kHz;
- **TMS5220** (TI-99/4A, BBC Micro, Atari) a **TMS5100** (Speak & Spell): LPC
  10 pólů, 8 kHz – rámce si engine počítá sám z tabulky formantů;
- **Philips MEA 8000** (Thomson, Amstrad): 4 formanty, 8 kHz, rámce také
  z formantů.

**Potřebuje:** SP0256-AL2 a Votrax hrají z ROM čipu, která se nedistribuuje:
`speech/sp0256-al2.bin` (2048 B, CRC32 `b504ac15`) a `speech/sc01a.bin` (512 B,
`fc416227`) na SD kartě (`[speech] path`, viz `speech/README.txt`), ve Windows
v `out\win\speech\`. Čip bez ROM se ve variantách vynechá. TMS5220, TMS5100
a MEA 8000 nepotřebují nic, engine je tedy vždy dostupný.

**Tlačítka:** varianta = **čip**, preset = **fráze**: Aah, Ooh, La, Do Re Mi,
Hello world, One two three, ACR Synth, Daisy Bell, Vowels, Robot a SysEx text.

**Hraní:**
- **Mono, poslední klávesa vede.** Každý stisk zazpívá další slabiku (na
  konci fráze znovu od začátku); samohláska zní, dokud je klávesa dole, konec
  slabiky (koncové souhlásky, druhá část dvojhlásky) přijde při uvolnění.
  Puštění zpět na drženou klávesu změní jen výšku (legato), novou slabiku
  nezačne.
- **Režim věta** (CC 102 ≥ 64): každá nota odříká celou frázi v její výšce.
  CC 103 ≥ 64 vrátí frázi na začátek.
- **Výška:** A4 = 440 Hz na všech čipech (výšku čipu dorovná převzorkování),
  pitch bend (výchozí ±2), glide CC 5, vibrato mod wheel (CC 1) a CC 76 / 77
  / 78 (rychlost 1–10 Hz, hloubka, zpoždění 0–2 s). CC 74 posune formanty
  (hlas menší / větší), CC 71 zatlumí výšky.
- **Hlasitost** = velocity × CC 7 × CC 11, CC 64 drží notu.
- **Vlastní text:** SysEx `F0 7D 20 <fonémy SAM v ASCII> F7` (max. 255 znaků)
  přepíše preset „SysEx text“ a vybere ho. Fonémy SAM: samohlásky IY IH EH AE
  AA AH AO UH AX IX ER UX OH, dvojhlásky EY AY OY AW OW UW, slabikotvorné UL UM UN, souhlásky R L W WX
  WH Y YX RX LX /X DX Q, M N NX, B D G GX J, P T K KX CH, F TH S SH /H, V DH Z ZH;
  mezera = slovo, `-` = hranice slabiky, číslice 1–8 = přízvuk, `.` `,` `?`
  pauza (v režimu věta). Neznámý foném → text se odmítne (log).

**Displej:** název fráze, pod ním čip, číslo slabiky (nebo „speak“) a nota.

**MIDI:** note on/off, program change (fráze), pitch bend, CC 1, 5, 7, 11, 64,
71, 74, 76, 77, 78, 102, 103, 120, 121, 123; SysEx textu.

**Nastavení:** `[speech] gain` (1,0), `channel` (0 = všechny), `variant`
(0 = první dostupný čip, 1–5), `preset` (1–11), `pitch_bend_range` (2),
`path` (`speech`).

**Výběr enginu SysExem:** `F0 7D 03 31 F7`.

> **Stav (2026-12-20):** ověřeno host testem `tests/speech` (všechny fráze na
> všech čipech zní, bez NaN a ořezu, ladění not A2–A5 a pitch bendu do ±0,2
> centu, F1 samohlásky AA nad IY, Daisy Bell zazpívaná do WAV). Zátěž na PC
> 0,1–1,8 % jádra → **odhad Pi 3 do ~28 % jádra (Votrax)**, neověřeno.
> **Neověřeno: Pi 3, poslech ve Windows exe** (viz `TODO_SPEECH.md`).

---

## 50 · SNES (Super Nintendo S-DSP, vzorky BRR v 64 KB)

**Co to je:** zvuk Super Nintenda (1990) dělal modul S-SMP: procesor SPC700,
**64 KB audio RAM** (ARAM) a čip **S-DSP** s 8 hlasy. Hlasy hrají vzorky
komprimované formátem **BRR** (9 bajtů na 16 vzorků, 4 předpovědní filtry),
mají obálku ADSR nebo GAIN, výšku registrem PITCH (0x1000 = 32 kHz),
generátor šumu a společné **echo** se zpožděním až 240 ms, zpětnou vazbou a
8krokovým filtrem FIR. Všechno – program, vzorky i echo buffer – se muselo
vejít do 64 KB, odtud typický „SNES zvuk“: krátké vzorky s nízkým
kmitočtem, smyčky a hodně echa. Engine emuluje S-DSP knihovnou **blargg
snes_spc 0.9.0** (LGPL-2.1+); místo SPC700 zapisuje registry přímo MIDI
přehrávač ACRSynth a ARAM spravuje sám.

**Potřebuje:** nic – vestavěná sada hraje vždy. Volitelně SoundFonty (`.sf2`)
ve složce `snes/` (`[snes] path`) a jejích podsložkách, k tomu se nabízejí
i SoundFonty ze `soundfonts/` (viz `snes/README.txt`). Nejlépe znějí malé
GM SoundFonty (1–8 MB). Ve Windows patří do `out\win\snes\` nebo
`out\win\soundfonts\`.

**Tlačítka:** varianta = **zdroj vzorků**: „Built-in“ (syntetické vlny, bicí
ze šumu) a pak SoundFonty podle názvu. Výběr SoundFontu ho **převede do BRR**
(na PC pod 1 s, na Pi pár sekund; mezitím hraje předchozí sada). Preset =
**program GM kanálu 1** (128 programů s názvy ze SoundFontu nebo GM).

**Jak se GM vejde do 64 KB:** z SoundFontu se bere **jeden vzorek na rodinu
GM** (16 rodin po 8 programech: piano, chromatické perkuse, varhany, kytary,
basy, smyčce, soubory, žestě, plátky, flétny, sólo, plochy, efekty,
etnické, perkusní, zvukové efekty) a **11 skupin bicích** (kopák, snare,
rimshot, tlesk, tomy, hi-hat zavřený / otevřený, crash, ride, tamburína,
kravský zvonec). Programy rodiny sdílejí vzorek, ale mají vlastní obálku,
hlasitost a název. Vzorky se převzorkují a zkrátí, dokud se nevejdou
(nejvyšší kmitočet 32 kHz → až 4 kHz, část před smyčkou ≤ 1 s, smyčka
≤ 0,5 s, bez smyčky ≤ 1 s, pak kratší); smyčky se zarovnají na bloky BRR,
dlouhé vzorky dostanou krátkou smyčku. Echo si rezervuje svůj díl
(`echo_delay`): výchozí 64 ms = 8 KB, vzorkům zbývá 56,8 KB.

**Hraní:**
- 8 hlasů pro všech 16 kanálů MIDI (kradení: stejná nota → volný →
  nejtišší uvolněný → nejstarší), kanál 10 bicí.
- Pitch bend (RPN 0, výchozí ±2), jemné a hrubé ladění (RPN 1/2), vibrato
  modulačním kolečkem (CC 1), hlasitost, expression, panorama, sustain.
- **Echo čipu:** CC 91 = poslání kanálu do echa (EON) a úroveň echa (EVOL),
  CC 80 = zpoždění (0 až `echo_delay`, po 16 ms), CC 81 = zpětná vazba,
  CC 82 = filtr FIR (4 předvolby ovladače Nintendo: flat, low-pass,
  high-pass, band-pass). Výchozí poslání 40, filtr low-pass.
- Program „zvukové efekty“ vestavěné sady hraje šumový generátor čipu.

**Displej:** program kanálu 1, pod ním zdroj vzorků, zpoždění echa (ms) a
počet znějících hlasů / 8, vpravo úroveň výstupu.

**MIDI:** note on/off, program change, pitch bend, CC 1, 7, 10, 11, 64, 80,
81, 82, 91, RPN 0/1/2, CC 120, 121, 123–127; GM / GS reset, GM master volume.

**Nastavení:** `[snes] gain` (1,0), `path` (`snes`), `echo_delay` (0–15,
výchozí 4 = 64 ms), `echo_feedback` (−128–127, výchozí 56), `echo_filter`
(0–3, výchozí 1 = low-pass).

**Výběr enginu SysExem:** `F0 7D 03 32 F7`.

> **Stav (2026-12-20):** ověřeno host testem `tests/snes` (kodér BRR: sinus
> SNR 45 dB, šum 23 dB, příznaky smyčky; vestavěná sada přes skutečný S-DSP:
> A4 = 439,94 Hz, pitch bend, 8 hlasů s kradením, uvolnění hlasů, echo,
> hi-hat exkluzivně; převod 5 SoundFontů – TimGM6mb, Creative 1 MB GM, Super
> Nintendo Unofficial, GeneralUser GS, Roland SC-55 – vždy 25–27 vzorků do
> 53–54 KB s echem 64 ms i do 34 KB s echem 240 ms, převod 0,3–0,7 s na PC).
> Zátěž 2–4 % reálného času na PC → **odhad Pi 3 asi 25–50 % jádra**
> (neověřeno). **Neověřeno: Pi 3, poslech ve Windows exe** (viz
> `TODO_SNES.md`).

---

## 51 · Pico (D-50, M1, Solina, Prophet VS, JV-880, Juno-60, reface DX, reface CP, OB-X, reface YC, Mellotron, RD, Minimoog – PicoVintageSynthCollection)

**Co to je:** jeden engine s nástroji kolekce **PicoVintageSynthCollection**
(Michi71, GPL-3.0+): **Roland D-50**, **Korg M1**, **ARP Solina String
Ensemble**, **Sequential Prophet VS**, **Roland JV-880** (oba od 2026-12-22) a **Roland
Juno-60**, **Yamaha reface DX**, **Yamaha reface CP**, **Oberheim OB-X**, **Yamaha reface YC**, **Mellotron M400S**, **Roland MKS-20 / MK-80** (RD) a **Moog Minimoog Model D** (od 2026-12-23). Do 2026-12-21 to byly
enginy 51, 56 a 57.
V paměti je vždy jen **vybraný nástroj** (RAM a CPU Pi 3); přepnutí na jiný
nástroj starý uvolní a nový inicializuje (načte ROM).

**Tlačítka:** varianta = **nástroj**; vybraný nástroj je ve variantách
rozvinutý do svých variant (banky D-50, M1, VS a JV-880, charakter Soliny); při hrající
Solině jsou varianty „D-50“, „M1“, „Solina“, „Solina String Machine“, „Solina
Phaser“, „Solina Mono 1974“, „Prophet VS“, „JV-880“, „Juno-60“, „reface DX“ (banky `.syx`), „reface CP“, „OB-X“ (kategorie patchů), „reface YC“, „Mellotron“, „RD“ a „Minimoog“. Preset = program vybraného nástroje.
Návrat k nástroji obnoví jeho poslední variantu a preset (do dalšího startu).
Nástroj bez ROM zůstane ve variantách jako „D-50 N/A“ / „M1 N/A“ / „JV-880 N/A“, hraje ticho
a místo presetu ukáže, co nahrát a kam.

**Start:** nástroj z `[pico] instrument` (`solina`, `d50`, `m1`, `prophetvs`, `jv880`, `juno60`, `refacedx`, `refacecp`, `obx`, `refaceyc`, `mellotron`, `rd`, `minimoog`); když nejde
(chybí ROM), hraje **Solina** (bez dat, hraje vždy). Staré hodnoty
`default_synth = d50 | m1 | solina` vyberou Pico s daným nástrojem.

**Knoby a táhla:** profil podle nástroje (tabulka „Knoby a táhla MIDI
klávesnice“: Pico D-50 / M1 / Solina / Prophet VS / JV-880 / Juno-60 / reface DX / reface CP / OB-X / reface YC / Mellotron / RD / Minimoog).

**Nastavení:** jedna sekce `[pico]`: `instrument` a klíče nástrojů s prefixem
`d50_`, `m1_`, `solina_`, `prophetvs_`, `jv880_`, `juno60_`, `refacedx_`, `refacecp_`, `obx_`, `refaceyc_`, `mellotron_`, `rd_`, `minimoog_` (níž). Data na SD kartě zůstala (`d50/`, `m1/`),
banky VS jsou v `prophetvs/`, ROM JV-880 ve stejné složce `jv880/` jako pro engine JV-880.

**Výběr enginu SysExem:** `F0 7D 03 33 F7` (51). Rozhraní nástroje, přidání
dalšího a podrobnosti: `docs/README_PICO.md`.

### D-50 (Roland D-50, LA syntéza)

**Co to je:** Roland D-50 (1987) zavedl **lineární aritmetickou syntézu**:
krátké vzorky PCM (útoky, smyčky) se kombinují se syntetickými vlnami
s filtrem. Hlas má 4 **parciály** – 2 horního a 2 dolního tónu; parciál je
syntetický (pila / obdélník s PWM, filtr TVF s rezonancí, obálky TVA / TVF /
TVP, LFO) nebo PCM (100 vzorků z ROM D-50). Dvojice parciálů tónu hraje
v jedné ze 7 **struktur** (S+S, S*S, P+S, P*S, S*P, P+P, P*P; `*` = kruhový
modulátor), za tím EQ, chorus (8 typů) a reverb (32 typů). Engine je
**PicoFaceD5** (Michael Fischer, PicoVintageSynthCollection, GPL-3.0+): DSP
jádro jako hlavičky C++17 beze změny, místo jeho obalu pro Pico SDK vlastní
`CD50Core` (MIDI, SysEx, banky, dekódování ROM) a `CD50Synth`.

**Potřebuje:** PCM ROM vlastního D-50 ve složce `d50/` na SD kartě
(`[pico] d50_path`), viz `d50/README.txt`: IC30 PCM A (256 kB, CRC32 `1461C0FB`)
a IC29 PCM B (256 kB, `E50599BF`), nebo obě za sebou (512 kB, `E2AED2D9`).
Soubory se poznají podle obsahu, název je libovolný; zdvojené výpisy se
složí. **Programová EPROM není potřeba.** ROM se při startu dekóduje
(log2 → 16 bitů, 512 kB RAM). Bez ROM zůstane D-50 ve variantách Pico jako „D-50 N/A“
s presetem „PCM ROMs -> d50/“ (důvod „Missing D-50 PCM ROMs“ v logu). ROM nejsou šiřitelné – **nikdy do
gitu ani do `sdcard\`**. Ve Windows patří do `out\win\d50\`.

**Tlačítka:** varianta (v Pico „D-50 …“) = **banka patchů** – SysEx bulk dump `*.syx` (64
patchů, DT1 do paměti patchů od 02-00-00) ze stejné složky, řazené podle
názvu, nejvýš 32; bez bank jedna varianta „Presets“ s 8 vestavěnými presety
PicoFaceD5 (Fantasia, Glass Voices, Soft Pad, Bell Ring, Steel Pluck, Breath
Choir, Digital Bass, Sweep Lead – vlastní zvuky autora, ne tovární patche
Rolandu). Preset = **patch 1–64** s názvem z patche.

**Hraní:**
- `[pico] d50_channel` 0 = omni, 1–16; D-50 je monotimbrální.
- **Hlasy:** `[pico] d50_voices` (16) not u patche s jedním tónem, jinak polovina
  na tón (jako D-50: 16 / 8); při plném počtu se ukončí nejstarší držená nota.
- **Governor** (z PicoFaceD5): nad 92 % zátěže bloku se v každém bloku ukončí
  nejdéle doznívající uvolněný hlas, nad 86 % jednou za 6 bloků.
- Engine počítá na **32 kHz** (vzorky D-50 i délky linek efektů PicoFaceD5)
  a výstup se převzorkuje (Hermite) na kmitočet výstupu; soft limiter.
- **Cutoff / rezonance** (CC 74 / 71) posouvají filtr TVF všech syntetických
  parciálů patche, 64 = jak je v patchi.

**Displej:** název patche, pod ním banka, struktura horního tónu a hlasy
(znějící / max), vpravo úroveň výstupu.

**MIDI:** note on/off, pitch bend (RPN 0, výchozí ±2, max 12), channel
aftertouch, program change, bank select (CC 0 = banka), CC 1, 5 (portamento),
7, 8 (balance tónů), 11, 12 (typ reverbu), 64, 65 (portamento), 71, 74, 76
(rychlost chorusu), 91, 93, 120, 121, 123. **SysEx D-50** DT1
(`F0 41 dev 14 12 …`, libovolné device ID): dočasná oblast (00-00-00) mění
hraný patch, paměť patchů (02-00-00 …) patch banky v RAM (do dalšího startu).
RQ1 se nepodporuje (bez MIDI výstupu).

**Nastavení:** `[pico] d50_gain` (1,0), `d50_path` (`d50`), `d50_channel` (0),
`d50_voices` (1–16, výchozí 16).

**Výběr:** engine Pico (`F0 7D 03 33 F7`) a varianta „D-50 …“, po startu `[pico] instrument = d50`.

> **Stav (2026-12-20):** ověřeno host testem `tests/d50` bez ROM (presety,
> A4 = 440,2 Hz, pitch bend, 16 hlasů, cutoff), se syntetickými bankami
> `.syx` (kontrolní součet, rozsahy, bank select, DT1 do dočasné oblasti
> a paměti patchů) a s falešnou ROM (dekodér ±0,0001); kontrola překladu
> pro aarch64 (Windows build až po sloučení v hlavní session). 16 hlasů 10–16 % reálného času na PC → **odhad Pi 3
> 100–140 % jádra, nejisté – nutné změřit**, proto governor a `voices`.
> **Neověřeno: Windows build a exe, Pi 3, skutečná ROM a banky** (viz
> `README_PICO.md`, `TODO_PICO.md`).

### M1 (Korg M1, PicoFaceM1)

**Co to je:** Korg M1 (1988) je „AI“ syntezátor (Advanced Integrated): 4 MB
16bitových PCM multisamplů a vln DWGS, za každým oscilátorem digitální filtr
**VDF** (čipy MB87404) a zesilovač **VDA**, softwarové obálky a MG, 16 hlasů a
efektový procesor **MDE** se 2 efekty z 33 typů. Programy (Single, Double se
dvěma oscilátory, Drums z bicích sad) a **kombinace** až 8 timbrů s rozsahy
kláves a velocity. Engine je **PicoFaceM1** z kolekce PicoVintageSynthCollection
(Michi71, GPL-3.0+): ne emulace CPU, ale vlastní implementace podle disassembly
OS M1 Rev 19, která čte **všechny tabulky z ROM** (multisamply, jádro
interpolace IC30, koeficienty VDF, obálky, MG, rychlost, panorama, koeficienty
efektů, tovární programy). Engine běží na 31 250 Hz jako M1; ACRSynth
převzorkuje na výstup (Kaiser 32 bodů). Podrobnosti, co je podle firmwaru a co
je odhad: `docs/README_PICO.md`.

**Potřebuje:** soubor **`m1rom.bin`** ve složce `m1/` na SD kartě (`[pico] m1_path`),
převedený jednou na PC z **vlastních ROM M1** (`IC36`–`IC43` PCM, `IC30`,
dvě poloviny OS Rev 19, tovární `M1preld.syx`) nástrojem
`tools\m1_extract\m1_make_sd.py` (Python 3, původní konvertor PicoFaceM1),
viz `m1/README.txt`. ROM ani `m1rom.bin` **nikdy do gitu ani do `sdcard\`**.
Bez souboru zůstane M1 ve variantách Pico jako „M1 N/A“ s presetem
„m1rom.bin -> m1/“. Ve Windows patří do `out\win\m1\`.

**Tlačítka:** varianta (v Pico „M1 …“) = **banka**: „Factory“ (preload z `m1rom.bin`) a dál
soubory `*.syx` ze složky `m1/` (ALL DATA, ALL PROGRAM, ALL COMBINATION, i víc
zpráv v souboru; chybějící části z továrních). Preset = **P00–P99** programy a
**C00–C99** kombinace s názvy z paměti.

**Hraní:**
- Všechny MIDI kanály hrají M1 (omni, jako PicoFaceM1); timbry kombinací jsou
  na globálním kanálu (tak jsou všechny tovární kombinace).
- **Program change** vybírá program; po **CC 0 = 1** kombinaci (CC 0 = 0 zpět
  na programy).
- Joystick M1: **pitch bend** = X (rozsah podle programu), **CC 1** = +Y
  (vibrato), **CC 2** = −Y (VDF MG), **aftertouch** kanálu, **CC 64** damper,
  **CC 65** rotary speaker pomalu / rychle (efekt Rotary SP).
- **Knoby** (jen režim programu, engine hraje program z kopie): CC 74 cutoff,
  71 VDF EG intensity, 73 náběh VDA, 72 uvolnění VDA – posun kolem hodnoty
  programu (64 = beze změny, ±99) pro oba oscilátory; program change vrátí
  uložené hodnoty.
- **CC 7** hlasitost, 120 / 121 / 123, System Reset. Global z banky: master
  tune, key transpose, ladění (Equal Temp 1/2, Pure Major/Minor, User).
- **SysEx Korg M1** (`F0 42 3n 19 …`): dump programu (40h) a kombinace (49h)
  se hned hraje (název „P** …“ / „C** …“); GLOBAL (51h) do paměti. Bankové
  dumpy (14–50 kB) jsou větší než buffer SysExu (6 400 B) – jen jako `.syx`
  na SD kartě.

**Displej:** program / kombinace, pod ním banka a znějící / povolené hlasy,
vpravo úroveň výstupu.

**Nastavení:** `[pico] m1_gain` (1,0), `m1_path` (`m1`), `m1_voices` (1–16, výchozí 16).

**Výběr:** engine Pico (`F0 7D 03 33 F7`) a varianta „M1 …“, po startu `[pico] instrument = m1`.

> **Stav (2026-12-20):** bez ROM ověřeno host testem `tests/m1` se syntetickým
> obrazem z konvertoru (rozložení všech 7 832 hodnot efektových tabulek, A4
> 440,54 Hz = vzorek 440 Hz + 2,3 centu firmwaru, převzorkování na 48 kHz,
> 16 hlasů a krádež, limit hlasů, Double, bicí, dělení klaviatury kombinace,
> SysEx dump programu, banka ALL PROGRAM 16 350 B, knob cutoff). 16 hlasů bez
> efektů ~4,4 % reálného času na PC → **odhad Pi 3 15–25 % jádra s efekty**
> (neověřeno). **Neověřeno: s ROM (věrnost, efekty, 200 presetů), Pi 3,
> poslech ve Windows exe** (viz `TODO_PICO.md`).

### Solina (ARP / Eminent String Ensemble, PicoFaceSM)

**Co to je:** ARP Solina String Ensemble (Eminent, 1974) je „string machine“:
ne polyfonní syntezátor, ale varhany s **děličkou kmitočtu**. Jediný hlavní
oscilátor a děličky dávají všem 49 klávesám pilu fázově svázanou (mezi hlasy
není rozladění), registry jsou **filtrové odbočky** – Viola 8′ / Violin 4′
(Gate Output Circuit), Trumpet 8′ / Horn 4′ (Formant Circuit), Cello 8′ /
Contrabass 16′ (basová sekce, jen nejnižší tón dolních dvou oktáv). Veškerý
pohyb zvuku dělá **ensemble**: tři linky BBD kolem 5 ms modulované rychlým
(tremolo) a pomalým (chorus) LFO, každé ve třech fázích po 120°. Engine je
**PicoFaceSM** z kolekce PicoVintageSynthCollection (Michi71, GPL-3.0+), postavený
podle schémat ARP; modely filtrů, tvarovače a ensemble převzal z projektu
**string-machine** (Jean Pierre Cimalando, BSL-1.0). Podrobnosti a odchylky od
originálu: `docs/README_PICO.md`.

**Potřebuje:** nic (bez ROM a souborů). Vzorkovací kmitočet nejvýš 48 kHz
(jinak „Sample rate > 48 kHz“).

**Tlačítka:** varianta (v Pico „Solina …“) = **charakter ensemble**: „Solina“ (kalibrace
PicoFaceSM: jemné tremolo, šíře 0,7), „String Machine“ (kalibrace string-machine:
hlubší tremolo, rekonstrukční filtr podle schématu, plná šíře), „Solina Phaser“
(phaser remaku Behringer) a „Mono 1974“ (mono jako originál). Preset =
**registrace** předního panelu (registry, Bass Volume, Crescendo, Sustain,
Volume): Violin, Viola+Violin, Full Strings, Cello+Viola, Brass, Strings+Brass,
Contrabass, Slow Swell (8 programů PicoFaceSM), Cello+Bass, Viola+Horn.
Přepnutí varianty registraci nemění; preset vrátí kalibraci varianty (zruší
posuny knobů ensemble a tónu).

**Hraní:**
- Kanál podle `[pico] solina_channel` (0 = všechny). Bez dynamiky (brána originálu
  je jen otevřená / zavřená), plně polyfonní; basová sekce hraje jen nejnižší
  drženou klávesu C2–B3.
- **Program change** vybírá preset (čísla se opakují po 10), **pitch bend**
  ladí hlavní oscilátor (±2 půltóny, celá dělička), **CC 64** sustain pedál.
- **Knoby:** CC 73 crescendo (5 ms–1,5 s), 72 sustain (20 ms–4 s), 93 hloubka
  ensemble (0 = ensemble vypnutý, jako tlačítko originálu), 76 rychlost
  ensemble (0,3–0,9 Hz), 92 / 77 hloubka / rychlost tremola (3–9 Hz), 74 tón
  (posun filtrů smyčců i formantu žesťů ±20 půltónů, 64 = originál), 94 šíře
  sterea, 95 phaser (0 = vypnuto, jinak barva).
- **Táhla:** CC 102–107 **úrovně registrů** Contrabass, Cello, Viola, Violin,
  Trumpet, Horn (originál má tlačítka, 127 = zapnuto jako originál), 108 Bass
  Volume, 11 expression, 7 hlasitost.
- CC 120 / 121 / 123, System Reset.

**Displej:** preset, pod ním varianta a počet znějících kláves, vpravo úroveň
výstupu.

**Nastavení:** `[pico] solina_gain` (1,0), `solina_channel` (0), `solina_variant`
(1–4, výchozí 1), `solina_preset` (1–10, výchozí 3 Full Strings).

**Výběr:** engine Pico (`F0 7D 03 33 F7`) a varianta „Solina …“; výchozí nástroj (`[pico] instrument = solina`).

> **Stav (2026-12-20):** ověřeno host testem `tests/solina` (A4 = 439,997 Hz,
> Violin 4′ = 879,99 Hz, pitch bend, 49 kláves bez NaN a přetečení ve všech
> variantách, crescendo 5 ms / 0,84 s, sustain 0,05 / 3 s, ensemble hýbe pásmem
> 1–4 kHz o 1,2 dB oproti 0,17 dB bez něj, Mono 1974 korelace L/R 1,00, úrovně
> presetů −23 až −16 dBFS RMS akordu) a překladem pro aarch64. Zátěž na PC
> 2,1 % jádra (10 kláves, 6 registrů, phaser), 4,7 % (49 kláves) → **odhad Pi 3
> 20–50 % jádra** (neověřeno). **Neověřeno: Pi 3, poslech ve Windows exe**
> (viz `TODO_PICO.md`).

### Prophet VS (Sequential Prophet VS, PicoFaceVS)

**Co to je:** Sequential Prophet VS (1986) a jeho **vektorová syntéza**: hlas
má 4 oscilátory s jednocyklovými vlnami (A, B, C, D), které míchá poloha
**joysticku** v kosočtverci a 5bodová **obálka mixu** se smyčkami; za nimi je
4pólový rezonanční filtr CEM3379, obálky filtru a zesilovače, 2 LFO,
modulační matice, Split / Double a chorus. 8 hlasů. Engine je **PicoFaceVS**
z kolekce PicoVintageSynthCollection (Michi71, GPL-3.0+); vlny VS 32–126 jsou
přepočítané z harmonické tabulky, **ROM nepotřebuje**. Vlastní engine
**Vector** (24) je samostatný a beze změny.

**Tlačítka:** varianta (v Pico „Prophet VS …“) = **banka**: „ACRSynth“
(16 vlastních programů: VS Brass, VectPad, Glass, SynBass, Strings, Organ,
E Piano, Sweeper, Choir, Pluck, SoloLead, WaveSeq, TubeBell, Wind, Harpsi,
Init) a dál soubory `*.syx` s dumpy VS ze složky `prophetvs/` (banka 100
programů, jednotlivé programy, uživatelské vlny 0–31; seřazené, max. 64).
Preset = **program** („00 VS BRASS“), program change ho mění.

**MIDI:** všechny kanály (omni); pitch bend (rozsah z programu), channel
pressure, mod wheel (CC 1 a CC 4), CC 64 a 66 hold, CC 69 alternativní doznění
VS, CC 121 reset ovladačů (joystick na střed). SysEx programu VS
(`F0 01 0A nn`, 172 B) zapíše program do aktuální banky; dump celé banky a vln
je větší než buffer SysExu, patří do souboru `.syx`.

**Knoby:** K1 / K2 joystick X / Y (CC 16 / 17), K3–K8 posun cutoffu,
rezonance, obálky filtru, náběhu, doznění a času obálky mixu proti programu
(64 = jak v programu, program change je vrátí na 64); táhla F1 hlasitost,
F2 mod wheel, F3 chorus, F4 rychlost LFO, F5 glide.

**Nastavení:** `[pico] prophetvs_gain` (1,0), `prophetvs_path` (`prophetvs`).

**Výběr:** engine Pico (`F0 7D 03 33 F7`) a varianta „Prophet VS …“, po startu `[pico] instrument = prophetvs`.

> **Stav (2026-12-22):** ověřeno host testy `tests/prophetvs` (ladění, úrovně,
> presety, knoby, SysEx, 8 hlasů 2,5–3,2 % reálného času na PC → **odhad Pi 3
> 25–40 % jádra**) a `tests/pico` (VS v enginu Pico: přepnutí, presety,
> uvolnění paměti) a překladem pro aarch64. **Neověřeno: Windows exe, Pi 3,
> poslech, banky `.syx` VS** (viz `TODO_PICO.md`).

### JV-880 (Roland JV-880, PicoFaceJV)

**Co to je:** Roland JV-880 (1992), ROMpler ve formátu 1U: 4 MB vzorků PCM,
28 hlasů, patch ze 4 **tónů** (vlna, TVF, TVA, obálky, 2 LFO, modulační
matice), chorus a dozvuk / delay. Nástroj hraje **PicoFaceJV** z kolekce
PicoVintageSynthCollection (Michi71, GPL-3.0+): **vlastní engine nad daty ROM**
(DPCM vzorky, tabulky multisamplů a patche z rom2) kalibrovaný proti emulátoru –
**není to emulace CPU** jako engine **JV-880** (12, Mini-JV880), proto je
**mnohem lehčí** (na PC ~7× méně při 28 hlasech, ~50× naprázdno; odhad Pi 3
~30 % jednoho jádra při 28 hlasech proti ~190 % emulace) a je v každém kernelu.
Engine JV-880 zůstává beze změny.

**Potřebuje:** vlastní ROM JV-880 ve složce `jv880/` – **stejné soubory jako
engine JV-880**, nekopírují se dvakrát: `jv880_rom2.bin` (256 kB, verze 1.0.0
i 1.0.1) a `jv880_waverom1.bin` + `jv880_waverom2.bin` (2 MB, zašifrované jako
originál; rozšifrují se při výběru nástroje). Bez nich zůstane ve variantách
jako „JV-880 N/A“ s textem „JV-880 ROMs -> jv880/“.

**Tlačítka:** varianta (v Pico „JV-880 …“) = **banka**: Preset A, Preset B,
Internal (tovární obsah vnitřní paměti). Preset = **patch** „A11 A.Piano 1“
(skupina a číslo 11–88). Performance a karty nejsou.

**MIDI:** všechny kanály (omni); program change 0–63 Preset A, 64–127 Preset B,
po CC 0 = 80 Internal; pitch bend s rozsahem z patche (RPN 0 ho přepíše),
RPN 1/2 ladění, aftertouch, CC 1 modulace, 5 / 65 portamento, 7 hlasitost,
10 panorama, 11 expression, 64 sustain, 91 / 93 podíl dozvuku / chorusu,
126 / 127 mono / poly. SysEx JV-880 engine nezná.

**Knoby:** K1–K5 posun cutoffu, rezonance, náběhu, poklesu a doznění **všech
tónů** patche (64 = jak v patchi, platí od další noty), K6 / K7 dozvuk / chorus,
K8 čas portamenta; táhla F1 hlasitost, F2 expression, F3 modulace.

**Nastavení:** `[pico] jv880_gain` (1,0), `jv880_path` (`jv880`),
`jv880_voices` (1–28, výchozí 28).

**Výběr:** engine Pico (`F0 7D 03 33 F7`) a varianta „JV-880 …“, po startu `[pico] instrument = jv880`.

> **Stav (2026-12-22):** ověřeno host testy `tests/jvpico` (ROM z archivu:
> názvy 192 patchů, WAV, knoby, sustain, úrovně, zátěž) a `tests/pico`
> (JV-880 v enginu Pico: chybějící ROM, přepnutí, presety, uvolnění paměti)
> a překladem pro aarch64. **Neověřeno: Windows exe, Pi 3, poslech proti
> enginu JV-880** (viz `TODO_PICO.md`, srovnání v `README_PICO.md`).

### Juno-60 (Roland Juno-60 / Juno-6, PicoFaceJ6)

**Co to je:** Roland Juno-60 (1982) – Juno-6 s pamětí 56 patchů, stejné obvody:
6 hlasů, na hlas **DCO** (pila, obdélník s PWM, sub-oscilátor, šum), filtr
**IR3109** s rezonancí, VCA a obálka ADSR; společné LFO se zpožděním, horní
propust (4 polohy) za součtem hlasů a chorus se dvěma linkami BBD (I / II /
I+II), arpeggiator. Engine **PicoFaceJ6** z PicoVintageSynthCollection (Michi71,
GPL-3.0+; tabulka patchů a škálování podle junox, GPL-3.0; měření obálek,
chorusu a HPF z projektu Juno60, MIT). Bez ROM, v každém kernelu.

**Tlačítka:** varianty nemá (v Pico „Juno-60“), preset = **tovární patch**
„11 Strings 1“ … „78 Synth Drum“ (banka 1–7, číslo 1–8).

**MIDI:** všechny kanály (omni), velocity se ignoruje (Juno ji nemá), program
change 0–55, pitch bend ±2 půltóny, CC 7 hlasitost, 11 expression, 64 sustain,
69 HOLD arpeggia; ostatní ovladače panelu a arpeggiator na vlastních CC
(tabulka v `README_PICO.md`). SysEx nemá.

**Knoby:** K1 cutoff, K2 rezonance, K3 obálka VCF, K4–K7 ADSR, K8 chorus;
táhla F1 rychlost LFO, F2 zpoždění LFO, F3 LFO na DCO, F4 PWM, F5 sub, F6 šum,
F7 LFO na VCF, F8 HPF, F9 hlasitost. Knob nastaví ovladač přímo jako táhlo Juna.

**Nastavení:** `[pico] juno60_gain` (1,0).

**Výběr:** engine Pico (`F0 7D 03 33 F7`) a varianta „Juno-60“, po startu `[pico] instrument = juno60`.

> **Stav (2026-12-23):** ověřeno host testem `tests/pico` (`pico_juno_test`:
> A4 440,00 Hz, 6 hlasů, knoby, chorus, úrovně 56 patchů, WAV, uvolnění paměti;
> 6 hlasů 0,016–0,023 s CPU na 1 s zvuku na PC → **odhad Pi 3 ~20 % jádra**,
> RAM 8,5 kB) a překladem pro aarch64. **Neověřeno: Windows exe, Pi 3, poslech
> – porovnat s Junem v enginech Bristol a AMY** (viz `TODO_PICO.md`).

### reface DX (Yamaha reface DX, PicoFaceDX)

**Co to je:** Yamaha reface DX (2015): 4operátorová FM se **12 algoritmy**,
**zpětnou vazbou na každém operátoru** (nahoru pila, dolů obdélník), pitch EG,
LFO, 8 hlasů, mono / poly / legato a dva sloty efektů (distortion, touch wah,
chorus, flanger, phaser, delay, reverb). Nástroj hraje **PicoFaceDX** z kolekce
PicoVintageSynthCollection (Michi71) s 32 továrními hlasy. Engine běží na
44,1 kHz a výstup se převzorkuje. **Licence je nejasná:** PicoFaceDX je port
projektu copych/RDX-Reface-DX-emu, který licenci nemá (převzato na rozhodnutí
uživatele, viz `THIRD_PARTY.md`).

**Potřebuje:** nic. Volitelně hlasy reface DX jako `.syx` (bulk dump, uložené
hlasy ze Soundmonda) ve složce `refacedx/`.

**Tlačítka:** varianta (v Pico „reface DX …“) = **banka**: Factory (32 hlasů)
nebo soubor `.syx`. Preset = **hlas** „1-1 DigiChord“ (banka-číslo po 8).

**MIDI:** všechny kanály (omni); program change = hlas banky, pitch bend
s rozsahem z hlasu, CC 1 mod wheel, 5 / 65 portamento, 7 hlasitost,
11 expression, 64 sustain, 80 algoritmus, 85–90 / 102–107 / 108–113 / 114–119
parametry operátorů 1–4 (jako Data List reface DX). SysEx po MIDI zatím ne.

**Knoby:** K1–K4 **úroveň OP1–4**, K5–K8 **zpětná vazba OP1–4** (střed = žádná,
nahoru pila, dolů obdélník); táhla F1 hlasitost, F2 expression, F3 mod wheel,
**F4 algoritmus**, F5 čas portamenta, **F6–F9 poměr frekvence OP1–4** (od další
noty).

**Nastavení:** `[pico] refacedx_gain` (1,0), `refacedx_path` (`refacedx`).

**Výběr:** engine Pico (`F0 7D 03 33 F7`) a varianta „reface DX …“, po startu `[pico] instrument = refacedx`.

> **Stav (2026-12-23):** ověřeno host testy `tests/refacedx` (ladění, zpětná
> vazba, 12 algoritmů, 32 továrních hlasů, banky `.syx`, zátěž 8 hlasů ~3–4 %
> reálného času na PC → **odhad Pi 3 ~35–40 % jádra**) a `tests/pico` (reface DX
> v enginu Pico: přepnutí, presety, uvolnění paměti) a překladem pro aarch64.
> **Neověřeno: Windows exe, Pi 3, poslech** (viz `TODO_PICO.md`).

### reface CP (Yamaha reface CP, PicoFaceCP)

**Co to je:** Yamaha reface CP (2015) – malé stage piano se šesti typy a řetězcem
efektů s přepínači. Engine **PicoFaceCP** z PicoVintageSynthCollection (Michi71,
GPL-3.0+): vzorkový engine **mda-EPiano** se šesti typy **Rd I, Rd II, Wr, Clv,
Piano, CP** (Piano místo Toy piana reface CP) a řetězec **drive → tremolo / wah →
chorus / phaser → digitální / analogový delay → dozvuk**; tremolo je podle typu
auto-pan (Rd, CP) nebo amplitudové (Wr, Clv, Piano).

**Potřebuje:** nic pro **Rd I** (vzorky mda-EPiano z mda-lv2, v kernelu). Sady
**Rd II, Wr, Clv, Piano a CP** (3 MB) čte ze složky `refacecp/` na SD kartě
(`[pico] refacecp_path`); chybějící sada hraje Rd I. Do `out\sdcard\refacecp\`
je ze snapshotu kolekce v `archive\src\picovintage\` zapíše `tools/install_banks.py`.
Nahrávky, z nichž autor kolekce sady vyrobil, mají **neznámý původ**, proto
nejsou v repozitáři ani v releasu – jen pro vlastní nástroj (`refacecp/README.txt`).

**Tlačítka:** varianty nemá (v Pico „reface CP“), **16 presetů**: typy Rd I,
Rd II, Wr, Clv, Piano, CP (efekty vypnuté), tovární presety PicoFaceCP (Rd II
Chorus, Phaser Rd, Wurli Trem, Funky Clv, Piano Hall, CP Delay, Space Rd)
a Rd I Pan Trem, Wr Drive, Clv Phaser.

**MIDI:** všechny kanály (omni), velocity, 64 hlasů, program change 0–15, pitch
bend ±2 půltóny, CC 7 hlasitost, 11 expression, 64 / 66 sustain, 67 soft pedál,
1 hloubka tremola, panel reface CP na jeho CC (typ 80, drive 81, přepínače 17 /
85 / 88, hloubky a rychlosti 18 / 19 / 86 / 87 / 89 / 90, dozvuk 91) a navíc
parametry mda 74 treble, 71 hardness, 75 decay, 72 release. SysEx nepodporuje.

**Knoby:** K1 typ, K2 drive, K3 / K4 hloubka / rychlost tremolo-wah, K5 / K6
hloubka / rychlost chorus-phaser, K7 hloubka delaye, K8 dozvuk; táhla F1–F3
přepínače efektů (dole vypnuto, uprostřed A, nahoře B), F4 čas delaye, F5 treble,
F6 hardness, F7 decay, F8 release, F9 hlasitost.

**Nastavení:** `[pico] refacecp_gain` (1,0), `refacecp_path` (`refacecp`),
`refacecp_voices` (64, 1–96).

**Výběr:** engine Pico (`F0 7D 03 33 F7`) a varianta „reface CP“, po startu `[pico] instrument = refacecp`.

> **Stav (2026-12-23):** ověřeno host testem `tests/pico` (`pico_refacecp_test`
> bez sad i se sadami: typy, ladění, 64 hlasů, velocity, sustain, všechny efekty,
> úrovně 16 presetů, WAV, uvolnění paměti; 64 hlasů s chorusem, delayem a dozvukem
> 0,033 s CPU na 1 s zvuku na PC → **odhad Pi 3 ~35 % jádra**, RAM 0,35 MB + 3 MB
> sad) a překladem pro aarch64. **Neověřeno: Windows exe, Pi 3, poslech – porovnat
> s enginem ePiano** (Rd I jsou stejné vzorky mda; viz `TODO_PICO.md`).

### OB-X (Oberheim OB-X, PicoFaceOB / OB-Xf)

**Co to je:** Oberheim OB-X (1979), polyfonní analogový syntezátor: na hlas dva
oscilátory (pila, obdélník s PWM, sync, křížová modulace), 2pólový filtr, obálky
filtru a VCA, společné LFO a „slop“ (rozptyl mezi hlasy). Engine **PicoFaceOB**
z PicoVintageSynthCollection (Michi71, GPL-3.0+) je port hlasu **OB-Xf** (Surge
Synth Team, nástupce OB-Xd, GPL-3.0+); navíc 4pólový a Xpander filtr OB-Xf. Bez
ROM, v každém kernelu. Engine **OB-Xd** (22) zůstává samostatný.

**Tlačítka:** varianta = **kategorie** továrních patchů OB-Xf (18: Atmospheres …
Winds), preset = **patch** (351 celkem). Start: Brass „Accented“.

**MIDI:** všechny kanály (omni), velocity, 8 hlasů, mono výstup, program change
= banka (CC 32) × 128 + program přes všech 351 patchů, pitch bend ±2 (CC 85 ±12),
CC 1 vibrato, 7 hlasitost, 11 expression, 64 sustain, ostatní parametry na CC
tabulky PicoFaceOB (`README_PICO.md`). SysEx nemá.

**Knoby:** K1 cutoff, K2 rezonance, K3 obálka filtru, K4 decay filtru, K5 attack,
K6 release, K7 rozladění, K8 rychlost LFO; táhla F1 / F2 úroveň oscilátorů, F3 šum,
F4 šířka pulzu, F5 multimode, F6 LFO → výška, F7 LFO → cutoff, F8 portamento,
F9 hlasitost.

**Nastavení:** `[pico] obx_gain` (1,0).

**Výběr:** engine Pico (`F0 7D 03 33 F7`) a varianta „OB-X <kategorie>“, po startu `[pico] instrument = obx`.

> **Stav (2026-12-23):** ověřeno host testem `tests/pico` (`pico_obx_test`: A4
> 439,8 Hz, pitch bend, 8 hlasů, sustain, knoby, banka + program, úrovně 351 patchů,
> WAV, uvolnění paměti; 8 hlasů 0,048 s CPU na 1 s zvuku na PC → **odhad Pi 3 ~50 %
> jádra**, RAM 43 kB) a překladem pro aarch64. **Neověřeno: Windows exe, Pi 3, poslech
> – porovnat s enginem OB-Xd** (viz `TODO_PICO.md`).

### reface YC (Yamaha reface YC, PicoFaceYC)

**Co to je:** Yamaha reface YC (2015), malé combo varhany: devět stop (páček)
16' … 1' v polohách 0–6 a pět typů varhan – H (tónová kola), V (Vox), F (Farfisa),
A (Ace Tone), Y (Yamaha YC) – s perkusí, vibratem / chorusem, zkreslením,
rotačním reproduktorem a dozvukem. Engine **PicoFaceYC** z PicoVintageSynthCollection
(Michi71, GPL-3.0+) je vlastní, psaný podle konceptů setBfree / OpenB3. Bez ROM,
v každém kernelu. Engine počítá na 44,1 kHz, obal převzorkuje na výstup.

**Tlačítka:** bez variant; reface YC nemá paměti, preset = **registrace ACRSynth**
(14: H Jazz 888, H Full Organ, H Gospel … V Combo, F Lead, A Transistor, Y Spacey).

**MIDI:** všechny kanály (omni), 16 hlasů, stereo (rotary), CC jako Data List
reface YC (80 vlna, 102–110 stopy, 111–113 perkuse, 79 / 77 vibrato / chorus,
18 zkreslení, 19 rotary, 91 dozvuk), CC 1 rotary pomalu / rychle, 7, 11, 64,
pitch bend ±2, program change 0–13 = registrace. SysEx nemá.

**Knoby:** K1 vlna, K2 vibrato / chorus, K3 jeho hloubka, K4 perkuse, K5 typ perkuse,
K6 rotary, K7 zkreslení, K8 dozvuk; **táhla F1–F9 = stopy 16' … 1'** (jako u Hammondu).

**Nastavení:** `[pico] refaceyc_gain` (1,0).

**Výběr:** engine Pico (`F0 7D 03 33 F7`) a varianta „reface YC“, po startu `[pico] instrument = refaceyc`.

> **Stav (2026-12-23):** ověřeno host testem `tests/pico` (`pico_refaceyc_test`:
> A4 440,0 Hz po převzorkování, pitch bend, kvantování CC, stopy, vlna, rotary
> stereo, 16 hlasů, sustain, úrovně registrací, WAV, uvolnění paměti; 16 hlasů
> plné registrace 0,030 s CPU na 1 s zvuku na PC → **odhad Pi 3 ~30 % jádra**,
> RAM 27 kB) a překladem pro aarch64. **Neověřeno: Windows exe, Pi 3, poslech –
> porovnat s enginy Hammond a Combo** (viz `TODO_PICO.md`).

### Mellotron (Mellotron M400S, PicoFaceMT)

**Co to je:** Mellotron M400S (1970) – každá klávesa pouští vlastní pásek
s nahrávkou, tři stopy (A / B / C) vedle sebe a volič mezi nimi. Engine
**PicoFaceMT** z PicoVintageSynthCollection (Michi71, GPL-3.0+): smyčkované pásky,
společný capstan s wow a flutterem, tah pásku při stisku, návrat pružinou,
cvaknutí klávesy, saturace a tónový filtr; mono. **Pásky** (nahrávky Taijiguy,
CC BY 4.0) jsou **tytéž sady WAV jako u enginu Tape** (`tape/<pásek>/<nota>.wav`,
smyčka z bloku `smpl`), nic dalšího se na kartu nekopíruje; engine Tape se nemění.

**Tlačítka:** bez variant; preset = **pásek na stopě A** (10: Gc3 Brass, M300A
Violins, M300B Violin, M400 Cello, M400 Cmb Choir, M400 String Section, M400
Woodwind2, MKII 3 Violins, MKII Brass, MKII Flute). Bez pásek „Mellotron N/A“
a text „Tapes WAV -> tape/“.

**MIDI:** všechny kanály (omni), 16 hlasů, klávesy G2–F5, CC jako PicoFaceMT
(3 volič stop, 7, 12 / 13 wow / flutter, 71 saturace, 72 / 73 doznění / náběh,
74 tón, 64, 120 / 123) a navíc 14–16 pásek na stopě A / B / C, 75 cvaknutí,
76 tah pásku, 77 velocity, 78 délka pásku, 79 návrat; pitch bend ±2, program
change 0–9 = pásek na stopě A. SysEx nemá.

**Knoby:** K1 volič stop, K2 tón, K3 saturace, K4 wow, K5 flutter, K6 náběh,
K7 doznění, K8 cvaknutí; táhla F1–F3 pásek na stopě A / B / C, F4 tah pásku,
F5 velocity, F6 návrat, F7 délka pásku, F9 hlasitost.

**Nastavení:** `[pico] mellotron_gain` (1,0), `mellotron_path` (`tape`, stejná
složka jako `[tape] path`).

**Výběr:** engine Pico (`F0 7D 03 33 F7`) a varianta „Mellotron“, po startu `[pico] instrument = mellotron`.

**Proti enginu Tape:** Tape hraje každou klávesu vlastním vzorkem (max. 12 s,
smyčka rozvinutá), s šumem pásku; Mellotron hraje smyčky (nekonečný tón nebo 8 s),
prolíná dvě stopy a má cvaknutí a tah pásku, nahrávky jen po třech klávesách.

> **Stav (2026-12-23):** ověřeno host testem `tests/pico` (`pico_mellotron_test`:
> bez pásek N/A, se sadami z `make_ccby_sets.py` vzorky, kořeny a smyčky shodné
> s bankou PicoFaceMT, A4, pitch bend, volič stop, CC pásků, 16 hlasů, sustain,
> úrovně, WAV, uvolnění paměti; 16 hlasů 0,0033 s CPU na 1 s zvuku na PC →
> **odhad Pi 3 ~3–4 % jádra**, RAM 7,8 MB pásek) a překladem pro aarch64.
> **Neověřeno: Windows exe, Pi 3 (doba načtení pásek ze SD), poslech – porovnat
> s enginem Tape** (viz `TODO_PICO.md`).

### RD (Roland MKS-20 / MK-80, PicoFaceRD)

**Co to je:** pianový modul Roland MKS-20 (1986) a Rhodes MK-80 se syntézou SA.
Engine **PicoFaceRD** z PicoVintageSynthCollection (Michi71, GPL-3.0+) firmware
neemuluje: z ROM se předem vytáhne popis částí každé noty (balíček `.rdp`) a
přehrávač ho hraje s aritmetikou čipu SA (10 částí na hlas); za ním efekty
„vintage“ (stupeň DAC, basy / výšky, BBD chorus, phaser, tremolo). Převod ROM
dělá ACRSynth za běhu v C++ (místo skriptů `tools/rd_extract`), nic se nezapisuje.

**Potřebuje:** **tytéž ROM jako engine MKS-20 (54) ve stejné složce** `mks20/`
(`mks20/README.txt`); stačí jedna kompletní sada (MKS-20 nebo MK-80). Bez nich
„RD N/A“ a text „MKS-20 ROMs -> mks20/“. ROM nikdy do gitu ani do `sdcard\`.

**Tlačítka:** bez variant; preset = **patch** (MKS-20 Piano 1–3, Harpsichord,
Clavi, Vibraphone, E-Piano 1–2; MK-80 Classic, Special, Blend, Contemporary,
A.Piano 1–2, Clavi, Vibraphone – podle nalezených ROM 8 nebo 16).

**MIDI:** všechny kanály (omni), 16 hlasů na 20 kHz / 10 na 32 kHz (jako čip),
noty mimo 21–108 o oktávy dovnitř, pitch bend ±2, CC 64 sustain, program change
0–15. CC jako PicoFaceRD: 92 / 93 / 95 tremolo / chorus / phaser zap., 102 / 103
chorus, 104 / 105 tremolo, 106 / 107 basy / výšky, 108 hlasitost, 109 filtr DAC,
110 / 111 phaser, 94 ladění ±50 centů; navíc 7 hlasitost, 120, 121, 123.
SysEx nemá.

**Knoby:** K1 basy, K2 výšky, K3 chorus zap., K4 / K5 rychlost / hloubka chorusu,
K6 tremolo zap., K7 / K8 rychlost / hloubka tremola; táhla F1 phaser zap.,
F2 / F3 rychlost / hloubka phaseru, F4 filtr DAC, F5 ladění, F9 hlasitost.

**Nastavení:** `[pico] rd_gain` (1,0), `rd_path` (`mks20`, stejná složka jako
`[mks20] path`).

**Výběr:** engine Pico (`F0 7D 03 33 F7`) a varianta „RD“, po startu `[pico] instrument = rd`.

**Proti enginu MKS-20 (54):** ten emuluje procesor s originálním firmwarem i čip
SA (librdpiano) – věrnější, ale odhadem přes jedno jádro Pi 3; RD je asi 10–20×
lehčí, přidává phaser, basy / výšky a ladění, odchylky mohou být v přidělování
hlasů a detailech obálek. Oba čtou stejné ROM; engine 54 se nemění.

> **Stav (2026-12-23):** ROM nejsou k dispozici. Ověřeno host testem `tests/pico`
> (`pico_rd_test`) na syntetické sadě ROM z `tests/pico/make_rd_fake_roms.py`:
> balíčky `.rdp`, banky vzorků a tabulky čipu **bajt po bajtu shodné** se skripty
> `tools/rd_extract`; presety, jen MK-80, kmitočty a limit hlasů, MIDI, pedál,
> chorus, uvolnění paměti; zátěž na PC 0,025 s CPU na 1 s zvuku (16 hlasů) →
> **odhad Pi 3 ~25 % jádra**, RAM 2,3 MB. Překlad pro aarch64.
> **Neověřeno: zvuk a úrovně se skutečnými ROM, Windows exe, Pi 3** (viz `TODO_PICO.md`).

### Minimoog (Moog Minimoog Model D, PicoFaceMD)

**Co to je:** Moog Minimoog Model D (1970), monofonní analogový syntezátor. Engine
**PicoFaceMD** z PicoVintageSynthCollection (Michi71, GPL-3.0+) podle manuálu a
schématu: tři oscilátory (6 rozsahů a tvarů), šum, přebuzený mixér se zpětnou
vazbou, tranzistorový ladder 24 dB/okt (Krajeski / Huovilainen), dvě kontury,
glide, drift, výstupní stupeň, tón A-440 a volitelný chorus / delay / reverb.
Žádná data, běží na 44,1 kHz s převzorkováním na výstup.

**Tlačítka:** bez variant; preset = **panel** (25 továrních: Fat Bass, Lead Solo,
Taurus Bass, Brass, … Sixth Source, Shine On).

**MIDI:** všechny kanály (omni), **mono** – zní nejnižší držená klávesa, kontury
se při legatu nespouštějí znovu (jako originál), velocity se ignoruje; každý
ovladač panelu má vlastní CC (tabulka PicoFaceMD, viz `README_PICO.md`), 1 mod
kolo, 64, 120 / 121 / 123; pitch bend podle ovladače Bend (±2), program change
0–24. SysEx nemá.

**Knoby:** K1 cutoff, K2 emphasis, K3 contour, K4–K6 kontura filtru A / D / S,
K7 glide, K8 drive; táhla F1–F3 hlasitost osc 1–3, F4 šum, F5–F7 kontura
hlasitosti A / D / S, F8 mod mix, F9 hlasitost.

**Nastavení:** `[pico] minimoog_gain` (1,0).

**Výběr:** engine Pico (`F0 7D 03 33 F7`) a varianta „Minimoog“, po startu `[pico] instrument = minimoog`.

**Proti Minimoogu v Bristolu (18):** Bristol má 60 pamětí bez jmen, prioritu vyšší
noty s novým spuštěním obálek, velocity a CC jen pro hlavní ovladače; PicoFaceMD
hraje podle manuálu (nejnižší nota, single trigger), má přebuzený mixér a zpětnou
vazbu, drift, 25 pojmenovaných presetů a CC pro každý ovladač. Zátěž podobná.

> **Stav (2026-12-23):** ověřeno host testem `tests/pico` (`pico_minimoog_test`:
> Pico, 25 presetů, tón A-440 440,4 Hz přes převzorkování, oktáva 2,000, priorita
> nejnižší noty, bend +2, sustain, CC, úrovně 25 presetů (medián 0,44), WAV; zátěž
> na PC 0,011–0,016 s CPU na 1 s zvuku → **odhad Pi 3 ~10–15 % jádra**, RAM 259 kB)
> a překladem pro aarch64. **Neověřeno: poslech (proti Bristolu), Windows exe, Pi 3**
> (viz `TODO_PICO.md`).

---

## 52 · TR-707 (Roland TR-707)

**Co to je:** Roland TR-707 (1985) je digitální bicí automat: 15 zvuků
z 8bitových vzorků (basový buben 1/2, virbl 1/2, tři tomy, rimshot, zvon,
tleskání, tamburína, hi-hat zavřený / otevřený, crash, ride). Osm
„multiplexovaných“ hlasů čte vzorky z 64 KB ROM (čítač MB63H114), DAC dostává
referenci z RC obálky hlasu (= VCA, akcent = napětí obálky), crash a ride mají
vlastní ROM a 6bitový DAC. Zvuková část je ručně přepsaná z MAME
(`roland_tr707.cpp`, BSD-3-Clause, autoři AJR a m1macrophage; v MAME „imperfect
sound“) – obálky, filtry pásmových propustí, VCA hi-hatu, mix s táhly a pevnou
panoramou. Firmware (HD6303, sekvencer) se neemuluje: MIDI vrstva zapisuje
akcent, výběr variant a spouštění přímo.

**Potřebuje:** 4 ROM hlasů ve složce `tr707/` na SD kartě (`[tr707] path`),
jména a CRC z MAME, viz `tr707/README.txt`. ROM nejsou volně šiřitelné – nikdy
do gitu ani do `sdcard\`. Bez nich zůstane engine v menu jako „Missing TR-707
ROMs“, hint „ROMs -> tr707/“. Ve Windows patří do `out\win\tr707\`.

**Tlačítka:** varianta = sada ROM (jedna), preset = **kit**: 0 „GM kit“ (GM
mapa, panorama jako originál), 1 „GM mono kit“, 2 „TR-707 pads“ (pady 1–16
od noty 36).

**Hraní:** kanál 10 (`[tr707] channel`, 0 = všechny). Velocity = úroveň
akcentu (6bitový DAC, 1 → 24, 127 → 63; originál má jen normál a akcent).
Nový úder stejného hlasu ho přeruší, varianty jednoho hlasu se přerušují
(bas 1/2, virbl 1/2, rimshot / zvon, tleskání / tamburína), zavřený hi-hat
utne otevřený. Note off se ignoruje. GM mapa: 35 bas 2, 36 bas 1, 37 rimshot,
38 virbl 1, 39 tleskání, 40 virbl 2, 41/43 low tom, 45/47 mid tom, 48/50 hi
tom, 42/44 zavřený a 46 otevřený hi-hat, 49/52/55/57 crash, 51/53/59 ride,
54 tamburína, 56 zvon.

**Displej:** kit, pod ním poslední zvuk a počet hrajících hlasů / 10, vpravo
úroveň výstupu.

**MIDI:** note on, program change (kit), CC 7 (master na kanálu bicích),
**CC 102–109 ladění**, **CC 110–117 táhla mixu**, **CC 118 master**, CC 120;
GM / GS reset vrátí táhla a ladění.

**Nastavení:** `[tr707] gain` (1,0), `path` (`tr707`), `channel` (10),
`preset` (0).

**Výběr enginu SysExem:** `F0 7D 03 34 F7`.

> **Stav (2026-12-20):** ověřeno host testem `tests/tr707` se syntetickými ROM
> (výšky všech 10 hlasů = takt / 32, ladění, prokládané varianty, konec
> vzorku, akcent, táhla, master, panorama, hi-hat, start činelů, kanál).
> Všech 10 hlasů 1,6–2,0 % jádra PC → **odhad Pi 3 12–30 % jádra** (neověřeno).
> **Neověřeno: originální ROM, Pi 3, poslech ve Windows exe** (viz
> `TODO_TR707.md`). TR-727 (latinské perkuse) nemá v MAME dump ROM.

---

## 53 · RZ-1 (Casio RZ-1)

**Co to je:** Casio RZ-1 (1986) je bicí automat se samplingem: 12 zvuků
v ROM (tomy 1–3, basový buben, virbl, rimshot, hi-hat zavřený / otevřený,
tleskání, ride, zvon, crash) a 4 vlastní vzorky po 0,2 s. Zvuk dělají dva
PCM čipy **NEC uPD934G** (4 kanály, 8 bitů se znaménkem, 20 kHz, efekt
normál / akcent). Čipy jsou přepsané z MAME (`upd934g.cpp`, zapojení
z `rz1.cpp`, BSD-3-Clause, autor Dirk Best). Firmware (uPD7811) se
neemuluje: začáteční adresy zvuků jsou podle zveřejněného rozložení ROM
(R-Massive), MIDI vrstva posílá čipům příkaz „hraj“ přímo.

**Potřebuje:** 2 ROM zvuků (`sound_a.cm5`, `sound_b.cm6`) ve složce `rz1/` na
SD kartě (`[rz1] path`), viz `rz1/README.txt`. ROM nejsou volně šiřitelné –
nikdy do gitu ani do `sdcard\`. Bez nich „Missing RZ-1 ROMs“, hint
„ROMs -> rz1/“. **Vzorky 1–4** jsou volitelné soubory `sample1.wav` až
`sample4.wav` ve stejné složce (PCM 8/16 bitů, mono / stereo, převzorkuje se
na 20 kHz, nejvýš 4096 vzorků = 0,2 s). Ve Windows patří do `out\win\rz1\`.

**Tlačítka:** varianta = sada ROM (jedna), preset = **kit**: 0 „GM kit“ (GM
mapa, mono jako originál), 1 „GM stereo kit“ (rozestavení z pohledu hráče),
2 „RZ-1 pads“ (tlačítka zvuků od noty 36, vzorky 1–4 na konci).

**Hraní:** kanál 10 (`[rz1] channel`, 0 = všechny). Velocity 100–127 =
akcent (plná hlasitost), jinak normál (× 0,4) – jako tlačítko ACCENT. Zvuky
jednoho kanálu čipu se přerušují jako v originále (tom 1 / tom 2, tom 3 /
basový buben, rimshot / virbl, hi-hat, tleskání / ride, zvon / crash,
vzorky 1 / 2, vzorky 3 / 4). Note off se ignoruje. GM mapa: 35/36 basový
buben, 37 rimshot, 38/40 virbl, 39 tleskání, 41/43 tom 3, 45/47 tom 2, 48/50
tom 1, 42/44 zavřený a 46 otevřený hi-hat, 49/52/55/57 crash, 51/53/59 ride,
56 zvon, **60–63 vzorky 1–4**.

**Displej:** kit, pod ním poslední zvuk a počet hrajících kanálů čipů / 8,
vpravo úroveň výstupu.

**MIDI:** note on, program change (kit), CC 7 (master na kanálu bicích),
**CC 102–109 ladění**, **CC 110–117 hlasitosti**, **CC 118 master**, CC 120;
GM / GS reset vrátí hlasitosti a ladění.

**Nastavení:** `[rz1] gain` (1,0), `path` (`rz1`), `channel` (10),
`preset` (0).

**Výběr enginu SysExem:** `F0 7D 03 35 F7`.

> **Stav (2026-12-20):** ověřeno host testem `tests/rz1` se syntetickými ROM
> (adresa a takt všech 12 zvuků, ladění, konec vzorku, akcent 2,5×,
> přerušení na kanálu, hlasitosti, panorama, vlastní vzorky a dekodér WAV).
> Všech 8 kanálů 0,4–0,6 % jádra PC → **odhad Pi 3 3–9 % jádra** (neověřeno).
> **Neověřeno: originální ROM (adresy zvuků podle R-Massive), Pi 3, poslech**
> (viz `TODO_RZ1.md`). Sampling ze vstupu a klik metronomu nejsou.

---

## 54 · MKS-20 (Roland SA piano z ROM)

> Čísla 47–53 v této větvi nejsou (enginy z jiných větví), MKS-20 má číslo 54.

**Co to je:** Roland MKS-20 (1986) je pianový modul se syntézou **SA**
(Structured Adaptive): vzorky v ROM se přehrávají po částech a mění podle
síly úhozu a výšky, řídí je firmware procesoru HD63701 a zvukový čip SA
(16 hlasů po 10 částech). Stejný zvuk mají stage piana RD-1000 / RD-300,
podobný Rhodes MK-80. Engine používá emulátor **librdpiano** (Giulio Zausa,
`giulioz/rdpiano`, GPL-3.0): procesor běží s **originálním firmwarem**, čip
je emulovaný podle analýzy křemíku – zvuk dělá originální kód z originálních
vzorků. Za čipem je chorus jednotky (emulace SpaceD z rdpiana), tremolo,
středový EQ jako v rdpianu a převzorkování z 20 / 32 kHz.

**Potřebuje:** vlastní dumpy ROM ve složce `mks20/` na SD kartě (`[mks20]
path`), názvy souborů a velikosti viz `mks20/README.txt`: program
`RD200_B.bin` (8 kB, společný), pro MKS-20 šest ROM vln (sady A a B, IC5–7)
a parametry IC18 `mks20_15179757.BIN`, pro MK-80 `MK80_IC5/6/7/18.bin`
(128 kB). ROM nejsou volně šiřitelné – **nikdy do gitu ani do `sdcard\`**.
Bez nich zůstane engine v menu jako „Missing MKS-20 ROMs“, nápověda
„MKS-20 ROMs -> mks20/“. Ve Windows patří do `out\win\mks20\`.

**Tlačítka:** varianta = **model** (MKS-20, MK-80 – jen ty, jejichž ROM
jsou kompletní; přepnutí trvá chvíli, dekódují se vlny a firmware se
resetuje), preset = **zvuk** (8 na model).

**Hraní:**
- Noty na **všech kanálech MIDI**, 16 hlasů (přiděluje firmware), sustain
  pedál (CC 64) zpracuje firmware.
- Zvuk: **program change 0–7** nebo **CC 102** (0–127 rozdělené na 8 dílů).
  MKS-20: Piano 1, Piano 2, Piano 3, Harpsichord, Clavi, Vibraphone,
  E-Piano 1, E-Piano 2; MK-80: Classic, Special, Blend, Contemporary,
  A. Piano 1, A. Piano 2, Clavi, Vibraphone. Harpsichord, Clavi a E-Piano 2
  (MK-80 Contemporary a Clavi) běží na 32 kHz, ostatní na 20 kHz.
- **Chorus:** CC 93 hloubka (0 = vypnuto), CC 76 rychlost; **tremolo:**
  CC 92 hloubka (0 = vypnuto), CC 77 rychlost (levý a pravý kanál v
  protifázi). Rozsah obou jako na panelu 0–14.
- **CC 74 jas** (vlastní doplněk: 127 = beze změny, níž dolní propust až
  800 Hz), CC 7 hlasitost, CC 11 expression.

**Displej:** zvuk, pod ním model, „Cho“ / „Trm“ při zapnutém chorusu /
tremolu a vzorkovací kmitočet zvuku (20k / 32k), vpravo úroveň výstupu.

**MIDI:** note on/off, program change 0–7, CC 7, 11, 64, 74, 76, 77, 92, 93,
102, 120, 121, 123. Bez SysExu.

**Nastavení:** `[mks20] gain` (1,0), `path` (`mks20`), `tone` (1–8, výchozí
1), `chorus` (on), `chorus_rate` (5), `chorus_depth` (14), `tremolo` (off),
`tremolo_rate` (6), `tremolo_depth` (6).

**Výběr enginu SysExem:** `F0 7D 03 36 F7`.

> **Stav (2026-12-20):** ověřeno host testem `tests/mks20` **bez ROM**
> (tabulka ROM, chybová hláška, emulace s nulovými ROM bez NaN, změna zvuku)
> a překladem pro Pi 3 a Windows. **ROM zatím nejsou k dispozici – zvuk,
> ladění, polyfonie a sustain neověřeny.** Zátěž: čip SA v nejhorším případě
> (16 hlasů × 10 částí) 0,3–0,7 s CPU na 1 s zvuku na PC → **odhad Pi 3 víc
> než jedno jádro**; běžné hraní změří test s ROM a log na desce (návrhy
> v `TODO_MKS20.md`). **Neověřeno: Pi 3, poslech ve Windows exe.**

---

## 55 · MIDIverb (Alesis, efekt z MAME + vestavěný zdroj)

**Co to je:** Alesis MIDIverb (1986) byla levná digitální efektová jednotka
(dozvuky a zpoždění, 63 programů v ROM, výběr tlačítky nebo MIDI program
change, potenciometr MIX). Její **DSP je postavené z diskrétní logiky**: pro
každý vzorek (23 437,5 Hz) projde 128 instrukcí mikrokódu, každá má 2bitovou
operaci (přičti / načti polovinu z RAM, ulož registr nebo jeho negaci) a
14bitový posun adresy ve 16K × 16 bit DRAM; krok 0 čte ADC, kroky 0x60 / 0x70
píšou do pravého / levého DAC. Engine je **port DSP a analogové cesty z MAME**
(`src/mame/alesis/midiverb.cpp`, m1macrophage, BSD-3, bez výhrad ke zvuku):
vstupní RC horní propust a zesílení, monofonní součet, tři Sallen-Key dolní
propusti s převýšením (~10 kHz), 12bitový ADC, DSP, DAC s 13. bitem a
saturací, rekonstrukční filtr, potenciometr dry/wet a výstupní dělič.
Firmware 80C31 se neemuluje (jen čte tlačítka, kreslí displej a posílá číslo
programu do DSP).

**Proč se zdrojem:** MIDIverb je efekt, ne syntezátor, a enginy ACRSynth
neběží souběžně (nejde poslat výstup jiného enginu do efektu). Engine proto
má **vlastní suchý zdroj** – malý polyfonní syntezátor (8 hlasů) z MIDI not:
**Pluck** (Karplus-Strong), **Pad** (dvě rozladěné pily), **Bell**
(dvouoperátorové FM), **Perc** (šum přes pásmovou propust na výšce noty).
Řetězení efektu za jiný engine je návrh v `TODO_MIDIVERB.md`.

**Potřebuje:** ROM mikrokódu DSP (U51) ve složce `midiverb/` na SD kartě
(`[midiverb] path`), viz `midiverb/README.txt`: `mvobj_2-6-86.u51` (MIDIverb,
32 KB 27256 – použitá horní polovina, nebo 16 KB) a/nebo
`midifex_7-17-86.u51` (MIDIFEX, 16 KB). ROM Alesis nejsou šiřitelné –
**nikdy do gitu ani do `sdcard\`**. ROM firmwaru (`mvop_4-7-86.u54`) není
potřeba. Bez ROM zůstane engine v menu jako „Missing MIDIverb ROM“, hint
„u51 ROM -> midiverb/“. Ve Windows patří do `out\win\midiverb\`.

**Tlačítka:** varianta = **sada ROM** (MIDIverb, MIDIFEX – jen nalezené),
preset = **program 1–63** („Program 01“…; názvy z manuálu zatím chybí).
Přepnutí programu na 50 ms spustí tichý program 64 jako originál (zbytky
staré linky nepraskají).

**Hraní:**
- Noty na **všech kanálech** hrají zvolený zdroj (velocity, sustain CC 64);
  9. nota krade nejstarší hlas.
- **Program change 0–62** (kterýkoli kanál) = program 1–63, vyšší se ignorují;
  totéž **CC 106** (hodnota × 63 / 128) pro knob.
- **CC 91 = mix** (0 = jen suchý zdroj, 127 = jen efekt, MAME výchozí 100 %
  efekt, ACRSynth 50 %), **CC 105 = vstupní úroveň** do jednotky (64 = 1×,
  127 ≈ 2×; při přebuzení ADC ukáže displej „CLIP“), **CC 102 = zdroj**
  (čtvrtiny rozsahu), **CC 103 = délka tónu**, **CC 104 = barva**.
- CC 11 (expression) je **před** efektem (dozvuk doznívá), CC 7 až za ním.

**Displej:** program, pod ním zdroj, mix v %, hrající hlasy a „CLIP“ při
přebuzení vstupu ADC (±4,8 V), vpravo úroveň.

**MIDI:** note on/off, program change, CC 7, 11, 64, 91, 102–106, 120, 121,
123; GM / GS reset (výchozí ovladače).

**Nastavení:** `[midiverb] gain` (1,0), `path` (`midiverb`), `variant`
(`midiverb` / `midifex`), `program` (1–63, výchozí 1), `source` (0–3,
výchozí 0 = pluck), `mix` (0–100, výchozí 50).

**Výběr enginu SysExem:** `F0 7D 03 37 F7`.

> **Stav (2026-12-20):** ověřeno host testem `tests/midiverb` se
> **syntetickým mikrokódem** (čisté zpoždění 2 000 vzorků přesně, echo se
> zpětnou vazbou 1/2 → 1,2 / 0,6 / 0,3 V; optimalizovaný krok DSP = doslovná
> smyčka MAME bit po bitu na náhodném mikrokódu; všechny zdroje bez NaN a
> přebuzení, dozvuk roste s mixem). Zátěž na PC 3,6 % jádra (8 hlasů +
> efekt; samotný efekt 2,2 %) → **odhad Pi 3 16–50 % jádra** (neověřeno).
> **Neověřeno: skutečné ROM (63 programů), Pi 3, poslech** (viz
> `TODO_MIDIVERB.md`).

---

## 56 · Prophet-5 (Sequential Circuits Prophet-5 a Six-Trak z MAME)

**Co to je:** Prophet-5 (1980) byl první plně programovatelný polyfonní
analogový syntezátor: 5 hlasů, v každém dva VCO, filtr, dvě obálky a
**poly-mod** (obálka filtru a osc B modulují frekvenci a šířku pulzu osc A
a filtr). Six-Trak (1984) je levnější šestihlasý nástupce s čipem CEM3394
(VCO, filtr a VCA v jednom). Engine je **port analogových hlasů z MAME**
(`src/mame/sequential/prophet5.cpp` a `sixtrak.cpp`, m1macrophage, BSD-3;
zařízení CEM3340, CEM3320, CEM3310, CEM3394, CA3280) – konstanty součástek,
exponenciální převodníky, filtry a obálky podle schémat. **Firmware Z80 se
neemuluje**: řídicí napětí počítá engine přímo z MIDI (ladění jako ideální
autotune), obálky a LFO Six-Traku počítá vlastní kód.

**Potřebuje:** nic (žádné ROM).

**Tlačítka:** varianta = **model** (Prophet-5, Six-Trak), preset = **patch**
modelu (Prophet-5: Brass, Strings, Sync Lead, Poly-Mod Bell, Bass, Soft Pad,
Clav, Unison Lead, Filter Sweep, Wind, Lo-Freq Mod; Six-Trak: Trak Bass,
Lead, Strings, Brass, Pluck, PWM Pad, FM Bell, Stack, Noise Hit). Patche
jsou vlastní, ne tovární banky.

**Hraní:**
- Noty na **všech kanálech** (monotimbrální jako originál), 5 / 6 hlasů,
  krádež nejstaršího, sustain CC 64, pitch bend ±2 půltóny, bez velocity.
- **Unison** (patch nebo CC 102 ≥ 64): všechny hlasy na jedné notě, legato
  se zásobníkem not; glide CC 5.
- **Program change** = preset modelu.
- CC posouvají knoby patche (střed = patch): 74 cutoff, 71 rezonance,
  79 obálka filtru, 73 / 75 / 72 náběh / pokles / uvolnění, 77 poly-mod
  osc B (Six-Trak: modulace filtru VCO), 78 šum, 76 rychlost LFO,
  94 rozladění osc B (Six-Trak: unisonu), 1 mod wheel (hloubka wheel-mod).

**Displej:** název patche, pod ním model a hrající hlasy.

**MIDI:** note on/off, program change, pitch bend, CC 1, 5, 7, 11, 64, 71–79,
94, 102, 120, 121, 123.

**Nastavení:** `[prophet5] gain` (1,0), `model` (`prophet5` / `sixtrak`),
`preset` (1–11, výchozí 1), `oversample` (1 nebo 2, výchozí 1).

**Výběr enginu SysExem:** `F0 7D 03 38 F7`.

> **Stav (2026-12-22):** ověřeno host testem `tests/prophet5` (ladění
> < 4 centy A1–A7, filtr a samooscilace, obálky, polyfonie, unison, všechny
> presety) a kontrolou překladu pro Pi. Zátěž na PC: Prophet-5 5 hlasů
> 2,5–3 % jádra (2× převzorkování 5,5 %), Six-Trak 6 hlasů 1,3 % (3 %) →
> **odhad Pi 3 18–36 % / 9–15 % jádra** při 1×. **Neověřeno: Pi 3,
> poslech** (viz `TODO_PROPHET5.md`, podrobnosti `README_PROPHET5.md`).

---

## 57 · Geonkick (perkusní syntéza)

**Co to je:** Geonkick (Iurie Nistor, GPL-3) je syntezátor perkusí: každý
zvuk vzniká z až 9 oscilátorů ve 3 vrstvách (sinus, pila, obdélník,
trojúhelník, šum, vzorek), každý s obálkami amplitudy, frekvence a výšky,
s FM mezi vrstvami, filtrem (LP / HP / BP) a distorzí; celá perkuse má ještě
vlastní obálku, filtr a distorzi. Engine přebírá **jen DSP** Geonkicku 3.9.3
(bez GUI, LV2, JACK, vláken a souborů) a presety z jeho distribuce převedené
do kódu (`tools/geonkick_kits.py`). Perkuse se **jednou syntetizují do
tabulky** (mimo audio vlákno) a přehrávají z MIDI not.

**Potřebuje:** nic (žádné ROM ani soubory).

**Kity (varianta):** GM Kit (26 zvuků složených z presetů na GM mapě, tomy =
jeden tom v šesti laděních), Time Kit (8), Unfa Tutorial (13), Digital Samba
(16), DSoS (5), Geonkick Bells (16 zvonů od klávesy 36), Harald Kicks (7),
SP Kicks (17), Techno Kicks (20) – 9 kitů, 102 různých perkusí.
**Preset** = perkuse kitu (`36 Acoustic Kick`), kterou ovládají knoby.

**Hraní:**
- Noty na kanálu bicích (`channel`, výchozí 10; 0 = všechny) podle GM mapy,
  velocity lineárně = úroveň, note off se ignoruje (zvuk dozní celý).
- 32 hlasů, max. 4 na zvuk, hi-hat (zavřený, pedál, otevřený) se navzájem
  dusí (5 ms).
- **Program change** na kanálu bicích = kit.
- Kit se vyrenderuje při prvním použití (na PC 10–400 ms, na Pi odhadem
  1–5 s, na displeji `Rendering kit...`) a zůstává v paměti (všechny kity
  dohromady asi 18 MB), další přepnutí je okamžité.

**Displej:** název perkuse (`36 Acoustic Kick`), pod ním kit a hrající hlasy.

**MIDI:** note on, program change, CC 7, 11, 120, 121, 123 na kanálu bicích;
CC 102–118 na kterémkoli kanálu: 102 ladění (±12 půltónů), 103 délka
(127 = celá), 104 tón (pod 64 dolní propust, nad 64 horní), 105 drive,
106 úroveň, 107 panorama vybrané perkuse, 108 ladění kitu, 109 výběr
perkuse; 110–117 hlasitost skupin (kopák, virbl, tleskání / rim, hi-hat,
tomy, činely, perkuse, ostatní), 118 master. GM / GS reset.

**Nastavení:** `[geonkick] gain` (1,0), `kit` (1–9, výchozí 1), `channel`
(0–16, výchozí 10).

**Výběr enginu SysExem:** `F0 7D 03 39 F7`.

> **Stav (2026-12-23):** ověřeno host testem `tests/geonkick` (všech 102
> perkusí platných a deterministických, 9 kitů, přehrávání, dusení hi-hatu,
> knoby a táhla, WAV každého kitu) a kontrolou překladu pro Pi. Zátěž na PC:
> render 15 ms na 1 s zvuku, přehrávání 30 hlasů 1 % jádra → **odhad Pi 3
> přehrávání 10–15 % jádra, render kitu 1–5 s**. **Neověřeno: Pi 3,
> poslech** (viz `TODO_GEONKICK.md`, podrobnosti `README_GEONKICK.md`).

---

## 58 · ADPCM (arkádový lo-fi sampler, čipy z MAME)

**Co to je:** automaty 80. a 90. let hrály řeč, bicí a efekty ze 4bitových
ADPCM ROM. Engine hraje tyto ROM **dekodéry a logikou čipů z MAME**
(`src/devices/sound`, BSD-3): **OKI MSM6295** (4 hlasy, tabulka frází po 8 B
na začátku ROM, takt 1 MHz / 132 nebo / 165), **NEC uPD7759** (tabulka
v hlavičce `nn 5A A5 69 55`, rychlost v hlavičkách bloků, takt 640 kHz),
**OKI MSM5205 / MSM6585** a **MSM6258** (proud bez tabulky), **Yamaha
YMZ280B**, **Konami K053260** (KADPCM i PCM) a **Sega PCM**. Lo-fi charakter
zůstává: 12bit ADPCM, původní kmitočty vzorků a převzorkování na 48 kHz
**držením vzorku** (aliasing jako DAC bez filtru; `interpolate = 1` lineárně).

**Potřebuje:** vzorkové ROM vlastních automatů ve složce
`adpcm/<sada>/` (každá podsložka = jedna sada), viz `adpcm/README.txt`.
ROM se spojí podle abecedy (nebo podle `rom=` v `set.txt`). `set.txt`
(volitelně): `chip`, `clock`, `pin7`, `rate`, `bits`, `nibble`, `rom`,
`name`. Bez něj se čip pozná z ROM (hlavička uPD7759, platná tabulka MSM6295,
jinak MSM5205). Čipy bez tabulky hrají vzorky ze `samples.txt` (`offset
délka [nota] [kmitočet] [název]`), jinak úseky mezi výplní (≥ 256 stejných
bajtů). Chybí-li sady: „No ADPCM ROM sets“, menu „ROM -> adpcm/<set>/“.

**Tlačítka:** varianta = **sada ROM**, preset = **mapa not**:
1 *Phrases from C1* (C1 = první fráze: MSM6295 fráze 1, uPD7759 vzorek 0),
2 *Phrase = note*, 3 *Pitched phrase* (jedna fráze z CC 104 chromaticky,
C4 = originál), 4 *Sample map* (noty ze `samples.txt`, jen když je mají).

**Hraní:**
- Polyfonie = **víc instancí čipu**: MSM6295 4 hlasy na čip (příkazy jako od
  CPU hry), uPD7759 a čipy bez tabulky jeden hlas na instanci; `voices`
  1–32 (výchozí 8). Stejná nota znovu = stejný hlas, jinak volný nebo nejstarší.
- **Velocity** = hlasitost: MSM6295 útlum čipu po 3 dB (40 log10 v),
  ostatní zesílení v².
- Fráze dohrají do konce (**one-shot** jako na automatu); s release (CC 72)
  > 0 je Note Off ztlumí, v presetu Pitched vždy.
- **Banky ROM** (CC 103): MSM6295 okna 256 KB, uPD7759 128 KB (každé okno
  s vlastní tabulkou, jako přepínání bank ve hrách).
- Takt čipu CC 76 (±1 oktáva, i rychlost), pitch bend ±2 půltóny, bit crush
  CC 77 (12 → 4 bity), filtr CC 74 (SVF 2 póly, 127 = vypnutý), náběh CC 73,
  posun frází CC 102 (64 = 0).

**Displej:** mapa not, pod ní čip, poslední fráze a hrající hlasy
(`OKIM6295 # 12  3/8`).

**MIDI:** note on/off, program change, pitch bend, CC 7, 11, 72–74, 76, 77,
102–104, 120, 121, 123; kanál `channel` (0 = všechny).

**Nastavení:** `[adpcm] gain` (1,0), `path` (`adpcm`), `set` (podsložka),
`preset` (1–4), `voices` (1–32, 8), `channel` (0), `interpolate` (0 / 1),
`filter` (Hz, 0 = vypnutý), `release` (0–127, 0 = one-shot).

**Výběr enginu SysExem:** `F0 7D 03 3A F7` (číslo 58; 57 je Geonkick).

> **Stav (2026-12-23):** ověřeno host testem `tests/adpcm` na syntetických
> ROM z vlastních enkodérů (sinus a šum ve všech 8 formátech: SNR dekódování
> 28–37 dB, výška, délka frází, autodetekce, presety, banky, filtr, bit
> crush) a kontrolou překladu pro Pi. Zátěž na PC: 32 hlasů ~2 % jádra →
> **odhad Pi 3 ~5 % při 8 hlasech, ~20 % při 32**. **Neověřeno: skutečné ROM
> her, poslech, Windows exe, Pi 3** (viz `TODO_ADPCM.md`, podrobnosti
> `README_ADPCM.md`).

## 59 · Demoscene (WaveSabre a Tunefish 4)

**Co to je:** syntezátory, kterými demoscéna skládá hudbu do 64k inter –
zvuk se počítá až při běhu, ze stovek bajtů parametrů. Engine přebírá **jen
DSP** (bez VST, GUI a Win32):
- **WaveSabre** (logicoma, MIT, commit `9245fb8`): **Falcon** (2 operátory FM
  se zpětnou vazbou, unisono) a **Slaughter** (3 oscilátory + šum, stavový
  filtr s obálkou). Za syntezátorem hraje **řetězec efektů patche** (Scissor,
  Leveller, Crusher, Echo, Smasher, Chamber, Twister, Cathedral). Specimen
  (vzorky GSM přes Windows ACM), Adultery (Windows `gm.dls`) a Thunder chybí –
  potřebují Windows.
- **Tunefish 4** (Brain Control, GPL-3, commit `7e48ce8`): aditivní spektrum
  převedené IFFT na vlnu, LP / HP / BP / notch filtry, 2 obálky, 2 LFO, mod
  matrix, efekty (distorze, delay, chorus, flanger, reverb, formant, EQ).

**Potřebuje:** nic, patche jsou vestavěné.

**Tlačítka:** varianta = **syntezátor** (Falcon, Slaughter, Tunefish 4),
preset = **patch**: Falcon 72 a Slaughter 123 stop testovacích projektů
WaveSabre (MIT; název stopy, u obecných názvů píseň + číslo), Tunefish 91
továrních patchů (bez „INIT“). Názvy jsou původní (i hrubé, např. „Sex Arp“).

**Hraní:**
- Strop hlasů `voices` (výchozí **8**, unisono se počítá), při přetečení se
  krade nejstarší hlas. WaveSabre nemá citlivost na velocity (jako originál),
  Tunefish ano (podle patche).
- Hlasitost presetů je vyrovnaná tabulkou zisků z kalibrace host testu.
- Program change = patch, **CC 0** (bank select 0–2) = syntezátor pro další
  program change. Pitch bend ±2 půltóny, sustain CC 64.
- Mod wheel: WaveSabre přidá vibrato (až půl tónu), Tunefish je zdroj mod
  matrix. CC 76 rychlost vibrata / LFO 1, CC 5 glide (WaveSabre jen v mono
  patchích).

**Displej:** patch, pod ním syntezátor, číslo patche a hrající hlasy / strop.

**MIDI:** note on/off, program change, pitch bend, CC 0, 1, 5, 7, 11, 64, 76,
102–109, 120, 121, 123; kanál `channel` (0 = všechny).

**Nastavení:** `[demoscene] gain` (1,0), `synth` (1 Falcon, 2 Slaughter,
3 Tunefish 4), `preset` (1–123), `voices` (0 = výchozí 8, 1–64), `channel` (0).

**Výběr enginu SysExem:** `F0 7D 03 3B F7` (číslo 59).

> **Stav (2026-12-23):** ověřeno host testem `tests/demoscene` (všech 286
> patchů: ne-ticho, NaN, ladění f0, zátěž; ovládání) a kontrolou překladu pro
> Pi. Zátěž na PC (1 jádro i5-3570) při 8 hlasech: průměr Falcon ~11 %,
> Slaughter ~7 %, Tunefish ~5 %, nejhorší patche ~25–28 % → **odhad Pi 3
> (×10) průměrně 50–110 %, těžké patche přetíží** – na desce změřit (log
> „Render load“) a případně snížit `voices`. **Neověřeno:
> poslech, Windows exe, Pi 3** (viz `TODO_DEMOSCENE.md`, podrobnosti
> `README_DEMOSCENE.md`).

---

## Kde najít víc

- `ACRSynth_changes.md` – stručný přehled klíčů cfg, SysExu, tlačítek a CC
- `ACRSynth_internals.md` – jak jsou enginy zapojené do mt32-pi
- `TESTS_<ENGINE>.md`, `TODO_<ENGINE>.md` – testy, známé chyby a plány
- `docs/NAVRH_MT32PI_SETBFREE.md` – návrh, stav a průzkum kandidátů
- `sdcard/mt32-pi.cfg` – všechny volby s komentáři
- Build: `EXE_PERMIT.md` (Docker), ukázky: `tests/demo/build_demo.sh`
