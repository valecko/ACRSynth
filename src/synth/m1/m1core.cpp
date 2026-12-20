//
// m1core.cpp
//
// ACRSynth: M1 engine core, see m1core.h.
//
// This file is part of mt32-pi.
//
// mt32-pi is free software: you can redistribute it and/or modify it under the
// terms of the GNU General Public License as published by the Free Software
// Foundation, either version 3 of the License, or (at your option) any later
// version.
//
// mt32-pi is distributed in the hope that it will be useful, but WITHOUT ANY
// WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS
// FOR A PARTICULAR PURPOSE. See the GNU General Public License for more
// details.
//
// You should have received a copy of the GNU General Public License along with
// mt32-pi. If not, see <http://www.gnu.org/licenses/>.
//

#include "synth/m1/m1core.h"

#include <cmath>
#include <cstdio>
#include <cstring>
#include <new>

namespace
{
	// Rozložení paměti M1 = ALL DATA bez sekvenceru (manuál M1, MIDI NOTE 12)
	constexpr size_t OffGlobal = 0;
	constexpr size_t OffKits = CM1Rom::GlobalSize;
	constexpr size_t OffCombis = OffKits + CM1Rom::KitsSize;
	constexpr size_t OffPrograms = OffCombis + CM1Rom::CombisSize;

	// Funkce SysEx M1 (F0 42 3n 19 ff)
	constexpr uint8_t FuncProgram = 0x40;
	constexpr uint8_t FuncCombi = 0x49;
	constexpr uint8_t FuncAllPrograms = 0x4C;
	constexpr uint8_t FuncAllCombis = 0x4D;
	constexpr uint8_t FuncAllData = 0x50;
	constexpr uint8_t FuncGlobal = 0x51;

	constexpr double Pi = 3.14159265358979323846;
	constexpr double KaiserBeta = 7.0;
	constexpr double CutoffFactor = 0.90;
	constexpr int FxMemWords = 65536;

	// Bajty programu M1 (m1_engine.cpp): bloky OSC 1 / OSC 2 a jejich parametry
	constexpr unsigned ProgOsc1 = 63;
	constexpr unsigned ProgOsc2 = 103;
	constexpr unsigned OscCutoff = 8;
	constexpr unsigned OscVdfEgInt = 11;
	constexpr unsigned OscVdaAttack = 29;
	constexpr unsigned OscVdaRelease = 35;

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

	// Korg 7bitové balení: skupiny po 8, první bajt nese bit 7 dalších sedmi.
	// Vrací počet rozbalených bajtů (zapíše nejvýš nMax).
	size_t Unpack7(const uint8_t* pIn, size_t nIn, uint8_t* pOut, size_t nMax)
	{
		size_t nOut = 0;
		for (size_t i = 0; i < nIn; i += 8)
		{
			const uint8_t nMsb = pIn[i];
			for (size_t j = 1; j < 8 && i + j < nIn; ++j)
			{
				if (nOut < nMax)
					pOut[nOut] = static_cast<uint8_t>(pIn[i + j] | (((nMsb >> (j - 1)) & 1) << 7));
				++nOut;
			}
		}
		return nOut;
	}

	// Bajty mezi kódem funkce a daty (M1_SysEx.cpp, preBytes)
	size_t PreBytes(uint8_t nFunc)
	{
		switch (nFunc)
		{
			case FuncAllPrograms:
			case FuncAllCombis:
			case FuncGlobal:
				return 1;
			case FuncAllData:
				return 3;
			default:
				return 0;
		}
	}

	void CopyName(const uint8_t* pData, char* pName)
	{
		for (int i = 0; i < 10; ++i)
		{
			const char c = static_cast<char>(pData[i]);
			pName[i] = (c >= 0x20 && c < 0x7F) ? c : ' ';
		}
		pName[10] = '\0';
		for (int i = 9; i >= 0 && pName[i] == ' '; --i)
			pName[i] = '\0';
	}
}

