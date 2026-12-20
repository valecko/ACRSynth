//
// linndrumaudio.cpp
//
// ACRSynth: engine LinnDrum – zvuková část LinnDrum, port linndrum_audio_device
// z MAME (BSD-3-Clause, m1macrophage), viz linndrumaudio.h. Konstanty součástek
// a vzorce jsou převzaté z MAME včetně označení ze schématu (R.., C.., U..).
//
// This file is part of ACRSynth (mt32-pi fork), GPLv3+.
//

#include "synth/linndrum/linndrumaudio.h"

#include <math.h>

namespace
{
	// Napájení
	constexpr float VPLUS = 15.0f;
	constexpr float VMINUS = -15.0f;
	constexpr float VCC = 5.0f;

	constexpr float Pi = 3.14159265358979f;

	// rescap.h (MAME)
	constexpr float ResK(float r) { return r * 1e3f; }
	constexpr float CapU(float c) { return c * 1e-6f; }
	constexpr float CapP(float c) { return c * 1e-12f; }
	constexpr float Divider(float r1, float r2) { return r2 / (r1 + r2); }
	constexpr float Parallel(float r1, float r2) { return r1 * r2 / (r1 + r2); }
	constexpr float Monostable555(float r, float c) { return 1.1f * r * c; }

	// Logaritmický potenciometr (RES_AUDIO_POT_LAW, střed 10 %)
	float AudioPotLaw(float x)
	{
		constexpr float B = 81.0f; // (1 / 0.1 - 1)^2
		constexpr float A = 1.0f / (B - 1.0f);
		return A * powf(B, x) - A;
	}

	inline float Clamp(float x, float lo, float hi) { return x < lo ? lo : (x > hi ? hi : x); }

	// Vstupní impedance CV 74LS627, rozsahy taktů (MAME)
	constexpr float LS627InputR = ResK(100);
	constexpr float MuxTimerHz[2] = {250000.0f, 2330000.0f}; // C14 330 pF
	constexpr float SnareTimerHz[2] = {8000.0f, 80000.0f};   // C111 0,01 uF (tom stejně)
	constexpr int MuxTicksPerVoice = 4;

	// DAC-76: úrovně segmentů, výstup proud → napětí
	constexpr int DacLevel[8] = {0, 33, 99, 231, 495, 1023, 2079, 4191};
	constexpr float DacFullScaleMult = 3.8f; // datasheet
	constexpr float RDacI2V = ResK(2.49f);
	constexpr float MuxDacIref = VPLUS / (ResK(15) + ResK(15)); // R55 + R57

	constexpr float ROnCD4053 = 125.0f;
	// Dělič R60 / R62 pro tišší variantu mux hlasů
	constexpr float MuxAttenuation = Divider(ResK(10), ResK(3.3f) + ROnCD4053);

	// Obálka hi-hatu
	constexpr float HatC22 = CapU(1);
	constexpr float HatR33 = 1e6f;
	constexpr float HatR34 = ResK(10);
	constexpr float HatDecayPotRMax = ResK(100);
	constexpr float HatEg2Cv = Divider(ResK(8.2f), ResK(10)); // R67, R66
	constexpr float HatHold = Monostable555(ResK(510), CapU(0.01f)); // R8, C4
	constexpr float Cem3360MaxGainCv = 1.93f;

	// Obálka filtru (linndrum_vcf_eg_device)
	constexpr float VcfTimerHold = Monostable555(ResK(510), CapU(0.01f)); // R9, C7
	constexpr float VcfEgRCharge = Parallel(ResK(10), 1e6f);              // R139 || R142
	constexpr float VcfEgRDischarge = 1e6f;                                // R142
	constexpr float VcfEgVTarget = VCC * Divider(ResK(10), 1e6f);
	constexpr float VcfEgC = CapU(0.1f); // C70
	constexpr float VcfCvTrimmerMax = ResK(10);
	constexpr float VcfCvROffset = ResK(47);         // R137
	constexpr float VcfCvRSummerFeedback = ResK(2.4f); // R136
	constexpr float VcfCvRDividerBottom = ResK(1);   // R128
	// CEM3320
	constexpr float Cem3320REq = Parallel(ResK(100), 1e6f);
	constexpr float Cem3320Ai0 = 0.9f;
	constexpr float Cem3320Vt = 0.0252f;
	constexpr float Cem3320Drive = 1.0f / 5.0f;

