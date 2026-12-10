//
// faustcore.cpp
//
// ACRSynth: jádro enginu Faust (viz faustcore.h).
//
// This file is part of ACRSynth (mt32-pi fork), GPLv3+.
//

#include <cmath>
#include <cstring>
#include <new>
#if defined(__SSE__)
#include <xmmintrin.h>
#endif

#include "synth/faust/faustcore.h"
#include "synth/faust/faustdsp.h"
#include "synth/faust/faustgen.h"

namespace
{
	using TFactory = CFaustDsp* (*)();

	// Pořadí = CFaustCore::TModel
	const TFactory Factories[] = {
		CreateFaustStrings, CreateFaustFlute, CreateFaustClarinet, CreateFaustBrass, CreateFaustBells,
		CreateFaustModal, CreateFaustGuitar, CreateFaustNylonguitar, CreateFaustHarp,
	};
	static_assert(sizeof(Factories) / sizeof(Factories[0]) == static_cast<unsigned>(CFaustCore::TModel::Count),
	              "every model needs a factory");

	const char* const ParamNames[CFaustCore::ParamCount] = {
		"pressure", "position", "bright", "character", "attack", "release", "decay", "vibdepth", "vibrate",
	};

	constexpr unsigned ModelCount = static_cast<unsigned>(CFaustCore::TModel::Count);
	constexpr float SilenceThreshold = 1e-4f; // asi -80 dB
	constexpr float VoiceIdleSeconds = 0.25f;
	constexpr float ReverbTailSeconds = 12.0f;

	// Sběr ukazatelů na hodnoty prvků UI podle názvu
	class CZoneCollector : public CFaustUI
	{
	public:
		static constexpr unsigned MaxZones = 32;

		virtual void AddZone(const char* pLabel, FAUSTFLOAT* pZone, FAUSTFLOAT nInit, FAUSTFLOAT, FAUSTFLOAT) override
		{
			*pZone = nInit;
			if (m_nZones < MaxZones)
				m_Zones[m_nZones++] = {pLabel, pZone};
		}

		float* Find(const char* pLabel) const
		{
			for (unsigned i = 0; i < m_nZones; ++i)
				if (strcmp(m_Zones[i].pLabel, pLabel) == 0)
					return m_Zones[i].pZone;
			return nullptr;
		}

	private:
		struct TZone
		{
			const char* pLabel;
			float* pZone;
		};
		TZone m_Zones[MaxZones];
		unsigned m_nZones = 0;
	};

	inline float Clamp01(float n) { return n < 0.0f ? 0.0f : n > 1.0f ? 1.0f : n; }
}

// Data presetů (faustpresets.cpp)
extern const CFaustCore::TVariant FaustVariants[];
extern const unsigned FaustVariantCount;

CFaustCore::CFaustCore(unsigned nSampleRate)
	: m_nSampleRate(nSampleRate),
	  m_nVoices(0),
	  m_Voices{},
	  m_pReverb(nullptr),
	  m_pReverbSize(nullptr),
	  m_pReverbDamp(nullptr),
	  m_nReverbTail(0),
	  m_bReverbClear(true),
	  m_nVariant(0),
	  m_nPreset(0),
	  m_pPreset(nullptr),
	  m_Params{},
	  m_nBend(0.0f),
	  m_nBendRange(2.0f),
	  m_nAftertouch(0.0f),
	  m_nVolume(1.0f),
	  m_nExpression(1.0f),
	  m_nReverbSend(0.0f),
	  m_bSustain(false),
	  m_nAgeCounter(0),
	  m_HeldNotes{},
	  m_HeldVelocity{},
	  m_nHeld(0),
	  m_VoiceBuffer{},
	  m_MixBuffer{},
	  m_DryBuffer{},
	  m_ReverbOut{}
{
}

CFaustCore::~CFaustCore()
{
	for (auto& Voice : m_Voices)
		for (auto* pDsp : Voice.pDsp)
			delete pDsp;
	delete m_pReverb;
}

