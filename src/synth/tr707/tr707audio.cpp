//
// tr707audio.cpp
//
// ACRSynth: engine TR707 – zvuková část Roland TR-707, port tr707_audio_device
// z MAME (BSD-3-Clause, AJR, m1macrophage), viz tr707audio.h. Konstanty
// součástek a vzorce jsou převzaté z MAME včetně označení ze schématu (R.., C..)
// a hodnot TR707_COMPONENTS.
//
// This file is part of ACRSynth (mt32-pi fork), GPLv3+.
//

#include "synth/tr707/tr707audio.h"

#include <math.h>

namespace
{
	constexpr float VCC = 5.0f;
	constexpr float VBE = 0.6f;
	constexpr float Pi = 3.14159265358979f;

	// rescap.h (MAME)
	constexpr float ResR(float r) { return r; }
	constexpr float ResK(float r) { return r * 1e3f; }
	constexpr float ResM(float r) { return r * 1e6f; }
	constexpr float CapU(float c) { return c * 1e-6f; }
	constexpr float CapP(float c) { return c * 1e-12f; }
	constexpr float Parallel(float r1, float r2) { return r1 * r2 / (r1 + r2); }
	// RES_VOLTAGE_DIVIDER(r1, r2) = r2 / (r1 + r2)
	constexpr float Divider(float r1, float r2) { return r2 / (r1 + r2); }

	inline float Clamp(float x, float lo, float hi) { return x < lo ? lo : (x > hi ? hi : x); }

	using A = CTR707Audio;

	// Obálky mux hlasů: kondenzátory (MUX_EG_C) a vybíjecí odpory (m_mux_eg_r, TR-707)
	constexpr float MuxEgC[A::NumMuxVoices] = {CapU(0.047f), CapU(0.047f), CapU(0.047f), CapU(0.047f),
	                                           CapU(0.047f), CapU(1),      CapU(0.047f), CapU(0.047f)};
	constexpr float MuxEgR[A::NumMuxVoices] = {ResM(4.7f), ResM(2.2f), ResM(4.7f), ResM(4.7f),
	                                           ResM(4.7f), ResM(4.7f), ResM(2.2f), ResM(4.7f)};
	// Činely: C50, C49; R58 (470k místo 47k ze schématu, jako MAME), R61 || R73
	constexpr float CymbalEgC[A::NumCymbalVoices] = {CapU(1), CapU(1)};
	constexpr float CymbalEgR[A::NumCymbalVoices] = {ResK(470), Parallel(ResK(470), ResM(2.2f))};
	constexpr float R79 = ResR(100);

	// Efektivní takt vzorků (MB63H114 1,6 MHz / 8 = 200 kHz, výstupy B/C/D;
	// DAC hlasu se plní 25 kHz) a délka vzorku v bajtech ROM
	constexpr float VoiceRate[A::NumVoices] = {25000, 25000, 12500, 12500, 12500, 25000, 25000, 25000, 25000, 25000};
	constexpr unsigned VoiceLength[A::NumVoices] = {4096, 4096, 8192, 8192, 8192, 8192, 4096, 4096, 32768, 32768};

	// DAC08 mux hlasů (mux_dac_v): rozkmit při EG = 5 V
	float MuxDacV(float nVEg, int nData)
	{
		constexpr float R156 = ResK(12), R153 = ResK(2.2f), R147 = ResK(2.2f), R148 = ResK(2.2f);
		const float nVIn = nVEg - VBE;
		const float nIRef = VCC / R156 + nVIn / R153;
		const float nIOut = static_cast<float>(nData) / 256.0f * nIRef;
		return nVIn - (R147 + R148) * nIOut - VBE - VBE;
	}
	const float MuxDacScale = -((MuxDacV(VCC, 0) - MuxDacV(VCC, 0xFF)) / 2.0f) / VCC;

	// Hi-hat: horní propust R125 + R121, C69 a VCA Q32
	constexpr float R125 = ResK(10), R121 = ResR(220);
	constexpr float HatHpfScale = Divider(R125, R121);
	constexpr float HatVcaScale = -0.0084f * ResK(4.7f);