	// Mix
	constexpr float MixerRPreFader[CLinnDrumAudio::NumMixChannels] = {
		0, 0, 0, ResK(5.1f), 0, 0, 0, ResK(10), ResK(5.1f), ResK(10), ResK(10), 0, 0, ResK(5.1f), ResK(2.4f)};
	constexpr float MixerRFeedback = ResK(33);
	constexpr float OutputRInput = ResK(10);
	constexpr float OutputRFeedback = ResK(10);
	constexpr float OutputCFeedback = CapP(1000);
	constexpr float VoltageToSound = 0.2f;
	constexpr float CVoice = CapU(10);

	float Ls627Freq(const float Range[2], float nCv)
	{
		return Range[0] + (Range[1] - Range[0]) / VCC * nCv;
	}

	// get_snare_tom_pitch_cv (vnější CV = 0)
	float SnareTomPitchCv(float nVTune)
	{
		constexpr float R96 = ResK(30), R97 = ResK(47), R100 = ResK(10);
		const float nOpampOut = nVTune + nVTune * R96 / R97;
		return Clamp(nOpampOut * Divider(R100, LS627InputR), 0.0f, VCC);
	}

	// Napětí DAC pro bajt vzorku (tabulka, Iref = 1)
	struct TDacTable
	{
		float Value[256];
		TDacTable()
		{
			for (int n = 0; n < 256; ++n)
			{
				const int nChord = (n >> 4) & 7;
				const int nStep = n & 15;
				const int nOut = DacLevel[nChord] + nStep * (2 << nChord);
				Value[n] = ((n & 0x80) ? 1.0f : -1.0f) * static_cast<float>(nOut) / 8031.0f;
			}
		}
	};
	const TDacTable DacTable;
}

constexpr size_t CLinnDrumAudio::RomSize[];
constexpr float CLinnDrumAudio::DefaultKnob[];

float CLinnDrumAudio::DecodeDac(uint8_t nSample)
{
	return DacTable.Value[nSample];
}

CLinnDrumAudio::CLinnDrumAudio(unsigned nSampleRate)
	: m_nSampleRate(static_cast<float>(nSampleRate)),
	  m_pRom{},
	  m_nMasterVolume(DefaultMasterVolume),
	  m_nMuxRate(0),
	  m_nHatHoldSamples(0),
	  m_bHatOpen(false),
	  m_bHatTriggered(false),
	  m_bSidestick(false),
	  m_nSnareIref(0),
	  m_nSnareRate(0),
	  m_bTomSelected(false),
	  m_nTomPitch(TomLowConga),
	  m_nTomOutput(-1),
	  m_nTomRate(0),
	  m_nMasterGain(0)
{
	for (unsigned i = 0; i < NumKnobs; ++i)
		m_nKnob[i] = DefaultKnob[i];
	for (unsigned i = 0; i < NumMixChannels; ++i)
	{
		m_nVolume[i] = 100.0f;
		m_nPan[i] = 50.0f;
	}
	for (unsigned i = 0; i < NumMuxVoices; ++i)
		m_nMuxGain[i] = MuxAttenuation;

	// Bas: R135 = 18k, R133 = 5,1k, C 150 pF, trimr 29; tom: 10k, 10k, 330 pF, trimr 13
	InitVcf(m_BassVcf, CapP(150), ResK(18), ResK(5.1f), 29.0f);
	InitVcf(m_TomVcf, CapP(330), ResK(10), ResK(10), 13.0f);

	m_SnareLpf.nCoef = RcCoef(RDacI2V, CapP(2700)); // R127-C65, ~23,7 kHz
	m_OutLpf[0].nCoef = m_OutLpf[1].nCoef = RcCoef(OutputRFeedback, OutputCFeedback); // ~15,9 kHz
	m_HatEg.nCoef = RcCoef(HatR33, HatC22);

	SnareWrite(0);
	TomWrite(0, false);
	UpdateMuxPitch();
	UpdateSnarePitch();
	UpdateHatDecay();
	for (unsigned i = 0; i < NumMixChannels; ++i)
		UpdateMix(i);
	UpdateMaster();
}

float CLinnDrumAudio::RcCoef(float nR, float nC) const
{
	return 1.0f - expf(-1.0f / (nR * nC * m_nSampleRate));
}

