//
// guitarcore.cpp
//
// ACRSynth: physical model of acoustic and electric guitars (own DSP).
//
// String: single-delay-loop waveguide (extended Karplus-Strong) - delay line,
//   one-pole loss filter, first-order allpass for fine tuning; loop gain and
//   allpass are computed from the exact phase delay of the loop filters at the
//   fundamental, so every string is in tune (J. O. Smith, "Physical Audio Signal
//   Processing", chapters "Karplus-Strong" and "Extended KS").
// Excitation: half-sine pulse (finger / pick) plus pick noise, low-passed
//   according to velocity, through the pluck-position comb x[n] - x[n - bN].
// Pickups: displacement at the pickup position = comb v[n] - v[n - pN] taken
//   from the delay line; coil + cable = resonant low-pass.
// Body: bank of band-pass resonators (modes from guitarmodels.cpp) on the
//   bridge signal plus a direct radiation path.
// Amp: coupling high-pass, asymmetric tanh, tonestack (shelves + mid peak),
//   cabinet (high-pass, resonance, presence, 4th-order low-pass).
// No code taken from STK, Rings or Guitarix - only the published principles.
//
// This file is part of ACRSynth (mt32-pi fork), GPLv3+.
//

#include "synth/guitar/guitarcore.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <new>

#if defined(__SSE__) || defined(__x86_64__)
#include <xmmintrin.h>
#endif

using namespace Guitar;

namespace
{
	constexpr float Pi = 3.14159265358979f;
	constexpr unsigned BlockSize = 32;          // vzorků na řídicí blok
	constexpr float ChordWindowMs = 20.0f;      // sběr not akordu pro strum
	constexpr float MuteMs = 2.0f;              // tlumení struny před novou notou
	constexpr float MuteT60 = 0.005f;
	constexpr float MuteThreshold = 1e-3f;
	constexpr float IdleThreshold = 1e-6f;
	constexpr float MovableMs = 50.0f;          // nota akordu jde přesunout na jinou strunu
	constexpr float UpStrumMs = 350.0f;         // rychlé opakování akordu = úder nahoru
	constexpr int PreferredFret = 12;
	constexpr float RefFreq = 196.0f;           // normalizace síly úderu (G3)
	constexpr float OutputGain = 0.5f;

	// Flush-to-zero: doznívající struny a rezonátory dávají denormály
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
			_mm_setcsr(nCSR | 0x8040);
#endif
	}

	inline float OnePole(float nFreq, float nRate)
	{
		return std::exp(-2.0f * Pi * nFreq / nRate);
	}

	inline float DbToLin(float nDb) { return std::pow(10.0f, nDb / 20.0f); }

	inline float ClampFreq(float nFreq, float nRate) { return std::min(std::max(nFreq, 10.0f), 0.45f * nRate); }

	inline uint32_t NextRandom(uint32_t& nState)
	{
		nState = nState * 1664525u + 1013904223u;
		return nState;
	}

	inline float RandomFloat(uint32_t& nState)
	{
		return static_cast<float>(static_cast<int32_t>(NextRandom(nState))) * (1.0f / 2147483648.0f);
	}

	// Freeverb délky hřebenů / allpassů při 44,1 kHz
	constexpr unsigned CombTuning[4] = {1116, 1188, 1277, 1356};
	constexpr unsigned ApTuning[4] = {556, 441, 579, 464};
	constexpr float CombFeedback = 0.82f;
	constexpr float CombDamp = 0.3f;
	constexpr float ReverbInput = 0.04f;
}

// ---------------------------------------------------------------------------
// Biquad
// ---------------------------------------------------------------------------

namespace Guitar
{
	namespace
	{
		void Normalize(TBiquad& F, float b0, float b1, float b2, float a0, float a1, float a2)
		{
			F.b0 = b0 / a0;
			F.b1 = b1 / a0;
			F.b2 = b2 / a0;
			F.a1 = a1 / a0;
			F.a2 = a2 / a0;
		}
	}

	void TBiquad::SetLowPass(float nFreq, float nQ, float nRate)
	{
		const float w = 2.0f * Pi * ClampFreq(nFreq, nRate) / nRate;
		const float c = std::cos(w), a = std::sin(w) / (2.0f * nQ);
		Normalize(*this, (1.0f - c) * 0.5f, 1.0f - c, (1.0f - c) * 0.5f, 1.0f + a, -2.0f * c, 1.0f - a);
	}

	void TBiquad::SetHighPass(float nFreq, float nQ, float nRate)
	{
		const float w = 2.0f * Pi * ClampFreq(nFreq, nRate) / nRate;
		const float c = std::cos(w), a = std::sin(w) / (2.0f * nQ);
		Normalize(*this, (1.0f + c) * 0.5f, -(1.0f + c), (1.0f + c) * 0.5f, 1.0f + a, -2.0f * c, 1.0f - a);
	}

	void TBiquad::SetBandPass(float nFreq, float nQ, float nRate)
	{
		const float w = 2.0f * Pi * ClampFreq(nFreq, nRate) / nRate;
		const float c = std::cos(w), a = std::sin(w) / (2.0f * nQ);
		Normalize(*this, a, 0.0f, -a, 1.0f + a, -2.0f * c, 1.0f - a);
	}

	void TBiquad::SetPeak(float nFreq, float nQ, float nGainDb, float nRate)
	{
		const float w = 2.0f * Pi * ClampFreq(nFreq, nRate) / nRate;
		const float c = std::cos(w), a = std::sin(w) / (2.0f * nQ);
		const float A = std::pow(10.0f, nGainDb / 40.0f);
		Normalize(*this, 1.0f + a * A, -2.0f * c, 1.0f - a * A, 1.0f + a / A, -2.0f * c, 1.0f - a / A);
	}

	void TBiquad::SetLowShelf(float nFreq, float nGainDb, float nRate)
	{
		const float w = 2.0f * Pi * ClampFreq(nFreq, nRate) / nRate;
		const float c = std::cos(w);
		const float A = std::pow(10.0f, nGainDb / 40.0f);
		const float s = std::sin(w) * 0.5f * std::sqrt(2.0f) * 2.0f * std::sqrt(A); // 2 sqrt(A) alpha, S = 1
		Normalize(*this, A * ((A + 1.0f) - (A - 1.0f) * c + s), 2.0f * A * ((A - 1.0f) - (A + 1.0f) * c),
		          A * ((A + 1.0f) - (A - 1.0f) * c - s), (A + 1.0f) + (A - 1.0f) * c + s,
		          -2.0f * ((A - 1.0f) + (A + 1.0f) * c), (A + 1.0f) + (A - 1.0f) * c - s);
	}

	void TBiquad::SetHighShelf(float nFreq, float nGainDb, float nRate)
	{
		const float w = 2.0f * Pi * ClampFreq(nFreq, nRate) / nRate;
		const float c = std::cos(w);
		const float A = std::pow(10.0f, nGainDb / 40.0f);
		const float s = std::sin(w) * 0.5f * std::sqrt(2.0f) * 2.0f * std::sqrt(A);
		Normalize(*this, A * ((A + 1.0f) + (A - 1.0f) * c + s), -2.0f * A * ((A - 1.0f) + (A + 1.0f) * c),
		          A * ((A + 1.0f) + (A - 1.0f) * c - s), (A + 1.0f) - (A - 1.0f) * c + s,
		          2.0f * ((A - 1.0f) - (A + 1.0f) * c), (A + 1.0f) - (A - 1.0f) * c - s);
	}

