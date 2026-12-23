//
// physicalcore.cpp
//
// ACRSynth: physical modelling engine (Mutable Instruments Elements + Rings,
// with Warps and Tides as further modules).
// See physicalcore.h.
//
// This file is part of ACRSynth (mt32-pi fork), GPLv3+.
//

#include "synth/physical/physicalcore.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <new>

#if !defined(__aarch64__) && (defined(__SSE__) || defined(__x86_64__))
#include <xmmintrin.h>
#endif

#include "elements/dsp/dsp.h"
#include "elements/dsp/fx/reverb.h"
#include "elements/dsp/patch.h"
#include "elements/dsp/voice.h"
#include "elements/resources.h"
#include "stmlib/dsp/dsp.h"
#include "synth/physical/ringspart.h"
#include "synth/physical/tidesvoice.h"
#include "synth/physical/warpsvoice.h"

namespace
{
	constexpr uint8_t NoNote = 255;

	// Elements uses a 32768 x 16 bit reverb delay memory (Rings: see CRingsPart)
	constexpr size_t ReverbBufferWords = 32768;

	static_assert(elements::kMaxBlockSize == 16, "CPhysicalCore::ElementsBlockFrames must match elements::kMaxBlockSize");
	static_assert(CRingsPart::BlockFrames == 24, "CPhysicalCore::RingsBlockFrames must match CRingsPart::BlockFrames");

	// A released Elements voice is free again after this many quiet blocks (16 frames
	// at 32 kHz): 0.1 s below -80 dB
	constexpr unsigned SilentBlocksToFree = 200;
	constexpr float VoiceSilenceThreshold = 1.0e-4f;
	constexpr float OutputSilenceThreshold = 1.0f / 32768.0f;
	constexpr unsigned RingsSilentBlocksIdle = 2000; // 1 s at 48 kHz / 24

	// Several Elements voices are summed before the module's soft clipper
	constexpr float ElementsVoiceGain = 0.6f;
	// The reverb adds to the clipped dry signal (blown tube peaks ~1.8 without this)
	constexpr float ElementsOutputGain = 0.55f;

	constexpr float VibratoRate = 5.5f;      // Hz
	constexpr float MaxVibratoDepth = 0.5f;  // semitones at full mod wheel

	enum class TExciter
	{
		Bow,
		Blow,
		Strike,
	};

	struct TElementsPreset
	{
		const char* Name;
		elements::ResonatorModel Resonator;
		float EnvelopeShape; // 0 = percussive ... 1 = sustained (gate)
		float Bow;
		float Blow; // > 0.67 adds the tube (brass / reed)
		float BlowMeta;
		float Strike;
		float StrikeMeta; // sample player ... mallet ... plectrum ... particles
		float Geometry, Brightness, Damping, Position, Timbre, Space;
		float Gain; // level matching between the presets
	};

	struct TRingsPreset
	{
		const char* Name;
		CRingsPart::TModel Model;
		float Structure, Brightness, Damping, Position;
	};

	const TElementsPreset ElementsPresets[CPhysicalCore::FirstRingsModel] = {
		// Name          Resonator                              Env   Bow   Blow  BMeta Strk  SMeta Geom  Brgt  Damp  Pos   Timb  Space Gain
		{"Bowed Str",    elements::RESONATOR_MODEL_MODAL,       0.85f, 0.9f, 0.0f, 0.5f, 0.0f, 0.5f, 0.20f, 0.55f, 0.55f, 0.30f, 0.50f, 0.70f, 3.0f},
		{"Flute",        elements::RESONATOR_MODEL_MODAL,       0.80f, 0.0f, 0.6f, 0.5f, 0.0f, 0.5f, 0.30f, 0.45f, 0.65f, 0.20f, 0.35f, 0.70f, 1.2f},
		{"Reed Brass",   elements::RESONATOR_MODEL_MODAL,       0.80f, 0.0f, 0.9f, 0.4f, 0.0f, 0.5f, 0.25f, 0.55f, 0.70f, 0.25f, 0.60f, 0.65f, 0.8f},
		{"Mallet",       elements::RESONATOR_MODEL_MODAL,       0.00f, 0.0f, 0.0f, 0.5f, 0.7f, 0.5f, 0.35f, 0.55f, 0.45f, 0.20f, 0.45f, 0.65f, 1.0f},
		{"Plucked Str",  elements::RESONATOR_MODEL_STRING,      0.00f, 0.0f, 0.0f, 0.5f, 0.6f, 0.7f, 0.20f, 0.60f, 0.40f, 0.25f, 0.55f, 0.65f, 1.2f},
		{"Bell",         elements::RESONATOR_MODEL_MODAL,       0.00f, 0.0f, 0.0f, 0.5f, 0.7f, 0.5f, 0.80f, 0.70f, 0.20f, 0.30f, 0.60f, 0.75f, 2.5f},
	};

	const TRingsPreset RingsPresets[CPhysicalCore::Models - CPhysicalCore::FirstRingsModel] = {
		// Name          Model                                               Struct Brgt  Damp  Pos
		{"Modal Res",    CRingsPart::Modal,                      0.25f, 0.50f, 0.55f, 0.30f},
		{"Sympath Str",  CRingsPart::SympatheticString,          0.30f, 0.50f, 0.60f, 0.30f},
		{"Inharm Str",   CRingsPart::String,                     0.30f, 0.60f, 0.55f, 0.30f},
		{"FM Voice",     CRingsPart::FMVoice,                    0.45f, 0.50f, 0.60f, 0.40f},
		{"Sympath Chrd", CRingsPart::SympatheticStringQuantized, 0.20f, 0.50f, 0.60f, 0.30f},
		{"String Verb",  CRingsPart::StringAndReverb,            0.40f, 0.60f, 0.60f, 0.30f},
	};

	constexpr int RingsChords = 11;

	// Warps presets: carrier 0 = own saw into input 1, 1-3 = internal oscillator
	// (cross-modulation sine / triangle / saw, vocoder saw / pulse / noise).
	// Algorithm: 0 xfade, 0.125 fold, 0.25 analog ring, 0.375 digital ring, 0.5 xor,
	// 0.625 comparator, >= 0.725 vocoder.
	struct TWarpsPreset
	{
		const char* Name;
		float Algorithm, Timbre, Level1, Level2;
		int Carrier;
		CWarpsVoice::TWave Wave;
		float Semitones, Detune;
		float Attack, Decay, Sustain, Release;
		float Gain;
	};

