<CsoundSynthesizer>
; ACRSynth Csound demo: synthesized drum kit (GM note numbers, any channel).
; 35/36 kick, 37 rim, 38/40 snare, 39 clap, 42/44 closed hi-hat, 46 open hi-hat
; (chokes by a closed one), 41/43/45/47/48/50 toms, 49/57 crash, 51/59 ride.
; Own work, GPLv3+.
;
; Knobs:  k1 kick pitch, k2 kick decay, k3 snare tone, k4 snare snappy,
;         k5 hi-hat decay, k6 tom pitch, k7 drive, k8 room (short reverb)
; Faders: f1 kick level, f2 snare level, f3 hi-hat level, f4 tom level,
;         f5 cymbal level
<CsOptions>
</CsOptions>
<CsInstruments>
sr = 48000
ksmps = 32
nchnls = 2
0dbfs = 1

massign 0, 1
prealloc 1, 24

chn_k "k1", 1, 2, 0.40, 0, 1
chn_k "k2", 1, 2, 0.40, 0, 1
chn_k "k3", 1, 2, 0.50, 0, 1
chn_k "k4", 1, 2, 0.60, 0, 1
chn_k "k5", 1, 2, 0.30, 0, 1
chn_k "k6", 1, 2, 0.50, 0, 1
chn_k "k7", 1, 2, 0.10, 0, 1
chn_k "k8", 1, 2, 0.20, 0, 1
chn_k "f1", 1, 2, 0.80, 0, 1
chn_k "f2", 1, 2, 0.80, 0, 1
chn_k "f3", 1, 2, 0.60, 0, 1
chn_k "f4", 1, 2, 0.70, 0, 1
chn_k "f5", 1, 2, 0.50, 0, 1
chn_k "voices", 2
; chn_k sets only the hints: the values are set here (the engine then
; restores the knobs the user has moved)
chnset 0.40, "k1"
chnset 0.40, "k2"
chnset 0.50, "k3"
chnset 0.60, "k4"
chnset 0.30, "k5"
chnset 0.50, "k6"
chnset 0.10, "k7"
chnset 0.20, "k8"
chnset 0.80, "f1"
chnset 0.80, "f2"
chnset 0.60, "f3"
chnset 0.70, "f4"
chnset 0.50, "f5"

gaRoom init 0
giChoke init 0

instr 1
  iNote  notnum
  iVel   veloc 0, 1
  iDrv   chnget "k7"
  aOut   = 0
  iPan   = 0.5
  iDur   = 0.3

  if iNote == 35 || iNote == 36 then
    iPitch chnget "k1"
    iDec   chnget "k2"
    iLev   chnget "f1"
    iDur   = 0.1 + iDec * 1.2
    kF     expseg 40 + iPitch * 60 + 200, 0.03, 40 + iPitch * 60, iDur, 30 + iPitch * 40
    aE     expseg 1, iDur, 0.001
    aOut   oscili aE * iLev, kF
    aClk   expseg 1, 0.004, 0.001
    aN     rand 0.3
    aOut   = aOut + aN * aClk * iLev
  elseif iNote == 38 || iNote == 40 || iNote == 37 then
    iTone  chnget "k3"
    iSnap  chnget "k4"
    iLev   chnget "f2"
    iDur   = (iNote == 37 ? 0.06 : 0.35)
    iSnap  = (iNote == 37 ? 0.1 : iSnap)
    aE1    expseg 1, 0.12, 0.001
    aBody  oscili aE1, 160 + iTone * 120
    aBody2 oscili aE1 * 0.5, 280 + iTone * 200
    aE2    expseg 1, iDur, 0.001
    aN     rand 1
    aN     butterhp aN, 1500 + iTone * 2000
    aOut   = (aBody + aBody2 + aN * aE2 * iSnap) * iLev * 0.6
    iPan   = 0.45
  elseif iNote == 39 then
    iLev   chnget "f2"
    aN     rand 1
    aN     butterbp aN, 1200, 800
    aE     transeg 0, 0.001, 0, 1, 0.008, -4, 0.3, 0.001, 0, 0.6, 0.012, -4, 0.001, 0.15, -6, 0
    aOut   = aN * aE * iLev
    iPan   = 0.55
  elseif iNote == 42 || iNote == 44 || iNote == 46 then
    iDec   chnget "k5"
    iLev   chnget "f3"
    iOpen  = (iNote == 46 ? 1 : 0)
    iDur   = (iOpen == 1 ? 0.3 + iDec * 1.5 : 0.03 + iDec * 0.15)
    ; a closed hi-hat increments giChoke at its start, the open one stops when it changes
    if iOpen == 0 then
      giChoke = giChoke + 1
    endif
    iChoke = giChoke
    aE     expseg 1, iDur, 0.001
    ; metallic noise: six square waves (ratios of a classic hi-hat) + noise
    a1     vco2 0.2, 205.3, 10
    a2     vco2 0.2, 369.6, 10
    a3     vco2 0.2, 304.4, 10
    a4     vco2 0.2, 522.7, 10
    a5     vco2 0.2, 540.0, 10
    a6     vco2 0.2, 800.0, 10
    aN     rand 0.6
    aM     butterhp a1 + a2 + a3 + a4 + a5 + a6 + aN, 7000
    aOut   = aM * aE * iLev
    kChoke = giChoke
    if iOpen == 1 && kChoke != iChoke then
      turnoff
    endif
    iPan   = 0.62
  elseif iNote == 41 || iNote == 43 || iNote == 45 || iNote == 47 || iNote == 48 || iNote == 50 then
    iPitch chnget "k6"
    iLev   chnget "f4"
    iF     = (50 + iPitch * 60) * semitone((iNote - 41) * 1.4)
    iDur   = 0.5
    kF     expseg iF * 1.5, 0.02, iF, iDur, iF * 0.8
    aE     expseg 1, iDur, 0.001
    aOut   oscili aE * iLev * 0.8, kF
    iPan   = 0.3 + (iNote - 41) / 9 * 0.4
  elseif iNote == 49 || iNote == 57 || iNote == 51 || iNote == 59 then
    iLev   chnget "f5"
    iRide  = (iNote == 51 || iNote == 59 ? 1 : 0)
    iDur   = (iRide == 1 ? 1.2 : 2.5)
    aE     expseg 1, iDur, 0.001
    aN     rand 1
    a1     vco2 0.3, 431, 10
    a2     vco2 0.3, 587, 10
    aM     butterhp aN * (iRide == 1 ? 0.3 : 1) + (a1 + a2) * (iRide == 1 ? 1 : 0.3), (iRide == 1 ? 3000 : 5000)
    aOut   = aM * aE * iLev * 0.4
    iPan   = (iRide == 1 ? 0.7 : 0.35)
  else
    turnoff
  endif

  xtratim iDur
  aOut   = tanh(aOut * iVel * (1 + iDrv * 6)) / (1 + iDrv * 2) * 0.7
         outs aOut * sqrt(1 - iPan), aOut * sqrt(iPan)
  gaRoom = gaRoom + aOut
endin

instr 99
  chnset active:k(1), "voices"
  kRoom  chnget "k8"
  aL, aR reverbsc gaRoom * kRoom, gaRoom * kRoom, 0.5, 7000
         outs aL, aR
  gaRoom = 0
endin
alwayson 99

</CsInstruments>
<CsScore>
f 0 z
</CsScore>
</CsoundSynthesizer>