void CLinnDrumAudio::InitVcf(TVcf& Vcf, float nCapacitor, float nEgOutputR, float nCvSummerR, float nTrimmer)
{
	Vcf.nOutputR = nEgOutputR;
	Vcf.nCvScale = Divider(nCvSummerR, VcfCvRDividerBottom);
	Vcf.nCvToFreq = Cem3320Ai0 / (2.0f * Pi * Cem3320REq * nCapacitor);

	// Proud trimru posunu CV (update_freq_cv_offset)
	const float R = VcfCvROffset;
	const float R2 = VcfCvTrimmerMax * nTrimmer / 100.0f;
	const float R1 = VcfCvTrimmerMax - R2;
	const float nVx = (R * R1 * VMINUS + R * R2 * VPLUS) / (R * R1 + R * R2 + R1 * R2);
	Vcf.nOffsetCurrent = nVx / R;

	Vcf.Eg.nV = 0.0f;
	Vcf.Eg.nTarget = 0.0f;
	Vcf.Eg.nCoef = RcCoef(VcfEgRDischarge, VcfEgC);
	Vcf.nHoldSamples = 0.0f;
}

void CLinnDrumAudio::TriggerVcf(TVcf& Vcf)
{
	Vcf.Eg.nCoef = RcCoef(VcfEgRCharge, VcfEgC);
	Vcf.Eg.nTarget = VcfEgVTarget;
	Vcf.nHoldSamples = VcfTimerHold * m_nSampleRate;
}

float CLinnDrumAudio::ProcessVcf(TVcf& Vcf, float nInput)
{
	// Obálka: náběh po dobu monostabilního 555, pak vybíjení přes 1M
	if (Vcf.nHoldSamples > 0.0f)
	{
		Vcf.nHoldSamples -= 1.0f;
		if (Vcf.nHoldSamples <= 0.0f)
		{
			Vcf.Eg.nCoef = RcCoef(VcfEgRDischarge, VcfEgC);
			Vcf.Eg.nTarget = 0.0f;
		}
	}
	Vcf.Eg.nV += (Vcf.Eg.nTarget - Vcf.Eg.nV) * Vcf.Eg.nCoef;

	// Ticho na vstupu a dozněný filtr: výpočet frekvence se přeskočí
	constexpr float Quiet = 1e-7f;
	if (fabsf(nInput) < Quiet && fabsf(Vcf.nState[0]) < Quiet && fabsf(Vcf.nState[1]) < Quiet &&
	    fabsf(Vcf.nState[2]) < Quiet && fabsf(Vcf.nState[3]) < Quiet)
	{
		Vcf.nState[0] = Vcf.nState[1] = Vcf.nState[2] = Vcf.nState[3] = 0.0f;
		return 0.0f;
	}

	// CV a frekvence pólu CEM3320
	const float nCv = -(Vcf.Eg.nV / Vcf.nOutputR + Vcf.nOffsetCurrent) * VcfCvRSummerFeedback * Vcf.nCvScale;
	float nFreq = Vcf.nCvToFreq * expf(-nCv / Cem3320Vt);
	nFreq = Clamp(nFreq, 10.0f, 0.45f * m_nSampleRate);
	const float g = tanf(Pi * nFreq / m_nSampleRate);
	const float G = g / (1.0f + g);

	// Vstup (R87 = 91k k R_EQ ≈ zisk 1) se saturací, 4 póly TPT
	float x = tanhf(nInput * (Cem3320REq / ResK(91)) * Cem3320Drive) / Cem3320Drive;
	for (float& s : Vcf.nState)
	{
		const float v = (x - s) * G;
		const float y = v + s;
		s = y + v;
		x = y;
	}
	return x;
}

void CLinnDrumAudio::Reset()
{
	for (unsigned i = 0; i < NumMuxVoices; ++i)
	{
		MuxDrumWrite(i, 0, false);
		m_Mux[i] = TCounter();
	}
	SnareWrite(0);
	m_Snare = TCounter();
	TomWrite(0, false);
	m_Tom = TCounter();

	TVcf* const Vcfs[] = {&m_BassVcf, &m_TomVcf};
	for (TVcf* p : Vcfs)
	{
		p->Eg.nV = 0.0f;
		p->Eg.nTarget = 0.0f;
		p->nHoldSamples = 0.0f;
		for (float& s : p->nState)
			s = 0.0f;
	}
	m_HatEg.nV = 0.0f;
	m_HatEg.nTarget = 0.0f;
	m_nHatHoldSamples = 0.0f;
	m_bHatTriggered = false;
	UpdateHatDecay();
	m_SnareLpf.nState = 0.0f;
	for (TOnePole& f : m_Hpf)
		f.nState = 0.0f;
	m_OutLpf[0].nState = m_OutLpf[1].nState = 0.0f;
}

