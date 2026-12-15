//
// combomodels.cpp
//
// ACRSynth: models of the Combo engine - voicing networks with component values
// from the schematics (archive/doc/combo), ranks, stops and registrations.
//
//  Vox Continental V301H (Thomas Organ service manual, fig. 13 "Tone Shaping and
//    Audio Pre-Amplifier", fig. 20 "Generator", fig. 23 "Power Supply" with the
//    vibrato oscillator); mixture ranks after the Vox Continental 300 key
//    schedule (N. Dickinson 2007).
//  Farfisa Compact (Farfisa SE-26 "Round tones filter FD10 / Sharp tones filter
//    FA10", SE-27 "PS10 vibrato", SE-28 "Tone generator G10").
//  Ace Tone: voicing networks of an Ace Tone solo organ (hand-drawn trace,
//    ozvalveamps.org) - approximation of the Top-5 / Top-9 voices.
//  Yamaha YC: no schematic of the voicing found - values derived from the
//    descriptions (soft three-pole flute, brass formant, thin string).
//
// This file is part of ACRSynth (mt32-pi fork), GPLv3+.
//

#include "synth/combo/combocore.h"

#include <cmath>

namespace Combo
{
namespace
{
	using E = TElement;
	constexpr TElem SR = TElem::SeriesR;
	constexpr TElem SC = TElem::SeriesC;
	constexpr TElem SL = TElem::SeriesL;
	constexpr TElem SRC = TElem::SeriesRparC;
	constexpr TElem PR = TElem::ShuntR;
	constexpr TElem PC = TElem::ShuntC;
	constexpr TElem PLC = TElem::ShuntLparC;

	constexpr float k = 1e3f;
	constexpr float n = 1e-9f;
	constexpr float p = 1e-12f;

	// ------------------------------------------------------------------ Vox ---
	// Karta generátoru (fig. 20): kolektor děliče -> R8-R13 10k -> C9-C14 k zemi
	// -> vazební C15-C20 0,047 uF -> sběrnice kláves; zátěž = žebřík táhla
	// (odhad 22k). Hlavní oscilátor: R20 10k, C8, C21 0,047 uF.
	// Kondenzátory podle tabulky "Tabulated quick reference chart": skupiny not
	// C-D#, E-G, G#-B; sloupce C8 (hlavní oscilátor), C9 (1. dělič) ... C14 (6.).
	constexpr float VoxGenCaps[3][7] = {
		{3.3f * n, 4.7f * n, 6.8f * n, 15.0f * n, 22.0f * n, 47.0f * n, 100.0f * n},
		{2.2f * n, 2.2f * n, 4.7f * n, 10.0f * n, 22.0f * n, 47.0f * n, 100.0f * n},
		{1.8f * n, 1.5f * n, 3.3f * n, 6.8f * n, 15.0f * n, 33.0f * n, 68.0f * n},
	};

	E VoxGenElements[3][7][2];
	TNetwork VoxGenNetworks[3][7];
	const char* const VoxGenNames[3][7] = {
		{"vox_gen_c_m", "vox_gen_c_1", "vox_gen_c_2", "vox_gen_c_3", "vox_gen_c_4", "vox_gen_c_5", "vox_gen_c_6"},
		{"vox_gen_e_m", "vox_gen_e_1", "vox_gen_e_2", "vox_gen_e_3", "vox_gen_e_4", "vox_gen_e_5", "vox_gen_e_6"},
		{"vox_gen_gs_m", "vox_gen_gs_1", "vox_gen_gs_2", "vox_gen_gs_3", "vox_gen_gs_4", "vox_gen_gs_5", "vox_gen_gs_6"},
	};

	struct TVoxInit
	{
		TVoxInit()
		{
			for (unsigned g = 0; g < 3; ++g)
				for (unsigned d = 0; d < 7; ++d)
				{
					VoxGenElements[g][d][0] = {PC, VoxGenCaps[g][d], 0.0f};
					VoxGenElements[g][d][1] = {SC, 47.0f * n, 0.0f};
					VoxGenNetworks[g][d] = {VoxGenNames[g][d], VoxGenElements[g][d], 2, 10.0f * k, 22.0f * k};
				}
		}
	} VoxInit;