	// Činely: horní propust R59/R60 + R63/R64, C35/C34 a VCA Q14/Q15
	constexpr float CymbalHpfR1 = ResK(22), CymbalHpfR2 = ResR(470);
	constexpr float CymbalHpfScale = Divider(CymbalHpfR1, CymbalHpfR2);
	constexpr float CymbalVcaScale = -0.0043f * ResK(10);

	// Mix (TR707_COMPONENTS)
	constexpr float RMaxMasterVolume = ResK(50);
	constexpr float RMaxChannelVolume = ResK(50);
	constexpr float RMixLeft[A::NumMixChannels] = {ResK(22), ResK(33), ResK(22), ResK(33), ResK(47),
	                                               ResK(33), ResK(33), ResK(47), ResK(33), ResK(22)};
	constexpr float RMixRight[A::NumMixChannels] = {ResK(22), ResK(33), ResK(47), ResK(33), ResK(22),
	                                                ResK(33), ResK(33), ResK(22), ResK(22), ResK(47)};
	// Pásmové propusti hlasů {R1, R2, C1, C2}
	constexpr float BpfComps[A::NumMixChannels][4] = {
		{Parallel(ResK(10), ResK(22)), ResK(33), CapU(0.01f), CapU(1)},
		{Parallel(ResK(2.2f), ResK(22)), ResK(33), CapP(470), CapU(1)},
		{Parallel(ResK(4.7f), ResK(22)), ResK(47), CapU(0.01f), CapU(1)},
		{Parallel(ResK(4.7f), ResK(22)), ResK(47), CapU(0.01f), CapU(1)},
		{Parallel(ResK(4.7f), ResK(22)), ResK(47), CapU(0.01f), CapU(1)},
		{ResK(22), ResK(47), CapP(470), CapU(0.01f)},
		{ResK(22), ResK(33), CapP(470), CapU(0.01f)},
		{ResK(22), ResK(22), CapP(470), CapU(0.01f)},
		{ResK(10), ResK(22), CapP(470), CapU(0.01f)},
		{ResK(10), ResK(22), CapP(470), CapU(0.01f)},
	};
	constexpr float VoltageToAudio = 0.2f;

	// Mux hlas → kanál mixu
	constexpr int MuxToMix[A::NumMuxVoices] = {A::MixBass, A::MixSnare, A::MixLowTom, A::MixMidTom,
	                                           A::MixHiTom, A::MixHiHat, A::MixRimshot, A::MixHandclap};
}

constexpr size_t CTR707Audio::RomSize[];

CTR707Audio::CTR707Audio(unsigned nSampleRate)
	: m_nSampleRate(static_cast<float>(nSampleRate)),
	  m_pRom{},
	  m_nAccentLevel(0.0f),
	  m_nVoiceSelect(0),
	  m_bHatClosed(false),
	  m_nMasterVolume(DefaultMasterVolume),
	  m_bOriginalPan(true),
	  m_nOutGain(0.0f)
{
	for (unsigned v = 0; v < NumVoices; ++v)
	{
		m_nTune[v] = 0.0f;
		UpdateRate(v);
	}
	for (unsigned c = 0; c < NumMixChannels; ++c)
	{
		m_nLevel[c] = DefaultLevel;
		SetupBandpass(m_Bpf[c], BpfComps[c][0], BpfComps[c][1], BpfComps[c][2], BpfComps[c][3]);
		m_nBpfR2[c] = BpfComps[c][1];
		m_Lpf[c].nCoef = RcCoef(ResK(1), CapU(0.01f)); // ~15,9 kHz
		UpdateMix(c);
	}

	m_HatHpf.nCoef = RcCoef(R125 + R121, CapU(1));
	for (TOnePole& f : m_CymbalHpf)
		f.nCoef = RcCoef(CymbalHpfR1 + CymbalHpfR2, CapU(1));

	// Oddělovací kondenzátory C211/C212 (HIGHPASS1P 0,05 Hz v MAME)
	m_DcBlock[0].nCoef = m_DcBlock[1].nCoef = 1.0f - expf(-2.0f * Pi * 0.05f / m_nSampleRate);
	// Výstupní pásmová propust R114, R112, C79, C76: dolní propust 12,4 kHz se ziskem
	// rc_rr_bandpass_calc (spodní mez 0,35 Hz pokrývá oddělovací horní propust)
	m_OutLpf[0].nCoef = m_OutLpf[1].nCoef = 1.0f - expf(-2.0f * Pi * 12400.0f / m_nSampleRate);
	SetMasterVolume(m_nMasterVolume);

	Reset();
}

