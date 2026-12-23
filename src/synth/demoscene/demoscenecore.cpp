//
// demoscenecore.cpp
//
// ACRSynth: jádro enginu Demoscene (viz include/synth/demoscene/demoscenecore.h).
//
// WaveSabre (src/synth/demoscene/wavesabre, MIT) a Tunefish 4
// (src/synth/demoscene/tunefish, GPL-3.0-or-later) jsou převzaté bez VST / JUCE
// / GUI; úpravy převzatého kódu jsou označené "ACRSynth:".
//
// This file is part of ACRSynth (mt32-pi fork), GPLv3+.
//

#include "synth/demoscene/demoscenecore.h"

#include <cmath>
#include <cstring>
#include <new>

#if defined(__SSE__) || defined(__x86_64__)
#include <xmmintrin.h>
#endif

// Převzaté hlavičky: statické tabulky a nepoužité funkce bez varování
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-variable"
#pragma GCC diagnostic ignored "-Wunused-function"
#pragma GCC diagnostic ignored "-Wunused-parameter"
#pragma GCC diagnostic ignored "-Wmisleading-indentation"
#include "wavesabre/WaveSabreCore/Helpers.h"
#include "wavesabre/WaveSabreCore/Falcon.h"
#include "wavesabre/WaveSabreCore/Slaughter.h"
#include "wavesabre/WaveSabreCore/Scissor.h"
#include "wavesabre/WaveSabreCore/Leveller.h"
#include "wavesabre/WaveSabreCore/Crusher.h"
#include "wavesabre/WaveSabreCore/Echo.h"
#include "wavesabre/WaveSabreCore/Smasher.h"
#include "wavesabre/WaveSabreCore/Chamber.h"
#include "wavesabre/WaveSabreCore/Twister.h"
#include "wavesabre/WaveSabreCore/Cathedral.h"

#include "tunefish/runtime/system.hpp"
#include "tunefish/synth/tf4.hpp"
#pragma GCC diagnostic pop

namespace
{
	#include "demoscenepresets.inc"
	#include "demoscenegain.inc"

	bool g_bPresetGain = true;

	constexpr unsigned FalconCount = sizeof(FalconPatches) / sizeof(FalconPatches[0]);
	constexpr unsigned SlaughterCount = sizeof(SlaughterPatches) / sizeof(SlaughterPatches[0]);
	constexpr unsigned TunefishCount = sizeof(TunefishNames) / sizeof(TunefishNames[0]);
	static_assert(sizeof(TunefishParams) / sizeof(TunefishParams[0]) == TunefishCount, "Tunefish presets");
	static_assert(sizeof(TunefishParams[0]) / sizeof(TunefishParams[0][0]) == TF_PARAM_COUNT, "Tunefish parameter count");

	constexpr unsigned BlockFrames = 256;	// = TF_BUFFERSIZE (Tunefish zpracovává pevné bloky)

	// Výchozí strop hlasů (unisono se počítá zvlášť: hlas WaveSabre = 1 unisono hlas)
	constexpr unsigned DefaultVoiceLimit[CDemosceneCore::VariantCount] = {8, 8, 8};


	// Parametry knobů K1-K8 (CC 102-109) podle varianty
	struct TKnob
	{
		int nParam;
		const char* pName;
	};

	using FP = WaveSabreCore::Falcon::ParamIndices;
	using SP = WaveSabreCore::Slaughter::ParamIndices;