	// Skupiny not karty generátoru: C-D#, E-G, G#-B; hlavní oscilátor = C7-B7
	const TGenShaping VoxShaping = {&VoxGenNetworks[0][0], 3, 7, 7, {0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 2, 2}};

	// Odporový žebřík táhel (fig. 13): od výstupu (PINK) k zemi R66 5,6k, R38 4,7k,
	// R64 3,3k, R62 2,2k, R60 1,5k, R56 1k, R58 330, R54 1k; táhlo stopy vstřikuje
	// sběrnici přes ~10k
	const TLadder VoxLadder = {{5600, 4700, 3300, 2200, 1500, 1000, 330, 1000}, 10000};

	// Tónová táhla (fig. 13): flétna "~" = R52 10k, C40 0,05 uF, R51 10k, C39 0,05 uF,
	// R50 10k do báze Q19 (virtuální země); jazýček "M" = R49, R48, R47 10k s R46,
	// R45 47k k zemi. Zdroj = odbočka žebříku (odhad 2,2k).
	const E VoxFluteElements[] = {{SR, 10 * k, 0}, {PC, 50 * n, 0}, {SR, 10 * k, 0}, {PC, 50 * n, 0}, {SR, 10 * k, 0}};
	const E VoxReedElements[] = {{SR, 10 * k, 0}, {PR, 47 * k, 0}, {SR, 10 * k, 0}, {PR, 47 * k, 0}, {SR, 10 * k, 0}};
	const TNetwork VoxFlute = {"vox_flute", VoxFluteElements, 5, 2.2f * k, 0.0f};
	const TNetwork VoxReed = {"vox_reed", VoxReedElements, 5, 2.2f * k, 0.0f};

	// Řady: táhla 16', 8', 4', IV (2 2/3' + 2' + 1 3/5' + 1') jako V301H; navíc II
	// (5 1/3' + 1 3/5') a 2' z Vox Continental 300. Vše na sběrnici 0.
	const TRank VoxRanks[] = {
		{-12, 0, 0, 1.0f}, {0, 0, 1, 1.0f}, {12, 0, 2, 1.0f},
		{19, 0, 3, 0.8f}, {24, 0, 3, 0.8f}, {28, 0, 3, 0.8f}, {36, 0, 3, 0.8f},
		{7, 0, 6, 0.8f}, {28, 0, 6, 0.8f},
		{24, 0, 7, 1.0f},
	};
	// Sběrnice 0 jde do obou tónových táhel: hlas 0 flétna, hlas 1 jazýček (táhla F5, F6).
	const TVoice VoxVoices[] = {{&VoxFlute, 1.0f, 4, false, 0}, {&VoxReed, 1.0f, 5, false, 0}};

	// Polohy táhel 0-8 -> CC (0, 16, 32, ... 127)
	#define DB(x) static_cast<uint8_t>((x) * 127 / 8)
	const TPreset VoxPresets[] = {
		{"Classic Reed", {DB(0), DB(8), DB(8), DB(6), DB(0), DB(8), DB(0), DB(0)}, 64, 0, false},
		{"Full Reed", {DB(8), DB(8), DB(8), DB(8), DB(0), DB(8), DB(0), DB(0)}, 64, 0, false},
		{"Mellow Flute", {DB(0), DB(8), DB(4), DB(0), DB(8), DB(0), DB(0), DB(0)}, 64, 0, false},
		{"Flute 16+8", {DB(8), DB(8), DB(0), DB(0), DB(8), DB(0), DB(0), DB(0)}, 0, 0, false},
		{"Reed and Flute", {DB(4), DB(8), DB(6), DB(4), DB(6), DB(6), DB(0), DB(0)}, 64, 0, false},
		{"Bright Mixture", {DB(0), DB(6), DB(8), DB(8), DB(0), DB(8), DB(0), DB(6)}, 0, 0, false},
		{"Thin Reed 8", {DB(0), DB(8), DB(0), DB(0), DB(0), DB(8), DB(0), DB(0)}, 0, 0, false},
		{"Hollow Quint", {DB(6), DB(8), DB(0), DB(0), DB(4), DB(6), DB(8), DB(0)}, 64, 0, false},
		{"Bass 16", {DB(8), DB(4), DB(0), DB(0), DB(8), DB(2), DB(0), DB(0)}, 0, 0, false},
		{"Soft Ballad", {DB(0), DB(7), DB(6), DB(0), DB(7), DB(4), DB(0), DB(0)}, 64, 0, false},
	};

