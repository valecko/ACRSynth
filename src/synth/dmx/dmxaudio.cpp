//
// dmxaudio.cpp
//
// ACRSynth: engine DMX – zvuková část Oberheim DMX, port dmx_voice_card_device
// a mixu dmx_state z MAME (BSD-3-Clause, m1macrophage), viz dmxaudio.h.
// Konstanty součástek a vzorce jsou převzaté z MAME včetně označení ze schématu
// (R.., C.., U..); komentáře převzatých částí jsou anglicky.
//
// This file is part of ACRSynth (mt32-pi fork), GPLv3+.
//

#include "synth/dmx/dmxaudio.h"

#include <math.h>

// Dekódování DAC-76 (companding) je stejné jako u LinnDrumu, tabulka se sdílí
#include "synth/linndrum/linndrumaudio.h"

namespace
{
	constexpr float VCC = 5.0f;
	constexpr float Pi = 3.14159265358979f;

	// rescap.h (MAME)
	constexpr float ResK(float r) { return r * 1e3f; }
	constexpr float ResM(float r) { return r * 1e6f; }
	constexpr float CapU(float c) { return c * 1e-6f; }
	constexpr float CapP(float c) { return c * 1e-12f; }
	constexpr float Divider(float r1, float r2) { return r2 / (r1 + r2); }
	constexpr float Parallel(float r1, float r2) { return r1 * r2 / (r1 + r2); }
	constexpr float Parallel3(float r1, float r2, float r3) { return 1.0f / (1.0f / r1 + 1.0f / r2 + 1.0f / r3); }

	// RES_AUDIO_POT_LAW (střed 10 %), jako v linndrumaudio.cpp
	float AudioPotLaw(float x)
	{
		constexpr float B = 81.0f; // (1 / 0.1 - 1)^2
		constexpr float A = 1.0f / (B - 1.0f);
		return A * powf(B, x) - A;
	}

	inline float Clamp(float x, float lo, float hi) { return x < lo ? lo : (x > hi ? hi : x); }

	// Voice card configuration (dmx_voice_card_config in MAME).
	enum class TDecay
	{
		Disabled,     // 4.7K resistor connected to position 1 (+5V).
		Enabled,      // Jumper disconnected.
		EnabledOnTr12 // Decay enabled when trigger mode is 1 or 2.
	};

	enum class TEarlyDecay
	{
		Enabled,     // Jumper connected to position 2 (+5V).
		EnabledOnTr1 // Early decay enabled when trigger mode is 1.
	};

	// A cascade of 3 Sallen-Key filters, components ordered as in MAME
	// (r1, r2, c1, c2 of opamp_sk_lowpass_setup for each stage).
	struct TFilterComponents
	{
		float r[3][2];
		float c[3][2];
	};

	struct TCardConfig
	{
		float c2; // Pitch control capacitor.
		float c3; // EG capacitor. 0 if unused.
		float r12;
		float r17;
		bool bSplitRom;
		bool bMultiRom;
		bool bPitchControl;
		TDecay Decay;
		TEarlyDecay EarlyDecay;
		const TFilterComponents* pFilter;
	};

	// ~10Khz cutoff (R15, R14, C5, C4 / R13, R18, C6, C7 / R19, R20, C8, C9).
	const TFilterComponents FilterLow = {
		{{ResK(6.8f), ResK(6.2f)}, {ResK(9.1f), ResK(9.1f)}, {ResK(5.1f), ResK(5.1f)}},
		{{CapU(0.01f), CapU(0.0047f)}, {CapU(0.01f), CapP(560)}, {CapU(0.047f), CapP(200)}},
	};

	// ~16 KHz cutoff.
	const TFilterComponents FilterHigh = {
		{{ResK(4.7f), ResK(4.7f)}, {ResK(5.6f), ResK(5.6f)}, {ResK(3.3f), ResK(3.3f)}},
		{{CapU(0.01f), CapU(0.0047f)}, {CapU(0.01f), CapP(560)}, {CapU(0.047f), CapP(200)}},
	};