	float TBiquad::Magnitude(float nFreq, float nRate) const
	{
		const double w = 2.0 * 3.141592653589793 * nFreq / nRate;
		const double c1 = std::cos(w), s1 = std::sin(w), c2 = std::cos(2.0 * w), s2 = std::sin(2.0 * w);
		const double nr = b0 + b1 * c1 + b2 * c2, ni = -(b1 * s1 + b2 * s2);
		const double dr = 1.0 + a1 * c1 + a2 * c2, di = -(a1 * s1 + a2 * s2);
		return static_cast<float>(std::sqrt((nr * nr + ni * ni) / (dr * dr + di * di)));
	}
}

// ---------------------------------------------------------------------------
// Konstrukce
// ---------------------------------------------------------------------------

CGuitarCore::CGuitarCore(unsigned nSampleRate)
	: m_nSampleRate(nSampleRate),
	  m_nRate(static_cast<float>(nSampleRate)),
	  m_pBuffer(nullptr),
	  m_nBufSize(1),
	  m_nBufMask(0),
	  m_nType(0),
	  m_nPreset(0),
	  m_nGuitar(0),
	  m_nBody(0),
	  m_nSelector(0),
	  m_nPickupOverride(0),
	  m_nPluckPos(0.14f),
	  m_nBrightK(1.0f),
	  m_nPalmMute(0.0f),
	  m_nBodyMix(1.0f),
	  m_nTone(1.0f),
	  m_nDrive(0.0f),
	  m_nAmpMix(0.0f),
	  m_nAmpGain(1.0f),
	  m_nSustainK(1.0f),
	  m_nReleaseT60(0.12f),
	  m_nVolume(1.0f),
	  m_nExpression(1.0f),
	  m_nReverb(0.0f),
	  m_nModWheel(0.0f),
	  m_nStrumMs(0.0f),
	  m_nBend(0.0f),
	  m_nBendRange(2.0f),
	  m_nPitchOffset(0.0f),
	  m_bSustain(false),
	  m_bAmpEnabled(true),
	  m_nStrings(0),
	  m_nAgeCounter(0),
	  m_nPending(0),
	  m_nChordWindow(-1),
	  m_nSampleClock(0),
	  m_nLastStrum(0),
	  m_bLastDown(false),
	  m_nVibPhase(0.0f),
	  m_nTapCount(0),
	  m_nResFreq(4000.0f),
	  m_nResQ(0.7f),
	  m_nMicW(1.0f),
	  m_nPiezoW(0.0f),
	  m_nMagLevel(0.0f),
	  m_nBodyModes(0),
	  m_nDirect(1.0f),
	  m_nDirHpA(0.0f), m_nDirHpX(0.0f), m_nDirHpY(0.0f), m_nDirLpA(0.0f), m_nDirLp(0.0f),
	  m_nToneLpA(0.0f), m_nToneLp(0.0f),
	  m_nOutLevel(1.0f),
	  m_bAmp(false),
	  m_pAmp(&Amps[0]),
	  m_nAmpInA(0.0f), m_nAmpInX(0.0f), m_nAmpInY(0.0f), m_nAmpPreLpA(0.0f), m_nAmpPreLp(0.0f),
	  m_nAmpGainLin(1.0f), m_nAmpBias(0.0f), m_nAmpBiasOut(0.0f), m_nAmpComp(1.0f),
	  m_nCabStages(0),
	  m_nDcX(0.0f), m_nDcY(0.0f),
	  m_pReverbBuf(nullptr)
{
	memset(m_Strings, 0, sizeof(m_Strings));
	memset(m_BodyGain, 0, sizeof(m_BodyGain));
	memset(m_TapPos, 0, sizeof(m_TapPos));
	memset(m_TapW, 0, sizeof(m_TapW));
	memset(m_CombLp, 0, sizeof(m_CombLp));

	// Seznam kytar podle typu (varianty)
	memset(m_nTypePresets, 0, sizeof(m_nTypePresets));
	for (unsigned i = 0; i < GuitarCount; ++i)
	{
		const unsigned t = static_cast<unsigned>(Guitars[i].Type);
		if (m_nTypePresets[t] < sizeof(m_TypeGuitars[0]))
			m_TypeGuitars[t][m_nTypePresets[t]++] = static_cast<uint8_t>(i);
	}

	// Zpožďovací linky: nejnižší tón ~18 Hz (basa E1 o oktávu níž + bend)
	while (m_nBufSize < m_nSampleRate / 18 + 8)
		m_nBufSize <<= 1;
	m_nBufMask = m_nBufSize - 1;

	// Dozvuk
	const float nScale = m_nRate / 44100.0f;
	unsigned nTotal = 0;
	for (unsigned k = 0; k < 4; ++k)
	{
		m_CombLen[k] = static_cast<unsigned>(CombTuning[k] * nScale);
		m_CombOff[k] = nTotal;
		m_CombPos[k] = 0;
		nTotal += m_CombLen[k];
	}
	for (unsigned k = 0; k < 4; ++k)
	{
		m_ApLen[k] = static_cast<unsigned>(ApTuning[k] * nScale);
		m_ApOff[k] = nTotal;
		m_ApPos[k] = 0;
		nTotal += m_ApLen[k];
	}
	m_pReverbBuf = new (std::nothrow) float[nTotal];
	if (!m_pReverbBuf)
		return;
	memset(m_pReverbBuf, 0, nTotal * sizeof(float));

	const size_t nFloats = static_cast<size_t>(MaxStrings) * MaxCourse * m_nBufSize;
	float* pBuffer = new (std::nothrow) float[nFloats];
	if (!pBuffer)
		return;
	memset(pBuffer, 0, nFloats * sizeof(float));
	m_pBuffer = pBuffer;

	for (unsigned s = 0; s < MaxStrings; ++s)
		for (unsigned l = 0; l < MaxCourse; ++l)
			m_Strings[s].Loops[l].pBuf = m_pBuffer + (s * MaxCourse + l) * m_nBufSize;

	SetPreset(0);
}

CGuitarCore::~CGuitarCore()
{
	delete[] m_pBuffer;
	delete[] m_pReverbBuf;
}

// ---------------------------------------------------------------------------
// Typ, kytara a nastavení
// ---------------------------------------------------------------------------

void CGuitarCore::SetType(unsigned nType)
{
	if (nType >= Types || m_nTypePresets[nType] == 0)
		return;
	m_nType = nType;
	// Číslo kytary zůstává (modulo počtu kytar typu)
	SetPreset(m_nPreset % m_nTypePresets[nType]);
}

void CGuitarCore::SetPreset(unsigned nIndex)
{
	if (m_nTypePresets[m_nType] == 0)
		return;
	m_nPreset = nIndex % m_nTypePresets[m_nType];
	m_nGuitar = m_TypeGuitars[m_nType][m_nPreset];
	ApplyGuitar();
}

