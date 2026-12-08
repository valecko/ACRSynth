//
// aeoluscore.cpp
//
// ACRSynth: Aeolus engine core (see aeoluscore.h). Replaces the Aeolus model
// and audio classes: stop table, registrations, key map, MIDI controllers and
// the mixing of the divisions as in Audio::proc_synth().
//
// This file is part of ACRSynth (mt32-pi fork), GPLv3+.
//

#include "synth/aeolus/aeoluscore.h"

#include <cmath>
#include <cstring>
#if defined(__SSE__) || defined(__x86_64__)
#include <xmmintrin.h>
#endif

// Unchanged Aeolus headers (external/aeolus/source)
#include "addsynth.h"
#include "asection.h"
#include "division.h"
#include "rankwave.h"
#include "reverb.h"
#include "scales.h"

#include "synth/aeolus/aeolusstops.h"

namespace
{
	// Aeolus defaults (audio.cc, global.h)
	constexpr float TuningA4 = 440.0f;
	constexpr float Volume = 0.32f;        // VOLUME
	constexpr float ReverbSize = 0.075f;   // REVSIZE
	constexpr float ReverbTime = 4.0f;     // REVTIME
	constexpr float StereoPosition = 0.5f; // STPOSIT
	constexpr float TremulantFreq = 5.0f;  // Hz
	constexpr float TremulantDepth = 0.3f;
	constexpr int ReverbParam = 4;         // Asection::REVERB (private enum)

	struct TStop
	{
		const char* pFile; // stop definition (aeolusstops.cpp)
		const char* pName; // ASCII name for the LCD
		char Pan;          // Aeolus rank position: L, C, R, W (wide)
		int nDelay;        // ms, as in the Aeolus instrument definition
	};

	// Manual (stops 0..13) and pedal (14..17); positions and delays from the
	// Aeolus definition of the same stops (stops-0.4.0/Aeolus/definition)
	const TStop StopTable[CAeolusCore::Stops] = {
		{"I_principal_8.ae0", "Principal 8", 'C', 10},
		{"rohrflute8.ae0", "Rohrflute 8", 'L', 23},
		{"gemshorn8.ae0", "Gemshorn 8", 'W', 20},
		{"harmflute8.ae0", "Harm. Flute 8", 'C', 21},
		{"I_principal_4.ae0", "Principal 4", 'R', 14},
		{"flute4.ae0", "Flute 4", 'R', 8},
		{"I_quinte_223.ae0", "Quint 2 2/3", 'R', 19},
		{"I_octave_2.ae0", "Octave 2", 'L', 16},
		{"tertia.ae0", "Tertia 1 3/5", 'R', 24},
		{"I_mixtur5fach.ae0", "Mixtur V", 'L', 18},
		{"I_cymbel.ae0", "Cymbel VI", 'C', 4},
		{"I_trumpet.ae0", "Trumpet 8", 'W', 0},
		{"new_oboe_fa.ae0", "Oboe 8", 'R', 27},
		{"cromhorne.ae0", "Krumhorn 8", 'W', 24},
		{"bourdon16.ae0", "P Subbass 16", 'C', 20},
		{"P_principal_16.ae0", "P Principal 16", 'C', 28},
		{"P_principal_8.ae0", "P Octave 8", 'R', 17},
		{"trombone.ae0", "P Trombone 16", 'W', 10},
	};

	constexpr uint32_t Bit(unsigned nStop) { return 1u << nStop; }

	struct TRegistration
	{
		const char* pName;
		uint32_t Stops;
		float nGain; // level match: chord C4 E4 G4 C5 + pedal C2 peaks 0.4..0.55 (tests/aeolus levels)
	};