	// Voice card configurations (BASS_CONFIG ... CYMBAL_CONFIG in MAME). R12 and
	// R17 as in the 1983 schematics; HIHAT uses the electrongate.com values;
	// PERC2 uses C2 = 0.0047uF and the "low" filter (electrongate.com).
	const TCardConfig CardConfigs[CDmxAudio::NumVoices] = {
		{CapU(0.0033f), CapU(3.3f), 750.0f, 47.0f, false, false, false, TDecay::Enabled, TEarlyDecay::Enabled, &FilterLow},
		{CapU(0.0022f), 0.0f, ResK(1.5f), 15.0f, false, false, false, TDecay::Disabled, TEarlyDecay::EnabledOnTr1, &FilterHigh},
		{CapU(0.0033f), CapU(2.2f), ResK(6.8f), ResM(100), false, false, false, TDecay::EnabledOnTr12, TEarlyDecay::EnabledOnTr1, &FilterHigh},
		{CapU(0.0033f), CapU(6.8f), ResK(33), ResK(18), false, false, true, TDecay::Enabled, TEarlyDecay::Enabled, &FilterLow},
		{CapU(0.0033f), CapU(6.8f), ResK(33), ResK(18), false, false, true, TDecay::Enabled, TEarlyDecay::Enabled, &FilterLow},
		{CapU(0.0033f), 0.0f, ResK(1.5f), 30.0f, true, false, false, TDecay::Disabled, TEarlyDecay::EnabledOnTr1, &FilterHigh},
		{CapU(0.0047f), 0.0f, ResK(1.5f), 30.0f, true, false, false, TDecay::Disabled, TEarlyDecay::EnabledOnTr1, &FilterLow},
		{CapU(0.0033f), 0.0f, 680.0f, 100.0f, true, true, false, TDecay::Disabled, TEarlyDecay::EnabledOnTr1, &FilterHigh},
	};

	inline bool HasDecay(const TCardConfig& Config) { return Config.Decay != TDecay::Disabled && Config.c3 > 0.0f; }
	inline bool HasGainVariations(const TCardConfig& Config) { return !Config.bPitchControl; }

	// Karta → táhlo / trimr panelu (VOICE_TO_FADER_MAP v MAME)
	constexpr unsigned VoiceToFader[CDmxAudio::NumVoices] = {0, 1, 2, 3, 4, 6, 7, 5};

	// Left and right mixing resistors of each voice (MIX_RESISTORS in MAME).
	constexpr float MixResistors[CDmxAudio::NumVoices][2] = {
		{ResK(10), ResK(10)},   // R10, R9  - VC_BASS
		{ResK(8.2f), ResK(20)}, // R12, R11 - VC_SNARE
		{ResK(20), ResK(8.2f)}, // R14, R13 - VC_HIHAT
		{ResK(6.8f), ResK(100)}, // R16, R15 - VC_SMALL_TOMS
		{ResK(100), ResK(6.8f)}, // R18, R17 - VC_LARGE_TOMS
		{ResK(6.8f), ResK(100)}, // R22, R21 - VC_PERC1
		{ResK(100), ResK(6.8f)}, // R24, R23 - VC_PERC2
		{ResK(8.2f), ResK(20)}, // R20, R19 - VC_CYMBAL
	};

	// DAC76 configure_voltage_output(R16, R11) on the voice card.
	constexpr float DacI2VR = ResK(2.4f);
	constexpr float DacFullScaleMult = 3.8f; // From datasheet.

	// Early decay starts when the counter's bit 6 transitions to 1, late decay
	// when bit 10 does.
	constexpr uint16_t EarlyDecayStart = 1 << 6;
	constexpr uint16_t LateDecayStart = 1 << 10;