	const TKnob Knobs[CDemosceneCore::VariantCount][CDemosceneCore::KnobCount] = {
		{{static_cast<int>(FP::Osc1FeedForward), "FM amount"},
		 {static_cast<int>(FP::Osc1RatioCoarse), "Mod ratio"},
		 {static_cast<int>(FP::Osc1Feedback), "Mod feedback"},
		 {static_cast<int>(FP::Osc2Feedback), "Car feedback"},
		 {static_cast<int>(FP::Osc1Decay), "Mod decay"},
		 {static_cast<int>(FP::Osc2Attack), "Attack"},
		 {static_cast<int>(FP::Osc2Release), "Release"},
		 {static_cast<int>(FP::VoicesDetune), "Unison detune"}},
		{{static_cast<int>(SP::FilterFreq), "Cutoff"},
		 {static_cast<int>(SP::FilterResonance), "Resonance"},
		 {static_cast<int>(SP::FilterModAmt), "Filter env"},
		 {static_cast<int>(SP::ModDecay), "Filter decay"},
		 {static_cast<int>(SP::Osc1Waveform), "Osc1 wave"},
		 {static_cast<int>(SP::Osc2Volume), "Osc2 level"},
		 {static_cast<int>(SP::AmpAttack), "Attack"},
		 {static_cast<int>(SP::AmpRelease), "Release"}},
		{{TF_LP_FILTER_CUTOFF, "LP cutoff"},
		 {TF_LP_FILTER_RESONANCE, "LP resonance"},
		 {TF_GEN_BANDWIDTH, "Bandwidth"},
		 {TF_GEN_NUMHARMONICS, "Harmonics"},
		 {TF_GEN_DAMP, "Damp"},
		 {TF_GEN_DRIVE, "Drive"},
		 {TF_ADSR1_ATTACK, "Env1 attack"},
		 {TF_ADSR1_RELEASE, "Env1 release"}},
	};

	const char* const VariantNames[CDemosceneCore::VariantCount] = {"Falcon", "Slaughter", "Tunefish 4"};
}

// Společné rozhraní syntezátorů (jeden "stroj" = syntezátor s jedním patchem)
class CDemosceneEngine
{
public:
	CDemosceneEngine(unsigned nVariant, unsigned nPreset) : m_nVariant(nVariant), m_nPreset(nPreset) {}
	virtual ~CDemosceneEngine() = default;

	virtual bool IsValid() const = 0;
	virtual void Activate() {}
	virtual void NoteOn(unsigned nNote, unsigned nVelocity) = 0;
	virtual void NoteOff(unsigned nNote) = 0;
	virtual void AllNotesOff() = 0;
	virtual void Panic() = 0;
	virtual void SetParam(int nParam, float nValue) = 0;
	virtual void SetRate(float nValue) = 0;
	virtual void SetGlide(float nValue) = 0;
	virtual void SetPitchBend(float nBend, unsigned nRange) = 0;	// nBend -1..1
	virtual void SetModWheel(float nValue) = 0;
	// Přepisuje pL / pR (nFrames <= BlockFrames)
	virtual void Render(float* pL, float* pR, unsigned nFrames) = 0;
	virtual unsigned GetActiveVoices() const = 0;

	unsigned m_nVariant;
	unsigned m_nPreset;
};

namespace
{
	// ------------------------------------------------------------------------
	// WaveSabre: Falcon / Slaughter + řetězec efektů
	// ------------------------------------------------------------------------
	class CWaveSabreEngine : public CDemosceneEngine
	{
	public:
		CWaveSabreEngine(unsigned nVariant, unsigned nPreset, unsigned nVoiceLimit)
			: CDemosceneEngine(nVariant, nPreset),
			  m_pSynth(nullptr),
			  m_nFx(0),
			  m_nTempo(120),
			  m_nVibratoParam(0),
			  m_nVibratoAmount(0.0f)
		{
			const TDemoscenePatch& Patch = nVariant == CDemosceneCore::Falcon ? FalconPatches[nPreset] : SlaughterPatches[nPreset];
			if (nVariant == CDemosceneCore::Falcon)
			{
				m_pSynth = new (std::nothrow) WaveSabreCore::Falcon();
				m_nVibratoParam = static_cast<int>(FP::VibratoAmount);
				m_nRateParam = static_cast<int>(FP::VibratoFreq);
				m_nGlideParam = static_cast<int>(FP::SlideTime);
			}
			else
			{
				m_pSynth = new (std::nothrow) WaveSabreCore::Slaughter();
				m_nVibratoParam = static_cast<int>(SP::VibratoAmount);
				m_nRateParam = static_cast<int>(SP::VibratoFreq);
				m_nGlideParam = static_cast<int>(SP::SlideTime);
			}
			if (!m_pSynth)
				return;

			// Jako Device::SetChunk: parametry v pořadí ParamIndices
			for (unsigned i = 0; i < Patch.nParams; ++i)
				m_pSynth->SetParam(static_cast<int>(i), Patch.pParams[i]);
			m_pSynth->VoiceLimit = static_cast<int>(nVoiceLimit);
			m_nVibratoAmount = m_pSynth->VibratoAmount;
			m_nTempo = Patch.nTempo;

			for (unsigned i = 0; i < Patch.nFx && m_nFx < MaxFx; ++i)
			{
				WaveSabreCore::Device* pFx = CreateFx(Patch.pFx[i].Type);
				if (!pFx)
					continue;
				for (unsigned j = 0; j < Patch.pFx[i].nParams; ++j)
					pFx->SetParam(static_cast<int>(j), Patch.pFx[i].pParams[j]);
				m_pFx[m_nFx++] = pFx;
			}
		}

