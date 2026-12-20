//
// mks20core.cpp
//
// ACRSynth: jádro enginu MKS-20 (viz mks20core.h). Obsluha emulátoru podle
// rdpiano_juce/Source/PluginProcessor.cpp (giulioz/rdpiano, GPL-3): tabulky
// zvuků (offsety v ROM IC18, sada vln, vzorkovací kmitočet), handshake po
// resetu, přepnutí zvuku a parametry chorusu / tremola / středového EQ.
//
// This file is part of ACRSynth (mt32-pi fork), GPLv3+.
//

#include "synth/mks20/mks20core.h"

#include <cmath>
#include <cstring>
#include <new>

#include "synth/mks20/mcu.h"
#include "synth/mks20/spaced.h"

namespace
{
	constexpr float Pi = 3.14159265358979f;

	struct TTone
	{
		const char* pName;
		unsigned nOffset; // začátek zvuku v ROM IC18
		uint8_t nWaveSet; // 0 = A, 1 = B
		bool b32kHz;      // vzorkovací kmitočet zvuku 32 kHz (jinak 20 kHz)
	};

	// Podle rdpiano (patchToOffset, patchToRomSet, sampleRates)
	const TTone Tones[CMKS20Core::ModelCount][CMKS20Core::ToneCount] = {
		{
			{"Piano 1", 0x000000, 0, false},
			{"Piano 2", 0x008000, 0, false},
			{"Piano 3", 0x010000, 0, false},
			{"Harpsichord", 0x018000, 1, true},
			{"Clavi", 0x003c20, 1, true},
			{"Vibraphone", 0x00ab50, 1, false},
			{"E-Piano 1", 0x014260, 1, false},
			{"E-Piano 2", 0x01bef0, 1, true},
		},
		{
			{"Classic", 0x000020, 0, false},
			{"Special", 0x008000, 0, false},
			{"Blend", 0x010000, 0, false},
			{"Contemporary", 0x018000, 0, true},
			{"A. Piano 1", 0x002c00, 0, false},
			{"A. Piano 2", 0x00b1f0, 0, false},
			{"Clavi", 0x012910, 0, true},
			{"Vibraphone", 0x0199f0, 0, false},
		},
	};

	// Chorus: perioda LFO v ms pro rychlost 1-15 (rdpiano, chorusRateToMsPeriod)
	const int ChorusPeriodMs[15] = {2700, 1380, 910, 680, 540, 450, 385, 335, 300, 265, 245, 220, 205, 190, 175};

	constexpr unsigned MaxEffectValue = 14;

	inline unsigned EffectFromCC(uint8_t nValue)
	{
		const unsigned n = nValue * 15u / 128u;
		return n > MaxEffectValue ? MaxEffectValue : n;
	}
}

float CMKS20Core::TBiquad::Process(float x, unsigned nChannel)
{
	// Direct form II transposed
	const float y = b0 * x + z1[nChannel];
	z1[nChannel] = b1 * x - a1 * y + z2[nChannel];
	z2[nChannel] = b2 * x - a2 * y;
	return y;
}

CMKS20Core::CMKS20Core(unsigned nOutputRate)
	: m_nOutputRate(nOutputRate),
	  m_Model(ModelMKS20),
	  m_Roms{},
	  m_nTone(0),
	  m_pMcu(nullptr),
	  m_pChorus(nullptr),
	  m_bChorus(true),
	  m_nChorusRate(5),
	  m_nChorusDepth(14),
	  m_bTremolo(false),
	  m_nTremoloRate(6),
	  m_nTremoloDepth(6),
	  m_nTremoloPhase(0.0f),
	  m_nVolume(1.0f),
	  m_nExpression(1.0f),
	  m_nBrightness(127),
	  m_nPosition(0.0),
	  m_HistoryL{},
	  m_HistoryR{},
	  m_AntiImage{},
	  m_MidEQ{},
	  m_nBrightCoef(1.0f),
	  m_BrightState{},
	  m_NoteOn{},
	  m_bSustain(false)
{
}