	// Sallen-Key low-pass (opamp_sk_lphp_calc) as a bilinear biquad (recalc).
	// R3 = 999.99M and R4 = 0.001 make the op-amp a follower (gain ~1).
	void SetupSallenKey(float r1, float r2, float c1, float c2, float nSampleRate, float& b0, float& b1, float& b2,
	                    float& a1, float& a2, float& nGain)
	{
		constexpr double R3 = 999.99e6, R4 = 0.001;
		const double nGainD = 1.0 + R4 / R3;
		const double nRoot = sqrt(static_cast<double>(r1) * r2 * c1 * c2);
		const double fc = 1.0 / (2.0 * 3.141592653589793 * nRoot);
		const double q = nRoot / (static_cast<double>(r1) * c2 + static_cast<double>(r2) * c2 +
		                          static_cast<double>(r1) * c1 * (1.0 - nGainD));
		nGain = static_cast<float>(nGainD);

		// Above Nyquist the filter just passes the signal (as in MAME).
		if (fc >= nSampleRate / 2.0)
		{
			b0 = 1.0f;
			b1 = b2 = a1 = a2 = 0.0f;
			return;
		}
		const double K = tan(3.141592653589793 * fc / nSampleRate);
		const double K2 = K * K;
		const double nNormal = 1.0 / (1.0 + K / q + K2);
		b0 = static_cast<float>(K2 * nNormal);
		b1 = 2.0f * b0;
		b2 = b0;
		a1 = static_cast<float>(2.0 * (K2 - 1.0) * nNormal);
		a2 = static_cast<float>((1.0 - K / q + K2) * nNormal);
	}
}

constexpr size_t CDmxAudio::RomSize[];

CDmxAudio::CDmxAudio(unsigned nSampleRate)
	: m_nSampleRate(static_cast<float>(nSampleRate)),
	  m_pRom{},
	  m_nMasterVolume(DefaultMasterVolume),
	  m_nMasterGain(0.0f),
	  m_bStereo(true)
{
	for (unsigned i = 0; i < NumFaders; ++i)
	{
		m_nPitch[i] = DefaultPitch;
		m_nVolume[i] = DefaultVolume;
	}
	for (unsigned v = 0; v < NumVoices; ++v)
	{
		InitCard(v);
		ComputePitch(v);
		UpdateMix(v);
	}
	UpdateMaster();
}

float CDmxAudio::RcCoef(float nR, float nC) const
{
	return 1.0f - expf(-1.0f / (nR * nC * m_nSampleRate));
}

void CDmxAudio::InitCard(unsigned nVoice)
{
	const TCardConfig& Config = CardConfigs[nVoice];
	TCard& Card = m_Card[nVoice];

	// init_gain_and_decay_variations(): Iref of the MDAC for each trigger mode.
	constexpr float VD = 0.6f; // Diode drop.
	constexpr float R8 = ResK(2.7f);
	constexpr float R9 = ResK(5.6f);
	constexpr float MaxIref = VCC / (R8 + R9);
	const float r12 = Config.r12;
	const float r17 = Config.r17;

	for (float& n : Card.nIref)
		n = MaxIref;
	if (HasGainVariations(Config))
	{
		Card.nIref[1] = (r12 * r17 * VCC + R8 * r12 * VD + R8 * r17 * VD) /
		                ((R8 * r12 * r17) + (r12 * r17 * R9) + (R8 * r17 * R9) + (R8 * r12 * R9));
		Card.nIref[2] = (r12 * VCC + R8 * VD) / (r12 * R8 + R8 * R9 + r12 * R9);
	}

	// Decay resistance variations.
	for (float& n : Card.nDecayR)
		n = 0.0f;
	if (HasDecay(Config))
	{
		for (float& n : Card.nDecayR)
			n = R8 + R9;
		if (HasGainVariations(Config))
		{
			Card.nDecayR[1] = R8 + Parallel3(R9, r12, r17);
			Card.nDecayR[2] = R8 + Parallel(R9, r12);
		}
	}

	// Anti-aliasing / reconstruction filter.
	for (unsigned s = 0; s < 3; ++s)
	{
		TBiquad& F = Card.Filter[s];
		float nGain = 1.0f;
		SetupSallenKey(Config.pFilter->r[s][0], Config.pFilter->r[s][1], Config.pFilter->c[s][0],
		               Config.pFilter->c[s][1], m_nSampleRate, F.b0, F.b1, F.b2, F.a1, F.a2, nGain);
		Card.nFilterGain *= nGain;
	}

	Card.nFixedIref = MaxIref;
}