	const TRegistration RegistrationTable[CAeolusCore::Registrations] = {
		{"Principal 8", Bit(0) | Bit(14), 1.74f},
		{"Gemshorn 8", Bit(2) | Bit(14), 1.89f},
		{"Flutes 8 4", Bit(1) | Bit(5) | Bit(14), 2.20f},
		{"Harmonic Flute", Bit(3) | Bit(14), 1.88f},
		{"Principals 8 4 2", Bit(0) | Bit(4) | Bit(7) | Bit(14) | Bit(16), 1.55f},
		{"Cornet", Bit(1) | Bit(5) | Bit(6) | Bit(7) | Bit(8) | Bit(14), 2.00f},
		{"Oboe", Bit(12) | Bit(1) | Bit(14), 1.82f},
		{"Krumhorn", Bit(13) | Bit(5) | Bit(14), 2.50f},
		{"Trumpet", Bit(11) | Bit(1) | Bit(14) | Bit(16), 1.87f},
		{"Plenum", Bit(0) | Bit(4) | Bit(6) | Bit(7) | Bit(9) | Bit(14) | Bit(15) | Bit(16), 1.52f},
		{"Full Organ", Bit(0) | Bit(1) | Bit(4) | Bit(6) | Bit(7) | Bit(9) | Bit(10) | Bit(11) | Bit(14) | Bit(15) | Bit(16) | Bit(17), 1.21f},
	};

	// Decaying release and reverb signals may produce denormal numbers, which are
	// very slow on x86 (and Circle leaves FPCR.FZ off): flush them to zero on the
	// rendering core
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

	unsigned DivisionOf(unsigned nStop) { return nStop < CAeolusCore::ManualStops ? 0 : 1; }
	int RankOf(unsigned nStop) { return nStop < CAeolusCore::ManualStops ? nStop : nStop - CAeolusCore::ManualStops; }

	// Reads a stop definition (*.ae0) from memory like Addsynth::load() reads it
	// from a file. Each N_func is stored as a bit mask and 11 interpolated values;
	// setting all 11 values gives the same function.
	bool LoadStop(Addsynth& Synth, const unsigned char* pData, size_t nSize)
	{
		constexpr size_t HeaderSize = 192, FuncSize = 4 + N_NOTE * sizeof(float);
		if (nSize < HeaderSize || std::memcmp(pData, "AEOLUS", 7) != 0)
			return false;

		const int nVersion = pData[7];
		const int nHarmonics = pData[26] ? pData[26] : 48;
		const size_t nFuncs = (nVersion >= 2 ? 8 : 3) + 4 * static_cast<size_t>(nHarmonics);
		if (nHarmonics > N_HARM || nSize < HeaderSize + nFuncs * FuncSize)
			return false;

		Synth.reset();
		Synth._n0 = pData[28];
		Synth._n1 = pData[29] == 0x2E ? 96 : pData[29]; // as Addsynth::load()
		Synth._fn = pData[30];
		Synth._fd = pData[31];
		std::memcpy(Synth._stopname, pData + 32, sizeof(Synth._stopname));
		Synth._stopname[sizeof(Synth._stopname) - 1] = 0;

		const unsigned char* p = pData + HeaderSize;
		auto ReadFunc = [&p](N_func& Func) {
			float Values[N_NOTE];
			std::memcpy(Values, p + 4, sizeof(Values));
			for (int i = 0; i < N_NOTE; ++i)
				Func.setv(i, Values[i]);
			p += FuncSize;
		};
		auto ReadHarmonics = [&p, nHarmonics](HN_func& Func) {
			for (int h = 0; h < nHarmonics; ++h)
			{
				float Values[N_NOTE];
				std::memcpy(Values, p + 4, sizeof(Values));
				for (int i = 0; i < N_NOTE; ++i)
					Func.setv(h, i, Values[i]);
				p += FuncSize;
			}
		};

		ReadFunc(Synth._n_vol);
		ReadFunc(Synth._n_off);
		ReadFunc(Synth._n_ran);
		if (nVersion >= 2)
		{
			ReadFunc(Synth._n_ins);
			ReadFunc(Synth._n_att);
			ReadFunc(Synth._n_atd);
			ReadFunc(Synth._n_dct);
			ReadFunc(Synth._n_dcd);
		}
		ReadHarmonics(Synth._h_lev);
		ReadHarmonics(Synth._h_ran);
		ReadHarmonics(Synth._h_att);
		ReadHarmonics(Synth._h_atp);
		return true;
	}

	const TAeolusStopFile* FindStopFile(const char* pName)
	{
		for (unsigned i = 0; i < AeolusStopFileCount; ++i)
			if (std::strcmp(AeolusStopFiles[i].Name, pName) == 0)
				return &AeolusStopFiles[i];
		return nullptr;
	}
}