bool CFaustCore::Initialize(unsigned nVoices)
{
	m_nVoices = nVoices < 1 ? 1 : nVoices > MaxVoices ? MaxVoices : nVoices;

	for (unsigned v = 0; v < m_nVoices; ++v)
	{
		TVoice& Voice = m_Voices[v];
		Voice.nNote = -1;
		for (unsigned m = 0; m < ModelCount; ++m)
		{
			CFaustDsp* pDsp = Factories[m]();
			if (!pDsp)
				return false;
			Voice.pDsp[m] = pDsp;
			pDsp->init(static_cast<int>(m_nSampleRate));

			CZoneCollector Collector;
			pDsp->buildUserInterface(&Collector);
			TZones& Zones = Voice.Zones[m];
			Zones.pFreq = Collector.Find("freq");
			Zones.pGate = Collector.Find("gate");
			Zones.pGain = Collector.Find("gain");
			if (!Zones.pFreq || !Zones.pGate || !Zones.pGain)
				return false;
			for (unsigned p = 0; p < ParamCount; ++p)
				Zones.pParams[p] = Collector.Find(ParamNames[p]);
		}
	}

	m_pReverb = CreateFaustReverb();
	if (!m_pReverb)
		return false;
	m_pReverb->init(static_cast<int>(m_nSampleRate));
	CZoneCollector Collector;
	m_pReverb->buildUserInterface(&Collector);
	m_pReverbSize = Collector.Find("size");
	m_pReverbDamp = Collector.Find("damp");

	SetVariant(0);
	return true;
}

unsigned CFaustCore::GetVariantCount()
{
	return FaustVariantCount;
}

const CFaustCore::TVariant& CFaustCore::GetVariant(unsigned nIndex)
{
	return FaustVariants[nIndex < FaustVariantCount ? nIndex : 0];
}

const char* CFaustCore::GetParamName(EParam Param)
{
	return Param < ParamCount ? ParamNames[Param] : "";
}

const CFaustCore::TPreset& CFaustCore::GetPreset() const
{
	return *m_pPreset;
}

void CFaustCore::SetVariant(unsigned nIndex)
{
	m_nVariant = nIndex < FaustVariantCount ? nIndex : 0;
	SetPreset(0);
}

void CFaustCore::SetPreset(unsigned nIndex)
{
	const TVariant& Variant = FaustVariants[m_nVariant];
	m_nPreset = nIndex < Variant.nPresets ? nIndex : 0;
	m_pPreset = &Variant.pPresets[m_nPreset];
	ApplyPreset();
}

void CFaustCore::SetCustomPreset(const TPreset& Preset)
{
	m_pPreset = &Preset;
	ApplyPreset();
}

void CFaustCore::ApplyPreset()
{
	AllNotesOff();

	for (unsigned p = 0; p < ParamCount; ++p)
		m_Params[p] = m_pPreset->Params[p];
	m_nReverbSend = m_pPreset->nReverb;
	if (m_pReverbSize)
		*m_pReverbSize = m_pPreset->nReverbSize;

	// Pevné parametry presetu (r2.., tube) do všech hlasů modelu; model začíná z ticha
	const unsigned m = static_cast<unsigned>(m_pPreset->Model);
	for (unsigned v = 0; v < m_nVoices; ++v)
	{
		m_Voices[v].pDsp[m]->instanceClear();
		CZoneCollector Collector;
		m_Voices[v].pDsp[m]->buildUserInterface(&Collector); // vrátí výchozí hodnoty
		TZones& Zones = m_Voices[v].Zones[m];
		for (unsigned e = 0; e < MaxExtras; ++e)
		{
			Zones.pExtras[e] = nullptr;
			const TExtra& Extra = m_pPreset->Extras[e];
			if (!Extra.pLabel)
				break;
			Zones.pExtras[e] = Collector.Find(Extra.pLabel);
			if (Zones.pExtras[e])
				*Zones.pExtras[e] = Extra.nValue;
		}
	}
}

void CFaustCore::AllNotesOff()
{
	const unsigned m = m_pPreset ? static_cast<unsigned>(m_pPreset->Model) : 0;
	for (unsigned v = 0; v < m_nVoices; ++v)
	{
		TVoice& Voice = m_Voices[v];
		if (Voice.nNote >= 0 || Voice.bGate)
			Voice.pDsp[m]->instanceClear();
		Voice.nNote = -1;
		Voice.bKeyDown = Voice.bSustained = Voice.bGate = Voice.bRetrigger = false;
		if (Voice.pDsp[m])
			*Voice.Zones[m].pGate = 0.0f;
	}
	m_nHeld = 0;
	m_bSustain = false;
	if (m_pReverb && !m_bReverbClear)
	{
		m_pReverb->instanceClear();
		m_bReverbClear = true;
	}
	m_nReverbTail = 0;
}