void CDmxAudio::ComputePitch(unsigned nVoice)
{
	const TCardConfig& Config = CardConfigs[nVoice];
	TCard& Card = m_Card[nVoice];

	// init_pitch(): 555 CV (pin 5) for each trigger mode.
	constexpr float VD = 0.48f;
	constexpr float R555 = ResK(5);
	constexpr float R5 = ResK(3.3f);
	float Cv[4];
	Cv[0] = Cv[1] = Cv[2] = Cv[3] = VCC * 2.0f / 3.0f; // The 555 default, pin 5 floating.
	if (Config.bPitchControl)
	{
		const float r12 = Config.r12;
		const float nAlpha = 1.0f + r12 / Config.r17;
		Cv[1] = (nAlpha * R5 + r12) * (2 * VCC - 3 * VD) / (3 * nAlpha * R5 + 3 * r12 + 2 * nAlpha * R555) + VD;
		Cv[2] = (R5 + r12) * (2 * VCC - 3 * VD) / (3 * R5 + 3 * r12 + 2 * R555) + VD;
	}

	// compute_pitch_variations(): 555 period from the charge / discharge times.
	// Using "100 -" so that larger values increase pitch (update_pitch_adj).
	constexpr float R3 = ResK(1);
	constexpr float R4 = ResK(10);
	constexpr float T1Max = ResK(10);
	const float nT1Percent = 100.0f - m_nPitch[VoiceToFader[nVoice]];
	const float nRCharge = nT1Percent * T1Max / 100.0f + R4;
	const float nRcCharge = nRCharge * Config.c2;
	const float nRcDischarge = Parallel(nRCharge, R3) * Config.c2;
	const float nVeDischarge = VCC * Divider(nRCharge, R3);

	for (unsigned i = 0; i < 4; ++i)
	{
		const float nCv = Cv[i];
		const float nHalfCv = 0.5f * nCv;
		const float nTHigh = -nRcCharge * logf((VCC - nCv) / (VCC - nHalfCv));
		const float nTLow = -nRcDischarge * logf((nVeDischarge - nHalfCv) / (nVeDischarge - nCv));
		Card.nRate[i] = 1.0f / (nTHigh + nTLow);
	}
}

float CDmxAudio::GetSampleRate(unsigned nVoice, unsigned nMode) const
{
	if (nVoice >= NumVoices || nMode > 3)
		return 0.0f;
	return CardConfigs[nVoice].bPitchControl ? m_Card[nVoice].nRate[nMode] : m_Card[nVoice].nRate[0];
}

float CDmxAudio::GetIref(unsigned nVoice, unsigned nMode) const
{
	if (nVoice >= NumVoices || nMode > 3)
		return 0.0f;
	return HasGainVariations(CardConfigs[nVoice]) ? m_Card[nVoice].nIref[nMode] : m_Card[nVoice].nIref[0];
}

float CDmxAudio::GetDecayTau(unsigned nVoice, unsigned nMode) const
{
	if (nVoice >= NumVoices || nMode < 1 || nMode > 3)
		return 0.0f;
	const TCardConfig& Config = CardConfigs[nVoice];
	if (!HasDecay(Config))
		return 0.0f;
	if (Config.Decay == TDecay::EnabledOnTr12 && nMode == 3)
		return 0.0f;
	return m_Card[nVoice].nDecayR[nMode] * Config.c3;
}

float CDmxAudio::GetFilterResponse(unsigned nVoice, float nFreq) const
{
	if (nVoice >= NumVoices)
		return 0.0f;
	// |H(e^jw)| biquadů v kaskádě
	const float w = 2.0f * Pi * nFreq / m_nSampleRate;
	const float c1 = cosf(w), s1 = sinf(w), c2 = cosf(2.0f * w), s2 = sinf(2.0f * w);
	float nMag = m_Card[nVoice].nFilterGain;
	for (const TBiquad& F : m_Card[nVoice].Filter)
	{
		const float nNumRe = F.b0 + F.b1 * c1 + F.b2 * c2, nNumIm = -(F.b1 * s1 + F.b2 * s2);
		const float nDenRe = 1.0f + F.a1 * c1 + F.a2 * c2, nDenIm = -(F.a1 * s1 + F.a2 * s2);
		nMag *= sqrtf((nNumRe * nNumRe + nNumIm * nNumIm) / (nDenRe * nDenRe + nDenIm * nDenIm));
	}
	return nMag;
}

