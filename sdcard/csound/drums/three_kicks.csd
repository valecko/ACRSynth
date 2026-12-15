<CsoundSynthesizer>
; ACRSynth Csound: three synthesized kick drums. Adapted for ACRSynth from
; gosub/csound-explore sccode/3kicks.csd (commit 8e2745f, GPLv3), a port of
; "three kicks" by snappizz (http://sccode.org/1-57g).
; Changes: MIDI notes and knobs instead of p-fields, voice count.
;
; Notes:  note mod 3 selects the kick (C, D#, F#, A kick 1; C#, E, G, A# kick 2;
;         D, F, G#, B kick 3). GM: 35 kick 2, 36 kick 1.
; Knobs:  k1 pitch, k2 decay, k3 drive, k4 click level
; Faders: f1 kick 1 level, f2 kick 2 level, f3 kick 3 level
; MIDI:   all channels, velocity -> level
<CsOptions>
</CsOptions>
<CsInstruments>
sr = 48000
ksmps = 32
nchnls = 2
0dbfs = 1

massign 0, 1
prealloc 1, 8

chn_k "k1", 1, 2, 0.50, 0, 1
chn_k "k2", 1, 2, 0.50, 0, 1
chn_k "k3", 1, 2, 0.30, 0, 1
chn_k "k4", 1, 2, 0.50, 0, 1
chn_k "f1", 1, 2, 0.80, 0, 1
chn_k "f2", 1, 2, 0.80, 0, 1
chn_k "f3", 1, 2, 0.80, 0, 1
chn_k "voices", 2
; chn_k sets only the hints: the values are set here
chnset 0.50, "k1"
chnset 0.50, "k2"
chnset 0.30, "k3"
chnset 0.50, "k4"
chnset 0.80, "f1"
chnset 0.80, "f2"
chnset 0.80, "f3"

#define XLINE(start'end'dur) # expsega $start, $dur, $end, 1, $end #
#define PERC(att'rel) # transeg 0.00001, $att, -4, 1, $rel, -4, 0.00001 #
#define PERCLIN(att'rel) # linseg 0, $att, 1, $rel, 0, 1, 0 #

instr 1
 iNote  notnum
 iVel   veloc 0, 1
 iP     chnget "k1"
 iDec   chnget "k2"
 iDrv   chnget "k3"
 iClick chnget "k4"
 iSel   = iNote % 3
 iSel   = (iNote == 36 ? 0 : (iNote == 35 ? 1 : iSel))
 iT     = semitone((iP - 0.5) * 12)  ; pitch
 iD     = 0.3 * pow(4, iDec - 0.5)   ; original body decay 0.3 s
 iC     = iClick * 2

 if iSel == 0 then
  iLev    chnget "f1"
  a1_freq $XLINE(800*iT'400*iT'0.01)
  a1_env  $PERC(0.0005'0.01)
  a1      poscil a1_env * iC, a1_freq
  a2_src  rand 1
  a2_freq $XLINE(800*iT'100*iT'0.01)
  a2_env  $PERC(0.001'0.02)
  a2_env  delay a2_env, 0.001
  a2      butterbp a2_src, a2_freq, a2_freq * 0.6 ; Bandwidth = Freq * 1/Q
  a2      = a2 * a2_env * iC
  a3_freq $XLINE(172*iT'50*iT'0.01)
  a3_env  $PERCLIN(0.0001'iD)
  a3_env  delay a3_env, 0.005
  a3      poscil a3_env, a3_freq
  asig    = a1 + a2 + a3
 elseif iSel == 1 then
  iLev    chnget "f2"
  a1_src  rand 1
  a1_env  $PERC(0.003'0.03)
  a1      butterhp a1_src, 1320
  a1      = a1 * a1_env * 0.5 * iC
  a2_freq $XLINE(750*iT'161*iT'0.02)
  a2_env  $PERC(0.0005'0.02)
  a2      poscil a2_env, a2_freq
  a3_freq $XLINE(167*iT'52*iT'0.04)
  a3_env  $PERC(0.0005'iD)
  a3      poscil a3_env, a3_freq
  asig    = a1 + a2 + a3
 else
  iLev    chnget "f3"
  a1_freq $XLINE(1500*iT'800*iT'0.01)
  a1_env  $PERCLIN(0.0005'0.01)
  a1      poscil a1_env * iC, a1_freq
  a2_src  mpulse 1, 0
  a2      butterbp a2_src, 6100, 6100
  a2      = a2 * ampdb(3) * iC
  a3_src  rand 1
  a3_env  $PERC(0.001'0.02)
  a3      butterbp a3_src, 300*iT, 300*iT*0.9
  a3      = a3 * a3_env
  a4_freq $XLINE(472*iT'60*iT'0.045)
  a4_env  $PERCLIN(0.0001'iD)
  a4_env  delay a4_env, 0.005
  a4      poscil a4_env, a4_freq
  asig    = a1 + a2 + a3 + a4
 endif

 xtratim iD + 0.05
 asig   = tanh(asig * (1 + iDrv * 4)) / (1 + iDrv) * iVel * iLev * 0.4
        outs asig, asig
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
