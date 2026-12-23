//
// geonkickcore.cpp
//
// ACRSynth: jádro enginu Geonkick – render nástrojů DSP Geonkicku do tabulek
// a jejich přehrávání z MIDI (viz include/synth/geonkick/geonkickcore.h).
//
// Render (CGeonkickRenderer) je přepis gkick_synth_process() a
// gkick_synth_get_value() ze synthesizer.c Geonkicku 3.9.3 (Iurie Nistor,
// GPLv3+) bez zámků, vláken a audio výstupu; nastavení nástroje odpovídá
// DspProxy::setPercussionState() GUI Geonkicku.
//
// This file is part of ACRSynth (mt32-pi fork), GPLv3+.
//

#include <cmath>
#include <cstdlib>
#include <cstring>
#include <new>

#include "synth/geonkick/geonkickcore.h"

extern "C" {
#include "dsp/oscillator.h"
#include "dsp/distortion.h"
#include "dsp/envelope.h"
#include "dsp/filter.h"
#include "dsp/gkick_buffer.h"
}
// geonkick_internal.h definuje makro min()
#undef min

#include "geonkickkits.inc"

namespace
{
	constexpr unsigned NumOscillators = GKICK_OSC_GROUPS_NUMBER * GKICK_OSC_GROUP_SIZE;
	static_assert(NumOscillators == 9, "Geonkick has 3 layers of 3 oscillators");

	constexpr unsigned NumKits = sizeof(Kits) / sizeof(Kits[0]);
	constexpr unsigned NumPercussions = sizeof(Percussions) / sizeof(Percussions[0]);

	// Dušení (choke) a ukradení hlasu: doběh 5 ms
	constexpr float FadeSeconds = 0.005f;

	inline float Clamp(float x, float a, float b) { return x < a ? a : (x > b ? b : x); }

	// Nastaví body obálky; prázdný popis = výchozí obálka DSP (dva body s hodnotou nDefault)
	void SetEnvelope(struct gkick_envelope* pEnv, const TGeonkickEnv& Env, float nDefault)
	{
		struct gkick_envelope_point_info Points[256];
		size_t n = 0;
		if (Env.pPoints && Env.nPoints)
		{
			for (; n < Env.nPoints; ++n)
			{
				Points[n].x = Env.pPoints[n].x;
				Points[n].y = Env.pPoints[n].y;
				Points[n].control_point = Env.pPoints[n].bControl;
			}
		}
		else
		{
			Points[0] = {0.0f, nDefault, false};
			Points[1] = {1.0f, nDefault, false};
			n = 2;
		}
		gkick_envelope_set_points(pEnv, Points, n);
	}

	void SetDistortion(struct gkick_distortion* pDist, const TGeonkickDist& Dist)
	{
		gkick_distortion_enable(pDist, Dist.bEnabled);
		gkick_distortion_set_type(pDist, static_cast<enum gkick_distortion_type>(Dist.nType));
		gkick_distortion_set_in_limiter(pDist, Dist.nInLimiter);
		gkick_distortion_set_out_limiter(pDist, Dist.nOutLimiter);
		gkick_distortion_set_drive(pDist, Dist.nDrive);
		SetEnvelope(pDist->drive_env, Dist.Drive, 1.0f);
		SetEnvelope(pDist->volume_env, Dist.Volume, 1.0f);
	}

	void SetFilter(struct gkick_filter* pFilter, uint8_t nType, float nCutoff, float nFactor, uint8_t nApply,
	               const TGeonkickEnv& Cutoff, const TGeonkickEnv& Q)
	{
		gkick_filter_set_type(pFilter, static_cast<enum gkick_filter_type>(nType));
		gkick_filter_set_cutoff_freq(pFilter, nCutoff);
		// Geonkick odmítne faktor < 0.5 a nechá předchozí: výchozí hodnota DSP
		gkick_filter_set_factor(pFilter, GEONKICK_DEFAULT_FILTER_FACTOR);
		gkick_filter_set_factor(pFilter, nFactor);
		gkick_envelope_set_apply_type(pFilter->cutoff_env, static_cast<enum gkick_envelope_apply_type>(nApply));
		SetEnvelope(pFilter->cutoff_env, Cutoff, 1.0f);
		SetEnvelope(pFilter->q_env, Q, 1.0f);
	}
}