void CDmxAudio::Reset()
{
	for (TCard& Card : m_Card)
	{
		Card.bCounting = false;
		Card.nCounter = 0;
		Card.nMode = 0;
		Card.bDecaying = false;
		Card.nPhase = 0.0f;
		Card.nPrev = Card.nCur = 0.0f;
		Card.nEgV = Card.nEgTarget = 0.0f;
		for (TBiquad& F : Card.Filter)
			F.z1 = F.z2 = 0.0f;
		Card.nLastIn = Card.nLastOut = 0.0f;
		Card.nHpfState = 0.0f;
	}
}

void CDmxAudio::Trigger(unsigned nVoice, bool bTr0, bool bTr1)
{
	if (nVoice >= NumVoices || !(bTr0 || bTr1))
		return;
	const TCardConfig& Config = CardConfigs[nVoice];
	TCard& Card = m_Card[nVoice];

	Card.nMode = bTr0 && bTr1 ? 3 : (bTr1 ? 2 : 1);
	Card.nCounter = 0;
	Card.bCounting = true;
	Card.bDecaying = false;

	const float nIref = HasGainVariations(Config) ? Card.nIref[Card.nMode] : Card.nIref[0];
	if (HasDecay(Config)) // Gain is controlled by an envelope generator.
	{
		Card.nEgV = nIref;
		Card.nEgTarget = nIref;
	}
	else // Constant gain.
		Card.nFixedIref = nIref;
}

void CDmxAudio::SetPitch(TFader Fader, float nPercent)
{
	if (Fader >= NumFaders)
		return;
	m_nPitch[Fader] = Clamp(nPercent, 0.0f, 100.0f);
	for (unsigned v = 0; v < NumVoices; ++v)
		if (VoiceToFader[v] == static_cast<unsigned>(Fader))
			ComputePitch(v);
}

void CDmxAudio::SetVolume(TFader Fader, float nPercent)
{
	if (Fader >= NumFaders)
		return;
	m_nVolume[Fader] = Clamp(nPercent, 0.0f, 100.0f);
	for (unsigned v = 0; v < NumVoices; ++v)
		if (VoiceToFader[v] == static_cast<unsigned>(Fader))
			UpdateMix(v);
}

void CDmxAudio::SetMasterVolume(float nPercent)
{
	m_nMasterVolume = Clamp(nPercent, 0.0f, 100.0f);
	UpdateMaster();
}

void CDmxAudio::UpdateMix(unsigned nVoice)
{
	// update_mix_level(): gain of a voice for the left and right channels,
	// taking into account the fader position and the loading from the mixing
	// resistors; also the output RC high-pass (its R changes with the fader).
	constexpr float PMax = ResK(10);   // Volume potentiometer.
	constexpr float VcR21 = 47.0f;     // R21 on voice cards.
	constexpr float VcC10 = CapU(33);  // C10 on voice cards.
	constexpr float RFeedback = ResK(27); // R30, R29.

	TCard& Card = m_Card[nVoice];
	const float nPotPercent = m_nVolume[VoiceToFader[nVoice]];
	const float nRPotBottom = PMax * AudioPotLaw(nPotPercent / 100.0f);
	const float nRPotTop = PMax - nRPotBottom;
	const float nRMixLeft = MixResistors[nVoice][0];
	const float nRMixRight = MixResistors[nVoice][1];
	if (nRPotBottom <= 0.0f)
	{
		Card.nGainLeft = Card.nGainRight = 0.0f;
		Card.nHpfCoef = RcCoef(VcR21 + nRPotTop, VcC10);
		return;
	}
	const float nRGnd = Parallel3(nRPotBottom, nRMixLeft, nRMixRight);
	const float nVPot = Divider(nRPotTop + VcR21, nRGnd);

	// -v_pot because the summing opamp mixer is inverting.
	Card.nGainLeft = -nVPot * RFeedback / nRMixLeft;
	Card.nGainRight = -nVPot * RFeedback / nRMixRight;
	Card.nHpfCoef = RcCoef(VcR21 + nRPotTop + nRGnd, VcC10);
}

