// strings.dsp
//
// ACRSynth: smyčcový nástroj (housle, viola, violoncello, kontrabas) – model smyčcem
// buzené struny z physmodels.lib (pm.violinModel, R. Michon, CCRMA/GRAME): vlastní
// obálka smyčce, vibrato a delší vlnovod (common.lib pmx, 9 m) pro hluboké nástroje.
// Pressure = přítlak smyčce, position = místo smyčce, character = rychlost smyčce,
// bright = výstupní propust.

declare name "ACRSynth Strings";
declare license "GPL-3.0-or-later";

import("common.lib");

// Rychlost smyčce: obálka gate*gain (náběh attack, doznění release)
bowEnv = gain*en.asr(attackTime, 1, releaseTime, gate);
bowVelocity = bowEnv*(0.5 + 0.5*character);
bowPressure = 0.1 + pressure*0.8;
// Místo smyčce (podíl struny od kobylky): 0 = u kobylky (10 %), 1 = k hmatníku (40 %)
bowPosition = 0.9 - position*0.3;

freq = freqSmooth*vibratoRatio;

process = pmx.violinModel(freq : pmx.f2l, bowPressure, bowVelocity, bowPosition) : brightLP : fi.dcblocker;