float CTR707Audio::RcCoef(float nR, float nC) const
{
	return 1.0f - expf(-1.0f / (nR * nC * m_nSampleRate));
}

void CTR707Audio::SetupBandpass(TBiquad& f, float nR1, float nR2, float nC1, float nC2) const
{
	// rc_cc_bandpass_calc (MAME) + biquad BANDPASS se ziskem v čitateli.
	// Střed nad Nyquistem (virbl: ~28,6 kHz) MAME při 48 kHz úplně ztlumí; tady
	// bilineární transformace bez předzkreslení (K = π·fc/fs), která funguje
	// pro libovolné fc (virbl je pak prakticky horní propust ~4,5 Hz se ziskem 0,94).
	const float x = sqrtf(nR1 * nR2 * nC1 * nC2);
	const float y = nR1 * nC1 + nR2 * nC2 + nR1 * nC2;
	const float z = nR2 * nC2;
	const float nFc = 1.0f / (2.0f * Pi * x);
	const float nQ = x / y;
	const float nGain = z / y;

	const float K = nFc < 0.25f * m_nSampleRate ? tanf(Pi * nFc / m_nSampleRate) : Pi * nFc / m_nSampleRate;
	const float KoverQ = K / nQ;
	const float nNormal = 1.0f / (1.0f + KoverQ + K * K);
	f.b0 = KoverQ * nNormal * nGain;
	f.b1 = 0.0f;
	f.b2 = -f.b0;
	f.a1 = 2.0f * (K * K - 1.0f) * nNormal;
	f.a2 = (1.0f - KoverQ + K * K) * nNormal;
}

float CTR707Audio::ProcessBiquad(TBiquad& f, float x)
{
	const float w0 = x - f.a1 * f.w1 - f.a2 * f.w2;
	const float y = f.b0 * w0 + f.b1 * f.w1 + f.b2 * f.w2;
	f.w2 = f.w1;
	f.w1 = w0;
	return y;
}

void CTR707Audio::Reset()
{
	for (TVoice& Voice : m_Voice)
		Voice = TVoice();
	for (unsigned v = 0; v < NumVoices; ++v)
		UpdateEg(v);
	m_HatEg = TRcEg();
	UpdateHatEg();
	m_HatHpf.nState = 0.0f;
	for (TOnePole& f : m_CymbalHpf)
		f.nState = 0.0f;
	for (unsigned c = 0; c < NumMixChannels; ++c)
	{
		m_Bpf[c].w1 = m_Bpf[c].w2 = 0.0f;
		m_Lpf[c].nState = 0.0f;
	}
	for (unsigned i = 0; i < 2; ++i)
		m_DcBlock[i].nState = m_OutLpf[i].nState = 0.0f;
}

void CTR707Audio::AccentLevelWrite(uint8_t nData)
{
	// RA5 (6bitový odporový DAC, lineární) + emitorový sledovač Q19
	m_nAccentLevel = VCC * (nData & 0x3F) / 63.0f - VBE;
}

void CTR707Audio::VoiceSelectWrite(uint8_t nData)
{
	m_nVoiceSelect = nData;
	m_bHatClosed = (nData & 0x20) != 0;
	UpdateHatEg();
}

