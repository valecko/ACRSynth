//
// vectorwaves.h
//
// ACRSynth: spektra jednocyklových vln enginu Vector (vectordata.cpp), ze kterých
// CVectorCore aditivně vyrobí tabulky s mipmapami.
//
// This file is part of ACRSynth (mt32-pi fork), GPLv3+.
//

#ifndef _vectorwaves_h
#define _vectorwaves_h

const char* VectorWaveName(unsigned nWave);

// Amplitudy a fáze (0..1 periody) harmonických 1..nHarmonics vlny nWave
void VectorWaveSpectrum(unsigned nWave, float* pAmplitude, float* pPhase, unsigned nHarmonics);

#endif
