//
// granularcore.cpp
//
// ACRSynth: jádro enginu Granular (viz granularcore.h). Bloky DSP jsou beze změny
// z Mutable Instruments Beads (MIT, external/eurorack/beads/dsp); vlastní je
// rozdělení na hlasy (granulátor na notu), společná zpožďovací linka se smyčkou
// zdroje, suchá cesta s výškou noty, obálka hlasu, MIDI a presety.
//
// This file is part of ACRSynth (mt32-pi fork), GPLv3+.
//

#include "synth/granular/granularcore.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <new>

#if defined(__SSE__) || defined(__x86_64__)
#include <xmmintrin.h>
#endif

// Převzaté hlavičky Beads / stmlib (šablony) nejsou psané pro -Wextra -Werror
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-parameter"
#pragma GCC diagnostic ignored "-Wunused-local-typedefs"
#pragma GCC diagnostic ignored "-Wsign-compare"
#pragma GCC diagnostic ignored "-Wunused-variable"

#include "beads/resources.h"
#include "stmlib/stmlib.h"
#include "stmlib/dsp/dsp.h"
#include "stmlib/dsp/filter.h"
#include "stmlib/dsp/hysteresis_quantizer.h"
#include "stmlib/dsp/parameter_interpolator.h"
#include "stmlib/dsp/units.h"
#include "stmlib/utils/gate_flags.h"

#include "beads/dsp/delay_granular_player.h"
#include "beads/dsp/delay_line.h"
#include "beads/dsp/fx/reverb.h"
#include "beads/dsp/granular_player.h"
#include "beads/dsp/limiter.h"
#include "beads/dsp/trigger_generator.h"
#include "beads/dsp/wavetable_grain.h"
#include "beads/dsp/wavetable_voice.h"

#pragma GCC diagnostic pop

namespace
{
	constexpr float SampleRateF = static_cast<float>(CGranularCore::SampleRate);

	// Zpožďovací linka: 16 bitů stereo, celý zdroj (10 s) + konec pro interpolaci
	// a freeze; dvě banky po 1 MB (Beads: tři banky po 256 KB)
	constexpr size_t DelayBankSize = 1u << 20;
	constexpr size_t DelayBanks = 2;
	// DelayLine::Init chce navíc místo konce pro freeze (assert), i když ho klade do poslední banky
	constexpr size_t DelayMemorySize = DelayBankSize * DelayBanks + 256 * 8;
	constexpr size_t ReverbWords = 32768; // jako Beads (64 KB)

	// Součet hlasů: jeden hlas má úroveň zdroje (normalizovaného na -1 dB)
	constexpr float VoiceGain = 0.4f;
	constexpr float EnvelopeFloor = 1.0e-4f;
	constexpr float MinEnvelopeTime = 0.001f;

	// Denormální čísla (dozvuk, zpětná vazba) jsou na x86 velmi pomalá a Circle
	// nechává FPCR.FZ vypnuté: na jádru renderu je zahodit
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

	inline float Clamp01(float n) { return n < 0.0f ? 0.0f : n > 1.0f ? 1.0f : n; }

	// CC 0..127 -> čas obálky (s): náběh 2 ms .. 4 s, uvolnění 20 ms .. 8 s
	inline float AttackFromCC(uint8_t nValue) { return 0.002f * std::pow(2000.0f, nValue / 127.0f); }
	inline float ReleaseFromCC(uint8_t nValue) { return 0.02f * std::pow(400.0f, nValue / 127.0f); }

	// Deterministický generátor šumu pro vestavěné zdroje (nezávislý na stmlib::Random)
	struct TNoise
	{
		uint32_t nState = 0x12345678u;
		float Next()
		{
			nState = nState * 1664525u + 1013904223u;
			return static_cast<int32_t>(nState) / 2147483648.0f;
		}
	};

	inline int16_t ToInt16(float n)
	{
		n = n < -1.0f ? -1.0f : n > 1.0f ? 1.0f : n;
		return static_cast<int16_t>(std::floor(n * 32767.0f + 0.5f));
	}

