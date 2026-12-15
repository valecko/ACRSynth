//
// homekeyscore.cpp
//
// ACRSynth: engine Home Keys – domácí klávesy Casio (GT913) a Yamaha (HD6301,
// GEW7), emulace z MAME (viz include/synth/homekeys/homekeyscore.h).
// Společná část: tabulka modelů, start stroje, převzorkování.
//
// This file is part of ACRSynth (mt32-pi fork), GPLv3+.
//

#include "synth/homekeys/homekeyscore.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

#include <new>

#include "synth/homekeys/homekeysmachine.h"
#include "synth/homekeys/homekeysnames.h"

namespace
{
	constexpr double Pi = 3.14159265358979323846;
	constexpr double KaiserBeta = 8.0;
	constexpr double CutoffFactor = 0.45; // mezní kmitočet = 0,45 × nižší z kmitočtů
	constexpr float DCPole = 0.9995f;
	constexpr float SampleScale = 1.0f / 32768.0f;

	using TModel = CHomeKeysCore::TModel;

	// Tabulka modelů (ROM_START a machine config v MAME casio/ctk551.cpp,
	// yamaha/ympsr11.cpp, yamaha/ympss170.cpp); Yamaha: nXtal = krystal CPU
	const CHomeKeysCore::TModelInfo Models[CHomeKeysCore::ModelCount] = {
		{"ctk551", "CTK-551", "msm538002e-t6gs.lsi2",      "ctk551.lsi2",   0x100000, 0x66FC34CD, 30000000, 2000, HomeKeysNames::CTK551Count},
		{"ctk601", "CTK-601", "mx23c1610mc-12ca62.lsi3",   "ctk601.lsi3",   0x200000, 0x23AE6AB1, 30000000, 1997, HomeKeysNames::CTK601Count},
		{"ctk630", "CTK-630", "mx23c1610mc-12ca20.lsi104", "ctk630.lsi104", 0x200000, 0x69EBC7E5, 20000000, 1995, HomeKeysNames::CTK630Count},
		{"ctk530", "CTK-530", "mx23c8100pc-12ca19.lsi102", "ctk530.lsi102", 0x100000, 0x961BFF85, 20000000, 1995, HomeKeysNames::CTK530Count},
		{"ap10",   "AP-10",   "mx23c8100mc-12ca17.lsi303", "ap10.lsi303",   0x100000, 0x39CAA214, 24000000, 1995, HomeKeysNames::AP10Count},
		{"psr11",  "PSR-11",  "yamaha6301y0a72.ic1",       "yamaha6301y0a72.ic1",  0x4000, 0x83937C8A, 3579545, 1986, HomeKeysNames::PSR11Count},
		{"pss170", "PSS-170", "xc194a0_31y0b61p.ic1",      "xc194a0_31y0b61p.ic1", 0x4000, 0xB7601A8F, 4000000, 1986, HomeKeysNames::PSS170Count},
		{"psr150", "PSR-150", "xl561a00.ic4",              "xl561a00.ic4",        0x80000, 0xCCB11CCF, 8000000, 1992, HomeKeysNames::PSR150Count},
		{"psr110", "PSR-110", "xm041a00.ic2",              "xm041a00.ic2",         0x80000, 0xB2DB9672, 8000000, 1993, HomeKeysNames::PSR110Count},
		{"psr75",  "PSR-75",  "xl437a00.ic4",              "xl437a00.ic4",         0x40000, 0x75FBA08F, 8000000, 1992, HomeKeysNames::PSR75Count},
		{"psr180", "PSR-180", "xp687a00.ic6",              "xp687a00.ic6",         0x80000, 0xDF3A568D, 8000000, 1994, HomeKeysNames::PSR180Count},
		{"psr76",  "PSR-76",  "xp686a00.ic6",              "xp686a00.ic6",         0x80000, 0x0D5299FC, 8000000, 1994, HomeKeysNames::PSR76Count},
		{"pss12",  "PSS-12",  "xp598a00.ic2",              "xp598a00.ic2",         0x40000, 0x7E05F1CB, 8000000, 1994, HomeKeysNames::PSS12Count},
		{"pss6",   "PSS-6",   "xp733a00.ic2",              "xp733a00.ic2",         0x20000, 0x5A7AD160, 8000000, 1994, HomeKeysNames::PSS6Count},
		{"psr190", "PSR-190", "xr814100.ic6",              "xr814100.ic6",         0x80000, 0x91743A1D, 8000000, 1996, HomeKeysNames::PSR190Count},
		{"psr78",  "PSR-78",  "xr813100.ic6",              "xr813100.ic6",         0x80000, 0xCF1B959C, 8000000, 1996, HomeKeysNames::PSR78Count},
	};

