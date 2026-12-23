//
// jvpicocore.cpp
//
// ACRSynth: JV-880 instrument of the Pico engine, see jvpicocore.h. MIDI
// dispatch follows PicoFaceJV's JV_Midi.cpp / JV_Bridge.cpp.
//
// This file is part of ACRSynth (mt32-pi fork), GPLv3+.
//

#include "synth/jvpico/jvpicocore.h"

#include <cmath>
#include <cstdio>
#include <cstring>
#include <new>

#include "jv_calibration.h"
#include "jv_engine/jv_engine.h"
#include "jv_tone_map.h"

static_assert(CJVPicoCore::MaxVoices == jv::kMaxVoices, "voice count");
static_assert(CJVPicoCore::NativeRate == 32000, "PicoFaceJV is calibrated at 32 kHz");

namespace
{
	constexpr double Pi = 3.14159265358979323846;
	constexpr double KaiserBeta = 7.0;
	constexpr double CutoffFactor = 0.90;

	// Pořadí variant -> banka enginu (0 = User/Internal, 1 = A, 2 = B)
	constexpr int EngineBank[CJVPicoCore::Banks] = {1, 2, 0};
	constexpr uint32_t BankOffset[CJVPicoCore::Banks] = {JV_BANK_A, JV_BANK_B, JV_BANK_USER};
	constexpr char BankLetter[CJVPicoCore::Banks] = {'A', 'B', 'I'};
	constexpr const char* BankName[CJVPicoCore::Banks] = {"Preset A", "Preset B", "Internal"};

	// Knoby: CC a bajt tónu (jv_tone_map.h); rezonance má v bitu 7 režim
	constexpr uint8_t KnobCC[5] = {74, 71, 73, 75, 72};
	constexpr unsigned KnobOffset[5] = {52, 53, 74, 76, 80};

	// Rozšifrování wave ROM (permutace adresních a datových bitů, jako
	// tools/jv_extract/jv_rom.py); adresa se skládá ze dvou 10bitových půlek
	constexpr int AddrPerm[20] = {2, 0, 3, 4, 1, 9, 13, 10, 18, 17, 6, 15, 11, 16, 8, 5, 12, 7, 14, 19};
	constexpr int DataPerm[8] = {2, 0, 4, 5, 7, 6, 3, 1};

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

	// Rom2 jiné verze má tabulky jinde: názvy všech patchů musí být čitelné
	bool PatchNamesValid(const uint8_t* pRom2)
	{
		for (unsigned b = 0; b < CJVPicoCore::Banks; ++b)
			for (unsigned p = 0; p < CJVPicoCore::Patches; ++p)
			{
				const uint8_t* pName = pRom2 + BankOffset[b] + p * JV_PATCH_SIZE;
				for (unsigned i = 0; i < 12; ++i)
					if (pName[i] < 0x20 || pName[i] >= 0x7F)
						return false;
			}
		return true;
	}
}

CJVPicoCore::CJVPicoCore(unsigned nSampleRate)
	: m_nSampleRate(nSampleRate),
	  m_pEngine(nullptr),
	  m_pRom2(nullptr),
	  m_pWave(nullptr),
	  m_nBank(0),
	  m_nPatch(0),
	  m_nBankMsb(0),
	  m_bSustain(false),
	  m_nRpnMsb(0x7F),
	  m_nRpnLsb(0x7F),
	  m_nBendOverride(-1),
	  m_nBend(0),
	  m_nRpnCents(0.0f),
	  m_nFineCents(0.0f),
	  m_nCoarseCents(0.0f),
	  m_nRevScale(1.0f),
	  m_nChoScale(1.0f),
	  m_nMidiGain(1.0f),
	  m_nPanL(1.0f),
	  m_nPanR(1.0f),
	  m_nFill(0),
	  m_nPos(0),
	  m_nStep(0),
	  m_nNativePos(NativeBlock)
{
	memset(m_PatchOrig, 0, sizeof(m_PatchOrig));
	memset(m_Knob, 64, sizeof(m_Knob));
	memset(m_PedalHeld, 0, sizeof(m_PedalHeld));
}

CJVPicoCore::~CJVPicoCore()
{
	delete m_pEngine;
	delete[] m_pWave;
	delete[] m_pRom2;
}