		~CWaveSabreEngine() override
		{
			for (unsigned i = 0; i < m_nFx; ++i)
				delete m_pFx[i];
			delete m_pSynth;
		}

		bool IsValid() const override { return m_pSynth != nullptr; }

		// Tempo projektu (Echo z něj počítá zpoždění) je globální stav WaveSabre
		void Activate() override { WaveSabreCore::Helpers::CurrentTempo = static_cast<int>(m_nTempo); }

		void NoteOn(unsigned nNote, unsigned nVelocity) override { m_pSynth->NoteOn(static_cast<int>(nNote), static_cast<int>(nVelocity), 0); }
		void NoteOff(unsigned nNote) override { m_pSynth->NoteOff(static_cast<int>(nNote), 0); }
		void AllNotesOff() override { m_pSynth->AllNotesOff(); }
		void Panic() override
		{
			m_pSynth->AllNotesOff();
			// Okamžité ticho (AllNotesOff jen spustí release)
			m_pSynth->SetVoiceMode(m_pSynth->GetVoiceMode() == WaveSabreCore::VoiceMode::Polyphonic
			                       ? WaveSabreCore::VoiceMode::MonoLegatoTrill : WaveSabreCore::VoiceMode::Polyphonic);
			m_pSynth->SetVoiceMode(m_pSynth->GetVoiceMode() == WaveSabreCore::VoiceMode::Polyphonic
			                       ? WaveSabreCore::VoiceMode::MonoLegatoTrill : WaveSabreCore::VoiceMode::Polyphonic);
		}
		void SetParam(int nParam, float nValue) override { m_pSynth->SetParam(nParam, nValue); }
		void SetRate(float nValue) override { m_pSynth->SetParam(m_nRateParam, nValue); }
		void SetGlide(float nValue) override { m_pSynth->SetParam(m_nGlideParam, nValue); }
		void SetPitchBend(float nBend, unsigned nRange) override { m_pSynth->PitchBend = nBend * static_cast<float>(nRange); }
		void SetModWheel(float nValue) override
		{
			// Kolečko modulace přidává vibrato (až půl tónu) k vibratu patche
			m_pSynth->SetParam(m_nVibratoParam, m_nVibratoAmount + nValue * 0.5f);
		}

		void Render(float* pL, float* pR, unsigned nFrames) override
		{
			float* Out[2] = {pL, pR};
			m_pSynth->Run(0.0, nullptr, Out, static_cast<int>(nFrames));

			// Efekty: ping-pong mezi výstupem a pomocným bufferem (in-place není zaručeno)
			float* pIn[4] = {pL, pR, pL, pR};	// Smasher: kanály 2-3 = sidechain (vypnutý)
			float* pTmp[2] = {m_TmpL, m_TmpR};
			bool bInTmp = false;
			for (unsigned i = 0; i < m_nFx; ++i)
			{
				float** pSrc = bInTmp ? pTmp : pIn;
				float* pDstBuf[2] = {bInTmp ? pL : m_TmpL, bInTmp ? pR : m_TmpR};
				float* pSrc4[4] = {pSrc[0], pSrc[1], pSrc[0], pSrc[1]};
				m_pFx[i]->Run(0.0, pSrc4, pDstBuf, static_cast<int>(nFrames));
				bInTmp = !bInTmp;
			}
			if (bInTmp)
			{
				memcpy(pL, m_TmpL, nFrames * sizeof(float));
				memcpy(pR, m_TmpR, nFrames * sizeof(float));
			}
		}

