//
// homekeysnames.cpp
//
// ACRSynth: engine Home Keys – názvy hlasů (viz include/synth/homekeys/homekeysnames.h).
//
// This file is part of ACRSynth (mt32-pi fork), GPLv3+.
//

#include "synth/homekeys/homekeysnames.h"

namespace
{
	// Názvy z tabulek LCD ve firmwaru (tests/homekeys/extract_names.py);
	// CTK-630, CTK-530 a AP-10 názvy v ROM nemají -> obal ukáže "Tone NNN"
	const char* const CTK551Names[] = {
		"Piano 1", "Piano 2", "HnkyTonk", "StdioPno", "E.Piano1", "E.Piano2", "E.Piano3", "E.Piano4",
		"Harpsi.", "Clav.", "E.Organ1", "E.Organ2", "E.Organ3", "E.Organ4", "ChrchOrg", "Pipe Org",
		"Reed Org", "Acordion", "Bandneon", "Harmnica", "Gut Gtr", "AcousGtr", "Jazz Gtr", "Elec.Gtr",
		"Mute Gtr", "Dist.Gtr", "WoodBass", "ElecBass", "SlapBass", "Banjo", "Violin", "Cello",
		"Harp", "Strings1", "Strings2", "Strings3", "Syn-Str1", "Syn-Str2", "Choir", "VoiceOoh",
		"Trumpet", "Tuba", "BrassEns", "Fr.Horn1", "Fr.Horn2", "Brass 1", "Brass 2", "Syn-Brs1",
		"Syn-Brs2", "Syn-Brs3", "Sopr.Sax", "Alto Sax", "TenorSax", "Oboe", "Clarinet", "Piccolo",
		"Flute", "Recorder", "PanFlute", "Whistle", "SynLead1", "SynLead2", "SynLead3", "SynClope",
		"Syn-Pad1", "Syn-Pad2", "Syn-Pad3", "GlasHmca", "CntryFrm", "Syn-Bass", "PerlDrop", "CosmcSnd",
		"SoundTrk", "SpacePad", "Voice Bs", "Applause", "Syn-Sfx", "Vehicle", "Phone", "Funny",
		"Str.Pno", "Str.Ep", "Choir Ep", "ChoirOrg", "Str.Gtr", "Str.Harp", "Brs Str.", "Vib.Pad",
		"12StrGtr", "ChoirStr", "Bs/Pno", "Bs/Ep", "Bs/Vib.", "Bs/GutG.", "VcBs/Ooh", "Str/Pno",
		"Str/Trpt", "Vibes", "Marimba", "Prcssion",
	};
	const char* const CTK601Names[] = {
		"GrandPno", "BritePno", "E.Grand", "HnkyTonk", "E.Piano1", "E.Piano2", "Harpsi.", "Clavi",
		"Celesta", "Glocken.", "MusicBox", "Vibes", "Marimba", "Xylophon", "TublrBel", "Dulcimer",
		"DrwbrOrg", "Perc Org", "Rock Org", "ChrchOrg", "Reed Org", "Acordion", "Harmnica", "Bandneon",
		"NylonGtr", "SteelGtr", "Jazz Gtr", "CleanGtr", "MutedGtr", "Ovrdrive", "Dist.Gtr", "GtrHrmnc",
		"Aco.Bass", "FingBass", "PickBass", "Fretless", "Slap Bs1", "Slap Bs2", "SynBass1", "SynBass2",
		"Violin", "Viola", "Cello", "Contrabs", "Trem.Str", "Pizz.Str", "Harp", "Timpani",
		"Strings1", "Strings2", "Syn-Str1", "Syn-Str2", "ChoirAah", "VoiceOoh", "SynVoice", "Orch.Hit",
		"Trumpet", "Trombone", "Tuba", "MutedTrp", "Fr.Horn", "Brass", "Syn-Brs1", "Syn-Brs2",
		"Sopr.Sax", "Alto Sax", "TenorSax", "Bari.Sax", "Oboe", "Eng.Horn", "Bassoon", "Clarinet",
		"Piccolo", "Flute", "Recorder", "PanFlute", "BlowBotl", "Shakhchi", "Whistle", "Ocarina",
		"SquarWav", "Saw.Wave", "Calliope", "Chiff Ld", "Charang", "Voice Ld", "Fifth Ld", "Bass+Ld",
		"New Age", "Warm Pad", "Polysyn", "SpaceChr", "BowGlass", "MetalPad", "Halo Pad", "SweepPad",
		"RainDrop", "SoundTrk", "Crystal", "Atmsphre", "Britenes", "Goblins", "Echoes", "SF",
		"Sitar", "Banjo", "Shamisen", "Koto", "Kalimba", "Bag Pipe", "Fiddle", "Shanai",
		"TinklBel", "Agogo", "SteelDrm", "WoodBlok", "Taiko", "Melo.Tom", "Syn-Drum", "RevCymbl",
		"FretNoiz", "BrthNoiz", "Seashore", "Bird", "Telphone", "Helicptr", "Applause", "Gunshot",
	};

	static_assert(sizeof(CTK551Names) / sizeof(CTK551Names[0]) == HomeKeysNames::CTK551Count, "CTK-551 names");
	static_assert(sizeof(CTK601Names) / sizeof(CTK601Names[0]) == HomeKeysNames::CTK601Count, "CTK-601 names");

	// PSR-11: tlačítka hlasů v pořadí matice (MAME ympsr11.cpp, řádky P10 a P11)
	const char* const PSR11Names[] = {
		"Piano", "Brass 2", "JazzOrgn", "Cosmic", "Harpsi.", "Flute", "PipeOrgn", "PopSynth",
		"JazzGtr", "Clarinet", "Strings", "FunkSyn", "Vibes", "MusicBox", "Brass 1", "Percus.",
	};
	static_assert(sizeof(PSR11Names) / sizeof(PSR11Names[0]) == HomeKeysNames::PSR11Count, "PSR-11 names");
}

namespace HomeKeysNames
{
	const char* Get(unsigned nModel, unsigned nPreset)
	{
		// pořadí podle CHomeKeysCore::TModel: CTK551, CTK601, CTK630, CTK530, AP10,
		// PSS170, PSR150 a ostatní GEW7: názvy nejsou (Tone NNN)
		switch (nModel)
		{
		case 0: return nPreset < CTK551Count ? CTK551Names[nPreset] : "";
		case 1: return nPreset < CTK601Count ? CTK601Names[nPreset] : "";
		case 5: return nPreset < PSR11Count ? PSR11Names[nPreset] : "";
		default: return "";
		}
	}
}