const char* CGuitarCore::GetPresetName(unsigned nIndex) const
{
	if (nIndex >= m_nTypePresets[m_nType])
		return "";
	return Guitars[m_TypeGuitars[m_nType][nIndex]].pName;
}

void CGuitarCore::ApplyGuitar()
{
	const TGuitar& G = Guitars[m_nGuitar];

	m_nBody = G.nBody;
	m_nSelector = G.nSelector;
	m_nPickupOverride = 0;
	m_nPluckPos = G.nPluckPos;
	m_nBodyMix = G.nBodyMix;
	m_nTone = G.nTone;
	m_nDrive = G.nDrive;
	m_nAmpMix = G.nAmp != NoAmp ? 1.0f : 0.0f;

	SetupStrings();
	SetupPickups();
	SetupBody();
	SetupAmp();
}

void CGuitarCore::SetupStrings()
{
	const TStringSet& S = StringSets[Guitars[m_nGuitar].nStrings];

	// Nová sada strun: všechny struny ztichnou
	memset(m_pBuffer, 0, static_cast<size_t>(MaxStrings) * MaxCourse * m_nBufSize * sizeof(float));
	m_nPending = 0;
	m_nChordWindow = -1;

	m_nStrings = S.nStrings;
	for (unsigned s = 0; s < MaxStrings; ++s)
	{
		TString& Str = m_Strings[s];
		Str.nLoops = S.CourseOffset[s] != CourseNone ? 2 : 1;
		for (unsigned l = 0; l < MaxCourse; ++l)
		{
			TLoop& L = Str.Loops[l];
			L.nWrite = 0;
			L.nLp = L.nApX = L.nApY = 0.0f;
			L.nRatio = l == 0 ? 1.0f : std::pow(2.0f, (S.CourseOffset[s] + S.nCourseDetune / 100.0f) / 12.0f);
			L.nLevel = l == 0 ? 1.0f : S.nCourseLevel;
		}
		Str.bExciting = false;
		Str.State = TState::Idle;
		Str.nNote = S.Open[s];
		Str.nKeyNote = -1;
		Str.bKeyDown = false;
		Str.bSustained = false;
		Str.nPendingNote = -1;
		Str.nMuteLeft = -1;
		Str.nEnv = 0.0f;
		Str.bRetune = true;
	}
}

void CGuitarCore::SetupPickups()
{
	const TPickupSet& Set = PickupSets[Guitars[m_nGuitar].nPickups];
	if (m_nSelector >= Set.nSelector)
		m_nSelector = 0;
	const TSelectorPos& Pos = Set.Selector[m_nSelector];

	m_nTapCount = 0;
	m_nMicW = Pos.nMic;
	m_nPiezoW = Pos.nPiezo;

	// Výběr snímačů: K6 přepíše model (1-3) nebo přepne na piezo (4)
	TMount Virtual = {0, 0.30f};
	const TMount* pMounts = Set.Mounts;
	unsigned nMounts = Set.nMounts;
	unsigned nMask = Pos.nMask;
	if (m_nPickupOverride == 4)
	{
		m_nMicW = 0.0f;
		m_nPiezoW = 1.0f;
		nMask = 0;
	}
	else if (m_nPickupOverride > 0 && nMounts == 0)
	{
		// Akustická kytara bez magnetického snímače: snímač v ozvučném otvoru
		pMounts = &Virtual;
		nMounts = 1;
		nMask = 1;
		m_nMicW = 0.0f;
		m_nPiezoW = 0.0f;
	}

	unsigned nSelected = 0;
	for (unsigned m = 0; m < nMounts; ++m)
		if (nMask & (1u << m))
			++nSelected;

	// Dva snímače paralelně: součet s nižší úrovní
	const float nShare = nSelected > 1 ? 0.65f : 1.0f;
	float nFreq = 0.0f, nQ = 0.0f;
	for (unsigned m = 0; m < nMounts; ++m)
	{
		if (!(nMask & (1u << m)))
			continue;
		const unsigned nModel = m_nPickupOverride >= 1 && m_nPickupOverride <= 3 ? m_nPickupOverride - 1 : pMounts[m].nModel;
		const TPickupModel& M = PickupModels[nModel];
		const float nW = M.nLevel * nShare;
		if (M.nCoilSpan > 0.0f)
		{
			m_TapPos[m_nTapCount] = pMounts[m].nPosition + 0.5f * M.nCoilSpan;
			m_TapW[m_nTapCount++] = 0.5f * nW;
			m_TapPos[m_nTapCount] = std::max(pMounts[m].nPosition - 0.5f * M.nCoilSpan, 0.01f);
			m_TapW[m_nTapCount++] = 0.5f * nW;
		}
		else
		{
			m_TapPos[m_nTapCount] = pMounts[m].nPosition;
			m_TapW[m_nTapCount++] = nW;
		}
		nFreq += M.nResFreq;
		nQ += M.nResQ;
	}
	if (nSelected > 0)
	{
		m_nResFreq = nFreq / nSelected;
		m_nResQ = nQ / nSelected;
		m_nMagLevel = 1.0f;
	}
	else
		m_nMagLevel = 0.0f;

	for (unsigned s = 0; s < MaxStrings; ++s)
		m_Strings[s].bRetune = true;

	SetupTone();
}

void CGuitarCore::SetupTone()
{
	// Tone: kondenzátor tónové clony posouvá rezonanci snímače dolů a tlumí ji;
	// u mikrofonu a pieza jednopólová dolní propust 1,5-20 kHz
	const float t = m_nTone;
	m_PickupRes.SetLowPass(m_nResFreq * std::pow(0.3f, 1.0f - t), 0.7f + (m_nResQ - 0.7f) * t, m_nRate);
	m_nToneLpA = OnePole(std::min(1500.0f * std::pow(13.33f, t), 0.45f * m_nRate), m_nRate);
}

void CGuitarCore::SetupBody()
{
	const TBody& B = Bodies[m_nBody];
	m_nBodyModes = std::min(B.nModes, MaxBodyModes);
	for (unsigned k = 0; k < m_nBodyModes; ++k)
	{
		m_Body[k].SetBandPass(B.pModes[k].nFreq, B.pModes[k].nQ, m_nRate);
		m_BodyGain[k] = DbToLin(B.pModes[k].nGainDb);
	}
	m_nDirect = B.nDirect;
	m_nDirHpA = OnePole(B.nLowCut, m_nRate);
	m_nDirLpA = OnePole(B.nHighCut, m_nRate);
	m_PiezoHp.SetHighPass(80.0f, 0.707f, m_nRate);
	m_nOutLevel = Guitars[m_nGuitar].nLevel;
}