CAeolusCore::CAeolusCore(unsigned nSampleRate)
	: m_nSampleRate(static_cast<float>(nSampleRate)),
	  m_pRanks{},
	  m_pDivisions{},
	  m_pSections{},
	  m_pReverb(nullptr),
	  m_bStops{},
	  m_nRegistration(0),
	  m_bCoupler(false),
	  m_bTremulant(false),
	  m_bSustain(false),
	  m_Keys{},
	  m_Held{},
	  m_Sustained{},
	  m_nVolume(1.0f),
	  m_nRegGain(1.0f),
	  m_nOutputGain(1.0f),
	  m_Block{},
	  m_nBlockPos(Period),
	  m_bSounding(false)
{
}

CAeolusCore::~CAeolusCore()
{
	// Division does not own its ranks
	for (Division* pDivision : m_pDivisions)
		delete pDivision;
	for (Rankwave* pRank : m_pRanks)
		delete pRank;
	for (Asection* pSection : m_pSections)
		delete pSection;
	if (m_pReverb)
		m_pReverb->fini();
	delete m_pReverb;
}

bool CAeolusCore::Initialize(unsigned nTemperament)
{
	if (nTemperament >= Temperaments)
		nTemperament = DefaultTemperament;

	m_pReverb = new Reverb;
	m_pReverb->init(m_nSampleRate);
	m_pReverb->set_delay(ReverbSize);
	m_pReverb->set_t60mf(ReverbTime);
	m_pReverb->set_t60lo(ReverbTime * 1.50f, 250.0f);
	m_pReverb->set_t60hi(ReverbTime * 0.50f, 3e3f);

	for (unsigned d = 0; d < 2; ++d)
	{
		m_pSections[d] = new Asection(m_nSampleRate);
		m_pSections[d]->set_size(ReverbSize);
		m_pDivisions[d] = new Division(m_pSections[d], m_nSampleRate);
		m_pDivisions[d]->set_div_mask(d); // keyboard bit 0 manual, 1 pedal
		m_pDivisions[d]->set_swell(1.0f);
		m_pDivisions[d]->set_tfreq(TremulantFreq);
		m_pDivisions[d]->set_tmodd(TremulantDepth);
	}

	// Addsynth holds 4 x 64 harmonic functions (~13 KB): heap, not stack
	Addsynth* pSynth = new Addsynth;
	bool bResult = true;
	for (unsigned s = 0; s < Stops; ++s)
	{
		const TAeolusStopFile* pFile = FindStopFile(StopTable[s].pFile);
		if (!pFile || !LoadStop(*pSynth, pFile->Begin, static_cast<size_t>(pFile->End - pFile->Begin)))
		{
			bResult = false;
			break;
		}

		m_pRanks[s] = new Rankwave(pSynth->_n0, pSynth->_n1);
		m_pRanks[s]->gen_waves(pSynth, m_nSampleRate, TuningA4, scales[nTemperament]._data);
		m_pDivisions[DivisionOf(s)]->set_rank(RankOf(s), m_pRanks[s], StopTable[s].Pan, StopTable[s].nDelay);
	}
	delete pSynth;

	if (bResult)
		SetRegistration(0);
	return bResult;
}

const char* CAeolusCore::GetRegistrationName(unsigned nRegistration)
{
	return nRegistration < Registrations ? RegistrationTable[nRegistration].pName : "";
}

const char* CAeolusCore::GetStopName(unsigned nStop)
{
	return nStop < Stops ? StopTable[nStop].pName : "";
}

const char* CAeolusCore::GetTemperamentName(unsigned nTemperament)
{
	return nTemperament < Temperaments ? scales[nTemperament]._label : "";
}

unsigned CAeolusCore::GetActiveStops() const
{
	unsigned nCount = 0;
	for (bool bOn : m_bStops)
		nCount += bOn;
	return nCount;
}

unsigned CAeolusCore::GetActivePipes() const
{
	unsigned nStops[2] = {0, 0};
	for (unsigned s = 0; s < Stops; ++s)
		nStops[DivisionOf(s)] += m_bStops[s];

	unsigned nPipes = 0;
	for (unsigned k = 0; k < Keys; ++k)
	{
		const bool bManual = m_Keys[k] & 1, bPedal = m_Keys[k] & 2;
		if (bManual || (bPedal && m_bCoupler))
			nPipes += nStops[0];
		if (bPedal && static_cast<int>(k) <= HighestPedalNote - LowestNote)
			nPipes += nStops[1];
	}
	return nPipes;
}

