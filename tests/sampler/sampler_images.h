//
// sampler_images.h
//
// ACRSynth: generátor syntetických obrazů pro test enginu Sampler
// (tests/sampler). Vlastní data (sinus, pila, trojúhelník), žádná chráněná CD.
//  - akai_test.iso: oddíl A se svazkem S1000 (program se 3 keygroupy, velocity
//    vrstvy, smyčky, režim bez smyčky) a svazkem S3000 (dva programy s filtrem)
//  - emu_test.iso: disk EMU3 (FAT, banka E4B rozdělená do nesouvislých clusterů
//    a banka EIIIX)
//  - eos_test.e4b: samostatná banka E4B (mono + stereo vzorek)
// Struktury podle ConvertWithMoss (viz src/synth/sampler/*.cpp), zapisuje se
// nezávisle na parseru (vlastní offsety podle specifikace).
//
// This file is part of ACRSynth (mt32-pi fork), GPLv3+.
//

#ifndef _sampler_images_h
#define _sampler_images_h

#include <string>

// Zapíše všechny obrazy do složky; vrací false při chybě zápisu
bool WriteSamplerTestImages(const std::string& Directory);

// Kmitočty zvuků v obrazech (kontroly výšky)
namespace SamplerTestImages
{
	// Sinus s periodou 100 vzorků při 44,1 kHz = 441 Hz, ladění -4 centy -> 440 Hz na A4
	constexpr double SineHz = 441.0;
	constexpr int SineRoot = 69;
	// Pila s periodou 200 vzorků při 22,05 kHz = 110,25 Hz, kořen A2 (45)
	constexpr double SawHz = 110.25;
	constexpr int SawRoot = 45;
}

#endif