	// Smyčka bez lupnutí: konec se prolne do začátku (Frames má navíc nFade vzorků)
	void MakeSeamless(std::vector<float>& L, std::vector<float>& R, size_t nFade, std::vector<int16_t>& Out)
	{
		const size_t nFrames = L.size() - nFade;
		for (size_t i = 0; i < nFade; ++i)
		{
			const float t = static_cast<float>(i) / nFade;
			L[i] = L[i] * t + L[nFrames + i] * (1.0f - t);
			R[i] = R[i] * t + R[nFrames + i] * (1.0f - t);
		}
		float nPeak = 1.0e-6f;
		for (size_t i = 0; i < nFrames; ++i)
			nPeak = std::max(nPeak, std::max(std::fabs(L[i]), std::fabs(R[i])));
		const float nScale = 0.89f / nPeak;
		Out.resize(nFrames * 2);
		for (size_t i = 0; i < nFrames; ++i)
		{
			Out[i * 2] = ToInt16(L[i] * nScale);
			Out[i * 2 + 1] = ToInt16(R[i] * nScale);
		}
	}

	inline float MidiToHz(float nNote) { return 440.0f * std::pow(2.0f, (nNote - 69.0f) / 12.0f); }
}

// Přehrávač zrn z vln Beads: beads::WavetableGranularPlayer::Render bez ladicího
// výpisu, který Beads s -DTEST tiskne při každém kradení zrna (MIT, E. Gillet)
class CGranularWavePlayer : public beads::GranularPlayer<beads::WavetableGrain, 32>
{
public:
	inline void Render(int nBank, const beads::TriggerGenerator::Output& Trigger, bool bFreeze,
	                   const beads::Parameters& P, beads::FloatFrame* pOut)
	{
		if (Trigger.trigger && !bFreeze)
		{
			float nAmplitude, nPan;
			ComputeGrainAmplitudeAndPan(Trigger, P, &nAmplitude, &nPan);
			new_grain()->Start(nBank, 16, P.time.value(), P.pitch.pitch_value() * beads::kWavetableRootNote * one_hertz_,
			                   ComputeGrainDuration(P.size.value()), P.shape.value(), nAmplitude, nPan,
			                   Trigger.fractional_sample);
			SortGrainList(P.monophonic_mode);
		}
		for (int i = 0; i < NUM_GRAINS; ++i)
			grain_[i].Render(pOut, bFreeze);
		Tick();
	}
};

struct TGranularVoice
{
	beads::TriggerGenerator Triggers;
	beads::DelayGranularPlayer Grains;
	CGranularWavePlayer WaveGrains;
	beads::WavetableVoice WaveDry;
	beads::Parameters P;

	bool bActive;
	bool bGate;
	bool bSustained;
	bool bRetrigger;     // nová nota na znějícím hlasu: jeden vzorek bez gate -> nové zrno hned
	uint8_t nNote;
	float nGain;         // z velocity
	float nDensityOffset;
	float nEnv;
	bool bRelease;
	unsigned nAge;
	double nDryPos;      // suchá cesta (buffer): pozice ve zdroji
};

struct TGranularMix
{
	typedef beads::DelayLine<beads::RESOLUTION_16_BIT, CGranularCore::MaxSourceFrames, 2, DelayBankSize, DelayBanks> TLine;

	TLine Line;
	beads::Reverb Reverb;
	beads::Limiter InputLimiter;
	beads::Limiter PreReverbLimiter;
	beads::Limiter OutputLimiter;
	stmlib::Svf DCBlocker[2];
	stmlib::HysteresisQuantizer2 BankQuantizer;
};

// Presety: pozice, velikost, hustota, textura, pitch, rozptyl, feedback, reverb,
// dry/wet, náběh, uvolnění, náhodnost výšky, náhodné spouštění, pozpátku, freeze
const CGranularCore::TPreset CGranularCore::Presets[PresetCount] = {
	{"Cloud pad", 0.30f, 0.70f, 0.55f, 0.55f, 0.0f, 0.30f, 0.00f, 0.50f, 0.90f, 0.60f, 1.50f, 0.00f, true, false, true},
	{"Shimmer", 0.40f, 0.65f, 0.60f, 0.70f, 12.0f, 0.40f, 0.35f, 0.80f, 0.85f, 0.40f, 2.50f, 0.02f, true, false, false},
	{"Glitch", 0.50f, 0.25f, 0.80f, 0.10f, 0.0f, 0.80f, 0.10f, 0.15f, 1.00f, 0.005f, 0.20f, -0.20f, false, false, true},
	{"Freeze", 0.50f, 0.85f, 0.85f, 0.60f, 0.0f, 0.15f, 0.00f, 0.60f, 1.00f, 1.00f, 2.00f, 0.00f, true, false, true},
	{"Texture", 0.20f, 0.40f, 1.00f, 0.30f, 0.0f, 0.90f, 0.10f, 0.35f, 1.00f, 0.15f, 0.80f, 0.01f, true, false, true},
	{"Reverse", 0.60f, 0.60f, 0.75f, 0.50f, 0.0f, 0.30f, 0.00f, 0.45f, 1.00f, 0.30f, 1.20f, 0.00f, true, true, true},
	{"Stutter", 0.10f, 0.35f, 0.55f, 0.20f, 0.0f, 0.00f, 0.00f, 0.20f, 1.00f, 0.005f, 0.30f, 0.00f, false, false, true},
	{"Drone", 0.50f, 1.00f, 0.35f, 0.80f, -12.0f, 0.50f, 0.25f, 0.90f, 1.00f, 0.80f, 4.00f, 0.00f, true, false, false},
	{"Dry source", 0.00f, 0.50f, 0.50f, 0.50f, 0.0f, 0.00f, 0.00f, 0.20f, 0.00f, 0.005f, 0.30f, 0.00f, true, false, true},
};