CM1Core::CM1Core(const CM1Rom* pRom, unsigned nSampleRate)
	: m_pRom(pRom),
	  m_nSampleRate(nSampleRate),
	  m_pEngine(nullptr),
	  m_pFxMem(nullptr),
	  m_bEditBuffer(false),
	  m_nPreset(0),
	  m_nBankSelect(0),
	  m_nKeyTranspose(0),
	  m_nMidiVolume(1.0f),
	  m_nFill(0),
	  m_nPos(0),
	  m_nStep(0),
	  m_nNativePos(NativeBlock)
{
	memset(m_Memory, 0, sizeof(m_Memory));
	memset(m_ProgramEdit, 0, sizeof(m_ProgramEdit));
	memset(m_ProgramOrig, 0, sizeof(m_ProgramOrig));
	memset(m_CombiEdit, 0, sizeof(m_CombiEdit));
}

CM1Core::~CM1Core()
{
	delete m_pEngine;
	delete[] m_pFxMem;
}

bool CM1Core::Initialize()
{
	m_pEngine = new (std::nothrow) m1::Engine;
	m_pFxMem = new (std::nothrow) int16_t[FxMemWords];
	if (!m_pEngine || !m_pFxMem)
		return false;

	memcpy(m_Memory, m_pRom->GetFactoryMemory(), sizeof(m_Memory));
	m1::RomTables Tables = m_pRom->GetTables();
	// Engine čte programy, kombinace, kity a global živě z paměti jádra
	Tables.programs = m_Memory + OffPrograms;
	Tables.combis = m_Memory + OffCombis;
	Tables.kits = m_Memory + OffKits;
	Tables.global = m_Memory + OffGlobal;
	if (!m_pEngine->init(Tables, m_pFxMem))
		return false;

	ApplyGlobal();
	InitResampler();
	SelectPreset(0);
	return true;
}

void CM1Core::ApplyGlobal()
{
	// Global: bajt 0 = master tune (centy), 1 = key transpose (M1_Controller)
	m_pEngine->setMasterTune(static_cast<int8_t>(m_Memory[OffGlobal + 0]));
	m_nKeyTranspose = static_cast<int8_t>(m_Memory[OffGlobal + 1]);
	m_pEngine->rebuildKits();
}

void CM1Core::LoadFactory()
{
	m_pEngine->allSoundOff();
	memcpy(m_Memory, m_pRom->GetFactoryMemory(), sizeof(m_Memory));
	ApplyGlobal();
	PlayCurrent();
}

const char* CM1Core::LoadBank(const uint8_t* pData, size_t nSize)
{
	// Nejdřív do pracovní kopie: chybný soubor paměť nezmění
	uint8_t* pStage = new (std::nothrow) uint8_t[sizeof(m_Memory)];
	if (!pStage)
		return "Out of memory";
	memcpy(pStage, m_pRom->GetFactoryMemory(), sizeof(m_Memory));

	unsigned nLoaded = 0;
	const char* pError = nullptr;
	size_t i = 0;
	while (i < nSize && !pError)
	{
		if (pData[i] != 0xF0)
		{
			++i;
			continue;
		}
		size_t nEnd = i + 1;
		while (nEnd < nSize && pData[nEnd] != 0xF7)
			++nEnd;
		if (nEnd >= nSize)
			break;

		const uint8_t* pMsg = pData + i;
		const size_t nLen = nEnd - i + 1;
		i = nEnd + 1;
		if (nLen < 7 || pMsg[1] != 0x42 || (pMsg[2] & 0xF0) != 0x30 || pMsg[3] != 0x19)
			continue;

		const uint8_t nFunc = pMsg[4];
		size_t nOffset, nNeed;
		switch (nFunc)
		{
			case FuncAllData:
				nOffset = 0;
				nNeed = sizeof(m_Memory);
				break;
			case FuncAllPrograms:
				nOffset = OffPrograms;
				nNeed = CM1Rom::ProgramsSize;
				break;
			case FuncAllCombis:
				nOffset = OffCombis;
				nNeed = CM1Rom::CombisSize;
				break;
			case FuncGlobal:
				nOffset = 0;
				nNeed = CM1Rom::GlobalSize + CM1Rom::KitsSize;
				break;
			default:
				continue;
		}
		const size_t nPre = PreBytes(nFunc);
		if (5 + nPre > nLen - 1)
		{
			pError = "Bad M1 SysEx dump";
			break;
		}
		// Jen interní paměť v rozložení 100/100 (bajt banky 0000 00mc)
		if ((pMsg[5] & 0x03) != 0)
			continue;
		const uint8_t* pPacked = pMsg + 5 + nPre;
		const size_t nPacked = nLen - 1 - 5 - nPre;
		if (Unpack7(pPacked, nPacked, pStage + nOffset, nNeed) < nNeed)
		{
			pError = "M1 SysEx dump too short";
			break;
		}
		++nLoaded;
	}

	if (!pError && !nLoaded)
		pError = "No M1 bank dump";
	if (!pError)
	{
		m_pEngine->allSoundOff();
		memcpy(m_Memory, pStage, sizeof(m_Memory));
		ApplyGlobal();
		PlayCurrent();
	}
	delete[] pStage;
	return pError;
}