void CGuitarCore::SetupAmp()
{
	const uint8_t nAmp = Guitars[m_nGuitar].nAmp;
	m_pAmp = &Amps[nAmp != NoAmp && nAmp < AmpCount ? nAmp : 0];
	m_bAmp = m_bAmpEnabled && m_nAmpMix > 0.0f;

	const TAmp& A = *m_pAmp;
	m_nAmpInA = OnePole(80.0f, m_nRate);
	m_nAmpPreLpA = OnePole(6500.0f, m_nRate);
	const float nGainDb = A.nPreGainMin + m_nDrive * (A.nPreGainMax - A.nPreGainMin);
	m_nAmpGainLin = DbToLin(nGainDb);
	m_nAmpBias = A.nBias;
	m_nAmpBiasOut = std::tanh(A.nBias);
	m_nAmpComp = 1.0f / std::sqrt(m_nAmpGainLin);

	m_ToneStack[0].SetLowShelf(120.0f, A.nBass, m_nRate);
	m_ToneStack[1].SetPeak(A.nMidFreq, 0.8f, A.nMid, m_nRate);
	m_ToneStack[2].SetHighShelf(3000.0f, A.nTreble, m_nRate);

	m_nCabStages = 0;
	if (A.nCabHighPass > 0.0f)
	{
		m_Cab[0].SetHighPass(A.nCabHighPass, 0.707f, m_nRate);
		m_Cab[1].SetPeak(A.nCabResFreq, 1.4f, A.nCabResGain, m_nRate);
		m_Cab[2].SetPeak(A.nCabPresFreq, 1.0f, A.nCabPresGain, m_nRate);
		m_Cab[3].SetLowPass(A.nCabLowPass, 0.707f, m_nRate);
		m_Cab[4].SetLowPass(A.nCabLowPass, 0.707f, m_nRate);
		m_nCabStages = 5;
	}
}

void CGuitarCore::SetStrumMs(float nMs)
{
	m_nStrumMs = std::min(std::max(nMs, 0.0f), 100.0f);
}

// ---------------------------------------------------------------------------
// MIDI
// ---------------------------------------------------------------------------

void CGuitarCore::ShortMessage(uint32_t nMessage)
{
	const uint8_t nStatus = nMessage & 0xF0;
	const uint8_t nData1 = (nMessage >> 8) & 0x7F;
	const uint8_t nData2 = (nMessage >> 16) & 0x7F;

	switch (nStatus)
	{
		case 0x80: NoteOff(nData1); break;
		case 0x90:
			if (nData2)
				NoteOn(nData1, nData2);
			else
				NoteOff(nData1);
			break;
		case 0xB0: Controller(nData1, nData2); break;
		// Program change jen mění kytaru typu, mimo rozsah modulo
		case 0xC0: SetPreset(nData1 % m_nTypePresets[m_nType]); break;
		case 0xE0:
			m_nBend = (static_cast<int>((nData2 << 7) | nData1) - 8192) / 8192.0f;
			break;
		default: break;
	}
}

void CGuitarCore::Controller(uint8_t nCC, uint8_t nValue)
{
	const float v = nValue / 127.0f;
	switch (nCC)
	{
		case 1: m_nModWheel = v; break;
		case 7: m_nVolume = v * v; break;
		case 11: m_nExpression = v * v; break;
		case 64:
		{
			const bool bOn = nValue >= 64;
			if (m_bSustain && !bOn)
				for (unsigned s = 0; s < m_nStrings; ++s)
					if (m_Strings[s].bSustained)
						ReleaseString(s);
			m_bSustain = bOn;
			break;
		}
		case 72: // F8: doznění po note off 20 ms - 1 s
			m_nReleaseT60 = 0.02f * std::pow(50.0f, v);
			for (unsigned s = 0; s < m_nStrings; ++s)
				m_Strings[s].bRetune = true;
			break;
		case 74: m_nBrightK = std::pow(2.5f, 2.0f * v - 1.0f); break; // K4: x0,4 - x2,5
		case 91: m_nReverb = v; break;
		case 102: // K1: tělo
			m_nBody = std::min(static_cast<unsigned>(nValue) * BodyCount / 128, BodyCount - 1);
			SetupBody();
			break;
		case 103: // K2: poloha přepínače snímačů
		{
			const TPickupSet& Set = PickupSets[Guitars[m_nGuitar].nPickups];
			m_nSelector = std::min(static_cast<unsigned>(nValue) * Set.nSelector / 128, Set.nSelector - 1);
			SetupPickups();
			break;
		}
		case 104: m_nPluckPos = 0.03f + 0.47f * v; break; // K3: místo úderu
		case 105: // K5: tlumení dlaní
			m_nPalmMute = v;
			for (unsigned s = 0; s < m_nStrings; ++s)
				m_Strings[s].bRetune = true;
			break;
		case 106: // K6: typ snímače (0 podle kytary, single coil, P90, humbucker, piezo)
			m_nPickupOverride = std::min(static_cast<unsigned>(nValue) * 5 / 128, 4u);
			SetupPickups();
			break;
		case 107: // K7: strum 0 = vypnuto, jinak 3-60 ms mezi strunami
			m_nStrumMs = nValue < 4 ? 0.0f : 3.0f + (nValue - 4) * (57.0f / 123.0f);
			break;
		case 108: m_nDrive = v; SetupAmp(); break;                        // K8
		case 109: m_nTone = v; SetupTone(); break;                        // F2
		case 110: m_nAmpGain = 2.0f * v; break;                           // F3
		case 111: m_nBodyMix = 2.0f * v; break;                           // F4
		case 112: m_nAmpMix = v; SetupAmp(); break;                       // F6
		case 113: // F7: sustain x0,25 - x4
			m_nSustainK = std::pow(4.0f, 2.0f * v - 1.0f);
			for (unsigned s = 0; s < m_nStrings; ++s)
				m_Strings[s].bRetune = true;
			break;
		case 120:
			AllSoundOff();
			break;
		case 121:
			m_nModWheel = 0.0f;
			m_nExpression = 1.0f;
			m_nBend = 0.0f;
			if (m_bSustain)
				Controller(64, 0);
			break;
		case 123:
			for (unsigned s = 0; s < m_nStrings; ++s)
				if (m_Strings[s].bKeyDown || m_Strings[s].bSustained)
					ReleaseString(s);
			m_nPending = 0;
			m_nChordWindow = -1;
			break;
		default: break;
	}
}

void CGuitarCore::AllSoundOff()
{
	memset(m_pBuffer, 0, static_cast<size_t>(MaxStrings) * MaxCourse * m_nBufSize * sizeof(float));
	for (unsigned s = 0; s < MaxStrings; ++s)
	{
		TString& Str = m_Strings[s];
		Str.State = TState::Idle;
		Str.bExciting = false;
		Str.bKeyDown = false;
		Str.bSustained = false;
		Str.nKeyNote = -1;
		Str.nPendingNote = -1;
		Str.nMuteLeft = -1;
		Str.nEnv = 0.0f;
		for (unsigned l = 0; l < MaxCourse; ++l)
			Str.Loops[l].nLp = Str.Loops[l].nApX = Str.Loops[l].nApY = 0.0f;
	}
	m_nPending = 0;
	m_nChordWindow = -1;
	m_bSustain = false;
	m_bLastDown = false; // další akord je opět úder dolů
	m_nBend = 0.0f;

	for (auto& F : m_Body)
		F.Reset();
	m_PiezoHp.Reset();
	m_PickupRes.Reset();
	for (auto& F : m_ToneStack)
		F.Reset();
	for (auto& F : m_Cab)
		F.Reset();
	m_nDirHpX = m_nDirHpY = m_nDirLp = m_nToneLp = 0.0f;
	m_nAmpInX = m_nAmpInY = m_nAmpPreLp = m_nDcX = m_nDcY = 0.0f;
	if (m_pReverbBuf)
		memset(m_pReverbBuf, 0, (m_ApOff[3] + m_ApLen[3]) * sizeof(float));
	memset(m_CombLp, 0, sizeof(m_CombLp));
}