uint8_t CLinnDrumAudio::RomByte(TRom Rom, uint32_t nAddress) const
{
	const uint8_t* pData = m_pRom[Rom];
	return pData && nAddress < RomSize[Rom] ? pData[nAddress] : 0;
}

void CLinnDrumAudio::MuxDrumWrite(unsigned nVoice, uint8_t nData, bool bStrobe)
{
	if (nVoice >= NumMuxVoices)
		return;

	TCounter& Voice = m_Mux[nVoice];
	Voice.bCounting = nData & 1;
	if (!Voice.bCounting)
		Voice.nAddress = 0;

	// CD4053 (U90B): bez bitu 1 dělič, tleskání a zvon vždy plně
	const bool bAttenuate = !(nData & 2) && nVoice != MuxClap && nVoice != MuxCowbell;
	m_nMuxGain[nVoice] = bAttenuate ? MuxAttenuation : 1.0f;

	if (nVoice == MuxBass)
	{
		if (bStrobe)
			TriggerVcf(m_BassVcf);
	}
	else if (nVoice == MuxHat)
	{
		m_bHatOpen = (nData & 4) != 0;
		m_bHatTriggered = bStrobe;
		if (bStrobe)
			m_nHatHoldSamples = HatHold * m_nSampleRate;
		UpdateHatDecay();
	}
}

void CLinnDrumAudio::SnareWrite(uint8_t nData)
{
	m_Snare.bCounting = nData & 1;
	if (!m_Snare.bCounting)
	{
		m_Snare.nAddress = 0;
		m_Snare.nCur = 0.0f; // DAC vypnutý, výstup 0
	}
	m_bSidestick = (nData & 2) != 0;

	// Referenční proud DAC z bitů 2 a 3 (R69–R72)
	constexpr float R0 = ResK(3.3f), R1 = ResK(380), R2 = ResK(22), R3 = ResK(5.6f);
	constexpr float a = R0 * R2 * R3, b = R0 * R1 * R3, c = R0 * R1 * R2, d = R1 * R2 * R3;
	const float v2 = (nData & 4) ? VCC : 0.0f;
	const float v3 = (nData & 8) ? VCC : 0.0f;
	m_nSnareIref = (a * VPLUS + b * v2 + c * v3) / (R0 * (a + b + c + d));
}

void CLinnDrumAudio::TomWrite(uint8_t nData, bool bStrobe)
{
	m_Tom.bCounting = nData & 1;
	if (!m_Tom.bCounting)
	{
		m_Tom.nAddress = 0;
		m_Tom.nCur = 0.0f;
	}
	m_bTomSelected = (nData & 2) != 0;

	// bitswap<3>(data, 1, 3, 2): C = D1, B = D3, A = D2
	const unsigned nVariation = ((nData >> 1) & 1) << 2 | ((nData >> 3) & 1) << 1 | ((nData >> 2) & 1);
	switch (nVariation)
	{
		case 0: m_nTomPitch = TomLowConga; break;
		case 1: m_nTomPitch = TomHiConga; break;
		case 4: m_nTomPitch = TomLowToms; break;
		case 5: m_nTomPitch = TomMidToms; break;
		case 6: m_nTomPitch = TomHiToms; break;
		default: m_nTomPitch = -1; break; // chyba firmwaru, výška zůstane
	}
	UpdateTomPitch();
	m_nTomOutput = m_Tom.bCounting ? m_nTomPitch : -1;

	if (bStrobe)
		TriggerVcf(m_TomVcf);
}

void CLinnDrumAudio::SetKnob(TKnob Knob, float nPercent)
{
	if (Knob >= NumKnobs)
		return;
	m_nKnob[Knob] = Clamp(nPercent, 0.0f, 100.0f);
	if (Knob == KnobSnare)
		UpdateSnarePitch();
	else if (Knob == KnobHatDecay)
		UpdateHatDecay();
	else if (Knob == KnobMuxTuning)
		UpdateMuxPitch();
	else
		UpdateTomPitch();
}

