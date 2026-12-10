//
// faustpresets.cpp
//
// ACRSynth: varianty (nástroje) a presety enginu Faust (viz faustcore.h).
//
// Parametry 0..1 v pořadí: pressure, position, bright, character, attack, release,
// decay, vibdepth, vibrate (význam podle modelu, src/synth/faust/dsp/*.dsp).
// Úroveň (nLevel) srovnaná host testem tests/faust/faust_test.cpp --levels: RMS tónu
// (mono) ~0,12, akordu ~0,15; perkusivní nástroje podle špičky (≤ ~1).
//
// This file is part of ACRSynth (mt32-pi fork), GPLv3+.
//

#include "synth/faust/faustcore.h"

namespace
{
	using TModel = CFaustCore::TModel;
	using TPreset = CFaustCore::TPreset;

	// Smyčce: mono/legato kromě souboru
	const TPreset Strings[] = {
		//  název            model           poly  transp vel   level  rev   size    pres  pos  bright char  att  rel  decay vib  vibrate
		{"Violin solo", TModel::Strings, 1, 0.0f, 0.6f, 0.064f, 0.25f, 0.5f, {0.50f, 0.50f, 0.65f, 0.60f, 0.25f, 0.30f, 0.5f, 0.35f, 0.55f}, {}},
		{"Viola", TModel::Strings, 1, 0.0f, 0.6f, 0.065f, 0.25f, 0.5f, {0.50f, 0.50f, 0.55f, 0.60f, 0.28f, 0.32f, 0.5f, 0.30f, 0.50f}, {}},
		{"Cello", TModel::Strings, 1, 0.0f, 0.6f, 0.050f, 0.30f, 0.6f, {0.55f, 0.45f, 0.50f, 0.65f, 0.30f, 0.35f, 0.5f, 0.30f, 0.45f}, {}},
		{"Double bass", TModel::Strings, 1, 0.0f, 0.6f, 0.057f, 0.25f, 0.6f, {0.60f, 0.45f, 0.40f, 0.70f, 0.32f, 0.35f, 0.5f, 0.15f, 0.40f}, {}},
		{"Fiddle", TModel::Strings, 1, 0.0f, 0.6f, 0.077f, 0.15f, 0.4f, {0.65f, 0.30f, 0.75f, 0.70f, 0.10f, 0.20f, 0.5f, 0.20f, 0.65f}, {}},
		{"String ensemble", TModel::Strings, 6, 0.0f, 0.6f, 0.041f, 0.40f, 0.7f, {0.50f, 0.50f, 0.55f, 0.55f, 0.45f, 0.45f, 0.5f, 0.30f, 0.50f}, {}},
	};

	// Flétny: mono/legato; rozsah modelu B3..C7 (níž přeskakuje, viz flute.dsp)
	const TPreset Flutes[] = {
		{"Flute", TModel::Flute, 1, 0.0f, 0.0f, 0.169f, 0.30f, 0.5f, {0.50f, 0.50f, 0.65f, 0.25f, 0.15f, 0.20f, 0.5f, 0.35f, 0.50f}, {}},
		{"Flute breathy", TModel::Flute, 1, 0.0f, 0.0f, 0.187f, 0.30f, 0.5f, {0.45f, 0.55f, 0.55f, 0.80f, 0.25f, 0.25f, 0.5f, 0.30f, 0.45f}, {}},
		{"Piccolo", TModel::Flute, 1, 12.0f, 0.0f, 0.074f, 0.25f, 0.4f, {0.60f, 0.45f, 0.75f, 0.20f, 0.10f, 0.15f, 0.5f, 0.30f, 0.60f}, {}},
		{"Flute mellow", TModel::Flute, 1, 0.0f, 0.0f, 0.205f, 0.30f, 0.6f, {0.45f, 0.50f, 0.45f, 0.45f, 0.25f, 0.25f, 0.5f, 0.25f, 0.45f}, {}},
		{"Pan flute", TModel::Flute, 1, 0.0f, 0.0f, 0.206f, 0.40f, 0.6f, {0.40f, 0.60f, 0.50f, 0.95f, 0.30f, 0.30f, 0.5f, 0.10f, 0.40f}, {}},
	};

