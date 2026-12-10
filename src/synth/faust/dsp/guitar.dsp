// guitar.dsp
//
// ACRSynth: akustická kytara s ocelovými strunami – pm.guitarModel z physmodels.lib
// (R. Michon, CCRMA/GRAME) s delším vlnovodem (pmx, E2 a níž). Buzení
// pm.pluckString: bright = jas trsátka, position = místo drnknutí, release = tlumení
// struny po uvolnění klávesy (obálka výstupu).

declare name "ACRSynth Steel Guitar";
declare license "GPL-3.0-or-later";

import("common.lib");

length = freqSmooth : pm.f2l;
pluck = pm.pluckString(length, 0.3 + bright*2.2, 1.5, 1, gain, gate);
pluckPosition = 0.05 + position*0.45;
damper = en.asr(0.0005, 1, 0.02 + release*release*4, gate);

process = pluck : pmx.guitarModel(length, pluckPosition) : *(damper) : fi.dcblocker;