	constexpr unsigned WarpsModels = CPhysicalCore::FirstTidesModel - CPhysicalCore::FirstWarpsModel;
	const TWarpsPreset WarpsPresets[WarpsModels] = {
		// Name          Algo    Timbre Lvl1   Lvl2   Car Modulator wave           Semi   Cents  Att     Dec   Sus   Rel   Gain
		{"Xfade Pad",    0.06f,  0.50f, 0.00f, 0.70f, 3, CWarpsVoice::WaveSaw,      7.0f,  8.0f, 0.400f, 1.0f, 0.8f, 0.9f, 2.2f},
		{"Wavefolder",   0.125f, 0.45f, 0.00f, 0.80f, 2, CWarpsVoice::WaveSine,     0.0f,  0.0f, 0.005f, 0.6f, 0.4f, 0.3f, 1.3f},
		{"Ring Bell",    0.25f,  0.30f, 0.00f, 0.80f, 1, CWarpsVoice::WaveSine,    14.0f, 31.0f, 0.002f, 1.8f, 0.0f, 1.5f, 1.0f},
		{"Diode Ring",   0.25f,  0.70f, 0.00f, 0.70f, 3, CWarpsVoice::WaveTriangle, 7.0f,  0.0f, 0.010f, 0.8f, 0.6f, 0.4f, 1.5f},
		{"Digital Ring", 0.375f, 0.50f, 0.00f, 0.80f, 1, CWarpsVoice::WaveSquare, -12.0f,  0.0f, 0.005f, 0.5f, 0.5f, 0.3f, 1.0f},
		{"XOR Grit",     0.50f,  0.60f, 0.00f, 0.80f, 3, CWarpsVoice::WaveSquare,   5.0f,  0.0f, 0.005f, 0.4f, 0.7f, 0.2f, 1.05f},
		{"Comparator",   0.625f, 0.40f, 0.00f, 0.80f, 2, CWarpsVoice::WaveSaw,     12.0f,  5.0f, 0.005f, 0.5f, 0.6f, 0.3f, 1.5f},
		{"Vocoder Saw",  0.80f,  0.50f, 0.00f, 0.80f, 1, CWarpsVoice::WaveSquare,   0.0f,  0.0f, 0.020f, 0.5f, 0.8f, 0.4f, 1.3f},
		{"Whisper",      0.95f,  0.55f, 0.00f, 0.80f, 3, CWarpsVoice::WaveSaw,      0.0f,  0.0f, 0.050f, 0.5f, 0.8f, 0.6f, 5.0f},
		{"Dual Osc",     0.03f,  0.40f, 0.70f, 0.70f, 0, CWarpsVoice::WaveSaw,      0.0f,  7.0f, 0.010f, 0.6f, 0.8f, 0.4f, 2.6f},
		{"FM Fold",      0.13f,  0.35f, 0.60f, 0.60f, 1, CWarpsVoice::WaveSine,    12.0f,  0.0f, 0.003f, 0.9f, 0.3f, 0.5f, 1.4f},
		{"Noise Ring",   0.25f,  0.50f, 0.00f, 0.60f, 1, CWarpsVoice::WaveNoise,    0.0f,  0.0f, 0.002f, 0.3f, 0.0f, 0.3f, 1.6f},
	};

	// Tides presets. Output mode: 0 gates (level = shift), 1 amplitude (shift pans
	// between outputs), 2 slope / phase (shift = phase offsets), 3 frequency (shift
	// = ratio set). Envelope: AD (one-shot), AR (gate), loop (tremolo).
	enum
	{
		OutGates,
		OutAmplitude,
		OutPhase,
		OutFrequency
	};

	struct TTidesPreset
	{
		const char* Name;
		float Shape, Slope, Smoothness, Shift;
		int OutputMode;
		CTidesVoice::TEnvelopeMode Envelope;
		float EnvelopeTime, EnvelopeSlope, EnvelopeShape;
		int Octave;
		float Width;
		float Gain;
	};

	constexpr unsigned TidesModels = CPhysicalCore::Models - CPhysicalCore::FirstTidesModel;
	const TTidesPreset TidesPresets[TidesModels] = {
		// Name          Shape  Slope  Smooth Shift  Output        Envelope                  Time   ESlope EShape Oct Width  Gain
		{"Ramp Lead",    0.30f, 0.95f, 0.50f, 1.00f, OutGates,     CTidesVoice::EnvelopeAR,   0.30f, 0.05f, 0.50f, 0, 0.30f, 0.5f},
		{"Soft Tri",     0.50f, 0.50f, 0.30f, 1.00f, OutGates,     CTidesVoice::EnvelopeAR,   0.60f, 0.20f, 0.50f, 0, 0.30f, 0.55f},
		{"Fold Pluck",   0.40f, 0.50f, 0.85f, 1.00f, OutGates,     CTidesVoice::EnvelopeAD,   0.80f, 0.02f, 0.30f, 0, 0.40f, 0.6f},
		{"Phase Chorus", 0.25f, 0.80f, 0.45f, 0.60f, OutPhase,     CTidesVoice::EnvelopeAR,   1.20f, 0.30f, 0.50f, 0, 1.00f, 0.6f},
		{"Ratio Chord",  0.20f, 0.50f, 0.40f, 0.70f, OutFrequency, CTidesVoice::EnvelopeAR,   2.00f, 0.40f, 0.50f, 0, 0.90f, 0.9f},
		{"Harm Bell",    0.10f, 0.50f, 0.60f, 0.90f, OutFrequency, CTidesVoice::EnvelopeAD,   3.00f, 0.01f, 0.20f, 0, 0.80f, 0.8f},
		{"Pan Sweep",    0.50f, 0.70f, 0.50f, 0.50f, OutAmplitude, CTidesVoice::EnvelopeAR,   0.80f, 0.30f, 0.50f, 0, 1.00f, 3.5f},
		{"Square Bass",  0.00f, 0.50f, 0.45f, 0.60f, OutGates,     CTidesVoice::EnvelopeAD,   0.60f, 0.02f, 0.40f, -1, 0.00f, 1.7f},
		{"Tremolo",      0.60f, 0.40f, 0.50f, 1.00f, OutGates,     CTidesVoice::EnvelopeLoop, 0.18f, 0.50f, 0.50f, 0, 0.40f, 0.55f},
		{"Slow Swell",   0.35f, 0.60f, 0.55f, 0.40f, OutPhase,     CTidesVoice::EnvelopeAR,   4.00f, 0.75f, 0.60f, 0, 1.00f, 0.65f},
		{"Sub Smooth",   0.00f, 0.50f, 0.15f, 1.00f, OutGates,     CTidesVoice::EnvelopeAR,   0.30f, 0.10f, 0.50f, -2, 0.00f, 1.9f},
		{"Shape Morph",  0.90f, 0.30f, 0.50f, 0.40f, OutFrequency, CTidesVoice::EnvelopeAR,   1.00f, 0.25f, 0.50f, 0, 0.70f, 0.6f},
	};

