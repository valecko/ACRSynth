//
// controllermap.cpp
//
// ACRSynth: knoby a táhla MIDI klávesnice -> parametry enginů (viz controllermap.h).
//
// Tabulky používají jen CC, kterým engine už rozumí (README_ACRSynth.md, sekce
// enginů). Multitimbrální enginy (MT-32, SoundFont, OPL3, JV-880) mají na táhlech
// hlasitost MIDI kanálů, Hammond táhla rejstříků (setBfree CC 70-78).
//
// This file is part of ACRSynth (mt32-pi fork), GPLv3+.
//

#include "controllermap.h"

namespace
{
	constexpr u8 None = 0xFF;
	constexpr u8 Same = 0xFF;

	// Zkratky pro tabulky
	constexpr CControllerMap::TTarget N = {None, Same, false, nullptr};
	constexpr CControllerMap::TTarget CC(u8 nCC, const char* pName) { return {nCC, Same, false, pName}; }
	constexpr CControllerMap::TTarget CCInv(u8 nCC, const char* pName) { return {nCC, Same, true, pName}; }
	constexpr CControllerMap::TTarget Ch(u8 nCC, u8 nChannel, const char* pName) { return {nCC, nChannel, false, pName}; }

	// Táhla = hlasitost kanálů 1-8 a bicí (kanál 10), jako mixpult GM
	#define GM_MIXER_FADERS \
		{Ch(7, 0, "Ch1 volume"), Ch(7, 1, "Ch2 volume"), Ch(7, 2, "Ch3 volume"), Ch(7, 3, "Ch4 volume"), Ch(7, 4, "Ch5 volume"), \
		 Ch(7, 5, "Ch6 volume"), Ch(7, 6, "Ch7 volume"), Ch(7, 7, "Ch8 volume"), Ch(7, 9, "Drums volume")}