const char* CJVPicoCore::Initialize(const uint8_t* pRom2)
{
	if (!PatchNamesValid(pRom2))
		return "Unknown jv880_rom2";

	m_pRom2 = new (std::nothrow) uint8_t[Rom2Size];
	m_pWave = new (std::nothrow) uint8_t[2 * WaveRomSize];
	m_pEngine = new (std::nothrow) jv::Engine;
	if (!m_pRom2 || !m_pWave || !m_pEngine)
		return "Out of memory";
	memcpy(m_pRom2, pRom2, Rom2Size);
	memset(m_pWave, 0, 2 * WaveRomSize);

	const jv::RomView Rom{m_pWave, 2 * WaveRomSize, m_pRom2, Rom2Size};
	if (!m_pEngine->init(Rom, NativeRate))
		return "Engine init failed";

	InitResampler();
	ResetControllers();
	SelectPatch(0, 0);
	return nullptr;
}

bool CJVPicoCore::LoadWaveRom(unsigned nIndex, const uint8_t* pScrambled)
{
	if (!m_pWave || nIndex > 1)
		return false;

	uint8_t DataMap[256];
	for (unsigned v = 0; v < 256; ++v)
	{
		unsigned d = 0;
		for (unsigned j = 0; j < 8; ++j)
			if (v & (1u << DataPerm[j]))
				d |= 1u << j;
		DataMap[v] = static_cast<uint8_t>(d);
	}

	// Permutace dolních 20 bitů adresy = OR permutací obou 10bitových půlek
	uint32_t* pLow = new (std::nothrow) uint32_t[2 * 1024];
	if (!pLow)
		return false;
	uint32_t* pHigh = pLow + 1024;
	for (unsigned i = 0; i < 1024; ++i)
	{
		uint32_t a = 0, b = 0;
		for (unsigned j = 0; j < 10; ++j)
			if (i & (1u << j))
			{
				a |= 1u << AddrPerm[j];
				b |= 1u << AddrPerm[j + 10];
			}
		pLow[i] = a;
		pHigh[i] = b;
	}

	uint8_t* pDest = m_pWave + nIndex * WaveRomSize;
	for (uint32_t i = 0; i < WaveRomSize; ++i)
	{
		const uint32_t a = (i & ~0xFFFFFu) | pLow[i & 0x3FF] | pHigh[(i >> 10) & 0x3FF];
		pDest[i] = DataMap[pScrambled[a]];
	}
	delete[] pLow;
	return true;
}

uint8_t* CJVPicoCore::PatchData(unsigned nBank, unsigned nPatch) const
{
	return m_pRom2 + BankOffset[nBank] + nPatch * JV_PATCH_SIZE;
}

void CJVPicoCore::RestorePatch()
{
	memcpy(PatchData(m_nBank, m_nPatch), m_PatchOrig, PatchSize);
}

void CJVPicoCore::ApplyKnobs()
{
	uint8_t* pPatch = PatchData(m_nBank, m_nPatch);
	for (unsigned t = 0; t < 4; ++t)
	{
		uint8_t* pTone = pPatch + JV_TONE_OFFSET + t * JV_TONE_SIZE;
		const uint8_t* pOrig = m_PatchOrig + JV_TONE_OFFSET + t * JV_TONE_SIZE;
		for (unsigned k = 0; k < 5; ++k)
		{
			const unsigned nOff = KnobOffset[k];
			const uint8_t nKeep = nOff == 53 ? (pOrig[nOff] & 0x80) : 0;
			int nValue = (pOrig[nOff] & 0x7F) + m_Knob[k] - 64;
			nValue = nValue < 0 ? 0 : nValue > 127 ? 127 : nValue;
			pTone[nOff] = static_cast<uint8_t>(nKeep | nValue);
		}
	}
}

void CJVPicoCore::SelectPatch(unsigned nBank, unsigned nPatch)
{
	if (!m_pEngine || nBank >= Banks || nPatch >= Patches)
		return;

	// Změna patche na JV-880 umlčí klávesy (hlasy si tóny kopírují při note-on)
	m_pEngine->allNotesOff();
	if (m_PatchOrig[0]) // název je po prvním výběru neprázdný (ověřeno v Initialize)
		RestorePatch();
	m_nBank = nBank;
	m_nPatch = nPatch;
	memcpy(m_PatchOrig, PatchData(nBank, nPatch), PatchSize);
	ApplyKnobs();
	m_pEngine->selectPatch(EngineBank[nBank], static_cast<int>(nPatch));
	UpdatePitch(); // nový patch může mít jiný rozsah pitch bendu
}