void CLinnDrumAudio::SetVolume(TMix Mix, float nPercent)
{
	if (Mix >= NumMixChannels)
		return;
	m_nVolume[Mix] = Clamp(nPercent, 0.0f, 100.0f);
	UpdateMix(Mix);
}

void CLinnDrumAudio::SetPan(TMix Mix, float nPercent)
{
	if (Mix >= NumMixChannels)
		return;
	m_nPan[Mix] = Clamp(nPercent, 0.0f, 100.0f);
	UpdateMix(Mix);
}

void CLinnDrumAudio::SetMasterVolume(float nPercent)
{
	m_nMasterVolume = Clamp(nPercent, 0.0f, 100.0f);
	UpdateMaster();
}

void CLinnDrumAudio::UpdateMuxPitch()
{
	constexpr float PotMax = ResK(10), R19A = ResK(18);
	const float nBottom = m_nKnob[KnobMuxTuning] * PotMax / 100.0f;
	const float nTop = PotMax - nBottom;
	const float nCv = VPLUS * Divider(R19A + nTop, Parallel(nBottom, LS627InputR));
	m_nMuxRate = Ls627Freq(MuxTimerHz, nCv) / (NumMuxVoices * MuxTicksPerVoice);
}

void CLinnDrumAudio::UpdateSnarePitch()
{
	constexpr float PotMax = ResK(100), R101 = ResK(75), R98 = ResK(22);
	const float nBottom = m_nKnob[KnobSnare] * PotMax / 100.0f;
	const float nTop = PotMax - nBottom;
	const float nVPot = VPLUS * Divider(nTop, Parallel(nBottom, R101 + R98));
	m_nSnareRate = Ls627Freq(SnareTimerHz, SnareTomPitchCv(nVPot * Divider(R101, R98)));
}

float CLinnDrumAudio::GetTomRate(unsigned nTomVoice) const
{
	// Knob podle výšky (VOICE_TO_KNOB_MAP)
	static constexpr TKnob VoiceToKnob[NumTomVoices] = {KnobLoCongas, KnobHiCongas, KnobLoToms, KnobMidToms, KnobHiToms};
	if (nTomVoice >= NumTomVoices)
		return 0.0f;
	constexpr float PotMax = ResK(100);
	const float nBottom = m_nKnob[VoiceToKnob[nTomVoice]] * PotMax / 100.0f;
	const float nTop = PotMax - nBottom;
	const float nVMux = VPLUS * Divider(ResK(390) + nTop, nBottom);
	return Ls627Freq(SnareTimerHz, SnareTomPitchCv(nVMux));
}

void CLinnDrumAudio::UpdateTomPitch()
{
	if (m_nTomPitch >= 0)
		m_nTomRate = GetTomRate(static_cast<unsigned>(m_nTomPitch));
}

void CLinnDrumAudio::UpdateHatDecay()
{
	// Otevřený: vybíjení přes R33 (1M), zavřený: paralelně R34 + HIHAT DECAY
	float nR = HatR33;
	if (!m_bHatOpen)
		nR = Parallel(HatR33, HatR34 + ROnCD4053 + HatDecayPotRMax * m_nKnob[KnobHatDecay] / 100.0f);
	m_HatEg.nCoef = RcCoef(nR, HatC22);

	// Při spuštění drží 556 kondenzátor na VCC, pak vybíjení k 0
	if (m_bHatTriggered)
	{
		m_HatEg.nV = VCC;
		m_HatEg.nTarget = VCC;
	}
	else
		m_HatEg.nTarget = 0.0f;
}