	// -------------------------------------------------------------- Farfisa ---
	// FD10 "round tones" (SE-26 A): flétnová sběrnice dělená podle oktáv, každá
	// řada RC žebřík 15k-33k-C-15k-C-33k(-C-33k)-C-22k, kondenzátory 33n, 15n, 6,8n,
	// 3,9n, 1,8n, 1n (nejnižší oktáva má 4, střední 3, horní 2 kondenzátory).
	// Zátěž: vstup předzesilovače přes rejstříkové spínače (odhad 47k).
	const E FarfisaFlute0[] = {{SR, 33 * k, 0}, {PC, 33 * n, 0}, {SR, 15 * k, 0}, {PC, 33 * n, 0}, {SR, 33 * k, 0}, {PC, 33 * n, 0}, {SR, 33 * k, 0}, {PC, 33 * n, 0}, {SR, 22 * k, 0}};
	const E FarfisaFlute1[] = {{SR, 33 * k, 0}, {PC, 15 * n, 0}, {SR, 15 * k, 0}, {PC, 15 * n, 0}, {SR, 33 * k, 0}, {PC, 15 * n, 0}, {SR, 22 * k, 0}};
	const E FarfisaFlute2[] = {{SR, 33 * k, 0}, {PC, 6.8f * n, 0}, {SR, 15 * k, 0}, {PC, 6.8f * n, 0}, {SR, 33 * k, 0}, {PC, 6.8f * n, 0}, {SR, 22 * k, 0}};
	const E FarfisaFlute3[] = {{SR, 33 * k, 0}, {PC, 3.9f * n, 0}, {SR, 15 * k, 0}, {PC, 3.9f * n, 0}, {SR, 55 * k, 0}};
	const E FarfisaFlute4[] = {{SR, 33 * k, 0}, {PC, 1.8f * n, 0}, {SR, 15 * k, 0}, {PC, 1.8f * n, 0}, {SR, 55 * k, 0}};
	const E FarfisaFlute5[] = {{SR, 33 * k, 0}, {PC, 1.0f * n, 0}, {SR, 15 * k, 0}, {PC, 1.0f * n, 0}, {SR, 55 * k, 0}};
	const TNetwork FarfisaFluteNet[] = {
		{"farfisa_flute_0", FarfisaFlute0, 9, 15 * k, 47 * k},
		{"farfisa_flute_1", FarfisaFlute1, 7, 15 * k, 47 * k},
		{"farfisa_flute_2", FarfisaFlute2, 7, 15 * k, 47 * k},
		{"farfisa_flute_3", FarfisaFlute3, 5, 15 * k, 47 * k},
		{"farfisa_flute_4", FarfisaFlute4, 5, 15 * k, 47 * k},
		{"farfisa_flute_5", FarfisaFlute5, 5, 15 * k, 47 * k},
	};
	const TNetwork* const FarfisaFluteSect[] = {&FarfisaFluteNet[0], &FarfisaFluteNet[1], &FarfisaFluteNet[2],
	                                            &FarfisaFluteNet[3], &FarfisaFluteNet[4], &FarfisaFluteNet[5]};

