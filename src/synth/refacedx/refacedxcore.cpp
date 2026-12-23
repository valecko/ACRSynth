//
// refacedxcore.cpp
//
// ACRSynth: reface DX instrument of the Pico engine, see refacedxcore.h. The
// audio path follows PicoFaceDX's DX_Synth_Bridge::fill_buffer_i32 (engine
// block of 64 samples, then the two effect slots), MIDI follows midi_reface.cpp.
// Překládá se s -std=gnu++17 (hlavičky PicoFaceDX jsou C++17).
//
// This file is part of ACRSynth (mt32-pi fork), GPLv3+.
//

#include "synth/refacedx/refacedxcore.h"

#include <cmath>
#include <cstdio>
#include <cstring>
#include <new>

#if defined(__SSE__) || defined(__x86_64__)
#include <xmmintrin.h>
#endif

// Pořadí jako DX_Synth_Bridge.h: RDX_Synth.h přináší dx_engine_config.h (SAMPLE_RATE)
#include "dx_engine/RDX_Synth.h"
#include "dx_engine/DX_FXHost.h"
#include "presets.h"

static_assert(CRefaceDXCore::NativeRate == SAMPLE_RATE, "PicoFaceDX runs at 44.1 kHz");
static_assert(CRefaceDXCore::Voices == MAX_VOICES, "voice count");
static_assert(CRefaceDXCore::FactoryCount == DX_NPRESETS, "factory bank");
static_assert(sizeof(RDX_Patch) == 38 + 4 * 28, "reface DX voice layout");

namespace
{
	constexpr double Pi = 3.14159265358979323846;
	constexpr double KaiserBeta = 7.0;
	constexpr double CutoffFactor = 0.90;

	// CC reface DX pro výstupní úroveň OP1-4; +1 zpětná vazba, +2 typ, +4 hrubé ladění
	constexpr uint8_t OperatorCC[4] = {85, 102, 108, 114};

	// Zpětná vazba operátorů a efekty doznívají do denormálních čísel (PicoFaceDX
	// zapíná FTZ při startu RP2350); Circle nechává FPCR.FZ vypnuté – flush-to-zero
	// na vlákně / jádru renderu, jako jádro Prophet VS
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

	double BesselI0(double x)
	{
		double nSum = 1.0, nTerm = 1.0;
		for (int k = 1; k < 30; ++k)
		{
			nTerm *= (x / (2.0 * k)) * (x / (2.0 * k));
			nSum += nTerm;
		}
		return nSum;
	}

	// Hlasy ze zpráv bulk dump reface DX (F0 43 0n 7F 1C bh bl 05 aH aM aL data
	// cs F7): hlavička 0E, common 30 (38 B), operátory 31 0-3 (28 B), patička 0F.
	// Hlas se počítá jen s common a všemi čtyřmi operátory. pOut = nullptr jen počítá.
	unsigned ParseVoices(const uint8_t* pData, size_t nSize, RDX_Patch* pOut, unsigned nMax)
	{
		RDX_Patch Voice;
		memset(&Voice, 0, sizeof(Voice));
		bool bCommon = false;
		unsigned nOps = 0;
		unsigned nCount = 0;

		size_t i = 0;
		while (i < nSize && nCount < nMax)
		{
			if (pData[i] != 0xF0)
			{
				++i;
				continue;
			}
			size_t j = i + 1;
			while (j < nSize && pData[j] != 0xF7)
				++j;
			if (j >= nSize)
				break;

			const uint8_t* pMsg = pData + i;
			const size_t nLen = j - i + 1;
			i = j + 1;
			if (nLen < 13 || pMsg[1] != 0x43 || (pMsg[2] & 0xF0) != 0x00 || pMsg[3] != 0x7F || pMsg[4] != 0x1C)
				continue;
			const unsigned nBytes = (pMsg[5] << 7) | pMsg[6];
			const uint8_t* pBlock = pMsg + 7;
			if (7 + nBytes + 2 != nLen || pBlock[0] != 0x05 || rdxSyxChecksum(pBlock, nBytes) != pMsg[7 + nBytes])
				continue;

			const uint8_t nAddr = pBlock[1];
			if (nAddr == 0x0E)
			{
				bCommon = false;
				nOps = 0;
			}
			else if (nAddr == 0x30 && nBytes == 4 + sizeof(RDX_Common))
			{
				memcpy(&Voice.common, pBlock + 4, sizeof(RDX_Common));
				bCommon = true;
			}
			else if (nAddr == 0x31 && nBytes == 4 + sizeof(RDX_OpParams) && pBlock[2] < 4)
			{
				memcpy(&Voice.ops[pBlock[2]], pBlock + 4, sizeof(RDX_OpParams));
				nOps |= 1u << pBlock[2];
			}
			else if (nAddr == 0x0F)
			{
				if (bCommon && nOps == 0x0F)
				{
					if (pOut)
						pOut[nCount] = Voice;
					++nCount;
				}
				bCommon = false;
				nOps = 0;
			}
		}
		return nCount;
	}
}

