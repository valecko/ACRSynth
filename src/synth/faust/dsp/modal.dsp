// modal.dsp
//
// ACRSynth: vlastní modální model pro hrací strojek, celestu, kalimbu, marimbu,
// vibrafon, xylofon, zvonkohru a trubicové zvony (GPL-3.0-or-later). Šest módů
// pm.modeFilter (physmodels.lib) s poměry r2..r6 a zisky g2..g6 z presetu.
//
// - bright: tvrdost paličky / ostrost kolíčku (dolní propust buzení 300 Hz .. 19 kHz)
// - pressure: "hřebínek" – krátký cvaknutí šumu (kolíček válce drnkne o zub hřebínku)
// - position: místo úderu (vyšší módy silnější směrem k okraji)
// - decay: doznění základního módu 0,1..13 s, character: rychlejší útlum vyšších módů
// - release: dusítko po uvolnění klávesy (20 ms .. 6 s, 1 = prakticky nechat doznít)
// - vibdepth / vibrate: tremolo (motor vibrafonu)
// - tube: rezonanční trubice (marimba, vibrafon) – rezonátor na základním tónu

declare name "ACRSynth Modal";
declare license "GPL-3.0-or-later";

import("common.lib");

r(2) = hslider("r2", 2.756, 1, 40, 0.0001);
r(3) = hslider("r3", 5.404, 1, 60, 0.0001);
r(4) = hslider("r4", 8.933, 1, 80, 0.0001);
r(5) = hslider("r5", 13.344, 1, 100, 0.0001);
r(6) = hslider("r6", 18.637, 1, 120, 0.0001);
r(1) = 1;
g(2) = hslider("g2", 0.5, 0, 1, 0.0001);
g(3) = hslider("g3", 0.3, 0, 1, 0.0001);
g(4) = hslider("g4", 0.2, 0, 1, 0.0001);
g(5) = hslider("g5", 0.1, 0, 1, 0.0001);
g(6) = hslider("g6", 0.05, 0, 1, 0.0001);
g(1) = 1;
tube = hslider("tube", 0, 0, 1, 0.0001);

nModes = 6;
f0 = freqRaw;
t60 = 0.1*pow(130, decay);
modeFreq(i) = f0*r(i);
modeT60(i) = t60*pow(r(i), -0.3 - characterRaw*1.4);
// Místo úderu: naklonění zisků vyšších módů (position 0,5 = zisky z presetu)
modeGain(i) = g(i)*pow(2, (positionRaw - 0.5)*2*(i - 1)/(nModes - 1))*(modeFreq(i) < 0.45*ma.SR);

hit = gate : ba.impulsify : *(gain) : fi.lowpass(2, min(0.45*ma.SR, 300*pow(2, bright*6)));
// Cvaknutí hřebínku: 2 ms horní propusti šumu
click = no.noise : fi.highpass(2, 3000) : *(en.ar(0.0002, 0.002, gate)*gain*pressure*0.3);

modes = _ <: par(i, nModes, pm.modeFilter(modeFreq(i + 1), modeT60(i + 1), modeGain(i + 1))) :> _;
// Rezonanční trubice: rezonátor na f0 s krátkým útlumem buzený paralelně s tyčí
tubeRes = pm.modeFilter(f0, 0.15 + 0.4*decay, tube*0.5);
tremolo = 1 - vibdepth*0.5*(1 + os.oscrs(vibratoFreq));
damper = en.asr(0.0005, 1, 0.02 + release*release*6, gate);

process = hit <: modes, tubeRes :> +(click) : *(tremolo*damper) : fi.dcblocker;