	// FA10 "sharp tones" (SE-26 B), pevné formanty na společné sběrnici:
	// trumpeta / pikola 4': 10n, 47n || 4,7k, tlumivka 2 H (vinutí ~300 R), 10n k zemi,
	// 22k, 2,2n k zemi, 22k
	const E FarfisaTrumpetEl[] = {{SC, 10 * n, 0}, {SRC, 4.7f * k, 47 * n}, {SL, 2.0f, 300.0f}, {PC, 10 * n, 0},
	                              {SR, 22 * k, 0}, {PC, 2.2f * n, 0}, {SR, 22 * k, 0}};
	// hoboj: 10n, 47k, LC obvod 2 H || 10n k zemi, 22k, 22n a 22k k zemi, 47k
	const E FarfisaOboeEl[] = {{SC, 10 * n, 0}, {SR, 47 * k, 0}, {PLC, 2.0f, 10 * n}, {SR, 22 * k, 0}, {PC, 22 * n, 0},
	                           {PR, 22 * k, 0}, {SR, 47 * k, 0}};
	// smyčce: horní propust 1,8n - 22k - 1,8n - 100k - 4,7n; přemostění 220k je zde jen
	// paralelně k prvnímu kondenzátoru (přiblížení)
	const E FarfisaStringsEl[] = {{SRC, 220 * k, 1.8f * n}, {PR, 22 * k, 0}, {SC, 4.7f * n, 0}, {PR, 100 * k, 0}};
	// basový manuál: nejnižší řada FD10 (33n), jen basové klávesy
	const E FarfisaBassEl[] = {{SR, 33 * k, 0}, {PC, 33 * n, 0}, {SR, 15 * k, 0}, {PC, 33 * n, 0}, {SR, 33 * k, 0}, {PC, 33 * n, 0}};
	const TNetwork FarfisaTrumpet = {"farfisa_trumpet", FarfisaTrumpetEl, 7, 15 * k, 47 * k};
	const TNetwork FarfisaOboe = {"farfisa_oboe", FarfisaOboeEl, 7, 15 * k, 47 * k};
	const TNetwork FarfisaStrings = {"farfisa_strings", FarfisaStringsEl, 4, 15 * k, 100 * k};
	const TNetwork FarfisaBass = {"farfisa_bass", FarfisaBassEl, 6, 15 * k, 47 * k};

	// Sběrnice: 0 flétny (po oktávách), 1 hoboj, 2 trumpeta + pikola, 3 smyčce, 4 bas
	const TRank FarfisaRanks[] = {
		{-12, 0, 0, 1.0f}, {0, 0, 1, 1.0f}, {12, 0, 2, 1.0f},
		{0, 1, 3, 1.0f},
		{0, 2, 4, 1.0f},
		{-12, 3, 5, 1.0f},
		{0, 3, 6, 1.0f}, {12, 3, 6, 0.7f},
		{12, 2, 7, 0.8f},
	};
	const TVoice FarfisaVoices[] = {{nullptr, 1.0f, -1, true, 0}, {&FarfisaOboe, 0.9f, -1, false, 1}, {&FarfisaTrumpet, 0.9f, -1, false, 2}, {&FarfisaStrings, 0.8f, -1, false, 3}, {&FarfisaBass, 1.2f, -1, false, 4}};

	const TPreset FarfisaPresets[] = {
		{"Full Combo", {0, 127, 127, 127, 127, 0, 127, 127}, 48, 0, false},
		{"Sharp Oboe", {0, 0, 0, 127, 0, 0, 0, 0}, 48, 0, false},
		{"Trumpet Lead", {0, 0, 0, 0, 127, 0, 0, 127}, 48, 0, false},
		{"Strings 16+8", {0, 0, 0, 0, 0, 127, 127, 0}, 80, 0, false},
		{"Flute 8+4", {0, 127, 127, 0, 0, 0, 0, 0}, 48, 0, false},
		{"Bass and Reed", {0, 127, 0, 127, 0, 0, 127, 0}, 48, 0, true},
		{"Perc Flute", {0, 127, 0, 0, 0, 0, 0, 0}, 0, 110, false},
		{"Reed 16+8", {0, 0, 0, 127, 127, 127, 0, 0}, 0, 0, false},
		{"All Tabs", {127, 127, 127, 127, 127, 127, 127, 127}, 48, 0, false},
		{"Mellow 16+8", {127, 127, 0, 0, 0, 0, 0, 0}, 80, 0, false},
	};

