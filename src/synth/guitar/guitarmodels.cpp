//
// guitarmodels.cpp
//
// ACRSynth: data of the Guitar engine - bodies (resonance modes), pickups,
// string sets, amps and guitars (presets). New guitar = new line in Guitars[]
// (see README_GUITAR.md).
//
// Body modes:
//  dreadnought: Martin D-28 style top/back/air modes measured by D. Russell
//    (Penn State, "Vibrational modes of a Gibson Hummingbird / dreadnought"):
//    103 (breathing / A0), 188, 202, 223, 262, 315, 385, 481, 749 Hz;
//    higher modes and all gains/Q are tuning estimates.
//  classical: UNSW Music Acoustics (J. Wolfe et al., "Classical guitar
//    acoustics"): A0 ~100 Hz, T(1,1) ~200 Hz, ~240 Hz; higher modes estimated.
//  jumbo: dreadnought modes x 0.9; archtop: A0 ~110 Hz, top 250-600 Hz.
// Pickups: resonance 4-5 kHz (single coil), 2-3 kHz (humbucker) with typical
//  cable capacitance; positions measured on typical 25.5" / 24.75" / 34" scale
//  instruments (fraction of the scale from the bridge).
//
// This file is part of ACRSynth (mt32-pi fork), GPLv3+.
//

#include "synth/guitar/guitarcore.h"

namespace Guitar
{
namespace
{
	// ------------------------------------------------------------- těla ---
	// Solid body: jen slabé rezonance krku a desky (při hraní „na sucho“)
	const TBodyMode SolidModes[] = {
		{180.0f, 10.0f, -8.0f}, {420.0f, 12.0f, -10.0f}, {900.0f, 10.0f, -14.0f},
	};

	// Semi-hollow (ES-335 styl): středový blok tlumí desku
	const TBodyMode SemiModes[] = {
		{140.0f, 15.0f, -3.0f}, {260.0f, 20.0f, -1.0f}, {420.0f, 20.0f, -4.0f}, {700.0f, 20.0f, -7.0f},
		{1100.0f, 18.0f, -10.0f},
	};

	// Archtop: A0 ~110 Hz, klenutá deska 250-600 Hz
	const TBodyMode ArchtopModes[] = {
		{110.0f, 15.0f, 3.0f}, {250.0f, 20.0f, 4.0f}, {330.0f, 25.0f, 1.0f}, {420.0f, 25.0f, 2.0f},
		{600.0f, 25.0f, -1.0f}, {850.0f, 25.0f, -4.0f}, {1300.0f, 20.0f, -7.0f}, {2000.0f, 18.0f, -10.0f},
	};

	// Klasická kytara (UNSW): A0 ~100 Hz, T(1,1) ~200 Hz, 240 Hz
	const TBodyMode ClassicalModes[] = {
		{100.0f, 18.0f, 5.0f}, {200.0f, 25.0f, 4.0f}, {240.0f, 30.0f, 2.0f}, {390.0f, 35.0f, -1.0f},
		{450.0f, 35.0f, -2.0f}, {550.0f, 40.0f, -3.0f}, {640.0f, 40.0f, -3.0f}, {780.0f, 35.0f, -5.0f},
		{900.0f, 30.0f, -6.0f}, {1200.0f, 25.0f, -8.0f}, {1800.0f, 20.0f, -11.0f},
	};

	// Dreadnought (Russell): 103 (dýchání / A0), 188, 202 (T(1,1)), 223, 262, 315,
	// 385, 481, 749 Hz + vyšší módy desky
	const TBodyMode DreadnoughtModes[] = {
		{103.0f, 20.0f, 6.0f}, {188.0f, 30.0f, 2.0f}, {202.0f, 30.0f, 4.0f}, {223.0f, 35.0f, 1.0f},
		{262.0f, 35.0f, 0.0f}, {315.0f, 40.0f, -1.0f}, {385.0f, 40.0f, -2.0f}, {481.0f, 45.0f, -3.0f},
		{749.0f, 45.0f, -4.0f}, {1020.0f, 30.0f, -6.0f}, {1400.0f, 25.0f, -8.0f}, {2100.0f, 20.0f, -10.0f},
	};