		unsigned GetActiveVoices() const override { return static_cast<unsigned>(m_pSynth->GetActiveVoiceCount()); }

	private:
		static constexpr unsigned MaxFx = 4;

		static WaveSabreCore::Device* CreateFx(TDemosceneFxType Type)
		{
			switch (Type)
			{
			case TDemosceneFxType::Scissor:   return new (std::nothrow) WaveSabreCore::Scissor();
			case TDemosceneFxType::Leveller:  return new (std::nothrow) WaveSabreCore::Leveller();
			case TDemosceneFxType::Crusher:   return new (std::nothrow) WaveSabreCore::Crusher();
			case TDemosceneFxType::Echo:      return new (std::nothrow) WaveSabreCore::Echo();
			case TDemosceneFxType::Smasher:   return new (std::nothrow) WaveSabreCore::Smasher();
			case TDemosceneFxType::Chamber:   return new (std::nothrow) WaveSabreCore::Chamber();
			case TDemosceneFxType::Twister:   return new (std::nothrow) WaveSabreCore::Twister();
			case TDemosceneFxType::Cathedral: return new (std::nothrow) WaveSabreCore::Cathedral();
			}
			return nullptr;
		}

		WaveSabreCore::SynthDevice* m_pSynth;
		WaveSabreCore::Device* m_pFx[MaxFx];
		unsigned m_nFx;
		unsigned m_nTempo;
		int m_nVibratoParam;
		int m_nRateParam;
		int m_nGlideParam;
		float m_nVibratoAmount;
		float m_TmpL[BlockFrames];
		float m_TmpR[BlockFrames];
	};

	// ------------------------------------------------------------------------
	// Tunefish 4
	// ------------------------------------------------------------------------
	class CTunefishEngine : public CDemosceneEngine
	{
	public:
		CTunefishEngine(unsigned nPreset, unsigned nVoiceLimit, eTfSynth* pSynth)
			: CDemosceneEngine(CDemosceneCore::Tunefish, nPreset),
			  m_pSynth(pSynth),
			  m_pInstr(new (std::nothrow) eTfInstrument()),
			  m_nAvailable(0)
		{
			if (!m_pInstr)
				return;
			eTfInstrumentInit(*m_pInstr);
			for (unsigned i = 0; i < TF_PARAM_COUNT; ++i)
				m_pInstr->params[i] = TunefishParams[nPreset][i];

			// Strop polyfonie (parametr GenPoly: 1 + p * 15 hlasů)
			const float nMaxPoly = static_cast<float>(nVoiceLimit < 1 ? 1 : nVoiceLimit - 1) / (TF_MAXVOICES - 1);
			if (m_pInstr->params[TF_GEN_POLYPHONY] > nMaxPoly)
				m_pInstr->params[TF_GEN_POLYPHONY] = nMaxPoly;

			// Efekty se alokují při prvním zpracování: tady (mimo audio zámek)
			// jeden tichý blok, aby se nealokovalo v audio vlákně
			float* Out[2] = {m_Block[0], m_Block[1]};
			memset(m_Block, 0, sizeof(m_Block));
			m_pInstr->effectsInactiveTime = 0.0f;
			eTfInstrumentProcess(*m_pSynth, *m_pInstr, Out, BlockFrames);
		}

		~CTunefishEngine() override
		{
			if (m_pInstr)
			{
				eTfInstrumentFree(*m_pInstr);
				delete m_pInstr;
			}
		}

		bool IsValid() const override { return m_pInstr != nullptr; }

