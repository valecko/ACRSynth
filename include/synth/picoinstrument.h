//
// picoinstrument.h
//
// ACRSynth: nástroje enginu Pico (PicoVintageSynthCollection, Michi71, GPL-3.0+).
// Pořadí výčtu = pořadí variant enginu, řádků tabulky PicoInstruments
// (src/synth/picoinstruments.cpp) a profilů knobů v controllermap.cpp.
// Lehká hlavička bez závislostí, aby ji mohl použít i controllermap.cpp.
//
// This file is part of ACRSynth (mt32-pi fork), GPLv3+.
//

#ifndef _picoinstrument_h
#define _picoinstrument_h

// Nový nástroj (např. Prophet VS) se přidá na konec: hodnota výčtu, řádek
// v PicoInstruments a profil v controllermap.cpp (static_assert hlídají počet)
enum class TPicoInstrument : unsigned
{
	D50,    // Roland D-50 (PicoFaceD5)
	M1,     // Korg M1 (PicoFaceM1)
	Solina, // ARP / Eminent Solina String Ensemble (PicoFaceSM)
	ProphetVS, // Sequential Prophet VS (PicoFaceVS)
	JV880,  // Roland JV-880 (PicoFaceJV)
	Juno60, // Roland Juno-60 / Juno-6 (PicoFaceJ6)
	RefaceDX, // Yamaha reface DX (PicoFaceDX)
	RefaceCP, // Yamaha reface CP (PicoFaceCP)
	ObX,      // Oberheim OB-X (PicoFaceOB, OB-Xf)
	RefaceYC, // Yamaha reface YC (PicoFaceYC)
	Mellotron, // Mellotron M400S tapes (PicoFaceMT)
	RD, // Roland MKS-20 / MK-80 SA piano (PicoFaceRD)
	Minimoog, // Moog Minimoog Model D (PicoFaceMD)
	Count
};

constexpr unsigned PicoInstrumentCount = static_cast<unsigned>(TPicoInstrument::Count);

#endif