// Syntezátor jednoho nástroje (náhrada struct gkick_synth): objekty DSP se
// vytvoří jednou a pro každý nástroj se jen přenastaví.
class CGeonkickRenderer
{
public:
	explicit CGeonkickRenderer(unsigned nSampleRate) : m_nSampleRate(nSampleRate) {}

	~CGeonkickRenderer()
	{
		for (auto& pOsc : m_pOsc)
			if (pOsc)
				gkick_osc_free(&pOsc);
		if (m_pFilter)
			gkick_filter_free(&m_pFilter);
		if (m_pDistortion)
			gkick_distortion_free(&m_pDistortion);
		if (m_pEnvelope)
			gkick_envelope_destroy(m_pEnvelope);
	}

	bool Create()
	{
		for (auto& pOsc : m_pOsc)
			if (!(pOsc = gkick_osc_create(static_cast<int>(m_nSampleRate))))
				return false;
		if (gkick_filter_new(&m_pFilter, static_cast<int>(m_nSampleRate)) != GEONKICK_OK)
			return false;
		if (gkick_distortion_new(&m_pDistortion, static_cast<int>(m_nSampleRate)) != GEONKICK_OK)
			return false;
		m_pEnvelope = gkick_envelope_create();
		return m_pEnvelope != nullptr;
	}

	size_t Render(const TGeonkickPercussion& Perc, float* pOut, size_t nMaxFrames)
	{
		if (!Setup(Perc))
			return 0;

		// gkick_synth_process(): délka bufferu, krok času, reset oscilátorů a filtru
		size_t nSize = static_cast<size_t>(m_nLength * static_cast<float>(m_nSampleRate));
		if (nSize > nMaxFrames)
			nSize = nMaxFrames;
		if (nSize < 1)
			return 0;
		const gkick_real nDt = m_nLength / static_cast<gkick_real>(nSize);
		ResetOscillators();
		gkick_filter_init(m_pFilter);

		for (size_t i = 0; i < nSize; ++i)
		{
			gkick_real nVal = GetValue(static_cast<gkick_real>(i) * nDt);
			if (std::isnan(nVal))
				nVal = 0.0f;
			pOut[i] = Clamp(nVal, -1.0f, 1.0f);
		}

		FreeSamples();
		return nSize;
	}

private:
	bool Setup(const TGeonkickPercussion& Perc)
	{
		m_nLength = Perc.nLength;
		m_nAmplitude = Perc.nAmplitude;
		for (unsigned i = 0; i < GKICK_OSC_GROUPS_NUMBER; ++i)
		{
			m_bGroup[i] = Perc.bLayer[i];
			m_nGroupAmp[i] = Perc.nLayerAmp[i];
		}

		m_bFilter = Perc.bFilter;
		SetFilter(m_pFilter, Perc.nFilterType, Perc.nCutoff, Perc.nFactor, Perc.nCutoffApply, Perc.Cutoff, Perc.Q);
		SetEnvelope(m_pEnvelope, Perc.Ampl, 1.0f);
		SetDistortion(m_pDistortion, Perc.Dist);

		for (unsigned i = 0; i < NumOscillators; ++i)
		{
			const TGeonkickOsc& Def = Perc.Osc[i];
			struct gkick_oscillator* pOsc = m_pOsc[i];
			gkick_osc_set_state(pOsc, Def.bEnabled ? GEONKICK_OSC_STATE_ENABLED : GEONKICK_OSC_STATE_DISABLED);
			pOsc->func = static_cast<enum geonkick_osc_func_type>(Def.nFunction);
			pOsc->initial_phase = Def.nPhase;
			pOsc->seed = Def.nSeed;
			pOsc->amplitude = Def.nAmplitude;
			pOsc->frequency = Def.nFrequency;
			pOsc->pitch_shift = Def.nPitchShift;
			pOsc->noise_density = Def.nNoiseDensity;
			pOsc->filter_enabled = Def.bFilter;
			SetFilter(pOsc->filter, Def.nFilterType, Def.nCutoff, Def.nFactor, Def.nCutoffApply, Def.Cutoff, Def.Q);
			SetEnvelope(pOsc->envelopes[GKICK_OSC_AMPLITUDE_ENVELOPE], Def.Ampl, 1.0f);
			gkick_envelope_set_apply_type(pOsc->envelopes[GKICK_OSC_FREQUENCY_ENVELOPE],
			                              static_cast<enum gkick_envelope_apply_type>(Def.nFreqApply));
			SetEnvelope(pOsc->envelopes[GKICK_OSC_FREQUENCY_ENVELOPE], Def.Freq, 1.0f);
			SetEnvelope(pOsc->envelopes[GKICK_OSC_PITCH_SHIFT_ENVELOPE], Def.Pitch, 0.5f);
			SetEnvelope(pOsc->envelopes[GKICK_OSC_NOISE_DENSITY_ENVELOPE], Def.Noise, 1.0f);
			SetDistortion(pOsc->distortion, Def.Dist);
			pOsc->is_fm = Def.bFM;
			pOsc->fm_k = Def.nFmK;

			// Vzorek oscilátoru (geonkick_synth_set_osc_sample)
			if (Def.pSample && Def.nSampleLength)
			{
				gkick_buffer_new(&pOsc->sample, static_cast<int>(Def.nSampleLength));
				if (!pOsc->sample)
					return false;
				for (uint32_t n = 0; n < Def.nSampleLength; ++n)
					pOsc->sample->buff[n] = Def.pSample[n] * Def.nSampleScale;
				pOsc->sample->size = Def.nSampleLength;
				gkick_buffer_reset(pOsc->sample);
			}
		}
		return true;
	}