const char* CGranularCore::GetBuiltinName(unsigned nIndex)
{
	static const char* const Names[BuiltinCount] = {"Saw chord", "Vowels", "Noise wind", "Beads waves"};
	return nIndex < BuiltinCount ? Names[nIndex] : "";
}

bool CGranularCore::GenerateBuiltin(unsigned nIndex, std::vector<int16_t>& Frames, unsigned& nRootNote)
{
	constexpr size_t nLength = 4 * SampleRate;
	constexpr size_t nFade = SampleRate / 4;
	std::vector<float> L(nLength + nFade), R(nLength + nFade);
	TNoise Noise;

	switch (nIndex)
	{
	case 0:
	{
		// Akord Cmaj9 (C3 E3 G3 B3 D4) ze dvou rozladěných pil na tón, pomalé
		// otevírání jednopólového filtru – kořen C3
		nRootNote = 48;
		const float Notes[] = {48, 52, 55, 59, 62};
		double Phase[10] = {};
		float nLP[2] = {};
		for (size_t i = 0; i < L.size(); ++i)
		{
			float nL = 0, nR = 0;
			for (unsigned n = 0; n < 10; ++n)
			{
				const float nHz = MidiToHz(Notes[n / 2] + ((n & 1) ? 0.08f : -0.08f));
				Phase[n] += nHz / SampleRateF;
				if (Phase[n] >= 1.0)
					Phase[n] -= 1.0;
				const float nSaw = static_cast<float>(2.0 * Phase[n] - 1.0);
				(n & 1 ? nR : nL) += nSaw;
			}
			const float t = static_cast<float>(i) / L.size();
			const float nCut = 0.02f + 0.10f * (0.5f - 0.5f * std::cos(6.2831853f * t));
			nLP[0] += nCut * (nL - nLP[0]);
			nLP[1] += nCut * (nR - nLP[1]);
			L[i] = nLP[0];
			R[i] = nLP[1];
		}
		break;
	}

	case 1:
	{
		// Samohlásky a-e-i-o-u: pulzy hlasivek C3 se třemi formanty (SVF pásmové
		// propusti), mírné vibrato – kořen C3
		nRootNote = 48;
		static const float Formants[5][3] = {
			{800, 1150, 2900}, {400, 1600, 2700}, {270, 2140, 2950}, {450, 800, 2830}, {325, 700, 2530}};
		static const float Gains[3] = {1.0f, 0.5f, 0.25f};
		float nLow[3] = {}, nBand[3] = {};
		double nPhase = 0;
		for (size_t i = 0; i < L.size(); ++i)
		{
			const float t = static_cast<float>(i) / SampleRateF;
			const float nHz = MidiToHz(48.0f + 0.15f * std::sin(6.2831853f * 5.0f * t));
			nPhase += nHz / SampleRateF;
			float nPulse = 0.0f;
			if (nPhase >= 1.0)
			{
				nPhase -= 1.0;
				nPulse = 1.0f;
			}
			// pozice samohlásky: 4,25 s přes a-e-i-o-u a zpět k a (smyčka)
			const float nVowel = 4.0f * (0.5f - 0.5f * std::cos(3.14159265f * t / (L.size() / SampleRateF)));
			const unsigned v0 = std::min(3u, static_cast<unsigned>(nVowel));
			const float f = nVowel - v0;
			const float nExcite = nPulse + 0.02f * Noise.Next();
			float nOut = 0.0f;
			for (unsigned k = 0; k < 3; ++k)
			{
				const float nFreq = Formants[v0][k] + f * (Formants[v0 + 1][k] - Formants[v0][k]);
				const float g = 2.0f * std::sin(3.14159265f * nFreq / SampleRateF);
				const float q = 0.08f;
				const float nHigh = nExcite - nLow[k] - q * nBand[k];
				nBand[k] += g * nHigh;
				nLow[k] += g * nBand[k];
				nOut += nBand[k] * Gains[k];
			}
			L[i] = nOut;
			R[i] = nOut;
		}
		break;
	}

	case 2:
	{
		// Vítr: šum přes dvě rezonanční pásmové propusti s pomalu bloudícím
		// kmitočtem (L a P jinak) – kořen C4
		nRootNote = 60;
		float nLow[2] = {}, nBand[2] = {};
		for (size_t i = 0; i < L.size(); ++i)
		{
			const float t = static_cast<float>(i) / SampleRateF;
			for (unsigned c = 0; c < 2; ++c)
			{
				const float nFreq = 500.0f * std::pow(4.0f, 0.5f + 0.5f * std::sin(6.2831853f * (0.25f * t + 0.3f * c)));
				const float g = 2.0f * std::sin(3.14159265f * nFreq / SampleRateF);
				const float nHigh = Noise.Next() - nLow[c] - 0.15f * nBand[c];
				nBand[c] += g * nHigh;
				nLow[c] += g * nBand[c];
				(c ? R : L)[i] = nBand[c];
			}
		}
		break;
	}

	default:
		return false;
	}

	MakeSeamless(L, R, nFade, Frames);
	return true;
}