	// ------------------------------------------------------------- Ace Tone ---
	// Hlasy sólového manuálu Ace Tone (překreslené schéma): pevné formanty na
	// sběrnicích stop, zátěž = vstup koncového zesilovače (odhad 47k), zdroj 10k.
	const E AcePiccoloEl[] = {{SR, 100 * k, 0}, {SR, 22 * k, 0}, {PC, 220 * p, 0}, {SR, 33 * k, 0}, {PC, 4.7f * n, 0}, {SR, 33 * k, 0}};
	const E AceTibia4El[] = {{SR, 100 * k, 0}, {SR, 43 * k, 0}, {PC, 4.7f * n, 0}, {SR, 43 * k, 0}, {PC, 4.7f * n, 0}, {SR, 82 * k, 0}};
	const E AceViolinaEl[] = {{SR, 82 * k, 0}, {SC, 220 * p, 0}, {SR, 470 * k, 0}};
	const E AceTibia8El[] = {{SR, 68 * k, 0}, {PC, 10 * n, 0}, {SR, 22 * k, 0}, {PC, 1 * n, 0}};
	const E AceHornEl[] = {{SR, 68 * k, 0}, {PC, 69 * n, 0}, {SL, 0.68f, 220.0f}};
	const E AceOboeEl[] = {{SR, 47 * k, 0}, {SC, 22 * n, 0}, {PLC, 0.65f, 22 * n}, {SR, 100 * k, 0}};
	const E AceVioleEl[] = {{SR, 82 * k, 0}, {SC, 220 * p, 0}, {SR, 8.2f * k, 0}};
	const TNetwork AcePiccolo = {"ace_piccolo", AcePiccoloEl, 6, 10 * k, 47 * k};
	const TNetwork AceTibia4 = {"ace_tibia4", AceTibia4El, 6, 10 * k, 47 * k};
	const TNetwork AceViolina = {"ace_violina", AceViolinaEl, 3, 10 * k, 47 * k};
	const TNetwork AceTibia8 = {"ace_tibia8", AceTibia8El, 4, 10 * k, 47 * k};
	const TNetwork AceHorn = {"ace_horn", AceHornEl, 3, 10 * k, 47 * k};
	const TNetwork AceOboe = {"ace_oboe", AceOboeEl, 4, 10 * k, 47 * k};
	const TNetwork AceViole = {"ace_viole", AceVioleEl, 3, 10 * k, 47 * k};

	// Sběrnice: 0 tibia 8' (i 16'), 1 tibia 4', 2 pikola 2', 3 hoboj, 4 lesní roh, 5 violina 4', 6 viola 8'
	const TRank AceRanks[] = {
		{-12, 0, 0, 1.0f}, {0, 0, 1, 1.0f}, {12, 1, 2, 1.0f}, {24, 2, 3, 1.0f},
		{0, 3, 4, 1.0f}, {0, 4, 5, 1.0f}, {12, 5, 6, 1.0f}, {0, 6, 7, 1.0f},
	};
	const TVoice AceVoices[] = {{&AceTibia8, 1.0f, -1, false, 0}, {&AceTibia4, 0.9f, -1, false, 1}, {&AcePiccolo, 0.8f, -1, false, 2}, {&AceOboe, 0.9f, -1, false, 3}, {&AceHorn, 1.0f, -1, false, 4}, {&AceViolina, 0.7f, -1, false, 5}, {&AceViole, 0.7f, -1, false, 6}};

	const TPreset AcePresets[] = {
		{"Bright Combo", {0, 127, 127, 127, 127, 0, 0, 127}, 64, 0, false},
		{"Tibia 16+8+4", {127, 127, 127, 0, 0, 0, 0, 0}, 64, 0, false},
		{"Oboe Solo", {0, 0, 0, 0, 127, 0, 0, 0}, 64, 0, false},
		{"Horn and Tibia", {0, 100, 0, 0, 0, 127, 0, 0}, 64, 0, false},
		{"Violins", {0, 0, 0, 0, 0, 0, 127, 127}, 80, 0, false},
		{"Piccolo Top", {0, 90, 0, 127, 0, 0, 0, 0}, 0, 0, false},
		{"Reedy Lead", {0, 0, 80, 0, 127, 0, 0, 127}, 0, 0, false},
		{"Full Ace", {127, 127, 127, 127, 127, 127, 127, 127}, 64, 0, false},
		{"Soft Tibia 8", {0, 110, 0, 0, 0, 0, 0, 0}, 80, 0, false},
	};

