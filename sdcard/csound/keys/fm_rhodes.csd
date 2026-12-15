<CsoundSynthesizer>
; ACRSynth Csound: FM Rhodes (DX7 style 4 operator electric piano, STK Rhodey).
; Adapted for ACRSynth from gosub/csound-explore sccode/fm_rhodes.csd
; (commit 8e2745f, GPLv3), a port of "FM Rhodes" by snappizz
; (http://sccode.org/1-522), itself a port of STK's Rhodey.
; Changes: MIDI notes and knobs instead of p-fields, release envelopes (madsr),
; pitch bend, decay knob, the sequencer (instr 2) removed, voice count.
;
; Knobs:  k1 modulation index (bark), k2 tine mix, k3 tremolo rate,
;         k4 tremolo depth, k5 decay, k6 release, k7 pan spread
; MIDI:   all channels, velocity -> level and brightness, pitch bend +-2
;         semitones, mod wheel (CC 1) -> tremolo depth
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
chn_k "k2", 1, 2, 0.20, 0, 1
chn_k "k3", 1, 2, 0.40, 0, 1
chn_k "k4", 1, 2, 0.10, 0, 1
chn_k "k5", 1, 2, 0.50, 0, 1
chn_k "k6", 1, 2, 0.15, 0, 1
chn_k "k7", 1, 2, 0.30, 0, 1
chn_k "voices", 2
; chn_k sets only the hints: the values are set here
chnset 0.20, "k1"
chnset 0.20, "k2"
chnset 0.40, "k3"
chnset 0.10, "k4"
chnset 0.50, "k5"
chnset 0.15, "k6"
chnset 0.30, "k7"

giSine ftgen 0,0,2048,10,1

instr 1
 ; original p-fields: freq pan amp vel modIndex mix lfoSpeed lfoDepth
 ifreq  cpsmidi
 ivel   veloc 0.3, 1
 imodIndex chnget "k1"
 imix   chnget "k2"
 iDec   chnget "k5"
 iRel   chnget "k6"
 iSpread chnget "k7"
 kRate  chnget "k3"
 kDepth chnget "k4"
 kMod   midictrl 1, 0, 1
 kBend  pchbend 0, 2
 iNote  notnum
 ipan   = 0.5 + (iNote - 60) / 48 * iSpread
 iamp   = 0.25

 ifreq = ifreq * 2
 kfreq = ifreq * semitone(kBend)
 iD    = 0.2 + iDec * iDec * 4  ; original decays 1.0 - 1.5 s
 iR    = 0.04 + iRel * iRel * 2

 aenv1 madsr 0.001, 1.25 * iD, 0.0, iR
 aenv2 madsr 0.001, 1.00 * iD, 0.0, iR
 aenv3 madsr 0.001, 1.50 * iD, 0.0, iR
 aenv4 madsr 0.001, 1.50 * iD, 0.0, iR

 aosc4 poscil 1, kfreq * 0.5
 aosc4 = aosc4 * 2 * 0.535887 * imodIndex * aenv4 * ivel

 aphase3 phasor kfreq
 aosc3 tablei aphase3+aosc4, giSine, 1, 0, 1
 aosc3 = aosc3 * aenv3 * ivel

 aosc2 poscil 1, kfreq*15
 aosc2 = aosc2 * 0.108819 * aenv2 * ivel

 aphase1 phasor kfreq
 aosc1 tablei aphase1+aosc2, giSine, 1, 0, 1
 aosc1 = aosc1 * aenv1 * ivel

 asnd = aosc3 * (1-imix) + aosc1 * imix
 aenv madsr 0.0001, 0, 1, iR
 alfo poscil limit(kDepth + kMod, 0, 1), (0.05 + kRate * 0.95) * 12
 alfo = alfo + 1
 asnd = asnd * aenv * alfo

 aleft, aright pan2 asnd*iamp, limit(ipan, 0, 1)
 outs aleft, aright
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