void CM1Core::SelectPreset(unsigned nPreset)
{
	if (nPreset >= Presets)
		return;
	m_nPreset = nPreset;
	m_nBankSelect = nPreset >= Programs ? 1 : 0;
	m_bEditBuffer = false;
	PlayCurrent();
}

void CM1Core::PlayCurrent()
{
	m_bEditBuffer = false;
	if (m_nPreset < Programs)
	{
		memcpy(m_ProgramEdit, m_Memory + OffPrograms + m_nPreset * m1::kProgLen, m1::kProgLen);
		memcpy(m_ProgramOrig, m_ProgramEdit, m1::kProgLen);
		m_pEngine->playProgram(m_ProgramEdit);
	}
	else
		m_pEngine->selectCombi(static_cast<int>(m_nPreset - Programs));
}

void CM1Core::EditKnob(unsigned nOffset, uint8_t nValue)
{
	// Jen program (kombinace hraje programy z paměti); engine čte program živě:
	// cutoff a EG intensity platí od další aktualizace (20,8 ms), časy od další noty
	if (m_pEngine->combiMode())
		return;
	const int nDelta = (static_cast<int>(nValue) - 64) * 99 / 63;
	const unsigned Osc[] = {ProgOsc1, ProgOsc2};
	for (unsigned nOsc : Osc)
	{
		const int nNew = m_ProgramOrig[nOsc + nOffset] + nDelta;
		m_ProgramEdit[nOsc + nOffset] = static_cast<uint8_t>(nNew < 0 ? 0 : (nNew > 99 ? 99 : nNew));
	}
}

void CM1Core::GetPresetName(unsigned nPreset, char* pBuffer, size_t nSize) const
{
	if (!nSize)
		return;
	char Name[11];
	if (nPreset < Programs)
	{
		CopyName(m_Memory + OffPrograms + nPreset * m1::kProgLen, Name);
		snprintf(pBuffer, nSize, "P%02u %s", nPreset, Name);
	}
	else if (nPreset < Presets)
	{
		CopyName(m_Memory + OffCombis + (nPreset - Programs) * m1::kCombiLen, Name);
		snprintf(pBuffer, nSize, "C%02u %s", nPreset - Programs, Name);
	}
	else
		pBuffer[0] = '\0';
}

void CM1Core::GetCurrentName(char* pBuffer, size_t nSize) const
{
	if (!nSize)
		return;
	if (!m_bEditBuffer)
	{
		GetPresetName(m_nPreset, pBuffer, nSize);
		return;
	}
	char Name[11];
	const bool bCombi = m_pEngine->combiMode();
	CopyName(bCombi ? m_CombiEdit : m_ProgramEdit, Name);
	snprintf(pBuffer, nSize, "%s %s", bCombi ? "C**" : "P**", Name);
}