	// Several Warps / Tides voices are summed (the wrapper soft-limits the result)
	constexpr float WarpsVoiceGain = 0.5f;
	constexpr float TidesVoiceGain = 0.5f;
	constexpr float TidesDCCoefficient = 0.002f; // ~15 Hz high-pass at 48 kHz

	// CC 0..127 -> time: 1 ms ... 10 s (Warps ADSR), 2 ms ... 10 s (Tides envelope)
	inline float WarpsTime(float nNorm) { return 0.001f * powf(10000.0f, nNorm); }
	inline float TidesTime(float nNorm) { return 0.002f * powf(5000.0f, nNorm); }
	inline int Step(float nNorm, int nSteps) { return std::min(static_cast<int>(nNorm * nSteps), nSteps - 1); }

	// Voice for a note (Warps / Tides): 1. voice playing this note, 2. free voice,
	// 3. oldest released voice, 4. oldest voice
	template <class TVoice, class TState>
	int FindVoice(TVoice* const* ppVoices, TState* pStates, unsigned nVoices, uint8_t nNote)
	{
		int nIndex = -1;
		for (unsigned i = 0; i < nVoices && nIndex < 0; ++i)
			if (pStates[i].Note == nNote && ppVoices[i]->IsBusy())
				nIndex = i;
		for (unsigned i = 0; i < nVoices && nIndex < 0; ++i)
			if (!ppVoices[i]->IsBusy())
				nIndex = i;
		for (int nPass = 0; nPass < 2 && nIndex < 0; ++nPass)
		{
			uint32_t nOldest = UINT32_MAX;
			for (unsigned i = 0; i < nVoices; ++i)
			{
				if ((nPass == 1 || pStates[i].Note == NoNote) && pStates[i].Age < nOldest)
				{
					nOldest = pStates[i].Age;
					nIndex = i;
				}
			}
		}
		return nIndex;
	}

	// The decaying modal filters produce denormal numbers, which are very slow on
	// x86 (and Circle leaves FPCR.FZ off): flush them to zero on the rendering core
	inline void EnableFlushToZero()
	{
#if defined(__aarch64__)
		uint64_t nFPCR;
		asm volatile("mrs %0, fpcr" : "=r"(nFPCR));
		if (!(nFPCR & (1u << 24)))
			asm volatile("msr fpcr, %0" : : "r"(nFPCR | (1u << 24)));
#elif defined(__SSE__) || defined(__x86_64__)
		const unsigned nCSR = _mm_getcsr();
		if ((nCSR & 0x8040) != 0x8040)
			_mm_setcsr(nCSR | 0x8040); // FTZ | DAZ
#endif
	}

	inline float Hermite(float x0, float x1, float x2, float x3, float t)
	{
		const float c1 = 0.5f * (x2 - x0);
		const float c2 = x0 - 2.5f * x1 + 2.0f * x2 - 0.5f * x3;
		const float c3 = 0.5f * (x3 - x0) + 1.5f * (x1 - x2);
		return ((c3 * t + c2) * t + c1) * t + x1;
	}
}

CPhysicalCore::CPhysicalCore()
	: m_nModel(0),
	  m_Parameters{},
	  m_nPitchBend(0.0f),
	  m_nPitchBendRange(2),
	  m_nVibratoDepth(0.0f),
	  m_nVibratoPhase(0.0f),
	  m_nExciterLevel(1.0f),
	  m_nVolume(1.0f),
	  m_nExpression(1.0f),
	  m_bSustain(false),
	  m_pElementsPatch(nullptr),
	  m_pElementsReverb(nullptr),
	  m_pElementsReverbBuffer(nullptr),
	  m_ElementsVoices{},
	  m_nElementsVoices(0),
	  m_nAgeCounter(0),
	  m_ElementsIn{0},
	  m_nElementsInOffset(ElementsBlockFrames),
	  m_History{},
	  m_nResamplePhase(0.0f),
	  m_pRingsPart(nullptr),
	  m_RingsOut{0},
	  m_nRingsOffset(RingsBlockFrames),
	  m_PendingNotes{},
	  m_nPendingNotes(0),
	  m_nRingsNote(60),
	  m_nRingsSilentBlocks(RingsSilentBlocksIdle),
	  m_ModuleOut{0},
	  m_nModuleFrames(0),
	  m_nModuleOffset(0),
	  m_Warps{},
	  m_pWarpsVoices{},
	  m_WarpsNotes{},
	  m_nWarpsVoices(0),
	  m_Tides{},
	  m_pTidesVoices{},
	  m_TidesNotes{},
	  m_nTidesVoices(0),
	  m_TidesDC{0}
{
}

CPhysicalCore::~CPhysicalCore()
{
	for (TElementsVoice& Voice : m_ElementsVoices)
		delete Voice.pVoice;
	delete m_pElementsPatch;
	delete m_pElementsReverb;
	delete[] m_pElementsReverbBuffer;
	delete m_pRingsPart;
	for (CWarpsVoice* pVoice : m_pWarpsVoices)
		delete pVoice;
	for (CTidesVoice* pVoice : m_pTidesVoices)
		delete pVoice;
}