void CTR707Audio::Trigger(unsigned nVoice)
{
	if (nVoice >= NumVoices)
		return;

	TVoice& Voice = m_Voice[nVoice];
	Voice.nTriggerSamples = TriggerSeconds * m_nSampleRate;
	Voice.nAccentV = m_nAccentLevel;
	UpdateEg(nVoice);

	// Mux hlasy: XST nuluje čítač na začátku impulsu; činely až na jeho konci
	if (nVoice < NumMuxVoices)
	{
		Voice.bRunning = true;
		Voice.nIndex = 0;
		Voice.nPhase = 0.0f;
		Voice.nPrev = Voice.nCur;
		Voice.nCur = (static_cast<float>(MuxSample(nVoice, 0)) / 255.0f) * 2.0f - 1.0f;
		if (nVoice == MuxHiHat)
			UpdateHatEg();
	}
}

void CTR707Audio::UpdateEg(unsigned nVoice)
{
	TVoice& Voice = m_Voice[nVoice];
	const bool bMux = nVoice < NumMuxVoices;
	const float nC = bMux ? MuxEgC[nVoice] : CymbalEgC[nVoice - NumMuxVoices];
	const float nR = bMux ? MuxEgR[nVoice] : CymbalEgR[nVoice - NumMuxVoices];

	if (Voice.nTriggerSamples > 0.0f)
	{
		// Náběh: R79 paralelně k vybíjecímu odporu, cíl = akcent přes dělič
		Voice.Eg.nCoef = RcCoef(Parallel(R79, nR), nC);
		Voice.Eg.nTarget = Voice.nAccentV * Divider(R79, nR);
	}
	else
	{
		Voice.Eg.nCoef = RcCoef(nR, nC);
		Voice.Eg.nTarget = 0.0f;
	}
}

void CTR707Audio::UpdateHatEg()
{
	// update_hat_eg (MAME): R124 || R126, zavřený paralelně R123, + R127; C70 1 uF
	float nRDischarge = Parallel(ResK(220), ResM(1));
	if (m_bHatClosed)
		nRDischarge = Parallel(nRDischarge, ResK(10));
	nRDischarge += ResK(4.7f);

	if (m_Voice[MuxHiHat].nTriggerSamples > 0.0f)
	{
		constexpr float RCharge = ResR(100); // R128
		m_HatEg.nCoef = RcCoef(Parallel(RCharge, nRDischarge), CapU(1));
		m_HatEg.nTarget = VCC * Divider(RCharge, nRDischarge);
	}
	else
	{
		m_HatEg.nCoef = RcCoef(nRDischarge, CapU(1));
		m_HatEg.nTarget = 0.0f;
	}
}

void CTR707Audio::SetTune(unsigned nVoice, float nSemitones)
{
	if (nVoice >= NumVoices)
		return;
	m_nTune[nVoice] = Clamp(nSemitones, -24.0f, 24.0f);
	UpdateRate(nVoice);
}

void CTR707Audio::UpdateRate(unsigned nVoice)
{
	m_nRate[nVoice] = VoiceRate[nVoice] * powf(2.0f, m_nTune[nVoice] / 12.0f);
}

float CTR707Audio::GetVoiceRate(unsigned nVoice) const
{
	return nVoice < NumVoices ? m_nRate[nVoice] : 0.0f;
}

unsigned CTR707Audio::GetVoiceLength(unsigned nVoice)
{
	return nVoice < NumVoices ? VoiceLength[nVoice] : 0;
}

void CTR707Audio::SetLevel(TMix Mix, float nPercent)
{
	if (Mix >= NumMixChannels)
		return;
	m_nLevel[Mix] = Clamp(nPercent, 0.0f, 100.0f);
	UpdateMix(Mix);
}

void CTR707Audio::SetMasterVolume(float nPercent)
{
	m_nMasterVolume = Clamp(nPercent, 0.0f, 100.0f);
	// rc_rr_bandpass_calc(R114 1k, R112 47k, C79 10 uF, C76 0,01 uF): zisk z / y
	constexpr float r1 = ResK(1), r2 = ResK(47), c1 = CapU(10), c2 = CapU(0.01f);
	constexpr float OutBpfGain = (r2 * c1) / (r1 * c1 + r2 * c2 + r2 * c1);
	m_nOutGain = m_nMasterVolume / 100.0f * OutBpfGain * VoltageToAudio;
}