	// Klarinety: mono/legato
	const TPreset Clarinets[] = {
		{"Clarinet", TModel::Clarinet, 1, 0.0f, 0.75f, 0.10f, 0.25f, 0.5f, {0.50f, 0.50f, 0.60f, 0.50f, 0.15f, 0.20f, 0.5f, 0.15f, 0.45f}, {}},
		{"Bass clarinet", TModel::Clarinet, 1, 0.0f, 0.75f, 0.095f, 0.25f, 0.6f, {0.55f, 0.40f, 0.45f, 0.45f, 0.20f, 0.25f, 0.5f, 0.10f, 0.40f}, {}},
		{"Soft reed", TModel::Clarinet, 1, 0.0f, 0.75f, 0.093f, 0.30f, 0.5f, {0.40f, 0.55f, 0.45f, 0.25f, 0.25f, 0.25f, 0.5f, 0.25f, 0.45f}, {}},
		{"Hard reed", TModel::Clarinet, 1, 0.0f, 0.75f, 0.113f, 0.20f, 0.4f, {0.65f, 0.60f, 0.80f, 0.80f, 0.08f, 0.15f, 0.5f, 0.20f, 0.55f}, {}},
	};

	// Žestě: mono/legato
	const TPreset Brass[] = {
		{"Trumpet", TModel::Brass, 1, 0.0f, 0.6f, 1.0f, 0.25f, 0.5f, {0.55f, 0.55f, 0.70f, 0.50f, 0.10f, 0.15f, 0.5f, 0.15f, 0.50f}, {}},
		{"Muted trumpet", TModel::Brass, 1, 0.0f, 0.6f, 1.01f, 0.25f, 0.5f, {0.55f, 0.25f, 0.55f, 0.55f, 0.10f, 0.15f, 0.5f, 0.10f, 0.50f}, {}},
		{"Trombone", TModel::Brass, 1, 0.0f, 0.6f, 0.85f, 0.30f, 0.6f, {0.55f, 0.60f, 0.55f, 0.40f, 0.15f, 0.20f, 0.5f, 0.10f, 0.45f}, {}},
		{"French horn", TModel::Brass, 1, 0.0f, 0.6f, 0.64f, 0.40f, 0.7f, {0.55f, 0.50f, 0.40f, 0.35f, 0.15f, 0.30f, 0.5f, 0.10f, 0.50f}, {}},
	};

	// Zvony (englishBell, 50 módů): 6 hlasů kvůli zátěži, nechat doznít
	const TPreset Bells[] = {
		{"Church bell", TModel::Bells, 6, -12.0f, 0.2f, 0.33f, 0.35f, 0.8f, {0.0f, 0.30f, 0.55f, 0.40f, 0.0f, 1.00f, 0.85f, 0.0f, 0.5f}, {}},
		{"Carillon", TModel::Bells, 6, 0.0f, 0.2f, 0.376f, 0.30f, 0.7f, {0.0f, 0.30f, 0.60f, 0.45f, 0.0f, 0.80f, 0.65f, 0.0f, 0.5f}, {}},
		{"Handbells", TModel::Bells, 6, 0.0f, 0.2f, 0.377f, 0.25f, 0.5f, {0.0f, 0.50f, 0.65f, 0.60f, 0.0f, 0.55f, 0.45f, 0.0f, 0.5f}, {}},
		{"Soft bell", TModel::Bells, 6, 0.0f, 0.2f, 0.41f, 0.35f, 0.7f, {0.0f, 0.20f, 0.20f, 0.50f, 0.0f, 0.80f, 0.60f, 0.0f, 0.5f}, {}},
	};

