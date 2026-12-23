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
#include "synth/picoinstrument.h"
#include "synth/demoscene/demoscenecore.h"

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

	// Každý profil nese svůj TSynth, pořadí tu nehraje roli (seřazeno jako TSynth)
	const CControllerMap::TProfile Profiles[] = {
		// 0 MT-32: části 1-8 na kanálech 2-9, rytmus na kanálu 10
		{TSynth::MT32,
		 {CC(1, "Modulation"), CC(10, "Pan"), CC(11, "Expression"), CC(7, "Volume"), N, N, N, N},
		 {Ch(7, 1, "Part1 volume"), Ch(7, 2, "Part2 volume"), Ch(7, 3, "Part3 volume"), Ch(7, 4, "Part4 volume"),
		  Ch(7, 5, "Part5 volume"), Ch(7, 6, "Part6 volume"), Ch(7, 7, "Part7 volume"), Ch(7, 8, "Part8 volume"),
		  Ch(7, 9, "Rhythm volume")}},

		// 1 SoundFont (FluidSynth)
		{TSynth::SoundFont,
		 {CC(1, "Modulation"), CC(10, "Pan"), CC(91, "Reverb send"), CC(93, "Chorus send"), CC(11, "Expression"), N, N, N},
		 GM_MIXER_FADERS},

		// 2 AudioPCI (banky ECW ovladače Ensoniq AudioPCI): GM bez efektů, táhla =
		// mixpult GM (kanály 1-8, bicí 10); knoby = CC, které přehrávač zpracuje
		// (CC 1 = vibrato podle citlivosti patche)
		{TSynth::AudioPCI,
		 {CC(1, "Modulation"), CC(10, "Pan"), CC(11, "Expression"), CC(64, "Sustain"), N, N, N, N},
		 GM_MIXER_FADERS},

		// 3 GZ-70SP (GM modul Casio, GT913): táhla = mixpult GM (kanály 1-8, bicí 10);
		// knoby = CC GM úrovně 1 na kanálu klávesnice (firmware je zpracuje sám; GT913
		// nemá efekty, CC 91 / 93 se proto nepřiřazují)
		{TSynth::GZ70SP,
		 {CC(1, "Modulation"), CC(10, "Pan"), CC(11, "Expression"), CC(64, "Sustain"), N, N, N, N},
		 GM_MIXER_FADERS},

		// 4 OPL4 (YMF278B + YRW801, přehrávač z 86Boxu): GM bez efektů, táhla = mixpult
		// GM (kanály 1-8, bicí 10); knoby = CC, které přehrávač zpracuje (CC 91 >= 64
		// zapne pseudo-reverb čipu, CC 1 = hloubka vibrata)
		{TSynth::OPL4,
		 {CC(1, "Modulation"), CC(10, "Pan"), CC(11, "Expression"), CC(64, "Sustain"), CC(91, "Pseudo reverb"), N, N, N},
		 GM_MIXER_FADERS},

		// 5 SC-55 (Nuked-SC55): GS modul, táhla = mixpult GM (kanály 1-8, bicí 10);
		// knoby = CC, které firmware SC-55 přijímá (CC 71-74 až od SC-88)
		{TSynth::SC55,
		 {CC(1, "Modulation"), CC(10, "Pan"), CC(91, "Reverb send"), CC(93, "Chorus send"), CC(11, "Expression"),
		  CC(5, "Portamento time"), CC(65, "Portamento"), N},
		 GM_MIXER_FADERS},

		// 6 SC-88 (Roland SC-88 / SC-88Pro): knoby = GS dozvuk a chorus (CC 91, 93),
		// jas, rezonance, náběh a doznění filtru/obálky (CC 74, 71, 73, 72 – obal
		// CSC88Synth je převede na GS NRPN 01 20 / 21 / 63 / 66); táhla F1-F8 =
		// hlasitost kanálů 1-8, F9 = hlasitost (CC 7)
		{TSynth::SC88,
		 {CC(1, "Modulation"), CC(10, "Pan"), CC(91, "Reverb"), CC(93, "Chorus"), CC(74, "Cutoff"),
		  CC(71, "Resonance"), CC(73, "Attack"), CC(72, "Release")},
		 {Ch(7, 0, "Ch1 volume"), Ch(7, 1, "Ch2 volume"), Ch(7, 2, "Ch3 volume"), Ch(7, 3, "Ch4 volume"), Ch(7, 4, "Ch5 volume"),
		  Ch(7, 5, "Ch6 volume"), Ch(7, 6, "Ch7 volume"), Ch(7, 7, "Ch8 volume"), CC(7, "Volume")}},

		// 7 SoundScape (86Box): GM karta bez efektů, táhla = mixpult GM (kanály 1-8,
		// bicí 10); knoby = základní CC GM, které firmware karty přijímá
		{TSynth::SoundScape,
		 {CC(1, "Modulation"), CC(10, "Pan"), CC(11, "Expression"), CC(64, "Sustain"), N, N, N, N},
		 GM_MIXER_FADERS},

		// 8 TG100 (GM modul Yamaha, GEW8 + YM3413): táhla = mixpult GM (kanály 1-8,
		// bicí 10); knoby = CC na kanálu klávesnice, které firmware TG100 zpracuje
		// (ověřeno host testem tests/tg100: CC 1, 7, 10, 11, 64, 91; CC 71-74 a 93
		// firmware ignoruje)
		{TSynth::TG100,
		 {CC(1, "Modulation"), CC(10, "Pan"), CC(11, "Expression"), CC(64, "Sustain"), CC(91, "Reverb"), N, N, N},
		 GM_MIXER_FADERS},

		// 9 XG (DB50XG / MU10 / MU50, SWP00): táhla = mixpult GM (kanály 1-8, bicí 10);
		// knoby = CC GM/XG na kanálu klávesnice, které firmware zpracuje sám (dozvuk,
		// chorus, jas a rezonance filtru, obálka)
		{TSynth::XG,
		 {CC(1, "Modulation"), CC(10, "Pan"), CC(91, "Reverb"), CC(93, "Chorus"), CC(74, "Brightness"),
		  CC(71, "Resonance"), CC(73, "Attack"), CC(72, "Release")},
		 GM_MIXER_FADERS},

		// 10 Ensoniq (VFX / VFX-SD / SD-1): knoby = výkonové ovladače firmwaru
		// (mod wheel, breath, foot, sustain), F9 = hlasitost; vše jde na kanál 1
		// firmwaru (obal přemapuje kanál)
		{TSynth::Ensoniq,
		 {CC(1, "Modulation"), CC(2, "Breath"), CC(4, "Foot"), CC(64, "Sustain"), N, N, N, N},
		 {N, N, N, N, N, N, N, N, CC(7, "Volume")}},

		// 11 Home Keys (domácí klávesy Casio GT913): knoby = MIDI CC, které firmware
		// kláves přijímá (modulace, pan, expression, sustain, dozvuk, chorus);
		// táhla F1-F8 = hlasitost kanálů 1-8, F9 = hlasitost (CC 7)
		{TSynth::HomeKeys,
		 {CC(1, "Modulation"), CC(10, "Pan"), CC(11, "Expression"), CC(64, "Sustain"), CC(91, "Reverb"),
		  CC(93, "Chorus"), N, N},
		 {Ch(7, 0, "Ch1 volume"), Ch(7, 1, "Ch2 volume"), Ch(7, 2, "Ch3 volume"), Ch(7, 3, "Ch4 volume"), Ch(7, 4, "Ch5 volume"),
		  Ch(7, 5, "Ch6 volume"), Ch(7, 6, "Ch7 volume"), Ch(7, 7, "Ch8 volume"), CC(7, "Volume")}},

		// 12 JV-880 (performance: části na kanálech 1-8, bicí 10)
		{TSynth::JV880,
		 {CC(1, "Modulation"), CC(10, "Pan"), CC(91, "Reverb send"), CC(93, "Chorus send"), CC(11, "Expression"), N, N, N},
		 GM_MIXER_FADERS},

		// 13 ePiano
		{TSynth::EPiano,
		 {CC(74, "Treble"), CC(71, "Hardness"), CC(73, "Decay"), CC(72, "Release"), CC(77, "Trem/pan mode"), CC(76, "LFO rate"),
		  CC(70, "Overdrive"), CC(1, "Mod depth")},
		 {CC(7, "Volume"), CC(11, "Expression"), N, N, N, N, N, N, N}},

		// 14 Piano
		{TSynth::Piano,
		 {CC(74, "Brightness"), CC(71, "Hardness"), CC(73, "Decay"), CC(72, "Release"), CC(76, "Stereo width"), CC(77, "Fine tune"),
		  CC(78, "Stretch tuning"), CC(94, "Random tuning")},
		 {CC(7, "Volume"), CC(11, "Expression"), N, N, N, N, N, N, N}},

		// 15 Aeolus: táhla = rejstříky (nad polovinou zapnuto)
		{TSynth::Aeolus,
		 {CC(11, "Swell"), CC(91, "Reverb"), CC(1, "Tremulant"), CC(90, "Pedal coupler"), CC(106, "Principal 4'"),
		  CC(108, "Quint 2 2/3'"), CC(115, "Krumhorn 8'"), CC(118, "Ped Octave 8'")},
		 {CC(102, "Principal 8'"), CC(103, "Rohrflote 8'"), CC(104, "Gemshorn 8'"), CC(107, "Flute 4'"), CC(109, "Octave 2'"),
		  CC(111, "Mixtur V"), CC(113, "Trumpet 8'"), CC(114, "Oboe 8'"), CC(116, "Ped Subbass 16'")}},

		// 16 Combo (tranzistorové combo varhany): knoby = vibrato, jas, saturace,
		// Leslie, dozvuk, ladění; táhla F1-F8 = rejstříky aktuálního modelu
		// (CC 102-109), F9 = expression
		{TSynth::Combo,
		 {CC(76, "Vibrato rate"), CC(77, "Vibrato depth"), CC(74, "Brightness"), CC(19, "Drive"), CC(1, "Leslie speed"),
		  CC(92, "Leslie mix"), CC(91, "Reverb"), CC(94, "Tuning")},
		 {CC(102, "Stop 1"), CC(103, "Stop 2"), CC(104, "Stop 3"), CC(105, "Stop 4"), CC(106, "Stop 5"),
		  CC(107, "Stop 6"), CC(108, "Stop 7"), CC(109, "Stop 8"), CC(11, "Expression")}},

		// 17 Hammond (setBfree): táhla = rejstříky horního manuálu 16' ... 1' (nahoře = naplno)
		{TSynth::Hammond,
		 {CC(1, "Leslie speed"), CC(80, "Percussion"), CC(92, "Vibrato/chorus"), CC(93, "Overdrive"), CC(91, "Reverb"),
		  CC(11, "Swell"), N, N},
		 {CCInv(70, "Drawbar 16'"), CCInv(71, "Drawbar 5 1/3'"), CCInv(72, "Drawbar 8'"), CCInv(73, "Drawbar 4'"),
		  CCInv(74, "Drawbar 2 2/3'"), CCInv(75, "Drawbar 2'"), CCInv(76, "Drawbar 1 3/5'"), CCInv(77, "Drawbar 1 1/3'"),
		  CCInv(78, "Drawbar 1'")}},

		// 18 Bristol (Minimoog, Voyager, Prophet-5, OB-X, Juno-60, Odyssey): knoby = ovladače
		// panelu emulace (cutoff, rezonance, obálka filtru, VCA náběh / pokles / uvolnění, LFO,
		// glide); táhla = hlasitost, expression, modulační kolečko, ladění oscilátoru 2
		{TSynth::Bristol,
		 {CC(74, "Cutoff"), CC(71, "Resonance"), CC(79, "Filter env"), CC(73, "Attack"), CC(75, "Decay"),
		  CC(72, "Release"), CC(76, "LFO rate"), CC(5, "Glide")},
		 {CC(7, "Volume"), CC(11, "Expression"), CC(1, "Mod wheel"), CC(94, "Osc2 detune"), N, N, N, N, N}},

		// 19 CZ-101 (fázové zkreslení Casio): knoby relativně k tónu (64 = hodnota tónu) –
		// hloubka a rychlost obálky DCW (jas), náběh a uvolnění DCA, rozladění linky 2,
		// rychlost a hloubka vibrata; citlivost na velocity absolutně (0 = jako CZ-101);
		// táhla = hlasitost, expression, mod wheel (vibrato)
		{TSynth::CZ101,
		 {CC(74, "DCW amount"), CC(71, "DCW rate"), CC(73, "Attack"), CC(72, "Release"), CC(94, "Detune"),
		  CC(76, "Vib rate"), CC(77, "Vib depth"), CC(70, "Velocity")},
		 {CC(7, "Volume"), CC(11, "Expression"), CC(1, "Mod wheel"), N, N, N, N, N, N}},

		// 20 JX10
		{TSynth::JX10,
		 {CC(74, "Cutoff"), CC(71, "Resonance"), CC(79, "Filter env"), CC(5, "Glide"), CC(73, "Attack"), CC(75, "Decay"),
		  CC(72, "Release"), CC(76, "LFO rate")},
		 {CC(7, "Volume"), CC(11, "Expression"), CC(77, "Vibrato/PWM"), CC(1, "Mod depth"), N, N, N, N, N}},

		// 21 MiniSynth
		{TSynth::MiniSynth,
		 {CC(74, "Cutoff"), CC(71, "Resonance"), CC(94, "Detune"), CC(91, "Reverb"), N, N, N, N},
		 {CC(7, "Volume"), N, N, N, N, N, N, N, N}},

		// 22 OB-Xd
		{TSynth::Obxd,
		 {CC(74, "Cutoff"), CC(71, "Resonance"), CC(79, "Filter env"), CC(5, "Glide"), CC(73, "Attack"), CC(75, "Decay"),
		  CC(72, "Release"), CC(76, "LFO rate")},
		 {CC(7, "Volume"), CC(11, "Expression"), CC(78, "LFO depth"), CC(94, "Osc2 detune"), CC(1, "Vibrato"), N, N, N, N}},

		// 23 Open303
		{TSynth::Open303,
		 {CC(74, "Cutoff"), CC(71, "Resonance"), CC(12, "Env mod"), CC(75, "Decay"), CC(16, "Accent"), CC(70, "Waveform"),
		  CC(5, "Slide time"), N},
		 {CC(7, "Volume"), CC(11, "Expression"), N, N, N, N, N, N, N}},

		// 24 Vector (Prophet VS / Wavestation): knoby = joystick X, Y (64 = střed), cutoff,
		// rezonance, rychlost obálky vektoru a řad vln (64 = jak v presetu), náběh, uvolnění,
		// rychlost LFO; táhla = hlasitost, expression, obálka filtru, decay, chorus,
		// LFO na vektor (kruh), vibrato
		{TSynth::Vector,
		 {CC(16, "Vector X"), CC(17, "Vector Y"), CC(74, "Cutoff"), CC(71, "Resonance"), CC(18, "Vector rate"),
		  CC(73, "Attack"), CC(72, "Release"), CC(76, "LFO rate")},
		 {CC(7, "Volume"), CC(11, "Expression"), CC(79, "Filter env"), CC(75, "Decay"), CC(93, "Chorus"),
		  CC(19, "LFO vector"), CC(77, "Vibrato"), N, N}},

		// 25 DX7 (Dexed)
		{TSynth::Dexed,
		 {CC(74, "Cutoff"), CC(71, "Resonance"), CC(5, "Portamento time"), CC(1, "Modulation"), CC(2, "Breath"),
		  CC(4, "Foot"), N, N},
		 {CC(7, "Volume"), CC(11, "Expression"), N, N, N, N, N, N, N}},

		// 26 FM Chips (FM čipy Yamaha, nástroj na každém MIDI kanálu): knoby relativně
		// k patchi (64 = hodnota patche) – modulační index (TL modulátorů), feedback,
		// algoritmus, obálka nosičů, vibrato; táhla = mixpult GM (kanály 1-8, bicí 10)
		{TSynth::FMChips,
		 {CC(74, "Mod index"), CC(71, "Feedback"), CC(70, "Algorithm"), CC(73, "Attack"), CC(75, "Decay"),
		  CC(72, "Release"), CC(1, "Vibrato"), CC(76, "Vibrato rate")},
		 GM_MIXER_FADERS},

		// 27 IMFC: CC firmwaru karty (FB-01); táhla = hlasitost kanálů 1-8 (konfigurace
		// "mono 8" a hry Sierra hrají každý nástroj na vlastním kanálu). Portamento
		// firmware zapne jen hodnotou 127 a vypne 0.
		{TSynth::Imfc,
		 {CC(1, "Modulation"), CC(2, "Breath"), CC(4, "Foot"), CC(5, "Portamento time"), CC(10, "Pan"), CC(65, "Portamento"),
		  N, N},
		 GM_MIXER_FADERS},

		// 28 OPL3
		{TSynth::OPL3,
		 {CC(10, "Pan"), CC(11, "Expression"), N, N, N, N, N, N}, GM_MIXER_FADERS},

		// 29 TX81Z (4-operátorová FM Yamaha, TX81Z / DX11 / FB-01): knoby relativně k hlasu
		// (64 = hodnota hlasu) – algoritmus, feedback, úroveň modulátorů (jas), obálka všech
		// operátorů (náběh, pokles, uvolnění), rychlost a hloubka LFO; táhla = hlasitost,
		// expression, mod wheel (LFO podle hlasu)
		{TSynth::TX81Z,
		 {CC(70, "Algorithm"), CC(71, "Feedback"), CC(74, "Mod level"), CC(73, "Attack"), CC(75, "Decay"),
		  CC(72, "Release"), CC(76, "LFO rate"), CC(77, "LFO depth")},
		 {CC(7, "Volume"), CC(11, "Expression"), CC(1, "Mod wheel"), N, N, N, N, N, N}},

		// 30 Chips (8bitové čipy, nástroj na každém MIDI kanálu): knoby = CC, které MIDI
		// vrstva zpracuje (CC 1 = hloubka vibrata, CC 10 jen SAA1099 a HuC6280),
		// táhla = mixpult GM (kanály 1-8, bicí 10)
		{TSynth::Chips,
		 {CC(1, "Vibrato"), CC(10, "Pan"), CC(11, "Expression"), CC(64, "Sustain"), N, N, N, N},
		 GM_MIXER_FADERS},

		// 31 SID (reSIDfp, 3 hlasy): knoby = filtr, šířka pulzu a ADSR programu
		// (program change je vrátí), táhla = hlasitost, mod wheel (vibrato / PWM), LFO
		// a rychlost arpeggia
		{TSynth::SID,
		 {CC(74, "Cutoff"), CC(71, "Resonance"), CC(70, "Pulse width"), CC(80, "Filter type"), CC(73, "Attack"),
		  CC(75, "Decay"), CC(79, "Sustain"), CC(72, "Release")},
		 {CC(7, "Volume"), CC(11, "Expression"), CC(1, "Vibrato/PWM"), CC(76, "LFO rate"), CC(77, "PWM depth"),
		  CC(78, "Arp speed"), N, N, N}},

		// 32 Faust (fyzikální modely): knoby = tlak smyčce / dechu, místo smyčce / úderu /
		// drnknutí, jas, charakter (rychlost smyčce, plátek, šum dechu, útlum vyšších módů),
		// náběh, uvolnění (dusítko), doznění, rychlost vibrata; táhla = hlasitost,
		// expression, dozvuk, hloubka vibrata / tremola (mod wheel)
		{TSynth::Faust,
		 {CC(2, "Pressure"), CC(16, "Position"), CC(74, "Brightness"), CC(17, "Character"), CC(73, "Attack"),
		  CC(72, "Release"), CC(75, "Decay"), CC(76, "Vibrato rate")},
		 {CC(7, "Volume"), CC(11, "Expression"), CC(91, "Reverb"), CC(1, "Vibrato"), N, N, N, N, N}},

		// 33 Guitar (fyzikální model kytary): knoby = tělo, přepínač snímačů, místo
		// úderu, jas, tlumení dlaní, typ snímače, strum, zkreslení; táhla = hlasitost,
		// tón, zesilovač, tělo, dozvuk, mix zesilovače, sustain, doznění, expression
		{TSynth::Guitar,
		 {CC(102, "Body type"), CC(103, "Pickup select"), CC(104, "Pluck position"), CC(74, "Brightness"),
		  CC(105, "Palm mute"), CC(106, "Pickup type"), CC(107, "Strum"), CC(108, "Drive")},
		 {CC(7, "Volume"), CC(109, "Tone"), CC(110, "Amp gain"), CC(111, "Body mix"), CC(91, "Reverb"),
		  CC(112, "Amp mix"), CC(113, "Sustain"), CC(72, "Release"), CC(11, "Expression")}},

		// 34 Physical (Elements + Rings); Warps a Tides mají profil v PhysicalProfiles níž
		{TSynth::Physical,
		 {CC(71, "Geometry"), CC(74, "Brightness"), CC(72, "Damping"), CC(70, "Position"), CC(73, "Exciter colour"),
		  CC(91, "Space"), CC(1, "Vibrato"), CC(2, "Pressure")},
		 {CC(7, "Volume"), CC(11, "Expression"), N, N, N, N, N, N, N}},

		// 35 STK
		{TSynth::Stk,
		 {CC(70, "Param A"), CC(71, "Param B"), CC(72, "Param C"), CC(73, "Param D"), CC(1, "Vibrato"), CC(2, "Breath"), N, N},
		 {CC(7, "Volume"), CC(11, "Expression"), N, N, N, N, N, N, N}},

		// 36 AMY: filtr Juno-6 jen na kanálu 1
		{TSynth::Amy,
		 {Ch(70, 0, "Juno cutoff"), Ch(71, 0, "Juno resonance"), N, N, N, N, N, N},
		 {CC(7, "Volume"), N, N, N, N, N, N, N, N}},

		// 37 Plaits
		{TSynth::Plaits,
		 {CC(70, "Harmonics"), CC(74, "Timbre"), CC(71, "Morph"), CC(72, "Decay"), CC(73, "LPG colour"), N, N, N},
		 {CC(7, "Volume"), CC(11, "Expression"), N, N, N, N, N, N, N}},

		// 38 Granular (Beads): knoby = pozice, velikost, hustota, textura, výška zrn
		// (64 = 0, ±24 půltónů), rozptyl, zpětná vazba (u vln Beads volba banky), reverb;
		// táhla = hlasitost, dry/wet, freeze (nad polovinou zapnuto), náběh, uvolnění, expression
		{TSynth::Granular,
		 {CC(70, "Position"), CC(71, "Size"), CC(72, "Density"), CC(73, "Texture"), CC(74, "Pitch"), CC(75, "Spread"),
		  CC(76, "Feedback"), CC(91, "Reverb")},
		 {CC(7, "Volume"), CC(77, "Dry/wet"), CC(69, "Freeze"), CC(78, "Attack"), CC(79, "Release"), CC(11, "Expression"),
		  N, N, N}},

		// 39 Sampler (Akai S1000/S3000, E-mu EIII / EOS): knoby relativně k programu
		// (64 = hodnota z obrazu) – filtr, obálka hlasitosti, LFO 1; táhla = hlasitost,
		// expression, mod wheel (hloubka LFO podle programu), pan
		{TSynth::Sampler,
		 {CC(74, "Cutoff"), CC(71, "Resonance"), CC(79, "Filter env"), CC(73, "Attack"), CC(75, "Decay"),
		  CC(72, "Release"), CC(76, "LFO rate"), CC(77, "LFO depth")},
		 {CC(7, "Volume"), CC(11, "Expression"), CC(1, "Mod wheel"), CC(10, "Pan"), N, N, N, N, N}},

		// 40 Tape (Mellotron / Chamberlin): knoby = wow, flutter, délka pásku, náběh hlavy,
		// tón, saturace, šum, rychlost motoru (64 = jmenovitá); táhla = hlasitost,
		// expression, uvolnění, nestejné ladění kláves
		{TSynth::Tape,
		 {CC(16, "Wow"), CC(17, "Flutter"), CC(18, "Tape length"), CC(73, "Attack"), CC(74, "Tone"),
		  CC(19, "Saturation"), CC(80, "Noise"), CC(81, "Speed")},
		 {CC(7, "Volume"), CC(11, "Expression"), CC(72, "Release"), CC(82, "Key detune"), N, N, N, N, N}},

		// 41 Theremin: výška jen z MIDI not; K1 = délka klouzání (glide), dál vibrato,
		// barva, formant, šum a echo; táhlo 1 = anténa hlasitosti (držená nota + táhlo)
		{TSynth::Theremin,
		 {CC(5, "Glide time"), CC(76, "Vibrato rate"), CC(77, "Vibrato depth"), CC(70, "Waveform"), CC(74, "Formant"),
		  CC(17, "Noise/drift"), CC(91, "Echo mix"), N},
		 {CC(2, "Volume antenna"), CC(7, "Volume"), CC(11, "Expression"), CC(18, "Echo time"), CC(19, "Echo feedback"),
		  CC(71, "Formant amount"), CC(78, "Vibrato delay"), N, N}},

		// 42 Csound (soubory .csd): knoby a táhla F1-F8 projdou beze změny, engine z nich
		// nastaví kanály k1-k8 a f1-f8 (chnget, 0-1) a pošle je i jako MIDI CC (ctrl7);
		// F9 = hlasitost enginu (CC 7, také kanál f9)
		{TSynth::Csound,
		 {CC(20, "Csound k1"), CC(21, "Csound k2"), CC(22, "Csound k3"), CC(23, "Csound k4"), CC(24, "Csound k5"),
		  CC(25, "Csound k6"), CC(26, "Csound k7"), CC(27, "Csound k8")},
		 {CC(70, "Csound f1"), CC(71, "Csound f2"), CC(72, "Csound f3"), CC(73, "Csound f4"), CC(74, "Csound f5"),
		  CC(75, "Csound f6"), CC(76, "Csound f7"), CC(77, "Csound f8"), CC(7, "Volume")}},

		// 43 Pd (patche Pure Data): knoby a táhla F1-F8 projdou do patche beze změny
		// (CC 20-27 a 70-77 přes [ctlin], význam určuje patch); F9 = hlasitost enginu (CC 7)
		{TSynth::Pd,
		 {CC(20, "Pd CC 20"), CC(21, "Pd CC 21"), CC(22, "Pd CC 22"), CC(23, "Pd CC 23"), CC(24, "Pd CC 24"),
		  CC(25, "Pd CC 25"), CC(26, "Pd CC 26"), CC(27, "Pd CC 27")},
		 {CC(70, "Pd CC 70"), CC(71, "Pd CC 71"), CC(72, "Pd CC 72"), CC(73, "Pd CC 73"), CC(74, "Pd CC 74"),
		  CC(75, "Pd CC 75"), CC(76, "Pd CC 76"), CC(77, "Pd CC 77"), CC(7, "Volume")}},

		// 44 AWE32 (EMU8000 z 86Boxu, banky SoundFont): GM s reverbem a chorusem čipu,
		// táhla = mixpult GM (kanály 1-8, bicí 10); knoby = CC, které přehrávač zpracuje
		// (CC 91 / 93 = úroveň efektu pro nové noty jako v ovladači AWE32)
		{TSynth::AWE32,
		 {CC(1, "Modulation"), CC(10, "Pan"), CC(91, "Reverb send"), CC(93, "Chorus send"), CC(11, "Expression"),
		  CC(64, "Sustain"), N, N},
		 GM_MIXER_FADERS},

		// 45 GUS (GF1 z 86Boxu, patche .pat): GM bez efektů (GF1 žádné nemá),
		// táhla = mixpult GM (kanály 1-8, bicí 10); knoby = CC, které přehrávač zpracuje
		{TSynth::GUS,
		 {CC(1, "Modulation"), CC(10, "Pan"), CC(11, "Expression"), CC(7, "Volume"), CC(64, "Sustain"), N, N, N},
		 GM_MIXER_FADERS},

		// 46 Paula (Amiga, vzorky z modulů MOD): knob 1 = filtr LED (CC 80, >= 64 zapnuto),
		// pan vybírá levé / pravé kanály čipu; táhla = hlasitosti kanálů 1-8 a bicích (10)
		{TSynth::Paula,
		 {CC(80, "LED filter"), CC(10, "Pan L/R"), CC(11, "Expression"), CC(7, "Volume"), CC(64, "Sustain"), N, N, N},
		 GM_MIXER_FADERS},

		// 47 LinnDrum (LM-2, obvody z MAME): knoby = trimry ladění (CC 102-109, na každém
		// kanálu), táhla 1-8 = hlasitosti skupin mixpultu (CC 110-117), táhlo 9 = master (CC 118)
		{TSynth::LinnDrum,
		 {CC(102, "Snare tune"), CC(103, "Hi tom tune"), CC(104, "Mid tom tune"), CC(105, "Lo tom tune"),
		  CC(106, "Hi conga tune"), CC(107, "Lo conga tune"), CC(108, "Hihat decay"), CC(109, "Mux tune")},
		 {CC(110, "Bass volume"), CC(111, "Snare volume"), CC(112, "Sidestick volume"), CC(113, "Hihat volume"),
		  CC(114, "Toms volume"), CC(115, "Cymbals volume"), CC(116, "Congas volume"), CC(117, "Perc volume"),
		  CC(118, "Master volume")}},

		// 48 DMX (Oberheim, obvody z MAME): knoby = PITCH ADJ. karet (CC 102-109, na každém
		// kanálu), táhla 1-8 = táhla hlasitosti karet (CC 110-117), táhlo 9 = master (CC 118)
		{TSynth::DMX,
		 {CC(102, "Bass tune"), CC(103, "Snare tune"), CC(104, "Hihat tune"), CC(105, "Tom 1 tune"),
		  CC(106, "Tom 2 tune"), CC(107, "Cymbal tune"), CC(108, "Perc 1 tune"), CC(109, "Perc 2 tune")},
		 {CC(110, "Bass volume"), CC(111, "Snare volume"), CC(112, "Hihat volume"), CC(113, "Tom 1 volume"),
		  CC(114, "Tom 2 volume"), CC(115, "Cymbal volume"), CC(116, "Perc 1 volume"), CC(117, "Perc 2 volume"),
		  CC(118, "Master volume")}},

		// 49 Speech (zpívající řečové čipy): knoby = glide, posun formantů,
		// vibrato (rychlost, hloubka, zpoždění), režim zpěv / věta, restart věty, jas;
		// táhlo 1 = hlasitost, 2 = expression
		{TSynth::Speech,
		 {CC(5, "Glide"), CC(74, "Formant"), CC(76, "Vib rate"), CC(77, "Vib depth"), CC(78, "Vib delay"), CC(102, "Sing/Speak"),
		  CC(103, "Restart"), CC(71, "Brightness")},
		 {CC(7, "Volume"), CC(11, "Expression"), N, N, N, N, N, N, N}},

		// 50 SNES (S-DSP, vzorky BRR v 64 KB): knoby = echo čipu (úroveň CC 91, zpoždění
		// EDL CC 80, zpětná vazba EFB CC 81, filtr FIR CC 82), dál GM CC; táhla = mixpult GM
		{TSynth::SNES,
		 {CC(91, "Echo"), CC(80, "Echo delay"), CC(81, "Echo feedback"), CC(82, "Echo filter"), CC(1, "Modulation"),
		  CC(10, "Pan"), CC(7, "Volume"), CC(64, "Sustain")},
		 GM_MIXER_FADERS},

		// 51 Pico: profil nástroje je v PicoProfiles níž; tento platí jen pro nástroj
		// bez vlastního řádku (obecné CC syntezátoru)
		{TSynth::Pico,
		 {CC(74, "Cutoff"), CC(71, "Resonance"), CC(73, "Attack"), CC(72, "Release"), CC(91, "Reverb"),
		  CC(93, "Chorus"), CC(1, "Modulation"), N},
		 {CC(7, "Volume"), CC(11, "Expression"), N, N, N, N, N, N, N}},

		// 52 TR707 (TR-707, obvody z MAME): knoby = ladění hlasů (CC 102-109, na
		// každém kanálu), táhla 1-8 = táhla hlasitosti mixu (CC 110-117), táhlo 9 = master (CC 118)
		{TSynth::TR707,
		 {CC(102, "Bass tune"), CC(103, "Snare tune"), CC(104, "Toms tune"), CC(105, "Rim/cow tune"),
		  CC(106, "Clap/tamb tune"), CC(107, "Hihat tune"), CC(108, "Crash tune"), CC(109, "Ride tune")},
		 {CC(110, "Bass volume"), CC(111, "Snare volume"), CC(112, "Toms volume"), CC(113, "Rim/cow volume"),
		  CC(114, "Clap/tamb volume"), CC(115, "Hihat volume"), CC(116, "Crash volume"), CC(117, "Ride volume"),
		  CC(118, "Master volume")}},

		// 53 RZ1 (RZ-1, uPD934G z MAME): knoby = ladění zvuků (CC 102-109, na každém
		// kanálu), táhla 1-8 = hlasitosti zvuků a vzorků (CC 110-117), táhlo 9 = master (CC 118)
		{TSynth::RZ1,
		 {CC(102, "Bass tune"), CC(103, "Snare tune"), CC(104, "Rim tune"), CC(105, "Toms tune"),
		  CC(106, "Hihat tune"), CC(107, "Clap tune"), CC(108, "Cowbell tune"), CC(109, "Cymbals tune")},
		 {CC(110, "Bass volume"), CC(111, "Snare volume"), CC(112, "Rim volume"), CC(113, "Toms volume"),
		  CC(114, "Hihat volume"), CC(115, "Clap/cow volume"), CC(116, "Cymbals volume"), CC(117, "Samples volume"),
		  CC(118, "Master volume")}},

		// 54 MKS-20 (piano SA z ROM): knoby = zvuk (CC 102 -> 8 zvuků), chorus a tremolo
		// (hloubka 0 = vypnuto), jas; táhla = hlasitost a expression
		{TSynth::MKS20,
		 {CC(102, "Tone"), CC(93, "Chorus depth"), CC(76, "Chorus rate"), CC(92, "Tremolo depth"), CC(77, "Tremolo rate"),
		  CC(74, "Brightness"), CC(64, "Sustain"), N},
		 {CC(7, "Volume"), CC(11, "Expression"), N, N, N, N, N, N, N}},

		// 55 MIDIverb (efekt Alesis z MAME + vestavěný zdroj): K1 = mix dry/wet (CC 91),
		// K2 = program 1-63 (CC 106), dál zdroj, délka tónu, barva a vstupní úroveň;
		// táhla = hlasitost a expression (zdroj před efektem)
		{TSynth::MIDIverb,
		 {CC(91, "Mix"), CC(106, "Program"), CC(102, "Source"), CC(103, "Length"), CC(104, "Tone"),
		  CC(105, "Input level"), N, N},
		 {CC(7, "Volume"), CC(11, "Expression"), N, N, N, N, N, N, N}},

		// 56 Prophet-5 / Six-Trak (analogové hlasy z MAME): knoby = filtr, obálky (obě
		// najednou), poly-mod osc B (Six-Trak: modulace filtru VCO) a glide; táhla =
		// hlasitost, expression, mod wheel (wheel-mod / LFO), šum, LFO, rozladění
		{TSynth::Prophet5,
		 {CC(74, "Cutoff"), CC(71, "Resonance"), CC(79, "Filter env"), CC(73, "Attack"), CC(75, "Decay"),
		  CC(72, "Release"), CC(77, "Poly-mod"), CC(5, "Glide")},
		 {CC(7, "Volume"), CC(11, "Expression"), CC(1, "Mod wheel"), CC(78, "Noise"), CC(76, "LFO rate"),
		  CC(94, "Detune"), N, N, N}},

		// 57 Geonkick (perkusní syntéza): knoby = vybraný nástroj kitu (ladění, decay,
		// tón, drive, úroveň, panoráma), ladění kitu a výběr nástroje (CC 102-109, na
		// každém kanálu); táhla 1-8 = hlasitost skupin (kopák, virbl, clap / rim,
		// hi-hat, tomy, činely, perkuse, ostatní; CC 110-117), táhlo 9 = master (CC 118)
		{TSynth::Geonkick,
		 {CC(102, "Tune"), CC(103, "Decay"), CC(104, "Tone"), CC(105, "Drive"),
		  CC(106, "Level"), CC(107, "Pan"), CC(108, "Kit tune"), CC(109, "Select drum")},
		 {CC(110, "Kick volume"), CC(111, "Snare volume"), CC(112, "Clap/rim volume"), CC(113, "Hihat volume"),
		  CC(114, "Toms volume"), CC(115, "Cymbals volume"), CC(116, "Perc volume"), CC(117, "Other volume"),
		  CC(118, "Master volume")}},

		// 58 ADPCM (arkádový lo-fi sampler, čipy z MAME): knoby = filtr, takt čipu
		// (výška a rychlost), bit crush, release (0 = one-shot), attack, posun
		// frází, banka ROM, fráze pro preset Pitched; táhla = hlasitost, expression
		{TSynth::Adpcm,
		 {CC(74, "Filter"), CC(76, "Chip rate"), CC(77, "Bit crush"), CC(72, "Release"), CC(73, "Attack"),
		  CC(102, "Phrase shift"), CC(103, "ROM bank"), CC(104, "Pitched phrase")},
		 {CC(7, "Volume"), CC(11, "Expression"), N, N, N, N, N, N, N}},

		// 59 Demoscene: profil syntezátoru je v DemosceneProfiles níž; tento platí
		// jen bez vybraného syntezátoru (knoby CC 102-109, význam podle syntezátoru)
		{TSynth::Demoscene,
		 {CC(102, "Knob 1"), CC(103, "Knob 2"), CC(104, "Knob 3"), CC(105, "Knob 4"),
		  CC(106, "Knob 5"), CC(107, "Knob 6"), CC(108, "Knob 7"), CC(109, "Knob 8")},
		 {CC(7, "Volume"), CC(11, "Expression"), CC(1, "Mod wheel"), CC(76, "LFO rate"), CC(5, "Glide"), N, N, N, N}},
	};

	#undef GM_MIXER_FADERS

	static_assert(sizeof(Profiles) / sizeof(Profiles[0]) == static_cast<unsigned>(LastSynth) + 1,
	              "every engine (TSynth) needs a knob/fader profile in controllermap.cpp");

	// 51 Pico: profily nástrojů (nVariant = TPicoInstrument, Pico ho vrací
	// z GetControllerProfile()); pořadí jako TPicoInstrument
	const CControllerMap::TProfile PicoProfiles[] = {
		// D-50 (PicoFaceD5, LA syntéza): knoby = filtr TVF, balance horního / dolního
		// tónu, efekty a portamento; táhla = hlasitost, expression a modulace
		{TSynth::Pico,
		 {CC(74, "Cutoff"), CC(71, "Resonance"), CC(8, "Balance U/L"), CC(93, "Chorus"), CC(91, "Reverb"),
		  CC(12, "Reverb type"), CC(5, "Porta time"), CC(76, "Chorus rate")},
		 {CC(7, "Volume"), CC(11, "Expression"), CC(1, "Modulation"), N, N, N, N, N, N}, static_cast<int>(TPicoInstrument::D50)},

		// M1 (Korg M1, PicoFaceM1): knoby 1-4 = posun parametrů programu kolem jeho
		// hodnoty (64 = beze změny; jen režim programu), 5/6 = joystick +Y / -Y (vibrato,
		// VDF MG), 7 = rotary pomalu / rychle; táhlo 1 = hlasitost
		{TSynth::Pico,
		 {CC(74, "Cutoff"), CC(71, "VDF EG int"), CC(73, "Attack"), CC(72, "Release"), CC(1, "Joystick +Y"),
		  CC(2, "Joystick -Y"), CC(65, "Rotary fast"), N},
		 {CC(7, "Volume"), N, N, N, N, N, N, N, N}, static_cast<int>(TPicoInstrument::M1)},

		// Solina (ARP / Eminent String Ensemble, PicoFaceSM): knoby = crescendo,
		// sustain, hloubka a rychlost ensemble (0 = ensemble vypnutý), tremolo, tón,
		// šíře sterea, phaser (0 = vypnutý); táhla F1-F6 = úrovně registrů jako
		// tlačítka Soliny (Contrabass ... Horn), F7 = Bass Volume, F8 = expression,
		// F9 = hlasitost
		{TSynth::Pico,
		 {CC(73, "Crescendo"), CC(72, "Sustain"), CC(93, "Ensemble depth"), CC(76, "Ensemble rate"),
		  CC(92, "Tremolo depth"), CC(74, "Tone"), CC(94, "Stereo width"), CC(95, "Phaser")},
		 {CC(102, "Contrabass"), CC(103, "Cello"), CC(104, "Viola"), CC(105, "Violin"), CC(106, "Trumpet"),
		  CC(107, "Horn"), CC(108, "Bass volume"), CC(11, "Expression"), CC(7, "Volume")}, static_cast<int>(TPicoInstrument::Solina)},

		// Prophet VS (PicoFaceVS): knoby 1/2 = joystick vektoru X / Y (64 = střed),
		// 3-8 = posun parametrů programu kolem jeho hodnoty (64 = beze změny): cutoff,
		// rezonance, hloubka obálky filtru, náběh, doznění, čas obálky mixu; táhla =
		// hlasitost, mod wheel (cíle podle programu), chorus, rychlost LFO, glide
		{TSynth::Pico,
		 {CC(16, "Vector X"), CC(17, "Vector Y"), CC(74, "Cutoff"), CC(71, "Resonance"), CC(79, "Filter env"),
		  CC(73, "Attack"), CC(72, "Release"), CC(18, "Mix env time")},
		 {CC(7, "Volume"), CC(1, "Mod wheel"), CC(93, "Chorus"), CC(76, "LFO rate"), CC(5, "Glide"), N, N, N, N},
		 static_cast<int>(TPicoInstrument::ProphetVS)},

		// JV-880 (PicoFaceJV): knoby 1-5 = posun parametrů všech tónů patche kolem
		// jeho hodnoty (64 = beze změny, od další noty): cutoff, rezonance, náběh,
		// pokles a doznění TVA; 6/7 = podíl dozvuku / chorusu patche (127 = jak je
		// v patchi), 8 = čas portamenta; táhla = hlasitost, expression, modulace
		{TSynth::Pico,
		 {CC(74, "Cutoff"), CC(71, "Resonance"), CC(73, "Attack"), CC(75, "Decay"), CC(72, "Release"),
		  CC(91, "Reverb"), CC(93, "Chorus"), CC(5, "Porta time")},
		 {CC(7, "Volume"), CC(11, "Expression"), CC(1, "Modulation"), N, N, N, N, N, N},
		 static_cast<int>(TPicoInstrument::JV880)},

		// Juno-60 (PicoFaceJ6): táhla a přepínače panelu Juno, CC podle tabulky
		// panelu PicoFaceJ6 (juno_params.cpp); knoby = VCF a ENV a chorus (vypnuto /
		// I / II / I+II), táhla = LFO, DCO, HPF a VCF LFO, F9 = hlasitost
		{TSynth::Pico,
		 {CC(74, "Cutoff"), CC(71, "Resonance"), CC(31, "VCF env"), CC(73, "Attack"), CC(75, "Decay"),
		  CC(76, "Sustain"), CC(72, "Release"), CC(93, "Chorus")},
		 {CC(3, "LFO rate"), CC(9, "LFO delay"), CC(22, "DCO LFO"), CC(23, "PWM"), CC(28, "Sub level"),
		  CC(29, "Noise"), CC(85, "VCF LFO"), CC(30, "HPF"), CC(7, "Volume")},
		 static_cast<int>(TPicoInstrument::Juno60)},

		// reface DX (PicoFaceDX, 4 operátory FM): knoby 1-4 = výstupní úroveň OP1-4,
		// 5-8 = zpětná vazba OP1-4 ± (64 = žádná, nahoru pila, dolů obdélník, jako
		// táhla reface DX); táhla = hlasitost, expression, mod wheel, algoritmus 1-12,
		// čas portamenta a hrubé ladění OP1-4 (poměr 0,5-31, od další noty)
		{TSynth::Pico,
		 {CC(85, "OP1 level"), CC(102, "OP2 level"), CC(108, "OP3 level"), CC(114, "OP4 level"),
		  CC(12, "OP1 feedback"), CC(13, "OP2 feedback"), CC(14, "OP3 feedback"), CC(15, "OP4 feedback")},
		 {CC(7, "Volume"), CC(11, "Expression"), CC(1, "Mod wheel"), CC(80, "Algorithm"), CC(5, "Porta time"),
		  CC(16, "OP1 freq"), CC(17, "OP2 freq"), CC(18, "OP3 freq"), CC(19, "OP4 freq")},
		 static_cast<int>(TPicoInstrument::RefaceDX)},

		// reface CP (PicoFaceCP): CC podle reface CP; knoby = typ piana (6 zón) a hloubky
		// efektů, táhla 1-3 = přepínače efektů (vypnuto / A / B), čas delaye, pak
		// parametry mda-EPiano (CC navíc ACRSynth: treble, hardness, decay, release), F9 = hlasitost
		{TSynth::Pico,
		 {CC(80, "Type"), CC(81, "Drive"), CC(18, "Trem/wah depth"), CC(19, "Trem/wah rate"), CC(86, "Chorus depth"),
		  CC(87, "Chorus speed"), CC(89, "Delay depth"), CC(91, "Reverb")},
		 {CC(17, "Trem/wah mode"), CC(85, "Chorus/phaser"), CC(88, "Delay mode"), CC(90, "Delay time"), CC(74, "Treble"),
		  CC(71, "Hardness"), CC(75, "Decay"), CC(72, "Release"), CC(7, "Volume")},
		 static_cast<int>(TPicoInstrument::RefaceCP)},

		// OB-X (PicoFaceOB, OB-Xf): CC tabulky ob_params.h; knoby = filtr, obálky a LFO,
		// táhla = mix oscilátorů, šum, šířka pulzu, multimode, hloubky LFO, portamento, hlasitost
		{TSynth::Pico,
		 {CC(74, "Cutoff"), CC(71, "Resonance"), CC(115, "Filter env"), CC(77, "Filter decay"), CC(73, "Attack"),
		  CC(72, "Release"), CC(104, "Detune"), CC(92, "LFO rate")},
		 {CC(102, "Osc 1"), CC(103, "Osc 2"), CC(111, "Noise"), CC(70, "Pulse width"), CC(117, "Multimode"),
		  CC(94, "LFO pitch"), CC(119, "LFO cutoff"), CC(5, "Portamento"), CC(7, "Volume")},
		 static_cast<int>(TPicoInstrument::ObX)},

		// reface YC (PicoFaceYC): táhla = stopy 16' ... 1' (CC 102-110, jako Hammond);
		// knoby = vlna, vibrato/chorus, perkuse a efekty (rotary, zkreslení, dozvuk)
		{TSynth::Pico,
		 {CC(80, "Wave"), CC(79, "Vib/chorus"), CC(77, "Vib/cho depth"), CC(111, "Percussion"), CC(112, "Perc type"),
		  CC(19, "Rotary"), CC(18, "Distortion"), CC(91, "Reverb")},
		 {CC(102, "16'"), CC(103, "5 1/3'"), CC(104, "8'"), CC(105, "4'"), CC(106, "2 2/3'"), CC(107, "2'"),
		  CC(108, "1 3/5'"), CC(109, "1 1/3'"), CC(110, "1'")},
		 static_cast<int>(TPicoInstrument::RefaceYC)},

		// Mellotron (PicoFaceMT): CC podle PicoFaceMT (3 volič stop, 74 tón, 71 sytost pásku,
		// 12 / 13 wow / flutter, 73 / 72 náběh / doznění, 7 hlasitost) a navíc ACRSynth
		// (75 cvaknutí, 14-16 pásek na stopě A / B / C, 76 tah, 77 velocity, 79 návrat, 78 doběh)
		{TSynth::Pico,
		 {CC(3, "Track"), CC(74, "Tone"), CC(71, "Drive"), CC(12, "Wow"), CC(13, "Flutter"), CC(73, "Attack"),
		  CC(72, "Release"), CC(75, "Click")},
		 {CC(14, "Tape A"), CC(15, "Tape B"), CC(16, "Tape C"), CC(76, "Key drag"), CC(77, "Velocity"),
		  CC(79, "Rewind"), CC(78, "Tape limit"), N, CC(7, "Volume")},
		 static_cast<int>(TPicoInstrument::Mellotron)},

		// RD (PicoFaceRD, MKS-20 / MK-80): CC podle rd_cc_map.h PicoFaceRD – knoby
		// bass / treble a chorus a tremolo (zap., rychlost, hloubka), táhla phaser
		// (zap., rychlost, hloubka), filtr DAC, ladění (94) a hlasitost
		{TSynth::Pico,
		 {CC(106, "Bass"), CC(107, "Treble"), CC(93, "Chorus"), CC(102, "Chorus rate"), CC(103, "Chorus depth"),
		  CC(92, "Tremolo"), CC(104, "Trem rate"), CC(105, "Trem depth")},
		 {CC(95, "Phaser"), CC(110, "Phaser rate"), CC(111, "Phaser depth"), CC(109, "DAC filter"), CC(94, "Tune"), N,
		  N, N, CC(7, "Volume")},
		 static_cast<int>(TPicoInstrument::RD)},

		// Minimoog (PicoFaceMD, Model D): CC podle tabulky panelu moog_params.cpp – knoby
		// filtr (cutoff, emphasis, contour, kontura filtru A / D / S), glide a drive,
		// táhla hlasitosti mixéru (osc 1-3, šum), kontura hlasitosti A / D / S,
		// modulation mix a hlasitost
		{TSynth::Pico,
		 {CC(74, "Cutoff"), CC(71, "Emphasis"), CC(87, "Contour"), CC(88, "Filt attack"), CC(89, "Filt decay"),
		  CC(90, "Filt sustain"), CC(5, "Glide"), CC(70, "Drive")},
		 {CC(29, "Osc 1"), CC(30, "Osc 2"), CC(31, "Osc 3"), CC(85, "Noise"), CC(73, "Attack"), CC(75, "Decay"),
		  CC(76, "Sustain"), CC(9, "Mod mix"), CC(7, "Volume")},
		 static_cast<int>(TPicoInstrument::Minimoog)},
	};

	static_assert(sizeof(PicoProfiles) / sizeof(PicoProfiles[0]) == PicoInstrumentCount,
	              "every Pico instrument (TPicoInstrument) needs a knob/fader profile in controllermap.cpp");

	// 34 Physical: profily modulů Warps a Tides (nVariant = CPhysicalCore::TModule,
	// CPhysicalSynth ho vrací z GetControllerProfile()); Elements a Rings mají profil enginu
	const CControllerMap::TProfile PhysicalProfiles[] = {
		// Warps (meta-modulátor): knoby = algoritmus, timbre, úrovně vstupů, ladění a
		// vlna modulátoru, náběh / doznění; táhla = nosná, rozladění, pokles, držení
		{TSynth::Physical,
		 {CC(102, "Algorithm"), CC(103, "Timbre"), CC(104, "Level 1"), CC(105, "Level 2"), CC(106, "Mod pitch"),
		  CC(107, "Mod wave"), CC(73, "Attack"), CC(72, "Release")},
		 {CC(7, "Volume"), CC(11, "Expression"), CC(108, "Carrier"), CC(109, "Mod detune"), CC(75, "Decay"),
		  CC(110, "Sustain"), CC(1, "Vibrato"), N, N},
		 2},

		// Tides (oscilátor + obálka AD/AR): knoby = shape, slope, smoothness, shift,
		// režim výstupů a obálky, čas a sklon obálky; táhla = tvar obálky, oktáva, šíře
		{TSynth::Physical,
		 {CC(102, "Shape"), CC(103, "Slope"), CC(104, "Smoothness"), CC(105, "Shift"), CC(106, "Output mode"),
		  CC(107, "Envelope mode"), CC(108, "Envelope time"), CC(109, "Envelope slope")},
		 {CC(7, "Volume"), CC(11, "Expression"), CC(110, "Envelope shape"), CC(111, "Octave"), CC(112, "Stereo width"),
		  CC(1, "Vibrato"), N, N, N},
		 3},
	};
}

