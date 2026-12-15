<CsoundSynthesizer>
; ACRSynth Csound: Moog style 2 oscillator synth (saw + square, ladder
; filter with its own envelope). Adapted for ACRSynth from the Csound FLOSS
; Manual, chapter 04-B "Subtractive Synthesis", example 1 (MIDI version)
; (https://github.com/csound-flossmanual/csound-floss, commit 6ce3d72), GPLv3.
; Changes: knobs instead of p-fields, k-rate cutoff, pitch bend, moogladder2
; instead of moogladder (less than half the CPU), voice count.
;
; Knobs:  k1 cutoff, k2 resonance, k3 filter decay, k4 filter sustain,
;         k5 osc 2 detune, k6 osc 2 octave (-2..+1), k7 attack, k8 release
; Faders: f1 osc 1 (saw) level, f2 osc 2 (square) level, f3 noise level
; MIDI:   all channels, velocity -> level, pitch bend +-2 semitones,
;         mod wheel (CC 1) -> cutoff
<CsOptions>
</CsOptions>
<CsInstruments>
sr = 48000
ksmps = 32
nchnls = 2
0dbfs = 1

massign 0, 1
prealloc 1, 12

chn_k "k1", 1, 2, 0.35, 0, 1
chn_k "k2", 1, 2, 0.30, 0, 1
chn_k "k3", 1, 2, 0.40, 0, 1
chn_k "k4", 1, 2, 0.10, 0, 1
chn_k "k5", 1, 2, 0.60, 0, 1
chn_k "k6", 1, 2, 0.66, 0, 1
chn_k "k7", 1, 2, 0.02, 0, 1
chn_k "k8", 1, 2, 0.15, 0, 1
chn_k "f1", 1, 2, 0.60, 0, 1
chn_k "f2", 1, 2, 0.60, 0, 1
chn_k "f3", 1, 2, 0.00, 0, 1
chn_k "voices", 2
; chn_k sets only the hints: the values are set here
chnset 0.35, "k1"
chnset 0.30, "k2"
chnset 0.40, "k3"
chnset 0.10, "k4"
chnset 0.60, "k5"
chnset 0.66, "k6"
chnset 0.02, "k7"
chnset 0.15, "k8"
chnset 0.60, "f1"
chnset 0.60, "f2"
chnset 0.00, "f3"

instr 1
  iCPS   cpsmidi
  iVel   veloc 0, 1
  iFDec  chnget "k3"
  iFSus  chnget "k4"
  iAAtt  chnget "k7"
  iARel  chnget "k8"
  iOct2  chnget "k6"
  kCut   chnget "k1"
  kRes   chnget "k2"
  kTune  chnget "k5"
  kAmp1  chnget "f1"
  kAmp2  chnget "f2"
  kNoise chnget "f3"
  kBend  pchbend 0, 2
  kMod   midictrl 1, 0, 1

  ; original: osc 1 saw, osc 2 square one octave lower, detuned by +20 cents
  kCps   = iCPS * semitone(kBend)
  kOct2  = octave(int(iOct2 * 3.99) - 2)
  kTune2 = cent((kTune - 0.5) * 80)
  aSig1  vco2 kAmp1 * 0.3, kCps, 0
  aSig2  vco2 kAmp2 * 0.3, kCps * kOct2 * kTune2, 2, 0.5
  aSig3  noise kNoise * 0.3, 0.5
  aMix   sum aSig1, aSig2, aSig3

  ; filter envelope 0..1 (original: expsegr up to iCPS * CF, CF 1-14)
  kFEnv  expsegr 0.0001, 0.01, 1, 0.05 + iFDec * 2, 0.0001 + iFSus, 0.05 + iARel, 0.0001
  kCF    = 1 + (kCut + kMod * 0.5) * 13
  kFilt  limit iCPS * kCF * kFEnv, 20, sr * 0.45
  aOut   moogladder2 aMix, kFilt, kRes

  aAmp   expsegr 0.0001, 0.003 + iAAtt * iAAtt * 2, 1, 0.1, 1, 0.01 + iARel * iARel * 3, 0.0001
  aOut   = aOut * aAmp * (0.4 + 0.6 * iVel)
         outs aOut, aOut
endin

instr 99
  chnset active:k(1), "voices"
endin
alwayson 99

</CsInstruments>
<CsScore>
f 0 z
</CsScore>
</CsoundSynthesizer>