	// Modální (hrací strojek, paličkové): poměry módů r2..r6 a zisky g2..g6
	const TPreset Mallets[] = {
		// Zub hřebínku = vetknutý nosník (1 : 6,27 : 17,55) + slabě rozladěný druhý zub (záznějí)
		{"Music box", TModel::Modal, 8, 12.0f, 0.3f, 0.097f, 0.30f, 0.5f, {0.50f, 0.50f, 0.80f, 0.50f, 0.0f, 1.00f, 0.45f, 0.0f, 0.5f},
		 {{"r2", 6.267f}, {"g2", 0.25f}, {"r3", 17.55f}, {"g3", 0.08f}, {"r4", 1.003f}, {"g4", 0.35f}, {"r5", 2.0f}, {"g5", 0.03f},
		  {"r6", 34.39f}, {"g6", 0.02f}, {"tube", 0.0f}}},
		{"Music box soft", TModel::Modal, 8, 12.0f, 0.3f, 0.06f, 0.35f, 0.6f, {0.20f, 0.45f, 0.50f, 0.60f, 0.0f, 1.00f, 0.55f, 0.0f, 0.5f},
		 {{"r2", 6.267f}, {"g2", 0.15f}, {"r3", 17.55f}, {"g3", 0.03f}, {"r4", 1.002f}, {"g4", 0.4f}, {"r5", 2.0f}, {"g5", 0.02f},
		  {"r6", 34.39f}, {"g6", 0.0f}, {"tube", 0.0f}}},
		{"Celesta", TModel::Modal, 8, 12.0f, 0.3f, 0.076f, 0.30f, 0.5f, {0.05f, 0.50f, 0.50f, 0.60f, 0.0f, 0.40f, 0.50f, 0.0f, 0.5f},
		 {{"r2", 4.0f}, {"g2", 0.15f}, {"r3", 10.0f}, {"g3", 0.03f}, {"r4", 2.0f}, {"g4", 0.06f}, {"r5", 1.001f}, {"g5", 0.3f},
		  {"r6", 20.0f}, {"g6", 0.0f}, {"tube", 0.3f}}},
		{"Kalimba", TModel::Modal, 8, 0.0f, 0.3f, 0.145f, 0.25f, 0.4f, {0.25f, 0.50f, 0.45f, 0.70f, 0.0f, 0.85f, 0.50f, 0.0f, 0.5f},
		 {{"r2", 6.267f}, {"g2", 0.3f}, {"r3", 17.55f}, {"g3", 0.05f}, {"r4", 3.0f}, {"g4", 0.05f}, {"r5", 1.004f}, {"g5", 0.2f},
		  {"r6", 34.39f}, {"g6", 0.0f}, {"tube", 0.3f}}},
		// Ladění tyčí marimby a vibrafonu 1 : 4 : 10, xylofonu 1 : 3 : 6
		{"Marimba", TModel::Modal, 8, 0.0f, 0.3f, 0.167f, 0.25f, 0.5f, {0.0f, 0.50f, 0.40f, 0.60f, 0.0f, 0.55f, 0.40f, 0.0f, 0.5f},
		 {{"r2", 3.99f}, {"g2", 0.5f}, {"r3", 9.9f}, {"g3", 0.12f}, {"r4", 2.0f}, {"g4", 0.0f}, {"r5", 15.0f}, {"g5", 0.02f},
		  {"r6", 21.0f}, {"g6", 0.0f}, {"tube", 0.7f}}},
		{"Vibraphone", TModel::Modal, 8, 0.0f, 0.3f, 0.064f, 0.35f, 0.6f, {0.0f, 0.50f, 0.50f, 0.30f, 0.0f, 0.50f, 0.75f, 0.35f, 0.45f},
		 {{"r2", 4.0f}, {"g2", 0.3f}, {"r3", 10.0f}, {"g3", 0.05f}, {"r4", 2.0f}, {"g4", 0.0f}, {"r5", 15.0f}, {"g5", 0.0f},
		  {"r6", 21.0f}, {"g6", 0.0f}, {"tube", 0.6f}}},
		{"Xylophone", TModel::Modal, 8, 12.0f, 0.3f, 0.17f, 0.25f, 0.4f, {0.10f, 0.50f, 0.75f, 0.70f, 0.0f, 0.60f, 0.25f, 0.0f, 0.5f},
		 {{"r2", 3.0f}, {"g2", 0.4f}, {"r3", 6.0f}, {"g3", 0.1f}, {"r4", 9.2f}, {"g4", 0.04f}, {"r5", 2.0f}, {"g5", 0.0f},
		  {"r6", 15.0f}, {"g6", 0.0f}, {"tube", 0.5f}}},
		// Volná obdélníková tyč 1 : 2,76 : 5,40 : 8,93
		{"Glockenspiel", TModel::Modal, 8, 12.0f, 0.3f, 0.064f, 0.30f, 0.5f, {0.05f, 0.50f, 0.85f, 0.40f, 0.0f, 0.80f, 0.65f, 0.0f, 0.5f},
		 {{"r2", 2.756f}, {"g2", 0.4f}, {"r3", 5.404f}, {"g3", 0.25f}, {"r4", 8.933f}, {"g4", 0.1f}, {"r5", 13.34f}, {"g5", 0.03f},
		  {"r6", 18.64f}, {"g6", 0.0f}, {"tube", 0.0f}}},
		// Trubicový zvon: výšku určují módy 4..6 (asi 2 : 3 : 4 vůči f0*4,46), proto -25,9 půltónu
		{"Tubular bells", TModel::Modal, 8, -25.9f, 0.3f, 0.037f, 0.35f, 0.7f, {0.05f, 0.60f, 0.60f, 0.20f, 0.0f, 0.85f, 0.80f, 0.0f, 0.5f},
		 {{"r2", 2.756f}, {"g2", 0.3f}, {"r3", 5.404f}, {"g3", 0.5f}, {"r4", 8.933f}, {"g4", 1.0f}, {"r5", 13.34f}, {"g5", 0.9f},
		  {"r6", 18.64f}, {"g6", 0.7f}, {"tube", 0.0f}}},
	};

