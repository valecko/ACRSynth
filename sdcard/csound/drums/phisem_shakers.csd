<CsoundSynthesizer>
; ACRSynth Csound: PhISEM shakers (tambourine, bamboo chimes, sleigh bells).
; Adapted for ACRSynth from the Csound FLOSS Manual, chapter 04-G "Physical
; Modelling", example 12 (https://github.com/csound-flossmanual/csound-floss,
; commit 6ce3d72), GPLv3.
; Changes: MIDI notes and knobs instead of p-fields, voice count. The PhISEM
; opcodes shake for the whole note duration p3, so a MIDI key starts a fixed
; 1.5 s event of instr 2 (a held key does not rattle forever).
;
; Notes:  note mod 3 selects the shaker (C, D#, F#, A tambourine; C#, E, G,
;         A# bamboo; D, F, G#, B sleigh bells), the octave shifts its pitch
;         (middle C = original frequencies). GM: 54 tambourine, 83 sleigh bells.
; Knobs:  k1 density (number of timbrels), k2 damping, k3 pitch,
;         k4 shake energy (rattle on), k5 stereo spread
; Faders: f1 tambourine level, f2 bamboo level, f3 sleigh bells level
; MIDI:   all channels, velocity -> level
<CsOptions>
</CsOptions>
<CsInstruments>
sr = 48000
ksmps = 32
nchnls = 2
0dbfs = 1

massign 0, 1
prealloc 2, 16

chn_k "k1", 1, 2, 0.50, 0, 1
chn_k "k2", 1, 2, 0.50, 0, 1
chn_k "k3", 1, 2, 0.50, 0, 1
chn_k "k4", 1, 2, 0.00, 0, 1
chn_k "k5", 1, 2, 0.40, 0, 1
chn_k "f1", 1, 2, 0.80, 0, 1
chn_k "f2", 1, 2, 0.80, 0, 1
chn_k "f3", 1, 2, 0.80, 0, 1
chn_k "voices", 2
; chn_k sets only the hints: the values are set here
chnset 0.50, "k1"
chnset 0.50, "k2"
chnset 0.50, "k3"
chnset 0.00, "k4"
chnset 0.40, "k5"
chnset 0.80, "f1"
chnset 0.80, "f2"
chnset 0.80, "f3"

instr 1
  iNote     notnum
  iVel      veloc 0, 1
  schedule  2, 0, 1.5, iNote, iVel
  turnoff
endin

instr 2
  iNote     = p4
  iVel      = p5
  iDens     chnget "k1"
  iDampK    chnget "k2"
  iPitch    chnget "k3"
  iShake    chnget "k4"
  iSpread   chnget "k5"
  iDettack  = 0.01
  iMaxShake = iShake * 0.8
  iSel      = iNote % 3
  iSel      = (iNote == 54 ? 0 : (iNote == 83 ? 2 : iSel))
  iTr       = semitone((iNote - 60) * 0.5 + (iPitch - 0.5) * 12)
  iPan      = 0.5 + (iSel - 1) * 0.3 * iSpread

  ; original score values: tambourine 0.1 32 0.47 2300 5600 8100,
  ; bamboo 0.4 1.25 0.0 2800 2240 3360, sleigh bells 0.7 1.25 0.17 2500 5300 6500
  if iSel == 0 then
    iLev    chnget "f1"
    iNum    = 2 + iDens * 60
    iDamp   = 0.3 + iDampK * 0.45
    aSig    tambourine 0.15 * iVel * iLev, iDettack, iNum, iDamp, iMaxShake, 2300 * iTr, 5600 * iTr, 8100 * iTr
  elseif iSel == 1 then
    iLev    chnget "f2"
    iNum    = 0.5 + iDens * 3
    iDamp   = iDampK * 0.1
    aSig    bamboo 0.5 * iVel * iLev, iDettack, iNum, iDamp, iMaxShake, 2800 * iTr, 2240 * iTr, 3360 * iTr
  else
    iLev    chnget "f3"
    iNum    = 0.5 + iDens * 3
    iDamp   = 0.1 + iDampK * 0.25
    aSig    sleighbells 0.8 * iVel * iLev, iDettack, iNum, iDamp, iMaxShake, 2500 * iTr, 5300 * iTr, 6500 * iTr
  endif

  aSig      dcblock aSig
            outs aSig * sqrt(1 - iPan), aSig * sqrt(iPan)
endin

instr 99
  chnset active:k(2), "voices"
endin
alwayson 99

</CsInstruments>
<CsScore>
f 0 z
</CsScore>
</CsoundSynthesizer>