bool CPhysicalCore::Initialize(unsigned nElementsVoices, unsigned nRingsPolyphony, unsigned nWarpsVoices, unsigned nTidesVoices)
{
	m_nElementsVoices = std::max(1u, std::min(nElementsVoices, MaxElementsVoices));
	m_nWarpsVoices = std::max(1u, std::min(nWarpsVoices, unsigned{MaxWarpsVoices}));
	m_nTidesVoices = std::max(1u, std::min(nTidesVoices, unsigned{MaxTidesVoices}));

	for (unsigned i = 0; i < m_nWarpsVoices; ++i)
	{
		m_pWarpsVoices[i] = new (std::nothrow) CWarpsVoice;
		if (!m_pWarpsVoices[i] || !m_pWarpsVoices[i]->Initialize(static_cast<float>(SampleRate)))
			return false;
		m_WarpsNotes[i].Note = NoNote;
	}
	for (unsigned i = 0; i < m_nTidesVoices; ++i)
	{
		m_pTidesVoices[i] = new (std::nothrow) CTidesVoice;
		if (!m_pTidesVoices[i] || !m_pTidesVoices[i]->Initialize(static_cast<float>(SampleRate)))
			return false;
		m_TidesNotes[i].Note = NoNote;
	}

	m_pElementsPatch = new (std::nothrow) elements::Patch;
	m_pElementsReverb = new (std::nothrow) elements::Reverb;
	m_pElementsReverbBuffer = new (std::nothrow) uint16_t[ReverbBufferWords];
	m_pRingsPart = new (std::nothrow) CRingsPart;
	if (!m_pElementsPatch || !m_pElementsReverb || !m_pElementsReverbBuffer || !m_pRingsPart ||
	    !m_pRingsPart->Initialize(nRingsPolyphony))
		return false;

	memset(m_pElementsReverbBuffer, 0, ReverbBufferWords * sizeof(uint16_t));

	for (unsigned i = 0; i < m_nElementsVoices; ++i)
	{
		TElementsVoice& Voice = m_ElementsVoices[i];
		// elements::Voice::Init() does not initialize the tube (tube_.Init() is never
		// called; the module's RAM is zeroed): construct it in zeroed memory
		void* pMemory = ::operator new(sizeof(elements::Voice), std::nothrow);
		if (!pMemory)
			return false;
		memset(pMemory, 0, sizeof(elements::Voice));
		Voice.pVoice = new (pMemory) elements::Voice;
		Voice.pVoice->Init();
		Voice.Note = NoNote;
	}

	// Defaults of elements::Part::Init() for the parameters without a control
	elements::Patch& Patch = *m_pElementsPatch;
	memset(&Patch, 0, sizeof(Patch));
	Patch.exciter_signature = 0.0f;
	Patch.resonator_modulation_frequency = 0.5f / elements::kSampleRate;
	Patch.resonator_modulation_offset = 0.1f;
	Patch.reverb_diffusion = 0.625f;
	Patch.reverb_lp = 0.7f;
	m_pElementsReverb->Init(m_pElementsReverbBuffer);

	SetModel(0);
	return true;
}

const char* CPhysicalCore::GetModelName(unsigned nModel)
{
	if (nModel < FirstRingsModel)
		return ElementsPresets[nModel].Name;
	if (nModel < FirstWarpsModel)
		return RingsPresets[nModel - FirstRingsModel].Name;
	if (nModel < FirstTidesModel)
		return WarpsPresets[nModel - FirstWarpsModel].Name;
	if (nModel < Models)
		return TidesPresets[nModel - FirstTidesModel].Name;
	return "?";
}

CPhysicalCore::TModule CPhysicalCore::GetModule(unsigned nModel)
{
	if (nModel < FirstRingsModel)
		return ModuleElements;
	if (nModel < FirstWarpsModel)
		return ModuleRings;
	if (nModel < FirstTidesModel)
		return ModuleWarps;
	return ModuleTides;
}

const char* CPhysicalCore::GetModuleName(TModule Module)
{
	static const char* const Names[Modules] = {"Elements", "Rings", "Warps", "Tides"};
	return Module < Modules ? Names[Module] : "?";
}

unsigned CPhysicalCore::GetModuleFirstModel(TModule Module)
{
	static const unsigned First[Modules + 1] = {0, FirstRingsModel, FirstWarpsModel, FirstTidesModel, Models};
	return First[Module < Modules ? Module : Modules];
}

unsigned CPhysicalCore::GetModuleModelCount(TModule Module)
{
	return Module < Modules ? GetModuleFirstModel(static_cast<TModule>(Module + 1)) - GetModuleFirstModel(Module) : 0;
}

void CPhysicalCore::KillModuleVoices()
{
	for (unsigned i = 0; i < m_nWarpsVoices; ++i)
	{
		m_pWarpsVoices[i]->Kill();
		m_WarpsNotes[i].Note = NoNote;
		m_WarpsNotes[i].Sustained = false;
	}
	for (unsigned i = 0; i < m_nTidesVoices; ++i)
	{
		m_pTidesVoices[i]->Kill();
		m_TidesNotes[i].Note = NoNote;
		m_TidesNotes[i].Sustained = false;
	}
	m_nModuleFrames = 0;
	m_nModuleOffset = 0;
	m_TidesDC[0] = m_TidesDC[1] = 0.0f;
}

void CPhysicalCore::SetModel(unsigned nModel)
{
	AllNotesOff();
	const TModule PreviousModule = GetModule();
	m_nModel = nModel % Models;
	if (GetModule() != PreviousModule)
		KillModuleVoices();

	if (GetModule() == ModuleWarps)
	{
		const TWarpsPreset& Preset = WarpsPresets[m_nModel - FirstWarpsModel];
		m_Warps = {Preset.Algorithm, Preset.Timbre, Preset.Level1, Preset.Level2, Preset.Carrier, Preset.Wave,
		           Preset.Semitones, Preset.Detune, Preset.Attack, Preset.Decay, Preset.Sustain, Preset.Release};
	}
	else if (GetModule() == ModuleTides)
	{
		const TTidesPreset& Preset = TidesPresets[m_nModel - FirstTidesModel];
		m_Tides = {Preset.Shape, Preset.Slope, Preset.Smoothness, Preset.Shift, Preset.OutputMode, Preset.Envelope,
		           Preset.EnvelopeTime, Preset.EnvelopeSlope, Preset.EnvelopeShape, Preset.Octave, Preset.Width};
	}
	else if (m_nModel < FirstRingsModel)
	{
		const TElementsPreset& Preset = ElementsPresets[m_nModel];
		m_Parameters = {Preset.Geometry, Preset.Brightness, Preset.Damping, Preset.Position, Preset.Timbre, Preset.Space};
		for (unsigned i = 0; i < m_nElementsVoices; ++i)
			m_ElementsVoices[i].pVoice->set_resonator_model(Preset.Resonator);
	}
	else
	{
		const TRingsPreset& Preset = RingsPresets[m_nModel - FirstRingsModel];
		m_Parameters = {Preset.Structure, Preset.Brightness, Preset.Damping, Preset.Position, 0.5f, 0.5f};
		m_pRingsPart->SetModel(Preset.Model);
	}
}