const char* CJVPicoCore::GetBankName(unsigned nBank)
{
	return nBank < Banks ? BankName[nBank] : "";
}

void CJVPicoCore::GetPatchName(unsigned nBank, unsigned nPatch, char* pBuffer, size_t nSize) const
{
	if (!nSize)
		return;
	if (!m_pRom2 || nBank >= Banks || nPatch >= Patches)
	{
		pBuffer[0] = '\0';
		return;
	}
	// Název z původní ROM (knoby název nemění)
	const uint8_t* pName = m_pRom2 + BankOffset[nBank] + nPatch * JV_PATCH_SIZE;
	char Name[13];
	memcpy(Name, pName, 12);
	Name[12] = '\0';
	for (int i = 11; i >= 0 && Name[i] == ' '; --i)
		Name[i] = '\0';
	snprintf(pBuffer, nSize, "%c%u%u %s", BankLetter[nBank], nPatch / 8 + 1, nPatch % 8 + 1, Name);
}

void CJVPicoCore::SetVoices(unsigned nVoices)
{
	if (m_pEngine)
		m_pEngine->setVoiceLimit(static_cast<int>(nVoices));
}

unsigned CJVPicoCore::GetVoices() const
{
	return m_pEngine ? static_cast<unsigned>(m_pEngine->voiceLimit()) : 0;
}

unsigned CJVPicoCore::GetActiveVoices() const
{
	return m_pEngine ? static_cast<unsigned>(m_pEngine->activeVoices()) : 0;
}

void CJVPicoCore::UpdatePitch()
{
	float nSemis;
	if (m_nBendOverride >= 0)
		nSemis = static_cast<float>(m_nBendOverride);
	else
		nSemis = m_nBend >= 0 ? static_cast<float>(m_pEngine->bendUpSemis()) : -static_cast<float>(m_pEngine->bendDownSemis());
	const float nRatio = std::pow(2.0f, (m_nBend / 8192.0f) * nSemis / 12.0f);
	m_pEngine->setPitchTrim(nRatio * std::pow(2.0f, m_nRpnCents / 1200.0f));
}

void CJVPicoCore::ResetControllers()
{
	m_pEngine->modWheel(0);
	m_pEngine->expression(0);
	m_pEngine->aftertouch(0);
	m_nBend = 0;
	m_nMidiGain = 1.0f;
	m_nPanL = m_nPanR = 1.0f;
	m_nRevScale = m_nChoScale = 1.0f;
	m_pEngine->setSendScale(1.0f, 1.0f);
	m_pEngine->setPortaSwitchOverride(-1);
	m_pEngine->setPortaTimeOverride(-1);
	m_nRpnMsb = m_nRpnLsb = 0x7F;
	UpdatePitch();
}

void CJVPicoCore::NoteOff(uint8_t nNote)
{
	if (m_bSustain)
		m_PedalHeld[nNote >> 5] |= 1u << (nNote & 31);
	else
		m_pEngine->noteOff(nNote);
}

