//
// picoinstruments.cpp
//
// ACRSynth: tabulka nástrojů enginu Pico (viz picosynth.h a docs/README_PICO.md).
// Nový nástroj = třída CSynthBase ve vlastním souboru + řádek tady + hodnota
// TPicoInstrument (synth/picoinstrument.h) + profil v controllermap.cpp.
//
// This file is part of ACRSynth (mt32-pi fork), GPLv3+.
//

#include <new>

#include "config.h"
#include "synth/d50synth.h"
#include "synth/juno60synth.h"
#include "synth/obxpicosynth.h"
#include "synth/refaceycsynth.h"
#include "synth/mellotronsynth.h"
#include "synth/minimoogsynth.h"
#include "synth/rdpicosynth.h"
#include "synth/refacecpsynth.h"
#include "synth/jvpicosynth.h"
#include "synth/m1synth.h"
#include "synth/picosynth.h"
#include "synth/prophetvssynth.h"
#include "synth/refacedxsynth.h"
#include "synth/solinasynth.h"

namespace
{
	template <class T> CSynthBase* Create(unsigned nSampleRate) { return new (std::nothrow) T(nSampleRate); }
}

// Pořadí = TPicoInstrument = pořadí variant; pNeed max. 21 znaků (OLED)
const TPicoInstrumentInfo PicoInstruments[PicoInstrumentCount] = {
	{"D-50", "d50", "PCM ROMs -> d50/", Create<CD50Synth>},
	{"M1", "m1", "m1rom.bin -> m1/", Create<CM1Synth>},
	{"Solina", "solina", nullptr, Create<CSolinaSynth>},
	{"Prophet VS", "prophetvs", nullptr, Create<CProphetVSSynth>},
	{"JV-880", "jv880", "JV-880 ROMs -> jv880/", Create<CJVPicoSynth>},
	{"Juno-60", "juno60", nullptr, Create<CJuno60Synth>},
	{"reface DX", "refacedx", nullptr, Create<CRefaceDXSynth>},
	{"reface CP", "refacecp", nullptr, Create<CRefaceCPSynth>},
	{"OB-X", "obx", nullptr, Create<CObxPicoSynth>},
	{"reface YC", "refaceyc", nullptr, Create<CRefaceYCSynth>},
	{"Mellotron", "mellotron", "Tapes WAV -> tape/", Create<CMellotronSynth>},
	{"RD", "rd", "MKS-20 ROMs -> mks20/", Create<CRDPicoSynth>},
	{"Minimoog", "minimoog", nullptr, Create<CMinimoogSynth>},
};

CPicoSynth::CPicoSynth(unsigned nSampleRate)
	: CPicoSynth(nSampleRate, PicoInstruments, PicoInstrumentCount, CConfig::Get()->PicoInstrument)
{
}