void CLinnDrumAudio::UpdateMix(unsigned nChannel)
{
	// update_volume_and_pan (MAME); pan v MAME: 0 = vpravo, proto 100 − pan
	constexpr float RVolMax = ResK(5), RPanMax = ResK(10);
	constexpr float R1 = ResK(5.6f), R2 = ResK(5.6f), R3 = ResK(15), R4 = ResK(15);

	const float nVolume = m_nVolume[nChannel];
	if (nVolume <= 0.0f)
	{
		m_nGainLeft[nChannel] = m_nGainRight[nChannel] = 0.0f;
		return;
	}
	const float nRVolBottom = RVolMax * AudioPotLaw(nVolume / 100.0f);
	const float nRVolTop = RVolMax - nRVolBottom;
	const float nRPanLeft = (100.0f - m_nPan[nChannel]) * RPanMax / 100.0f;
	const float nRPanRight = RPanMax - nRPanLeft;

	const float r0 = MixerRPreFader[nChannel] + nRVolTop;
	const float nRRightGnd = R1 + Parallel(nRPanRight, R3);
	const float nRLeftGnd = R2 + Parallel(nRPanLeft, R4);
	const float nRWiperGnd = 1.0f / (1.0f / nRVolBottom + 1.0f / nRLeftGnd + 1.0f / nRRightGnd);
	const float nRVoiceGnd = r0 + nRWiperGnd;

	const float nVPot = 1.0f - r0 / nRVoiceGnd;
	const float nRight = (nVPot - nVPot / nRRightGnd * R1) * MixerRFeedback / R3;
	const float nLeft = (nVPot - nVPot / nRLeftGnd * R2) * MixerRFeedback / R4;
	// Sčítací zesilovače obracejí fázi
	m_nGainLeft[nChannel] = -nLeft;
	m_nGainRight[nChannel] = -nRight;
	// Oddělovací kondenzátor 10 uF do zátěže kanálu (horní propust pár Hz)
	m_Hpf[nChannel].nCoef = RcCoef(nRVoiceGnd, CVoice);
}

void CLinnDrumAudio::UpdateMaster()
{
	constexpr float RMax = ResK(10);
	const float nBottom = RMax * AudioPotLaw(m_nMasterVolume / 100.0f);
	const float nTop = RMax - nBottom;
	const float nVInput = Divider(nTop, Parallel(nBottom, OutputRInput));
	// Výstupní zesilovače obracejí fázi
	m_nMasterGain = -(nVInput * OutputRFeedback / OutputRInput) * VoltageToSound;
}

void CLinnDrumAudio::MuxTick(unsigned nVoice)
{
	TCounter& Voice = m_Mux[nVoice];
	if (Voice.bCounting)
	{
		++Voice.nAddress;
		if (Voice.nAddress >= RomSize[nVoice])
			MuxDrumWrite(nVoice, 0, false); // latch dat se vynuluje
	}
	Voice.nPrev = Voice.nCur;
	Voice.nCur = DacTable.Value[RomByte(static_cast<TRom>(nVoice), Voice.nAddress)];
}

void CLinnDrumAudio::SnareTick()
{
	m_Snare.nPrev = m_Snare.nCur;
	if (!m_Snare.bCounting)
		return;
	++m_Snare.nAddress;
	if (m_Snare.nAddress & 0x1000) // čítač došel na 4096
	{
		SnareWrite(0);
		return;
	}
	m_Snare.nCur = DacTable.Value[RomByte(m_bSidestick ? RomSidestick : RomSnare, m_Snare.nAddress)];
}

void CLinnDrumAudio::TomTick()
{
	m_Tom.nPrev = m_Tom.nCur;
	if (!m_Tom.bCounting)
		return;
	++m_Tom.nAddress;
	if (m_Tom.nAddress & 0x2000) // čítač došel na 8192
	{
		TomWrite(0, false);
		return;
	}
	m_Tom.nCur = DacTable.Value[RomByte(m_bTomSelected ? RomTom : RomConga, m_Tom.nAddress)];
}

unsigned CLinnDrumAudio::GetActiveVoices() const
{
	unsigned n = (m_Snare.bCounting ? 1 : 0) + (m_Tom.bCounting ? 1 : 0);
	for (const TCounter& Voice : m_Mux)
		n += Voice.bCounting ? 1 : 0;
	return n;
}