void CM1Core::SetVoices(unsigned nVoices)
{
	m_pEngine->setVoiceLimit(static_cast<int>(nVoices));
}

unsigned CM1Core::GetVoices() const
{
	return static_cast<unsigned>(m_pEngine->voiceLimit());
}

unsigned CM1Core::GetActiveVoices() const
{
	return static_cast<unsigned>(m_pEngine->activeVoices());
}

void CM1Core::AllSoundOff()
{
	m_pEngine->allSoundOff();
}

void CM1Core::ShortMessage(uint32_t nMessage)
{
	const uint8_t nStatus = nMessage & 0xFF;
	const uint8_t nData1 = (nMessage >> 8) & 0x7F;
	const uint8_t nData2 = (nMessage >> 16) & 0x7F;

	// System reset
	if (nStatus == 0xFF)
	{
		m_pEngine->allSoundOff();
		m_pEngine->pitchBend(0, 0);
		m_pEngine->modWheel(0, 0);
		m_pEngine->modWheelNeg(0, 0);
		m_pEngine->aftertouch(0, 0);
		m_nMidiVolume = 1.0f;
		return;
	}

	// Jako PicoFaceM1 v režimu Omni: všechny kanály hrají globální kanál M1
	// (kanál 0 enginu); všechny tovární kombinace mají timbry na globálním kanálu
	switch (nStatus & 0xF0)
	{
		case 0x80:
		case 0x90:
		{
			const int nNote = nData1 + m_nKeyTranspose;
			if (nNote < 0 || nNote > 127)
				break;
			if ((nStatus & 0xF0) == 0x90 && nData2)
				m_pEngine->noteOn(0, static_cast<uint8_t>(nNote), nData2);
			else
				m_pEngine->noteOff(0, static_cast<uint8_t>(nNote));
			break;
		}

		case 0xB0:
			switch (nData1)
			{
				case 0:
					m_nBankSelect = nData2 ? 1 : 0;
					break;
				case 1:
					m_pEngine->modWheel(0, nData2);
					break;
				case 2:
					m_pEngine->modWheelNeg(0, nData2);
					break;
				case 7:
					m_nMidiVolume = (nData2 / 127.0f) * (nData2 / 127.0f);
					break;
				case 64:
					m_pEngine->damper(0, nData2 >= 64);
					break;
				case 65:
					m_pEngine->setRotaryFast(nData2 >= 64);
					break;
				case 71:
					EditKnob(OscVdfEgInt, nData2);
					break;
				case 72:
					EditKnob(OscVdaRelease, nData2);
					break;
				case 73:
					EditKnob(OscVdaAttack, nData2);
					break;
				case 74:
					EditKnob(OscCutoff, nData2);
					break;
				case 120:
					m_pEngine->allSoundOff();
					break;
				case 121:
					m_pEngine->modWheel(0, 0);
					m_pEngine->modWheelNeg(0, 0);
					m_pEngine->aftertouch(0, 0);
					m_pEngine->pitchBend(0, 0);
					m_pEngine->damper(0, false);
					m_nMidiVolume = 1.0f;
					break;
				case 123:
				case 124:
				case 125:
				case 126:
				case 127:
					m_pEngine->allNotesOff();
					break;
				default:
					break;
			}
			break;

		case 0xC0:
			// Program change: program, po CC 0 = 1 kombinace (0–99)
			if (nData1 < 100)
				SelectPreset(nData1 + (m_nBankSelect ? Programs : 0));
			break;

		case 0xD0:
			m_pEngine->aftertouch(0, nData1);
			break;

		case 0xE0:
			m_pEngine->pitchBend(0, static_cast<int16_t>((nData1 | (nData2 << 7)) - 8192));
			break;

		default:
			break;
	}
}