void CDmxAudio::UpdateMaster()
{
	// The audio pipeline operates on voltage magnitudes. This scaler normalizes
	// the final output's range to approximately: -1 - 1.
	constexpr float VoltageToSoundScaler = 0.04f;
	m_nMasterGain = VoltageToSoundScaler * AudioPotLaw(m_nMasterVolume / 100.0f);
}

bool CDmxAudio::IsDecayEnabled(unsigned nVoice) const
{
	switch (CardConfigs[nVoice].Decay)
	{
		case TDecay::Enabled: return true;
		case TDecay::EnabledOnTr12: return m_Card[nVoice].nMode == 1 || m_Card[nVoice].nMode == 2;
		case TDecay::Disabled: return false;
	}
	return false;
}

bool CDmxAudio::IsEarlyDecayEnabled(unsigned nVoice) const
{
	return CardConfigs[nVoice].EarlyDecay == TEarlyDecay::Enabled || m_Card[nVoice].nMode == 1;
}

void CDmxAudio::Tick(unsigned nVoice)
{
	// clock_callback(): 555 tick advances the 4040 counter and loads the DAC.
	TCard& Card = m_Card[nVoice];
	Card.nPrev = Card.nCur;
	if (!Card.bCounting)
		return;

	const TCardConfig& Config = CardConfigs[nVoice];
	++Card.nCounter;

	const uint16_t nRomSize = Config.bMultiRom ? 8 * 0x1000 : 0x1000;
	const uint16_t nMaxCount = Config.bSplitRom ? nRomSize / 2 : nRomSize;
	if (Card.nCounter >= nMaxCount)
	{
		Card.nCounter = 0;
		Card.bCounting = false;
	}

	const uint16_t nOffset = (Config.bSplitRom && Card.nMode != 3) ? nMaxCount : 0;
	const uint8_t* pRom = m_pRom[nVoice];
	const uint8_t nSample = pRom ? pRom[Card.nCounter + nOffset] : 0;
	Card.nCur = CLinnDrumAudio::DecodeDac(nSample);

	if (!Card.bDecaying && IsDecayEnabled(nVoice))
	{
		if ((IsEarlyDecayEnabled(nVoice) && Card.nCounter >= EarlyDecayStart) || Card.nCounter >= LateDecayStart)
		{
			Card.bDecaying = true;
			Card.nEgCoef = RcCoef(Card.nDecayR[HasGainVariations(Config) ? Card.nMode : 0], Config.c3);
			Card.nEgTarget = 0.0f;
		}
	}
}

unsigned CDmxAudio::GetActiveVoices() const
{
	unsigned n = 0;
	for (const TCard& Card : m_Card)
		n += Card.bCounting ? 1 : 0;
	return n;
}

