// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Michi71

/*
  mdaEPianoInstruments.h  --  Instrument-Tabelle fuer die mdaEPiano-Engine.

  Verfuegbare Instrumente (0..5):
    0 = Rd I   (mda-Default, epianoData)
    1 = Rd II  (rhodes_suitcase)
    2 = Wr     (wurlitzer_200a)
    3 = Clv    (clavinet)
    4 = Pno    (Piano)
    5 = CP     (yamaha_cp80)

  ACRSynth: the sample sets 1..5 are not compiled in. CRefaceCPSynth loads
  them from the SD card (folder refacecp/, built from the generated headers
  by tests/pico/make_refacecp_sets.py) and fills this table at runtime; a
  set that is missing keeps data == nullptr and plays Rd I (setInstrument).
*/
#ifndef MDAEPIANO_INSTRUMENTS_H
#define MDAEPIANO_INSTRUMENTS_H

#include "mdaEPiano.h"   /* struct KGRP */

#ifndef MDA_NINSTR
#define MDA_NINSTR 6   /* Instrumente 0..5 */
#endif

struct MdaInstrument {
  const char*    name;
  const int16_t* data;        /* nullptr -> mda-Default (Konstruktor) */
  const KGRP*    kgrp;        /* nullptr -> mda-Default */
  int32_t        nKeygroups;  /* 0 -> mda-Default */
  int32_t        noteonStep;  /* Velocity-Layer je Region (3) */
};

/* ACRSynth: defined and filled by CRefaceCPSynth (src/synth/refacecpsynth.cpp) */
extern MdaInstrument mdaInstruments[MDA_NINSTR];

#endif /* MDAEPIANO_INSTRUMENTS_H */