bool CGuitarCore::IsSounding() const
{
	if (m_nChordWindow >= 0)
		return true;
	for (unsigned s = 0; s < m_nStrings; ++s)
		if (m_Strings[s].State != TState::Idle || m_Strings[s].bExciting || m_Strings[s].nPendingNote >= 0)
			return true;
	return false;
}

unsigned CGuitarCore::GetActiveStrings() const
{
	unsigned n = 0;
	for (unsigned s = 0; s < m_nStrings; ++s)
		if (m_Strings[s].State != TState::Idle)
			++n;
	return n;
}

void CGuitarCore::GetPickupLabel(char* pBuffer, unsigned nSize) const
{
	if (!nSize)
		return;
	const TPickupSet& Set = PickupSets[Guitars[m_nGuitar].nPickups];
	const TSelectorPos& Pos = Set.Selector[m_nSelector];
	if (m_nPickupOverride == 4)
		snprintf(pBuffer, nSize, "Piezo");
	else if (m_nPickupOverride > 0 && Set.nMounts == 0)
		snprintf(pBuffer, nSize, "Hole %s", PickupModels[m_nPickupOverride - 1].pShort);
	else if (Pos.nMask && Set.nMounts)
	{
		// Typ prvního zvoleného snímače
		unsigned m = 0;
		while (m + 1 < Set.nMounts && !(Pos.nMask & (1u << m)))
			++m;
		const unsigned nModel = m_nPickupOverride > 0 ? m_nPickupOverride - 1 : Set.Mounts[m].nModel;
		snprintf(pBuffer, nSize, "%s %s", Pos.pName, PickupModels[nModel].pShort);
	}
	else
		snprintf(pBuffer, nSize, "%s", Pos.pName);
}

// ---------------------------------------------------------------------------
// Přidělení not strunám
// ---------------------------------------------------------------------------

float CGuitarCore::StringFreq(const TString& String, int nNote) const
{
	(void)String;
	return 440.0f * std::pow(2.0f, (nNote - 69 + m_nPitchOffset) / 12.0f);
}

float CGuitarCore::GetStringFreq(unsigned nString) const
{
	const TString& Str = m_Strings[nString];
	if (nString >= m_nStrings || Str.State == TState::Idle)
		return 0.0f;
	return StringFreq(Str, Str.nNote);
}

void CGuitarCore::NoteOn(uint8_t nNote, uint8_t nVelocity)
{
	if (m_nStrumMs > 0.0f)
	{
		// Strum: noty akordu se sbírají v krátkém okně a pak se rozehrají
		for (unsigned i = 0; i < m_nPending; ++i)
			if (m_PendingNotes[i] == nNote)
			{
				m_PendingVel[i] = nVelocity;
				return;
			}
		if (m_nPending == MaxPending)
			FlushChord();
		m_PendingNotes[m_nPending] = nNote;
		m_PendingVel[m_nPending++] = nVelocity;
		if (m_nChordWindow < 0)
			m_nChordWindow = static_cast<int>(ChordWindowMs * 0.001f * m_nRate);
		return;
	}

	int nPlay = nNote;
	const int s = AssignString(nPlay);
	if (s >= 0)
	{
		SchedulePluck(static_cast<unsigned>(s), nPlay, nVelocity, 0);
		m_Strings[s].nKeyNote = nNote;
	}
}

void CGuitarCore::NoteOff(uint8_t nNote)
{
	// Nota ještě čeká v okně strumu: vyřadit
	for (unsigned i = 0; i < m_nPending; ++i)
		if (m_PendingNotes[i] == nNote)
		{
			for (unsigned j = i + 1; j < m_nPending; ++j)
			{
				m_PendingNotes[j - 1] = m_PendingNotes[j];
				m_PendingVel[j - 1] = m_PendingVel[j];
			}
			--m_nPending;
			if (m_nPending == 0)
				m_nChordWindow = -1;
			return;
		}

	for (unsigned s = 0; s < m_nStrings; ++s)
	{
		TString& Str = m_Strings[s];
		if (!Str.bKeyDown || Str.nKeyNote != nNote)
			continue;
		if (m_bSustain)
		{
			Str.bKeyDown = false;
			Str.bSustained = true;
		}
		else
			ReleaseString(s);
	}
}

void CGuitarCore::FlushChord()
{
	m_nChordWindow = -1;
	const unsigned nCount = m_nPending;
	m_nPending = 0;
	if (nCount == 0)
		return;

	// Od nejnižší noty: nejnižší volná struna dává přirozený prstoklad akordu
	uint8_t Notes[MaxPending], Vel[MaxPending];
	memcpy(Notes, m_PendingNotes, nCount);
	memcpy(Vel, m_PendingVel, nCount);
	for (unsigned i = 1; i < nCount; ++i)
		for (unsigned j = i; j > 0 && Notes[j - 1] > Notes[j]; --j)
		{
			std::swap(Notes[j - 1], Notes[j]);
			std::swap(Vel[j - 1], Vel[j]);
		}

	int Strings[MaxPending];
	unsigned nUsedMask = 0;
	for (unsigned i = 0; i < nCount; ++i)
	{
		int nPlay = Notes[i];
		Strings[i] = AssignString(nPlay);
		if (Strings[i] >= 0)
		{
			SchedulePluck(static_cast<unsigned>(Strings[i]), nPlay, Vel[i], 0);
			m_Strings[Strings[i]].nKeyNote = Notes[i];
			nUsedMask |= 1u << Strings[i];
		}
	}

	// Úder dolů (od hluboké struny); rychlé opakování akordu střídá směr
	const bool bDown = !(m_bLastDown && m_nSampleClock - m_nLastStrum < static_cast<uint32_t>(UpStrumMs * 0.001f * m_nRate));
	m_bLastDown = bDown;
	m_nLastStrum = m_nSampleClock;

	// Všechny struny o dobu tlumení později: znějící i volná struna udeří včas
	const int nStep = static_cast<int>(m_nStrumMs * 0.001f * m_nRate);
	const int nLead = static_cast<int>(MuteMs * 0.001f * m_nRate);
	int nRank = 0;
	for (unsigned k = 0; k < m_nStrings; ++k)
	{
		const unsigned s = bDown ? k : m_nStrings - 1 - k;
		if (nUsedMask & (1u << s))
			m_Strings[s].nPendingIn = nLead + nStep * nRank++;
	}
}