		void NoteOn(unsigned nNote, unsigned nVelocity) override { eTfInstrumentNoteOn(*m_pInstr, static_cast<eS32>(nNote), static_cast<eS32>(nVelocity)); }
		void NoteOff(unsigned nNote) override { eTfInstrumentNoteOff(*m_pInstr, static_cast<eS32>(nNote)); }
		void AllNotesOff() override { eTfInstrumentAllNotesOff(*m_pInstr); }
		void Panic() override
		{
			for (eU32 i = 0; i < TF_MAXVOICES; ++i)
				eTfVoicePanic(m_pInstr->voice[i]);
			m_nAvailable = 0;
		}
		void SetParam(int nParam, float nValue) override { m_pInstr->params[nParam] = nValue; }
		void SetRate(float nValue) override { m_pInstr->params[TF_LFO1_RATE] = nValue; }
		void SetGlide(float nValue) override { m_pInstr->params[TF_GEN_GLIDE] = nValue; }
		void SetPitchBend(float nBend, unsigned nRange) override
		{
			// Rozsah kolečka je parametr patche (PWup / PWdw); nRange se tu nepoužívá
			(void)nRange;
			eTfInstrumentPitchBend(*m_pInstr, nBend, 0.0f);
		}
		void SetModWheel(float nValue) override { eTfInstrumentModWheel(*m_pInstr, nValue); }

		void Render(float* pL, float* pR, unsigned nFrames) override
		{
			unsigned nDone = 0;
			while (nDone < nFrames)
			{
				if (!m_nAvailable)
				{
					memset(m_Block, 0, sizeof(m_Block));
					float* Out[2] = {m_Block[0], m_Block[1]};
					eTfInstrumentProcess(*m_pSynth, *m_pInstr, Out, BlockFrames);
					m_nAvailable = BlockFrames;
				}
				const unsigned nPos = BlockFrames - m_nAvailable;
				unsigned nCount = nFrames - nDone;
				if (nCount > m_nAvailable)
					nCount = m_nAvailable;
				memcpy(pL + nDone, m_Block[0] + nPos, nCount * sizeof(float));
				memcpy(pR + nDone, m_Block[1] + nPos, nCount * sizeof(float));
				m_nAvailable -= nCount;
				nDone += nCount;
			}
		}

		unsigned GetActiveVoices() const override { return eTfInstrumentGetPolyphony(*m_pInstr); }

	private:
		eTfSynth* m_pSynth;
		eTfInstrument* m_pInstr;
		unsigned m_nAvailable;
		float m_Block[2][BlockFrames];
	};

	// Společné tabulky Tunefish (šum, sinus, frekvence) – jedna instance
	eTfSynth* g_pTunefishSynth = nullptr;

	// Denormální čísla jako nula po dobu renderu (doznívání dozvuků a zpoždění
	// jinak na x86 zpomalí výpočet mnohonásobně). Originály to dělají také:
	// Tunefish eSimdSetArithmeticFlags(FTZ), WaveSabre MxcsrFlagGuard. Původní
	// režim FPU se obnoví (ostatní kód hostitele zůstane beze změny).
	class CFlushDenormals
	{
	public:
#if defined(__aarch64__)
		CFlushDenormals()
		{
			__asm__ volatile("mrs %0, fpcr" : "=r"(m_nOld));
			const uint64_t nNew = m_nOld | (UINT64_C(1) << 24);	// FPCR.FZ
			__asm__ volatile("msr fpcr, %0" : : "r"(nNew));
		}
		~CFlushDenormals() { __asm__ volatile("msr fpcr, %0" : : "r"(m_nOld)); }
	private:
		uint64_t m_nOld;
#elif defined(__SSE__) || defined(__x86_64__)
		CFlushDenormals() : m_nOld(_mm_getcsr()) { _mm_setcsr(m_nOld | 0x8040); }	// FTZ | DAZ
		~CFlushDenormals() { _mm_setcsr(m_nOld); }
	private:
		unsigned m_nOld;
#endif
	};
}