	double BesselI0(double x)
	{
		double nSum = 1.0, nTerm = 1.0;
		const double y = x * x / 4.0;
		for (int k = 1; k < 50; ++k)
		{
			nTerm *= y / (static_cast<double>(k) * k);
			nSum += nTerm;
			if (nTerm < 1e-12 * nSum)
				break;
		}
		return nSum;
	}
}

CHomeKeysCore::CHomeKeysCore(unsigned nSampleRate)
	: m_nSampleRate(nSampleRate ? nSampleRate : 48000),
	  m_Model(TModel::CTK551),
	  m_pRom(nullptr),
	  m_nRomSize(0),
	  m_pMachine(nullptr),
	  m_nBootMillis(0)
{
	InitResampler(30000000.0 / 208.0);
}

CHomeKeysCore::~CHomeKeysCore()
{
	delete m_pMachine;
	delete[] m_pRom;
}

const CHomeKeysCore::TModelInfo& CHomeKeysCore::GetModelInfo(TModel Model)
{
	const size_t nIndex = static_cast<size_t>(Model);
	return Models[nIndex < ModelCount ? nIndex : 0];
}

uint32_t CHomeKeysCore::CRC32(const uint8_t* pData, size_t nSize)
{
	uint32_t nCRC = 0xFFFFFFFF;
	for (size_t i = 0; i < nSize; ++i)
	{
		nCRC ^= pData[i];
		for (int b = 0; b < 8; ++b)
			nCRC = (nCRC >> 1) ^ (0xEDB88320 & (0U - (nCRC & 1)));
	}
	return ~nCRC;
}

bool CHomeKeysCore::Start(TModel Model, const uint8_t* pRom, size_t nSize)
{
	delete m_pMachine;
	m_pMachine = nullptr;
	m_nBootMillis = 0;

	if (static_cast<size_t>(Model) >= ModelCount)
		return false;
	const TModelInfo& Info = Models[static_cast<size_t>(Model)];
	if (!pRom || nSize != Info.nRomSize)
		return false;

	// Kopie ROM zůstává po celou dobu běhu stroje (HD6301 a GEW7 z ní čtou přímo)
	if (!m_pRom || m_nRomSize != nSize)
	{
		delete[] m_pRom;
		m_nRomSize = 0;
		m_pRom = new (std::nothrow) uint8_t[nSize];
		if (!m_pRom)
			return false;
		m_nRomSize = nSize;
	}
	memcpy(m_pRom, pRom, nSize);
	m_Model = Model;

	CHomeKeysMachine* pMachine = nullptr;
	switch (Model)
	{
	case TModel::PSR11:
	case TModel::PSS170:
		pMachine = CreateHD6301Machine(Model, m_pRom, nSize);
		break;
	case TModel::PSR150:
	case TModel::PSR110:
	case TModel::PSR75:
	case TModel::PSR180:
	case TModel::PSR76:
	case TModel::PSS12:
	case TModel::PSS6:
	case TModel::PSR190:
	case TModel::PSR78:
		pMachine = CreateGEW7Machine(Model, m_pRom, nSize);
		break;
	default:
		pMachine = CreateGT913Machine(Model, m_pRom, nSize);
		break;
	}
	if (!pMachine)
		return false;

	if (!pMachine->Boot(m_nBootMillis))
	{
		delete pMachine;
		return false;
	}

	m_pMachine = pMachine;
	InitResampler(pMachine->GetNativeRate());
	return true;
}

bool CHomeKeysCore::ShortMessage(uint32_t nMessage)
{
	return m_pMachine && m_pMachine->ShortMessage(nMessage);
}

bool CHomeKeysCore::SysEx(const uint8_t* pData, size_t nSize)
{
	return m_pMachine && m_pMachine->SysEx(pData, nSize);
}

void CHomeKeysCore::AllNotesOff()
{
	if (m_pMachine)
		m_pMachine->AllNotesOff();
}

unsigned CHomeKeysCore::GetActiveVoices() const
{
	return m_pMachine ? m_pMachine->GetActiveVoices() : 0;
}

unsigned CHomeKeysCore::GetPendingMIDIBytes() const
{
	return m_pMachine ? m_pMachine->GetPendingMIDIBytes() : 0;
}

bool CHomeKeysCore::HasCrashed() const
{
	return m_pMachine && m_pMachine->HasCrashed();
}

const char* CHomeKeysCore::GetPresetName(TModel Model, unsigned nPreset)
{
	return HomeKeysNames::Get(static_cast<unsigned>(Model), nPreset);
}

// --- Převzorkování ---------------------------------------------------------