// Struna pro notu: stejná nota znovu na téže struně; jinak nejnižší volná
// struna, kde nota leží do 12. pražce, pak kdekoliv; když žádná volná není,
// zkusí se nota akordu zahraná před < 50 ms přesunout na jinou strunu
// (rozšiřující cesta párování), nakonec se ukradne nejstarší struna.
int CGuitarCore::AssignString(int& nNote)
{
	const TStringSet& S = StringSets[Guitars[m_nGuitar].nStrings];
	const int nLow = S.Open[0] - 12;
	while (nNote < nLow)
		nNote += 12;

	for (unsigned s = 0; s < m_nStrings; ++s)
	{
		const TString& Str = m_Strings[s];
		if ((Str.nPendingNote >= 0 ? Str.nPendingNote : (Str.State != TState::Idle ? Str.nNote : -1)) == nNote)
			return static_cast<int>(s);
	}

	struct TSearch
	{
		CGuitarCore* pThis;
		const TStringSet& S;
		uint32_t nMovable;

		bool Covers(unsigned s, int n) const
		{
			const int nOpen = S.Open[s];
			const bool bLowEnd = s == 0 && n < nOpen;
			const bool bHighEnd = s + 1 == pThis->m_nStrings && n > nOpen + S.nFrets;
			return bLowEnd || bHighEnd || (n >= nOpen && n <= nOpen + S.nFrets);
		}

		// Kandidáti: do 12. pražce od nejnižší struny, pak ostatní
		unsigned Candidates(int n, unsigned* pList) const
		{
			unsigned nCount = 0;
			for (int nPass = 0; nPass < 2; ++nPass)
				for (unsigned s = 0; s < pThis->m_nStrings; ++s)
				{
					if (!Covers(s, n))
						continue;
					const bool bLowFret = n - S.Open[s] <= PreferredFret;
					if (bLowFret == (nPass == 0))
						pList[nCount++] = s;
				}
			return nCount;
		}

		bool Free(unsigned s) const
		{
			const TString& Str = pThis->m_Strings[s];
			return !Str.bKeyDown && !Str.bSustained && Str.nPendingNote < 0;
		}

		bool Movable(unsigned s) const
		{
			const TString& Str = pThis->m_Strings[s];
			return Str.bKeyDown && static_cast<int32_t>(pThis->m_nSampleClock - Str.nPluckTime) < static_cast<int32_t>(nMovable);
		}

		int Place(int n, unsigned& nVisited, unsigned nDepth)
		{
			unsigned List[MaxStrings];
			const unsigned nCount = Candidates(n, List);
			for (unsigned i = 0; i < nCount; ++i)
				if (!(nVisited & (1u << List[i])) && Free(List[i]))
					return static_cast<int>(List[i]);
			if (nDepth >= MaxStrings)
				return -1;
			for (unsigned i = 0; i < nCount; ++i)
			{
				const unsigned s = List[i];
				if ((nVisited & (1u << s)) || !Movable(s))
					continue;
				nVisited |= 1u << s;
				TString& Occupant = pThis->m_Strings[s];
				const int nOccNote = Occupant.nPendingNote >= 0 ? Occupant.nPendingNote : Occupant.nNote;
				const int s2 = Place(nOccNote, nVisited, nDepth + 1);
				if (s2 >= 0)
				{
					// Přesun noty na jinou strunu (zachová klávesu i sílu úderu)
					const int nKey = Occupant.nKeyNote;
					const int nIn = Occupant.nPendingNote >= 0 ? Occupant.nPendingIn : 0;
					pThis->SchedulePluck(static_cast<unsigned>(s2), nOccNote, Occupant.nVel, nIn);
					pThis->m_Strings[s2].nKeyNote = nKey;
					Occupant.bKeyDown = false;
					Occupant.nPendingNote = -1;
					return static_cast<int>(s);
				}
			}
			return -1;
		}
	};

	TSearch Search = {this, S, static_cast<uint32_t>(MovableMs * 0.001f * m_nRate)};
	unsigned nVisited = 0;
	const int s = Search.Place(nNote, nVisited, 0);
	if (s >= 0)
		return s;

	// Krádež: z pokrývajících strun nejdřív doznívající (pedál), pak nejstarší
	int nBest = -1;
	for (int nPass = 0; nPass < 2 && nBest < 0; ++nPass)
	{
		uint32_t nBestAge = 0;
		for (unsigned k = 0; k < m_nStrings; ++k)
		{
			if (!Search.Covers(k, nNote))
				continue;
			const TString& Str = m_Strings[k];
			if (nPass == 0 && (Str.bKeyDown || Str.nPendingNote >= 0))
				continue;
			if (nBest < 0 || Str.nAge < nBestAge)
			{
				nBest = static_cast<int>(k);
				nBestAge = Str.nAge;
			}
		}
	}
	return nBest >= 0 ? nBest : 0;
}

void CGuitarCore::PluckString(unsigned nString, int nNote, uint8_t nVelocity)
{
	if (nString >= m_nStrings)
		return;
	SchedulePluck(nString, nNote, nVelocity, 0);
	m_Strings[nString].nKeyNote = nNote;
}

void CGuitarCore::SchedulePluck(unsigned nString, int nNote, uint8_t nVelocity, int nDelay)
{
	TString& Str = m_Strings[nString];
	Str.nPendingNote = nNote;
	Str.nPendingVel = nVelocity;
	Str.nPendingIn = nDelay;
	Str.nMuteLeft = -1;
	Str.bKeyDown = true;
	Str.bSustained = false;
	Str.nVel = nVelocity;
	Str.nAge = ++m_nAgeCounter;
	Str.nPluckTime = m_nSampleClock + static_cast<uint32_t>(nDelay);
}

void CGuitarCore::ReleaseString(unsigned nString)
{
	TString& Str = m_Strings[nString];
	Str.bKeyDown = false;
	Str.bSustained = false;
	if (Str.State == TState::Ringing)
		Str.State = TState::Released;
	Str.bRetune = true;
}

float CGuitarCore::StringT60(const TString& String) const
{
	if (String.nMuteLeft > 0)
		return MuteT60;

	// Doznění podle výšky tónu (logaritmicky mezi nejhlubší a nejvyšší prázdnou strunou)
	const TStringSet& S = StringSets[Guitars[m_nGuitar].nStrings];
	const float nLowNote = S.Open[0];
	const float nHighNote = S.Open[S.nStrings - 1];
	const float x = std::min(std::max((String.nNote - nLowNote) / (nHighNote - nLowNote), -0.5f), 2.0f);
	float nT60 = S.nT60Low * std::pow(S.nT60High / S.nT60Low, x) * m_nSustainK;

	nT60 *= std::pow(0.03f, m_nPalmMute);
	if (String.State == TState::Released)
		nT60 = std::min(nT60, m_nReleaseT60);
	return std::max(nT60, 0.002f);
}