CDemosceneCore::CDemosceneCore(unsigned nSampleRate)
	: m_nSampleRate(nSampleRate),
	  m_nChannel(0),
	  m_nVoiceLimit(0),
	  m_pEngine(nullptr),
	  m_nBank(0),
	  m_nVolume(1.0f),
	  m_nExpression(1.0f),
	  m_nModWheel(0.0f),
	  m_nPitchBend(0),
	  m_nBendRange(2),
	  m_bSustain(false),
	  m_Held{},
	  m_Sustained{},
	  m_nGainSmooth(1.0f),
	  m_bSnapGain(true)
{
	WaveSabreCore::Helpers::Init();
	WaveSabreCore::Helpers::CurrentSampleRate = static_cast<double>(nSampleRate);

	if (!g_pTunefishSynth)
	{
		g_pTunefishSynth = new (std::nothrow) eTfSynth();
		if (!g_pTunefishSynth)
			return;
		eTfSynthInit(*g_pTunefishSynth);
	}
	g_pTunefishSynth->sampleRate = nSampleRate;

	Select(Falcon, 0);
}

CDemosceneCore::~CDemosceneCore()
{
	Free(m_pEngine);
}

const char* CDemosceneCore::GetVariantName(unsigned nVariant)
{
	return nVariant < VariantCount ? VariantNames[nVariant] : "";
}

unsigned CDemosceneCore::GetPresetCount(unsigned nVariant)
{
	switch (nVariant)
	{
	case Falcon:    return FalconCount;
	case Slaughter: return SlaughterCount;
	case Tunefish:  return TunefishCount;
	default:        return 0;
	}
}

const char* CDemosceneCore::GetPresetName(unsigned nVariant, unsigned nPreset)
{
	if (nPreset >= GetPresetCount(nVariant))
		return "";
	switch (nVariant)
	{
	case Falcon:    return FalconPatches[nPreset].pName;
	case Slaughter: return SlaughterPatches[nPreset].pName;
	default:        return TunefishNames[nPreset];
	}
}

const char* CDemosceneCore::GetKnobName(unsigned nVariant, unsigned nKnob)
{
	return nVariant < VariantCount && nKnob < KnobCount ? Knobs[nVariant][nKnob].pName : "";
}

unsigned CDemosceneCore::GetVoiceLimit(unsigned nVariant) const
{
	if (m_nVoiceLimit)
		return m_nVoiceLimit;
	return nVariant < VariantCount ? DefaultVoiceLimit[nVariant] : 16;
}

CDemosceneEngine* CDemosceneCore::Prepare(unsigned nVariant, unsigned nPreset) const
{
	if (nVariant >= VariantCount || nPreset >= GetPresetCount(nVariant))
		return nullptr;

	CDemosceneEngine* pEngine = nullptr;
	if (nVariant == Tunefish)
	{
		if (g_pTunefishSynth)
			pEngine = new (std::nothrow) CTunefishEngine(nPreset, GetVoiceLimit(nVariant), g_pTunefishSynth);
	}
	else
		pEngine = new (std::nothrow) CWaveSabreEngine(nVariant, nPreset, GetVoiceLimit(nVariant));

	if (pEngine && !pEngine->IsValid())
	{
		delete pEngine;
		pEngine = nullptr;
	}
	return pEngine;
}

CDemosceneEngine* CDemosceneCore::Install(CDemosceneEngine* pEngine)
{
	if (!pEngine)
		return nullptr;
	CDemosceneEngine* pOld = m_pEngine;
	m_pEngine = pEngine;
	m_pEngine->Activate();
	m_bSnapGain = true;	// zisk nového presetu hned (ne vyhlazeně ze zisku starého)

	// Stav ovladačů přenést na nový patch
	ApplyPitchBend();
	ApplyModWheel();
	m_bSustain = false;
	memset(m_Held, 0, sizeof(m_Held));
	memset(m_Sustained, 0, sizeof(m_Sustained));
	return pOld;
}

void CDemosceneCore::Free(CDemosceneEngine* pEngine)
{
	delete pEngine;
}

bool CDemosceneCore::Select(unsigned nVariant, unsigned nPreset)
{
	CDemosceneEngine* pEngine = Prepare(nVariant, nPreset);
	if (!pEngine)
		return false;
	Free(Install(pEngine));
	return true;
}