	void FreeSamples()
	{
		for (auto pOsc : m_pOsc)
			if (pOsc->sample)
				gkick_buffer_free(&pOsc->sample);
	}

	// gkick_synth_reset_oscillators(); navíc nulování Brownova šumu (v Geonkicku
	// je nulový jen při vytvoření oscilátoru, tj. pro první render)
	void ResetOscillators()
	{
		for (auto pOsc : m_pOsc)
		{
			pOsc->phase = pOsc->initial_phase;
			pOsc->fm_input = 0.0f;
			pOsc->seedp = pOsc->seed;
			pOsc->brownian = 0.0f;
			gkick_filter_init(pOsc->filter);
			if (pOsc->sample)
				gkick_buffer_reset(pOsc->sample);
		}
	}

	// gkick_synth_get_value()
	gkick_real GetValue(gkick_real t)
	{
		gkick_real nVal = 0.0f;
		for (unsigned i = 0; i < NumOscillators; ++i)
		{
			struct gkick_oscillator* pOsc = m_pOsc[i];
			if (!m_bGroup[i / GKICK_OSC_GROUP_SIZE] || !gkick_osc_enabled(pOsc))
				continue;
			if (pOsc->is_fm && i % 3 == 0 && i + 1 < NumOscillators)
				m_pOsc[i + 1]->fm_input = gkick_osc_value(pOsc, t, m_nLength);
			else
				nVal += m_nGroupAmp[i / GKICK_OSC_GROUP_SIZE] * gkick_osc_value(pOsc, t, m_nLength);
			gkick_osc_increment_phase(pOsc, t, m_nLength);
		}

		const gkick_real nEnvX = t / m_nLength;
		nVal *= m_nAmplitude * gkick_envelope_get_value(m_pEnvelope, nEnvX);
		if (m_bFilter)
			gkick_filter_val(m_pFilter, nVal, &nVal, nEnvX);
		if (m_pDistortion->enabled)
			gkick_distortion_val(m_pDistortion, nVal, &nVal, nEnvX);
		return nVal;
	}

	unsigned m_nSampleRate;
	struct gkick_oscillator* m_pOsc[NumOscillators] = {};
	struct gkick_filter* m_pFilter = nullptr;
	struct gkick_distortion* m_pDistortion = nullptr;
	struct gkick_envelope* m_pEnvelope = nullptr;