	// Jumbo: dreadnought x 0,9, silnější basy
	const TBodyMode JumboModes[] = {
		{92.7f, 20.0f, 7.0f}, {169.2f, 30.0f, 2.5f}, {181.8f, 30.0f, 4.0f}, {200.7f, 35.0f, 1.0f},
		{235.8f, 35.0f, 0.0f}, {283.5f, 40.0f, -1.0f}, {346.5f, 40.0f, -2.0f}, {432.9f, 45.0f, -3.0f},
		{674.1f, 45.0f, -4.0f}, {918.0f, 30.0f, -6.0f}, {1260.0f, 25.0f, -8.0f}, {1890.0f, 20.0f, -10.0f},
	};

	template <unsigned N>
	constexpr unsigned Count(const TBodyMode (&)[N]) { return N; }
}

	// Pořadí = knob K1 (od nejmenšího těla)
	const TBody Bodies[] = {
		{"Solid", SolidModes, Count(SolidModes), 1.0f, 150.0f, 6000.0f},
		{"Semi-hollow", SemiModes, Count(SemiModes), 0.6f, 100.0f, 7000.0f},
		{"Archtop", ArchtopModes, Count(ArchtopModes), 0.45f, 90.0f, 7000.0f},
		{"Classical", ClassicalModes, Count(ClassicalModes), 0.35f, 70.0f, 6500.0f},
		{"Dreadnought", DreadnoughtModes, Count(DreadnoughtModes), 0.35f, 70.0f, 9000.0f},
		{"Jumbo", JumboModes, Count(JumboModes), 0.35f, 60.0f, 9000.0f},
	};
	const unsigned BodyCount = sizeof(Bodies) / sizeof(Bodies[0]);

	// --------------------------------------------------------- snímače ---
	// Pořadí 0-2 = knob K6 (1 single coil, 2 P90, 3 humbucker)
	const TPickupModel PickupModels[] = {
		{"Single coil", "SC", 4600.0f, 2.8f, 0.0f, 1.0f},
		{"P90", "P90", 3600.0f, 2.3f, 0.012f, 1.2f},
		{"Humbucker", "HB", 2600.0f, 1.8f, 0.028f, 1.4f},
		{"Bass single", "J", 3200.0f, 1.8f, 0.0f, 1.0f},
		{"Bass split", "P", 2800.0f, 1.6f, 0.02f, 1.2f},
	};
	const unsigned PickupModelCount = sizeof(PickupModels) / sizeof(PickupModels[0]);

	// Sady snímačů: polohy od kobylky (zlomek menzury); přepínač = maska
	// magnetických snímačů + mikrofon (tělo) + piezo
	const TPickupSet PickupSets[] = {
		{"Acoustic", {}, 0,
		 {{"Mic", 0, 1.0f, 0.0f}, {"Mic+Piezo", 0, 0.7f, 0.6f}, {"Piezo", 0, 0.0f, 1.0f}}, 3},
		// Strat: krk 0,247, střed 0,16, kobylka 0,075 (šikmý, průměr); 5 poloh
		{"Strat", {{0, 0.247f}, {0, 0.160f}, {0, 0.075f}}, 3,
		 {{"Neck", 1, 0.0f, 0.0f}, {"Neck+Mid", 3, 0.0f, 0.0f}, {"Middle", 2, 0.0f, 0.0f}, {"Mid+Bridge", 6, 0.0f, 0.0f},
		  {"Bridge", 4, 0.0f, 0.0f}}, 5},
		// Tele: kobylka 0,06, krk 0,24
		{"Tele", {{0, 0.060f}, {0, 0.240f}}, 2,
		 {{"Bridge", 1, 0.0f, 0.0f}, {"Both", 3, 0.0f, 0.0f}, {"Neck", 2, 0.0f, 0.0f}}, 3},
		// LP: krk 0,25, kobylka 0,065 (menzura 24,75")
		{"LP", {{2, 0.250f}, {2, 0.065f}}, 2,
		 {{"Neck", 1, 0.0f, 0.0f}, {"Both", 3, 0.0f, 0.0f}, {"Bridge", 2, 0.0f, 0.0f}}, 3},
		// Archtop: plovoucí humbucker u krku + akustické tělo
		{"Archtop", {{2, 0.270f}}, 1,
		 {{"Neck", 1, 0.0f, 0.0f}, {"Neck+Mic", 1, 0.5f, 0.0f}, {"Mic", 0, 1.0f, 0.0f}}, 3},
		// Semi-hollow: dva humbuckery
		{"Semi", {{2, 0.250f}, {2, 0.070f}}, 2,
		 {{"Neck", 1, 0.0f, 0.0f}, {"Both", 3, 0.0f, 0.0f}, {"Bridge", 2, 0.0f, 0.0f}}, 3},
		// Elektroakustická kytara: piezo pod sedlem + mikrofon
		{"Piezo", {}, 0,
		 {{"Piezo", 0, 0.0f, 1.0f}, {"Piezo+Mic", 0, 0.5f, 0.8f}, {"Mic", 0, 1.0f, 0.0f}}, 3},
		// P-bass: dělený snímač 0,17
		{"P-bass", {{4, 0.170f}}, 1, {{"Split", 1, 0.0f, 0.0f}}, 1},
		// J-bass: krk 0,19, kobylka 0,095
		{"J-bass", {{3, 0.190f}, {3, 0.095f}}, 2,
		 {{"Neck", 1, 0.0f, 0.0f}, {"Both", 3, 0.0f, 0.0f}, {"Bridge", 2, 0.0f, 0.0f}}, 3},
	};
	const unsigned PickupSetCount = sizeof(PickupSets) / sizeof(PickupSets[0]);