void CPhysicalCore::NoteOn(uint8_t nNote, uint8_t nVelocity)
{
	if (nVelocity == 0)
	{
		NoteOff(nNote);
		return;
	}

	if (IsRingsModel())
	{
		// Each note-on strums the next string; extra notes of a chord wait one block each
		if (m_nPendingNotes < sizeof(m_PendingNotes))
			m_PendingNotes[m_nPendingNotes++] = nNote;
		return;
	}

	const float nStrength = nVelocity / 127.0f;
	if (GetModule() == ModuleWarps)
	{
		const int nIndex = FindVoice(m_pWarpsVoices, m_WarpsNotes, m_nWarpsVoices, nNote);
		m_WarpsNotes[nIndex] = {nNote, static_cast<float>(nNote), false, m_nAgeCounter++};
		m_pWarpsVoices[nIndex]->NoteOn(nStrength);
		return;
	}
	if (GetModule() == ModuleTides)
	{
		const int nIndex = FindVoice(m_pTidesVoices, m_TidesNotes, m_nTidesVoices, nNote);
		m_TidesNotes[nIndex] = {nNote, static_cast<float>(nNote), false, m_nAgeCounter++};
		m_pTidesVoices[nIndex]->NoteOn(nStrength);
		return;
	}

	// 1. voice playing this note, 2. free voice, 3. oldest released voice, 4. oldest voice
	int nIndex = -1;
	for (unsigned i = 0; i < m_nElementsVoices && nIndex < 0; ++i)
		if (m_ElementsVoices[i].Note == nNote)
			nIndex = i;
	for (unsigned i = 0; i < m_nElementsVoices && nIndex < 0; ++i)
		if (!m_ElementsVoices[i].Busy)
			nIndex = i;
	for (int nPass = 0; nPass < 2 && nIndex < 0; ++nPass)
	{
		uint32_t nOldest = UINT32_MAX;
		for (unsigned i = 0; i < m_nElementsVoices; ++i)
		{
			if ((nPass == 1 || !m_ElementsVoices[i].Gate) && m_ElementsVoices[i].Age < nOldest)
			{
				nOldest = m_ElementsVoices[i].Age;
				nIndex = i;
			}
		}
	}

	TElementsVoice& Voice = m_ElementsVoices[nIndex];
	Voice.Retrigger = Voice.Busy; // the gate must go low for one block to restart the exciter
	Voice.Note = nNote;
	Voice.Pitch = nNote;
	Voice.Strength = std::min(nVelocity / 127.0f, 0.99f);
	Voice.Gate = true;
	Voice.Sustained = false;
	Voice.Busy = true;
	Voice.SilentBlocks = 0;
	Voice.Age = m_nAgeCounter++;
}

void CPhysicalCore::NoteOff(uint8_t nNote)
{
	// Warps / Tides voices (sustain pedal: released later)
	for (unsigned i = 0; i < m_nWarpsVoices; ++i)
	{
		TNoteState& State = m_WarpsNotes[i];
		if (State.Note != nNote || State.Sustained)
			continue;
		if (m_bSustain)
			State.Sustained = true;
		else
		{
			m_pWarpsVoices[i]->NoteOff();
			State.Note = NoNote;
			State.Age = m_nAgeCounter++;
		}
	}
	for (unsigned i = 0; i < m_nTidesVoices; ++i)
	{
		TNoteState& State = m_TidesNotes[i];
		if (State.Note != nNote || State.Sustained)
			continue;
		if (m_bSustain)
			State.Sustained = true;
		else
		{
			m_pTidesVoices[i]->NoteOff();
			State.Note = NoNote;
			State.Age = m_nAgeCounter++;
		}
	}

	// Rings has no gate: strings ring out (damping sets the decay)
	for (unsigned i = 0; i < m_nElementsVoices; ++i)
	{
		TElementsVoice& Voice = m_ElementsVoices[i];
		if (Voice.Note != nNote || !Voice.Gate)
			continue;

		if (m_bSustain)
			Voice.Sustained = true;
		else
		{
			Voice.Gate = false;
			Voice.Note = NoNote;
			Voice.Age = m_nAgeCounter++;
		}
	}
}

void CPhysicalCore::ReleaseSustained()
{
	for (unsigned i = 0; i < m_nWarpsVoices; ++i)
	{
		if (m_WarpsNotes[i].Sustained)
		{
			m_WarpsNotes[i] = {NoNote, m_WarpsNotes[i].Pitch, false, m_nAgeCounter++};
			m_pWarpsVoices[i]->NoteOff();
		}
	}
	for (unsigned i = 0; i < m_nTidesVoices; ++i)
	{
		if (m_TidesNotes[i].Sustained)
		{
			m_TidesNotes[i] = {NoNote, m_TidesNotes[i].Pitch, false, m_nAgeCounter++};
			m_pTidesVoices[i]->NoteOff();
		}
	}

	for (unsigned i = 0; i < m_nElementsVoices; ++i)
	{
		TElementsVoice& Voice = m_ElementsVoices[i];
		if (Voice.Sustained)
		{
			Voice.Sustained = false;
			Voice.Gate = false;
			Voice.Note = NoNote;
			Voice.Age = m_nAgeCounter++;
		}
	}
}

void CPhysicalCore::AllNotesOff()
{
	m_bSustain = false;
	m_nPendingNotes = 0;
	for (unsigned i = 0; i < m_nElementsVoices; ++i)
	{
		m_ElementsVoices[i].Gate = false;
		m_ElementsVoices[i].Sustained = false;
		m_ElementsVoices[i].Note = NoNote;
	}
	for (unsigned i = 0; i < m_nWarpsVoices; ++i)
	{
		m_pWarpsVoices[i]->NoteOff();
		m_WarpsNotes[i].Note = NoNote;
		m_WarpsNotes[i].Sustained = false;
	}
	for (unsigned i = 0; i < m_nTidesVoices; ++i)
	{
		m_pTidesVoices[i]->NoteOff();
		m_TidesNotes[i].Note = NoNote;
		m_TidesNotes[i].Sustained = false;
	}
}