	gkick_real m_nLength = 0.3f;
	gkick_real m_nAmplitude = 1.0f;
	bool m_bGroup[GKICK_OSC_GROUPS_NUMBER] = {};
	gkick_real m_nGroupAmp[GKICK_OSC_GROUPS_NUMBER] = {1.0f, 1.0f, 1.0f};
	bool m_bFilter = false;
};

CGeonkickCore::CGeonkickCore(unsigned nSampleRate)
	: m_nSampleRate(nSampleRate),
	  m_pRenderer(nullptr),
	  m_pBank(nullptr),
	  m_nChannel(10),
	  m_nSelected(0),
	  m_nAgeCounter(0)
{
	memset(m_Voices, 0, sizeof(m_Voices));
	ResetControllers();

	CGeonkickRenderer* pRenderer = new (std::nothrow) CGeonkickRenderer(nSampleRate);
	if (pRenderer && pRenderer->Create())
		m_pRenderer = pRenderer;
	else
		delete pRenderer;
}

CGeonkickCore::~CGeonkickCore()
{
	// Banku vlastní volající (RenderKit / InstallKit / FreeBank)
	delete m_pRenderer;
}

unsigned CGeonkickCore::GetKitCount()
{
	return NumKits;
}

const char* CGeonkickCore::GetKitName(unsigned nKit)
{
	return nKit < NumKits ? Kits[nKit].pName : "";
}

const TGeonkickKit& CGeonkickCore::GetKit(unsigned nKit)
{
	return Kits[nKit < NumKits ? nKit : 0];
}

unsigned CGeonkickCore::GetPercussionCount()
{
	return NumPercussions;
}

const TGeonkickPercussion& CGeonkickCore::GetPercussion(unsigned nIndex)
{
	return Percussions[nIndex < NumPercussions ? nIndex : 0];
}

size_t CGeonkickCore::RenderPercussion(const TGeonkickPercussion& Perc, float* pOut, size_t nMaxFrames)
{
	return m_pRenderer ? m_pRenderer->Render(Perc, pOut, nMaxFrames) : 0;
}

CGeonkickCore::TBank* CGeonkickCore::RenderKit(unsigned nKit)
{
	if (!m_pRenderer || nKit >= NumKits)
		return nullptr;

	TBank* pBank = new (std::nothrow) TBank;
	if (!pBank)
		return nullptr;
	memset(pBank, 0, sizeof(*pBank));
	pBank->nKit = nKit;

	const TGeonkickKit& Kit = Kits[nKit];
	uint16_t Unique[MaxSlots];
	for (unsigned s = 0; s < Kit.nSlots && s < MaxSlots; ++s)
	{
		const uint16_t nPerc = Kit.pSlots[s].nPercussion;
		unsigned b = 0;
		while (b < pBank->nBuffers && Unique[b] != nPerc)
			++b;

		if (b == pBank->nBuffers)
		{
			// Nový nástroj kitu: render do tabulky přesné délky
			const TGeonkickPercussion& Perc = Percussions[nPerc];
			const size_t nMax = static_cast<size_t>(Perc.nLength * m_nSampleRate) + 1;
			float* pData = static_cast<float*>(malloc(nMax * sizeof(float)));
			if (!pData)
			{
				FreeBank(pBank);
				return nullptr;
			}
			const size_t nLength = m_pRenderer->Render(Perc, pData, nMax);
			Unique[b] = nPerc;
			pBank->pBuffer[b] = pData;
			pBank->nLength[b] = static_cast<uint32_t>(nLength);
			++pBank->nBuffers;
		}

		pBank->pSlotData[s] = pBank->pBuffer[b];
		pBank->nSlotLength[s] = pBank->nLength[b];
		pBank->nSlotLimiter[s] = Percussions[nPerc].nLimiter;
	}
	return pBank;
}

CGeonkickCore::TBank* CGeonkickCore::InstallKit(TBank* pBank)
{
	TBank* pOld = m_pBank;
	m_pBank = pBank;
	for (TVoice& Voice : m_Voices)
		Voice.bActive = false;
	m_nSelected = 0;
	ResetSlotParams();
	return pOld;
}