	// ----------------------------------------------------------- struny ---
	constexpr int8_t X = CourseNone;
	const TStringSet StringSets[] = {
		// název, ladění, strun, pražců, chór, rozladění, úroveň chóru, T60 hluboká/vysoká, ztráty
		{"Steel", {40, 45, 50, 55, 59, 64}, 6, 20, {X, X, X, X, X, X}, 0.0f, 0.0f, 7.0f, 3.5f, 0.12f},
		{"Nylon", {40, 45, 50, 55, 59, 64}, 6, 19, {X, X, X, X, X, X}, 0.0f, 0.0f, 4.0f, 2.0f, 0.35f},
		// 12strunná: E A D G s oktávovou strunou, H E unisono
		{"Steel 12", {40, 45, 50, 55, 59, 64}, 6, 20, {12, 12, 12, 12, 0, 0}, 4.0f, 0.7f, 6.0f, 3.0f, 0.12f},
		{"Electric", {40, 45, 50, 55, 59, 64}, 6, 22, {X, X, X, X, X, X}, 0.0f, 0.0f, 9.0f, 4.0f, 0.08f},
		{"Flatwound", {40, 45, 50, 55, 59, 64}, 6, 20, {X, X, X, X, X, X}, 0.0f, 0.0f, 5.0f, 2.5f, 0.30f},
		{"Bass", {28, 33, 38, 43, 0, 0}, 4, 20, {X, X, X, X, X, X}, 0.0f, 0.0f, 10.0f, 6.0f, 0.20f},
	};
	const unsigned StringSetCount = sizeof(StringSets) / sizeof(StringSets[0]);

	// ----------------------------------------------------- zesilovače ---
	const TAmp Amps[] = {
		// název, předzesílení dB (drive 0 / 1), asymetrie, basy, středy, f středů, výšky,
		// reprobedna: HP, rezonance f / dB, prezence f / dB, LP; úroveň
		{"Clean", 0.0f, 18.0f, 0.10f, 2.0f, -2.0f, 600.0f, 2.0f, 70.0f, 110.0f, 3.0f, 2500.0f, 2.0f, 5500.0f, 1.0f},
		{"Crunch", 6.0f, 34.0f, 0.25f, 1.0f, 3.0f, 800.0f, 1.0f, 80.0f, 100.0f, 4.0f, 2200.0f, 4.0f, 4800.0f, 1.0f},
		{"Jazz", 0.0f, 14.0f, 0.05f, 3.0f, -1.0f, 500.0f, -4.0f, 60.0f, 120.0f, 2.0f, 2000.0f, 0.0f, 4500.0f, 1.0f},
		{"Bass amp", 0.0f, 18.0f, 0.15f, 3.0f, -2.0f, 500.0f, 0.0f, 40.0f, 70.0f, 3.0f, 1500.0f, 1.0f, 4000.0f, 1.0f},
		{"Lead", 12.0f, 42.0f, 0.30f, 1.0f, 4.0f, 750.0f, 2.0f, 80.0f, 100.0f, 4.0f, 2200.0f, 4.0f, 4800.0f, 1.0f},
	};
	const unsigned AmpCount = sizeof(Amps) / sizeof(Amps[0]);

