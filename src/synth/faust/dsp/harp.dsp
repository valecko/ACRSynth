// harp.dsp
//
// ACRSynth: harfa a drnkací nástroje – struna Karplus-Strong pm.ks z physmodels.lib
// (R. Michon, CCRMA/GRAME) s delším vlnovodem (pmx). Buzení pm.pluckString
// s hřebenovým filtrem podle místa drnknutí (position), decay = útlum struny,
// bright = jas buzení, release = tlumení po uvolnění klávesy.

declare name "ACRSynth Harp";
declare license "GPL-3.0-or-later";

import("common.lib");

length = freqSmooth : pm.f2l;
period = ma.SR/freqSmooth;
pluck = pm.pluckString(length, 0.3 + bright*3, 2, 1, gain, gate);
// Místo drnknutí: hřeben x - x(t - p*perioda), p = 0,05..0,5
pluckComb = _ <: _, de.fdelay(4096, period*(0.05 + position*0.45)) : -;
damping = (1 - decay)*0.5;
damper = en.asr(0.0005, 1, 0.02 + release*release*4, gate);

process = pluck : pluckComb : pmx.ks(length, damping) : *(damper) : fi.dcblocker;