void CGeonkickCore::FreeBank(TBank* pBank)
{
	if (!pBank)
		return;
	for (unsigned b = 0; b < pBank->nBuffers; ++b)
		free(pBank->pBuffer[b]);
	delete pBank;
}

unsigned CGeonkickCore::GetSlotCount() const
{
	if (!m_pBank)
		return 0;
	const unsigned n = Kits[m_pBank->nKit].nSlots;
	return n < MaxSlots ? n : MaxSlots;
}

const TGeonkickSlot* CGeonkickCore::GetSlot(unsigned nSlot) const
{
	if (nSlot >= GetSlotCount())
		return nullptr;
	return &Kits[m_pBank->nKit].pSlots[nSlot];
}

const char* CGeonkickCore::GetSlotName(unsigned nSlot) const
{
	const TGeonkickSlot* pSlot = GetSlot(nSlot);
	return pSlot ? pSlot->pName : "";
}

void CGeonkickCore::SelectSlot(unsigned nSlot)
{
	if (nSlot < GetSlotCount())
		m_nSelected = nSlot;
}

void CGeonkickCore::ResetSlotParams()
{
	for (TSlotParams& P : m_Params)
		P = {0.0f, 1.0f, 0.0f, 0.0f, 1.0f, 0.0f};
}

void CGeonkickCore::ResetControllers()
{
	ResetSlotParams();
	for (float& nGain : m_nGroupGain)
		nGain = 1.0f;
	m_nMasterGain = 1.0f;
	m_nVolume = 1.0f;
	m_nExpression = 1.0f;
	m_nKitTune = 0.0f;
}

float CGeonkickCore::GainFromCC(uint8_t nValue, uint8_t nUnity)
{
	// Kvadratická křivka, hodnota nUnity = zesílení 1
	const float x = static_cast<float>(nValue) / static_cast<float>(nUnity);
	return x * x;
}

void CGeonkickCore::ShortMessage(uint32_t nMessage)
{
	const uint8_t nStatus = nMessage & 0xFF;
	const uint8_t nData1 = (nMessage >> 8) & 0x7F;
	const uint8_t nData2 = (nMessage >> 16) & 0x7F;

	// Reset systému
	if (nStatus == 0xFF)
	{
		AllSoundOff();
		ResetControllers();
		return;
	}
	if (nStatus < 0x80 || nStatus >= 0xF0)
		return;

	const uint8_t nChannel = nStatus & 0x0F;
	const uint8_t nType = nStatus & 0xF0;

	// Knoby a táhla (CC 102-118) na všech kanálech, noty jen na kanálu bicích
	if (nType == 0xB0 && nData1 >= 102 && nData1 <= 118)
	{
		ControlChange(nData1, nData2);
		return;
	}
	if (m_nChannel && nChannel != m_nChannel - 1)
		return;

	switch (nType)
	{
		case 0x90:
			if (nData2)
				NoteOn(nData1, nData2);
			break;

		case 0xB0:
			ControlChange(nData1, nData2);
			break;

		default:
			break;
	}
}

void CGeonkickCore::ControlChange(uint8_t nCC, uint8_t nValue)
{
	TSlotParams& P = m_Params[m_nSelected < MaxSlots ? m_nSelected : 0];
	const float nCenter = (static_cast<float>(nValue) - 64.0f) / 64.0f;

	switch (nCC)
	{
		case 7:
			m_nVolume = GainFromCC(nValue, 100);
			break;

		case 11:
			m_nExpression = GainFromCC(nValue, 127);
			break;

		case 120:
		case 123:
			AllSoundOff();
			break;

		case 121:
			ResetControllers();
			break;

		// Knoby: vybraný nástroj
		case 102:
			P.nTune = nCenter * 12.0f;
			break;

		case 103:
			P.nDecay = static_cast<float>(nValue) / 127.0f;
			break;

		case 104:
			P.nTone = nValue == 64 ? 0.0f : nCenter;
			break;

		case 105:
			P.nDrive = static_cast<float>(nValue) / 127.0f;
			break;

		case 106:
			P.nLevel = GainFromCC(nValue, 100);
			break;

		case 107:
			P.nPan = Clamp(nCenter, -1.0f, 1.0f);
			break;

		case 108:
			m_nKitTune = nCenter * 12.0f;
			break;

		case 109:
			if (GetSlotCount())
				SelectSlot(static_cast<unsigned>(nValue) * GetSlotCount() / 128u);
			break;

		// Táhla: skupiny nástrojů a celková hlasitost
		case 110: case 111: case 112: case 113:
		case 114: case 115: case 116: case 117:
			m_nGroupGain[nCC - 110] = GainFromCC(nValue, 127);
			break;

		case 118:
			m_nMasterGain = GainFromCC(nValue, 127);
			break;

		default:
			break;
	}
}