void CGuitarCore::UpdateLoop(TString& String, TLoop& Loop, float nFreq)
{
	const TStringSet& S = StringSets[Guitars[m_nGuitar].nStrings];
	const float nMaxPeriod = static_cast<float>(m_nBufSize - 4);
	nFreq = std::min(std::max(nFreq, m_nRate / nMaxPeriod), m_nRate / 8.0f);

	// Ztrátový filtr: dlaň a uvolněná klávesa tlumí výšky
	float a = S.nLoss + (0.85f - S.nLoss) * m_nPalmMute;
	if (String.State == TState::Released || String.nMuteLeft > 0)
		a = a + (0.7f - a) * 0.5f;
	Loop.nLossA = a;

	const float w = 2.0f * Pi * nFreq / m_nRate;
	const float cw = std::cos(w), sw = std::sin(w);
	const float nLpDelay = std::atan2(a * sw, 1.0f - a * cw) / w;
	const float nLpMag = (1.0f - a) / std::sqrt(1.0f - 2.0f * a * cw + a * a);

	// Zisk smyčky: základní tón doznívá za T60
	const float nT60 = StringT60(String);
	Loop.nGain = std::min(std::pow(10.0f, -3.0f / (nT60 * nFreq)) / nLpMag, 0.99999f);

	// Celá + zlomková část zpoždění; allpass dorovná fázové zpoždění na základním tónu
	const float nPeriod = m_nRate / nFreq;
	const float nRest = nPeriod - nLpDelay;
	int nInt = static_cast<int>(std::floor(nRest - 0.618f));
	nInt = std::max(nInt, 2);
	const float nWant = nRest - nInt;
	float nDesign = nWant;
	float c = (1.0f - nDesign) / (1.0f + nDesign);
	for (int i = 0; i < 3; ++i)
	{
		const float nApDelay = -(std::atan2(-sw, c + cw) - std::atan2(-c * sw, 1.0f + c * cw)) / w;
		nDesign += nWant - nApDelay;
		c = (1.0f - nDesign) / (1.0f + nDesign);
	}
	Loop.nAllpass = std::min(std::max(c, -0.99f), 0.99f);
	Loop.nDelay = static_cast<unsigned>(nInt);
	Loop.nPeriod = nPeriod;

	// Odbočky snímačů: vzdálenost p od kobylky = zpoždění p * perioda
	Loop.nTaps = m_nTapCount;
	Loop.nTapSum = 0.0f;
	for (unsigned t = 0; t < m_nTapCount; ++t)
	{
		const unsigned d = static_cast<unsigned>(m_TapPos[t] * nPeriod + 0.5f);
		Loop.TapDelay[t] = std::min(std::max(d, 1u), m_nBufSize - 1);
		Loop.TapWeight[t] = m_TapW[t];
		Loop.nTapSum += m_TapW[t];
	}
}

void CGuitarCore::StartPluck(unsigned nString)
{
	TString& Str = m_Strings[nString];
	const TGuitar& G = Guitars[m_nGuitar];

	Str.nNote = Str.nPendingNote;
	const uint8_t nVel = Str.nPendingVel;
	Str.nPendingNote = -1;
	Str.nMuteLeft = -1;
	Str.State = Str.bKeyDown || Str.bSustained ? TState::Ringing : TState::Released;
	Str.nPluckTime = m_nSampleClock;
	++Str.nPluckCount;

	const float nFreq = StringFreq(Str, Str.nNote);
	for (unsigned l = 0; l < Str.nLoops; ++l)
		UpdateLoop(Str, Str.Loops[l], nFreq * Str.Loops[l].nRatio);
	Str.bRetune = false;

	// Budič: síla úderu řídí hlasitost, jas i délku impulsu
	const float v = nVel / 127.0f;
	TExciter& E = Str.Exc;
	const bool bPick = G.Pluck == TPluck::Pick;
	const float nPulseMs = (bPick ? 0.35f : 2.2f) * (1.3f - 0.5f * v);
	E.nPulseLen = std::max(2, static_cast<int>(nPulseMs * 0.001f * m_nRate));
	E.nNoiseLen = bPick ? static_cast<int>(0.0012f * m_nRate) : 0;
	E.nNoise = bPick ? 0.25f : 0.0f;
	const float nPeriod = Str.Loops[0].nPeriod;
	E.nComb = std::max(1, static_cast<int>(m_nPluckPos * nPeriod + 0.5f));
	E.nEnd = E.nComb + std::max(E.nPulseLen, E.nNoiseLen) + static_cast<int>(0.004f * m_nRate);
	float nBright = G.nBright * (0.35f + 0.65f * v) * m_nBrightK * (1.0f - 0.5f * m_nPalmMute);
	nBright = std::min(std::max(nBright, 200.0f), 0.4f * m_nRate);
	E.nCoef = 1.0f - OnePole(nBright, m_nRate);
	// Hlubší struny delší smyčkou nesou méně energie na periodu: vyrovnat
	E.nAmp = (0.1f + 0.9f * std::pow(v, 1.5f)) * std::sqrt(nPeriod / (m_nRate / RefFreq));
	E.nPos = 0;
	memset(E.S, 0, sizeof(E.S));
	E.Rng[0] = E.Rng[1] = 0x9E3779B9u * (Str.nAge + 1);
	Str.bExciting = true;
	Str.nEnv = std::max(Str.nEnv, 1e-3f);
}

// ---------------------------------------------------------------------------
// Render
// ---------------------------------------------------------------------------

void CGuitarCore::Render(float* pOut, unsigned nFrames)
{
	EnableFlushToZero();
	while (nFrames > 0)
	{
		const unsigned n = std::min(nFrames, BlockSize);
		RenderBlock(pOut, n);
		pOut += n * 2;
		nFrames -= n;
	}
}

float CGuitarCore::AmpProcess(float x)
{
	// Vazební horní propust, předzesílení, dolní propust, asymetrická saturace
	const float hp = m_nAmpInA * (m_nAmpInY + x - m_nAmpInX);
	m_nAmpInX = x;
	m_nAmpInY = hp;
	m_nAmpPreLp = hp * m_nAmpGainLin + m_nAmpPreLpA * (m_nAmpPreLp - hp * m_nAmpGainLin);
	float y = (std::tanh(m_nAmpPreLp + m_nAmpBias) - m_nAmpBiasOut) * m_nAmpComp;

	for (auto& F : m_ToneStack)
		y = F.Process(y);
	for (unsigned k = 0; k < m_nCabStages; ++k)
		y = m_Cab[k].Process(y);

	// Stejnosměrná složka asymetrie
	const float dc = y - m_nDcX + 0.9995f * m_nDcY;
	m_nDcX = y;
	m_nDcY = dc;
	return dc * m_pAmp->nLevel * m_nAmpGain;
}