CRefaceDXCore::CRefaceDXCore(unsigned nSampleRate)
	: m_nSampleRate(nSampleRate),
	  m_pSynth(nullptr),
	  m_pFX(nullptr),
	  m_pBank(nullptr),
	  m_nBankSize(0),
	  m_nPreset(0),
	  m_nFill(0),
	  m_nPos(0),
	  m_nStep(0),
	  m_nNativePos(NativeBlock)
{
}

CRefaceDXCore::~CRefaceDXCore()
{
	delete m_pSynth;
	delete m_pFX;
	delete[] m_pBank;
}

const char* CRefaceDXCore::Initialize()
{
	if (!m_nSampleRate)
		return "Bad sample rate";

	m_pSynth = new (std::nothrow) RDX_Synth();
	m_pFX = new (std::nothrow) DX_FXHost();
	m_pBank = new (std::nothrow) RDX_Patch[MaxBankVoices];
	if (!m_pSynth || !m_pFX || !m_pBank)
		return "Out of memory";

	// Stav enginu je globální (RDX_State): ovladače z dřívějšího použití nástroje
	// (sustain, hlasitost, pitch bend) vrátit na výchozí hodnoty
	RDX_State::getState().controls = RDX_Controls();

	m_pSynth->init();
	m_pFX->init(static_cast<float>(NativeRate));
	InitResampler();
	LoadFactory();
	return nullptr;
}

void CRefaceDXCore::LoadFactory()
{
	for (unsigned i = 0; i < FactoryCount; ++i)
		m_pBank[i] = dxPresets[i].patch;
	m_nBankSize = FactoryCount;
	SelectPreset(0);
}

const char* CRefaceDXCore::LoadBank(const uint8_t* pData, size_t nSize)
{
	if (!ParseVoices(pData, nSize, nullptr, MaxBankVoices))
		return "No reface DX voice";
	m_nBankSize = ParseVoices(pData, nSize, m_pBank, MaxBankVoices);
	SelectPreset(0);
	return nullptr;
}

unsigned CRefaceDXCore::CountVoices(const uint8_t* pData, size_t nSize)
{
	return ParseVoices(pData, nSize, nullptr, MaxBankVoices);
}

void CRefaceDXCore::GetPresetName(unsigned nIndex, char* pBuffer, size_t nSize) const
{
	if (!nSize)
		return;
	if (nIndex >= m_nBankSize)
	{
		pBuffer[0] = '\0';
		return;
	}

	// Název hlasu: 10 znaků, doplněný mezerami
	const uint8_t* pName = m_pBank[nIndex].common.voiceName;
	char Name[11];
	unsigned nLength = 0;
	for (; nLength < 10 && pName[nLength] >= 0x20 && pName[nLength] < 0x7F; ++nLength)
		Name[nLength] = static_cast<char>(pName[nLength]);
	while (nLength && Name[nLength - 1] == ' ')
		--nLength;
	Name[nLength] = '\0';

	snprintf(pBuffer, nSize, "%u-%u %s", nIndex / 8 + 1, nIndex % 8 + 1, Name);
}