CMKS20Core::~CMKS20Core()
{
	delete m_pMcu;
	delete m_pChorus;
}

const char* CMKS20Core::GetModelName(TModel Model)
{
	return Model == ModelMK80 ? "MK-80" : "MKS-20";
}

const char* CMKS20Core::GetToneName(TModel Model, unsigned nTone)
{
	if (Model >= ModelCount || nTone >= ToneCount)
		return "";
	return Tones[Model][nTone].pName;
}

bool CMKS20Core::Start(TModel Model, const TRoms& Roms, unsigned nTone)
{
	delete m_pMcu;
	m_pMcu = nullptr;

	if (Model >= ModelCount)
		return false;
	if (nTone >= ToneCount)
		nTone = 0;

	m_Model = Model;
	m_Roms = Roms;
	m_nTone = nTone;

	const TTone& Tone = Tones[Model][nTone];
	const uint8_t* const* pWave = Roms.pWave[Tone.nWaveSet];
	m_pMcu = new (std::nothrow) Mcu(pWave[0], pWave[1], pWave[2], Roms.pProgram, Roms.pParams);
	if (!m_pChorus)
		m_pChorus = new (std::nothrow) SpaceD();
	if (!m_pMcu || !m_pChorus)
	{
		delete m_pMcu;
		m_pMcu = nullptr;
		return false;
	}
	m_pChorus->reset();

	// Reset a handshake jako rdpiano (mcuReset, ladění 0), pak zvolený zvuk
	m_pMcu->reset();
	m_pMcu->commands_queue.push(0x30);
	m_pMcu->commands_queue.push(0xE0);
	m_pMcu->commands_queue.push(0x00);
	m_pMcu->commands_queue.push(0x00);
	for (unsigned i = 0; i < 1024; ++i)
		m_pMcu->generate_next_sample();
	m_pMcu->loadSounds(pWave[0], pWave[1], pWave[2], Roms.pParams, Tone.nOffset);
	m_pMcu->commands_queue.push(0x31);
	m_pMcu->commands_queue.push(0x30);

	memset(m_NoteOn, 0, sizeof(m_NoteOn));
	m_bSustain = false;
	memset(m_HistoryL, 0, sizeof(m_HistoryL));
	memset(m_HistoryR, 0, sizeof(m_HistoryR));
	m_nPosition = 0.0;
	UpdateFilters();
	return true;
}

unsigned CMKS20Core::GetSourceRate() const
{
	return Tones[m_Model][m_nTone].b32kHz ? 32000 : 20000;
}

void CMKS20Core::SetTone(unsigned nTone)
{
	if (!m_pMcu || nTone >= ToneCount || nTone == m_nTone)
		return;

	// Jako rdpiano setCurrentProgram: nová banka ROM IC18 (a vlny, mění-li se sada)
	const TTone& Tone = Tones[m_Model][nTone];
	const uint8_t* const* pWave = m_Roms.pWave[Tone.nWaveSet];
	m_pMcu->loadSounds(pWave[0], pWave[1], pWave[2], m_Roms.pParams, Tone.nOffset);
	m_pMcu->commands_queue.push(0x31);
	m_pMcu->commands_queue.push(0x30);
	m_nTone = nTone;
	UpdateFilters();
}