void CAeolusCore::SetRegistration(unsigned nRegistration)
{
	m_nRegistration = nRegistration % Registrations;
	const TRegistration& Registration = RegistrationTable[m_nRegistration];
	for (unsigned s = 0; s < Stops; ++s)
		SetStop(s, Registration.Stops & Bit(s));
	m_nRegGain = Registration.nGain;
}

void CAeolusCore::SetStop(unsigned nStop, bool bOn)
{
	if (nStop >= Stops || !m_pRanks[nStop])
		return;

	m_bStops[nStop] = bOn;
	Division* pDivision = m_pDivisions[DivisionOf(nStop)];
	if (bOn)
		pDivision->set_rank_mask(RankOf(nStop), NKEYBD);
	else
		pDivision->clr_rank_mask(RankOf(nStop), NKEYBD);
	UpdateAllKeys();
}

void CAeolusCore::SetCoupler(bool bOn)
{
	// Pedal to manual coupler: the pedal keys also play the manual stops
	m_bCoupler = bOn;
	if (bOn)
		m_pDivisions[0]->set_div_mask(1);
	else
		m_pDivisions[0]->clr_div_mask(1);
	UpdateAllKeys();
}

void CAeolusCore::SetTremulant(bool bOn)
{
	// Manual division only, as on most organs
	if (bOn == m_bTremulant)
		return;
	m_bTremulant = bOn;
	if (bOn)
		m_pDivisions[0]->trem_on();
	else
		m_pDivisions[0]->trem_off();
}

void CAeolusCore::SetSwell(uint8_t nValue)
{
	// Both divisions: with one manual the swell pedal is the expression pedal
	for (Division* pDivision : m_pDivisions)
		pDivision->set_swell(nValue / 127.0f);
}

void CAeolusCore::SetReverb(uint8_t nValue)
{
	for (Asection* pSection : m_pSections)
		pSection->get_apar()[ReverbParam]._val = nValue / 127.0f;
}

void CAeolusCore::UpdateKey(int nKey)
{
	m_Keys[nKey] = m_Held[nKey] | m_Sustained[nKey];
	for (Division* pDivision : m_pDivisions)
		pDivision->update(nKey, static_cast<int16_t>(m_Keys[nKey]));
}

void CAeolusCore::UpdateAllKeys()
{
	for (Division* pDivision : m_pDivisions)
		if (pDivision)
			pDivision->update(m_Keys);
}

void CAeolusCore::KeyOn(int nKey, TKeyboard Keyboard)
{
	const uint8_t nBit = Keyboard == TKeyboard::Manual ? 1 : 2;
	m_Held[nKey] |= nBit;
	m_Sustained[nKey] &= ~nBit;
	UpdateKey(nKey);
}

void CAeolusCore::KeyOff(int nKey, TKeyboard Keyboard)
{
	const uint8_t nBit = Keyboard == TKeyboard::Manual ? 1 : 2;
	if (!(m_Held[nKey] & nBit))
		return;
	m_Held[nKey] &= ~nBit;
	if (m_bSustain)
		m_Sustained[nKey] |= nBit;
	UpdateKey(nKey);
}

void CAeolusCore::AllNotesOff()
{
	if (!m_pRanks[Stops - 1])
		return;

	m_bSustain = false;
	std::memset(m_Held, 0, sizeof(m_Held));
	std::memset(m_Sustained, 0, sizeof(m_Sustained));
	for (int k = 0; k < static_cast<int>(Keys); ++k)
		UpdateKey(k);
}

void CAeolusCore::ShortMessage(uint32_t nMessage, TKeyboard Keyboard)
{
	if (!m_pRanks[Stops - 1])
		return;

	const uint8_t nStatus = nMessage & 0xF0;
	const uint8_t nData1 = (nMessage >> 8) & 0x7F;
	const uint8_t nData2 = (nMessage >> 16) & 0x7F;
	const int nKey = nData1 - LowestNote;

	switch (nStatus)
	{
		case 0x90:
			if (nKey < 0 || nKey >= static_cast<int>(Keys))
				break;
			if (nData2)
				KeyOn(nKey, Keyboard);
			else
				KeyOff(nKey, Keyboard);
			break;

		case 0x80:
			if (nKey >= 0 && nKey < static_cast<int>(Keys))
				KeyOff(nKey, Keyboard);
			break;

		case 0xB0:
			ControlChange(nData1, nData2);
			break;

		case 0xC0:
			SetRegistration(nData1);
			break;

		default:
			break;
	}
}