void CRefaceDXCore::SelectPreset(unsigned nIndex)
{
	if (!m_pSynth || nIndex >= m_nBankSize)
		return;
	m_pSynth->processCC(0, 120, 0);
	m_pSynth->applyPatch(m_pBank[nIndex]);
	m_nPreset = nIndex;
}

void CRefaceDXCore::ShortMessage(uint32_t nMessage)
{
	if (!m_pSynth)
		return;

	const uint8_t nStatus = nMessage & 0xF0;
	const uint8_t nData1 = (nMessage >> 8) & 0x7F;
	const uint8_t nData2 = (nMessage >> 16) & 0x7F;

	switch (nStatus)
	{
		case 0x80:
			m_pSynth->noteOff(nData1);
			break;
		case 0x90:
			if (nData2)
				m_pSynth->noteOn(nData1, nData2);
			else
				m_pSynth->noteOff(nData1);
			break;
		case 0xB0:
			ControlChange(nData1, nData2);
			break;
		case 0xC0:
			SelectPreset(nData1);
			break;
		case 0xE0:
			m_pSynth->updatePB(0, ((nData2 << 7) | nData1) - 8192);
			break;
		default:
			break;
	}
}

void CRefaceDXCore::ControlChange(uint8_t nController, uint8_t nValue)
{
	if (nController >= 12 && nController <= 15)
	{
		// Zpětná vazba ± jako táhlo reface DX: 64 = žádná, nahoru pila, dolů obdélník
		const uint8_t nCC = OperatorCC[nController - 12];
		const int nOffset = nValue - 64;
		const int nAmount = nOffset >= 0 ? nOffset * 127 / 63 : -nOffset * 127 / 64;
		m_pSynth->processCC(0, nCC + 1, static_cast<uint8_t>(nAmount > 127 ? 127 : nAmount));
		m_pSynth->processCC(0, nCC + 2, nOffset < 0 ? RDX_FB_SQUARE : RDX_FB_SAW);
	}
	else if (nController >= 16 && nController <= 19)
		// Hrubé ladění (poměr 0-31, 0 = 0,5), celý rozsah knobu
		m_pSynth->processCC(0, OperatorCC[nController - 16] + 4, nValue / 4);
	else if (nController == 121)
	{
		// Reset All Controllers podle Data List reface DX (midi_reface.cpp)
		m_pSynth->updatePB(0, 0);
		m_pSynth->processCC(0, 1, 0);
		m_pSynth->processCC(0, 11, 127);
		m_pSynth->processCC(0, 64, 0);
	}
	else
		m_pSynth->processCC(0, nController, nValue);
}

void CRefaceDXCore::AllSoundOff()
{
	if (!m_pSynth)
		return;
	m_pSynth->processCC(0, 64, 0);
	m_pSynth->processCC(0, 120, 0);
}

unsigned CRefaceDXCore::GetActiveVoices() const
{
	if (!m_pSynth)
		return 0;
	unsigned nCount = 0;
	for (unsigned i = 0; i < Voices; ++i)
		if (m_pSynth->getVoice(i).isActive())
			++nCount;
	return nCount;
}

unsigned CRefaceDXCore::GetAlgorithm() const
{
	return m_pSynth ? m_pSynth->currentPatch().common.algorithm : 0;
}

