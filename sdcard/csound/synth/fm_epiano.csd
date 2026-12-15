<CsoundSynthesizer>
; ACRSynth Csound demo: 2-operator FM electric piano / bell (decaying index,
; velocity -> brightness, slight stereo tremolo). Own work, GPLv3+.
;
; Knobs:  k1 FM index, k2 carrier:modulator ratio (1, 2, 3, 3.5, 5, 7, 1.41),
;         k3 decay time, k4 index decay, k5 release, k6 tremolo depth,
;         k7 tremolo rate, k8 detune of the second voice
; Faders: f1 bell attack component (third operator 14:1)
; MIDI:   all channels, velocity -> level and index, pitch bend +-2 semitones,
;         CC 1 tremolo, CC 64 sustain
<CsOptions>
</CsOptions>
<CsInstruments>
sr = 48000
ksmps = 32
nchnls = 2
0dbfs = 1

massign 0, 1
prealloc 1, 16

giSine ftgen 0, 0, 8192, 10, 1
giRatio ftgen 0, 0, 8, -2, 1, 2, 3, 3.5, 5, 7, 1.41, 1.41

chn_k "k1", 1, 2, 0.45, 0, 1
chn_k "k2", 1, 2, 0.00, 0, 1
chn_k "k3", 1, 2, 0.45, 0, 1
chn_k "k4", 1, 2, 0.50, 0, 1
chn_k "k5", 1, 2, 0.30, 0, 1
chn_k "k6", 1, 2, 0.25, 0, 1
chn_k "k7", 1, 2, 0.40, 0, 1
chn_k "k8", 1, 2, 0.20, 0, 1
chn_k "f1", 1, 2, 0.20, 0, 1
chn_k "voices", 2
; chn_k sets only the hints: the values are set here (the engine then
; restores the knobs the user has moved)
chnset 0.45, "k1"
chnset 0.00, "k2"
chnset 0.45, "k3"
chnset 0.50, "k4"
chnset 0.30, "k5"
chnset 0.25, "k6"
chnset 0.40, "k7"
chnset 0.20, "k8"
chnset 0.20, "f1"

instr 1
  iCps   cpsmidi
  iVel   veloc 0, 1
  iIndex chnget "k1"
  iRatSel chnget "k2"
  iDecay chnget "k3"
  iIdxDc chnget "k4"
  iRel   chnget "k5"
  kTrem  chnget "k6"
  kTRate chnget "k7"
  kDet   chnget "k8"
  kBellA chnget "f1"
  kBend  pchbend 0, 2
  kMod   midictrl 1, 0, 1

  iRatio table int(iRatSel * 6.99), giRatio
  ; louder and longer in the bass
  iDec   = (0.3 + iDecay * 6) * (1.6 - limit(log(iCps / 30) / log(100), 0, 1))
  kCps   = iCps * semitone(kBend)

  aAmp   madsr 0.001, iDec, 0.0, 0.05 + iRel * iRel * 2
  kIdx   expseg 1, 0.002 + iIdxDc * iIdxDc * 3, 0.2, 10, 0.1
  kIdx   = kIdx * iIndex * 8 * (0.3 + 0.7 * iVel)
  aCar1  foscili 1, kCps, 1, iRatio, kIdx, giSine
  aCar2  foscili 1, kCps * (1 + kDet * 0.004), 1, iRatio, kIdx, giSine
  ; bell / tine attack: high partial with a fast decay
  kBell  expseg 1, 0.15, 0.001, 1, 0.001
  aBell  oscili kBell * kBellA * iVel * 0.5, kCps * 14, giSine

  kT     lfo (kTrem + kMod) * 0.5, 1 + kTRate * 7
  aL     = (aCar1 * (1 - kT) + aCar2 * kT * 0.5 + aBell) * aAmp
  aR     = (aCar2 * (1 + kT) * 0.5 + aCar1 * (0.5 - kT * 0.5) + aBell) * aAmp
  iLev   = 0.07 + 0.14 * iVel
         outs aL * iLev, aR * iLev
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