CGranularCore::CGranularCore()
	: m_nVoices(0),
	  m_pVoices(nullptr),
	  m_pMix(nullptr),
	  m_pDelayMemory(nullptr),
	  m_pReverbMemory(nullptr),
	  m_nSourcePos(0),
	  m_nRootNote(60),
	  m_bWavetable(false),
	  m_Params(Presets[0]),
	  m_nPreset(0),
	  m_bFreeze(Presets[0].bFreeze),
	  m_bSustain(false),
	  m_nPitchBend(0.0f),
	  m_nPitchBendRange(2),
	  m_nVolume(1.0f),
	  m_nCC7(100),
	  m_nCC11(127),
	  m_nAge(0),
	  m_nDry(0.0f),
	  m_nWet(0.0f),
	  m_FeedbackLP{0.0f, 0.0f},
	  m_nBank(0)
{
}

CGranularCore::~CGranularCore()
{
	delete[] m_pVoices;
	delete m_pMix;
	delete[] m_pDelayMemory;
	delete[] m_pReverbMemory;
}

bool CGranularCore::Initialize(unsigned nVoices)
{
	m_nVoices = std::max(1u, std::min(nVoices, MaxVoices));
	m_pVoices = new (std::nothrow) TGranularVoice[m_nVoices];
	m_pMix = new (std::nothrow) TGranularMix;
	m_pDelayMemory = new (std::nothrow) uint8_t[DelayMemorySize];
	m_pReverbMemory = new (std::nothrow) uint16_t[ReverbWords];
	if (!m_pVoices || !m_pMix || !m_pDelayMemory || !m_pReverbMemory)
		return false;

	static_assert((MaxSourceFrames + TGranularMix::TLine::interpolation_tail) * 4 + 256 * sizeof(beads::FloatFrame) <=
	                  DelayBankSize * DelayBanks,
	              "delay line does not fit its banks");

	m_pMix->Line.Init(m_pDelayMemory, DelayMemorySize);
	std::memset(m_pReverbMemory, 0, ReverbWords * sizeof(uint16_t));
	m_pMix->Reverb.Init(m_pReverbMemory, SampleRateF);
	m_pMix->InputLimiter.Init(1.0f / SampleRateF, 0.95f);
	m_pMix->PreReverbLimiter.Init(1.0f / (SampleRateF * 4.0f), 0.9f);
	m_pMix->OutputLimiter.Init(1.0f / (SampleRateF * 6.0f), 0.9f);
	for (auto& Filter : m_pMix->DCBlocker)
	{
		Filter.Init();
		Filter.set_f_q<stmlib::FREQUENCY_FAST>(40.0f / SampleRateF, 0.5f);
	}
	m_pMix->BankQuantizer.Init(WavetableBanks, 0.048f, false);

	for (unsigned i = 0; i < m_nVoices; ++i)
	{
		TGranularVoice& V = m_pVoices[i];
		V.Triggers.Init(SampleRateF);
		V.Grains.Init(SampleRateF);
		V.WaveGrains.Init(SampleRateF);
		V.WaveDry.Init(SampleRateF);
		std::memset(&V.P, 0, sizeof(V.P));
		V.bActive = V.bGate = V.bSustained = V.bRetrigger = V.bRelease = false;
		V.nNote = 0;
		V.nGain = V.nDensityOffset = V.nEnv = 0.0f;
		V.nAge = 0;
		V.nDryPos = 0.0;
	}

	// Bez zdroje hraje generovaný akord (engine nikdy nemlčí kvůli chybějícím WAV)
	std::vector<int16_t> Frames;
	unsigned nRoot = 48;
	GenerateBuiltin(0, Frames, nRoot);
	SetBufferSource(Frames, nRoot);
	return true;
}

