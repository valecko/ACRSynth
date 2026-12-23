//
// controllermap_test.cpp – host test přiřazení knobů a táhel (CControllerMap)
//
// Ověří: profil pro každý engine, převod knobů CC 20-27 a táhel CC 70-78,
// zahození nepřiřazených, obrácení hodnoty u Hammondu, pevný kanál u
// mixpultu GM, průchod ostatních zpráv a vypnutí / jiná čísla CC z konfigurace.
// Vypíše tabulku přiřazení pro README.
//
// This file is part of ACRSynth (mt32-pi fork), GPLv3+.
//

#include <cstdio>

#include "controllermap.h"
#include "synth/picoinstrument.h"
#include "synth/demoscene/demoscenecore.h"

static int g_nErrors = 0;
#define CHECK(cond, ...) do { if (!(cond)) { ++g_nErrors; printf("FAIL: " __VA_ARGS__); printf("\n"); } } while (0)

static u32 CCMessage(u8 nChannel, u8 nCC, u8 nValue) { return 0xB0 | nChannel | (nCC << 8) | (nValue << 16); }

int main()
{
	CControllerMap Map;
	const char* const Engines[] = {"MT-32", "SoundFont", "AudioPCI", "GZ-70SP", "OPL4", "SC-55", "SC-88", "SoundScape", "TG100", "XG", "Ensoniq", "Home Keys", "JV-880", "ePiano", "Piano", "Aeolus", "Combo", "Hammond", "Bristol", "CZ-101", "JX10", "MiniSynth", "OB-Xd", "Open303", "Vector", "DX7", "FM Chips", "IMFC", "OPL3", "TX81Z", "Chips", "SID", "Faust", "Guitar", "Physical", "STK", "AMY", "Plaits", "Granular", "Sampler", "Tape", "Theremin", "Csound", "Pd", "AWE32", "GUS", "Paula", "LinnDrum", "DMX", "Speech", "SNES", "Pico", "TR-707", "RZ-1", "MKS-20", "MIDIverb", "Prophet-5", "Geonkick", "ADPCM", "Demoscene"};

	for (unsigned e = 0; e <= static_cast<unsigned>(LastSynth); ++e)
	{
		const CControllerMap::TProfile* pProfile = CControllerMap::GetProfile(static_cast<TSynth>(e));
		CHECK(pProfile, "engine %u has no profile", e);
		if (!pProfile)
			continue;
		CHECK(pProfile->Engine == static_cast<TSynth>(e), "engine %u: wrong profile", e);

		// Tabulka pro dokumentaci
		printf("%-9s knobs:", Engines[e]);
		for (const auto& Target : pProfile->Knobs)
			printf(" %s;", Target.pName ? Target.pName : "-");
		printf("\n          faders:");
		for (const auto& Target : pProfile->Faders)
			printf(" %s;", Target.pName ? Target.pName : "-");
		printf("\n");

		// Každý přiřazený cíl má popis a platné CC; žádný cíl není knob/táhlo (jinak by se převod řetězil)
		for (unsigned i = 0; i < CControllerMap::KnobCount + CControllerMap::FaderCount; ++i)
		{
			const auto& Target = i < CControllerMap::KnobCount ? pProfile->Knobs[i] : pProfile->Faders[i - CControllerMap::KnobCount];
			if (Target.nCC == 0xFF)
				continue;
			CHECK(Target.pName && Target.nCC < 128, "engine %u control %u: bad target", e, i);
			CHECK(Target.nChannel == 0xFF || Target.nChannel < 16, "engine %u control %u: bad channel", e, i);
		}
	}

	// Pico: profil pro každý nástroj (TPicoInstrument), bez profilu -> profil enginu
	const char* const PicoInstrumentNames[] = {"Pico D-50", "Pico M1", "Pico Solina", "Pico VS", "Pico JV-880", "Pico Juno-60", "Pico reface DX", "Pico reface CP", "Pico OB-X", "Pico reface YC", "Pico Mellotron", "Pico RD", "Pico Minimoog"};
	static_assert(sizeof(PicoInstrumentNames) / sizeof(PicoInstrumentNames[0]) == PicoInstrumentCount, "names of Pico instruments");
	for (unsigned i = 0; i < PicoInstrumentCount; ++i)
	{
		const CControllerMap::TProfile* pProfile = CControllerMap::GetProfile(TSynth::Pico, static_cast<int>(i));
		CHECK(pProfile && pProfile->Engine == TSynth::Pico && pProfile->nVariant == static_cast<int>(i), "Pico instrument %u has no profile", i);
		if (!pProfile)
			continue;
		printf("%-11s knobs:", PicoInstrumentNames[i]);
		for (const auto& Target : pProfile->Knobs)
			printf(" %s;", Target.pName ? Target.pName : "-");
		printf("\n            faders:");
		for (const auto& Target : pProfile->Faders)
			printf(" %s;", Target.pName ? Target.pName : "-");
		printf("\n");
	}
	CHECK(CControllerMap::GetProfile(TSynth::Pico, 99) == CControllerMap::GetProfile(TSynth::Pico), "Pico fallback profile");
	CHECK(CControllerMap::GetProfile(TSynth::Pico)->nVariant == -1, "Pico engine profile");

	// Demoscene: profil pro každý syntezátor, knoby = CC 102-109 jádra (názvy porovnává
	// tests/demoscene, který jádro linkuje)
	const char* const DemosceneNames[] = {"Falcon", "Slaughter", "Tunefish 4"};
	static_assert(sizeof(DemosceneNames) / sizeof(DemosceneNames[0]) == CDemosceneCore::VariantCount, "names of Demoscene synths");
	for (unsigned v = 0; v < CDemosceneCore::VariantCount; ++v)
	{
		const CControllerMap::TProfile* pProfile = CControllerMap::GetProfile(TSynth::Demoscene, static_cast<int>(v));
		CHECK(pProfile && pProfile->Engine == TSynth::Demoscene && pProfile->nVariant == static_cast<int>(v), "Demoscene synth %u has no profile", v);
		if (!pProfile)
			continue;
		printf("Demoscene %-10s knobs:", DemosceneNames[v]);
		for (unsigned k = 0; k < CControllerMap::KnobCount; ++k)
		{
			const auto& Target = pProfile->Knobs[k];
			printf(" %s;", Target.pName ? Target.pName : "-");
			CHECK(Target.nCC == CDemosceneCore::FirstKnobCC + k && Target.pName, "Demoscene %u knob %u is not CC %u", v, k + 1, CDemosceneCore::FirstKnobCC + k);
		}
		printf("\n                     faders:");
		for (const auto& Target : pProfile->Faders)
			printf(" %s;", Target.pName ? Target.pName : "-");
		printf("\n");
	}
	CHECK(CControllerMap::GetProfile(TSynth::Demoscene, 99) == CControllerMap::GetProfile(TSynth::Demoscene), "Demoscene fallback profile");

	// Knob 1 na DX7 -> CC 74 se stejným kanálem a hodnotou
	u32 nMessage = CCMessage(3, 20, 99);
	CHECK(Map.Translate(TSynth::Dexed, nMessage) && nMessage == CCMessage(3, 74, 99), "DX7 knob 1 -> CC 74 (got %08X)", nMessage);
	CHECK(Map.LastControl() == 0 && Map.LastValue() == 99, "last control");

	// Táhlo 1 na Hammondu -> CC 70 obráceně (127 -> 0 = rejstřík naplno)
	nMessage = CCMessage(0, 70, 127);
	CHECK(Map.Translate(TSynth::Hammond, nMessage) && nMessage == CCMessage(0, 70, 0), "Hammond fader 1 inverted (got %08X)", nMessage);

	// Táhlo 9 na SoundFontu -> hlasitost bicích (kanál 10)
	nMessage = CCMessage(0, 78, 50);
	CHECK(Map.Translate(TSynth::SoundFont, nMessage) && nMessage == CCMessage(9, 7, 50), "SoundFont fader 9 -> drums volume (got %08X)", nMessage);

	// IMFC: táhlo 2 -> hlasitost kanálu 2 (konfigurace mono 8), knob 4 -> čas portamenta
	nMessage = CCMessage(0, 71, 90);
	CHECK(Map.Translate(TSynth::Imfc, nMessage) && nMessage == CCMessage(1, 7, 90), "IMFC fader 2 -> ch2 volume (got %08X)", nMessage);
	nMessage = CCMessage(0, 23, 40);
	CHECK(Map.Translate(TSynth::Imfc, nMessage) && nMessage == CCMessage(0, 5, 40), "IMFC knob 4 -> CC 5 (got %08X)", nMessage);

	// SC-55: knob 3 -> reverb send, táhlo 9 -> hlasitost bicích (kanál 10)
	nMessage = CCMessage(0, 22, 64);
	CHECK(Map.Translate(TSynth::SC55, nMessage) && nMessage == CCMessage(0, 91, 64), "SC-55 knob 3 -> CC 91 (got %08X)", nMessage);
	nMessage = CCMessage(0, 78, 100);
	CHECK(Map.Translate(TSynth::SC55, nMessage) && nMessage == CCMessage(9, 7, 100), "SC-55 fader 9 -> drums volume (got %08X)", nMessage);

	// SoundScape: knob 3 -> expression, knob 4 -> sustain, táhlo 1 -> hlasitost kanálu 1
	nMessage = CCMessage(0, 22, 80);
	CHECK(Map.Translate(TSynth::SoundScape, nMessage) && nMessage == CCMessage(0, 11, 80), "SoundScape knob 3 -> CC 11 (got %08X)", nMessage);
	nMessage = CCMessage(0, 23, 127);
	CHECK(Map.Translate(TSynth::SoundScape, nMessage) && nMessage == CCMessage(0, 64, 127), "SoundScape knob 4 -> CC 64 (got %08X)", nMessage);
	nMessage = CCMessage(0, 70, 90);
	CHECK(Map.Translate(TSynth::SoundScape, nMessage) && nMessage == CCMessage(0, 7, 90), "SoundScape fader 1 -> ch1 volume (got %08X)", nMessage);

	// OPL4: knob 5 -> CC 91 (pseudo-reverb), táhlo 9 -> hlasitost bicích (kanál 10)
	nMessage = CCMessage(0, 24, 100);
	CHECK(Map.Translate(TSynth::OPL4, nMessage) && nMessage == CCMessage(0, 91, 100), "OPL4 knob 5 -> CC 91 (got %08X)", nMessage);
	nMessage = CCMessage(0, 78, 100);
	CHECK(Map.Translate(TSynth::OPL4, nMessage) && nMessage == CCMessage(9, 7, 100), "OPL4 fader 9 -> drums volume (got %08X)", nMessage);

	// SID: knob 4 -> CC 80 (typ filtru), táhlo 6 -> CC 78 (rychlost arpeggia), táhlo 9 nepřiřazeno
	nMessage = CCMessage(0, 23, 64);
	CHECK(Map.Translate(TSynth::SID, nMessage) && nMessage == CCMessage(0, 80, 64), "SID knob 4 -> CC 80 (got %08X)", nMessage);
	nMessage = CCMessage(0, 75, 20);
	CHECK(Map.Translate(TSynth::SID, nMessage) && nMessage == CCMessage(0, 78, 20), "SID fader 6 -> CC 78 (got %08X)", nMessage);
	nMessage = CCMessage(0, 78, 20);
	CHECK(!Map.Translate(TSynth::SID, nMessage), "SID fader 9 must be dropped");
	// Chips: knob 1 -> CC 1 (vibrato), táhlo 9 -> hlasitost bicích (kanál 10)
	nMessage = CCMessage(0, 20, 64);
	CHECK(Map.Translate(TSynth::Chips, nMessage) && nMessage == CCMessage(0, 1, 64), "Chips knob 1 -> CC 1 (got %08X)", nMessage);
	nMessage = CCMessage(0, 78, 90);
	CHECK(Map.Translate(TSynth::Chips, nMessage) && nMessage == CCMessage(9, 7, 90), "Chips fader 9 -> drums volume (got %08X)", nMessage);
	nMessage = CCMessage(0, 25, 10);
	CHECK(!Map.Translate(TSynth::Chips, nMessage), "Chips knob 6 must be dropped");
	// Theremin: knob 1 -> délka klouzání (CC 5), táhlo 1 -> anténa hlasitosti (CC 2)
	nMessage = CCMessage(0, 20, 64);
	CHECK(Map.Translate(TSynth::Theremin, nMessage) && nMessage == CCMessage(0, 5, 64), "Theremin knob 1 -> CC 5 (got %08X)", nMessage);
	nMessage = CCMessage(0, 70, 30);
	CHECK(Map.Translate(TSynth::Theremin, nMessage) && nMessage == CCMessage(0, 2, 30), "Theremin fader 1 -> CC 2 (got %08X)", nMessage);
	// Sampler: knob 1 -> CC 74 (cutoff), knob 8 -> CC 77 (hloubka LFO), táhlo 4 -> CC 10 (pan)
	nMessage = CCMessage(0, 20, 30);
	CHECK(Map.Translate(TSynth::Sampler, nMessage) && nMessage == CCMessage(0, 74, 30), "Sampler knob 1 -> CC 74 (got %08X)", nMessage);
	nMessage = CCMessage(0, 27, 90);
	CHECK(Map.Translate(TSynth::Sampler, nMessage) && nMessage == CCMessage(0, 77, 90), "Sampler knob 8 -> CC 77 (got %08X)", nMessage);
	nMessage = CCMessage(0, 73, 10);
	CHECK(Map.Translate(TSynth::Sampler, nMessage) && nMessage == CCMessage(0, 10, 10), "Sampler fader 4 -> CC 10 (got %08X)", nMessage);
	// FM Chips: knob 1 -> CC 74 (modulační index), knob 8 -> CC 76 (rychlost vibrata), táhlo 9 -> bicí
	nMessage = CCMessage(0, 20, 30);
	CHECK(Map.Translate(TSynth::FMChips, nMessage) && nMessage == CCMessage(0, 74, 30), "FM Chips knob 1 -> CC 74 (got %08X)", nMessage);
	nMessage = CCMessage(0, 27, 90);
	CHECK(Map.Translate(TSynth::FMChips, nMessage) && nMessage == CCMessage(0, 76, 90), "FM Chips knob 8 -> CC 76 (got %08X)", nMessage);
	nMessage = CCMessage(0, 78, 100);
	CHECK(Map.Translate(TSynth::FMChips, nMessage) && nMessage == CCMessage(9, 7, 100), "FM Chips fader 9 -> drums volume (got %08X)", nMessage);

	// Granular: knob 1 -> CC 70 (pozice), knob 8 -> CC 91 (reverb), táhlo 3 -> CC 69 (freeze), táhlo 7 nepřiřazené
	nMessage = CCMessage(0, 20, 30);
	CHECK(Map.Translate(TSynth::Granular, nMessage) && nMessage == CCMessage(0, 70, 30), "Granular knob 1 -> CC 70 (got %08X)", nMessage);
	nMessage = CCMessage(0, 27, 90);
	CHECK(Map.Translate(TSynth::Granular, nMessage) && nMessage == CCMessage(0, 91, 90), "Granular knob 8 -> CC 91 (got %08X)", nMessage);
	nMessage = CCMessage(0, 72, 127);
	CHECK(Map.Translate(TSynth::Granular, nMessage) && nMessage == CCMessage(0, 69, 127), "Granular fader 3 -> CC 69 (got %08X)", nMessage);
	nMessage = CCMessage(0, 76, 50);
	CHECK(!Map.Translate(TSynth::Granular, nMessage), "Granular fader 7 is dropped");

	// Vector: knob 1 -> CC 16 (joystick X), knob 5 -> CC 18 (rychlost vektoru), táhlo 6 -> CC 19, táhlo 8 nepřiřazené
	nMessage = CCMessage(0, 20, 30);
	CHECK(Map.Translate(TSynth::Vector, nMessage) && nMessage == CCMessage(0, 16, 30), "Vector knob 1 -> CC 16 (got %08X)", nMessage);
	nMessage = CCMessage(0, 24, 90);
	CHECK(Map.Translate(TSynth::Vector, nMessage) && nMessage == CCMessage(0, 18, 90), "Vector knob 5 -> CC 18 (got %08X)", nMessage);
	nMessage = CCMessage(0, 75, 127);
	CHECK(Map.Translate(TSynth::Vector, nMessage) && nMessage == CCMessage(0, 19, 127), "Vector fader 6 -> CC 19 (got %08X)", nMessage);
	nMessage = CCMessage(0, 77, 50);
	CHECK(!Map.Translate(TSynth::Vector, nMessage), "Vector fader 8 is dropped");

	// Faust: knob 1 -> CC 2 (tlak), knob 7 -> CC 75 (doznění), táhlo 4 -> CC 1 (vibrato), táhlo 5 nepřiřazené
	nMessage = CCMessage(0, 20, 100);
	CHECK(Map.Translate(TSynth::Faust, nMessage) && nMessage == CCMessage(0, 2, 100), "Faust knob 1 -> CC 2 (got %08X)", nMessage);
	nMessage = CCMessage(0, 26, 64);
	CHECK(Map.Translate(TSynth::Faust, nMessage) && nMessage == CCMessage(0, 75, 64), "Faust knob 7 -> CC 75 (got %08X)", nMessage);
	nMessage = CCMessage(0, 73, 127);
	CHECK(Map.Translate(TSynth::Faust, nMessage) && nMessage == CCMessage(0, 1, 127), "Faust fader 4 -> CC 1 (got %08X)", nMessage);
	nMessage = CCMessage(0, 74, 50);
	CHECK(!Map.Translate(TSynth::Faust, nMessage), "Faust fader 5 is dropped");
	// Tape: knob 1 -> CC 16 (wow), knob 8 -> CC 81 (rychlost), táhlo 4 -> CC 82, táhlo 5 nepřiřazené
	nMessage = CCMessage(0, 20, 30);
	CHECK(Map.Translate(TSynth::Tape, nMessage) && nMessage == CCMessage(0, 16, 30), "Tape knob 1 -> CC 16 (got %08X)", nMessage);
	nMessage = CCMessage(0, 27, 64);
	CHECK(Map.Translate(TSynth::Tape, nMessage) && nMessage == CCMessage(0, 81, 64), "Tape knob 8 -> CC 81 (got %08X)", nMessage);
	nMessage = CCMessage(0, 73, 100);
	CHECK(Map.Translate(TSynth::Tape, nMessage) && nMessage == CCMessage(0, 82, 100), "Tape fader 4 -> CC 82 (got %08X)", nMessage);
	nMessage = CCMessage(0, 74, 50);
	CHECK(!Map.Translate(TSynth::Tape, nMessage), "Tape fader 5 is dropped");
	// Bristol: knob 1 -> CC 74 (cutoff), knob 8 -> CC 5 (glide), táhlo 3 -> CC 1, táhlo 4 -> CC 94, táhlo 5 nepřiřazené
	nMessage = CCMessage(0, 20, 30);
	CHECK(Map.Translate(TSynth::Bristol, nMessage) && nMessage == CCMessage(0, 74, 30), "Bristol knob 1 -> CC 74 (got %08X)", nMessage);
	nMessage = CCMessage(0, 27, 90);
	CHECK(Map.Translate(TSynth::Bristol, nMessage) && nMessage == CCMessage(0, 5, 90), "Bristol knob 8 -> CC 5 (got %08X)", nMessage);
	nMessage = CCMessage(0, 72, 127);
	CHECK(Map.Translate(TSynth::Bristol, nMessage) && nMessage == CCMessage(0, 1, 127), "Bristol fader 3 -> CC 1 (got %08X)", nMessage);
	nMessage = CCMessage(0, 73, 64);
	CHECK(Map.Translate(TSynth::Bristol, nMessage) && nMessage == CCMessage(0, 94, 64), "Bristol fader 4 -> CC 94 (got %08X)", nMessage);
	nMessage = CCMessage(0, 74, 50);
	CHECK(!Map.Translate(TSynth::Bristol, nMessage), "Bristol fader 5 is dropped");
	// TX81Z: knob 1 -> CC 70 (algoritmus), knob 3 -> CC 74 (úroveň modulátorů), knob 8 -> CC 77 (hloubka LFO),
	// táhlo 3 -> CC 1, táhlo 4 nepřiřazené
	nMessage = CCMessage(0, 20, 30);
	CHECK(Map.Translate(TSynth::TX81Z, nMessage) && nMessage == CCMessage(0, 70, 30), "TX81Z knob 1 -> CC 70 (got %08X)", nMessage);
	nMessage = CCMessage(0, 22, 100);
	CHECK(Map.Translate(TSynth::TX81Z, nMessage) && nMessage == CCMessage(0, 74, 100), "TX81Z knob 3 -> CC 74 (got %08X)", nMessage);
	nMessage = CCMessage(0, 27, 90);
	CHECK(Map.Translate(TSynth::TX81Z, nMessage) && nMessage == CCMessage(0, 77, 90), "TX81Z knob 8 -> CC 77 (got %08X)", nMessage);
	nMessage = CCMessage(0, 72, 127);
	CHECK(Map.Translate(TSynth::TX81Z, nMessage) && nMessage == CCMessage(0, 1, 127), "TX81Z fader 3 -> CC 1 (got %08X)", nMessage);
	nMessage = CCMessage(0, 73, 64);
	CHECK(!Map.Translate(TSynth::TX81Z, nMessage), "TX81Z fader 4 is dropped");
	// CZ-101: knob 1 -> CC 74 (hloubka DCW), knob 5 -> CC 94 (rozladění), knob 8 -> CC 70 (velocity),
	// táhlo 3 -> CC 1, táhlo 4 nepřiřazené
	nMessage = CCMessage(0, 20, 30);
	CHECK(Map.Translate(TSynth::CZ101, nMessage) && nMessage == CCMessage(0, 74, 30), "CZ-101 knob 1 -> CC 74 (got %08X)", nMessage);
	nMessage = CCMessage(0, 24, 100);
	CHECK(Map.Translate(TSynth::CZ101, nMessage) && nMessage == CCMessage(0, 94, 100), "CZ-101 knob 5 -> CC 94 (got %08X)", nMessage);
	nMessage = CCMessage(0, 27, 90);
	CHECK(Map.Translate(TSynth::CZ101, nMessage) && nMessage == CCMessage(0, 70, 90), "CZ-101 knob 8 -> CC 70 (got %08X)", nMessage);
	nMessage = CCMessage(0, 72, 127);
	CHECK(Map.Translate(TSynth::CZ101, nMessage) && nMessage == CCMessage(0, 1, 127), "CZ-101 fader 3 -> CC 1 (got %08X)", nMessage);
	nMessage = CCMessage(0, 73, 64);
	CHECK(!Map.Translate(TSynth::CZ101, nMessage), "CZ-101 fader 4 is dropped");
	// GZ-70SP: knob 2 -> CC 10 (pan), knob 5 nepřiřazený, táhlo 9 -> hlasitost bicích (kanál 10)
	nMessage = CCMessage(0, 21, 20);
	CHECK(Map.Translate(TSynth::GZ70SP, nMessage) && nMessage == CCMessage(0, 10, 20), "GZ-70SP knob 2 -> CC 10 (got %08X)", nMessage);
	nMessage = CCMessage(0, 24, 64);
	CHECK(!Map.Translate(TSynth::GZ70SP, nMessage), "GZ-70SP knob 5 is dropped");
	nMessage = CCMessage(0, 78, 100);
	CHECK(Map.Translate(TSynth::GZ70SP, nMessage) && nMessage == CCMessage(9, 7, 100), "GZ-70SP fader 9 -> drums volume (got %08X)", nMessage);
	// XG: knob 3 -> CC 91 (dozvuk), knob 8 -> CC 72 (uvolnění), táhlo 1 -> hlasitost kanálu 1
	nMessage = CCMessage(0, 22, 40);
	CHECK(Map.Translate(TSynth::XG, nMessage) && nMessage == CCMessage(0, 91, 40), "XG knob 3 -> CC 91 (got %08X)", nMessage);
	nMessage = CCMessage(0, 27, 90);
	CHECK(Map.Translate(TSynth::XG, nMessage) && nMessage == CCMessage(0, 72, 90), "XG knob 8 -> CC 72 (got %08X)", nMessage);
	nMessage = CCMessage(0, 70, 100);
	CHECK(Map.Translate(TSynth::XG, nMessage) && nMessage == CCMessage(0, 7, 100), "XG fader 1 -> channel 1 volume (got %08X)", nMessage);
	// TG100: knob 4 -> CC 64 (sustain), knob 5 -> CC 91 (dozvuk), knob 6 nepřiřazený,
	// táhlo 9 -> hlasitost bicích (kanál 10)
	nMessage = CCMessage(0, 23, 127);
	CHECK(Map.Translate(TSynth::TG100, nMessage) && nMessage == CCMessage(0, 64, 127), "TG100 knob 4 -> CC 64 (got %08X)", nMessage);
	nMessage = CCMessage(0, 24, 40);
	CHECK(Map.Translate(TSynth::TG100, nMessage) && nMessage == CCMessage(0, 91, 40), "TG100 knob 5 -> CC 91 (got %08X)", nMessage);
	nMessage = CCMessage(0, 25, 64);
	CHECK(!Map.Translate(TSynth::TG100, nMessage), "TG100 knob 6 is dropped");
	nMessage = CCMessage(0, 78, 100);
	CHECK(Map.Translate(TSynth::TG100, nMessage) && nMessage == CCMessage(9, 7, 100), "TG100 fader 9 -> drums volume (got %08X)", nMessage);

	// Pd: knoby a táhla 1-8 projdou beze změny (patch je čte přes [ctlin]), táhlo 9 -> CC 7
	nMessage = CCMessage(2, 20, 64);
	CHECK(Map.Translate(TSynth::Pd, nMessage) && nMessage == CCMessage(2, 20, 64), "Pd knob 1 -> CC 20 (got %08X)", nMessage);
	nMessage = CCMessage(0, 27, 5);
	CHECK(Map.Translate(TSynth::Pd, nMessage) && nMessage == CCMessage(0, 27, 5), "Pd knob 8 -> CC 27 (got %08X)", nMessage);
	nMessage = CCMessage(0, 77, 99);
	CHECK(Map.Translate(TSynth::Pd, nMessage) && nMessage == CCMessage(0, 77, 99), "Pd fader 8 -> CC 77 (got %08X)", nMessage);
	nMessage = CCMessage(0, 78, 100);
	CHECK(Map.Translate(TSynth::Pd, nMessage) && nMessage == CCMessage(0, 7, 100), "Pd fader 9 -> CC 7 (got %08X)", nMessage);

	// Combo: knob 1 -> rychlost vibrata (CC 76), knob 5 -> rychlost Leslie (CC 1),
	// táhla 1-8 -> rejstříky (CC 102-109), táhlo 9 -> expression (CC 11)
	nMessage = CCMessage(0, 20, 64);
	CHECK(Map.Translate(TSynth::Combo, nMessage) && nMessage == CCMessage(0, 76, 64), "Combo knob 1 -> CC 76 (got %08X)", nMessage);
	nMessage = CCMessage(0, 24, 127);
	CHECK(Map.Translate(TSynth::Combo, nMessage) && nMessage == CCMessage(0, 1, 127), "Combo knob 5 -> CC 1 (got %08X)", nMessage);
	nMessage = CCMessage(0, 70, 100);
	CHECK(Map.Translate(TSynth::Combo, nMessage) && nMessage == CCMessage(0, 102, 100), "Combo fader 1 -> CC 102 (got %08X)", nMessage);
	nMessage = CCMessage(0, 77, 30);
	CHECK(Map.Translate(TSynth::Combo, nMessage) && nMessage == CCMessage(0, 109, 30), "Combo fader 8 -> CC 109 (got %08X)", nMessage);
	nMessage = CCMessage(0, 78, 90);
	CHECK(Map.Translate(TSynth::Combo, nMessage) && nMessage == CCMessage(0, 11, 90), "Combo fader 9 -> CC 11 (got %08X)", nMessage);

	// Home Keys: knob 1 -> modulace (CC 1), knob 4 -> sustain (CC 64), fader 2 -> hlasitost kanálu 2,
	// fader 9 -> CC 7 na příchozím kanálu
	nMessage = CCMessage(0, 20, 64);
	CHECK(Map.Translate(TSynth::HomeKeys, nMessage) && nMessage == CCMessage(0, 1, 64), "Home Keys knob 1 -> CC 1 (got %08X)", nMessage);
	nMessage = CCMessage(0, 23, 127);
	CHECK(Map.Translate(TSynth::HomeKeys, nMessage) && nMessage == CCMessage(0, 64, 127), "Home Keys knob 4 -> CC 64 (got %08X)", nMessage);
	nMessage = CCMessage(0, 71, 90);
	CHECK(Map.Translate(TSynth::HomeKeys, nMessage) && nMessage == CCMessage(1, 7, 90), "Home Keys fader 2 -> ch2 volume (got %08X)", nMessage);
	nMessage = CCMessage(0, 78, 100);
	CHECK(Map.Translate(TSynth::HomeKeys, nMessage) && nMessage == CCMessage(0, 7, 100), "Home Keys fader 9 -> CC 7 (got %08X)", nMessage);
	// Ensoniq: knob 2 -> CC 2 (breath), knob 4 -> CC 64 (sustain), knob 5 a táhlo 1
	// nepřiřazené, táhlo 9 -> hlasitost (CC 7)
	nMessage = CCMessage(0, 21, 80);
	CHECK(Map.Translate(TSynth::Ensoniq, nMessage) && nMessage == CCMessage(0, 2, 80), "Ensoniq knob 2 -> CC 2 (got %08X)", nMessage);
	nMessage = CCMessage(0, 23, 127);
	CHECK(Map.Translate(TSynth::Ensoniq, nMessage) && nMessage == CCMessage(0, 64, 127), "Ensoniq knob 4 -> CC 64 (got %08X)", nMessage);
	nMessage = CCMessage(0, 24, 64);
	CHECK(!Map.Translate(TSynth::Ensoniq, nMessage), "Ensoniq knob 5 is dropped");
	nMessage = CCMessage(0, 70, 64);
	CHECK(!Map.Translate(TSynth::Ensoniq, nMessage), "Ensoniq fader 1 is dropped");
	nMessage = CCMessage(0, 78, 100);
	CHECK(Map.Translate(TSynth::Ensoniq, nMessage) && nMessage == CCMessage(0, 7, 100), "Ensoniq fader 9 -> CC 7 (got %08X)", nMessage);

	// SC-88: knob 3 -> dozvuk (CC 91), knob 5 -> cutoff (CC 74, obal ho převede na NRPN),
	// fader 1 -> hlasitost kanálu 1, fader 9 -> CC 7 na příchozím kanálu
	nMessage = CCMessage(2, 22, 70);
	CHECK(Map.Translate(TSynth::SC88, nMessage) && nMessage == CCMessage(2, 91, 70), "SC-88 knob 3 -> CC 91 (got %08X)", nMessage);
	nMessage = CCMessage(0, 24, 30);
	CHECK(Map.Translate(TSynth::SC88, nMessage) && nMessage == CCMessage(0, 74, 30), "SC-88 knob 5 -> CC 74 (got %08X)", nMessage);
	nMessage = CCMessage(5, 70, 80);
	CHECK(Map.Translate(TSynth::SC88, nMessage) && nMessage == CCMessage(0, 7, 80), "SC-88 fader 1 -> ch1 volume (got %08X)", nMessage);
	nMessage = CCMessage(3, 78, 100);
	CHECK(Map.Translate(TSynth::SC88, nMessage) && nMessage == CCMessage(3, 7, 100), "SC-88 fader 9 -> CC 7 (got %08X)", nMessage);
	// Csound: knoby a táhla F1-F8 beze změny (kanály k1-k8, f1-f8), táhlo 9 -> CC 7
	nMessage = CCMessage(0, 20, 33);
	CHECK(Map.Translate(TSynth::Csound, nMessage) && nMessage == CCMessage(0, 20, 33), "Csound knob 1 -> CC 20 (got %08X)", nMessage);
	nMessage = CCMessage(0, 27, 99);
	CHECK(Map.Translate(TSynth::Csound, nMessage) && nMessage == CCMessage(0, 27, 99), "Csound knob 8 -> CC 27 (got %08X)", nMessage);
	nMessage = CCMessage(0, 77, 64);
	CHECK(Map.Translate(TSynth::Csound, nMessage) && nMessage == CCMessage(0, 77, 64), "Csound fader 8 -> CC 77 (got %08X)", nMessage);
	nMessage = CCMessage(0, 78, 110);
	CHECK(Map.Translate(TSynth::Csound, nMessage) && nMessage == CCMessage(0, 7, 110), "Csound fader 9 -> CC 7 (got %08X)", nMessage);

	// AWE32: knob 3 -> CC 91 (reverb), knob 4 -> CC 93 (chorus), táhlo 9 -> hlasitost bicích
	nMessage = CCMessage(0, 22, 80);
	CHECK(Map.Translate(TSynth::AWE32, nMessage) && nMessage == CCMessage(0, 91, 80), "AWE32 knob 3 -> CC 91 (got %08X)", nMessage);
	nMessage = CCMessage(0, 23, 50);
	CHECK(Map.Translate(TSynth::AWE32, nMessage) && nMessage == CCMessage(0, 93, 50), "AWE32 knob 4 -> CC 93 (got %08X)", nMessage);
	nMessage = CCMessage(0, 78, 90);
	CHECK(Map.Translate(TSynth::AWE32, nMessage) && nMessage == CCMessage(9, 7, 90), "AWE32 fader 9 -> drums volume (got %08X)", nMessage);

	// GUS: knob 1 -> CC 1 (modulace = vibrato), knob 4 -> CC 7, táhlo 1 -> hlasitost kanálu 1
	nMessage = CCMessage(0, 20, 64);
	CHECK(Map.Translate(TSynth::GUS, nMessage) && nMessage == CCMessage(0, 1, 64), "GUS knob 1 -> CC 1 (got %08X)", nMessage);
	nMessage = CCMessage(0, 23, 100);
	CHECK(Map.Translate(TSynth::GUS, nMessage) && nMessage == CCMessage(0, 7, 100), "GUS knob 4 -> CC 7 (got %08X)", nMessage);
	nMessage = CCMessage(0, 70, 90);
	CHECK(Map.Translate(TSynth::GUS, nMessage) && nMessage == CCMessage(0, 7, 90), "GUS fader 1 -> ch1 volume (got %08X)", nMessage);

	// Paula: knob 1 -> CC 80 (filtr LED), knob 2 -> CC 10 (strana kanálů), táhlo 9 -> hlasitost bicích
	nMessage = CCMessage(0, 20, 127);
	CHECK(Map.Translate(TSynth::Paula, nMessage) && nMessage == CCMessage(0, 80, 127), "Paula knob 1 -> CC 80 (got %08X)", nMessage);
	nMessage = CCMessage(0, 21, 0);
	CHECK(Map.Translate(TSynth::Paula, nMessage) && nMessage == CCMessage(0, 10, 0), "Paula knob 2 -> CC 10 (got %08X)", nMessage);
	nMessage = CCMessage(0, 78, 90);
	CHECK(Map.Translate(TSynth::Paula, nMessage) && nMessage == CCMessage(9, 7, 90), "Paula fader 9 -> drums volume (got %08X)", nMessage);

	// LinnDrum: knob 1 -> CC 102 (ladění snare), knob 8 -> CC 109 (ladění mux hlasů), táhlo 1 -> CC 110
	// (hlasitost bass), táhlo 9 -> CC 118 (master); kanál zůstává
	nMessage = CCMessage(9, 20, 64);
	CHECK(Map.Translate(TSynth::LinnDrum, nMessage) && nMessage == CCMessage(9, 102, 64), "LinnDrum knob 1 -> CC 102 (got %08X)", nMessage);
	nMessage = CCMessage(0, 27, 10);
	CHECK(Map.Translate(TSynth::LinnDrum, nMessage) && nMessage == CCMessage(0, 109, 10), "LinnDrum knob 8 -> CC 109 (got %08X)", nMessage);
	nMessage = CCMessage(0, 70, 90);
	CHECK(Map.Translate(TSynth::LinnDrum, nMessage) && nMessage == CCMessage(0, 110, 90), "LinnDrum fader 1 -> CC 110 (got %08X)", nMessage);
	nMessage = CCMessage(0, 78, 100);
	CHECK(Map.Translate(TSynth::LinnDrum, nMessage) && nMessage == CCMessage(0, 118, 100), "LinnDrum fader 9 -> CC 118 (got %08X)", nMessage);

	// DMX: knob 1 -> CC 102 (ladění basu), knob 8 -> CC 109 (ladění perkuse 2), táhlo 1 -> CC 110
	// (hlasitost basu), táhlo 9 -> CC 118 (master); kanál zůstává
	nMessage = CCMessage(9, 20, 64);
	CHECK(Map.Translate(TSynth::DMX, nMessage) && nMessage == CCMessage(9, 102, 64), "DMX knob 1 -> CC 102 (got %08X)", nMessage);
	nMessage = CCMessage(0, 27, 10);
	CHECK(Map.Translate(TSynth::DMX, nMessage) && nMessage == CCMessage(0, 109, 10), "DMX knob 8 -> CC 109 (got %08X)", nMessage);
	nMessage = CCMessage(0, 70, 90);
	CHECK(Map.Translate(TSynth::DMX, nMessage) && nMessage == CCMessage(0, 110, 90), "DMX fader 1 -> CC 110 (got %08X)", nMessage);
	nMessage = CCMessage(0, 78, 100);
	CHECK(Map.Translate(TSynth::DMX, nMessage) && nMessage == CCMessage(0, 118, 100), "DMX fader 9 -> CC 118 (got %08X)", nMessage);

	// Pico D-50: knob 1 -> CC 74 (cutoff), knob 3 -> CC 8 (balance), táhlo 3 -> CC 1 (modulace)
	nMessage = CCMessage(0, 20, 30);
	CHECK(Map.Translate(TSynth::Pico, nMessage, static_cast<int>(TPicoInstrument::D50)) && nMessage == CCMessage(0, 74, 30), "D-50 knob 1 -> CC 74 (got %08X)", nMessage);
	nMessage = CCMessage(0, 22, 100);
	CHECK(Map.Translate(TSynth::Pico, nMessage, static_cast<int>(TPicoInstrument::D50)) && nMessage == CCMessage(0, 8, 100), "D-50 knob 3 -> CC 8 (got %08X)", nMessage);
	nMessage = CCMessage(0, 72, 64);
	CHECK(Map.Translate(TSynth::Pico, nMessage, static_cast<int>(TPicoInstrument::D50)) && nMessage == CCMessage(0, 1, 64), "D-50 fader 3 -> CC 1 (got %08X)", nMessage);

	// Pico bez profilu nástroje: knob 1 -> CC 74, táhlo 2 -> CC 11; Solina má táhlo 1 -> CC 102
	nMessage = CCMessage(0, 71, 80);
	CHECK(Map.Translate(TSynth::Pico, nMessage) && nMessage == CCMessage(0, 11, 80), "Pico fader 2 -> CC 11 (got %08X)", nMessage);
	nMessage = CCMessage(0, 70, 80);
	CHECK(Map.Translate(TSynth::Pico, nMessage, static_cast<int>(TPicoInstrument::Solina)) && nMessage == CCMessage(0, 102, 80),
	      "Pico Solina fader 1 -> CC 102 (got %08X)", nMessage);

	// Physical: Elements / Rings (varianta 0 / 1) mají profil enginu (knob 1 -> CC 71),
	// Warps (2): knob 1 -> CC 102 (algoritmus), knob 8 -> CC 72 (doznění), táhlo 3 -> CC 108;
	// Tides (3): knob 5 -> CC 106 (režim výstupů), táhlo 4 -> CC 111 (oktáva), táhlo 7 volné
	CHECK(CControllerMap::GetProfile(TSynth::Physical, 0) == CControllerMap::GetProfile(TSynth::Physical), "Physical Elements profile");
	CHECK(CControllerMap::GetProfile(TSynth::Physical, 1) == CControllerMap::GetProfile(TSynth::Physical), "Physical Rings profile");
	nMessage = CCMessage(0, 20, 40);
	CHECK(Map.Translate(TSynth::Physical, nMessage, 1) && nMessage == CCMessage(0, 71, 40), "Rings knob 1 -> CC 71 (got %08X)", nMessage);
	nMessage = CCMessage(0, 20, 40);
	CHECK(Map.Translate(TSynth::Physical, nMessage, 2) && nMessage == CCMessage(0, 102, 40), "Warps knob 1 -> CC 102 (got %08X)", nMessage);
	nMessage = CCMessage(0, 27, 90);
	CHECK(Map.Translate(TSynth::Physical, nMessage, 2) && nMessage == CCMessage(0, 72, 90), "Warps knob 8 -> CC 72 (got %08X)", nMessage);
	nMessage = CCMessage(0, 72, 64);
	CHECK(Map.Translate(TSynth::Physical, nMessage, 2) && nMessage == CCMessage(0, 108, 64), "Warps fader 3 -> CC 108 (got %08X)", nMessage);
	nMessage = CCMessage(0, 24, 100);
	CHECK(Map.Translate(TSynth::Physical, nMessage, 3) && nMessage == CCMessage(0, 106, 100), "Tides knob 5 -> CC 106 (got %08X)", nMessage);
	nMessage = CCMessage(0, 73, 64);
	CHECK(Map.Translate(TSynth::Physical, nMessage, 3) && nMessage == CCMessage(0, 111, 64), "Tides fader 4 -> CC 111 (got %08X)", nMessage);
	nMessage = CCMessage(0, 76, 64);
	CHECK(!Map.Translate(TSynth::Physical, nMessage, 3), "Tides fader 7 is free");
	{
		const char* const PhysicalModuleNames[] = {"Phys Warps", "Phys Tides"};
		for (int nModule = 2; nModule <= 3; ++nModule)
		{
			const CControllerMap::TProfile* pProfile = CControllerMap::GetProfile(TSynth::Physical, nModule);
			CHECK(pProfile && pProfile->nVariant == nModule, "Physical module %d has no profile", nModule);
			if (!pProfile)
				continue;
			printf("%-11s knobs:", PhysicalModuleNames[nModule - 2]);
			for (const auto& Target : pProfile->Knobs)
				printf(" %s;", Target.pName ? Target.pName : "-");
			printf("\n            faders:");
			for (const auto& Target : pProfile->Faders)
				printf(" %s;", Target.pName ? Target.pName : "-");
			printf("\n");
		}
	}

	// TR707 a RZ1: knob 1 -> CC 102 (ladění basu), knob 8 -> CC 109, táhlo 1 -> CC 110
	// (hlasitost basu), táhlo 9 -> CC 118 (master); kanál zůstává
	const TSynth DrumEngines[] = {TSynth::TR707, TSynth::RZ1};
	for (TSynth Drum : DrumEngines)
	{
		nMessage = CCMessage(9, 20, 64);
		CHECK(Map.Translate(Drum, nMessage) && nMessage == CCMessage(9, 102, 64), "%u knob 1 -> CC 102 (got %08X)", static_cast<unsigned>(Drum), nMessage);
		nMessage = CCMessage(0, 27, 10);
		CHECK(Map.Translate(Drum, nMessage) && nMessage == CCMessage(0, 109, 10), "%u knob 8 -> CC 109 (got %08X)", static_cast<unsigned>(Drum), nMessage);
		nMessage = CCMessage(0, 70, 90);
		CHECK(Map.Translate(Drum, nMessage) && nMessage == CCMessage(0, 110, 90), "%u fader 1 -> CC 110 (got %08X)", static_cast<unsigned>(Drum), nMessage);
		nMessage = CCMessage(0, 78, 100);
		CHECK(Map.Translate(Drum, nMessage) && nMessage == CCMessage(0, 118, 100), "%u fader 9 -> CC 118 (got %08X)", static_cast<unsigned>(Drum), nMessage);
	}

	// MKS-20: knob 1 -> CC 102 (zvuk), knob 6 -> CC 74 (jas), táhlo 1 -> CC 7, táhlo 9 nepřiřazeno
	nMessage = CCMessage(0, 20, 64);
	CHECK(Map.Translate(TSynth::MKS20, nMessage) && nMessage == CCMessage(0, 102, 64), "MKS-20 knob 1 -> CC 102 (got %08X)", nMessage);
	nMessage = CCMessage(0, 25, 90);
	CHECK(Map.Translate(TSynth::MKS20, nMessage) && nMessage == CCMessage(0, 74, 90), "MKS-20 knob 6 -> CC 74 (got %08X)", nMessage);
	nMessage = CCMessage(0, 70, 100);
	CHECK(Map.Translate(TSynth::MKS20, nMessage) && nMessage == CCMessage(0, 7, 100), "MKS-20 fader 1 -> CC 7 (got %08X)", nMessage);
	nMessage = CCMessage(0, 78, 20);
	CHECK(!Map.Translate(TSynth::MKS20, nMessage), "MKS-20 fader 9 must be dropped");

	// MIDIverb: knob 1 -> CC 91 (mix), knob 2 -> CC 106 (program), táhlo 2 -> CC 11
	nMessage = CCMessage(0, 20, 64);
	CHECK(Map.Translate(TSynth::MIDIverb, nMessage) && nMessage == CCMessage(0, 91, 64), "MIDIverb knob 1 -> CC 91 (got %08X)", nMessage);
	nMessage = CCMessage(2, 21, 10);
	CHECK(Map.Translate(TSynth::MIDIverb, nMessage) && nMessage == CCMessage(2, 106, 10), "MIDIverb knob 2 -> CC 106 (got %08X)", nMessage);
	nMessage = CCMessage(0, 71, 100);
	CHECK(Map.Translate(TSynth::MIDIverb, nMessage) && nMessage == CCMessage(0, 11, 100), "MIDIverb fader 2 -> CC 11 (got %08X)", nMessage);

	// Prophet-5: knob 1 -> CC 74 (cutoff), knob 7 -> CC 77 (poly-mod), táhlo 3 -> CC 1, táhlo 7 nic
	nMessage = CCMessage(0, 20, 90);
	CHECK(Map.Translate(TSynth::Prophet5, nMessage) && nMessage == CCMessage(0, 74, 90), "Prophet-5 knob 1 -> CC 74 (got %08X)", nMessage);
	nMessage = CCMessage(3, 26, 40);
	CHECK(Map.Translate(TSynth::Prophet5, nMessage) && nMessage == CCMessage(3, 77, 40), "Prophet-5 knob 7 -> CC 77 (got %08X)", nMessage);
	nMessage = CCMessage(0, 72, 127);
	CHECK(Map.Translate(TSynth::Prophet5, nMessage) && nMessage == CCMessage(0, 1, 127), "Prophet-5 fader 3 -> CC 1 (got %08X)", nMessage);
	nMessage = CCMessage(0, 76, 20);
	CHECK(!Map.Translate(TSynth::Prophet5, nMessage), "Prophet-5 fader 7 must be dropped");

	// Geonkick: knob 1 -> CC 102 (ladění), knob 8 -> CC 109 (výběr), táhlo 1 -> CC 110, táhlo 9 -> CC 118
	nMessage = CCMessage(0, 20, 70);
	CHECK(Map.Translate(TSynth::Geonkick, nMessage) && nMessage == CCMessage(0, 102, 70), "Geonkick knob 1 -> CC 102 (got %08X)", nMessage);
	nMessage = CCMessage(9, 27, 5);
	CHECK(Map.Translate(TSynth::Geonkick, nMessage) && nMessage == CCMessage(9, 109, 5), "Geonkick knob 8 -> CC 109 (got %08X)", nMessage);
	nMessage = CCMessage(0, 70, 100);
	CHECK(Map.Translate(TSynth::Geonkick, nMessage) && nMessage == CCMessage(0, 110, 100), "Geonkick fader 1 -> CC 110 (got %08X)", nMessage);
	nMessage = CCMessage(0, 78, 127);
	CHECK(Map.Translate(TSynth::Geonkick, nMessage) && nMessage == CCMessage(0, 118, 127), "Geonkick fader 9 -> CC 118 (got %08X)", nMessage);

	// ADPCM: knob 2 -> CC 76 (takt čipu), knob 8 -> CC 104 (fráze Pitched), táhlo 2 -> CC 11, táhlo 3 nic
	nMessage = CCMessage(0, 21, 64);
	CHECK(Map.Translate(TSynth::Adpcm, nMessage) && nMessage == CCMessage(0, 76, 64), "ADPCM knob 2 -> CC 76 (got %08X)", nMessage);
	nMessage = CCMessage(9, 27, 5);
	CHECK(Map.Translate(TSynth::Adpcm, nMessage) && nMessage == CCMessage(9, 104, 5), "ADPCM knob 8 -> CC 104 (got %08X)", nMessage);
	nMessage = CCMessage(0, 71, 100);
	CHECK(Map.Translate(TSynth::Adpcm, nMessage) && nMessage == CCMessage(0, 11, 100), "ADPCM fader 2 -> CC 11 (got %08X)", nMessage);
	nMessage = CCMessage(0, 72, 20);
	CHECK(!Map.Translate(TSynth::Adpcm, nMessage), "ADPCM fader 3 must be dropped");

	// Demoscene (Slaughter): knob 1 -> CC 102 (cutoff), táhlo 4 -> CC 76 (LFO rate), táhlo 5 -> CC 5, táhlo 6 nic
	nMessage = CCMessage(0, 20, 64);
	CHECK(Map.Translate(TSynth::Demoscene, nMessage, CDemosceneCore::Slaughter) && nMessage == CCMessage(0, 102, 64), "Demoscene knob 1 -> CC 102 (got %08X)", nMessage);
	nMessage = CCMessage(0, 73, 30);
	CHECK(Map.Translate(TSynth::Demoscene, nMessage, CDemosceneCore::Slaughter) && nMessage == CCMessage(0, 76, 30), "Demoscene fader 4 -> CC 76 (got %08X)", nMessage);
	nMessage = CCMessage(0, 74, 90);
	CHECK(Map.Translate(TSynth::Demoscene, nMessage, CDemosceneCore::Tunefish) && nMessage == CCMessage(0, 5, 90), "Demoscene fader 5 -> CC 5 (got %08X)", nMessage);
	nMessage = CCMessage(0, 75, 20);
	CHECK(!Map.Translate(TSynth::Demoscene, nMessage, CDemosceneCore::Falcon), "Demoscene fader 6 must be dropped");

	// Speech: knob 1 -> CC 5 (glide), knob 6 -> CC 102 (zpěv / věta), táhlo 1 -> CC 7, táhlo 3 nic
	nMessage = CCMessage(0, 20, 30);
	CHECK(Map.Translate(TSynth::Speech, nMessage) && nMessage == CCMessage(0, 5, 30), "Speech knob 1 -> CC 5 (got %08X)", nMessage);
	nMessage = CCMessage(0, 25, 127);
	CHECK(Map.Translate(TSynth::Speech, nMessage) && nMessage == CCMessage(0, 102, 127), "Speech knob 6 -> CC 102 (got %08X)", nMessage);
	nMessage = CCMessage(0, 70, 90);
	CHECK(Map.Translate(TSynth::Speech, nMessage) && nMessage == CCMessage(0, 7, 90), "Speech fader 1 -> CC 7 (got %08X)", nMessage);

	// SNES: knob 1 -> CC 91 (echo), knob 4 -> CC 82 (filtr FIR), táhlo 9 -> hlasitost bicích
	nMessage = CCMessage(0, 20, 100);
	CHECK(Map.Translate(TSynth::SNES, nMessage) && nMessage == CCMessage(0, 91, 100), "SNES knob 1 -> CC 91 (got %08X)", nMessage);
	nMessage = CCMessage(0, 23, 64);
	CHECK(Map.Translate(TSynth::SNES, nMessage) && nMessage == CCMessage(0, 82, 64), "SNES knob 4 -> CC 82 (got %08X)", nMessage);
	nMessage = CCMessage(0, 78, 90);
	CHECK(Map.Translate(TSynth::SNES, nMessage) && nMessage == CCMessage(9, 7, 90), "SNES fader 9 -> drums volume (got %08X)", nMessage);

	// Pico M1: knob 1 -> CC 74 (cutoff), knob 7 -> CC 65 (rotary), táhlo 1 -> CC 7
	nMessage = CCMessage(0, 20, 100);
	CHECK(Map.Translate(TSynth::Pico, nMessage, static_cast<int>(TPicoInstrument::M1)) && nMessage == CCMessage(0, 74, 100), "M1 knob 1 -> CC 74 (got %08X)", nMessage);
	nMessage = CCMessage(0, 26, 127);
	CHECK(Map.Translate(TSynth::Pico, nMessage, static_cast<int>(TPicoInstrument::M1)) && nMessage == CCMessage(0, 65, 127), "M1 knob 7 -> CC 65 (got %08X)", nMessage);
	nMessage = CCMessage(0, 70, 90);
	CHECK(Map.Translate(TSynth::Pico, nMessage, static_cast<int>(TPicoInstrument::M1)) && nMessage == CCMessage(0, 7, 90), "M1 fader 1 -> CC 7 (got %08X)", nMessage);

	// Pico Solina: knob 1 -> CC 73 (crescendo), knob 3 -> CC 93 (ensemble), táhlo 1 -> CC 102
	// (Contrabass), táhlo 6 -> CC 107 (Horn), táhlo 9 -> CC 7
	nMessage = CCMessage(0, 20, 100);
	CHECK(Map.Translate(TSynth::Pico, nMessage, static_cast<int>(TPicoInstrument::Solina)) && nMessage == CCMessage(0, 73, 100), "Solina knob 1 -> CC 73 (got %08X)", nMessage);
	nMessage = CCMessage(0, 22, 0);
	CHECK(Map.Translate(TSynth::Pico, nMessage, static_cast<int>(TPicoInstrument::Solina)) && nMessage == CCMessage(0, 93, 0), "Solina knob 3 -> CC 93 (got %08X)", nMessage);
	nMessage = CCMessage(0, 70, 127);
	CHECK(Map.Translate(TSynth::Pico, nMessage, static_cast<int>(TPicoInstrument::Solina)) && nMessage == CCMessage(0, 102, 127), "Solina fader 1 -> CC 102 (got %08X)", nMessage);
	nMessage = CCMessage(0, 75, 64);
	CHECK(Map.Translate(TSynth::Pico, nMessage, static_cast<int>(TPicoInstrument::Solina)) && nMessage == CCMessage(0, 107, 64), "Solina fader 6 -> CC 107 (got %08X)", nMessage);
	nMessage = CCMessage(0, 78, 90);
	CHECK(Map.Translate(TSynth::Pico, nMessage, static_cast<int>(TPicoInstrument::Solina)) && nMessage == CCMessage(0, 7, 90), "Solina fader 9 -> CC 7 (got %08X)", nMessage);

	// Pico Prophet VS: knob 1/2 -> CC 16/17 (joystick X/Y), knob 8 -> CC 18 (čas obálky mixu),
	// táhlo 1 -> CC 7, táhlo 2 -> CC 1 (mod wheel), táhlo 5 -> CC 5 (glide), táhlo 6 volné
	const int VS = static_cast<int>(TPicoInstrument::ProphetVS);
	nMessage = CCMessage(0, 20, 30);
	CHECK(Map.Translate(TSynth::Pico, nMessage, VS) && nMessage == CCMessage(0, 16, 30), "VS knob 1 -> CC 16 (got %08X)", nMessage);
	nMessage = CCMessage(0, 21, 100);
	CHECK(Map.Translate(TSynth::Pico, nMessage, VS) && nMessage == CCMessage(0, 17, 100), "VS knob 2 -> CC 17 (got %08X)", nMessage);
	nMessage = CCMessage(0, 27, 64);
	CHECK(Map.Translate(TSynth::Pico, nMessage, VS) && nMessage == CCMessage(0, 18, 64), "VS knob 8 -> CC 18 (got %08X)", nMessage);
	nMessage = CCMessage(0, 70, 90);
	CHECK(Map.Translate(TSynth::Pico, nMessage, VS) && nMessage == CCMessage(0, 7, 90), "VS fader 1 -> CC 7 (got %08X)", nMessage);
	nMessage = CCMessage(0, 71, 90);
	CHECK(Map.Translate(TSynth::Pico, nMessage, VS) && nMessage == CCMessage(0, 1, 90), "VS fader 2 -> CC 1 (got %08X)", nMessage);
	nMessage = CCMessage(0, 74, 90);
	CHECK(Map.Translate(TSynth::Pico, nMessage, VS) && nMessage == CCMessage(0, 5, 90), "VS fader 5 -> CC 5 (got %08X)", nMessage);
	nMessage = CCMessage(0, 75, 90);
	CHECK(!Map.Translate(TSynth::Pico, nMessage, VS), "VS fader 6 is free");

	// Pico JV-880: knob 1 -> CC 74 (cutoff), knob 4 -> CC 75 (pokles TVA), knob 6 -> CC 91
	// (dozvuk), knob 8 -> CC 5 (portamento), táhlo 2 -> CC 11, táhlo 3 -> CC 1, táhlo 4 volné
	const int JV = static_cast<int>(TPicoInstrument::JV880);
	nMessage = CCMessage(0, 20, 30);
	CHECK(Map.Translate(TSynth::Pico, nMessage, JV) && nMessage == CCMessage(0, 74, 30), "JV knob 1 -> CC 74 (got %08X)", nMessage);
	nMessage = CCMessage(0, 23, 40);
	CHECK(Map.Translate(TSynth::Pico, nMessage, JV) && nMessage == CCMessage(0, 75, 40), "JV knob 4 -> CC 75 (got %08X)", nMessage);
	nMessage = CCMessage(0, 25, 100);
	CHECK(Map.Translate(TSynth::Pico, nMessage, JV) && nMessage == CCMessage(0, 91, 100), "JV knob 6 -> CC 91 (got %08X)", nMessage);
	nMessage = CCMessage(0, 27, 64);
	CHECK(Map.Translate(TSynth::Pico, nMessage, JV) && nMessage == CCMessage(0, 5, 64), "JV knob 8 -> CC 5 (got %08X)", nMessage);
	nMessage = CCMessage(0, 71, 90);
	CHECK(Map.Translate(TSynth::Pico, nMessage, JV) && nMessage == CCMessage(0, 11, 90), "JV fader 2 -> CC 11 (got %08X)", nMessage);
	nMessage = CCMessage(0, 72, 90);
	CHECK(Map.Translate(TSynth::Pico, nMessage, JV) && nMessage == CCMessage(0, 1, 90), "JV fader 3 -> CC 1 (got %08X)", nMessage);
	nMessage = CCMessage(0, 73, 90);
	CHECK(!Map.Translate(TSynth::Pico, nMessage, JV), "JV fader 4 is free");

	// Pico Juno-60: knob 1 -> CC 74 (cutoff), knob 3 -> CC 31 (VCF env), knob 8 -> CC 93
	// (chorus), táhlo 1 -> CC 3 (LFO rate), táhlo 8 -> CC 30 (HPF), táhlo 9 -> CC 7
	const int J6 = static_cast<int>(TPicoInstrument::Juno60);
	nMessage = CCMessage(0, 20, 30);
	CHECK(Map.Translate(TSynth::Pico, nMessage, J6) && nMessage == CCMessage(0, 74, 30), "Juno knob 1 -> CC 74 (got %08X)", nMessage);
	nMessage = CCMessage(0, 22, 40);
	CHECK(Map.Translate(TSynth::Pico, nMessage, J6) && nMessage == CCMessage(0, 31, 40), "Juno knob 3 -> CC 31 (got %08X)", nMessage);
	nMessage = CCMessage(0, 27, 100);
	CHECK(Map.Translate(TSynth::Pico, nMessage, J6) && nMessage == CCMessage(0, 93, 100), "Juno knob 8 -> CC 93 (got %08X)", nMessage);
	nMessage = CCMessage(0, 70, 50);
	CHECK(Map.Translate(TSynth::Pico, nMessage, J6) && nMessage == CCMessage(0, 3, 50), "Juno fader 1 -> CC 3 (got %08X)", nMessage);
	nMessage = CCMessage(0, 77, 60);
	CHECK(Map.Translate(TSynth::Pico, nMessage, J6) && nMessage == CCMessage(0, 30, 60), "Juno fader 8 -> CC 30 (got %08X)", nMessage);
	nMessage = CCMessage(0, 78, 90);
	CHECK(Map.Translate(TSynth::Pico, nMessage, J6) && nMessage == CCMessage(0, 7, 90), "Juno fader 9 -> CC 7 (got %08X)", nMessage);

	// Pico reface DX: knob 1 -> CC 85 (úroveň OP1), knob 4 -> CC 114 (OP4), knob 5 -> CC 12
	// (zpětná vazba OP1 ±), knob 8 -> CC 15, táhlo 4 -> CC 80 (algoritmus), táhlo 6 -> CC 16
	// (ladění OP1), táhlo 9 -> CC 19
	const int DX = static_cast<int>(TPicoInstrument::RefaceDX);
	nMessage = CCMessage(0, 20, 30);
	CHECK(Map.Translate(TSynth::Pico, nMessage, DX) && nMessage == CCMessage(0, 85, 30), "DX knob 1 -> CC 85 (got %08X)", nMessage);
	nMessage = CCMessage(0, 23, 40);
	CHECK(Map.Translate(TSynth::Pico, nMessage, DX) && nMessage == CCMessage(0, 114, 40), "DX knob 4 -> CC 114 (got %08X)", nMessage);
	nMessage = CCMessage(0, 24, 100);
	CHECK(Map.Translate(TSynth::Pico, nMessage, DX) && nMessage == CCMessage(0, 12, 100), "DX knob 5 -> CC 12 (got %08X)", nMessage);
	nMessage = CCMessage(0, 27, 10);
	CHECK(Map.Translate(TSynth::Pico, nMessage, DX) && nMessage == CCMessage(0, 15, 10), "DX knob 8 -> CC 15 (got %08X)", nMessage);
	nMessage = CCMessage(0, 73, 90);
	CHECK(Map.Translate(TSynth::Pico, nMessage, DX) && nMessage == CCMessage(0, 80, 90), "DX fader 4 -> CC 80 (got %08X)", nMessage);
	nMessage = CCMessage(0, 75, 8);
	CHECK(Map.Translate(TSynth::Pico, nMessage, DX) && nMessage == CCMessage(0, 16, 8), "DX fader 6 -> CC 16 (got %08X)", nMessage);
	nMessage = CCMessage(0, 78, 8);
	CHECK(Map.Translate(TSynth::Pico, nMessage, DX) && nMessage == CCMessage(0, 19, 8), "DX fader 9 -> CC 19 (got %08X)", nMessage);

	// Pico reface CP: knob 1 -> CC 80 (typ), knob 8 -> CC 91 (dozvuk), táhlo 1 -> CC 17
	// (trem/wah), táhlo 5 -> CC 74 (treble), táhlo 9 -> CC 7
	const int CP = static_cast<int>(TPicoInstrument::RefaceCP);
	nMessage = CCMessage(0, 20, 30);
	CHECK(Map.Translate(TSynth::Pico, nMessage, CP) && nMessage == CCMessage(0, 80, 30), "reface CP knob 1 -> CC 80 (got %08X)", nMessage);
	nMessage = CCMessage(0, 27, 100);
	CHECK(Map.Translate(TSynth::Pico, nMessage, CP) && nMessage == CCMessage(0, 91, 100), "reface CP knob 8 -> CC 91 (got %08X)", nMessage);
	nMessage = CCMessage(0, 70, 64);
	CHECK(Map.Translate(TSynth::Pico, nMessage, CP) && nMessage == CCMessage(0, 17, 64), "reface CP fader 1 -> CC 17 (got %08X)", nMessage);
	nMessage = CCMessage(0, 74, 90);
	CHECK(Map.Translate(TSynth::Pico, nMessage, CP) && nMessage == CCMessage(0, 74, 90), "reface CP fader 5 -> CC 74 (got %08X)", nMessage);
	nMessage = CCMessage(0, 78, 90);
	CHECK(Map.Translate(TSynth::Pico, nMessage, CP) && nMessage == CCMessage(0, 7, 90), "reface CP fader 9 -> CC 7 (got %08X)", nMessage);

	// Pico OB-X: knob 1 -> CC 74 (cutoff), knob 3 -> CC 115 (obálka filtru), knob 8 -> CC 92
	// (rychlost LFO), táhlo 1 -> CC 102 (osc 1), táhlo 9 -> CC 7
	const int OBX = static_cast<int>(TPicoInstrument::ObX);
	nMessage = CCMessage(0, 20, 30);
	CHECK(Map.Translate(TSynth::Pico, nMessage, OBX) && nMessage == CCMessage(0, 74, 30), "OB-X knob 1 -> CC 74 (got %08X)", nMessage);
	nMessage = CCMessage(0, 22, 50);
	CHECK(Map.Translate(TSynth::Pico, nMessage, OBX) && nMessage == CCMessage(0, 115, 50), "OB-X knob 3 -> CC 115 (got %08X)", nMessage);
	nMessage = CCMessage(0, 27, 100);
	CHECK(Map.Translate(TSynth::Pico, nMessage, OBX) && nMessage == CCMessage(0, 92, 100), "OB-X knob 8 -> CC 92 (got %08X)", nMessage);
	nMessage = CCMessage(0, 70, 64);
	CHECK(Map.Translate(TSynth::Pico, nMessage, OBX) && nMessage == CCMessage(0, 102, 64), "OB-X fader 1 -> CC 102 (got %08X)", nMessage);
	nMessage = CCMessage(0, 78, 90);
	CHECK(Map.Translate(TSynth::Pico, nMessage, OBX) && nMessage == CCMessage(0, 7, 90), "OB-X fader 9 -> CC 7 (got %08X)", nMessage);

	// Pico reface YC: knob 1 -> CC 80 (vlna), knob 6 -> CC 19 (rotary), knob 8 -> CC 91,
	// táhla 1-9 -> CC 102-110 (stopy 16' ... 1')
	const int YC = static_cast<int>(TPicoInstrument::RefaceYC);
	nMessage = CCMessage(0, 20, 30);
	CHECK(Map.Translate(TSynth::Pico, nMessage, YC) && nMessage == CCMessage(0, 80, 30), "reface YC knob 1 -> CC 80 (got %08X)", nMessage);
	nMessage = CCMessage(0, 25, 100);
	CHECK(Map.Translate(TSynth::Pico, nMessage, YC) && nMessage == CCMessage(0, 19, 100), "reface YC knob 6 -> CC 19 (got %08X)", nMessage);
	nMessage = CCMessage(0, 27, 100);
	CHECK(Map.Translate(TSynth::Pico, nMessage, YC) && nMessage == CCMessage(0, 91, 100), "reface YC knob 8 -> CC 91 (got %08X)", nMessage);
	for (u8 i = 0; i < 9; ++i)
	{
		nMessage = CCMessage(0, 70 + i, 64);
		CHECK(Map.Translate(TSynth::Pico, nMessage, YC) && nMessage == CCMessage(0, 102 + i, 64), "reface YC fader %u -> CC %u (got %08X)", i + 1, 102 + i, nMessage);
	}

	// Pico Mellotron: knob 1 -> CC 3 (volič stop), knob 8 -> CC 75 (cvaknutí), táhlo 1 -> CC 14
	// (pásek A), táhlo 9 -> CC 7
	const int MT = static_cast<int>(TPicoInstrument::Mellotron);
	nMessage = CCMessage(0, 20, 30);
	CHECK(Map.Translate(TSynth::Pico, nMessage, MT) && nMessage == CCMessage(0, 3, 30), "Mellotron knob 1 -> CC 3 (got %08X)", nMessage);
	nMessage = CCMessage(0, 27, 100);
	CHECK(Map.Translate(TSynth::Pico, nMessage, MT) && nMessage == CCMessage(0, 75, 100), "Mellotron knob 8 -> CC 75 (got %08X)", nMessage);
	nMessage = CCMessage(0, 70, 64);
	CHECK(Map.Translate(TSynth::Pico, nMessage, MT) && nMessage == CCMessage(0, 14, 64), "Mellotron fader 1 -> CC 14 (got %08X)", nMessage);
	nMessage = CCMessage(0, 78, 90);
	CHECK(Map.Translate(TSynth::Pico, nMessage, MT) && nMessage == CCMessage(0, 7, 90), "Mellotron fader 9 -> CC 7 (got %08X)", nMessage);

	// Pico RD: knob 1 -> CC 106 (bass), knob 3 -> CC 93 (chorus), táhlo 5 -> CC 94 (ladění), táhlo 9 -> CC 7
	const int RDP = static_cast<int>(TPicoInstrument::RD);
	nMessage = CCMessage(0, 20, 30);
	CHECK(Map.Translate(TSynth::Pico, nMessage, RDP) && nMessage == CCMessage(0, 106, 30), "RD knob 1 -> CC 106 (got %08X)", nMessage);
	nMessage = CCMessage(0, 22, 100);
	CHECK(Map.Translate(TSynth::Pico, nMessage, RDP) && nMessage == CCMessage(0, 93, 100), "RD knob 3 -> CC 93 (got %08X)", nMessage);
	nMessage = CCMessage(0, 74, 64);
	CHECK(Map.Translate(TSynth::Pico, nMessage, RDP) && nMessage == CCMessage(0, 94, 64), "RD fader 5 -> CC 94 (got %08X)", nMessage);
	nMessage = CCMessage(0, 78, 90);
	CHECK(Map.Translate(TSynth::Pico, nMessage, RDP) && nMessage == CCMessage(0, 7, 90), "RD fader 9 -> CC 7 (got %08X)", nMessage);

	// Pico Minimoog: knob 1 -> CC 74 (cutoff), knob 8 -> CC 70 (drive), táhlo 1 -> CC 29 (osc 1), táhlo 9 -> CC 7
	const int MDP = static_cast<int>(TPicoInstrument::Minimoog);
	nMessage = CCMessage(0, 20, 30);
	CHECK(Map.Translate(TSynth::Pico, nMessage, MDP) && nMessage == CCMessage(0, 74, 30), "Minimoog knob 1 -> CC 74 (got %08X)", nMessage);
	nMessage = CCMessage(0, 27, 100);
	CHECK(Map.Translate(TSynth::Pico, nMessage, MDP) && nMessage == CCMessage(0, 70, 100), "Minimoog knob 8 -> CC 70 (got %08X)", nMessage);
	nMessage = CCMessage(0, 70, 64);
	CHECK(Map.Translate(TSynth::Pico, nMessage, MDP) && nMessage == CCMessage(0, 29, 64), "Minimoog fader 1 -> CC 29 (got %08X)", nMessage);
	nMessage = CCMessage(0, 78, 90);
	CHECK(Map.Translate(TSynth::Pico, nMessage, MDP) && nMessage == CCMessage(0, 7, 90), "Minimoog fader 9 -> CC 7 (got %08X)", nMessage);

	// Guitar: knob 1 -> CC 102 (tělo), knob 8 -> CC 108 (zkreslení), táhlo 1 -> CC 7,
	// táhlo 2 -> CC 109 (tón), táhlo 9 -> CC 11 (expression)
	nMessage = CCMessage(0, 20, 40);
	CHECK(Map.Translate(TSynth::Guitar, nMessage) && nMessage == CCMessage(0, 102, 40), "Guitar knob 1 -> CC 102 (got %08X)", nMessage);
	nMessage = CCMessage(0, 27, 90);
	CHECK(Map.Translate(TSynth::Guitar, nMessage) && nMessage == CCMessage(0, 108, 90), "Guitar knob 8 -> CC 108 (got %08X)", nMessage);
	nMessage = CCMessage(0, 70, 100);
	CHECK(Map.Translate(TSynth::Guitar, nMessage) && nMessage == CCMessage(0, 7, 100), "Guitar fader 1 -> CC 7 (got %08X)", nMessage);
	nMessage = CCMessage(0, 71, 64);
	CHECK(Map.Translate(TSynth::Guitar, nMessage) && nMessage == CCMessage(0, 109, 64), "Guitar fader 2 -> CC 109 (got %08X)", nMessage);
	nMessage = CCMessage(0, 78, 110);
	CHECK(Map.Translate(TSynth::Guitar, nMessage) && nMessage == CCMessage(0, 11, 110), "Guitar fader 9 -> CC 11 (got %08X)", nMessage);

	// AudioPCI: knob 1 -> CC 1 (modulace), táhlo 9 -> hlasitost bicích (kanál 10)
	nMessage = CCMessage(0, 20, 64);
	CHECK(Map.Translate(TSynth::AudioPCI, nMessage) && nMessage == CCMessage(0, 1, 64), "AudioPCI knob 1 -> CC 1 (got %08X)", nMessage);
	nMessage = CCMessage(0, 78, 90);
	CHECK(Map.Translate(TSynth::AudioPCI, nMessage) && nMessage == CCMessage(9, 7, 90), "AudioPCI fader 9 -> drums volume (got %08X)", nMessage);

	// Nepřiřazené táhlo 9 na DX7 se zahodí
	nMessage = CCMessage(0, 78, 50);
	CHECK(!Map.Translate(TSynth::Dexed, nMessage), "DX7 fader 9 must be dropped");

	// Táhlo 3 (CC 72) na ePiano: nepřiřazeno -> zahodit (nativní CC 72 by změnil release)
	nMessage = CCMessage(0, 72, 10);
	CHECK(!Map.Translate(TSynth::EPiano, nMessage), "ePiano fader 3 must be dropped");

	// Ostatní zprávy beze změny
	nMessage = CCMessage(0, 64, 127);
	CHECK(Map.Translate(TSynth::Piano, nMessage) && nMessage == CCMessage(0, 64, 127), "sustain unchanged");
	nMessage = 0x90 | (60 << 8) | (100 << 16);
	CHECK(Map.Translate(TSynth::Piano, nMessage) && nMessage == (0x90u | (60 << 8) | (100 << 16)), "note unchanged");

	// Vypnuto: CC projde beze změny
	Map.Configure(false, 20, 70);
	nMessage = CCMessage(0, 20, 1);
	CHECK(Map.Translate(TSynth::Dexed, nMessage) && nMessage == CCMessage(0, 20, 1), "disabled map passes CC");

	// Jiná čísla CC (např. knoby od CC 102)
	Map.Configure(true, 102, 70);
	nMessage = CCMessage(0, 103, 5);
	CHECK(Map.Translate(TSynth::JX10, nMessage) && nMessage == CCMessage(0, 71, 5), "custom knob CC (got %08X)", nMessage);
	nMessage = CCMessage(0, 20, 5);
	CHECK(Map.Translate(TSynth::JX10, nMessage) && nMessage == CCMessage(0, 20, 5), "old knob CC passes when moved");

	printf(g_nErrors ? "%d error(s)\n" : "OK\n", g_nErrors);
	return g_nErrors ? 1 : 0;
}
