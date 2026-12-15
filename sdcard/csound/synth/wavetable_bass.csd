<CsoundSynthesizer>
; ACRSynth Csound: wavetable bass (3 detuned wavetable oscillators + sine sub,
; tanh drive, lowpass with random motion). Adapted for ACRSynth from
; gosub/csound-explore sccode/wavetable_bass.csd (commit 8e2745f, GPLv3),
; a port of "wavetable bass" by snappizz (http://sccode.org/1-57b).
; Changes: MIDI notes and knobs, 64 frames x 1024 samples instead of 256 x 2048
; (shorter load on the Pi), only the "taffy" formula, voice count.
;
; Knobs:  k1 wavetable position, k2 position motion, k3 motion rate,
;         k4 cutoff, k5 cutoff motion, k6 detune, k7 sub level, k8 release
; Faders: f1 drive
; MIDI:   all channels, velocity -> level, pitch bend +-2 semitones
<CsOptions>
</CsOptions>
<CsInstruments>
sr = 48000
ksmps = 32
nchnls = 2
0dbfs = 1

massign 0, 1
prealloc 1, 8

chn_k "k1", 1, 2, 0.20, 0, 1
chn_k "k2", 1, 2, 0.80, 0, 1
chn_k "k3", 1, 2, 0.40, 0, 1
chn_k "k4", 1, 2, 0.50, 0, 1
chn_k "k5", 1, 2, 0.70, 0, 1
chn_k "k6", 1, 2, 0.25, 0, 1
chn_k "k7", 1, 2, 0.70, 0, 1
chn_k "k8", 1, 2, 0.15, 0, 1
chn_k "f1", 1, 2, 0.30, 0, 1
chn_k "voices", 2
; chn_k sets only the hints: the values are set here
chnset 0.20, "k1"
chnset 0.80, "k2"
chnset 0.40, "k3"
chnset 0.50, "k4"
chnset 0.70, "k5"
chnset 0.25, "k6"
chnset 0.70, "k7"
chnset 0.15, "k8"
chnset 0.30, "f1"

#define PI #3.14159265#
giframes = 64
gisamples = 1024
gibuffers[] init giframes

; taffy
; {|x, z| sin(x*2pi) * cos(x*pi) * cos(z*pi*pi*(abs(pow(x*2, 3)-1)))}
opcode taffy,i,ii
 ix,iz xin
 ival = sin(ix*2*$PI) * cos(ix*$PI) * cos(iz * $PI * $PI * (abs(pow:i(ix*2, 3) - 1)))
 xout ival
endop

; builds the wavetable frames once, before the first note
instr Build
 iframe = 0
 until iframe == giframes do
  isample = 0
  gibuffers[iframe] = ftgen(0, 0, gisamples, 10, 0)
  until isample == gisamples do
   iz = iframe/(giframes-1)
   ix = isample/(gisamples-1)
   ival taffy ix, iz
   tablew ival, isample, gibuffers[iframe], 0
   isample += 1
  od
  iframe += 1
 od
 turnoff
endin
schedule "Build", 0, 1

instr 1
 iamp   veloc 0.05, 0.22
 iRel   chnget "k8"
 kPos   chnget "k1"
 kPosM  chnget "k2"
 kRate  chnget "k3"
 kCut   chnget "k4"
 kCutM  chnget "k5"
 kDet   chnget "k6"
 kSub   chnget "k7"
 kDrive chnget "f1"
 kBend  pchbend 0, 2
 iNote  notnum
 kfreq  = cpsmidinn(iNote + kBend)

 ; original: table rspline 0..1 at 11 Hz, cubed; filter rspline 400..8000 Hz at 6.3 Hz
 kRateHz = 0.2 + kRate * kRate * 20
 ktable rspline 0, 1.0, kRateHz, kRateHz
 ktable = kPos + pow(ktable, 3) * kPosM
 ktable limit ktable * (giframes - 1), 0, giframes - 1
 kDetR  = semitone(kDet * 0.4)
 aphs1 phasor kfreq
 aphs2 phasor kfreq*kDetR
 aphs3 phasor kfreq/kDetR
 aosc1 tableikt aphs1, gibuffers[ktable], 1
 aosc2 tableikt aphs2, gibuffers[ktable], 1
 aosc3 tableikt aphs3, gibuffers[ktable], 1
 asig = aosc1 + aosc2 + aosc3
 asub poscil db(-3) * kSub * 1.4, kfreq/2
 asig = tanh((asig + asub) * (0.6 + kDrive * 3))
 kfilt rspline 0.0, 1.0, 6.3, 6.3
 kfilt = 100 * pow(80, limit(kCut + (kfilt - 0.5) * kCutM, 0, 1))
 asig lowpass2 asig, kfilt, 1/0.8
 aenv madsr 0.01, 0.3, 0.7, 0.03 + iRel * iRel * 2
 asig = asig * aenv * iamp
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