	// Pořadí podle TSynth (include/synth/synth.h)
	const CControllerMap::TProfile Profiles[] = {
		// 0 MT-32: části 1-8 na kanálech 2-9, rytmus na kanálu 10
		{{CC(1, "Modulation"), CC(10, "Pan"), CC(11, "Expression"), CC(7, "Volume"), N, N, N, N},
		 {Ch(7, 1, "Part1 volume"), Ch(7, 2, "Part2 volume"), Ch(7, 3, "Part3 volume"), Ch(7, 4, "Part4 volume"),
		  Ch(7, 5, "Part5 volume"), Ch(7, 6, "Part6 volume"), Ch(7, 7, "Part7 volume"), Ch(7, 8, "Part8 volume"),
		  Ch(7, 9, "Rhythm volume")}},

		// 1 SoundFont (FluidSynth)
		{{CC(1, "Modulation"), CC(10, "Pan"), CC(91, "Reverb send"), CC(93, "Chorus send"), CC(11, "Expression"), N, N, N},
		 GM_MIXER_FADERS},

		// 2 Hammond (setBfree): táhla = rejstříky horního manuálu 16' ... 1' (nahoře = naplno)
		{{CC(1, "Leslie speed"), CC(80, "Percussion"), CC(92, "Vibrato/chorus"), CC(93, "Overdrive"), CC(91, "Reverb"),
		  CC(11, "Swell"), N, N},
		 {CCInv(70, "Drawbar 16'"), CCInv(71, "Drawbar 5 1/3'"), CCInv(72, "Drawbar 8'"), CCInv(73, "Drawbar 4'"),
		  CCInv(74, "Drawbar 2 2/3'"), CCInv(75, "Drawbar 2'"), CCInv(76, "Drawbar 1 3/5'"), CCInv(77, "Drawbar 1 1/3'"),
		  CCInv(78, "Drawbar 1'")}},

		// 3 DX7 (Dexed)
		{{CC(74, "Cutoff"), CC(71, "Resonance"), CC(5, "Portamento time"), CC(1, "Modulation"), CC(2, "Breath"),
		  CC(4, "Foot"), N, N},
		 {CC(7, "Volume"), CC(11, "Expression"), N, N, N, N, N, N, N}},

		// 4 OPL3
		{{CC(10, "Pan"), CC(11, "Expression"), N, N, N, N, N, N}, GM_MIXER_FADERS},

		// 5 MiniSynth
		{{CC(74, "Cutoff"), CC(71, "Resonance"), CC(94, "Detune"), CC(91, "Reverb"), N, N, N, N},
		 {CC(7, "Volume"), N, N, N, N, N, N, N, N}},

		// 6 Open303
		{{CC(74, "Cutoff"), CC(71, "Resonance"), CC(12, "Env mod"), CC(75, "Decay"), CC(16, "Accent"), CC(70, "Waveform"),
		  CC(5, "Slide time"), N},
		 {CC(7, "Volume"), CC(11, "Expression"), N, N, N, N, N, N, N}},

		// 7 Plaits
		{{CC(70, "Harmonics"), CC(74, "Timbre"), CC(71, "Morph"), CC(72, "Decay"), CC(73, "LPG colour"), N, N, N},
		 {CC(7, "Volume"), CC(11, "Expression"), N, N, N, N, N, N, N}},

		// 8 AMY: filtr Juno-6 jen na kanálu 1
		{{Ch(70, 0, "Juno cutoff"), Ch(71, 0, "Juno resonance"), N, N, N, N, N, N},
		 {CC(7, "Volume"), N, N, N, N, N, N, N, N}},

		// 9 JV-880 (performance: části na kanálech 1-8, bicí 10)
		{{CC(1, "Modulation"), CC(10, "Pan"), CC(91, "Reverb send"), CC(93, "Chorus send"), CC(11, "Expression"), N, N, N},
		 GM_MIXER_FADERS},

		// 10 Physical (Elements + Rings)
		{{CC(71, "Geometry"), CC(74, "Brightness"), CC(72, "Damping"), CC(70, "Position"), CC(73, "Exciter colour"),
		  CC(91, "Space"), CC(1, "Vibrato"), CC(2, "Pressure")},
		 {CC(7, "Volume"), CC(11, "Expression"), N, N, N, N, N, N, N}},

		// 11 ePiano
		{{CC(74, "Treble"), CC(71, "Hardness"), CC(73, "Decay"), CC(72, "Release"), CC(77, "Trem/pan mode"), CC(76, "LFO rate"),
		  CC(70, "Overdrive"), CC(1, "Mod depth")},
		 {CC(7, "Volume"), CC(11, "Expression"), N, N, N, N, N, N, N}},

		// 12 STK
		{{CC(70, "Param A"), CC(71, "Param B"), CC(72, "Param C"), CC(73, "Param D"), CC(1, "Vibrato"), CC(2, "Breath"), N, N},
		 {CC(7, "Volume"), CC(11, "Expression"), N, N, N, N, N, N, N}},

		// 13 Aeolus: táhla = rejstříky (nad polovinou zapnuto)
		{{CC(11, "Swell"), CC(91, "Reverb"), CC(1, "Tremulant"), CC(90, "Pedal coupler"), CC(106, "Principal 4'"),
		  CC(108, "Quint 2 2/3'"), CC(115, "Krumhorn 8'"), CC(118, "Ped Octave 8'")},
		 {CC(102, "Principal 8'"), CC(103, "Rohrflote 8'"), CC(104, "Gemshorn 8'"), CC(107, "Flute 4'"), CC(109, "Octave 2'"),
		  CC(111, "Mixtur V"), CC(113, "Trumpet 8'"), CC(114, "Oboe 8'"), CC(116, "Ped Subbass 16'")}},

		// 14 JX10
		{{CC(74, "Cutoff"), CC(71, "Resonance"), CC(79, "Filter env"), CC(5, "Glide"), CC(73, "Attack"), CC(75, "Decay"),
		  CC(72, "Release"), CC(76, "LFO rate")},
		 {CC(7, "Volume"), CC(11, "Expression"), CC(77, "Vibrato/PWM"), CC(1, "Mod depth"), N, N, N, N, N}},

		// 15 OB-Xd
		{{CC(74, "Cutoff"), CC(71, "Resonance"), CC(79, "Filter env"), CC(5, "Glide"), CC(73, "Attack"), CC(75, "Decay"),
		  CC(72, "Release"), CC(76, "LFO rate")},
		 {CC(7, "Volume"), CC(11, "Expression"), CC(78, "LFO depth"), CC(94, "Osc2 detune"), CC(1, "Vibrato"), N, N, N, N}},

		// 16 Piano
		{{CC(74, "Brightness"), CC(71, "Hardness"), CC(73, "Decay"), CC(72, "Release"), CC(76, "Stereo width"), CC(77, "Fine tune"),
		  CC(78, "Stretch tuning"), CC(94, "Random tuning")},
		 {CC(7, "Volume"), CC(11, "Expression"), N, N, N, N, N, N, N}},

		// 17 IMFC: CC firmwaru karty (FB-01); táhla = hlasitost kanálů 1-8 (konfigurace
		// "mono 8" a hry Sierra hrají každý nástroj na vlastním kanálu). Portamento
		// firmware zapne jen hodnotou 127 a vypne 0.
		{{CC(1, "Modulation"), CC(2, "Breath"), CC(4, "Foot"), CC(5, "Portamento time"), CC(10, "Pan"), CC(65, "Portamento"),
		  N, N},
		 GM_MIXER_FADERS},

		// 18 SC-55 (Nuked-SC55): GS modul, táhla = mixpult GM (kanály 1-8, bicí 10);
		// knoby = CC, které firmware SC-55 přijímá (CC 71-74 až od SC-88)
		{{CC(1, "Modulation"), CC(10, "Pan"), CC(91, "Reverb send"), CC(93, "Chorus send"), CC(11, "Expression"),
		  CC(5, "Portamento time"), CC(65, "Portamento"), N},
		 GM_MIXER_FADERS},

		// 19 SoundScape (86Box): GM karta bez efektů, táhla = mixpult GM (kanály 1-8,
		// bicí 10); knoby = základní CC GM, které firmware karty přijímá
		{{CC(1, "Modulation"), CC(10, "Pan"), CC(11, "Expression"), CC(64, "Sustain"), N, N, N, N},
		 GM_MIXER_FADERS},

		// 20 OPL4 (YMF278B + YRW801, přehrávač z 86Boxu): GM bez efektů, táhla = mixpult
		// GM (kanály 1-8, bicí 10); knoby = CC, které přehrávač zpracuje (CC 91 >= 64
		// zapne pseudo-reverb čipu, CC 1 = hloubka vibrata)
		{{CC(1, "Modulation"), CC(10, "Pan"), CC(11, "Expression"), CC(64, "Sustain"), CC(91, "Pseudo reverb"), N, N, N},
		 GM_MIXER_FADERS},

		// 21 SID (reSIDfp, 3 hlasy): knoby = filtr, šířka pulzu a ADSR programu
		// (program change je vrátí), táhla = hlasitost, mod wheel (vibrato / PWM), LFO
		// a rychlost arpeggia
		{{CC(74, "Cutoff"), CC(71, "Resonance"), CC(70, "Pulse width"), CC(80, "Filter type"), CC(73, "Attack"),
		  CC(75, "Decay"), CC(79, "Sustain"), CC(72, "Release")},
		 {CC(7, "Volume"), CC(11, "Expression"), CC(1, "Vibrato/PWM"), CC(76, "LFO rate"), CC(77, "PWM depth"),
		  CC(78, "Arp speed"), N, N, N}},

		// 22 Chips (8bitové čipy, nástroj na každém MIDI kanálu): knoby = CC, které MIDI
		// vrstva zpracuje (CC 1 = hloubka vibrata, CC 10 jen SAA1099 a HuC6280),
		// táhla = mixpult GM (kanály 1-8, bicí 10)
		{{CC(1, "Vibrato"), CC(10, "Pan"), CC(11, "Expression"), CC(64, "Sustain"), N, N, N, N},
		 GM_MIXER_FADERS},

		// 23 Theremin: výška jen z MIDI not; K1 = délka klouzání (glide), dál vibrato,
		// barva, formant, šum a echo; táhlo 1 = anténa hlasitosti (držená nota + táhlo)
		{{CC(5, "Glide time"), CC(76, "Vibrato rate"), CC(77, "Vibrato depth"), CC(70, "Waveform"), CC(74, "Formant"),
		  CC(17, "Noise/drift"), CC(91, "Echo mix"), N},
		 {CC(2, "Volume antenna"), CC(7, "Volume"), CC(11, "Expression"), CC(18, "Echo time"), CC(19, "Echo feedback"),
		  CC(71, "Formant amount"), CC(78, "Vibrato delay"), N, N}},
		// 21 SID, 22 Chips, 23 Theremin: enginy z jiných podsessionů, zde jen prázdné

		// 24 Sampler (Akai S1000/S3000, E-mu EIII / EOS): knoby relativně k programu
		// (64 = hodnota z obrazu) – filtr, obálka hlasitosti, LFO 1; táhla = hlasitost,
		// expression, mod wheel (hloubka LFO podle programu), pan
		{{CC(74, "Cutoff"), CC(71, "Resonance"), CC(79, "Filter env"), CC(73, "Attack"), CC(75, "Decay"),
		  CC(72, "Release"), CC(76, "LFO rate"), CC(77, "LFO depth")},
		 {CC(7, "Volume"), CC(11, "Expression"), CC(1, "Mod wheel"), CC(10, "Pan"), N, N, N, N, N}},

		// 25 AudioPCI (banky ECW ovladače Ensoniq AudioPCI): GM bez efektů, táhla =
		// mixpult GM (kanály 1-8, bicí 10); knoby = CC, které přehrávač zpracuje
		// (CC 1 = vibrato podle citlivosti patche)
		{{CC(1, "Modulation"), CC(10, "Pan"), CC(11, "Expression"), CC(64, "Sustain"), N, N, N, N},
		 GM_MIXER_FADERS},

		// 26 FM Chips (FM čipy Yamaha, nástroj na každém MIDI kanálu): knoby relativně
		// k patchi (64 = hodnota patche) – modulační index (TL modulátorů), feedback,
		// algoritmus, obálka nosičů, vibrato; táhla = mixpult GM (kanály 1-8, bicí 10)
		{{CC(74, "Mod index"), CC(71, "Feedback"), CC(70, "Algorithm"), CC(73, "Attack"), CC(75, "Decay"),
		  CC(72, "Release"), CC(1, "Vibrato"), CC(76, "Vibrato rate")},
		 GM_MIXER_FADERS},

		// 27 Granular (Beads): knoby = pozice, velikost, hustota, textura, výška zrn
		// (64 = 0, ±24 půltónů), rozptyl, zpětná vazba (u vln Beads volba banky), reverb;
		// táhla = hlasitost, dry/wet, freeze (nad polovinou zapnuto), náběh, uvolnění, expression
		{{CC(70, "Position"), CC(71, "Size"), CC(72, "Density"), CC(73, "Texture"), CC(74, "Pitch"), CC(75, "Spread"),
		  CC(76, "Feedback"), CC(91, "Reverb")},
		 {CC(7, "Volume"), CC(77, "Dry/wet"), CC(69, "Freeze"), CC(78, "Attack"), CC(79, "Release"), CC(11, "Expression"),
		  N, N, N}},

		// 28 Vector (Prophet VS / Wavestation): knoby = joystick X, Y (64 = střed), cutoff,
		// rezonance, rychlost obálky vektoru a řad vln (64 = jak v presetu), náběh, uvolnění,
		// rychlost LFO; táhla = hlasitost, expression, obálka filtru, decay, chorus,
		// LFO na vektor (kruh), vibrato
		{{CC(16, "Vector X"), CC(17, "Vector Y"), CC(74, "Cutoff"), CC(71, "Resonance"), CC(18, "Vector rate"),
		  CC(73, "Attack"), CC(72, "Release"), CC(76, "LFO rate")},
		 {CC(7, "Volume"), CC(11, "Expression"), CC(79, "Filter env"), CC(75, "Decay"), CC(93, "Chorus"),
		  CC(19, "LFO vector"), CC(77, "Vibrato"), N, N}},

		// 29 Faust (fyzikální modely): knoby = tlak smyčce / dechu, místo smyčce / úderu /
		// drnknutí, jas, charakter (rychlost smyčce, plátek, šum dechu, útlum vyšších módů),
		// náběh, uvolnění (dusítko), doznění, rychlost vibrata; táhla = hlasitost,
		// expression, dozvuk, hloubka vibrata / tremola (mod wheel)
		{{CC(2, "Pressure"), CC(16, "Position"), CC(74, "Brightness"), CC(17, "Character"), CC(73, "Attack"),
		  CC(72, "Release"), CC(75, "Decay"), CC(76, "Vibrato rate")},
		 {CC(7, "Volume"), CC(11, "Expression"), CC(91, "Reverb"), CC(1, "Vibrato"), N, N, N, N, N}},

		// 30 Tape (Mellotron / Chamberlin): knoby = wow, flutter, délka pásku, náběh hlavy,
		// tón, saturace, šum, rychlost motoru (64 = jmenovitá); táhla = hlasitost,
		// expression, uvolnění, nestejné ladění kláves
		{{CC(16, "Wow"), CC(17, "Flutter"), CC(18, "Tape length"), CC(73, "Attack"), CC(74, "Tone"),
		  CC(19, "Saturation"), CC(80, "Noise"), CC(81, "Speed")},
		 {CC(7, "Volume"), CC(11, "Expression"), CC(72, "Release"), CC(82, "Key detune"), N, N, N, N, N}},

		// 31 Bristol (Minimoog, Voyager, Prophet-5, OB-X, Juno-60, Odyssey): knoby = ovladače
		// panelu emulace (cutoff, rezonance, obálka filtru, VCA náběh / pokles / uvolnění, LFO,
		// glide); táhla = hlasitost, expression, modulační kolečko, ladění oscilátoru 2
		{{CC(74, "Cutoff"), CC(71, "Resonance"), CC(79, "Filter env"), CC(73, "Attack"), CC(75, "Decay"),
		  CC(72, "Release"), CC(76, "LFO rate"), CC(5, "Glide")},
		 {CC(7, "Volume"), CC(11, "Expression"), CC(1, "Mod wheel"), CC(94, "Osc2 detune"), N, N, N, N, N}},

		// 32 TX81Z (4-operátorová FM Yamaha, TX81Z / DX11 / FB-01): knoby relativně k hlasu
		// (64 = hodnota hlasu) – algoritmus, feedback, úroveň modulátorů (jas), obálka všech
		// operátorů (náběh, pokles, uvolnění), rychlost a hloubka LFO; táhla = hlasitost,
		// expression, mod wheel (LFO podle hlasu)
		{{CC(70, "Algorithm"), CC(71, "Feedback"), CC(74, "Mod level"), CC(73, "Attack"), CC(75, "Decay"),
		  CC(72, "Release"), CC(76, "LFO rate"), CC(77, "LFO depth")},
		 {CC(7, "Volume"), CC(11, "Expression"), CC(1, "Mod wheel"), N, N, N, N, N, N}},

		// 33 CZ-101 (fázové zkreslení Casio): knoby relativně k tónu (64 = hodnota tónu) –
		// hloubka a rychlost obálky DCW (jas), náběh a uvolnění DCA, rozladění linky 2,
		// rychlost a hloubka vibrata; citlivost na velocity absolutně (0 = jako CZ-101);
		// táhla = hlasitost, expression, mod wheel (vibrato)
		{{CC(74, "DCW amount"), CC(71, "DCW rate"), CC(73, "Attack"), CC(72, "Release"), CC(94, "Detune"),
		  CC(76, "Vib rate"), CC(77, "Vib depth"), CC(70, "Velocity")},
		 {CC(7, "Volume"), CC(11, "Expression"), CC(1, "Mod wheel"), N, N, N, N, N, N}},

		// 34 GZ-70SP (GM modul Casio, GT913): táhla = mixpult GM (kanály 1-8, bicí 10);
		// knoby = CC GM úrovně 1 na kanálu klávesnice (firmware je zpracuje sám; GT913
		// nemá efekty, CC 91 / 93 se proto nepřiřazují)
		{{CC(1, "Modulation"), CC(10, "Pan"), CC(11, "Expression"), CC(64, "Sustain"), N, N, N, N},
		 GM_MIXER_FADERS},

		// 35 XG (DB50XG / MU10 / MU50, SWP00): táhla = mixpult GM (kanály 1-8, bicí 10);
		// knoby = CC GM/XG na kanálu klávesnice, které firmware zpracuje sám (dozvuk,
		// chorus, jas a rezonance filtru, obálka)
		{{CC(1, "Modulation"), CC(10, "Pan"), CC(91, "Reverb"), CC(93, "Chorus"), CC(74, "Brightness"),
		  CC(71, "Resonance"), CC(73, "Attack"), CC(72, "Release")},
		 GM_MIXER_FADERS},

		// 36 TG100 (GM modul Yamaha, GEW8 + YM3413): táhla = mixpult GM (kanály 1-8,
		// bicí 10); knoby = CC na kanálu klávesnice, které firmware TG100 zpracuje
		// (ověřeno host testem tests/tg100: CC 1, 7, 10, 11, 64, 91; CC 71-74 a 93
		// firmware ignoruje)
		{{CC(1, "Modulation"), CC(10, "Pan"), CC(11, "Expression"), CC(64, "Sustain"), CC(91, "Reverb"), N, N, N},
		 GM_MIXER_FADERS},

		// 37 Pd (patche Pure Data): knoby a táhla F1-F8 projdou do patche beze změny
		// (CC 20-27 a 70-77 přes [ctlin], význam určuje patch); F9 = hlasitost enginu (CC 7)
		{{CC(20, "Pd CC 20"), CC(21, "Pd CC 21"), CC(22, "Pd CC 22"), CC(23, "Pd CC 23"), CC(24, "Pd CC 24"),
		  CC(25, "Pd CC 25"), CC(26, "Pd CC 26"), CC(27, "Pd CC 27")},
		 {CC(70, "Pd CC 70"), CC(71, "Pd CC 71"), CC(72, "Pd CC 72"), CC(73, "Pd CC 73"), CC(74, "Pd CC 74"),
		  CC(75, "Pd CC 75"), CC(76, "Pd CC 76"), CC(77, "Pd CC 77"), CC(7, "Volume")}},

		// 38 Combo (tranzistorové combo varhany): knoby = vibrato, jas, saturace,
		// Leslie, dozvuk, ladění; táhla F1-F8 = rejstříky aktuálního modelu
		// (CC 102-109), F9 = expression
		{{CC(76, "Vibrato rate"), CC(77, "Vibrato depth"), CC(74, "Brightness"), CC(19, "Drive"), CC(1, "Leslie speed"),
		  CC(92, "Leslie mix"), CC(91, "Reverb"), CC(94, "Tuning")},
		 {CC(102, "Stop 1"), CC(103, "Stop 2"), CC(104, "Stop 3"), CC(105, "Stop 4"), CC(106, "Stop 5"),
		  CC(107, "Stop 6"), CC(108, "Stop 7"), CC(109, "Stop 8"), CC(11, "Expression")}},

		// 39 Home Keys (domácí klávesy Casio GT913): knoby = MIDI CC, které firmware
		// kláves přijímá (modulace, pan, expression, sustain, dozvuk, chorus);
		// táhla F1-F8 = hlasitost kanálů 1-8, F9 = hlasitost (CC 7)
		{{CC(1, "Modulation"), CC(10, "Pan"), CC(11, "Expression"), CC(64, "Sustain"), CC(91, "Reverb"),
		  CC(93, "Chorus"), N, N},
		 {Ch(7, 0, "Ch1 volume"), Ch(7, 1, "Ch2 volume"), Ch(7, 2, "Ch3 volume"), Ch(7, 3, "Ch4 volume"), Ch(7, 4, "Ch5 volume"),
		  Ch(7, 5, "Ch6 volume"), Ch(7, 6, "Ch7 volume"), Ch(7, 7, "Ch8 volume"), CC(7, "Volume")}},

		// 40 Ensoniq (VFX / VFX-SD / SD-1): knoby = výkonové ovladače firmwaru
		// (mod wheel, breath, foot, sustain), F9 = hlasitost; vše jde na kanál 1
		// firmwaru (obal přemapuje kanál)
		{{CC(1, "Modulation"), CC(2, "Breath"), CC(4, "Foot"), CC(64, "Sustain"), N, N, N, N},
		 {N, N, N, N, N, N, N, N, CC(7, "Volume")}},

		// 41 SC-88 (Roland SC-88 / SC-88Pro): knoby = GS dozvuk a chorus (CC 91, 93),
		// jas, rezonance, náběh a doznění filtru/obálky (CC 74, 71, 73, 72 – obal
		// CSC88Synth je převede na GS NRPN 01 20 / 21 / 63 / 66); táhla F1-F8 =
		// hlasitost kanálů 1-8, F9 = hlasitost (CC 7)
		{{CC(1, "Modulation"), CC(10, "Pan"), CC(91, "Reverb"), CC(93, "Chorus"), CC(74, "Cutoff"),
		  CC(71, "Resonance"), CC(73, "Attack"), CC(72, "Release")},
		 {Ch(7, 0, "Ch1 volume"), Ch(7, 1, "Ch2 volume"), Ch(7, 2, "Ch3 volume"), Ch(7, 3, "Ch4 volume"), Ch(7, 4, "Ch5 volume"),
		  Ch(7, 5, "Ch6 volume"), Ch(7, 6, "Ch7 volume"), Ch(7, 7, "Ch8 volume"), CC(7, "Volume")}},

		// 42 Guitar (fyzikální model kytary): knoby = tělo, přepínač snímačů, místo
		// úderu, jas, tlumení dlaní, typ snímače, strum, zkreslení; táhla = hlasitost,
		// tón, zesilovač, tělo, dozvuk, mix zesilovače, sustain, doznění, expression
		{{CC(102, "Body type"), CC(103, "Pickup select"), CC(104, "Pluck position"), CC(74, "Brightness"),
		  CC(105, "Palm mute"), CC(106, "Pickup type"), CC(107, "Strum"), CC(108, "Drive")},
		 {CC(7, "Volume"), CC(109, "Tone"), CC(110, "Amp gain"), CC(111, "Body mix"), CC(91, "Reverb"),
		  CC(112, "Amp mix"), CC(113, "Sustain"), CC(72, "Release"), CC(11, "Expression")}},

		// 43 Csound (soubory .csd): knoby a táhla F1-F8 projdou beze změny, engine z nich
		// nastaví kanály k1-k8 a f1-f8 (chnget, 0-1) a pošle je i jako MIDI CC (ctrl7);
		// F9 = hlasitost enginu (CC 7, také kanál f9)
		{{CC(20, "Csound k1"), CC(21, "Csound k2"), CC(22, "Csound k3"), CC(23, "Csound k4"), CC(24, "Csound k5"),
		  CC(25, "Csound k6"), CC(26, "Csound k7"), CC(27, "Csound k8")},
		 {CC(70, "Csound f1"), CC(71, "Csound f2"), CC(72, "Csound f3"), CC(73, "Csound f4"), CC(74, "Csound f5"),
		  CC(75, "Csound f6"), CC(76, "Csound f7"), CC(77, "Csound f8"), CC(7, "Volume")}},
	};

