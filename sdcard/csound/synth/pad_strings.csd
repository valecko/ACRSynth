<CsoundSynthesizer>
; ACRSynth Csound demo: slow string pad (3 detuned saws per voice, slowly
; moving low pass, chorus-like stereo spread) with a global reverb (reverbsc).
; Own work, GPLv3+.
;
; Knobs:  k1 brightness, k2 filter movement depth, k3 movement rate, k4 attack,
;         k5 release, k6 detune, k7 reverb amount, k8 reverb size
; Faders: f1 octave layer level (one octave up), f2 dry level
; MIDI:   all channels, velocity -> level, pitch bend +-2 semitones, CC 1
;         vibrato, CC 64 sustain
<CsOptions>
</CsOptions>
<CsInstruments>
sr = 48000
ksmps = 32
nchnls = 2
0dbfs = 1

massign 0, 1
prealloc 1, 16

chn_k "k1", 1, 2, 0.45, 0, 1
chn_k "k2", 1, 2, 0.40, 0, 1
chn_k "k3", 1, 2, 0.30, 0, 1
chn_k "k4", 1, 2, 0.45, 0, 1
chn_k "k5", 1, 2, 0.50, 0, 1
chn_k "k6", 1, 2, 0.40, 0, 1
chn_k "k7", 1, 2, 0.45, 0, 1
chn_k "k8", 1, 2, 0.60, 0, 1
chn_k "f1", 1, 2, 0.20, 0, 1
chn_k "f2", 1, 2, 0.80, 0, 1
chn_k "voices", 2
; chn_k sets only the hints: the values are set here (the engine then
; restores the knobs the user has moved)
chnset 0.45, "k1"
chnset 0.40, "k2"
chnset 0.30, "k3"
chnset 0.45, "k4"
chnset 0.50, "k5"
chnset 0.40, "k6"
chnset 0.45, "k7"
chnset 0.60, "k8"
chnset 0.20, "f1"
chnset 0.80, "f2"

gaRevL init 0
gaRevR init 0

instr 1
  iCps   cpsmidi
  iVel   veloc 0, 1
  iAtt   chnget "k4"
  iRel   chnget "k5"
  kBrt   chnget "k1"
  kMvD   chnget "k2"
  kMvR   chnget "k3"
  kDet   chnget "k6"
  kRev   chnget "k7"
  kOct   chnget "f1"
  kDry   chnget "f2"
  kBend  pchbend 0, 2
  kMod   midictrl 1, 0, 1

  kVib   lfo kMod * 0.008, 5
  kCps   = iCps * semitone(kBend) * (1 + kVib)
  kD     = kDet * 0.01
  aEnv   madsr 0.05 + iAtt * iAtt * 4, 1, 0.85, 0.1 + iRel * iRel * 6
  a1     vco2 0.3, kCps
  a2     vco2 0.3, kCps * (1 + kD)
  a3     vco2 0.3, kCps * (1 - kD * 0.7)
  a4     vco2 0.3, kCps * 2 * (1 + kD * 0.5)
  kMove  lfo kMvD, 0.05 + kMvR * 2, 0
  kCut   limit 200 * pow(60, kBrt) * (1 + kMove * 0.8), 40, sr * 0.4
  aL     = a1 + a3 * 0.8 + a4 * kOct
  aR     = a2 + a3 * 0.8 + a4 * kOct
  aL     moogladder2 aL, kCut, 0.2
  aR     moogladder2 aR, kCut * 1.02, 0.2
  iLev   = 0.08 + 0.1 * iVel
  aL     = aL * aEnv * iLev
  aR     = aR * aEnv * iLev
         outs aL * kDry, aR * kDry
  gaRevL = gaRevL + aL * kRev
  gaRevR = gaRevR + aR * kRev
endin

instr 99
  chnset active:k(1), "voices"
  kSize  chnget "k8"
  aL, aR reverbsc gaRevL, gaRevR, 0.7 + kSize * 0.28, 9000
         outs aL, aR
  gaRevL = 0
  gaRevR = 0
endin
alwayson 99

</CsInstruments>
<CsScore>
f 0 z
</CsScore>
</CsoundSynthesizer>