bool CM1Core::SysEx(const uint8_t* pData, size_t nSize)
{
	if (nSize < 7 || pData[0] != 0xF0 || pData[1] != 0x42 || (pData[2] & 0xF0) != 0x30 || pData[3] != 0x19)
		return false;

	const uint8_t nFunc = pData[4];
	const uint8_t* pPacked = pData + 5;
	const size_t nPacked = nSize - 6;
	if (nFunc == FuncProgram)
	{
		uint8_t Buffer[m1::kProgLen];
		if (Unpack7(pPacked, nPacked, Buffer, sizeof(Buffer)) < sizeof(Buffer))
			return true;
		memcpy(m_ProgramEdit, Buffer, sizeof(Buffer));
		memcpy(m_ProgramOrig, Buffer, sizeof(Buffer));
		m_pEngine->playProgram(m_ProgramEdit);
		m_bEditBuffer = true;
		return true;
	}
	if (nFunc == FuncCombi)
	{
		uint8_t Buffer[m1::kCombiLen];
		if (Unpack7(pPacked, nPacked, Buffer, sizeof(Buffer)) < sizeof(Buffer))
			return true;
		memcpy(m_CombiEdit, Buffer, sizeof(Buffer));
		m_pEngine->playCombi(m_CombiEdit);
		m_bEditBuffer = true;
		return true;
	}
	// Banky (do 6400 bajtů vyrovnávací paměti MIDI se vejde jen GLOBAL;
	// velké banky se nahrávají jako soubor .syx ze SD karty)
	if (nFunc == FuncAllPrograms || nFunc == FuncAllCombis || nFunc == FuncAllData || nFunc == FuncGlobal)
	{
		// Bankový dump se aplikuje na aktuální paměť, ne na tovární
		uint8_t* pSaved = new (std::nothrow) uint8_t[sizeof(m_Memory)];
		if (!pSaved)
			return true;
		memcpy(pSaved, m_Memory, sizeof(m_Memory));
		const size_t nPre = PreBytes(nFunc);
		size_t nOffset = 0, nNeed = 0;
		if (nFunc == FuncAllPrograms)
			nOffset = OffPrograms, nNeed = CM1Rom::ProgramsSize;
		else if (nFunc == FuncAllCombis)
			nOffset = OffCombis, nNeed = CM1Rom::CombisSize;
		else if (nFunc == FuncAllData)
			nNeed = sizeof(m_Memory);
		else
			nNeed = CM1Rom::GlobalSize + CM1Rom::KitsSize;
		if (nSize > 6 + nPre && (pData[5] & 0x03) == 0 &&
		    Unpack7(pData + 5 + nPre, nSize - 6 - nPre, pSaved + nOffset, nNeed) >= nNeed)
		{
			m_pEngine->allSoundOff();
			memcpy(m_Memory, pSaved, sizeof(m_Memory));
			ApplyGlobal();
			PlayCurrent();
		}
		delete[] pSaved;
	}
	return true;
}

void CM1Core::InitResampler()
{
	const double nIn = NativeRate, nOut = m_nSampleRate;
	const double nCutoff = CutoffFactor * (nIn < nOut ? nIn : nOut) / nIn / 2.0; // v násobcích vstupního kmitočtu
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

	memset(m_InL, 0, sizeof(m_InL));
	memset(m_InR, 0, sizeof(m_InR));
	m_nFill = Taps / 2 - 1;
	m_nPos = static_cast<uint64_t>(Taps / 2 - 1) << 32;
	m_nStep = (static_cast<uint64_t>(NativeRate) << 32) / m_nSampleRate;
	m_nNativePos = NativeBlock;
}

void CM1Core::RenderNative()
{
	m_pEngine->render(m_NativeL, m_NativeR, NativeBlock);
	m_nNativePos = 0;
}

void CM1Core::Render(float* pOut, size_t nFrames)
{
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
		const unsigned p = nFrac >> 24; // 8 bitů = 256 fází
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
		*pOut++ = yl * m_nMidiVolume;
		*pOut++ = yr * m_nMidiVolume;
		m_nPos += m_nStep;

		// spotřebované vstupní vzorky pryč (zůstane historie H-1); po skupinách,
		// aby memmove neběžel každý vzorek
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