	// --------------------------------------------------------------- Yamaha ---
	// Přiblížení (schéma tvarování nenalezeno): měkká flétna = 3pólový RC žebřík
	// po oktávách (22k, kondenzátory 47n ... 1n), žesťový formant LC 1 H || 10n
	// (~1,6 kHz), tenké smyčce (horní propust).
	const E YamahaFlute0[] = {{SR, 22 * k, 0}, {PC, 47 * n, 0}, {SR, 22 * k, 0}, {PC, 47 * n, 0}, {SR, 22 * k, 0}, {PC, 47 * n, 0}};
	const E YamahaFlute1[] = {{SR, 22 * k, 0}, {PC, 22 * n, 0}, {SR, 22 * k, 0}, {PC, 22 * n, 0}, {SR, 22 * k, 0}, {PC, 22 * n, 0}};
	const E YamahaFlute2[] = {{SR, 22 * k, 0}, {PC, 10 * n, 0}, {SR, 22 * k, 0}, {PC, 10 * n, 0}, {SR, 22 * k, 0}, {PC, 10 * n, 0}};
	const E YamahaFlute3[] = {{SR, 22 * k, 0}, {PC, 4.7f * n, 0}, {SR, 22 * k, 0}, {PC, 4.7f * n, 0}, {SR, 22 * k, 0}, {PC, 4.7f * n, 0}};
	const E YamahaFlute4[] = {{SR, 22 * k, 0}, {PC, 2.2f * n, 0}, {SR, 22 * k, 0}, {PC, 2.2f * n, 0}, {SR, 22 * k, 0}, {PC, 2.2f * n, 0}};
	const E YamahaFlute5[] = {{SR, 22 * k, 0}, {PC, 1.0f * n, 0}, {SR, 22 * k, 0}, {PC, 1.0f * n, 0}, {SR, 22 * k, 0}, {PC, 1.0f * n, 0}};
	const TNetwork YamahaFluteNet[] = {
		{"yamaha_flute_0", YamahaFlute0, 6, 22 * k, 47 * k},
		{"yamaha_flute_1", YamahaFlute1, 6, 22 * k, 47 * k},
		{"yamaha_flute_2", YamahaFlute2, 6, 22 * k, 47 * k},
		{"yamaha_flute_3", YamahaFlute3, 6, 22 * k, 47 * k},
		{"yamaha_flute_4", YamahaFlute4, 6, 22 * k, 47 * k},
		{"yamaha_flute_5", YamahaFlute5, 6, 22 * k, 47 * k},
	};
	const TNetwork* const YamahaFluteSect[] = {&YamahaFluteNet[0], &YamahaFluteNet[1], &YamahaFluteNet[2],
	                                           &YamahaFluteNet[3], &YamahaFluteNet[4], &YamahaFluteNet[5]};
	const E YamahaBrassEl[] = {{SR, 33 * k, 0}, {PLC, 1.0f, 10 * n}, {SR, 22 * k, 0}, {PC, 4.7f * n, 0}};
	const E YamahaStringEl[] = {{SRC, 330 * k, 2.2f * n}, {PR, 33 * k, 0}, {SC, 4.7f * n, 0}, {PR, 47 * k, 0}};
	const TNetwork YamahaBrass = {"yamaha_brass", YamahaBrassEl, 4, 22 * k, 47 * k};
	const TNetwork YamahaString = {"yamaha_string", YamahaStringEl, 4, 22 * k, 47 * k};

	// Sběrnice: 0 flétny (po oktávách), 1 žestě, 2 smyčce
	const TRank YamahaRanks[] = {
		{-12, 0, 0, 1.0f}, {0, 0, 1, 1.0f}, {7, 0, 2, 0.8f}, {12, 0, 3, 0.9f}, {19, 0, 4, 0.7f}, {24, 0, 5, 0.7f},
		{0, 1, 6, 1.0f}, {0, 2, 7, 1.0f},
	};
	const TVoice YamahaVoices[] = {{nullptr, 1.0f, -1, true, 0}, {&YamahaBrass, 0.9f, -1, false, 1}, {&YamahaString, 0.8f, -1, false, 2}};