void CGeonkickCore::NoteOn(uint8_t nNote, uint8_t nVelocity)
{
	if (!m_pBank)
		return;

	const TGeonkickKit& Kit = Kits[m_pBank->nKit];
	const unsigned nSlots = GetSlotCount();
	unsigned nSlot = 0;
	while (nSlot < nSlots && Kit.pSlots[nSlot].nNote != nNote)
		++nSlot;
	if (nSlot == nSlots || !m_pBank->nSlotLength[nSlot])
		return;

	const TGeonkickSlot& Slot = Kit.pSlots[nSlot];
	const float nFadeStep = 1.0f / (FadeSeconds * static_cast<float>(m_nSampleRate));

	// Dušení: nástroje stejné skupiny (hi-hat) rychle doběhnou
	unsigned nSameSlot = 0;
	TVoice* pOldestSame = nullptr;
	for (TVoice& Voice : m_Voices)
	{
		if (!Voice.bActive)
			continue;
		if (Slot.nChoke && Voice.nChoke == Slot.nChoke && Voice.nFadeStep == 0.0f)
			Voice.nFadeStep = nFadeStep;
		if (Voice.nSlot == nSlot)
		{
			++nSameSlot;
			if (!pOldestSame || Voice.nAge < pOldestSame->nAge)
				pOldestSame = &Voice;
		}
	}
	if (nSameSlot >= MaxVoicesPerSlot && pOldestSame && pOldestSame->nFadeStep == 0.0f)
		pOldestSame->nFadeStep = nFadeStep;

	// Volný hlas, jinak nejstarší
	TVoice* pVoice = nullptr;
	for (TVoice& Voice : m_Voices)
		if (!Voice.bActive)
		{
			pVoice = &Voice;
			break;
		}
	if (!pVoice)
	{
		pVoice = &m_Voices[0];
		for (TVoice& Voice : m_Voices)
			if (Voice.nAge < pVoice->nAge)
				pVoice = &Voice;
	}

	pVoice->bActive = true;
	pVoice->nSlot = static_cast<uint8_t>(nSlot);
	pVoice->nChoke = Slot.nChoke;
	pVoice->nAge = ++m_nAgeCounter;
	pVoice->pData = m_pBank->pSlotData[nSlot];
	pVoice->nLength = m_pBank->nSlotLength[nSlot];
	pVoice->nPos = 0.0;
	pVoice->nRate = 1.0f;		// nastaví Render() podle ladění
	pVoice->nGain = static_cast<float>(nVelocity) / 127.0f * m_pBank->nSlotLimiter[nSlot];
	pVoice->nFade = 1.0f;
	pVoice->nFadeStep = 0.0f;
	pVoice->nDecayEnv = 1.0f;
	pVoice->nLow = pVoice->nBand = 0.0f;
}