void CHomeKeysCore::InitResampler(double nNativeRate)
{
	const double nIn = nNativeRate, nOut = m_nSampleRate;
	const double nCutoff = CutoffFactor * (nIn < nOut ? nIn : nOut) / nIn; // v násobcích vstupního kmitočtu
	const double nHalf = Taps / 2;
	const double nNorm = BesselI0(KaiserBeta);

	for (unsigned p = 0; p <= Phases; ++p)
	{
		const double f = static_cast<double>(p) / Phases;
		double nSum = 0.0;
		double Coef[Taps];
		for (unsigned k = 0; k < Taps; ++k)
		{
			// vzdálenost vzorku i-(H-1)+k od výstupního času i+f
			const double x = (static_cast<double>(k) - (nHalf - 1)) - f;
			const double a = 2.0 * nCutoff * x;
			const double nSinc = fabs(a) < 1e-9 ? 1.0 : sin(Pi * a) / (Pi * a);
			const double w = x / nHalf;
			const double nWin = fabs(w) >= 1.0 ? 0.0 : BesselI0(KaiserBeta * sqrt(1.0 - w * w)) / nNorm;
			Coef[k] = nSinc * nWin;
			nSum += Coef[k];
		}
		for (unsigned k = 0; k < Taps; ++k)
			m_Coef[p][k] = static_cast<float>(Coef[k] / nSum);
	}

	memset(m_In, 0, sizeof(m_In));
	m_nFill = Taps / 2 - 1;
	m_nPos = static_cast<uint64_t>(Taps / 2 - 1) << 32;
	m_nStep = static_cast<uint64_t>(nNativeRate / m_nSampleRate * 4294967296.0);
	m_nDCIn[0] = m_nDCIn[1] = 0.0f;
	m_nDCOut[0] = m_nDCOut[1] = 0.0f;
}

// Další blok nativních vzorků: CPU poběží RunSamples vzorků (MIDI, firmware, zvuk)
void CHomeKeysCore::FillInput()
{
	unsigned nCount = RunSamples;
	if (m_nFill + nCount > InCap)
		nCount = InCap - m_nFill;

	if (!m_pMachine)
	{
		for (unsigned n = 0; n < nCount; ++n)
			m_In[0][m_nFill + n] = m_In[1][m_nFill + n] = 0.0f;
		m_nFill += nCount;
		return;
	}

	const unsigned nGot = m_pMachine->Run(m_Native, nCount);
	for (unsigned n = 0; n < nGot; ++n)
	{
		m_In[0][m_nFill + n] = m_Native[2 * n] * SampleScale;
		m_In[1][m_nFill + n] = m_Native[2 * n + 1] * SampleScale;
	}
	m_nFill += nGot;
}

void CHomeKeysCore::Render(float* pOut, size_t nFrames)
{
	constexpr unsigned H = Taps / 2;
	constexpr size_t Chunk = 256;
	while (nFrames)
	{
		const size_t nCount = nFrames < Chunk ? nFrames : Chunk;
		for (size_t f = 0; f < nCount; ++f)
		{
			const unsigned i = static_cast<unsigned>(m_nPos >> 32);
			while (i + H >= m_nFill && m_nFill < InCap)
				FillInput();

			const uint32_t nFrac = static_cast<uint32_t>(m_nPos);
			const unsigned p = nFrac >> 25; // 7 bitů = 128 fází
			const float w = static_cast<float>((nFrac >> 9) & 0xFFFF) * (1.0f / 65536.0f);
			const float* c0 = m_Coef[p];
			const float* c1 = m_Coef[p + 1];
			for (unsigned ch = 0; ch < 2; ++ch)
			{
				const float* x = &m_In[ch][i - (H - 1)];
				float y = 0.0f;
				for (unsigned k = 0; k < Taps; ++k)
					y += (c0[k] + w * (c1[k] - c0[k])) * x[k];

				// potlačení stejnosměrné složky
				const float nOut = y - m_nDCIn[ch] + DCPole * m_nDCOut[ch];
				m_nDCIn[ch] = y;
				m_nDCOut[ch] = nOut;
				*pOut++ = nOut;
			}
			m_nPos += m_nStep;
		}
		nFrames -= nCount;

		// spotřebované vstupní vzorky pryč (zůstane historie H-1)
		const unsigned i = static_cast<unsigned>(m_nPos >> 32);
		if (i > H - 1)
		{
			const unsigned nDrop = i - (H - 1);
			const unsigned nKeep = m_nFill > nDrop ? m_nFill - nDrop : 0;
			memmove(m_In[0], m_In[0] + nDrop, nKeep * sizeof(float));
			memmove(m_In[1], m_In[1] + nDrop, nKeep * sizeof(float));
			m_nFill = nKeep;
			m_nPos -= static_cast<uint64_t>(nDrop) << 32;
		}
	}
}