void CGranularCore::PrefillDelayLine()
{
	// Linka obsahuje přesně zdroj (pozice 0..1 = celý zdroj); smyčka pak pokračuje
	// od začátku, takže zápis navazuje bez skoku
	m_pMix->Line.Reset(true);
	m_pMix->Line.Trim();
	const size_t nFrames = m_Source.size() / 2;
	for (size_t i = 0; i < nFrames; ++i)
	{
		beads::FloatFrame s;
		s.l = m_Source[i * 2] / 32768.0f;
		s.r = m_Source[i * 2 + 1] / 32768.0f;
		m_pMix->Line.Write(s);
	}
	m_nSourcePos = 0;
	m_FeedbackLP[0] = m_FeedbackLP[1] = 0.0f;
}

void CGranularCore::SetBufferSource(std::vector<int16_t>& Frames, unsigned nRootNote)
{
	AllNotesOff();
	m_Source.swap(Frames);
	Frames.clear();
	if (m_Source.size() > MaxSourceFrames * 2)
		m_Source.resize(MaxSourceFrames * 2);

	// Krátký zdroj zopakovat aspoň na 0,5 s (zrna potřebují ochrannou zónu u hlavy)
	if (m_Source.empty())
		m_Source.assign(2, 0);
	const size_t nOriginal = m_Source.size();
	while (m_Source.size() < SampleRate)
		m_Source.insert(m_Source.end(), m_Source.begin(), m_Source.begin() + nOriginal);

	m_nRootNote = std::min(nRootNote, 127u);
	m_bWavetable = false;
	for (unsigned i = 0; i < m_nVoices; ++i)
		m_pVoices[i].Grains.Reset();
	PrefillDelayLine();
}

void CGranularCore::SetWavetableSource()
{
	AllNotesOff();
	m_bWavetable = true;
	m_nRootNote = WavetableRootNote;
	for (unsigned i = 0; i < m_nVoices; ++i)
	{
		m_pVoices[i].WaveGrains.Reset();
		m_pVoices[i].WaveDry.Init(SampleRateF);
	}
}

void CGranularCore::SetPreset(unsigned nIndex)
{
	if (nIndex >= PresetCount)
		return;
	m_nPreset = nIndex;
	m_Params = Presets[nIndex];
	m_bFreeze = m_Params.bFreeze;
}

void CGranularCore::ShortMessage(uint32_t nMessage)
{
	const uint8_t nStatus = nMessage & 0xF0;
	const uint8_t nData1 = (nMessage >> 8) & 0x7F;
	const uint8_t nData2 = (nMessage >> 16) & 0x7F;

	switch (nStatus)
	{
	case 0x90:
		if (nData2)
		{
			NoteOn(nData1, nData2);
			break;
		}
		// note on s velocity 0 = note off
		NoteOff(nData1);
		break;

	case 0x80:
		NoteOff(nData1);
		break;

	case 0xB0:
		ControlChange(nData1, nData2);
		break;

	case 0xE0:
	{
		const int nBend = static_cast<int>(nData1 | (nData2 << 7)) - 8192;
		m_nPitchBend = nBend / 8192.0f * m_nPitchBendRange;
		break;
	}

	default:
		break;
	}
}

unsigned CGranularCore::AllocateVoice(uint8_t nNote)
{
	// Stejná nota znovu, volný hlas, nejtišší uvolněný, jinak nejstarší
	for (unsigned i = 0; i < m_nVoices; ++i)
		if (m_pVoices[i].bActive && m_pVoices[i].nNote == nNote)
			return i;
	for (unsigned i = 0; i < m_nVoices; ++i)
		if (!m_pVoices[i].bActive)
			return i;

	int nBest = -1;
	for (unsigned i = 0; i < m_nVoices; ++i)
		if (m_pVoices[i].bRelease && (nBest < 0 || m_pVoices[i].nEnv < m_pVoices[nBest].nEnv))
			nBest = i;
	if (nBest >= 0)
		return nBest;

	unsigned nOldest = 0;
	for (unsigned i = 1; i < m_nVoices; ++i)
		if (m_pVoices[i].nAge < m_pVoices[nOldest].nAge)
			nOldest = i;
	return nOldest;
}