bool CPhysicalCore::WarpsControlChange(uint8_t nController, float nNorm)
{
	switch (nController)
	{
		case 102: m_Warps.Algorithm = nNorm; break;
		case 103: m_Warps.Timbre = nNorm; break;
		case 104: m_Warps.Level1 = nNorm; break;
		case 105: m_Warps.Level2 = nNorm; break;
		case 106: m_Warps.Semitones = static_cast<float>(static_cast<int>(nNorm * 48.0f + 0.5f) - 24); break;
		case 107: m_Warps.ModulatorWave = Step(nNorm, CWarpsVoice::WaveCount); break;
		case 108: m_Warps.CarrierShape = Step(nNorm, CWarpsVoice::CarrierShapes); break;
		case 109: m_Warps.Detune = -50.0f + 100.0f * nNorm; break;
		case 110: m_Warps.Sustain = nNorm; break;
		case 72: m_Warps.Release = WarpsTime(nNorm); break;
		case 73: m_Warps.Attack = WarpsTime(nNorm); break;
		case 75: m_Warps.Decay = WarpsTime(nNorm); break;
		default: return false;
	}
	return true;
}

bool CPhysicalCore::TidesControlChange(uint8_t nController, float nNorm)
{
	switch (nController)
	{
		case 102: m_Tides.Shape = nNorm; break;
		case 103: m_Tides.Slope = nNorm; break;
		case 104: m_Tides.Smoothness = nNorm; break;
		case 105: m_Tides.Shift = nNorm; break;
		case 106: m_Tides.OutputMode = Step(nNorm, CTidesVoice::OutputModes); break;
		case 107: m_Tides.EnvelopeMode = Step(nNorm, CTidesVoice::EnvelopeModes); break;
		case 108: m_Tides.EnvelopeTime = TidesTime(nNorm); break;
		case 109: m_Tides.EnvelopeSlope = nNorm; break;
		case 110: m_Tides.EnvelopeShape = nNorm; break;
		case 111: m_Tides.Octave = static_cast<int>(nNorm * 4.0f + 0.5f) - 2; break;
		case 112: m_Tides.Width = nNorm; break;
		default: return false;
	}
	return true;
}

void CPhysicalCore::ControlChange(uint8_t nController, uint8_t nValue)
{
	const float nNorm = nValue / 127.0f;

	// Warps / Tides parameters (their CC 72 / 73 differ from Elements / Rings)
	if (GetModule() == ModuleWarps && WarpsControlChange(nController, nNorm))
		return;
	if (GetModule() == ModuleTides && TidesControlChange(nController, nNorm))
		return;

	switch (nController)
	{
		case 1: // Mod wheel: vibrato
			m_nVibratoDepth = nNorm * MaxVibratoDepth;
			break;

		case 2: // Breath controller: bow / blow pressure
			m_nExciterLevel = nNorm;
			break;

		case 7:
			m_nVolume = nNorm;
			break;

		case 11:
			m_nExpression = nNorm;
			break;

		case 64:
			m_bSustain = nValue >= 64;
			if (!m_bSustain)
				ReleaseSustained();
			break;

		case 70:
			m_Parameters.Position = nNorm;
			break;

		case 71:
			m_Parameters.Geometry = nNorm;
			break;

		case 72:
			m_Parameters.Damping = nNorm;
			break;

		case 73:
			m_Parameters.Timbre = nNorm;
			break;

		case 74:
			m_Parameters.Brightness = nNorm;
			break;

		case 91:
			m_Parameters.Space = nNorm;
			break;

		case 120:
		case 123:
			AllNotesOff();
			break;

		case 121:
			m_nExpression = 1.0f;
			m_nPitchBend = 0.0f;
			m_nVibratoDepth = 0.0f;
			m_nExciterLevel = 1.0f;
			break;

		default:
			break;
	}
}

void CPhysicalCore::ShortMessage(uint32_t nMessage)
{
	const uint8_t nStatus = nMessage & 0xFF;
	const uint8_t nData1 = (nMessage >> 8) & 0x7F;
	const uint8_t nData2 = (nMessage >> 16) & 0x7F;

	switch (nStatus & 0xF0)
	{
		case 0x80:
			NoteOff(nData1);
			break;

		case 0x90:
			NoteOn(nData1, nData2);
			break;

		case 0xB0:
			ControlChange(nData1, nData2);
			break;

		case 0xC0:
			SetModel(nData1);
			break;

		case 0xE0:
			m_nPitchBend = (((nData2 << 7) | nData1) - 8192) * m_nPitchBendRange / 8192.0f;
			break;

		default:
			break;
	}
}

float CPhysicalCore::GetModulation(size_t nFrames)
{
	// Pitch bend + mod wheel vibrato (sine LFO), updated once per block
	m_nVibratoPhase += VibratoRate * nFrames / SampleRate;
	if (m_nVibratoPhase >= 1.0f)
		m_nVibratoPhase -= 1.0f;
	return m_nPitchBend + m_nVibratoDepth * sinf(2.0f * static_cast<float>(M_PI) * m_nVibratoPhase);
}