void CMKS20Core::UpdateFilters()
{
	const float nRate = static_cast<float>(m_nOutputRate);

	// Dolní propust 2. řádu (Butterworth) proti zrcadlení po převzorkování
	{
		float nCutoff = 0.45f * GetSourceRate();
		if (nCutoff > 0.45f * nRate)
			nCutoff = 0.45f * nRate;
		const float w0 = 2.0f * Pi * nCutoff / nRate;
		const float nCos = cosf(w0);
		const float nAlpha = sinf(w0) / (2.0f * 0.7071f);
		const float a0 = 1.0f + nAlpha;
		m_AntiImage.b0 = (1.0f - nCos) / 2.0f / a0;
		m_AntiImage.b1 = (1.0f - nCos) / a0;
		m_AntiImage.b2 = m_AntiImage.b0;
		m_AntiImage.a1 = -2.0f * nCos / a0;
		m_AntiImage.a2 = (1.0f - nAlpha) / a0;
	}

	// Středový EQ podle rdpiano („tuned by ear listening to the MKS-20“): 350 Hz, Q 0,2, +8 dB
	{
		const float w0 = 2.0f * Pi * 350.0f / nRate;
		const float nCos = cosf(w0);
		const float nAlpha = sinf(w0) / (2.0f * 0.2f);
		const float A = powf(10.0f, 8.0f / 40.0f);
		const float a0 = 1.0f + nAlpha / A;
		m_MidEQ.b0 = (1.0f + nAlpha * A) / a0;
		m_MidEQ.b1 = -2.0f * nCos / a0;
		m_MidEQ.b2 = (1.0f - nAlpha * A) / a0;
		m_MidEQ.a1 = -2.0f * nCos / a0;
		m_MidEQ.a2 = (1.0f - nAlpha / A) / a0;
	}

	// Jas: 127 = bez filtru, níž dolní propust 1. řádu 800 Hz – 19 kHz
	if (m_nBrightness >= 127)
		m_nBrightCoef = 1.0f;
	else
	{
		const float nCutoff = 800.0f * powf(2.0f, m_nBrightness / 127.0f * 4.6f);
		m_nBrightCoef = 1.0f - expf(-2.0f * Pi * nCutoff / nRate);
	}
}

void CMKS20Core::SetChorus(bool bOn, unsigned nRate, unsigned nDepth)
{
	m_bChorus = bOn;
	m_nChorusRate = nRate > MaxEffectValue ? MaxEffectValue : nRate;
	m_nChorusDepth = nDepth > MaxEffectValue ? MaxEffectValue : nDepth;
}

void CMKS20Core::SetTremolo(bool bOn, unsigned nRate, unsigned nDepth)
{
	m_bTremolo = bOn;
	m_nTremoloRate = nRate > MaxEffectValue ? MaxEffectValue : nRate;
	m_nTremoloDepth = nDepth > MaxEffectValue ? MaxEffectValue : nDepth;
}

void CMKS20Core::SetBrightness(uint8_t nValue)
{
	m_nBrightness = nValue > 127 ? 127 : nValue;
	UpdateFilters();
}

void CMKS20Core::ShortMessage(uint8_t nStatus, uint8_t nData1, uint8_t nData2)
{
	if (!m_pMcu)
		return;

	const uint8_t nType = nStatus & 0xF0;
	nData1 &= 0x7F;
	nData2 &= 0x7F;

	if (nType == 0x90 || nType == 0x80)
	{
		m_NoteOn[nData1] = (nType == 0x90 && nData2) ? 1 : 0;
		m_pMcu->sendMidiCmd(nStatus, nData1, nData2);
		return;
	}

	if (nType == 0xC0)
	{
		if (nData1 < ToneCount)
			SetTone(nData1);
		return;
	}

	if (nType != 0xB0)
		return;

	switch (nData1)
	{
		case 7:
			m_nVolume = nData2 / 127.0f;
			break;
		case 11:
			m_nExpression = nData2 / 127.0f;
			break;
		case 64:
			m_bSustain = nData2 >= 64;
			m_pMcu->sendMidiCmd(nStatus, nData1, nData2);
			break;
		case 74:
			SetBrightness(nData2);
			break;
		case 76:
			m_nChorusRate = EffectFromCC(nData2);
			break;
		case 93:
			m_bChorus = nData2 > 0;
			if (m_bChorus)
				m_nChorusDepth = EffectFromCC(nData2);
			break;
		case 77:
			m_nTremoloRate = EffectFromCC(nData2);
			break;
		case 92:
			m_bTremolo = nData2 > 0;
			if (m_bTremolo)
				m_nTremoloDepth = EffectFromCC(nData2);
			break;
		case 102:
			SetTone(nData2 * ToneCount / 128);
			break;
		case 120:
		case 123:
			AllSoundOff();
			break;
		case 121:
			m_nVolume = 1.0f;
			m_nExpression = 1.0f;
			break;
		default:
			break;
	}
}

