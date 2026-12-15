<CsoundSynthesizer>
; ACRSynth Csound demo: polyphonic subtractive synth (2 detuned saws + sub
; square, 24 dB ladder filter with its own envelope). Own work, GPLv3+.
;
; Knobs:  k1 cutoff, k2 resonance, k3 filter envelope amount, k4 attack,
;         k5 release, k6 detune, k7 sub oscillator level, k8 drive
; Faders: f1 vibrato depth (also mod wheel CC 1), f2 filter key tracking
; MIDI:   all channels, velocity -> level and filter, pitch bend +-2 semitones,
;         CC 64 sustain
<CsOptions>
</CsOptions>
<CsInstruments>
sr = 48000
ksmps = 32
nchnls = 2
0dbfs = 1

massign 0, 1
prealloc 1, 16

chn_k "k1", 1, 2, 0.55, 0, 1
chn_k "k2", 1, 2, 0.30, 0, 1
chn_k "k3", 1, 2, 0.50, 0, 1
chn_k "k4", 1, 2, 0.02, 0, 1
chn_k "k5", 1, 2, 0.25, 0, 1
chn_k "k6", 1, 2, 0.30, 0, 1
chn_k "k7", 1, 2, 0.30, 0, 1
chn_k "k8", 1, 2, 0.10, 0, 1
chn_k "f1", 1, 2, 0.00, 0, 1
chn_k "f2", 1, 2, 0.50, 0, 1
chn_k "voices", 2
; chn_k sets only the hints: the values are set here (the engine then
; restores the knobs the user has moved)
chnset 0.55, "k1"
chnset 0.30, "k2"
chnset 0.50, "k3"
chnset 0.02, "k4"
chnset 0.25, "k5"
chnset 0.30, "k6"
chnset 0.30, "k7"
chnset 0.10, "k8"
chnset 0.00, "f1"
chnset 0.50, "f2"

instr 1
  iCps   cpsmidi
  iVel   veloc 0, 1
  iAtt   chnget "k4"
  iRel   chnget "k5"
  kCut   chnget "k1"
  kRes   chnget "k2"
  kEnvAm chnget "k3"
  kDet   chnget "k6"
  kSub   chnget "k7"
  kDrive chnget "k8"
  kVibF  chnget "f1"
  kTrack chnget "f2"
  kBend  pchbend 0, 2
  kMod   midictrl 1, 0, 1

  kVib   lfo (kMod + kVibF) * 0.012, 5.5
  kCps   = iCps * semitone(kBend) * (1 + kVib)
  kDetC  = 1 + kDet * 0.012

  aEnv   madsr 0.005 + iAtt * iAtt * 2, 0.4, 0.75, 0.02 + iRel * iRel * 3
  aFEnv  madsr 0.005 + iAtt * iAtt * 2, 0.6, 0.25, 0.02 + iRel * iRel * 3
  a1     vco2 0.5, kCps * kDetC
  a2     vco2 0.5, kCps / kDetC
  a3     vco2 0.5, kCps * 0.5, 10
  aMix   = a1 + a2 + a3 * kSub

  ; cutoff: 60 Hz - 12 kHz exponential, plus envelope, velocity and key tracking
  kBase  = 60 * pow(200, kCut) * pow(iCps / 261.6, kTrack)
  aCut   = kBase * (1 + aFEnv * kEnvAm * 16 * (0.4 + 0.6 * iVel))
  aCut   limit aCut, 20, sr * 0.45
  aFlt   moogladder2 aMix, aCut, kRes * 0.95
  aOut   = tanh(aFlt * (1 + kDrive * 6)) / (1 + kDrive * 2)
  aOut   = aOut * aEnv * (0.15 + 0.25 * iVel)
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