void CPhysicalCore::RenderElementsBlock(float* pLeft, float* pRight)
{
	constexpr size_t N = ElementsBlockFrames;
	const TElementsPreset& Preset = ElementsPresets[m_nModel];

	elements::Patch& Patch = *m_pElementsPatch;
	Patch.exciter_envelope_shape = Preset.EnvelopeShape;
	Patch.exciter_bow_level = Preset.Bow * m_nExciterLevel;
	Patch.exciter_bow_timbre = m_Parameters.Timbre;
	Patch.exciter_blow_level = Preset.Blow * m_nExciterLevel;
	Patch.exciter_blow_meta = Preset.BlowMeta;
	Patch.exciter_blow_timbre = m_Parameters.Timbre;
	Patch.exciter_strike_level = Preset.Strike;
	Patch.exciter_strike_meta = Preset.StrikeMeta;
	Patch.exciter_strike_timbre = m_Parameters.Timbre;
	Patch.resonator_geometry = m_Parameters.Geometry;
	Patch.resonator_brightness = m_Parameters.Brightness;
	Patch.resonator_damping = m_Parameters.Damping;
	Patch.resonator_position = m_Parameters.Position;
	Patch.space = m_Parameters.Space;

	// Stereo width and reverb from "space" (as elements::Part::Process)
	float nSpace = std::min(Patch.space, 1.0f);
	const float nRawGain = nSpace <= 0.05f ? 1.0f : (nSpace <= 0.1f ? 2.0f - nSpace * 20.0f : 0.0f);
	nSpace = nSpace >= 0.1f ? nSpace - 0.1f : 0.0f;
	const float nSpread = std::min(nSpace, 0.7f);
	const float nReverbAmount = nSpace >= 0.5f ? nSpace - 0.5f : 0.0f;
	const float nReverbTime = 0.35f + 1.2f * nReverbAmount;

	const float nVoiceGain = ElementsVoiceGain * Preset.Gain;
	const float nModulation = GetModulation(N * SampleRate / static_cast<unsigned>(elements::kSampleRate));

	static const float Silence[N] = {0};
	float Raw[N], Center[N], Sides[N];
	std::fill(pLeft, pLeft + N, 0.0f);
	std::fill(pRight, pRight + N, 0.0f);

	for (unsigned v = 0; v < m_nElementsVoices; ++v)
	{
		TElementsVoice& Voice = m_ElementsVoices[v];
		if (!Voice.Busy)
			continue;

		const float nMIDIPitch = Voice.Pitch + nModulation;
		int32_t nPitch = static_cast<int32_t>((nMIDIPitch + 48.0f) * 256.0f);
		nPitch = std::max(0, std::min(nPitch, 65535));
		const float nFrequency = elements::lut_midi_to_f_high[nPitch >> 8] * elements::lut_midi_to_f_low[nPitch & 0xFF];

		const bool bGate = Voice.Gate && !Voice.Retrigger;
		Voice.Retrigger = false;
		Voice.pVoice->Process(Patch, nFrequency, Voice.Strength, bGate, Silence, Silence, Raw, Center, Sides, N);

		float nPeak = 0.0f;
		for (size_t i = 0; i < N; ++i)
		{
			const float nSide = Sides[i] * nSpread;
			const float nRight = Center[i] - nSide;
			const float nLeft = Center[i] + nSide;
			pLeft[i] += nRight * nVoiceGain;
			pRight[i] += (nLeft + (Raw[i] - nLeft) * nRawGain) * nVoiceGain;
			nPeak = std::max(nPeak, std::max(fabsf(Center[i]), fabsf(Sides[i])));
		}

		// A resonator that blew up (NaN / runaway) is reset, as the module's panic
		if (!(nPeak < 100.0f))
		{
			Voice.pVoice->Panic();
			Voice.Busy = false;
			continue;
		}

		if (Voice.Gate || nPeak > VoiceSilenceThreshold)
			Voice.SilentBlocks = 0;
		else if (++Voice.SilentBlocks >= SilentBlocksToFree)
			Voice.Busy = false;
	}

	for (size_t i = 0; i < N; ++i)
	{
		pLeft[i] = stmlib::SoftLimit(pLeft[i]);
		pRight[i] = stmlib::SoftLimit(pRight[i]);
	}

	elements::Reverb& Reverb = *m_pElementsReverb;
	Reverb.set_amount(nReverbAmount);
	Reverb.set_diffusion(Patch.reverb_diffusion);
	Reverb.set_time(nReverbTime);
	Reverb.set_input_gain(0.2f);
	Reverb.set_lp(Patch.reverb_lp);
	Reverb.Process(pLeft, pRight, N);
}

void CPhysicalCore::RenderElements48k(float* pOutBuffer, size_t nFrames)
{
	// 32 kHz -> 48 kHz: 2 input frames per 3 output frames
	// (elements::kSampleRate = 32000 is a static const float, not usable in static_assert)
	const float Step = elements::kSampleRate / SampleRate;

	for (size_t n = 0; n < nFrames; ++n)
	{
		while (m_nResamplePhase >= 1.0f)
		{
			if (m_nElementsInOffset >= ElementsBlockFrames)
			{
				float Left[ElementsBlockFrames], Right[ElementsBlockFrames];
				RenderElementsBlock(Left, Right);
				for (size_t i = 0; i < ElementsBlockFrames; ++i)
				{
					m_ElementsIn[i * 2] = Left[i];
					m_ElementsIn[i * 2 + 1] = Right[i];
				}
				m_nElementsInOffset = 0;
			}

			for (unsigned c = 0; c < 2; ++c)
			{
				m_History[0][c] = m_History[1][c];
				m_History[1][c] = m_History[2][c];
				m_History[2][c] = m_History[3][c];
				m_History[3][c] = m_ElementsIn[m_nElementsInOffset * 2 + c];
			}
			++m_nElementsInOffset;
			m_nResamplePhase -= 1.0f;
		}

		for (unsigned c = 0; c < 2; ++c)
			pOutBuffer[n * 2 + c] = Hermite(m_History[0][c], m_History[1][c], m_History[2][c], m_History[3][c], m_nResamplePhase);
		m_nResamplePhase += Step;
	}
}

void CPhysicalCore::RenderRingsBlock()
{
	constexpr size_t N = RingsBlockFrames;

	const bool bStrum = m_nPendingNotes > 0;
	if (bStrum)
	{
		m_nRingsNote = m_PendingNotes[0];
		memmove(m_PendingNotes, m_PendingNotes + 1, --m_nPendingNotes);
		m_nRingsSilentBlocks = 0;
	}
	const int nChord = std::max(0, std::min(static_cast<int>(m_Parameters.Geometry * (RingsChords - 1) + 0.5f), RingsChords - 1));

	float Out[N], Aux[N];
	m_pRingsPart->Process(bStrum, m_nRingsNote, GetModulation(N), nChord, m_Parameters.Geometry, m_Parameters.Brightness,
	                      m_Parameters.Damping, m_Parameters.Position, Out, Aux);

	float nPeak = 0.0f;
	for (size_t i = 0; i < N; ++i)
	{
		m_RingsOut[i * 2] = Out[i];
		m_RingsOut[i * 2 + 1] = Aux[i];
		nPeak = std::max(nPeak, std::max(fabsf(Out[i]), fabsf(Aux[i])));
	}

	if (nPeak > OutputSilenceThreshold)
		m_nRingsSilentBlocks = 0;
	else if (m_nRingsSilentBlocks < RingsSilentBlocksIdle)
		++m_nRingsSilentBlocks;
}