void CGranularCore::NoteOn(uint8_t nNote, uint8_t nVelocity)
{
	TGranularVoice& V = m_pVoices[AllocateVoice(nNote)];
	const bool bWasActive = V.bActive;

	V.bRetrigger = bWasActive;
	V.bActive = true;
	V.bGate = true;
	V.bSustained = false;
	V.bRelease = false;
	V.nNote = nNote;
	V.nAge = ++m_nAge;

	// Velocity: hlasitost (mírně exponenciálně) a hustota zrn (±0,15 kolem 64)
	const float nVel = nVelocity / 127.0f;
	V.nGain = 0.15f + 0.85f * nVel * nVel;
	V.nDensityOffset = 0.3f * (nVel - 0.5f);

	if (!bWasActive)
	{
		V.nEnv = 0.0f;
		V.nDryPos = Clamp01(m_Params.nPosition) * (m_Source.size() / 2);
	}
}

void CGranularCore::NoteOff(uint8_t nNote)
{
	for (unsigned i = 0; i < m_nVoices; ++i)
	{
		TGranularVoice& V = m_pVoices[i];
		if (V.bActive && V.bGate && V.nNote == nNote)
		{
			V.bGate = false;
			if (m_bSustain)
				V.bSustained = true;
			else
				V.bRelease = true;
		}
	}
}

void CGranularCore::ReleaseSustained()
{
	for (unsigned i = 0; i < m_nVoices; ++i)
	{
		TGranularVoice& V = m_pVoices[i];
		if (V.bActive && V.bSustained)
		{
			V.bSustained = false;
			V.bRelease = true;
		}
	}
}

void CGranularCore::AllNotesOff()
{
	for (unsigned i = 0; i < m_nVoices; ++i)
	{
		TGranularVoice& V = m_pVoices[i];
		V.bActive = V.bGate = V.bSustained = V.bRelease = false;
		V.nEnv = 0.0f;
	}
	m_bSustain = false;
}

void CGranularCore::ControlChange(uint8_t nCC, uint8_t nValue)
{
	const float n = nValue / 127.0f;
	switch (nCC)
	{
	case 7:
		m_nCC7 = nValue;
		break;
	case 11:
		m_nCC11 = nValue;
		break;
	case 64:
		m_bSustain = nValue >= 64;
		if (!m_bSustain)
			ReleaseSustained();
		break;
	case CCPosition:
		m_Params.nPosition = n;
		break;
	case CCSize:
		m_Params.nSize = n;
		break;
	case CCDensity:
		m_Params.nDensity = n;
		break;
	case CCTexture:
		m_Params.nTexture = n;
		break;
	case CCPitch:
		// 64 = beze změny, ±24 půltónů po půltónech
		m_Params.nPitch = std::floor((static_cast<int>(nValue) - 64) * 24.0f / 63.0f + 0.5f);
		break;
	case CCSpread:
		m_Params.nSpread = n;
		break;
	case CCFeedback:
		m_Params.nFeedback = n;
		break;
	case CCReverb:
		m_Params.nReverb = n;
		break;
	case CCDryWet:
		m_Params.nDryWet = n;
		break;
	case CCAttack:
		m_Params.nAttack = AttackFromCC(nValue);
		break;
	case CCRelease:
		m_Params.nRelease = ReleaseFromCC(nValue);
		break;
	case CCFreeze:
		m_bFreeze = nValue >= 64;
		break;
	case 120:
	case 123:
		AllNotesOff();
		break;
	case 121:
		m_nPitchBend = 0.0f;
		m_nCC11 = 127;
		m_bSustain = false;
		ReleaseSustained();
		break;
	default:
		break;
	}
	m_nVolume = (m_nCC7 / 127.0f) * (m_nCC11 / 127.0f);
}

void CGranularCore::Render(float* pOut, size_t nFrames)
{
	EnableFlushToZero();
	while (nFrames)
	{
		const size_t n = std::min(nFrames, BlockSize);
		RenderBlock(pOut, n);
		pOut += n * 2;
		nFrames -= n;
	}
}