	const TPreset YamahaPresets[] = {
		{"Soft Flute 8", {0, 127, 0, 0, 0, 0, 0, 0}, 64, 0, false},
		{"Flute 16+8+4", {110, 127, 0, 100, 0, 0, 0, 0}, 64, 0, false},
		{"Full Flutes", {100, 127, 80, 110, 80, 90, 0, 0}, 64, 0, false},
		{"Quint Flute", {0, 127, 100, 0, 90, 0, 0, 0}, 64, 0, false},
		{"Brass 8", {0, 60, 0, 0, 0, 0, 127, 0}, 48, 0, false},
		{"Strings 8", {0, 0, 0, 0, 0, 0, 0, 127}, 80, 0, false},
		{"Flute and Brass", {0, 110, 0, 90, 0, 0, 100, 0}, 64, 0, false},
		{"Perc Flute", {0, 127, 0, 0, 0, 0, 0, 0}, 0, 110, false},
		{"Bright Lead", {0, 90, 0, 90, 0, 110, 110, 80}, 0, 0, false},
		{"Ensemble", {90, 110, 0, 90, 0, 0, 80, 110}, 64, 0, false},
	};

	#define COUNT(a) (sizeof(a) / sizeof((a)[0]))

	// Nový model = nová položka tabulky a Models v combocore.h o 1 víc
	const TModel ModelTable[] = {
		// Vox Continental
		{"Vox Continental",
		 {"16'", "8'", "4'", "IV mixture", "Flute ~", "Reed M", "II 5 1/3+1 3/5", "2'"},
		 {TStopCurve::LadderCurrent, TStopCurve::LadderCurrent, TStopCurve::LadderCurrent, TStopCurve::LadderCurrent,
		  TStopCurve::LadderVoltage, TStopCurve::LadderVoltage, TStopCurve::LadderCurrent, TStopCurve::LadderCurrent},
		 VoxRanks, COUNT(VoxRanks), VoxVoices, COUNT(VoxVoices),
		 nullptr, 0, 0,
		 &VoxShaping, &VoxLadder,
		 24, 108, true,
		 0.08f, 0.5f, 2.0f,
		 5.6f * k, 2.0e-6f, 0.0f, 30.0f, 0.0f,
		 12, 0, 0.0f,
		 0, 0, 0.0f,
		 0.25f, 1.4f,
		 VoxPresets, COUNT(VoxPresets)},
		// Farfisa Compact
		{"Farfisa Compact",
		 {"Flute 16'", "Flute 8'", "Flute 4'", "Oboe 8'", "Trumpet 8'", "Strings 16'", "Strings 8+4", "Piccolo 4'"},
		 {TStopCurve::Linear, TStopCurve::Linear, TStopCurve::Linear, TStopCurve::Linear, TStopCurve::Linear,
		  TStopCurve::Linear, TStopCurve::Linear, TStopCurve::Linear},
		 FarfisaRanks, COUNT(FarfisaRanks), FarfisaVoices, COUNT(FarfisaVoices),
		 FarfisaFluteSect, COUNT(FarfisaFluteSect), 36,
		 nullptr, nullptr,
		 24, 108, false,
		 0.4f, 3.0f, 1.5f,
		 10 * k, 1.0e-6f, 0.0f, 35.0f, 1.5f,
		 12, 0, 0.35f,
		 48, 4, 1.0f,
		 0.3f, 0.8f,
		 FarfisaPresets, COUNT(FarfisaPresets)},
		// Ace Tone
		{"Ace Tone",
		 {"Tibia 16'", "Tibia 8'", "Tibia 4'", "Piccolo 2'", "Oboe 8'", "Horn 8'", "Violina 4'", "Viole 8'"},
		 {TStopCurve::Linear, TStopCurve::Linear, TStopCurve::Linear, TStopCurve::Linear, TStopCurve::Linear,
		  TStopCurve::Linear, TStopCurve::Linear, TStopCurve::Linear},
		 AceRanks, COUNT(AceRanks), AceVoices, COUNT(AceVoices),
		 nullptr, 0, 0,
		 nullptr, nullptr,
		 24, 108, false,
		 0.5f, 5.0f, 0.5f,
		 0.0f, 0.0f, 7.0f, 30.0f, 0.6f,
		 12, 0, 0.0f,
		 0, 0, 0.0f,
		 0.35f, 1.2f,
		 AcePresets, COUNT(AcePresets)},
		// Yamaha YC
		{"Yamaha YC",
		 {"Flute 16'", "Flute 8'", "Flute 5 1/3'", "Flute 4'", "Flute 2 2/3'", "Flute 2'", "Brass 8'", "String 8'"},
		 {TStopCurve::Linear, TStopCurve::Linear, TStopCurve::Linear, TStopCurve::Linear, TStopCurve::Linear,
		  TStopCurve::Linear, TStopCurve::Linear, TStopCurve::Linear},
		 YamahaRanks, COUNT(YamahaRanks), YamahaVoices, COUNT(YamahaVoices),
		 YamahaFluteSect, COUNT(YamahaFluteSect), 36,
		 nullptr, nullptr,
		 24, 108, false,
		 5.0f, 40.0f, 0.0f,
		 0.0f, 0.0f, 6.0f, 25.0f, 0.0f,
		 12, 0, 0.5f,
		 0, 0, 0.0f,
		 0.15f, 1.4f,
		 YamahaPresets, COUNT(YamahaPresets)},
	};