unsigned CDemosceneCore::GetVariant() const
{
	return m_pEngine ? m_pEngine->m_nVariant : 0;
}

unsigned CDemosceneCore::GetPreset() const
{
	return m_pEngine ? m_pEngine->m_nPreset : 0;
}

CDemosceneCore::TRequest CDemosceneCore::ShortMessage(uint32_t nMessage)
{
	TRequest Request;
	const unsigned nStatus = nMessage & 0xFF;
	const unsigned nData1 = (nMessage >> 8) & 0x7F;
	const unsigned nData2 = (nMessage >> 16) & 0x7F;

	if (nStatus < 0x80 || nStatus >= 0xF0)
		return Request;
	if (m_nChannel && (nStatus & 0x0F) != m_nChannel - 1)
		return Request;
	if (!m_pEngine)
		return Request;

	switch (nStatus & 0xF0)
	{
	case 0x90:
		if (nData2)
			NoteOn(nData1, nData2);
		else
			NoteOff(nData1);	// velocity 0 = note off
		break;

	case 0x80:
		NoteOff(nData1);
		break;

	case 0xB0:
		switch (nData1)
		{
		case 0:		// bank select MSB = syntezátor (0 Falcon, 1 Slaughter, 2 Tunefish)
			m_nBank = nData2 < VariantCount ? nData2 : VariantCount - 1;
			break;
		case 1:
			m_nModWheel = nData2 / 127.0f;
			ApplyModWheel();
			break;
		case GlideCC:
			m_pEngine->SetGlide(nData2 / 127.0f);
			break;
		case 7:
			m_nVolume = nData2 / 127.0f;
			break;
		case 11:
			m_nExpression = nData2 / 127.0f;
			break;
		case 64:
			m_bSustain = nData2 >= 64;
			if (!m_bSustain)
			{
				for (unsigned i = 0; i < 128; ++i)
				{
					if (m_Sustained[i] && !m_Held[i])
						m_pEngine->NoteOff(i);
					m_Sustained[i] = false;
				}
			}
			break;
		case RateCC:
			m_pEngine->SetRate(nData2 / 127.0f);
			break;
		case 120:	// all sound off
			AllSoundOff();
			break;
		case 121:
			ResetControllers();
			break;
		case 123:	// all notes off
			m_pEngine->AllNotesOff();
			memset(m_Held, 0, sizeof(m_Held));
			memset(m_Sustained, 0, sizeof(m_Sustained));
			break;
		default:
			if (nData1 >= FirstKnobCC && nData1 < FirstKnobCC + KnobCount)
				ApplyKnob(nData1 - FirstKnobCC, nData2);
			break;
		}
		break;

	case 0xC0:
		// Program change = patch zvoleného syntezátoru (bank select = syntezátor)
		Request.bSelect = true;
		Request.nVariant = m_nBank;
		Request.nPreset = nData1 % GetPresetCount(m_nBank);
		break;

	case 0xE0:
		m_nPitchBend = static_cast<int>((nData2 << 7) | nData1) - 8192;
		ApplyPitchBend();
		break;

	default:
		break;
	}
	return Request;
}

void CDemosceneCore::NoteOn(unsigned nNote, unsigned nVelocity)
{
	if (m_Held[nNote] || m_Sustained[nNote])
		m_pEngine->NoteOff(nNote);
	m_Held[nNote] = true;
	m_Sustained[nNote] = false;
	m_pEngine->NoteOn(nNote, nVelocity);
}

void CDemosceneCore::NoteOff(unsigned nNote)
{
	m_Held[nNote] = false;
	if (m_bSustain)
	{
		m_Sustained[nNote] = true;
		return;
	}
	m_pEngine->NoteOff(nNote);
}

void CDemosceneCore::ApplyKnob(unsigned nKnob, unsigned nValue)
{
	const unsigned nVariant = m_pEngine->m_nVariant;
	m_pEngine->SetParam(Knobs[nVariant][nKnob].nParam, nValue / 127.0f);
}

