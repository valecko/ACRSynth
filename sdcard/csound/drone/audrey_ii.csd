<CsoundSynthesizer>
; ACRSynth Csound: Audrey II feedback drone (comb resonator in a feedback loop
; with filters, reverb and echo; monophonic, the last held key sets the pitch).
; Adapted for ACRSynth from gosub/csound-explore sccode/audreyII.csd
; (commit 8e2745f, GPLv3).
; Changes: MIDI keys set the pitch and open the gate, knobs replace the named
; channels, the random drift (instr 2) is scaled by a fader, voice count.
;
; Knobs:  k1 feedback gain, k2 body (delay), k3 lowpass, k4 highpass,
;         k5 reverb mix, k6 reverb decay, k7 echo send, k8 echo time
; Faders: f1 echo feedback, f2 random drift, f3 gate fade time
; MIDI:   all channels, the drone sounds while a key is held
<CsOptions>
</CsOptions>
<CsInstruments>
sr = 48000
ksmps = 32
nchnls = 2
0dbfs = 1

massign 0, 1

chn_k "k1", 1, 2, 0.70, 0, 1
chn_k "k2", 1, 2, 0.20, 0, 1
chn_k "k3", 1, 2, 0.75, 0, 1
chn_k "k4", 1, 2, 0.10, 0, 1
chn_k "k5", 1, 2, 0.30, 0, 1
chn_k "k6", 1, 2, 0.40, 0, 1
chn_k "k7", 1, 2, 0.20, 0, 1
chn_k "k8", 1, 2, 0.10, 0, 1
chn_k "f1", 1, 2, 0.35, 0, 1
chn_k "f2", 1, 2, 0.30, 0, 1
chn_k "f3", 1, 2, 0.15, 0, 1
chn_k "voices", 2
; chn_k sets only the hints: the values are set here
chnset 0.70, "k1"
chnset 0.20, "k2"
chnset 0.75, "k3"
chnset 0.10, "k4"
chnset 0.30, "k5"
chnset 0.40, "k6"
chnset 0.20, "k7"
chnset 0.10, "k8"
chnset 0.35, "f1"
chnset 0.30, "f2"
chnset 0.15, "f3"

gkNote init 48
gkGate init 0


; MIDI key: sets the pitch (the gate is computed in instr 3)
instr 1
  iNote  notnum
  gkNote = iNote
endin

; random drift (original instr 2 drove all channels with rsplines)
instr 2
  kDrift    chnget "f2"
  gkdFreq   rspline -1, 1, 0.005, 0.02
  gkdFb     rspline -1, 1, 0.01, 0.04
  gkdBody   rspline -1, 1, 0.02, 0.08
  gkdLpf    rspline -1, 1, 0.01, 0.05
  gkdVmix   rspline -1, 1, 0.005, 0.02
  gkdEtime  rspline -1, 1, 0.01, 0.04
  gkdFreq   = gkdFreq * kDrift
  gkdFb     = gkdFb * kDrift
  gkdBody   = gkdBody * kDrift
  gkdLpf    = gkdLpf * kDrift
  gkdVmix   = gkdVmix * kDrift
  gkdEtime  = gkdEtime * kDrift
endin

