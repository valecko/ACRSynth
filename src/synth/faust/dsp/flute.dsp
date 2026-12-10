// flute.dsp
//
// ACRSynth: flétna – pm.fluteModel z physmodels.lib (R. Michon, CCRMA/GRAME) buzená
// vlastním dmychadlem: šum dechu (character), vibrato jako kolísání tlaku i výšky.
// Poloha embouchure pevně 0,5: ladění modelu (fit v physmodels.lib) platí jen pro ni,
// už 0,35 snížilo tón o 190 centů.
// Tlak dechu jen 0,85..1 (pressure): pod ~0,8 model hraje o 50–90 centů níž, pod B3
// přeskakuje (tests/faust/faust_test.cpp --sweep). Velocity (gain) proto řídí hlasitost
// výstupu, ne tlak.

declare name "ACRSynth Flute";
declare license "GPL-3.0-or-later";

import("common.lib");

breathEnv = en.asr(attackTime, 1, releaseTime, gate);
breathPressure = breathEnv*(0.85 + pressure*0.15)*(1 + (vibratoRatio - 1)*4);
breathNoise = no.noise : fi.lowpass(2, 2000) : *(breathEnv*character*0.12);

freq = freqSmooth*vibratoRatio;

process = pm.fluteModel(freq : pm.f2l, 0.5, breathPressure + breathNoise) : brightLP : *(0.3 + 0.7*gain);