void CTR707Audio::SetOriginalPan(bool bOriginal)
{
	m_bOriginalPan = bOriginal;
	for (unsigned c = 0; c < NumMixChannels; ++c)
		UpdateMix(c);
}

void CTR707Audio::UpdateMix(unsigned nChannel)
{
	// Invertující zesilovač s táhlem ve zpětné vazbě, pak sčítací zesilovače L/P
	m_nChannelGain[nChannel] = -RMaxChannelVolume / m_nBpfR2[nChannel] * m_nLevel[nChannel] / 100.0f;
	float nLeft = -RMaxMasterVolume / RMixLeft[nChannel];
	float nRight = -RMaxMasterVolume / RMixRight[nChannel];
	if (!m_bOriginalPan)
		nLeft = nRight = (nLeft + nRight) * 0.5f;
	m_nGainLeft[nChannel] = nLeft;
	m_nGainRight[nChannel] = nRight;
}

uint8_t CTR707Audio::RomByte(TRom Rom, uint32_t nAddress) const
{
	const uint8_t* pData = m_pRom[Rom];
	return pData && nAddress < RomSize[Rom] ? pData[nAddress] : 0x80;
}

uint8_t CTR707Audio::MuxSample(unsigned nVoice, uint32_t nIndex) const
{
	// advance_sample_w: bas, virbl, rim/zvon a tleskání/tamburína čtou každý
	// druhý bajt (čítač 50 kHz, DAC 25 kHz), bit 0 adresy = varianta
	uint32_t nCounter = nIndex;
	switch (nVoice)
	{
		case MuxBass: nCounter = (nIndex << 1) | (m_nVoiceSelect & 1); break;
		case MuxSnare: nCounter = (nIndex << 1) | ((m_nVoiceSelect >> 1) & 1); break;
		case MuxRimshot: nCounter = (nIndex << 1) | ((m_nVoiceSelect >> 6) & 1); break;
		case MuxHandclap: nCounter = (nIndex << 1) | ((m_nVoiceSelect >> 7) & 1); break;
		default: break;
	}
	return RomByte(RomVoices, (nVoice << 13) | (nCounter & 0x1FFF));
}

void CTR707Audio::Tick(unsigned nVoice)
{
	TVoice& Voice = m_Voice[nVoice];
	Voice.nPrev = Voice.nCur;
	if (!Voice.bRunning)
		return;

	// Čítač se na konci zastaví a DAC drží poslední hodnotu
	if (Voice.nIndex + 1 >= VoiceLength[nVoice])
	{
		Voice.bRunning = false;
		return;
	}
	++Voice.nIndex;

	if (nVoice < NumMuxVoices)
		Voice.nCur = static_cast<float>(MuxSample(nVoice, Voice.nIndex)) / 255.0f * 2.0f - 1.0f;
	else
	{
		// 6bitový DAC (bity D2–D7), rozsah 0–5 V
		const TRom Rom = nVoice == NumMuxVoices + CymbalCrash ? RomCrash : RomRide;
		Voice.nCur = static_cast<float>(RomByte(Rom, Voice.nIndex) >> 2) * VCC / 63.0f;
	}
}

unsigned CTR707Audio::GetActiveVoices() const
{
	unsigned n = 0;
	for (unsigned v = 0; v < NumVoices; ++v)
	{
		const TVoice& Voice = m_Voice[v];
		const float nEg = v == MuxHiHat ? m_HatEg.nV : Voice.Eg.nV;
		if (Voice.nTriggerSamples > 0.0f || (Voice.bRunning && fabsf(nEg) > 0.01f))
			++n;
	}
	return n;
}