	static_assert(COUNT(ModelTable) == Models, "Models in combocore.h must match ModelTable");

	const TNetwork* const AllNetworks[] = {
		&VoxFlute, &VoxReed,
		&FarfisaFluteNet[0], &FarfisaFluteNet[1], &FarfisaFluteNet[2], &FarfisaFluteNet[3], &FarfisaFluteNet[4], &FarfisaFluteNet[5],
		&FarfisaTrumpet, &FarfisaOboe, &FarfisaStrings, &FarfisaBass,
		&AcePiccolo, &AceTibia4, &AceViolina, &AceTibia8, &AceHorn, &AceOboe, &AceViole,
		&YamahaFluteNet[0], &YamahaFluteNet[1], &YamahaFluteNet[2], &YamahaFluteNet[3], &YamahaFluteNet[4], &YamahaFluteNet[5],
		&YamahaBrass, &YamahaString,
	};
}

const TModel& GetModel(unsigned nModel)
{
	return ModelTable[nModel < Models ? nModel : 0];
}

// Seznam sítí: společné sítě modelů a pak filtry karet generátorů všech modelů
unsigned GetNetworkCount()
{
	unsigned nCount = COUNT(AllNetworks);
	for (const TModel& M : ModelTable)
		if (M.pGenShaping)
			nCount += M.pGenShaping->nGroups * M.pGenShaping->nDividers;
	return nCount;
}

const TNetwork& GetNetwork(unsigned nIndex)
{
	if (nIndex < COUNT(AllNetworks))
		return *AllNetworks[nIndex];
	nIndex -= COUNT(AllNetworks);
	for (const TModel& M : ModelTable)
		if (M.pGenShaping)
		{
			const unsigned n = M.pGenShaping->nGroups * M.pGenShaping->nDividers;
			if (nIndex < n)
				return M.pGenShaping->pNetworks[nIndex];
			nIndex -= n;
		}
	return *AllNetworks[0];
}

// Táhlo stopy vstřikuje sběrnici (zdroj nSourceR) do uzlu žebříku; výstup = proud
// do virtuální země předzesilovače. Poloha 8 = horní uzel, 0 = vypnuto.
float LadderCurrentLevel(const TLadder& L, unsigned nPosition)
{
	if (nPosition == 0)
		return 0.0f;
	if (nPosition > LadderSteps)
		nPosition = LadderSteps;
	float nUp = 0.0f, nDown = 0.0f;
	for (unsigned i = 0; i < LadderSteps; ++i)
		(i < LadderSteps - nPosition ? nUp : nDown) += L.R[i];
	const float nTh = nDown / (L.nSourceR + nDown);
	const float nRth = L.nSourceR * nDown / (L.nSourceR + nDown);
	const float nCurrent = nTh / (nRth + nUp);
	return nCurrent * L.nSourceR; // poloha 8 = 1
}

// Tónové táhlo: odbočka napětí žebříku buzeného z výstupu předzesilovače
float LadderVoltageLevel(const TLadder& L, unsigned nPosition)
{
	if (nPosition > LadderSteps)
		nPosition = LadderSteps;
	float nTotal = 0.0f, nDown = 0.0f;
	for (unsigned i = 0; i < LadderSteps; ++i)
	{
		nTotal += L.R[i];
		if (i >= LadderSteps - nPosition)
			nDown += L.R[i];
	}
	return nDown / nTotal;
}

float PhaseShiftOscillatorHz(float nR, float nC)
{
	return 1.0f / (2.0f * 3.14159265f * nR * nC * std::sqrt(6.0f));
}
}