void CRefaceDXCore::InitResampler()
{
	const double nIn = NativeRate, nOut = m_nSampleRate;
	const double nCutoff = CutoffFactor * (nIn < nOut ? nIn : nOut) / nIn / 2.0;
	const double nHalf = Taps / 2;
	const double nNorm = BesselI0(KaiserBeta);

	for (unsigned p = 0; p <= Phases; ++p)
	{
		const double f = static_cast<double>(p) / Phases;
		double nSum = 0.0;
		double Coef[Taps];
		for (unsigned k = 0; k < Taps; ++k)
		{
			const double x = (static_cast<double>(k) - (nHalf - 1)) - f;
			const double a = 2.0 * nCutoff * x;
			const double nSinc = std::fabs(a) < 1e-9 ? 1.0 : std::sin(Pi * a) / (Pi * a);
			const double w = x / nHalf;
			const double nWin = std::fabs(w) >= 1.0 ? 0.0 : BesselI0(KaiserBeta * std::sqrt(1.0 - w * w)) / nNorm;
			Coef[k] = nSinc * nWin;
			nSum += Coef[k];
		}
		for (unsigned k = 0; k < Taps; ++k)
			m_Coef[p][k] = static_cast<float>(Coef[k] / nSum);
	}

	memset(m_InL, 0, sizeof(m_InL));
	memset(m_InR, 0, sizeof(m_InR));
	m_nFill = Taps / 2 - 1;
	m_nPos = static_cast<uint64_t>(Taps / 2 - 1) << 32;
	m_nStep = (static_cast<uint64_t>(NativeRate) << 32) / m_nSampleRate;
	m_nNativePos = NativeBlock;
}

void CRefaceDXCore::RenderNative()
{
	// Jako DX_Synth_Bridge::fill_buffer_i32: parametry jednoho hlasu za blok,
	// hlasy, pak dva sloty efektů (soft clip a hlasitost dělá obal)
	m_pSynth->updateCache();
	m_pSynth->renderAudioBlock(m_NativeL, m_NativeR, NativeBlock);
	m_pFX->process(m_NativeL, m_NativeR, NativeBlock);
	m_nNativePos = 0;
}

void CRefaceDXCore::Render(float* pOut, size_t nFrames)
{
	if (!m_pSynth)
	{
		memset(pOut, 0, nFrames * 2 * sizeof(float));
		return;
	}

	EnableFlushToZero();
	constexpr unsigned H = Taps / 2;
	for (size_t f = 0; f < nFrames; ++f)
	{
		const unsigned i = static_cast<unsigned>(m_nPos >> 32);
		while (i + H >= m_nFill)
		{
			if (m_nNativePos >= NativeBlock)
				RenderNative();
			m_InL[m_nFill] = m_NativeL[m_nNativePos];
			m_InR[m_nFill] = m_NativeR[m_nNativePos];
			++m_nNativePos;
			++m_nFill;
		}

		const uint32_t nFrac = static_cast<uint32_t>(m_nPos);
		const unsigned p = nFrac >> 24;
		const float w = static_cast<float>((nFrac >> 8) & 0xFFFF) * (1.0f / 65536.0f);
		const float* c0 = m_Coef[p];
		const float* c1 = m_Coef[p + 1];
		const float* xl = &m_InL[i - (H - 1)];
		const float* xr = &m_InR[i - (H - 1)];
		float yl = 0.0f, yr = 0.0f;
		for (unsigned k = 0; k < Taps; ++k)
		{
			const float c = c0[k] + w * (c1[k] - c0[k]);
			yl += c * xl[k];
			yr += c * xr[k];
		}
		*pOut++ = yl;
		*pOut++ = yr;
		m_nPos += m_nStep;

		const unsigned nUsed = static_cast<unsigned>(m_nPos >> 32);
		if (nUsed >= H + 32)
		{
			const unsigned nDrop = nUsed - (H - 1);
			const unsigned nKeep = m_nFill - nDrop;
			memmove(m_InL, m_InL + nDrop, nKeep * sizeof(float));
			memmove(m_InR, m_InR + nDrop, nKeep * sizeof(float));
			m_nFill = nKeep;
			m_nPos -= static_cast<uint64_t>(nDrop) << 32;
		}
	}
}