void CGeonkickCore::Render(float* pOut, size_t nFrames)
{
	memset(pOut, 0, nFrames * 2 * sizeof(float));
	if (!m_pBank)
		return;

	const TGeonkickKit& Kit = Kits[m_pBank->nKit];
	const float nRate = static_cast<float>(m_nSampleRate);
	const float nOutGain = m_nMasterGain * m_nVolume * m_nExpression;

	for (TVoice& Voice : m_Voices)
	{
		if (!Voice.bActive)
			continue;

		const TGeonkickSlot& Slot = Kit.pSlots[Voice.nSlot];
		const TSlotParams& P = m_Params[Voice.nSlot];

		// Parametry přehrávání (knoby) se čtou jednou za blok
		const float nSemis = static_cast<float>(Slot.nPitch) + P.nTune + m_nKitTune;
		const double nStep = std::pow(2.0, static_cast<double>(nSemis) / 12.0);

		// Decay < 1: exponenciální doznění, časová konstanta podle délky nástroje
		float nDecayMul = 1.0f;
		if (P.nDecay < 0.999f)
		{
			const float nSeconds = static_cast<float>(Voice.nLength) / nRate / static_cast<float>(nStep);
			const float nTau = (0.005f + P.nDecay * P.nDecay * nSeconds) * 0.5f;
			nDecayMul = std::exp(-1.0f / (nTau * nRate));
		}

		// Tón: SVF (Chamberlin), < 0 dolní propust 20 kHz -> 150 Hz, > 0 horní 20 Hz -> 4 kHz
		const bool bTone = P.nTone != 0.0f;
		float nF = 0.0f;
		if (bTone)
		{
			const float nCutoff = P.nTone < 0.0f ? 20000.0f * std::pow(150.0f / 20000.0f, -P.nTone)
			                                     : 20.0f * std::pow(4000.0f / 20.0f, P.nTone);
			nF = 2.0f * std::sin(3.14159265f * Clamp(nCutoff, 10.0f, nRate * 0.2f) / nRate);
		}
		constexpr float nDamp = 1.2f;

		// Drive: tanh s vyrovnanou úrovní
		const float nDriveK = 1.0f + P.nDrive * 15.0f;
		const float nDriveNorm = P.nDrive > 0.0f ? 1.0f / std::tanh(nDriveK) : 1.0f;

		const float nGain = Voice.nGain * P.nLevel * m_nGroupGain[Slot.nGroup & 7] * nOutGain;
		const float nPan = P.nPan;
		const float nGainL = nGain * (nPan > 0.0f ? 1.0f - nPan : 1.0f);
		const float nGainR = nGain * (nPan < 0.0f ? 1.0f + nPan : 1.0f);

		const float* pData = Voice.pData;
		const uint32_t nLength = Voice.nLength;
		for (size_t i = 0; i < nFrames; ++i)
		{
			const uint32_t n = static_cast<uint32_t>(Voice.nPos);
			if (n >= nLength || Voice.nFade <= 0.0f)
			{
				Voice.bActive = false;
				break;
			}

			// Lineární interpolace jako gkick_buffer_stretch_get_next()
			const float d = static_cast<float>(Voice.nPos - n);
			const float nNext = n + 1 < nLength ? pData[n + 1] : 0.0f;
			float x = pData[n] + (nNext - pData[n]) * d;
			Voice.nPos += nStep;

			if (bTone)
			{
				const float nHigh = x - Voice.nLow - nDamp * Voice.nBand;
				Voice.nBand += nF * nHigh;
				Voice.nLow += nF * Voice.nBand;
				x = P.nTone < 0.0f ? Voice.nLow : nHigh;
			}
			if (P.nDrive > 0.0f)
				x = std::tanh(x * nDriveK) * nDriveNorm;

			x *= Voice.nDecayEnv * Voice.nFade;
			Voice.nDecayEnv *= nDecayMul;
			if (Voice.nFadeStep > 0.0f)
				Voice.nFade -= Voice.nFadeStep;

			pOut[2 * i] += x * nGainL;
			pOut[2 * i + 1] += x * nGainR;
		}

		// Doznělý hlas (decay) uvolnit
		if (Voice.bActive && Voice.nDecayEnv < 1e-4f)
			Voice.bActive = false;
	}
}

void CGeonkickCore::AllSoundOff()
{
	for (TVoice& Voice : m_Voices)
		Voice.bActive = false;
}

unsigned CGeonkickCore::GetActiveVoices() const
{
	unsigned n = 0;
	for (const TVoice& Voice : m_Voices)
		if (Voice.bActive)
			++n;
	return n;
}
