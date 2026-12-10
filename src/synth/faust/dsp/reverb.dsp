// reverb.dsp
//
// ACRSynth: společný dozvuk enginu Faust – re.stereo_freeverb z reverbs.lib
// (R. Michon, GRAME, LGPL-2.1+ s výjimkou). Vstup mono (součet hlasů), výstup stereo.
// size = délka dozvuku, damp = tlumení výšek. Mix řídí wrapper (CC 91).

declare name "ACRSynth Reverb";
declare license "GPL-3.0-or-later";

import("stdfaust.lib");

size = hslider("size", 0.5, 0, 1, 0.001) : si.smoo;
damp = hslider("damp", 0.4, 0, 1, 0.001) : si.smoo;

process = _ <: _, _ : re.stereo_freeverb(0.7 + size*0.28, 0.5, damp, 23) : *(0.5), *(0.5);
