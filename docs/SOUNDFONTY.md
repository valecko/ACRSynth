# SoundFonty z archive.org – původ, autoři, licence

Rešerše 90 SoundFontů (`.sf2`) ze sbírky
[free-soundfonts-sf2-2019-04](https://archive.org/details/free-soundfonts-sf2-2019-04),
které má uživatel v `out\win\soundfonts\`. Sepsáno 2026-12-11 jako podklad pro
rozdělení SoundFontů do skupin (enginů) v ACRSynth, viz `TODO_ACRSynth.md`.

## Jak rešerše vznikla

- **Hlavičky souborů:** každý SF2 má blok INFO (název, autor, datum, copyright,
  komentář, editor). Vypsal je nástroj `tests\soundfont\sf2_info.py` (deník
  `TESTS_ACRSynth.md`). Je to nejspolehlivější zdroj, protože to napsal autor
  sám. Hlavičky ale nejsou neomylné: datum bývá prázdné nebo nesmyslné (např.
  `15 8 95` u banky z roku 2001) a copyright si někdy píše ten, kdo soubor jen
  převedl.
- **Web:** stránky autorů, Polyphone, FluidSynth wiki, MuseScore, Debian/Arch
  balíčky, fóra (VOGONS, Doomworld, ScummVM, KVR), seznam
  [gmsynths.blogspot.com](http://gmsynths.blogspot.com/2014/05/list-of-some-gm-soundfonts-and-vsts.html)
  a index archivu Hammersound. Fóra VOGONS a musical-artifacts nešla stáhnout
  přímo. Údaje odtud jsou z výtahů vyhledávače a jsou označené *(nejisté)*.
- „Neznámé“ znamená, že ani hlavička, ani web nic neřekly.

## Sbírka jako celek

- **Kdo a kdy:** nahrál ji 14. 4. 2019 anonymní účet `world-data` (jednorázový
  e-mail) do sekce Community Audio. Má asi 6,4 GB a 90 souborů `.sf2`.
- **Popis:** celý popis zní „Soundfonts of Internet / Free use / GM Compatible /
  Most of them with 128 instruments“. Licence ani zdroje jednotlivých souborů
  uvedené nejsou.
- **Co to je:** posbíraná směs volně kolujících SoundFontů z let 1993–2019.
  „Free use“ je tvrzení toho, kdo sbírku nahrál, ne licence od autorů. Řada
  souborů je komerčních, pochází z ovladačů zvukových karet nebo obsahuje
  ripnuté samply.
- `GeneralUser GS v1.511.cfg` ve sbírce **není** (archive.org ho nemá v
  seznamu souborů). Do složky se dostal odjinud a jeho původ je neznámý.

## Historický kontext

- **Formát SoundFont:** vytvořila ho firma E-mu Systems pro Creative Labs.
  - 1994: karta Sound Blaster AWE32, formát SBK/SF1.
  - 1996: SF2.
  - 1998: SF2.01.
- **Velikost bank:** karty AWE32/AWE64/SB Live!/Audigy nahrávaly banky do RAM
  karty. Proto mají banky z té doby velikosti 1, 2, 4, 8, 32 nebo 64 MB a
  názvy jako „8MBGM“ nebo „32MbGM“.
- **Odkud banky pocházely:** kolem roku 2000 je sdílela komunita přes weby
  Hammersound, SoundFont Central nebo rkhive. Často je skládala z cizích bank
  (Chaos, Fanta GM, Cadenza, Roland a další). Licence se tehdy obvykle
  neřešily.
- **Novější banky:** po roce 2010 vznikají hlavně pro emulátory DOS her
  (DOSBox, ScummVM), pro MuseScore a pro hraní MIDI v softwarových syntezátorech
  (FluidSynth, VirtualMIDISynth). Editorem je typicky Polyphone.

## Přehled podle skupin

Sloupce:
- **Hlavička:** název (INAM) a autor (IENG) z bloku INFO.
- **Rok:** podle hlavičky nebo webu.
- **Licence:** podle autora (hlavička nebo jeho stránka).

### GM / GS – obecné banky

| Soubor | MB | Autor, rok | Původ a účel | Licence |
|---|---|---|---|---|
| GeneralUser GS v1.471 | 30 | S. Christian Collins (USA), v1.0 1997, v1.471 2017 | Ručně programovaná GM/GS banka z mnoha zdrojů, malá a vyvážená. **Výchozí SoundFont mt32-pi.** Nástupce 2.0 (2024) je na GitHubu. | Volná i pro komerční hudbu, smí se šířit (License v2.0) |
| GeneralUser_GS_SoftSynth v1.44 | 30 | S. Christian Collins, 2012 | Starší verze pro softwarové syntezátory | Jako výše |
| FluidR3_GM2-2 | 142 | Frank Wen, 2000–2002 (R3 vydán 25. 12. 2001) | Nejrozšířenější volná GM banka (Debian `fluid-soundfont-gm`), základ MuseScore General | Debian: MIT; v hlavičce ale stojí „DO NOT REDISTRIBUTE ANY OF THESE SAMPLES“, rozpor *(nejisté)* |
| MuseScore_General v0.1.3 | 208 | S. Christian Collins 2018 (z FluidR3Mono od M. Cowgilla a z FluidR3) | Výchozí zvuky notačního programu MuseScore 2.2–3; piano ze „Splendid Grand“ (AKAI, public domain), smyčce z VSCO 2. Hlavička uvádí v0.1.1. | MIT |
| SGM-V2.01 | 236 | „Shan“ (David Shan), 2002–2007 | Velká GM/GS kompilace; autor přiznal, že obsahuje několik komerčních samplů (Spectrasonics, Synthogy), a verzi 2.01 později odvolal | Sporná |
| SGM-v2.01-NicePianosGuitarsBass-V1.2 | 310 | Úprava „J.N.“ (soundfonts4u), 2018 | SGM s vyměněným pianem (Salamander Grand), kytarou (Keith Smith) a basami (Turtle Sounds, Karoryfer) | Sporná (základ SGM) |
| Arachno 1.0 | 148 | Maxime Abbey (Arachnosoft, Francie), 2003–2010 | Vznikla z MagicSF; zvuky z Roland D-50/Sound Canvas, Korg, Yamaha, E-mu…; pro hudbu starých her (DOOM, Duke 3D) | Zdarma ke stažení, „all rights reserved“, jen osobní použití |
| Timbres Of Heaven 3.4 Final | 377 | Don Allen (midkar.com), 2016–2017 | Velká GM/GS/XG + SFX kompilace, oblíbená pro hry | **Jen osobní použití, šíření jen s písemným svolením** |
| Musica Theoria v2 | 29 | „JeffD“ | Kompilace z Chaos12m, Advance GM, rocknroll GM, JNS-GM | Prohlášená za public domain (Polyphone) |
| ChoriumRevA | 28 | „openwrld“ (OpenWorld), 2003 | Ladění parametrů Chorium (samply beze změny); dodává se s VirtualMIDISynth | „All rights reserved to the author“ |
| Florestan Basic GM GS | 3 | Nando Florestan | Malá GM/GS sada; původ samplů je nejasný (Sound Canvas nebo starší Fluid) | Public domain |
| TimGM6mb | 6 | Tim Brechbill, 2004 | Malá GM banka, výchozí v MuseScore 1.x; část samplů nahrál sám | GPL-2 |
| Jnsgm (JNS-GM v2.0) | 32 | Jordi Navarro Subirana (Barcelona), 1999 | 32MB GM banka pro SB Live!; samply převzaly další banky | Public domain (Polyphone) |
| WeedsGM3 | 52 | Rich „Weeds“ Nagel, 2006–2010 | GM banka z komerčních, vlastních a volných samplů pro EMU8000/10K; oblíbená v komunitě Doom | „Some rights reserved“ |
| ph-gm2 | 38 | Hlavička: „User Bank“, editor Vienna, 1998 | Neznámý původ | Neznámá |
| PC51d (PersonalCopy) | 56 | Jim Roe (PersonalCopy.com), 2001–2008 | Volná GM/GS kompilace | Zdarma, formální licence neznámá |
| Unison | 28 | Peter Jevnisek („Aweman“) | Úsporná GM/GS banka: 128 GM, 30 GS variací, 10 bicích (i CM-64/32L) | Public domain (Polyphone) |
| UHD3 (Unison HD 3.31) | 64 | Peter Jevnisek a Chris Wadge, 2018 | Rozšířený Unison pro hry (DOSBox, ScummVM) | „Not for commercial distribution“ |
| FatBoy v0.786 | 315 | Chris Wadge („cwadge“, fatboy.site), 2018 | „Když na velikosti nezáleží“: 128 GM, 129 GS variací, 23 bicích; pro klasické hry | Volné použití, nesmí se prodávat, úpravy přejmenovat |
| DSoundFont V4 (beta) | 553 | Strix SoundFont Team, 2019 | Kompilace z public domain zdrojů (i z PD verze Airfont), nesvobodné samply prý odstraněny; GM/SC-55 | CC0 (v hlavičce) |
| The Fairy Tale Bank v1.21 | 200 | „Elf of Happy and Love“, 2019 | Roland GS banka pro hudbu „Fairy Tale / Flower Angel“; z Airfont 380, Fanta GM, Realfont, Cadenza, E-mu, Chorium, SGM, Roland… | CC BY-NC-SA 4.0 (ale obsahuje cizí samply) |
| The Xioad Bank | 62 | Chris Huitron, ~2000 | 64MB banka pro SB Live! z PersonalCopy, Unison, Taiji Generation, Chaos 12MB | „Free use“ |
| RealFont 2.1 | 101 | „Milo and friends“ (Kickme.to/realfont) | GM/GS kompilace | Public domain (v hlavičce) |
| Reality GM GS | 31 | Neznámý | GM/GS banka, použitá v dalších kompilacích | Public domain (v hlavičce) |
| Jurgen GM GS Bank | 61 | „Jurgen“ (Univerzita Trier) | GM/GS kompilace („Enjoy and Improve!!“) | Public domain (v hlavičce) |
| MagicSF 2.0 | 68 | Dennis „Magic“ Deutschmann, 1999 | Vyvážená GM sada (hlasitost, dozvuk); základ Arachno | Neuvedená |
| Ultimate GM/GS v0.9 | 8 | Frank Wen, 1998 | Raná práce autora FluidR3 | Neuvedená |
| GMExtBank | 127 | hdinomgg@hotmail.com, 2012 („Ibiza 2012“) | Rozšířená GM banka | Public domain (v hlavičce) |
| 32MbGMStereo (NTONYX) | 31 | Yuri Smolyakov / NTONYX, 2000–2001 | Volná 32MB GM banka pro karty AWE/Live; doporučená na wiki mt32-pi | Freeware |
| Aspirin 160 GMGS 2015 | 16 | Lee Kwon-hyung (Korea, podle hlavičky JClive) | GM/GS banka, „Update 2015“ | Hlavička: public domain; synthfont.com: nesmí se nahrávat jinam bez svolení |
| bennetng AnotherGS v2.1 | 33 | Bennet Ng (Hongkong) | Vyvážená kompilace z Akai, Cadenza, Chaos12MB, E-mu, FantaGM, Fluid2, Roland…; hlavička říká „AnotherXG v2.1“ | Neuvedená, obsahuje komerční samply |
| JClive 2.1 | 50 | Pak Tae-seong (Korea) | Část dat z Aspirin, FantaGM32 a E-mu (podle korejského komentáře) | Zákaz komerčního použití |
| 16.5mg GM/GS/MT32 v2.51 | 16 | „LuckyMax“, 1998–2001 | GM/GS banka s mapou MT-32 (416 presetů); MT-32 jen přibližně | Neuvedená |
| 24.1mg Mega Sound v2.0 | 24 | Kim Jung-Hoon a RiceBug, Sound Ring Team (Korea), 1997 | Banka pro SB Live! | Zákaz komerčního použití bez svolení |
| 27.3mg Symphony Hall | 27 | Neznámý | Orchestrální GM banka | Public domain (v hlavičce) |
| 41.8mg Saphyr 2000 | 41 | Saphyr 2000 enr. (Kanada) | GM/GS s mnoha variacemi v bank select | Neuvedená |
| cadenza-lp | 44 | Hlavička: „Cadenza Bank + Merlin twist“, GoNet | Cadenza (Joe Gunawan, orchestr a dechy) upravená týmem Merlin; část samplů z CD Creative „Musician's Treat“ | Neuvedená |
| Acapella GM | 20 | „Stain“, 2019 | Hlasová banka: „Stain sings everything“ (všechny nástroje zpívané) | Neuvedená |
| Soundfont SOMSAK 2016 V2.8 | 171 | „SOMSAK2009“ (Thajsko, zone-it.com), 2009–2015 | Neznámý původ, pravděpodobně kompilace | Neuvedená |

### Roland – Sound Canvas, SCC-1, MT-32

**Hlavní zjištění:** čtyři soubory s „SC-55“ nebo „SCC-1“ v názvu mají v
hlavičce `Copyright 1996 Roland Corporation U.S.` a `960920 ver. 1.00.16`. To
je **Roland GS Sound Set z Windows** (`gm.dls`, Microsoft GS Wavetable SW Synth).
Microsoft si ho od Rolandu licencoval v roce 1996. Nejde tedy o samply ze
skutečného SC-55, ale o jeho zmenšenou softwarovou verzi (asi 3 MB samplů).
Skutečné ROM SC-55 používá engine SC-55 v ACRSynth.

| Soubor | MB | Hlavička / autor | Původ | Licence |
|---|---|---|---|---|
| Microsoft_gm | 3 | „gm.sf2“, Roland Corporation, 1996 | Převod `gm.dls` z Windows do SF2 | Roland/Microsoft, šířit nelze |
| Roland_SCC-1_scc1t2 | 3 | „GS sound set (16 bit)“, Roland 1996 | `gm.dls`, známý jako SCC1T2; oblíbený pro Doom | Roland, šířit nelze |
| Roland_SC-55 | 25 | Roland 1996, `960920` | `gm.dls` (rozšířený) | Roland |
| Roland_SC-55_by_StrikingUAC | 54 | Roland 1996, `960920` | StrikingUAC (Duke4.net, 2013); podle hlavičky založené na `gm.dls` *(nejisté, zda doplněné o samply ze SC-55 MkII)* | Roland |
| Roland_SC-55_v1.1 full pack | 9 | „GS sound set (16 bit)“, „Tuned, Articulated and Optimizated by Dj Tony 2007“ | `gm.dls` doladěné DJ Tonym | Roland |
| Roland_SC-55_v2.2_by_Patch93_and_xan1242 | 45 | „SC-55.sf2“ | Fanouškovská banka Patch93 (~2014) s opravami od xan1242; známá nevyvážeností (bicí jsou moc hlasité) | Neuvedená, samply Roland |
| SC-55 | 131 | „SC-55.sf2“ | Neznámý autor, možná Patch93 v2.0 *(nejisté)* | Neuvedená |
| Roland SOUNDCanvas SC-55 Up | 177 | Bez autora | Neznámý | Neuvedená |
| Roland_SC-88 | 22 | „Roland SC-88“, 116 presetů | Pravděpodobně z dema Roland Sound Canvas VA (autor „Mr Sanic“) *(nejisté)* | Roland |
| MT32 | 7 | „Roland MT32 Soundfont“, Zandro, 21. 1. 2006, „Very early release“ | Raná sada Zandra Reveilla s mapou nástrojů MT-32 (nejde o syntézu LA) | Neuvedená |

### Zvukové karty a čipy

| Soubor | MB | Hlavička / autor | Původ a účel | Licence |
|---|---|---|---|---|
| Creative_1mgm | 1 | „General MIDI“, E-mu 1993 | Banka 1 MB ROM karty AWE32 (CT1MGM) | Proprietární (Creative/E-mu) |
| CT2MGM | 2 | „2GMGSMT Rev N++“, E-mu Sound Central 1995–1998 | Výchozí 2MB banka ovladačů SB Live!/Audigy | Proprietární |
| Creative Labs 2M GM (2gmgsmt) | 2 | „2GMGS E-mu Rev N“ | 2MB GM s variacemi GS a mapou MT-32 | Proprietární |
| Creative Labs 4M GM (4gmgsmt) | 4 | „4MB GMGSMT“, Tim Swartz, Mike Struble, Ed Dickie, E-mu 1996 | 4MB GM s variacemi GS a MT-32 | Proprietární |
| CREATIVE_8MBGM | 7 | „8MBGM E-mu Rev B“ | Standardní 8MB banka E-mu (CD SB Live!) | Proprietární |
| CT8MGM / Creative (emu10k1) 8MBGMSFX | 7 | „8MBGSFX E-mu Rev B“, E-mu 1997 | Stejná 8MB banka s GS SFX (dva skoro stejné soubory) | Proprietární |
| CREATIVE_28MBGM | 28 | „28MB General MIDI“, Seok-Kwee Chew, Tim Swartz, Janis Chaffin, Creative 2006 | Banka z CD ovladačů Sound Blaster X-Fi | Proprietární |
| Gus1live_v12 | 16 | „UltraSound.ini banks“, © 1992–1993 EYE&I Productions a Advanced Gravis | Patche karty Gravis UltraSound převedené do SF2 | Gravis, šířit nelze |
| OPL-3_FM_128M (Sound Blaster 16) | 129 | Zandro Reveille, 24. 3. 2009 | Navzorkovaný FM čip Yamaha YMF262 (OPL3) ze Sound Blasteru 16; v Debianu jako `opl3-soundfont` | CC BY-SA 4.0 (Debian) |
| FMSynthesis 1.40 | 124 | Bez autora, 2018-06-22 | Neznámý, zřejmě napodobení FM syntézy | Neznámá |
| Yamaha_XG_Sound_Set | 4 | „XG Sound Set (Re-Map)“, K.C. Miyaoku, Yamaha 1998 | Sada softwarového syntezátoru Yamaha (S-YXG), přemapovaná na XG/GS Zandrem Reveillem (ZSF) | Yamaha, šířit nelze |
| synergi-8mb | 8 | „sYnerGi v1“, Darrell Marjoram, 1999 | Banka ze samplů Roland SC-88, Akai, Kurzweil a vlastních nahrávek; později komerční | Sporná |

### Merlin (GoNet)

Banky „Merlin“ vydával brazilský web GoNet (`soundfonts.gonet.biz`, e-mail
`merlin-3@ig.com.br`) v letech 1998–2003. Jde o ručně sestavené GM sady
vyvážené podle Roland Sound Canvas. Některé byly zdarma (GM, Creative, Silver),
jiné placené („Pro“ za kredity). Hlavičky jsou ve všech stejné: „You may use
this bank as desired for your personal non commercial purpose“.

| Soubor | MB | Název v hlavičce, rok | Poznámka |
|---|---|---|---|
| merlin_audigy v1.14 | 37 | MERLIN Audigy 1.14 | Velikost pro RAM karty Audigy |
| merlin_creative v4.15 | 23 | MERLIN Creative 4.15 | Pro karty Creative, zdarma |
| merlin_GMpro v3.15 | 47 | Merlin GM Pro 3.15, 2000 | Placená |
| merlin_gmv32 v3.2 | 34 | **Merlin GM Elite 5.10**, 2000 | Název souboru neodpovídá obsahu |
| merlin_gold v4.10 | 37 | MERLIN GOLD Plus 4.10 | |
| merlin_grand v5.37 | 59 | Merlin Grand 5.37, 2003 | Zaměřená na piano |
| merlin_orchestra v1.40 | 68 | Merlin Orchestra 1.40, 2003 | Orchestrální |
| merlin_silver v4.10 | 11 | **Merlin Silver 2.30** | Nejmenší, zdarma; název souboru neodpovídá |
| merlin_special v2.05 | 55 | Merlin Special 2.05, 1998 | composition-contest.com |
| merlin_symphony v1.21 | 163 | Merlin Symphony 1.21, 1998 | Smyčcový kvartet a orchestr, bicí GS |
| merlin_vienna v3.20 | 86 | Merlin Vienna 3.20, 1998 | Kvalitní, placená |

Licence: všechny jen pro osobní a nekomerční použití, placené banky
pravděpodobně nebyly k volnému šíření určené.

### Retro – herní konzole a 8bit

| Soubor | MB | Hlavička / autor, rok | Původ | Licence |
|---|---|---|---|---|
| 8bitsf | 6 | „The NES Soundfont“, The Eighth Bit, 2009 | Napodobení zvukového čipu NES (2A03) | © The Eighth Bit |
| GXSCC_gm_033 | 0,1 | „GXSCC-FM GM 0.33“, Zandro Reveille, 2006 | Napodobení japonského přehrávače GXSCC (GASHISOFT), který hraje MIDI jako chiptune | Neuvedená |
| Nintendo_64 ver 2.0 | 12 | IkaMusumeYiyaRoxie, 2018 | Samply z her N64, inspirováno SNES bankou od Dotsarecool | Samply Nintendo |
| Super_Nintendo Unofficial update | 2 | „SNES v0.2“, Alex Losego (Dotsarecool) 2014, neoficiální úprava Roxie 2018 | Každý sampl z nějaké SNES hry | Samply Nintendo, Rare, Capcom… |
| The Ultimate Megadrive Soundfont v1.5 | 60 | The Eighth Bit, 2009 | Napodobení Sega Mega Drive / Genesis (YM2612 + PSG) | „All Rights Reserved“ |
| The Ultimate Wii Soundfont V1 | 17 | „Mr.Sanic“ (GlitchKill), 2017 | Samply z her pro Wii | Samply Nintendo, SEGA |

### Nokia – zvuky mobilních telefonů

| Soubor | MB | Hlavička / autor, rok | Původ |
|---|---|---|---|
| Nokia_30 | 2 | Bryan Bilocura (digital-chaos.net), 2003 | Zvuky telefonů Nokia 3510, 3595, 5100, 6100, 6220, 6610, 6800, 7210, 7250 |
| Nokia_S30 | 6 | „Symbian S30 Sound Canvas“, SynthFont Viena | Neznámý autor |
| Nokia_3220 (RH-37) | 3 | MIDAPMI, 31 nástrojů | Nokia 3220 (2004) |
| Nokia_6230i (RM-72) | 0,2 | MIDAPMI, © 2003–2004 Nokia, 41 nástrojů | Nokia 6230i (2005) |
| Nokia Series 40 5th edition FP1 | 8 | MIDAPMI, © Nokia | Wavetable Series 40 ze SDK (Nokia Audio Suite 2, Mobile DLS / Beatnik) |

Licence: samply patří Nokii, šířit nelze.

### Velké banky z komerčních nástrojů

| Soubor | MB | Hlavička / autor, rok | Původ | Licence |
|---|---|---|---|---|
| airfont_320_neo | 19 | Milton Paredes, MPJ Factory Studios (Quito, Ekvádor), 2018 | Aktualizace Airfont 320 | Neuvedená |
| airfont_340 | 77 | Milton Paredes, 2004 | GM/GS banka střední velikosti | Neuvedená |
| airfont_380_final | 263 | Milton Paredes, 2007 | „Definitivní verze“; podle MIDI.org public domain, původ samplů nejasný (asi i komerční ROM) | Sporná |
| yamaha tyros 4_just_t4_fixed | 502 | Milton Paredes, 2018 („Just t4“) | Samply z keyboardu **Yamaha Tyros 4** (2010) | **Ripnuté komerční samply, šířit nelze** |
| SONiVOX_GS250 | 251 | SONiVOX, 2006 | **Komerční produkt** (99,95 USD), z knihovny Complete Symphonic Collection; dnes se už neprodává | **Komerční, šířit nelze** |

## Licence – co smí na SD kartu

Pravidlo projektu: ROM ani nesvobodná data nesmí do commitu ani do
`out\sdcard\`. SoundFonty si uživatel nahrává na kartu sám. Přehled tu je pro
případ, že by ACRSynth některé SoundFonty dodával sám:

- **Volně šiřitelné (lze dodat):** GeneralUser GS, MuseScore General (MIT),
  TimGM6mb (GPL-2), OPL-3 FM (CC BY-SA 4.0), DSoundFont (CC0), Unison, JNS-GM,
  Musica Theoria, Florestan, RealFont, Reality, Jurgen, GMExtBank, Symphony Hall
  (public domain podle hlavičky nebo Polyphone). FluidR3 je v Debianu pod MIT,
  ale hlavička šíření zakazuje.
- **Volné jen nekomerčně nebo s podmínkami:** FatBoy, UHD3, Fairy Tale
  (CC BY-NC-SA, ale cizí samply), Merlin, Mega Sound, JClive, NTONYX, PC51d.
- **Nešířit:** všechny banky Creative/E-mu, Gravis, Roland (`gm.dls` a odvozené
  SC-55/SCC-1/SC-88), Yamaha XG, Tyros 4, SONiVOX, Nokia, konzolové rippy,
  Timbres of Heaven (výslovně jen se svolením), Arachno a Chorium (all rights
  reserved), Aspirin, SGM a AnotherGS (komerční samply).

## Poznámky pro ACRSynth

- **Paměť Pi 3:** FluidSynth načítá celý soubor do RAM a Pi 3 má 1 GB. Nejvíc
  riskantní jsou DSoundFont V4 (553 MB) a Tyros 4 (502 MB). Nad 300 MB jsou
  ještě Timbres of Heaven, FatBoy a SGM NicePianos. Je potřeba ověřit na desce,
  zda se do RAM vejdou.
- **Názvy souborů vs. obsah:** u některých souborů hlavička uvádí jinou verzi
  nebo jiný název (Merlin gmv32 = GM Elite 5.10, Merlin Silver 4.10 = 2.30,
  AnotherGS = AnotherXG, MuseScore 0.1.3 = 0.1.1). Pro menu je lepší název
  souboru.

## Návrh skupin (enginů)

Každá skupina je podsložka `soundfonts/<skupina>/` a v menu vlastní engine
(„SF <skupina>“). Uvnitř je varianta = SoundFont a preset = program. Soubory
ležící přímo v `soundfonts/` zůstávají pod enginem „SoundFont“. Rozdělení je jen
přesun souborů na kartě, takže jde kdykoli změnit bez zásahu do kódu.

| Engine (složka) | Počet | Co v něm je | Soubory |
|---|---|---|---|
| **SF GM** (`GM`) | 13 | Moderní a ověřené GM/GS banky, první volba pro MIDI soubory | GeneralUser GS 1.471, GeneralUser SoftSynth 1.44, FluidR3, MuseScore General, Arachno, Chorium, Unison, UHD3, NTONYX 32Mb, PC51d, WeedsGM3, TimGM6mb, Florestan |
| **SF Classic** (`Classic`) | 19 | Komunitní banky z doby SB Live! (1997–2003), často kompilace | JNS-GM, Musica Theoria, MagicSF, Ultimate (Frank Wen), Xioad, RealFont, Reality, Jurgen, GMExtBank, AnotherGS, JClive, Aspirin, 16.5mg LuckyMax, 24.1mg Mega Sound, 27.3mg Symphony Hall, 41.8mg Saphyr, cadenza-lp, ph-gm2, tgk3 |
| **SF Roland** (`Roland`) | 10 | Roland GS sada z Windows (`gm.dls`) a odvozené „SC-55“, SC-88, mapa MT-32 | Microsoft_gm, SCC-1, Roland_SC-55, SC-55 by StrikingUAC, SC-55 v1.1, SC-55 v2.2 Patch93, SC-55, SC-55 Up, SC-88, MT32 |
| **SF Cards** (`Cards`) | 13 | Banky zvukových karet a napodobení čipů | Creative 1MB, 2MB (×2), 4MB, 8MB (×3), 28MB, Gravis UltraSound, OPL-3 FM, FMSynthesis, Yamaha XG, sYnerGi |
| **SF Merlin** (`Merlin`) | 11 | Rodina bank Merlin (GoNet, 1998–2003) | Audigy, Creative, GM Pro, GM Elite (gmv32), Gold, Grand, Orchestra, Silver, Special, Symphony, Vienna |
| **SF Retro** (`Retro`) | 12 | Herní konzole, 8bit, mobilní telefony a kuriozity | NES (8bitsf), GXSCC, N64, SNES, Megadrive, Wii, Nokia 30, S30, 3220, 6230i, S40, Acapella |
| **SF Large** (`Large`) | 12 | Velké banky (150–553 MB), riziko pro RAM Pi 3 | airfont 320 neo, 340, 380, Tyros 4, SGM, SGM NicePianos, Timbres of Heaven, FatBoy, Fairy Tale, SONiVOX GS250, SOMSAK, DSoundFont V4 |

Celkem 90 souborů v 7 skupinách. Poznámky k rozdělení:
- **Velikost vs. rodina:** airfont 320/340 jsou malé, ale patří k rodině
  airfont, proto jsou v Large. MuseScore General (208 MB) a Merlin Symphony
  (163 MB) zůstávají ve své rodině, do RAM se vejdou.
- **16.5mg LuckyMax** má mapu MT-32, ale jde o komunitní kompilaci, proto
  Classic. Skutečný MT-32 je engine MT-32 (Munt).
- **Počet enginů v menu:** přibude 7 položek. Pokud je to moc, lze sloučit
  Merlin do Classic a Cards s Roland (zbude 5).