void CPhysicalCore::RenderWarpsBlock()
{
	constexpr size_t N = CWarpsVoice::BlockFrames;
	static_assert(N <= MaxModuleBlockFrames, "m_ModuleOut too small for Warps");

	const TWarpsPreset& Preset = WarpsPresets[m_nModel - FirstWarpsModel];
	const CWarpsVoice::TParameters Parameters = {m_Warps.Algorithm, m_Warps.Timbre, m_Warps.Level1, m_Warps.Level2,
	                                             m_Warps.CarrierShape, m_Warps.ModulatorWave,
	                                             m_Warps.Semitones + m_Warps.Detune * 0.01f,
	                                             m_Warps.Attack, m_Warps.Decay, m_Warps.Sustain, m_Warps.Release};
	const float nModulation = GetModulation(N);

	std::fill(m_ModuleOut, m_ModuleOut + N * 2, 0.0f);
	for (unsigned v = 0; v < m_nWarpsVoices; ++v)
	{
		CWarpsVoice& Voice = *m_pWarpsVoices[v];
		if (!Voice.IsBusy())
			continue;

		float Mono[N] = {0};
		Voice.Process(Parameters, m_WarpsNotes[v].Pitch + nModulation, WarpsVoiceGain * Preset.Gain, Mono);

		// Voices alternately slightly left / right
		const float nPan = (v & 1) ? 0.6f : 0.4f;
		for (size_t i = 0; i < N; ++i)
		{
			m_ModuleOut[i * 2] += Mono[i] * (1.0f - nPan);
			m_ModuleOut[i * 2 + 1] += Mono[i] * nPan;
		}
	}
	m_nModuleFrames = N;
}

void CPhysicalCore::RenderTidesBlock()
{
	constexpr size_t N = CTidesVoice::BlockFrames;
	static_assert(N <= MaxModuleBlockFrames, "m_ModuleOut too small for Tides");

	const TTidesPreset& Preset = TidesPresets[m_nModel - FirstTidesModel];
	const CTidesVoice::TParameters Parameters = {m_Tides.Shape, m_Tides.Slope, m_Tides.Smoothness, m_Tides.Shift,
	                                             m_Tides.OutputMode, m_Tides.EnvelopeMode, m_Tides.EnvelopeTime,
	                                             m_Tides.EnvelopeSlope, m_Tides.EnvelopeShape, m_Tides.Width};
	const float nModulation = GetModulation(N) + 12.0f * m_Tides.Octave;

	float Left[N] = {0}, Right[N] = {0};
	for (unsigned v = 0; v < m_nTidesVoices; ++v)
	{
		CTidesVoice& Voice = *m_pTidesVoices[v];
		if (!Voice.IsBusy())
			continue;

		const float nPitch = std::max(-60.0f, std::min(m_TidesNotes[v].Pitch + nModulation - 69.0f, 66.0f));
		Voice.Process(Parameters, 440.0f * powf(2.0f, nPitch / 12.0f), TidesVoiceGain * Preset.Gain, Left, Right);
	}

	// DC blocker (gate outputs and unipolar shapes)
	for (size_t i = 0; i < N; ++i)
	{
		m_TidesDC[0] += (Left[i] - m_TidesDC[0]) * TidesDCCoefficient;
		m_TidesDC[1] += (Right[i] - m_TidesDC[1]) * TidesDCCoefficient;
		m_ModuleOut[i * 2] = Left[i] - m_TidesDC[0];
		m_ModuleOut[i * 2 + 1] = Right[i] - m_TidesDC[1];
	}
	m_nModuleFrames = N;
}

void CPhysicalCore::Render(float* pOutBuffer, size_t nFrames)
{
	EnableFlushToZero();

	if (GetModule() == ModuleWarps || GetModule() == ModuleTides)
	{
		size_t nWritten = 0;
		while (nWritten < nFrames)
		{
			if (m_nModuleOffset >= m_nModuleFrames)
			{
				if (GetModule() == ModuleWarps)
					RenderWarpsBlock();
				else
					RenderTidesBlock();
				m_nModuleOffset = 0;
			}
			const size_t nCount = std::min(nFrames - nWritten, m_nModuleFrames - m_nModuleOffset);
			memcpy(pOutBuffer + nWritten * 2, m_ModuleOut + m_nModuleOffset * 2, nCount * 2 * sizeof(float));
			nWritten += nCount;
			m_nModuleOffset += nCount;
		}
	}
	else if (IsRingsModel())
	{
		size_t nWritten = 0;
		while (nWritten < nFrames)
		{
			if (m_nRingsOffset >= RingsBlockFrames)
			{
				RenderRingsBlock();
				m_nRingsOffset = 0;
			}
			const size_t nCount = std::min(nFrames - nWritten, RingsBlockFrames - m_nRingsOffset);
			memcpy(pOutBuffer + nWritten * 2, m_RingsOut + m_nRingsOffset * 2, nCount * 2 * sizeof(float));
			nWritten += nCount;
			m_nRingsOffset += nCount;
		}
	}
	else
		RenderElements48k(pOutBuffer, nFrames);

	const float nGain = m_nVolume * m_nExpression * (GetModule() == ModuleElements ? ElementsOutputGain : 1.0f);
	for (size_t i = 0; i < nFrames * 2; ++i)
		pOutBuffer[i] *= nGain;
}

unsigned CPhysicalCore::GetActiveVoices() const
{
	if (IsRingsModel())
		return m_nRingsSilentBlocks < RingsSilentBlocksIdle ? m_pRingsPart->GetPolyphony() : 0;

	unsigned nCount = 0;
	if (GetModule() == ModuleWarps)
	{
		for (unsigned i = 0; i < m_nWarpsVoices; ++i)
			if (m_pWarpsVoices[i]->IsBusy())
				++nCount;
		return nCount;
	}
	if (GetModule() == ModuleTides)
	{
		for (unsigned i = 0; i < m_nTidesVoices; ++i)
			if (m_pTidesVoices[i]->IsBusy())
				++nCount;
		return nCount;
	}

	for (unsigned i = 0; i < m_nElementsVoices; ++i)
		if (m_ElementsVoices[i].Busy)
			++nCount;
	return nCount;
}