void CTR707Audio::Render(float* pOut, size_t nFrames)
{
	for (size_t n = 0; n < nFrames; ++n)
	{
		float nIn[NumMixChannels];

		for (unsigned v = 0; v < NumVoices; ++v)
		{
			TVoice& Voice = m_Voice[v];

			// Konec spouštěcího impulsu: vybíjení EG, u činelů start čítače
			if (Voice.nTriggerSamples > 0.0f)
			{
				Voice.nTriggerSamples -= 1.0f;
				if (Voice.nTriggerSamples <= 0.0f)
				{
					Voice.nTriggerSamples = 0.0f;
					UpdateEg(v);
					if (v == MuxHiHat)
						UpdateHatEg();
					else if (v >= NumMuxVoices)
					{
						Voice.bRunning = true;
						Voice.nIndex = 0;
						Voice.nPhase = 0.0f;
						const TRom Rom = v == NumMuxVoices + CymbalCrash ? RomCrash : RomRide;
						Voice.nCur = static_cast<float>(RomByte(Rom, 0) >> 2) * VCC / 63.0f;
					}
				}
			}
			Voice.Eg.nV += (Voice.Eg.nTarget - Voice.Eg.nV) * Voice.Eg.nCoef;

			Voice.nPhase += m_nRate[v] / m_nSampleRate;
			while (Voice.nPhase >= 1.0f)
			{
				Voice.nPhase -= 1.0f;
				Tick(v);
			}
		}

		// Mux hlasy: DAC s referencí z EG (VCA)
		float nMux[NumMuxVoices];
		for (unsigned v = 0; v < NumMuxVoices; ++v)
		{
			const TVoice& Voice = m_Voice[v];
			const float nDac = Voice.nPrev + (Voice.nCur - Voice.nPrev) * Voice.nPhase;
			nMux[v] = nDac * Voice.Eg.nV * MuxDacScale;
		}
		for (unsigned v = 0; v < NumMuxVoices; ++v)
			if (v != MuxHiHat)
				nIn[MuxToMix[v]] = nMux[v];

		// Hi-hat: horní propust, vlastní EG a VCA
		m_HatEg.nV += (m_HatEg.nTarget - m_HatEg.nV) * m_HatEg.nCoef;
		const float nHatIn = nMux[MuxHiHat] * HatHpfScale;
		m_HatHpf.nState += (nHatIn - m_HatHpf.nState) * m_HatHpf.nCoef;
		nIn[MixHiHat] = (nHatIn - m_HatHpf.nState) * HatVcaScale * m_HatEg.nV / VCC;

		// Činely: 6bitový DAC, horní propust, EG a VCA
		for (unsigned c = 0; c < NumCymbalVoices; ++c)
		{
			TVoice& Voice = m_Voice[NumMuxVoices + c];
			const float nDac = (Voice.nPrev + (Voice.nCur - Voice.nPrev) * Voice.nPhase) * CymbalHpfScale;
			TOnePole& Hpf = m_CymbalHpf[c];
			Hpf.nState += (nDac - Hpf.nState) * Hpf.nCoef;
			nIn[MixCrash + c] = (nDac - Hpf.nState) * CymbalVcaScale * Voice.Eg.nV / VCC;
		}

		// Mix: pásmová propust, táhlo, dolní propust 15,9 kHz, panorama
		float nLeft = 0.0f, nRight = 0.0f;
		for (unsigned c = 0; c < NumMixChannels; ++c)
		{
			const float x = ProcessBiquad(m_Bpf[c], nIn[c]) * m_nChannelGain[c];
			TOnePole& Lpf = m_Lpf[c];
			Lpf.nState += (x - Lpf.nState) * Lpf.nCoef;
			nLeft += Lpf.nState * m_nGainLeft[c];
			nRight += Lpf.nState * m_nGainRight[c];
		}

		// Oddělovací kondenzátory, MASTER VOLUME a výstupní filtr
		const float nMix[2] = {nLeft, nRight};
		for (unsigned i = 0; i < 2; ++i)
		{
			m_DcBlock[i].nState += (nMix[i] - m_DcBlock[i].nState) * m_DcBlock[i].nCoef;
			const float x = nMix[i] - m_DcBlock[i].nState;
			m_OutLpf[i].nState += (x - m_OutLpf[i].nState) * m_OutLpf[i].nCoef;
			pOut[2 * n + i] = m_OutLpf[i].nState * m_nOutGain;
		}
	}
}
