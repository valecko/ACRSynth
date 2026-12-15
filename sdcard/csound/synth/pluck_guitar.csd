<CsoundSynthesizer>
; ACRSynth Csound demo: plucked string (string resonator streson excited by a
; short noise burst, Karplus-Strong style) with a simple body resonance and
; stereo spread. Own work, GPLv3+.
;
; Knobs:  k1 pluck position, k2 string damping (sustain), k3 brightness,
;         k4 body resonance, k5 release (damping after note off), k6 stereo
;         width, k7 second string detune (12-string chorus), k8 drive
; Faders: f1 second string level
; MIDI:   all channels, velocity -> level and brightness, pitch bend +-2
;         semitones, CC 64 sustain
<CsOptions>
</CsOptions>
<CsInstruments>
sr = 48000
ksmps = 32
nchnls = 2
0dbfs = 1

massign 0, 1
prealloc 1, 16

chn_k "k1", 1, 2, 0.20, 0, 1
chn_k "k2", 1, 2, 0.70, 0, 1
chn_k "k3", 1, 2, 0.60, 0, 1
chn_k "k4", 1, 2, 0.50, 0, 1
chn_k "k5", 1, 2, 0.20, 0, 1
chn_k "k6", 1, 2, 0.50, 0, 1
chn_k "k7", 1, 2, 0.30, 0, 1
chn_k "k8", 1, 2, 0.00, 0, 1
chn_k "f1", 1, 2, 0.00, 0, 1
chn_k "voices", 2
; chn_k sets only the hints: the values are set here (the engine then
; restores the knobs the user has moved)
chnset 0.20, "k1"
chnset 0.70, "k2"
chnset 0.60, "k3"
chnset 0.50, "k4"
chnset 0.20, "k5"
chnset 0.50, "k6"
chnset 0.30, "k7"
chnset 0.00, "k8"
chnset 0.00, "f1"

instr 1
  iCps   cpsmidi
  iVel   veloc 0, 1
  iPos   chnget "k1"
  iDamp  chnget "k2"
  iBrt   chnget "k3"
  kBody  chnget "k4"
  iRel   chnget "k5"
  kWidth chnget "k6"
  iDet   chnget "k7"
  kDrive chnget "k8"
  kSec   chnget "f1"

  kBend  pchbend 0, 2
  kCps   = iCps * semitone(kBend)

  ; excitation: one period of low passed noise, the pluck position is a comb
  ; (the burst minus its copy delayed by a part of the period)
  iPer   = 1 / iCps
  aNz    noise 1, 0
  aEnv   linseg 0, 0.001, 1, iPer, 0, 1, 0
  aExc   butterlp aNz * aEnv, 1500 + 10000 * iBrt * (0.3 + 0.7 * iVel)
  aExc   = aExc - vdelay3(aExc, 1000 * iPer * (0.05 + iPos * 0.45), 50)
  ; streson tunes the loop with an allpass: exact pitch for every note;
  ; loop gain per period -> sustain (about 1 s to 12 s)
  iFb    = 0.985 + iDamp * 0.0135
  aS1    streson aExc, kCps, iFb
  aS2    streson aExc, kCps * (1 + iDet * 0.006), iFb
  aStr   = (aS1 + aS2 * kSec) * 2

  ; velocity and brightness -> low pass; body = two resonances of a small guitar
  aStr   tone aStr, 800 + 9000 * iBrt * (0.4 + 0.6 * iVel)
  aB1    reson aStr, 110, 40, 1
  aB2    reson aStr, 210, 60, 1
  aOut   = aStr + (aB1 + aB2) * kBody * 0.5
  aOut   = tanh(aOut * (1 + kDrive * 8)) / (1 + kDrive * 3)

  ; note off: the string is damped
  xtratim 0.05 + iRel
  kRel   release
  kDamp  init 1
  if kRel == 1 then
    kDamp = kDamp * (1 - 1 / (kr * (0.01 + iRel * 0.5)))
  endif
  aDamp  interp kDamp
  aOut   = aOut * aDamp * (0.2 + 0.3 * iVel)
  ; random pan per note, kWidth scales the spread
  iPan   = birnd(0.5)
  kP     = 0.5 + iPan * kWidth
         outs aOut * sqrt(1 - kP), aOut * sqrt(kP)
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