void CGuitarCore::RenderBlock(float* pOut, unsigned nFrames)
{
	// Strum: konec okna akordu
	if (m_nChordWindow >= 0)
	{
		m_nChordWindow -= static_cast<int>(nFrames);
		if (m_nChordWindow < 0)
			FlushChord();
	}

	// Ohyb a vibrato (modulační kolo: 5,5 Hz, až ±25 centů)
	m_nVibPhase += 2.0f * Pi * 5.5f * nFrames / m_nRate;
	if (m_nVibPhase > 2.0f * Pi)
		m_nVibPhase -= 2.0f * Pi;
	const float nOffset = m_nBend * m_nBendRange + m_nModWheel * 0.25f * std::sin(m_nVibPhase);
	const bool bPitchChanged = nOffset != m_nPitchOffset;
	m_nPitchOffset = nOffset;

	float Bridge[BlockSize], Mag[BlockSize];
	memset(Bridge, 0, sizeof(Bridge));
	memset(Mag, 0, sizeof(Mag));

	const int nMuteSamples = static_cast<int>(MuteMs * 0.001f * m_nRate);
	for (unsigned s = 0; s < m_nStrings; ++s)
	{
		TString& Str = m_Strings[s];

		// Plánovaný úder (strum) a ztlumení znějící struny před novou notou
		if (Str.nPendingNote >= 0)
		{
			if (Str.nPendingIn > 0)
				Str.nPendingIn -= static_cast<int>(nFrames);
			// Tlumení začíná už během čekání, aby úder přišel včas
			if (Str.nPendingIn <= nMuteSamples)
			{
				if (Str.nMuteLeft < 0 && Str.State != TState::Idle && Str.nEnv > MuteThreshold)
				{
					Str.nMuteLeft = nMuteSamples;
					Str.bRetune = true;
				}
				else if (Str.nMuteLeft > 0)
					Str.nMuteLeft = std::max(Str.nMuteLeft - static_cast<int>(nFrames), 0);
				else if (Str.nPendingIn <= 0)
					StartPluck(s);
			}
		}

		if (Str.State == TState::Idle && !Str.bExciting)
			continue;

		if (Str.bRetune || bPitchChanged)
		{
			const float nFreq = StringFreq(Str, Str.nNote);
			for (unsigned l = 0; l < Str.nLoops; ++l)
				UpdateLoop(Str, Str.Loops[l], nFreq * Str.Loops[l].nRatio);
			Str.bRetune = false;
		}

		// Budič (dva generátory: x[n] a x[n - M])
		float Exc[BlockSize];
		bool bExc = false;
		if (Str.bExciting)
		{
			TExciter& E = Str.Exc;
			for (unsigned i = 0; i < nFrames; ++i, ++E.nPos)
			{
				float y[2] = {0.0f, 0.0f};
				for (int g = 0; g < 2; ++g)
				{
					const int t = E.nPos - (g ? E.nComb : 0);
					if (t < 0)
						continue;
					float x = 0.0f;
					if (t < E.nPulseLen)
						x = E.nAmp * std::sin(Pi * t / E.nPulseLen);
					if (t < E.nNoiseLen)
						x += E.nAmp * E.nNoise * RandomFloat(E.Rng[g]) * (1.0f - static_cast<float>(t) / E.nNoiseLen);
					E.S[g][0] += E.nCoef * (x - E.S[g][0]);
					E.S[g][1] += E.nCoef * (E.S[g][0] - E.S[g][1]);
					y[g] = E.S[g][1];
				}
				Exc[i] = y[0] - y[1];
			}
			bExc = true;
			if (E.nPos >= E.nEnd)
				Str.bExciting = false;
		}

		// Smyčky strun
		float nPeak = 0.0f;
		for (unsigned l = 0; l < Str.nLoops; ++l)
		{
			TLoop& L = Str.Loops[l];
			float* const pBuf = L.pBuf;
			const unsigned nMask = m_nBufMask;
			unsigned w = L.nWrite;
			float lp = L.nLp, apx = L.nApX, apy = L.nApY;
			const float a = L.nLossA, g = L.nGain, c = L.nAllpass, lev = L.nLevel;
			const unsigned d = L.nDelay;
			for (unsigned i = 0; i < nFrames; ++i)
			{
				const float r = pBuf[(w - d) & nMask];
				lp = r + a * (lp - r);
				const float ap = c * lp + apx - c * apy;
				apx = lp;
				apy = ap;
				float v = g * ap;
				if (bExc)
					v += Exc[i];
				pBuf[w] = v;
				nPeak = std::max(nPeak, std::fabs(v));
				Bridge[i] += v * lev;
				if (L.nTaps)
				{
					float m = L.nTapSum * v;
					for (unsigned t = 0; t < L.nTaps; ++t)
						m -= L.TapWeight[t] * pBuf[(w - L.TapDelay[t]) & nMask];
					Mag[i] += m * lev;
				}
				w = (w + 1) & nMask;
			}
			L.nWrite = w;
			L.nLp = lp;
			L.nApX = apx;
			L.nApY = apy;
		}

		// Detekce ticha (obálka přes několik period)
		Str.nEnv = std::max(nPeak, Str.nEnv * 0.97f);
		if (!Str.bExciting && Str.nEnv < IdleThreshold && Str.nPendingNote < 0)
			Str.State = TState::Idle;
	}

	// Výstupní řetězec
	const float nMicW = m_nMicW, nPiezoW = m_nPiezoW, nMag = m_nMagLevel;
	const float nLevel = m_nOutLevel * m_nVolume * m_nExpression;
	const float nAmpMix = m_bAmp ? m_nAmpMix : 0.0f;
	const float nReverb = m_nReverb;
	for (unsigned i = 0; i < nFrames; ++i)
	{
		const float b = Bridge[i];
		float x = 0.0f;
		if (nMicW > 0.0f)
		{
			// Přímé vyzařování desky (pásmo) + rezonance těla
			const float hp = m_nDirHpA * (m_nDirHpY + b - m_nDirHpX);
			m_nDirHpX = b;
			m_nDirHpY = hp;
			m_nDirLp = hp + m_nDirLpA * (m_nDirLp - hp);
			float body = 0.0f;
			for (unsigned k = 0; k < m_nBodyModes; ++k)
				body += m_BodyGain[k] * m_Body[k].Process(b);
			x += nMicW * (m_nDirect * m_nDirLp + m_nBodyMix * body);
		}
		if (nPiezoW > 0.0f)
			x += nPiezoW * m_PiezoHp.Process(b);
		if (nMicW > 0.0f || nPiezoW > 0.0f)
		{
			m_nToneLp = x + m_nToneLpA * (m_nToneLp - x);
			x = m_nToneLp;
		}
		if (nMag > 0.0f)
			x += m_PickupRes.Process(Mag[i]);

		// Úroveň presetu a hlasitost až za zesilovačem: nemění zkreslení
		x *= OutputGain;
		if (nAmpMix > 0.0f)
			x += nAmpMix * (AmpProcess(x) - x);
		x *= nLevel;

		// Dozvuk
		float l = x, r = x;
		if (nReverb > 0.0f && m_pReverbBuf)
		{
			const float in = x * ReverbInput;
			float sum = 0.0f;
			for (unsigned k = 0; k < 4; ++k)
			{
				float* pBuf = m_pReverbBuf + m_CombOff[k];
				const float o = pBuf[m_CombPos[k]];
				m_CombLp[k] = o + CombDamp * (m_CombLp[k] - o);
				pBuf[m_CombPos[k]] = in + CombFeedback * m_CombLp[k];
				if (++m_CombPos[k] >= m_CombLen[k])
					m_CombPos[k] = 0;
				sum += o;
			}
			float Wet[2];
			for (unsigned ch = 0; ch < 2; ++ch)
			{
				float y = sum;
				for (unsigned k = ch * 2; k < ch * 2 + 2; ++k)
				{
					float* pBuf = m_pReverbBuf + m_ApOff[k];
					const float o = pBuf[m_ApPos[k]];
					pBuf[m_ApPos[k]] = y + 0.5f * o;
					y = o - 0.5f * y;
					if (++m_ApPos[k] >= m_ApLen[k])
						m_ApPos[k] = 0;
				}
				Wet[ch] = y;
			}
			l += Wet[0] * nReverb;
			r += Wet[1] * nReverb;
		}
		pOut[i * 2] = l;
		pOut[i * 2 + 1] = r;
	}

	m_nSampleClock += nFrames;
}
