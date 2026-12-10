// brass.dsp
//
// ACRSynth: žestě (trubka, pozoun, lesní roh) – pm.brassModel z physmodels.lib
// (R. Michon, CCRMA/GRAME). Position = dusítko (otevření
// ozvučníku), pressure = tlak dechu.

declare name "ACRSynth Brass";
declare license "GPL-3.0-or-later";

import("common.lib");

breathEnv = gain*en.asr(attackTime, 1, releaseTime, gate);
breathPressure = breathEnv*(0.3 + pressure*0.6)*(1 + (vibratoRatio - 1)*3);

freq = freqSmooth*vibratoRatio;
// Ladění modelu (fit v physmodels.lib) platí pro napětí rtů 0,5: už ±0,01 posune
// výšku o desítky centů, proto pevně (character se u žesťů nepoužívá)
lipsTension = 0.5;
mute = 0.3 + positionRaw*0.4;

process = pm.brassModel(freq : pm.f2l, lipsTension, mute, breathPressure) : brightLP : fi.dcblocker;