	// --------------------------------------------------------- kytary ---
	// Tělo: 0 Solid, 1 Semi-hollow, 2 Archtop, 3 Classical, 4 Dreadnought, 5 Jumbo
	// Struny: 0 Steel, 1 Nylon, 2 Steel 12, 3 Electric, 4 Flatwound, 5 Bass
	// Snímače: 0 Acoustic, 1 Strat, 2 Tele, 3 LP, 4 Archtop, 5 Semi, 6 Piezo, 7 P-bass, 8 J-bass
	// Zesilovač: 0 Clean, 1 Crunch, 2 Jazz, 3 Bass amp, 4 Lead, NoAmp
	constexpr TType A = TType::Acoustic, T = TType::Archtop, E = TType::Electric, B = TType::Bass;
	constexpr TPluck F = TPluck::Finger, P = TPluck::Pick;
	const TGuitar Guitars[] = {
		// název, typ, tělo, struny, snímače, přepínač, zesilovač, úder, místo, jas Hz, tělo mix, tone, drive, úroveň
		{"Dreadnought steel", A, 4, 0, 0, 0, NoAmp, P, 0.14f, 6000.0f, 1.0f, 1.0f, 0.0f, 1.5f},
		{"Classical nylon", A, 3, 1, 0, 0, NoAmp, F, 0.18f, 2500.0f, 1.0f, 1.0f, 0.0f, 1.2f},
		{"Jumbo steel", A, 5, 0, 0, 0, NoAmp, P, 0.13f, 6500.0f, 1.0f, 1.0f, 0.0f, 1.5f},
		{"12-string", A, 4, 2, 0, 0, NoAmp, P, 0.13f, 7000.0f, 1.0f, 1.0f, 0.0f, 0.9f},
		{"Folk fingerstyle", A, 4, 0, 0, 0, NoAmp, F, 0.20f, 3500.0f, 1.0f, 1.0f, 0.0f, 1.1f},

		{"Jazz archtop", T, 2, 4, 4, 0, 2, F, 0.25f, 2500.0f, 0.6f, 0.6f, 0.05f, 0.8f},
		{"Archtop acoustic", T, 2, 0, 4, 2, NoAmp, P, 0.15f, 5000.0f, 1.0f, 1.0f, 0.0f, 1.3f},
		{"Semi-hollow clean", T, 1, 3, 5, 0, 0, P, 0.14f, 5000.0f, 0.5f, 0.9f, 0.1f, 1.0f},
		{"Semi-hollow blues", T, 1, 3, 5, 2, 1, P, 0.12f, 5500.0f, 0.5f, 0.8f, 0.45f, 1.0f},

		{"Strat neck", E, 0, 3, 1, 0, 0, P, 0.12f, 5500.0f, 0.5f, 1.0f, 0.1f, 1.0f},
		{"Strat quack", E, 0, 3, 1, 1, 0, P, 0.12f, 5500.0f, 0.5f, 1.0f, 0.1f, 1.0f},
		{"Strat bridge", E, 0, 3, 1, 4, 0, P, 0.12f, 5500.0f, 0.5f, 1.0f, 0.15f, 1.0f},
		{"Tele bridge", E, 0, 3, 2, 0, 0, P, 0.10f, 6000.0f, 0.5f, 1.0f, 0.25f, 1.0f},
		{"LP humbucker clean", E, 0, 3, 3, 0, 0, P, 0.13f, 5000.0f, 0.5f, 0.9f, 0.1f, 1.0f},
		{"LP humbucker crunch", E, 0, 3, 3, 2, 1, P, 0.11f, 5500.0f, 0.5f, 1.0f, 0.6f, 1.2f},
		{"Lead humbucker", E, 0, 3, 3, 2, 4, P, 0.11f, 5500.0f, 0.5f, 1.0f, 0.7f, 1.4f},
		{"Piezo stage", E, 4, 0, 6, 0, NoAmp, P, 0.14f, 6000.0f, 1.0f, 1.0f, 0.0f, 0.8f},

		{"P-bass finger", B, 0, 5, 7, 0, 3, F, 0.20f, 2000.0f, 0.5f, 0.8f, 0.1f, 1.0f},
		{"J-bass", B, 0, 5, 8, 1, 3, F, 0.15f, 2500.0f, 0.5f, 1.0f, 0.1f, 1.0f},
		{"Bass pick", B, 0, 5, 7, 0, 3, P, 0.12f, 4000.0f, 0.5f, 1.0f, 0.2f, 1.0f},
	};
	const unsigned GuitarCount = sizeof(Guitars) / sizeof(Guitars[0]);

	const char* TypeName(TType Type)
	{
		switch (Type)
		{
			case TType::Acoustic: return "Acoustic";
			case TType::Archtop: return "Archtop";
			case TType::Electric: return "Electric";
			case TType::Bass: return "Bass";
		}
		return "";
	}
}