void CFaustCore::ShortMessage(uint32_t nMessage)
{
	if (!m_pPreset)
		return;

	const uint8_t nStatus = nMessage & 0xF0;
	const uint8_t nData1 = (nMessage >> 8) & 0x7F;
	const uint8_t nData2 = (nMessage >> 16) & 0x7F;

	switch (nStatus)
	{
		case 0x80:
			NoteOff(nData1);
			break;
		case 0x90:
			if (nData2)
				NoteOn(nData1, nData2);
			else
				NoteOff(nData1);
			break;
		case 0xA0: // poly aftertouch = tlak (nejvyšší)
			m_nAftertouch = nData2 / 127.0f;
			break;
		case 0xB0:
			ControlChange(nData1, nData2);
			break;
		case 0xD0:
			m_nAftertouch = nData1 / 127.0f;
			break;
		case 0xE0:
			m_nBend = ((nData2 << 7 | nData1) - 8192) / 8192.0f * m_nBendRange;
			break;
		default:
			break;
	}
}

void CFaustCore::ControlChange(uint8_t nController, uint8_t nValue)
{
	const float n = nValue / 127.0f;
	switch (nController)
	{
		case 1: m_Params[VibDepth] = n; break;
		case 2: m_Params[Pressure] = n; break;
		case 16: m_Params[Position] = n; break;
		case 17: m_Params[Character] = n; break;
		case 74: m_Params[Bright] = n; break;
		case 73: m_Params[Attack] = n; break;
		case 72: m_Params[Release] = n; break;
		case 75: m_Params[Decay] = n; break;
		case 76: m_Params[VibRate] = n; break;
		case 7: m_nVolume = n; break;
		case 11: m_nExpression = n; break;
		case 91: m_nReverbSend = n; break;
		case 64: SetSustain(nValue >= 64); break;

		case 121: // reset ovladačů
			m_nBend = 0.0f;
			m_nAftertouch = 0.0f;
			m_nExpression = 1.0f;
			m_Params[VibDepth] = m_pPreset->Params[VibDepth];
			SetSustain(false);
			break;

		case 120: // all sound off
			AllNotesOff();
			break;

		case 123: // all notes off: uvolnit
			m_nHeld = 0;
			SetSustain(false);
			for (unsigned v = 0; v < m_nVoices; ++v)
				if (m_Voices[v].nNote >= 0)
					ReleaseVoice(m_Voices[v]);
			break;

		default:
			break;
	}
}

void CFaustCore::SetSustain(bool bOn)
{
	m_bSustain = bOn;
	if (bOn)
		return;
	for (unsigned v = 0; v < m_nVoices; ++v)
		if (m_Voices[v].bSustained)
			ReleaseVoice(m_Voices[v]);
}

float CFaustCore::NoteFreq(int nNote) const
{
	return 440.0f * powf(2.0f, (nNote - 69 + m_pPreset->nTranspose + m_nBend) / 12.0f);
}

void CFaustCore::StartVoice(TVoice& Voice, int nNote, uint8_t nVelocity, bool bLegato)
{
	Voice.nNote = nNote;
	Voice.bKeyDown = true;
	Voice.bSustained = false;
	Voice.nAge = ++m_nAgeCounter;
	Voice.nSilentFrames = 0;
	// Rozložení not ve stereu (polyfonní nástroje), mono uprostřed
	Voice.nPan = m_pPreset->nPolyphony > 1 ? (nNote - 60) / 96.0f : 0.0f;
	if (bLegato)
		return;

	const float nVel = nVelocity / 127.0f;
	Voice.nGain = m_pPreset->nVelocityMin + (1.0f - m_pPreset->nVelocityMin) * nVel;
	Voice.bRetrigger = Voice.bGate; // gate musí spadnout, aby model znovu zahrál
	Voice.bGate = true;
}

void CFaustCore::ReleaseVoice(TVoice& Voice)
{
	Voice.bKeyDown = false;
	Voice.bSustained = false;
	Voice.bGate = false;
	Voice.bRetrigger = false;
}