	#undef GM_MIXER_FADERS

	static_assert(sizeof(Profiles) / sizeof(Profiles[0]) == static_cast<unsigned>(TSynth::Csound) + 1,
	              "every engine (TSynth) needs a knob/fader profile in controllermap.cpp");
}

CControllerMap::CControllerMap()
	: m_bEnabled(true),
	  m_nFirstKnobCC(20),
	  m_nFirstFaderCC(70),
	  m_pLastName(nullptr),
	  m_nLastControl(-1),
	  m_nLastValue(0)
{
}

void CControllerMap::Configure(bool bEnabled, u8 nFirstKnobCC, u8 nFirstFaderCC)
{
	m_bEnabled = bEnabled;
	m_nFirstKnobCC = nFirstKnobCC;
	m_nFirstFaderCC = nFirstFaderCC;
}

const CControllerMap::TProfile* CControllerMap::GetProfile(TSynth Engine)
{
	const unsigned nIndex = static_cast<unsigned>(Engine);
	return nIndex < sizeof(Profiles) / sizeof(Profiles[0]) ? &Profiles[nIndex] : nullptr;
}

bool CControllerMap::Translate(TSynth Engine, u32& nMessage) const
{
	if (!m_bEnabled || (nMessage & 0xF0) != 0xB0)
		return true;

	const u8 nCC = (nMessage >> 8) & 0x7F;
	const u8 nValue = (nMessage >> 16) & 0x7F;

	int nControl = -1;
	if (nCC >= m_nFirstKnobCC && nCC < m_nFirstKnobCC + KnobCount)
		nControl = nCC - m_nFirstKnobCC;
	else if (nCC >= m_nFirstFaderCC && nCC < m_nFirstFaderCC + FaderCount)
		nControl = KnobCount + nCC - m_nFirstFaderCC;
	else
		return true;

	const TProfile* pProfile = GetProfile(Engine);
	if (!pProfile)
		return true;

	const TTarget& Target = nControl < static_cast<int>(KnobCount) ? pProfile->Knobs[nControl] : pProfile->Faders[nControl - KnobCount];
	if (Target.nCC == None)
		return false;

	const u8 nChannel = Target.nChannel == Same ? (nMessage & 0x0F) : Target.nChannel;
	const u8 nNewValue = Target.bInvert ? 127 - nValue : nValue;
	nMessage = 0xB0 | nChannel | (Target.nCC << 8) | (nNewValue << 16);

	m_pLastName = Target.pName;
	m_nLastControl = nControl;
	m_nLastValue = nValue;
	return true;
}