void CMKS20Core::SendNoteOffs()
{
	for (unsigned i = 0; i < 128; ++i)
		if (m_NoteOn[i])
		{
			m_pMcu->sendMidiCmd(0x80, static_cast<uint8_t>(i), 0);
			m_NoteOn[i] = 0;
		}
}

void CMKS20Core::AllSoundOff()
{
	if (!m_pMcu)
		return;
	SendNoteOffs();
	if (m_bSustain)
	{
		m_pMcu->sendMidiCmd(0xB0, 64, 0);
		m_bSustain = false;
	}
}

unsigned CMKS20Core::GetHeldNotes() const
{
	unsigned n = 0;
	for (unsigned i = 0; i < 128; ++i)
		n += m_NoteOn[i];
	return n;
}

float CMKS20Core::NextSourceSample(float& nRight)
{
	const int32_t nSample = m_pMcu->generate_next_sample(Tones[m_Model][m_nTone].b32kHz);

	// Úrovně jako rdpiano: vstup chorusu << 5, výstup >> 6, / 65536, × 0,5
	m_pChorus->audioInL = nSample << 5;
	m_pChorus->audioInR = nSample << 5;
	if (m_bChorus)
	{
		m_pChorus->rate = spaceDRateFromMs(1000.0f / ChorusPeriodMs[m_nChorusRate] / 4.0f);
		m_pChorus->depth = spaceDDepth(m_nChorusDepth / 15.0f);
		m_pChorus->process();
	}
	else
	{
		m_pChorus->audioOutL = m_pChorus->audioInL;
		m_pChorus->audioOutR = m_pChorus->audioInR;
	}

	constexpr float Scale = 0.5f / (64.0f * 65536.0f);
	nRight = m_pChorus->audioOutR * Scale;
	return m_pChorus->audioOutL * Scale;
}

void CMKS20Core::Render(float* pOut, size_t nFrames)
{
	if (!m_pMcu)
	{
		memset(pOut, 0, nFrames * 2 * sizeof(float));
		return;
	}

	const double nStep = static_cast<double>(GetSourceRate()) / m_nOutputRate;
	const float nGain = m_nVolume * m_nExpression;
	const float nTremoloInc = m_nTremoloRate * 0.5f / m_nOutputRate;
	const float nTremoloDepth = m_nTremoloDepth / 14.0f;

	for (size_t i = 0; i < nFrames; ++i)
	{
		// Nové zdrojové vzorky do historie (x[-1], x0, x1, x2)
		while (m_nPosition >= 1.0)
		{
			float nRight;
			const float nLeft = NextSourceSample(nRight);
			for (unsigned k = 0; k < 3; ++k)
			{
				m_HistoryL[k] = m_HistoryL[k + 1];
				m_HistoryR[k] = m_HistoryR[k + 1];
			}
			m_HistoryL[3] = nLeft;
			m_HistoryR[3] = nRight;
			m_nPosition -= 1.0;
		}

		// Hermite (4 body) mezi x0 a x1
		const float t = static_cast<float>(m_nPosition);
		float Out[2];
		for (unsigned c = 0; c < 2; ++c)
		{
			const float* h = c ? m_HistoryR : m_HistoryL;
			const float c1 = 0.5f * (h[2] - h[0]);
			const float c2 = h[0] - 2.5f * h[1] + 2.0f * h[2] - 0.5f * h[3];
			const float c3 = 0.5f * (h[3] - h[0]) + 1.5f * (h[1] - h[2]);
			float y = ((c3 * t + c2) * t + c1) * t + h[1];

			y = m_AntiImage.Process(y, c);
			y = m_MidEQ.Process(y, c);
			if (m_nBrightCoef < 1.0f)
			{
				m_BrightState[c] += m_nBrightCoef * (y - m_BrightState[c]);
				y = m_BrightState[c];
			}
			Out[c] = y * nGain;
		}
		m_nPosition += nStep;

		// Tremolo jako rdpiano: kmitočet = rychlost / 2 Hz, levý a pravý kanál v protifázi
		if (m_bTremolo && nTremoloDepth > 0.0f)
		{
			const float nSin = sinf(2.0f * Pi * m_nTremoloPhase);
			Out[0] *= (1.0f - nTremoloDepth) + (0.5f + 0.5f * nSin) * nTremoloDepth;
			Out[1] *= (1.0f - nTremoloDepth) + (0.5f - 0.5f * nSin) * nTremoloDepth;
		}
		m_nTremoloPhase += nTremoloInc;
		if (m_nTremoloPhase >= 1.0f)
			m_nTremoloPhase -= 1.0f;

		pOut[i * 2] = Out[0];
		pOut[i * 2 + 1] = Out[1];
	}
}