instr 3
  ; original channel ranges: freq 16-72 (MIDI note), fbGain -60..12 dB,
  ; body 0.001-0.1 s, lpf 100-18000, hpf 10-4000, verbMix 0-1, verbDecay 0.2-1,
  ; echoSend 0-1, echoTime 0.05-5, echoFb 0-1.5
  kRawFbG    = -20 + chnget:k("k1") * 30 + gkdFb * 5
  kRawBody   = 0.001 + pow(limit(chnget:k("k2") + gkdBody * 0.2, 0, 1), 2) * 0.099
  kRawLpf    = 100 * pow(180, limit(chnget:k("k3") + gkdLpf * 0.2, 0, 1))
  kRawHpf    = 10 * pow(400, chnget:k("k4"))
  kRawVmix   = limit(chnget:k("k5") + gkdVmix * 0.2, 0, 1)
  kRawVdec   = 0.2 + chnget:k("k6") * 0.79
  kRawEsend  chnget "k7"
  kRawEtime  = 0.05 + pow(limit(chnget:k("k8") + gkdEtime * 0.1, 0, 1), 2) * 4.95
  kRawEfb    = chnget:k("f1") * 1.2
  ; gate open while any key is held (instances in release not counted)
  gkGate     = (active:k(1, 0, 1) > 0 ? 1 : 0)
  kFade      = 0.05 + chnget:k("f3") * 3
  kRawFreq   = limit(gkNote + gkdFreq * 2, 12, 96)

  kFreq   portk kRawFreq, 0.2, 48
  kFbAmp  = ampdb(portk(kRawFbG, 0.05, -20))
  kBody   portk kRawBody, 1.0, 0.01
  kLpf    portk kRawLpf, 0.05, 12000
  kHpf    portk kRawHpf, 0.05, 60
  kVmix   portk kRawVmix, 0.05, 0.3
  kVdecay portk kRawVdec, 0.05, 0.5
  kEsend  portk kRawEsend, 0.05, 0
  kEtime  portk kRawEtime, 0.5, 0.3
  kEfb    portk kRawEfb, 0.05, 0.5
  ; linear fade (portk would only approach zero): kFade seconds from 0 to full
  kVol    init 0
  kStep   = ksmps / (sr * kFade)
  kVol    = kVol + limit(gkGate - kVol, -kStep, kStep)

  kPitch  = cpsmidinn(kFreq)
  kPeriod = 1 / kPitch

  iDamp = -(log(0.98)) * sr / 6.2831853

  aFbL    init 0
  aFbR    init 0
  aEchoRL init 0
  aEchoRR init 0

  ; the seed noise is gated too, so the loop dies out when no key is held
  aSeedL  noise ampdbfs(-90) * gkGate, 0
  aSeedR  noise ampdbfs(-90) * gkGate, 0
  aSigL   = aSeedL + (aFbL * kFbAmp)
  aSigR   = aSeedR + (aFbR * kFbAmp)

  kRvt    = kPeriod * 31
  aVcombL vcomb aSigL, kRvt, kPeriod, 0.2
  aVcombR vcomb aSigR, kRvt, kPeriod, 0.2
  aSigL   tone  aVcombL, iDamp
  aSigR   tone  aVcombR, iDamp

  aSigL   = tanh(aSigL * 1.5)
  aSigR   = tanh(aSigR * 1.5)

  aSigL   butterlp aSigL, kLpf
  aSigR   butterlp aSigR, kLpf
  aSigL   butterhp aSigL, kHpf
  aSigR   butterhp aSigR, kHpf
  aSigL   dcblock aSigL
  aSigR   dcblock aSigR

  aWetL, aWetR freeverb aSigL, aSigR, kVdecay, 0.5
  aVerbL  = aSigL * (1 - kVmix) + aWetL * kVmix
  aVerbR  = aSigR * (1 - kVmix) + aWetR * kVmix

  kBodyR  = max(1/sr, kBody - (4/sr))

        adum1 delayr 0.25
  aFbL  deltap3 kBody
        delayw aVerbL

        adum2 delayr 0.25
  aFbR  deltap3 kBodyR
        delayw aVerbR

  aEchoTL butterbp aEchoRL, 800, 800
  aEchoTR butterbp aEchoRR, 800, 800
  aEchoTL = tanh(aEchoTL)
  aEchoTR = tanh(aEchoTR)

  aEchoInL = (aVerbL * kEsend) + (aEchoTL * kEfb)
  aEchoInR = (aVerbR * kEsend) + (aEchoTR * kEfb)

        adum3 delayr 5.0
  aEchoOL deltap3 kEtime
        delayw aEchoInL

        adum4 delayr 5.0
  aEchoOR deltap3 kEtime
        delayw aEchoInR

  aEchoRL = aEchoOL
  aEchoRR = aEchoOR

  aVol    interp kVol * 0.6
  aOutL   = (aVerbL + aEchoOL) * 0.5 * aVol
  aOutR   = (aVerbR + aEchoOR) * 0.5 * aVol

  aOutL   limit aOutL, -0.7, 0.7
  aOutR   limit aOutR, -0.7, 0.7

          outs aOutL, aOutR
endin

instr 99
  chnset active:k(1), "voices"
endin
alwayson 2
alwayson 3
alwayson 99

</CsInstruments>
<CsScore>
f 0 z
</CsScore>
</CsoundSynthesizer>