void CAeolusCore::ControlChange(uint8_t nController, uint8_t nValue)
{
	if (nController >= FirstStopCC && nController < FirstStopCC + Stops)
	{
		SetStop(nController - FirstStopCC, nValue >= 64);
		return;
	}

	switch (nController)
	{
		case 1: // Modulation wheel: tremulant
			SetTremulant(nValue >= 64);
			break;

		case 7:
			m_nVolume = nValue / 127.0f;
			break;

		case 11: // Expression: swell
			SetSwell(nValue);
			break;

		case 64:
			m_bSustain = nValue >= 64;
			if (!m_bSustain)
				for (int k = 0; k < static_cast<int>(Keys); ++k)
					if (m_Sustained[k])
					{
						m_Sustained[k] = 0;
						UpdateKey(k);
					}
			break;

		case 90: // Pedal coupler (manual stops on the pedal)
			SetCoupler(nValue >= 64);
			break;

		case 91:
			SetReverb(nValue);
			break;

		case 120:
		case 123:
			AllNotesOff();
			break;

		case 121: // Reset all controllers
			m_nVolume = 1.0f;
			SetSwell(127);
			SetTremulant(false);
			m_bSustain = false;
			break;

		default:
			break;
	}
}

void CAeolusCore::ProcessPeriod()
{
	float W[Period], X[Period], Y[Period], Z[Period], R[Period];
	std::memset(W, 0, sizeof(W));
	std::memset(X, 0, sizeof(X));
	std::memset(Y, 0, sizeof(Y));
	std::memset(Z, 0, sizeof(Z));
	std::memset(R, 0, sizeof(R));

	for (Division* pDivision : m_pDivisions)
		pDivision->process();

	// Dry signal of the pipes (4 channels of MIXLEN * PERIOD in the section buffer)
	float nDry = 0.0f;
	for (Asection* pSection : m_pSections)
	{
		const float* p = pSection->get_wptr();
		for (unsigned c = 0; c < 4; ++c)
			for (unsigned i = 0; i < Period; ++i)
			{
				const float nAbs = std::fabs(p[c * MIXLEN * PERIOD + i]);
				if (nAbs > nDry)
					nDry = nAbs;
			}
	}
	m_bSounding = nDry > 1e-5f;

	for (Asection* pSection : m_pSections)
		pSection->process(Volume, W, X, Y, R);
	m_pReverb->process(Period, Volume, R, W, X, Y, Z);

	// Smooth volume changes (CC 7, registration level) over one period
	const float nTarget = m_nVolume * m_nVolume * m_nRegGain;
	const float nStep = (nTarget - m_nOutputGain) / Period;
	float nGain = m_nOutputGain;
	for (unsigned i = 0; i < Period; ++i)
	{
		nGain += nStep;
		const float nMid = W[i] + StereoPosition * X[i];
		m_Block[i * 2] = nGain * (nMid + Y[i]);
		m_Block[i * 2 + 1] = nGain * (nMid - Y[i]);
	}
	m_nOutputGain = nTarget;
}

void CAeolusCore::Render(float* pOutBuffer, size_t nFrames)
{
	if (!m_pReverb || !m_pRanks[Stops - 1])
	{
		std::memset(pOutBuffer, 0, nFrames * 2 * sizeof(float));
		return;
	}

	EnableFlushToZero();

	while (nFrames)
	{
		if (m_nBlockPos == Period)
		{
			ProcessPeriod();
			m_nBlockPos = 0;
		}

		const size_t nCount = nFrames < Period - m_nBlockPos ? nFrames : Period - m_nBlockPos;
		std::memcpy(pOutBuffer, m_Block + m_nBlockPos * 2, nCount * 2 * sizeof(float));
		pOutBuffer += nCount * 2;
		m_nBlockPos += nCount;
		nFrames -= nCount;
	}
}