void CGranularCore::RenderBlock(float* pOut, size_t nFrames)
{
	TGranularMix& Mix = *m_pMix;
	const TPreset& Pr = m_Params;
	const bool bFreeze = m_bFreeze;

	// Parametry Beads společné pro hlasy
	const float nSize = Clamp01(Pr.nSize);
	const float nBeadsSize = Pr.bReverse ? (1.0f - nSize) / 3.0f : 1.0f / 3.0f + nSize * 2.0f / 3.0f;
	// buffer: čas = jak daleko za zapisovací hlavou (0 = nejnovější), pozice 0 =
	// začátek zdroje; vlny: pozice = vlna v bance
	const float nTime = m_bWavetable ? Clamp01(Pr.nPosition) : 1.0f - Clamp01(Pr.nPosition);
	if (m_bWavetable)
		m_nBank = Mix.BankQuantizer.Process(Clamp01(Pr.nFeedback));

	const float nAttackStep = 1.0f / (std::max(Pr.nAttack, MinEnvelopeTime) * SampleRateF);
	const float nReleaseCoef = std::exp(std::log(EnvelopeFloor) / (std::max(Pr.nRelease, MinEnvelopeTime) * SampleRateF));

	beads::TriggerGenerator::Output Triggers[MaxVoices][BlockSize];
	beads::FloatFrame WaveDryOut[MaxVoices][BlockSize];
	float DryStep[MaxVoices];

	for (unsigned v = 0; v < m_nVoices; ++v)
	{
		TGranularVoice& V = m_pVoices[v];
		if (!V.bActive)
			continue;

		const float nSemitones = static_cast<float>(V.nNote) - m_nRootNote + m_nPitchBend + Pr.nPitch;
		beads::Parameters& P = V.P;
		P.time.base = nTime;
		P.time.attenuverter = Clamp01(Pr.nSpread);
		P.size.base = nBeadsSize;
		P.size.attenuverter = 0.5f * Clamp01(Pr.nSpread);
		P.shape.base = Clamp01(Pr.nTexture);
		P.shape.attenuverter = 0.0f;
		P.pitch.base = std::max(-48.0f, std::min(nSemitones, 48.0f));
		P.pitch.attenuverter = Pr.nPitchJitter;
		P.time.has_cv = P.size.has_cv = P.shape.has_cv = P.pitch.has_cv = false;
		P.time.cv = P.size.cv = P.shape.cv = P.pitch.cv = 0.0f;
		P.monophonic_mode = false;

		// Hustota: Beads má pravidelné spouštění pod 0,48 a náhodné nad 0,52
		const float nDensity = Clamp01(Pr.nDensity + V.nDensityOffset);
		const float nBeadsDensity = Pr.bRandom ? 0.52f + 0.48f * nDensity : 0.48f - 0.48f * nDensity;

		// Gate do generátoru spouštění: celý hlas (i během uvolnění zrna dál vznikají)
		stmlib::GateFlags Gate[BlockSize];
		for (size_t i = 0; i < nFrames; ++i)
			Gate[i] = stmlib::GATE_FLAG_HIGH;
		if (V.bRetrigger)
		{
			Gate[0] = stmlib::GATE_FLAG_LOW;
			V.bRetrigger = false;
		}
		V.Triggers.Render(beads::SEED_BUTTON_STATE_OFF, Gate, nBeadsDensity, 0.0f, 0.0f, Triggers[v], nFrames);

		if (m_bWavetable)
		{
			bool Freeze[BlockSize];
			std::fill(Freeze, Freeze + nFrames, bFreeze);
			std::fill(WaveDryOut[v], WaveDryOut[v] + nFrames, beads::FloatFrame{0.0f, 0.0f});
			V.WaveDry.Render(m_nBank, 16, Freeze, P, WaveDryOut[v], nFrames);
		}
		else
			DryStep[v] = stmlib::SemitonesToRatio(P.pitch.base);
	}

	const float nDryWet = Clamp01(Pr.nDryWet);
	// suchá cesta × 0,5 jako Beads (post_gain_dry): zdroj má plnou úroveň, zrna ne
	stmlib::ParameterInterpolator DryMod(&m_nDry, (1.0f - nDryWet) * (1.0f + nDryWet) * 0.5f, nFrames);
	stmlib::ParameterInterpolator WetMod(&m_nWet, nDryWet * (2.0f - nDryWet), nFrames);
	const float nFeedback = Clamp01(Pr.nFeedback);
	const float nFeedbackGain = m_bWavetable ? 0.0f : nFeedback * nFeedback * 3.0f; // Beads, 16 bitů
	const size_t nSourceFrames = m_Source.size() / 2;
	const float nOutGain = VoiceGain * m_nVolume;

	beads::FloatFrame Out[BlockSize];
	for (size_t i = 0; i < nFrames; ++i)
	{
		// Smyčka zdroje + zpětná vazba do linky (Beads GranularProcessor, 16 bitů)
		if (!m_bWavetable)
		{
			beads::FloatFrame s;
			s.l = m_Source[m_nSourcePos * 2] / 32768.0f + m_FeedbackLP[0] * nFeedbackGain;
			s.r = m_Source[m_nSourcePos * 2 + 1] / 32768.0f + m_FeedbackLP[1] * nFeedbackGain;
			if (++m_nSourcePos >= nSourceFrames)
				m_nSourcePos = 0;
			Mix.InputLimiter.Process(&s, 1);
			Mix.Line.Write(s, bFreeze);
		}

		beads::FloatFrame Dry = {0.0f, 0.0f}, Wet = {0.0f, 0.0f};
		for (unsigned v = 0; v < m_nVoices; ++v)
		{
			TGranularVoice& V = m_pVoices[v];
			if (!V.bActive)
				continue;

			// Obálka: lineární náběh, exponenciální uvolnění
			if (V.bRelease)
			{
				V.nEnv *= nReleaseCoef;
				if (V.nEnv < EnvelopeFloor)
				{
					V.bActive = false;
					V.nEnv = 0.0f;
					continue;
				}
			}
			else if (V.nEnv < 1.0f)
				V.nEnv = std::min(1.0f, V.nEnv + nAttackStep);
			const float nAmp = V.nEnv * V.nGain;

			beads::FloatFrame w = {0.0f, 0.0f}, d;
			if (m_bWavetable)
			{
				V.WaveGrains.Render(m_nBank, Triggers[v][i], bFreeze, V.P, &w);
				d = WaveDryOut[v][i];
			}
			else
			{
				V.Grains.Render(&Mix.Line, Triggers[v][i], V.P, &w);
				// suchá cesta: zdroj s výškou noty (smyčka, lineární interpolace)
				const size_t n0 = static_cast<size_t>(V.nDryPos);
				const size_t n1 = n0 + 1 < nSourceFrames ? n0 + 1 : 0;
				const float f = static_cast<float>(V.nDryPos - n0);
				d.l = (m_Source[n0 * 2] + f * (m_Source[n1 * 2] - m_Source[n0 * 2])) / 32768.0f;
				d.r = (m_Source[n0 * 2 + 1] + f * (m_Source[n1 * 2 + 1] - m_Source[n0 * 2 + 1])) / 32768.0f;
				V.nDryPos += DryStep[v];
				while (V.nDryPos >= nSourceFrames)
					V.nDryPos -= nSourceFrames;
			}
			Wet.l += w.l * nAmp;
			Wet.r += w.r * nAmp;
			Dry.l += d.l * nAmp;
			Dry.r += d.r * nAmp;
		}

		// Zpětná vazba: výstup zrn přes horní propust 40 Hz (Beads: dc_blocker_)
		m_FeedbackLP[0] = Mix.DCBlocker[0].Process<stmlib::FILTER_MODE_HIGH_PASS>(Wet.l);
		m_FeedbackLP[1] = Mix.DCBlocker[1].Process<stmlib::FILTER_MODE_HIGH_PASS>(Wet.r);

		const float nDry = DryMod.Next(), nWet = WetMod.Next();
		Out[i].l = (Dry.l * nDry + Wet.l * nWet) * nOutGain;
		Out[i].r = (Dry.r * nDry + Wet.r * nWet) * nOutGain;
	}

	// Reverb a limitery jako Beads (Synth::Render)
	Mix.PreReverbLimiter.Process(Out, nFrames);
	const float nReverb = Clamp01(Pr.nReverb);
	Mix.Reverb.set_mix(nReverb * nReverb * 0.8f);
	Mix.Reverb.set_time(0.3f + 0.6f * nReverb * nReverb * nReverb);
	Mix.Reverb.set_lp(0.6f);
	Mix.Reverb.Process(Out, nFrames);
	Mix.OutputLimiter.Process(Out, nFrames);

	for (size_t i = 0; i < nFrames; ++i)
	{
		pOut[i * 2] = Out[i].l;
		pOut[i * 2 + 1] = Out[i].r;
	}
}

unsigned CGranularCore::GetActiveVoices() const
{
	unsigned n = 0;
	for (unsigned i = 0; i < m_nVoices; ++i)
		if (m_pVoices[i].bActive)
			++n;
	return n;
}

unsigned CGranularCore::GetActiveGrains() const
{
	unsigned n = 0;
	for (unsigned i = 0; i < m_nVoices; ++i)
		if (m_pVoices[i].bActive)
			n += m_bWavetable ? m_pVoices[i].WaveGrains.CountActiveGrains() : m_pVoices[i].Grains.CountActiveGrains();
	return n;
}