void CFaustCore::NoteOn(uint8_t nNote, uint8_t nVelocity)
{
	if (m_pPreset->nPolyphony <= 1)
	{
		// Mono/legato: hlas 0, zásobník držených not
		unsigned j = 0;
		for (unsigned i = 0; i < m_nHeld; ++i)
			if (m_HeldNotes[i] != nNote)
			{
				m_HeldNotes[j] = m_HeldNotes[i];
				m_HeldVelocity[j++] = m_HeldVelocity[i];
			}
		m_nHeld = j;
		if (m_nHeld == MaxHeld)
		{
			memmove(m_HeldNotes, m_HeldNotes + 1, MaxHeld - 1);
			memmove(m_HeldVelocity, m_HeldVelocity + 1, MaxHeld - 1);
			--m_nHeld;
		}
		m_HeldNotes[m_nHeld] = nNote;
		m_HeldVelocity[m_nHeld++] = nVelocity;

		TVoice& Voice = m_Voices[0];
		const bool bLegato = Voice.nNote >= 0 && Voice.bGate && !Voice.bRetrigger;
		StartVoice(Voice, nNote, nVelocity, bLegato);
		return;
	}

	const unsigned nPoly = m_pPreset->nPolyphony < m_nVoices ? m_pPreset->nPolyphony : m_nVoices;

	// Stejná nota znovu: týž hlas
	TVoice* pVoice = nullptr;
	for (unsigned v = 0; v < nPoly && !pVoice; ++v)
		if (m_Voices[v].nNote == nNote)
			pVoice = &m_Voices[v];

	// Volný, jinak nejstarší uvolněný, jinak nejstarší
	for (unsigned v = 0; v < nPoly && !pVoice; ++v)
		if (m_Voices[v].nNote < 0)
			pVoice = &m_Voices[v];
	if (!pVoice)
	{
		for (unsigned v = 0; v < nPoly; ++v)
		{
			TVoice& Voice = m_Voices[v];
			if (!Voice.bKeyDown && !Voice.bSustained && (!pVoice || Voice.nAge < pVoice->nAge))
				pVoice = &Voice;
		}
	}
	if (!pVoice)
	{
		pVoice = &m_Voices[0];
		for (unsigned v = 1; v < nPoly; ++v)
			if (m_Voices[v].nAge < pVoice->nAge)
				pVoice = &m_Voices[v];
	}

	StartVoice(*pVoice, nNote, nVelocity, false);
}

void CFaustCore::NoteOff(uint8_t nNote)
{
	if (m_pPreset->nPolyphony <= 1)
	{
		unsigned j = 0;
		for (unsigned i = 0; i < m_nHeld; ++i)
			if (m_HeldNotes[i] != nNote)
			{
				m_HeldNotes[j] = m_HeldNotes[i];
				m_HeldVelocity[j++] = m_HeldVelocity[i];
			}
		m_nHeld = j;

		TVoice& Voice = m_Voices[0];
		if (Voice.nNote != nNote || !Voice.bKeyDown)
			return;
		if (m_nHeld)
			StartVoice(Voice, m_HeldNotes[m_nHeld - 1], m_HeldVelocity[m_nHeld - 1], true); // legato zpět
		else if (m_bSustain)
		{
			Voice.bKeyDown = false;
			Voice.bSustained = true;
		}
		else
			ReleaseVoice(Voice);
		return;
	}

	for (unsigned v = 0; v < m_nVoices; ++v)
	{
		TVoice& Voice = m_Voices[v];
		if (Voice.nNote != nNote || !Voice.bKeyDown)
			continue;
		if (m_bSustain)
		{
			Voice.bKeyDown = false;
			Voice.bSustained = true;
		}
		else
			ReleaseVoice(Voice);
	}
}

void CFaustCore::WriteZones(TVoice& Voice, bool bGate)
{
	const unsigned m = static_cast<unsigned>(m_pPreset->Model);
	TZones& Zones = Voice.Zones[m];
	*Zones.pFreq = NoteFreq(Voice.nNote);
	*Zones.pGate = bGate ? 1.0f : 0.0f;
	*Zones.pGain = Voice.nGain;
	for (unsigned p = 0; p < ParamCount; ++p)
	{
		if (!Zones.pParams[p])
			continue;
		float n = m_Params[p];
		if (p == Pressure)
			n = Clamp01(n + m_nAftertouch * 0.5f); // aftertouch přidá tlak smyčce / dechu
		*Zones.pParams[p] = n;
	}
}

unsigned CFaustCore::GetActiveVoices() const
{
	unsigned n = 0;
	for (unsigned v = 0; v < m_nVoices; ++v)
		n += m_Voices[v].nNote >= 0;
	return n;
}