void CLinnDrumAudio::Render(float* pOut, size_t nFrames)
{
	const float nMuxStep = m_nMuxRate / m_nSampleRate;
	constexpr float MuxVolts = DacFullScaleMult * RDacI2V * MuxDacIref;

	for (size_t n = 0; n < nFrames; ++n)
	{
		float nIn[NumMixChannels];

		// Mux hlasy: takt, interpolovaná hodnota DAC, dělič hlasitosti
		float nMux[NumMuxVoices];
		for (unsigned v = 0; v < NumMuxVoices; ++v)
		{
			TCounter& Voice = m_Mux[v];
			Voice.nPhase += nMuxStep;
			while (Voice.nPhase >= 1.0f)
			{
				Voice.nPhase -= 1.0f;
				MuxTick(v);
			}
			nMux[v] = (Voice.nPrev + (Voice.nCur - Voice.nPrev) * Voice.nPhase) * MuxVolts * m_nMuxGain[v];
		}

		// Basový buben přes VCF a invertor
		nIn[MixBass] = -ProcessVcf(m_BassVcf, nMux[MuxBass]);

		// Hi-hat přes VCA s obálkou
		if (m_nHatHoldSamples > 0.0f)
		{
			m_nHatHoldSamples -= 1.0f;
			if (m_nHatHoldSamples <= 0.0f)
			{
				m_bHatTriggered = false;
				UpdateHatDecay();
			}
		}
		m_HatEg.nV += (m_HatEg.nTarget - m_HatEg.nV) * m_HatEg.nCoef;
		nIn[MixHihat] = nMux[MuxHat] * Clamp(m_HatEg.nV * HatEg2Cv, 0.0f, Cem3360MaxGainCv) / Cem3360MaxGainCv;

		nIn[MixRide] = nMux[MuxRide];
		nIn[MixCrash] = nMux[MuxCrash];
		nIn[MixCabasa] = nMux[MuxCabasa];
		nIn[MixTamb] = nMux[MuxTambourine];
		nIn[MixCowbell] = nMux[MuxCowbell];
		nIn[MixClaps] = nMux[MuxClap];

		// Virbl / sidestick: DAC s proměnným Iref a RC dolní propust
		m_Snare.nPhase += m_nSnareRate / m_nSampleRate;
		while (m_Snare.nPhase >= 1.0f)
		{
			m_Snare.nPhase -= 1.0f;
			SnareTick();
		}
		const float nSnareDac = (m_Snare.nPrev + (m_Snare.nCur - m_Snare.nPrev) * m_Snare.nPhase) * DacFullScaleMult *
		                        RDacI2V * m_nSnareIref;
		m_SnareLpf.nState += (nSnareDac - m_SnareLpf.nState) * m_SnareLpf.nCoef;
		nIn[MixSnare] = m_bSidestick ? 0.0f : m_SnareLpf.nState;
		nIn[MixSidestick] = m_bSidestick ? m_SnareLpf.nState : 0.0f;

		// Tom / konga přes VCF, výstup jen do vybraného kanálu
		m_Tom.nPhase += m_nTomRate / m_nSampleRate;
		while (m_Tom.nPhase >= 1.0f)
		{
			m_Tom.nPhase -= 1.0f;
			TomTick();
		}
		const float nTomDac = (m_Tom.nPrev + (m_Tom.nCur - m_Tom.nPrev) * m_Tom.nPhase) * MuxVolts;
		const float nTom = ProcessVcf(m_TomVcf, nTomDac);
		nIn[MixHiToms] = m_nTomOutput == TomHiToms ? nTom : 0.0f;
		nIn[MixMidToms] = m_nTomOutput == TomMidToms ? nTom : 0.0f;
		nIn[MixLoToms] = m_nTomOutput == TomLowToms ? nTom : 0.0f;
		nIn[MixHiCongas] = m_nTomOutput == TomHiConga ? nTom : 0.0f;
		nIn[MixLoCongas] = m_nTomOutput == TomLowConga ? nTom : 0.0f;

		// Mix: oddělovací kondenzátor, hlasitost a panorama
		float nLeft = 0.0f, nRight = 0.0f;
		for (unsigned c = 0; c < NumMixChannels; ++c)
		{
			TOnePole& Hpf = m_Hpf[c];
			Hpf.nState += (nIn[c] - Hpf.nState) * Hpf.nCoef;
			const float x = nIn[c] - Hpf.nState;
			nLeft += x * m_nGainLeft[c];
			nRight += x * m_nGainRight[c];
		}

		// Výstupní zesilovače s dolní propustí a MASTER VOLUME
		m_OutLpf[0].nState += (nLeft - m_OutLpf[0].nState) * m_OutLpf[0].nCoef;
		m_OutLpf[1].nState += (nRight - m_OutLpf[1].nState) * m_OutLpf[1].nCoef;
		pOut[2 * n] = m_OutLpf[0].nState * m_nMasterGain;
		pOut[2 * n + 1] = m_OutLpf[1].nState * m_nMasterGain;
	}
}