void CDmxAudio::Render(float* pOut, size_t nFrames)
{
	constexpr float DacVolts = DacI2VR * DacFullScaleMult;
	constexpr float Quiet = 1e-6f;
	constexpr size_t BlockSize = 64;

	while (nFrames)
	{
		const size_t nBlock = nFrames < BlockSize ? nFrames : BlockSize;
		float MixLeft[BlockSize] = {}, MixRight[BlockSize] = {};

		// Karty po blocích: stav v lokálních proměnných (zápisy do výstupu by
		// jinak kvůli aliasingu nutily stav karty po každém vzorku znovu načítat)
		for (unsigned v = 0; v < NumVoices; ++v)
		{
			TCard& Card = m_Card[v];
			const bool bEg = HasDecay(CardConfigs[v]);

			// Nečinná karta s ustálenými filtry Sallen-Key: biquady se už nepočítají
			// (s nulovým vstupem by jejich stav klesl do denormálních čísel, než
			// doběhne pomalý oddělovací kondenzátor), běží jen RC horní propust;
			// po jejím ustálení je výstup nulový a karta se přeskočí
			if (!Card.bCounting && fabsf(Card.nCur - Card.nPrev) * DacVolts < Quiet)
			{
				const float nIref = bEg ? Card.nEgV : Card.nFixedIref;
				const float nIn = Card.nCur * DacVolts * nIref;
				if (fabsf(nIn - Card.nLastIn) < Quiet && fabsf(Card.nLastOut - nIn) < Quiet)
				{
					const float x = Card.nLastOut;
					float nHpf = Card.nHpfState;
					if (fabsf(nHpf - x) < Quiet)
						continue;
					const float nHpfCoef = Card.nHpfCoef, nGainLeft = Card.nGainLeft, nGainRight = Card.nGainRight;
					for (size_t n = 0; n < nBlock; ++n)
					{
						nHpf += (x - nHpf) * nHpfCoef;
						const float y = x - nHpf;
						MixLeft[n] += y * nGainLeft;
						MixRight[n] += y * nGainRight;
					}
					Card.nHpfState = nHpf;
					continue;
				}
			}

			const float nStep = Card.nRate[CardConfigs[v].bPitchControl ? Card.nMode : 0] / m_nSampleRate;
			float nPhase = Card.nPhase;
			float nEgV = Card.nEgV, nEgTarget = Card.nEgTarget, nEgCoef = Card.nEgCoef;
			const float nFixedIref = Card.nFixedIref;
			float nPrev = Card.nPrev, nCur = Card.nCur;
			TBiquad F[3] = {Card.Filter[0], Card.Filter[1], Card.Filter[2]};
			const float nFilterGain = Card.nFilterGain;
			float nHpf = Card.nHpfState;
			const float nHpfCoef = Card.nHpfCoef, nGainLeft = Card.nGainLeft, nGainRight = Card.nGainRight;
			float nIn = 0.0f, x = 0.0f;

			for (size_t n = 0; n < nBlock; ++n)
			{
				// 555 takt (výška podle režimu u tomů)
				nPhase += nStep;
				if (nPhase >= 1.0f)
				{
					do
					{
						nPhase -= 1.0f;
						Tick(v);
					} while (nPhase >= 1.0f);
					nPrev = Card.nPrev;
					nCur = Card.nCur;
					nEgTarget = Card.nEgTarget;
					nEgCoef = Card.nEgCoef;
				}

				// Obálka na Iref, DAC s převodem na napětí
				float nIref = nFixedIref;
				if (bEg)
				{
					nEgV += (nEgTarget - nEgV) * nEgCoef;
					nIref = nEgV;
				}
				nIn = (nPrev + (nCur - nPrev) * nPhase) * DacVolts * nIref;

				// 3× Sallen-Key dolní propust
				x = nIn * nFilterGain;
				for (TBiquad& B : F)
				{
					const float y = B.b0 * x + B.z1;
					B.z1 = B.b1 * x - B.a1 * y + B.z2;
					B.z2 = B.b2 * x - B.a2 * y;
					x = y;
				}

				// Oddělovací kondenzátor C10 (RC horní propust), mix
				nHpf += (x - nHpf) * nHpfCoef;
				const float y = x - nHpf;
				MixLeft[n] += y * nGainLeft;
				MixRight[n] += y * nGainRight;
			}

			Card.nPhase = nPhase;
			Card.nEgV = nEgV;
			for (unsigned i = 0; i < 3; ++i)
				Card.Filter[i] = F[i];
			Card.nHpfState = nHpf;
			Card.nLastIn = nIn;
			Card.nLastOut = x;
		}

		for (size_t n = 0; n < nBlock; ++n)
		{
			float nLeft = MixLeft[n], nRight = MixRight[n];
			// Mono: pasivní mix L + P přes 1k (R33, R34)
			if (!m_bStereo)
				nLeft = nRight = 0.5f * (nLeft + nRight);
			pOut[2 * n] = nLeft * m_nMasterGain;
			pOut[2 * n + 1] = nRight * m_nMasterGain;
		}
		pOut += 2 * nBlock;
		nFrames -= nBlock;
	}
}