void CFaustCore::Render(float* pOutBuffer, size_t nFrames)
{
	// Denormály na nulu jen po dobu výpočtu (doznívající rezonátory a dozvuk; na x86
	// bez toho zvony stály 4× víc), pak původní stav FPU
#if defined(__aarch64__)
	uint64_t nFPCR;
	asm volatile("mrs %0, fpcr" : "=r"(nFPCR));
	asm volatile("msr fpcr, %0" : : "r"(nFPCR | (1u << 24))); // FZ
#elif defined(__SSE__)
	const unsigned nCSR = _mm_getcsr();
	_mm_setcsr(nCSR | 0x8040); // FTZ | DAZ
#endif

	while (nFrames)
	{
		const unsigned n = nFrames < ChunkFrames ? static_cast<unsigned>(nFrames) : ChunkFrames;
		RenderChunk(pOutBuffer, n);
		pOutBuffer += n * 2;
		nFrames -= n;
	}

#if defined(__aarch64__)
	asm volatile("msr fpcr, %0" : : "r"(nFPCR));
#elif defined(__SSE__)
	_mm_setcsr(nCSR);
#endif
}

void CFaustCore::RenderChunk(float* pOut, unsigned nFrames)
{
	const unsigned m = static_cast<unsigned>(m_pPreset->Model);
	const float nLevel = m_pPreset->nLevel * m_nVolume * m_nExpression;
	bool bActive = false;

	memset(m_MixBuffer, 0, sizeof(float) * nFrames);
	memset(m_DryBuffer, 0, sizeof(float) * nFrames * 2);

	for (unsigned v = 0; v < m_nVoices; ++v)
	{
		TVoice& Voice = m_Voices[v];
		if (Voice.nNote < 0)
			continue;
		bActive = true;

		CFaustDsp* pDsp = Voice.pDsp[m];
		float* Outputs[1] = {m_VoiceBuffer};
		if (Voice.bRetrigger)
		{
			// Jeden vzorek s gate = 0: nový náběh (drnknutí, úder, obálka)
			WriteZones(Voice, false);
			pDsp->compute(1, nullptr, Outputs);
			Voice.bRetrigger = false;
			WriteZones(Voice, true);
			float* Rest[1] = {m_VoiceBuffer + 1};
			if (nFrames > 1)
				pDsp->compute(static_cast<int>(nFrames - 1), nullptr, Rest);
		}
		else
		{
			WriteZones(Voice, Voice.bGate);
			pDsp->compute(static_cast<int>(nFrames), nullptr, Outputs);
		}

		// Stereo: lineární panoráma ±0,5, mix pro dozvuk
		const float nPan = Voice.nPan < -0.5f ? -0.5f : Voice.nPan > 0.5f ? 0.5f : Voice.nPan;
		const float nLeft = 0.5f - nPan * 0.5f, nRight = 0.5f + nPan * 0.5f;
		float nPeak = 0.0f;
		for (unsigned i = 0; i < nFrames; ++i)
		{
			const float s = m_VoiceBuffer[i];
			nPeak = fabsf(s) > nPeak ? fabsf(s) : nPeak;
			m_MixBuffer[i] += s;
			m_DryBuffer[i * 2] += s * nLeft * 2.0f;
			m_DryBuffer[i * 2 + 1] += s * nRight * 2.0f;
		}

		// Uvolněný hlas v tichu (nebo model, který přestal znít) se uvolní
		if (!Voice.bGate && nPeak < SilenceThreshold)
		{
			Voice.nSilentFrames += nFrames;
			if (Voice.nSilentFrames >= VoiceIdleSeconds * m_nSampleRate)
				Voice.nNote = -1;
		}
		else
			Voice.nSilentFrames = 0;
	}

	// Dozvuk běží, dokud hraje hlas, a ještě ReverbTailSeconds potom
	if (bActive)
		m_nReverbTail = 0;
	else if (m_nReverbTail < ReverbTailSeconds * m_nSampleRate)
		m_nReverbTail += nFrames;

	const bool bReverb = m_nReverbTail < ReverbTailSeconds * m_nSampleRate;
	if (bReverb)
	{
		float* Inputs[1] = {m_MixBuffer};
		float* Outputs[2] = {m_ReverbOut[0], m_ReverbOut[1]};
		m_pReverb->compute(static_cast<int>(nFrames), Inputs, Outputs);
		m_bReverbClear = false;
	}
	else if (!m_bReverbClear)
	{
		m_pReverb->instanceClear();
		m_bReverbClear = true;
	}

	const float nWet = bReverb ? m_nReverbSend * 1.5f : 0.0f;
	const float nDry = 1.0f - m_nReverbSend * 0.4f;
	for (unsigned i = 0; i < nFrames; ++i)
	{
		pOut[i * 2] = (m_DryBuffer[i * 2] * nDry + m_ReverbOut[0][i] * nWet) * nLevel;
		pOut[i * 2 + 1] = (m_DryBuffer[i * 2 + 1] * nDry + m_ReverbOut[1][i] * nWet) * nLevel;
	}
}
