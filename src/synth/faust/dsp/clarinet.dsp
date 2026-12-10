// clarinet.dsp
//
// ACRSynth: klarinet – pm.clarinetModel z physmodels.lib (R. Michon, CCRMA/GRAME)
// s vlastním dmychadlem. Character = tuhost plátku, position = otevření ozvučníku.

declare name "ACRSynth Clarinet";
declare license "GPL-3.0-or-later";

import("common.lib");

breathEnv = gain*en.asr(attackTime, 1, releaseTime, gate);
breathPressure = breathEnv*(0.5 + pressure*0.5)*(1 + (vibratoRatio - 1)*3);
breathNoise = no.noise : fi.lowpass(2, 2000) : *(breathEnv*0.04);

freq = freqSmooth*vibratoRatio;
reedStiffness = 0.15 + character*0.7;
bellOpening = 0.15 + position*0.6;

process = pmx.clarinetModel(freq : pm.f2l, breathPressure + breathNoise, reedStiffness, bellOpening) : brightLP : fi.dcblocker;