void CDemosceneCore::ApplyPitchBend()
{
	if (m_pEngine)
		m_pEngine->SetPitchBend(m_nPitchBend / 8192.0f, m_nBendRange);
}

void CDemosceneCore::ApplyModWheel()
{
	if (m_pEngine)
		m_pEngine->SetModWheel(m_nModWheel);
}

void CDemosceneCore::AllSoundOff()
{
	if (m_pEngine)
		m_pEngine->Panic();
	memset(m_Held, 0, sizeof(m_Held));
	memset(m_Sustained, 0, sizeof(m_Sustained));
	m_bSustain = false;
}

void CDemosceneCore::ResetControllers()
{
	m_nVolume = 1.0f;
	m_nExpression = 1.0f;
	m_nModWheel = 0.0f;
	m_nPitchBend = 0;
	ApplyModWheel();
	ApplyPitchBend();
	if (m_bSustain)
	{
		m_bSustain = false;
		for (unsigned i = 0; i < 128; ++i)
		{
			if (m_Sustained[i] && !m_Held[i] && m_pEngine)
				m_pEngine->NoteOff(i);
			m_Sustained[i] = false;
		}
	}
}

void CDemosceneCore::Render(float* pOut, size_t nFrames)
{
	CFlushDenormals FlushDenormals;
	float L[BlockFrames], R[BlockFrames];
	const float nTarget = m_pEngine ? m_nVolume * m_nExpression * GetPresetGain(m_pEngine->m_nVariant, m_pEngine->m_nPreset) : 0.0f;

	if (m_bSnapGain)
	{
		m_nGainSmooth = nTarget;
		m_bSnapGain = false;
	}

	size_t nDone = 0;
	while (nDone < nFrames)
	{
		const unsigned nCount = static_cast<unsigned>(nFrames - nDone < BlockFrames ? nFrames - nDone : BlockFrames);
		if (m_pEngine)
			m_pEngine->Render(L, R, nCount);
		else
		{
			memset(L, 0, nCount * sizeof(float));
			memset(R, 0, nCount * sizeof(float));
		}

		// Hlasitost (CC 7 x CC 11) s krátkým vyhlazením proti lupnutí
		float* pDst = pOut + nDone * 2;
		for (unsigned i = 0; i < nCount; ++i)
		{
			m_nGainSmooth += (nTarget - m_nGainSmooth) * 0.002f;
			float nL = L[i] * m_nGainSmooth;
			float nR = R[i] * m_nGainSmooth;
			// Ochrana výstupu před NaN / Inf převzatého DSP
			if (!std::isfinite(nL)) nL = 0.0f;
			if (!std::isfinite(nR)) nR = 0.0f;
			pDst[i * 2] = nL;
			pDst[i * 2 + 1] = nR;
		}
		nDone += nCount;
	}
}

void CDemosceneCore::EnablePresetGain(bool bEnable)
{
	g_bPresetGain = bEnable;
}

unsigned CDemosceneCore::GetPresetGainCount(unsigned nVariant)
{
	switch (nVariant)
	{
	case Falcon:    return sizeof(FalconGain) / sizeof(FalconGain[0]);
	case Slaughter: return sizeof(SlaughterGain) / sizeof(SlaughterGain[0]);
	case Tunefish:  return sizeof(TunefishGain) / sizeof(TunefishGain[0]);
	default:        return 0;
	}
}

float CDemosceneCore::GetPresetGain(unsigned nVariant, unsigned nPreset)
{
	// Po přegenerování presetů bez nové kalibrace platí zisk 1
	if (!g_bPresetGain || nPreset >= GetPresetGainCount(nVariant))
		return 1.0f;
	switch (nVariant)
	{
	case Falcon:    return FalconGain[nPreset];
	case Slaughter: return SlaughterGain[nPreset];
	default:        return TunefishGain[nPreset];
	}
}

unsigned CDemosceneCore::GetActiveVoices() const
{
	return m_pEngine ? m_pEngine->GetActiveVoices() : 0;
}