namespace
{
	// 59 Demoscene: profily syntezátorů (nVariant = CDemosceneCore::TVariant,
	// CDemosceneSynth ho vrací v GetControllerProfile). Knoby = CC 102-109 jádra
	// (demoscenecore.cpp, tabulka Knobs), táhla = hlasitost, expression, mod wheel
	// (vibrato), rychlost vibrata / LFO 1 a glide
	#define DEMOSCENE_FADERS \
		{CC(7, "Volume"), CC(11, "Expression"), CC(1, "Mod wheel"), CC(76, "LFO rate"), CC(5, "Glide"), N, N, N, N}

	const CControllerMap::TProfile DemosceneProfiles[] = {
		// WaveSabre Falcon (2 operátory FM)
		{TSynth::Demoscene,
		 {CC(102, "FM amount"), CC(103, "Mod ratio"), CC(104, "Mod feedback"), CC(105, "Car feedback"),
		  CC(106, "Mod decay"), CC(107, "Attack"), CC(108, "Release"), CC(109, "Unison detune")},
		 DEMOSCENE_FADERS,
		 static_cast<int>(CDemosceneCore::Falcon)},

		// WaveSabre Slaughter (subtraktivní)
		{TSynth::Demoscene,
		 {CC(102, "Cutoff"), CC(103, "Resonance"), CC(104, "Filter env"), CC(105, "Filter decay"),
		  CC(106, "Osc1 wave"), CC(107, "Osc2 level"), CC(108, "Attack"), CC(109, "Release")},
		 DEMOSCENE_FADERS,
		 static_cast<int>(CDemosceneCore::Slaughter)},

		// Tunefish 4 (aditivní generátor, filtry)
		{TSynth::Demoscene,
		 {CC(102, "LP cutoff"), CC(103, "LP resonance"), CC(104, "Bandwidth"), CC(105, "Harmonics"),
		  CC(106, "Damp"), CC(107, "Drive"), CC(108, "Env1 attack"), CC(109, "Env1 release")},
		 DEMOSCENE_FADERS,
		 static_cast<int>(CDemosceneCore::Tunefish)},
	};

	#undef DEMOSCENE_FADERS

	static_assert(sizeof(DemosceneProfiles) / sizeof(DemosceneProfiles[0]) == CDemosceneCore::VariantCount,
	              "every Demoscene synthesizer (CDemosceneCore::TVariant) needs a knob/fader profile in controllermap.cpp");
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

const CControllerMap::TProfile* CControllerMap::GetProfile(TSynth Engine, int nVariant)
{
	if (Engine == TSynth::Pico)
		for (const auto& Profile : PicoProfiles)
			if (Profile.nVariant == nVariant)
				return &Profile;
	if (Engine == TSynth::Demoscene)
		for (const auto& Profile : DemosceneProfiles)
			if (Profile.nVariant == nVariant)
				return &Profile;
	if (Engine == TSynth::Physical)
		for (const auto& Profile : PhysicalProfiles)
			if (Profile.nVariant == nVariant)
				return &Profile;
	for (const auto& Profile : Profiles)
		if (Profile.Engine == Engine)
			return &Profile;
	return nullptr;
}

bool CControllerMap::Translate(TSynth Engine, u32& nMessage, int nVariant) const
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

	const TProfile* pProfile = GetProfile(Engine, nVariant);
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
