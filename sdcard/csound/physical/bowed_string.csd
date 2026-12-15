<CsoundSynthesizer>
; ACRSynth Csound: bowed string (waveguide wgbow, stereo from two bows with a
; slowly delayed bow pressure, reverb). Adapted for ACRSynth from the Csound
; FLOSS Manual, chapter 04-G "Physical Modelling", examples 9 and 10 (wgbow)
; (https://github.com/csound-flossmanual/csound-floss, commit 6ce3d72), GPLv3.
; Changes: MIDI notes and knobs instead of p-fields, bow envelope, vibrato,
; voice count.
;
; Knobs:  k1 bow pressure, k2 pressure motion, k3 bow position,
;         k4 vibrato rate, k5 vibrato depth, k6 attack, k7 release, k8 reverb
; Faders: f1 brightness (lowpass)
; MIDI:   all channels, velocity -> level, pitch bend +-2 semitones,
;         mod wheel (CC 1) -> vibrato depth
<CsOptions>
</CsOptions>
<CsInstruments>
sr = 48000
ksmps = 32
nchnls = 2
0dbfs = 1

massign 0, 1
prealloc 1, 8
seed 0

chn_k "k1", 1, 2, 0.40, 0, 1
chn_k "k2", 1, 2, 0.30, 0, 1
chn_k "k3", 1, 2, 0.50, 0, 1
chn_k "k4", 1, 2, 0.45, 0, 1
chn_k "k5", 1, 2, 0.15, 0, 1
chn_k "k6", 1, 2, 0.30, 0, 1
chn_k "k7", 1, 2, 0.30, 0, 1
chn_k "k8", 1, 2, 0.40, 0, 1
chn_k "f1", 1, 2, 0.60, 0, 1
chn_k "voices", 2
; chn_k sets only the hints: the values are set here
chnset 0.40, "k1"
chnset 0.30, "k2"
chnset 0.50, "k3"
chnset 0.45, "k4"
chnset 0.15, "k5"
chnset 0.30, "k6"
chnset 0.30, "k7"
chnset 0.40, "k8"
chnset 0.60, "f1"

gisine  ftgen   0,0,4096,10,1
gaSendL,gaSendR init 0

instr 1
 kfreq    cpsmidib 2
 ivel     veloc 0.4, 1
 iAtt     chnget "k6"
 iRel     chnget "k7"
 kPres    chnget "k1"
 kPresM   chnget "k2"
 kPos     chnget "k3"
 kVibR    chnget "k4"
 kVibD    chnget "k5"
 kBright  chnget "f1"
 kMod     midictrl 1, 0, 1

 ; original: pressure rspline between p5 and p6 (0.03 - 0.1); with those values
 ; wgbow in Csound 7 only gives a faint transient, so the manual's range 1 - 5 is used
 kpmin    = 1 + kPres * 3
 kpres    rspline kpmin, min(kpmin * (1 + kPresM * 0.5), 5), 0.5, 2
 krat     = 0.02 + kPos * 0.2       ; original 0.127236
 kvibf    = 2 + kVibR * 6
 kvibamp  = limit(kVibD + kMod, 0, 1) * 0.01
 aEnv     madsr 0.02 + iAtt * iAtt * 2, 0.1, 1, 0.05 + iRel * iRel * 2
 kamp     = 0.3 ; original, the envelope is applied after wgbow
 iminfreq = 20
 aSigL    wgbow kamp,kfreq,kpres,krat,kvibf,kvibamp,gisine,iminfreq
 kdel     rspline 0.01,0.1,0.1,0.5
 kpres    vdel_k kpres,kdel,0.2,2
 aSigR    wgbow kamp,kfreq,kpres,krat,kvibf,kvibamp,gisine,iminfreq
 kLp      = 500 * pow(30, kBright)
 aSigL    = aSigL * aEnv * ivel
 aSigR    = aSigR * aEnv * ivel
 aSigL    butlp aSigL, kLp
 aSigR    butlp aSigR, kLp
          outs aSigL,aSigR
 gaSendL  = gaSendL + aSigL/3
 gaSendR  = gaSendR + aSigR/3
endin

instr 99
 chnset active:k(1), "voices"
 kRvb     chnget "k8"
 aRvbL,aRvbR reverbsc gaSendL*kRvb,gaSendR*kRvb,0.9,7000
          outs aRvbL,aRvbR
          clear gaSendL,gaSendR
endin
alwayson 99

</CsInstruments>
<CsScore>
f 0 z
</CsScore>
</CsoundSynthesizer>