void CJVPicoCore::ControlChange(uint8_t nController, uint8_t nValue)
{
	for (unsigned k = 0; k < 5; ++k)
		if (nController == KnobCC[k])
		{
			m_Knob[k] = nValue;
			ApplyKnobs();
			return;
		}

	switch (nController)
	{
		case 0:
			m_nBankMsb = nValue;
			break;
		case 1:
			m_pEngine->modWheel(nValue);
			break;
		case 5:
			m_pEngine->setPortaTimeOverride(nValue);
			break;
		case 7:
		{
			// Zákon úrovně tónu JV-880 (JV_Bridge::setMidiVolume)
			if (nValue == 0)
			{
				m_nMidiGain = 0.0f;
				break;
			}
			const float x = nValue * 0.25f;
			const int i = static_cast<int>(x);
			const float nDb = i >= 31 ? JV_TVA_LEVEL_DB[31]
			                          : JV_TVA_LEVEL_DB[i] + (JV_TVA_LEVEL_DB[i + 1] - JV_TVA_LEVEL_DB[i]) * (x - i);
			m_nMidiGain = nDb <= -200.0f ? 0.0f : std::pow(10.0f, nDb / 20.0f);
			break;
		}
		case 10:
		{
			// Konstantní výkon, 64 = střed
			const float a = nValue * (1.5707963f / 127.0f);
			m_nPanL = std::cos(a) * 1.41421356f;
			m_nPanR = std::sin(a) * 1.41421356f;
			break;
		}
		case 11:
			m_pEngine->expression(nValue);
			break;
		case 64:
			m_bSustain = nValue >= 64;
			if (!m_bSustain)
			{
				for (unsigned n = 0; n < 128; ++n)
					if (m_PedalHeld[n >> 5] & (1u << (n & 31)))
						m_pEngine->noteOff(static_cast<uint8_t>(n));
				memset(m_PedalHeld, 0, sizeof(m_PedalHeld));
			}
			break;
		case 65:
			m_pEngine->setPortaSwitchOverride(nValue >= 64 ? 1 : 0);
			break;
		case 91:
			m_nRevScale = nValue / 127.0f;
			m_pEngine->setSendScale(m_nRevScale, m_nChoScale);
			break;
		case 93:
			m_nChoScale = nValue / 127.0f;
			m_pEngine->setSendScale(m_nRevScale, m_nChoScale);
			break;
		case 101:
			m_nRpnMsb = nValue;
			m_nRpnLsb = 0;
			break;
		case 100:
			m_nRpnLsb = nValue;
			break;
		case 6:
			if (m_nRpnMsb != 0)
				break;
			if (m_nRpnLsb == 0)
				m_nBendOverride = nValue > 12 ? 12 : nValue;
			else if (m_nRpnLsb == 1)
				m_nFineCents = (nValue - 64.0f) * (100.0f / 64.0f);
			else if (m_nRpnLsb == 2)
				m_nCoarseCents = (nValue - 64.0f) * 100.0f;
			else
				break;
			m_nRpnCents = m_nFineCents + m_nCoarseCents;
			UpdatePitch();
			break;
		case 120:
		case 123:
			m_bSustain = false;
			memset(m_PedalHeld, 0, sizeof(m_PedalHeld));
			m_pEngine->allNotesOff();
			break;
		case 121:
			ResetControllers();
			break;
		case 124:
		case 125:
			m_pEngine->allNotesOff();
			break;
		case 126: // mono = SOLO JV-880 bez ohledu na patch
			m_pEngine->allNotesOff();
			m_pEngine->setMonoOverride(1);
			break;
		case 127:
			m_pEngine->allNotesOff();
			m_pEngine->setMonoOverride(-1);
			break;
		default:
			break;
	}
}

void CJVPicoCore::ShortMessage(uint32_t nMessage)
{
	if (!m_pEngine)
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
			if (nData2 == 0)
				NoteOff(nData1);
			else
			{
				m_PedalHeld[nData1 >> 5] &= ~(1u << (nData1 & 31));
				m_pEngine->noteOn(nData1, nData2);
			}
			break;
		case 0xB0:
			ControlChange(nData1, nData2);
			break;
		case 0xC0:
			// CC 0 = 80: vnitřní banka (0-63), jinak presety A (0-63) a B (64-127)
			if (m_nBankMsb == 80)
			{
				if (nData1 < Patches)
					SelectPatch(2, nData1);
			}
			else
				SelectPatch(nData1 < Patches ? 0 : 1, nData1 & 63);
			break;
		case 0xD0:
			m_pEngine->aftertouch(nData1);
			break;
		case 0xE0:
			m_nBend = static_cast<int>((nData2 << 7) | nData1) - 8192;
			UpdatePitch();
			break;
		default:
			break;
	}
}

void CJVPicoCore::AllSoundOff()
{
	if (!m_pEngine)
		return;
	m_bSustain = false;
	memset(m_PedalHeld, 0, sizeof(m_PedalHeld));
	m_pEngine->allNotesOff();
}

void CJVPicoCore::InitResampler()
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

void CJVPicoCore::RenderNative()
{
	m_pEngine->render(m_NativeL, m_NativeR, NativeBlock);
	m_nNativePos = 0;
}

void CJVPicoCore::Render(float* pOut, size_t nFrames)
{
	if (!m_pEngine)
	{
		memset(pOut, 0, nFrames * 2 * sizeof(float));
		return;
	}

	constexpr unsigned H = Taps / 2;
	const float nGainL = m_nMidiGain * m_nPanL;
	const float nGainR = m_nMidiGain * m_nPanR;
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
		*pOut++ = yl * nGainL;
		*pOut++ = yr * nGainR;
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