namespace
{
	// Názvy ROM podle rdpiano (BinaryData v PluginProcessor.cpp); program CPU-B je
	// verze z RD-200 (emulátor čte příkazy na adresách firmwaru RD200_B)
	const char* const RomFiles[CMKS20Core::ModelCount][CMKS20RomSet::FileCount] = {
		{"RD200_B.bin", "mks20_15179738.BIN", "mks20_15179737.BIN", "mks20_15179736.BIN", "mks20_15179741.BIN",
		 "mks20_15179740.BIN", "mks20_15179739.BIN", "mks20_15179757.BIN"},
		{"RD200_B.bin", "MK80_IC5.bin", "MK80_IC6.bin", "MK80_IC7.bin", nullptr, nullptr, nullptr, "MK80_IC18.bin"},
	};
}

CMKS20RomSet::CMKS20RomSet()
	: m_pData{},
	  m_Roms{},
	  m_pMissing(nullptr)
{
}

CMKS20RomSet::~CMKS20RomSet()
{
	Free();
}

void CMKS20RomSet::Free()
{
	for (unsigned i = 0; i < FileCount; ++i)
	{
		delete[] m_pData[i];
		m_pData[i] = nullptr;
	}
	m_Roms = {};
}

const char* CMKS20RomSet::GetFileName(CMKS20Core::TModel Model, unsigned nIndex)
{
	if (Model >= CMKS20Core::ModelCount || nIndex >= FileCount)
		return nullptr;
	return RomFiles[Model][nIndex];
}

size_t CMKS20RomSet::GetFileSize(unsigned nIndex)
{
	return nIndex == 0 ? CMKS20Core::ProgramRomSize : nIndex == FileCount - 1 ? CMKS20Core::ParamsRomSize : CMKS20Core::WaveRomSize;
}

bool CMKS20RomSet::Load(CMKS20Core::TModel Model, TReadFile pReadFile, void* pContext)
{
	Free();
	m_pMissing = nullptr;

	for (unsigned i = 0; i < FileCount; ++i)
	{
		const char* pName = GetFileName(Model, i);
		if (!pName)
			continue;
		const size_t nSize = GetFileSize(i);
		m_pData[i] = new (std::nothrow) uint8_t[nSize];
		if (!m_pData[i] || !pReadFile(pName, m_pData[i], nSize, pContext))
		{
			m_pMissing = pName;
			Free();
			return false;
		}
	}

	m_Roms.pProgram = m_pData[0];
	for (unsigned c = 0; c < 3; ++c)
	{
		m_Roms.pWave[0][c] = m_pData[1 + c];
		m_Roms.pWave[1][c] = m_pData[4 + c] ? m_pData[4 + c] : m_pData[1 + c];
	}
	m_Roms.pParams = m_pData[FileCount - 1];
	return true;
}