	// Kytary (waveguide) a harfa (Karplus-Strong)
	const TPreset Plucked[] = {
		{"Nylon guitar", TModel::NylonGuitar, 6, 0.0f, 0.25f, 1.97f, 0.25f, 0.5f, {0.0f, 0.30f, 0.45f, 0.5f, 0.0f, 0.35f, 0.5f, 0.0f, 0.5f}, {}},
		{"Steel guitar", TModel::Guitar, 6, 0.0f, 0.25f, 1.35f, 0.25f, 0.5f, {0.0f, 0.25f, 0.60f, 0.5f, 0.0f, 0.35f, 0.5f, 0.0f, 0.5f}, {}},
		{"Harp", TModel::Harp, 8, 0.0f, 0.25f, 0.22f, 0.35f, 0.7f, {0.0f, 0.30f, 0.40f, 0.5f, 0.0f, 1.00f, 0.85f, 0.0f, 0.5f}, {}},
		{"Koto", TModel::Harp, 8, 0.0f, 0.25f, 0.29f, 0.30f, 0.5f, {0.0f, 0.10f, 0.70f, 0.5f, 0.0f, 0.60f, 0.60f, 0.0f, 0.5f}, {}},
		{"Banjo", TModel::Harp, 8, 0.0f, 0.25f, 0.30f, 0.15f, 0.4f, {0.0f, 0.06f, 0.90f, 0.5f, 0.0f, 0.40f, 0.35f, 0.0f, 0.5f}, {}},
	};

	template <size_t N>
	constexpr unsigned Count(const TPreset (&)[N]) { return N; }
}

extern const CFaustCore::TVariant FaustVariants[] = {
	{"Strings", "strings", Strings, Count(Strings)},
	{"Flute", "flute", Flutes, Count(Flutes)},
	{"Clarinet", "clarinet", Clarinets, Count(Clarinets)},
	{"Brass", "brass", Brass, Count(Brass)},
	{"Bells", "bells", Bells, Count(Bells)},
	{"Music box & mallets", "mallets", Mallets, Count(Mallets)},
	{"Guitar & harp", "guitar", Plucked, Count(Plucked)},
};

extern const unsigned FaustVariantCount = sizeof(FaustVariants) / sizeof(FaustVariants[0]);
