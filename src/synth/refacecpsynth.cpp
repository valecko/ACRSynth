//
// refacecpsynth.cpp
//
// mt32-pi - A baremetal MIDI synthesizer for Raspberry Pi
// Copyright (C) 2020-2023 Dale Whinham <daleyo@gmail.com>
//
// ACRSynth: reface CP instrument of the Pico engine (PicoFaceCP), see
// refacecpsynth.h and src/synth/refacecp/.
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

#include <circle/logger.h>
#include <fatfs/ff.h>

#include <cmath>
#include <cstdio>
#include <cstring>
#include <new>

#include "config.h"
#include "lcd/ui.h"
#include "synth/refacecpsynth.h"
#include "utility.h"

#include "mdaEPiano.h"
#include "mdaEPianoInstruments.h"
#include "presets.h"
#include "reface_cp_chain.h"

LOGMODULE("refacecp");

// Tabulka typů piana pro mdaEPiano::setInstrument (mdaEPianoInstruments.h);
// data sad 1-5 doplní Initialize() z SD karty, chybějící sada hraje Rd I
MdaInstrument mdaInstruments[MDA_NINSTR] = {
	{"Rd I", nullptr, nullptr, 0, 3},
	{"Rd II", nullptr, nullptr, 0, 3},
	{"Wr", nullptr, nullptr, 0, 3},
	{"Clv", nullptr, nullptr, 0, 3},
	{"Pno", nullptr, nullptr, 0, 3},
	{"CP", nullptr, nullptr, 0, 3},
};

namespace
{
	// Soft knee limiter (as in the other ACRSynth engines)
	constexpr float LimiterKnee = 0.75f;

	inline float SoftLimit(float nSample)
	{
		const float nAbs = std::fabs(nSample);
		if (nAbs <= LimiterKnee)
			return nSample;

		const float nRange = 1.0f - LimiterKnee;
		const float nOut = LimiterKnee + nRange * std::tanh((nAbs - LimiterKnee) / nRange);
		return nSample < 0.0f ? -nOut : nOut;
	}

	constexpr float SilenceThreshold = 1.0f / 32768.0f;
	constexpr unsigned MaxSampleRate = 96000; // délky bufferů chorusu, delaye a dozvuku
	constexpr float OutputGain = 1.0f;

	static_assert(CRefaceCPSynth::TypeCount == MDA_NINSTR, "piano types of PicoFaceCP");
	static_assert(I2S_BUFFER_WORDS == 16, "mdaEPiano::process renders 16 frames (CRefaceCPSynth::BlockFrames)");

	// Názvy typů na displeji (Pno = akustické piano PicoFaceCP místo Toy reface CP)
	const char* const TypeNames[CRefaceCPSynth::TypeCount] = {"Rd I", "Rd II", "Wr", "Clv", "Piano", "CP"};
	// Soubory sad na kartě (tests/pico/make_refacecp_sets.py), typ 1-5
	const char* const SetFiles[CRefaceCPSynth::TypeCount - 1] = {"Rd_II.bin", "Wr.bin", "Clv.bin", "Pno.bin", "CP.bin"};

	// Parametry mdaEPiano (výchozí program mda): decay, release, hardness, treble,
	// modulace / LFO / overdrive neutrálně (dělá je řetězec efektů), velocity,
	// šířka sterea, polyfonie, ladění, náhodné rozladění
#define MDA_DEFAULT 0.5f, 0.5f, 0.5f, 0.5f, 0.5f, 0.65f, 0.25f, 0.5f, 1.0f, 0.5f, 0.146f, 0.0f

	// Presety: 6 typů piana (efekty vypnuté, dozvuk 15 %), 7 továrních presetů
	// PicoFaceCP (presets.cpp, P1-P7; P0 = typ Rd I) a 3 typické kombinace navíc.
	// {název, typ, mda[12], režim trem/wah, cho/pha, delay, drive, trem/wah hloubka,
	//  rychlost, cho/pha hloubka, rychlost, delay hloubka, čas, dozvuk}
	const CpPreset Presets[] = {
		{"Rd I", 0, {MDA_DEFAULT}, 0, 0, 0, 0.0f, 0.0f, 0.0f, 0.4f, 0.3f, 0.0f, 0.0f, 0.15f},
		{"Rd II", 1, {MDA_DEFAULT}, 0, 0, 0, 0.0f, 0.0f, 0.0f, 0.4f, 0.3f, 0.0f, 0.0f, 0.15f},
		{"Wr", 2, {MDA_DEFAULT}, 0, 0, 0, 0.0f, 0.0f, 0.0f, 0.4f, 0.3f, 0.0f, 0.0f, 0.15f},
		{"Clv", 3, {MDA_DEFAULT}, 0, 0, 0, 0.0f, 0.0f, 0.0f, 0.4f, 0.3f, 0.0f, 0.0f, 0.15f},
		{"Piano", 4, {MDA_DEFAULT}, 0, 0, 0, 0.0f, 0.0f, 0.0f, 0.4f, 0.3f, 0.0f, 0.0f, 0.15f},
		{"CP", 5, {MDA_DEFAULT}, 0, 0, 0, 0.0f, 0.0f, 0.0f, 0.4f, 0.3f, 0.0f, 0.0f, 0.15f},
		{"Rd II Chorus", 1, {0.5f, 0.5f, 0.5f, 0.60f, 0.5f, 0.65f, 0.25f, 0.5f, 1.0f, 0.5f, 0.146f, 0.0f},
		 0, 1, 0, 0.0f, 0.0f, 0.0f, 0.45f, 0.30f, 0.0f, 0.0f, 0.20f},
		{"Phaser Rd", 1, {MDA_DEFAULT}, 0, 2, 0, 0.0f, 0.0f, 0.0f, 0.60f, 0.35f, 0.0f, 0.0f, 0.20f},
		{"Wurli Trem", 2, {0.5f, 0.5f, 0.55f, 0.5f, 0.5f, 0.65f, 0.25f, 0.5f, 1.0f, 0.5f, 0.146f, 0.0f},
		 1, 0, 0, 0.20f, 0.55f, 0.50f, 0.4f, 0.3f, 0.0f, 0.0f, 0.15f},
		{"Funky Clv", 3, {MDA_DEFAULT}, 2, 0, 0, 0.0f, 0.70f, 0.50f, 0.4f, 0.3f, 0.0f, 0.0f, 0.10f},
		{"Piano Hall", 4, {0.5f, 0.60f, 0.5f, 0.5f, 0.5f, 0.65f, 0.25f, 0.5f, 1.0f, 0.5f, 0.146f, 0.0f},
		 0, 0, 0, 0.0f, 0.0f, 0.0f, 0.4f, 0.3f, 0.0f, 0.0f, 0.45f},
		{"CP Delay", 5, {MDA_DEFAULT}, 0, 0, 2, 0.15f, 0.0f, 0.0f, 0.4f, 0.3f, 0.35f, 0.45f, 0.20f},
		{"Space Rd", 0, {0.5f, 0.60f, 0.5f, 0.5f, 0.5f, 0.65f, 0.25f, 0.5f, 1.0f, 0.5f, 0.146f, 0.0f},
		 0, 1, 1, 0.0f, 0.0f, 0.0f, 0.50f, 0.30f, 0.30f, 0.50f, 0.40f},
		// Stereo tremolo (auto-pan) suitcase Rhodes, Wurlitzer s přebuzením, clavinet s phaserem
		{"Rd I Pan Trem", 0, {MDA_DEFAULT}, 1, 0, 0, 0.0f, 0.60f, 0.45f, 0.4f, 0.3f, 0.0f, 0.0f, 0.15f},
		{"Wr Drive", 2, {MDA_DEFAULT}, 1, 0, 0, 0.45f, 0.35f, 0.50f, 0.4f, 0.3f, 0.0f, 0.0f, 0.10f},
		{"Clv Phaser", 3, {MDA_DEFAULT}, 0, 2, 0, 0.0f, 0.0f, 0.0f, 0.50f, 0.30f, 0.0f, 0.0f, 0.10f},
	};
#undef MDA_DEFAULT
	constexpr size_t PresetCount = sizeof(Presets) / sizeof(Presets[0]);

	// Zóny přepínačů reface CP (CC 17 / 85 / 88): 0-42 vypnuto, 43-85 A, 86-127 B
	inline int Zone3(u8 nValue) { return nValue <= 42 ? 0 : nValue <= 85 ? 1 : 2; }

	// Sada z karty: "RCPS", verze 1, počet keygroup, počet vzorků, 32 000 Hz,
	// keygroupy (5 × i32) a vzorky (i16); false = chybí (bez hlášky) nebo je vadná
	bool ReadSet(const char* pPath, KGRP*& pKeygroups, s16*& pData, unsigned& nKeygroups)
	{
		FIL File;
		if (f_open(&File, pPath, FA_READ | FA_OPEN_EXISTING) != FR_OK)
			return false;

		u32 Header[5];
		UINT nRead = 0;
		bool bOk = f_read(&File, Header, sizeof(Header), &nRead) == FR_OK && nRead == sizeof(Header) &&
		           !memcmp(Header, "RCPS", 4) && Header[1] == 1 && Header[2] > 0 && Header[2] <= 64 &&
		           Header[2] % 3 == 0 && Header[4] == 32000 &&
		           f_size(&File) == sizeof(Header) + Header[2] * sizeof(KGRP) + Header[3] * sizeof(s16);
		if (bOk)
		{
			pKeygroups = new (std::nothrow) KGRP[Header[2]];
			pData = new (std::nothrow) s16[Header[3]];
			const UINT nKeygroupBytes = Header[2] * sizeof(KGRP), nDataBytes = Header[3] * sizeof(s16);
			bOk = pKeygroups && pData && f_read(&File, pKeygroups, nKeygroupBytes, &nRead) == FR_OK &&
			      nRead == nKeygroupBytes && f_read(&File, pData, nDataBytes, &nRead) == FR_OK && nRead == nDataBytes;
			// Engine čte waves[pos + 1] až po konec keygroup
			for (u32 i = 0; bOk && i < Header[2]; ++i)
			{
				const KGRP& K = pKeygroups[i];
				bOk = K.pos >= 0 && K.pos <= K.end && K.end < static_cast<int32_t>(Header[3]) - 1 && K.loop > 0 &&
				      K.loop <= K.end - K.pos + 1;
			}
			if (!bOk)
			{
				delete[] pKeygroups;
				delete[] pData;
				pKeygroups = nullptr;
				pData = nullptr;
			}
		}
		f_close(&File);

		if (!bOk)
			LOGWARN("'%s': invalid sample set", pPath);
		else
			nKeygroups = Header[2];
		return bOk;
	}
}

CRefaceCPSynth::CRefaceCPSynth(unsigned nSampleRate)
	: CSynthBase(nSampleRate),
	  m_pPiano(nullptr),
	  m_pEffects(nullptr),
	  m_pSetData{},
	  m_pSetKeygroups{},
	  m_nLoadedSets(0),
	  m_nVoices(0),
	  m_nPreset(0),
	  m_bSoftPedal(false),
	  m_nGain(1.0f),
	  m_nVolume(1.0f),
	  m_nSilentFrames(0),
	  m_BlockL{},
	  m_BlockR{},
	  m_nBlockPos(BlockFrames)
{
}

CRefaceCPSynth::~CRefaceCPSynth()
{
	delete m_pPiano;
	delete m_pEffects;
	for (unsigned i = 0; i < TypeCount - 1; ++i)
	{
		mdaInstruments[i + 1].data = nullptr;
		mdaInstruments[i + 1].kgrp = nullptr;
		mdaInstruments[i + 1].nKeygroups = 0;
		delete[] m_pSetData[i];
		delete[] static_cast<KGRP*>(m_pSetKeygroups[i]);
	}
}

bool CRefaceCPSynth::Initialize()
{
	if (m_nSampleRate > MaxSampleRate)
	{
		LOGERR("Sample rate %d Hz not supported (max. %d Hz)", m_nSampleRate, MaxSampleRate);
		m_pInitError = "Sample rate > 96 kHz";
		return false;
	}

	const CConfig* const pConfig = CConfig::Get();
	m_nGain = pConfig->PicoRefaceCPGain;
	m_nVoices = static_cast<unsigned>(Utility::Clamp(pConfig->PicoRefaceCPVoices, 1, static_cast<int>(MaxVoices)));

	// Sady Rd II, Wr, Clv, Pno a CP z karty (path: složka bez "SD:" nebo celá cesta se svazkem)
	const char* pPath = pConfig->PicoRefaceCPPath;
	char Directory[64], File[96];
	snprintf(Directory, sizeof(Directory), strchr(pPath, ':') ? "%s" : "SD:%s", pPath);
	for (unsigned i = 0; i < TypeCount - 1; ++i)
	{
		snprintf(File, sizeof(File), "%s/%s", Directory, SetFiles[i]);
		KGRP* pKeygroups = nullptr;
		unsigned nKeygroups = 0;
		if (!ReadSet(File, pKeygroups, m_pSetData[i], nKeygroups))
			continue;
		m_pSetKeygroups[i] = pKeygroups;
		mdaInstruments[i + 1].data = m_pSetData[i];
		mdaInstruments[i + 1].kgrp = pKeygroups;
		mdaInstruments[i + 1].nKeygroups = static_cast<int32_t>(nKeygroups);
		++m_nLoadedSets;
	}
	if (m_nLoadedSets < TypeCount - 1)
		LOGWARN("%u of %u sample sets found in %s, the other piano types play Rd I", m_nLoadedSets, TypeCount - 1,
		        Directory);

	m_pPiano = new (std::nothrow) mdaEPiano(static_cast<uint8_t>(m_nVoices));
	m_pEffects = new (std::nothrow) picofacecp::RefaceCpChain;
	if (!m_pPiano || !m_pEffects)
	{
		m_pInitError = "Out of memory";
		return false;
	}

	// Konstruktor mda počítá s 44,1 kHz: skutečný kmitočet a přepočet filtrů (update)
	m_pPiano->setSampleRate(static_cast<float>(m_nSampleRate));
	m_pPiano->resetVoices();
	m_pPiano->setVolume(100);
	m_pEffects->init(static_cast<float>(m_nSampleRate));
	m_pEffects->setVolume(1.0f);
	ApplyPreset(0);

	LOGNOTE("reface CP initialized at %d Hz, %u voices, %u/%u sample sets, %u B effects", m_nSampleRate, m_nVoices,
	        m_nLoadedSets, TypeCount - 1, static_cast<unsigned>(sizeof(picofacecp::RefaceCpChain)));
	return true;
}

void CRefaceCPSynth::GetVariantName(char* pBuffer, size_t nSize) const
{
	if (nSize)
		snprintf(pBuffer, nSize, "reface CP");
}

size_t CRefaceCPSynth::GetPresetCount() const
{
	return PresetCount;
}

void CRefaceCPSynth::GetPresetName(char* pBuffer, size_t nSize) const
{
	if (nSize)
		snprintf(pBuffer, nSize, "%s", Presets[m_nPreset].name);
}

bool CRefaceCPSynth::SetPreset(size_t nIndex)
{
	if (!m_pPiano || nIndex >= PresetCount)
		return false;

	m_Lock.Acquire();
	ApplyPreset(nIndex);
	m_Lock.Release();
	return true;
}

// Jako preset_apply PicoFaceCP: typ, parametry mda a celý řetězec efektů
void CRefaceCPSynth::ApplyPreset(size_t nIndex)
{
	const CpPreset& P = Presets[nIndex];
	m_nPreset = nIndex;
	m_pPiano->setInstrument(P.instrument);
	m_pEffects->setVoiceType(m_pPiano->getCurrentInstrument());
	for (int i = 0; i < 12; ++i)
		m_pPiano->setParameter(i, P.engine[i]);
	m_pEffects->setTremWahMode(P.twMode);
	m_pEffects->setChoPhaMode(P.cpMode);
	m_pEffects->setDelayMode(P.dlyMode);
	m_pEffects->setDrive(P.drive);
	m_pEffects->setTremWahDepth(P.twDepth);
	m_pEffects->setTremWahRate(P.twRate);
	m_pEffects->setChoPhaDepth(P.cpDepth);
	m_pEffects->setChoPhaSpeed(P.cpSpeed);
	m_pEffects->setDelayDepth(P.dlyDepth);
	m_pEffects->setDelayTime(P.dlyTime);
	m_pEffects->setReverbDepth(P.reverb);
}

unsigned CRefaceCPSynth::GetActiveVoices() const
{
	return m_pPiano ? static_cast<unsigned>(m_pPiano->getActiveVoices()) : 0;
}

const char* CRefaceCPSynth::GetTypeName() const
{
	return TypeNames[m_pPiano ? m_pPiano->getCurrentInstrument() : 0];
}

// Omni. CC podle reface CP (Data List: 1 hloubka trem/wah, 7 hlasitost, 11 expression,
// 64/66/67 pedály, 17-19 a 80-91 panel) a navíc ACRSynth: 71 hardness, 72 release,
// 74 treble a 75 decay (parametry mda-EPiano)
void CRefaceCPSynth::HandleMIDIShortMessage(u32 nMessage)
{
	const u8 nStatus = nMessage & 0xFF;

	// System reset
	if (nStatus == 0xFF)
	{
		AllSoundOff();
		return;
	}

	if (nStatus < 0x80 || nStatus >= 0xF0)
		return;

	const u8 nData1 = (nMessage >> 8) & 0x7F;
	const u8 nData2 = (nMessage >> 16) & 0x7F;
	const float nValue = nData2 / 127.0f;

	m_Lock.Acquire();
	switch (nStatus & 0xF0)
	{
		case 0x80:
			m_pPiano->noteOff(nData1);
			break;

		case 0x90:
			// Velocity 0 = note off; soft pedál (CC 67) ubere čtvrtinu velocity
			m_pPiano->noteOn(nData1, m_bSoftPedal && nData2 ? Utility::Max(nData2 * 3 / 4, 1) : nData2);
			break;

		case 0xB0:
			switch (nData1)
			{
				case 1:
				case 18: m_pEffects->setTremWahDepth(nValue); break;
				case 7: m_pEffects->setVolume(nValue); break;
				case 11: m_pEffects->setExpression(nValue); break;
				case 64: m_pPiano->processMidiController(0x40, nData2); break;
				case 66: m_pPiano->processMidiController(0x42, nData2); break;
				case 67: m_bSoftPedal = nData2 >= 64; break;
				case 17: m_pEffects->setTremWahMode(Zone3(nData2)); break;
				case 19: m_pEffects->setTremWahRate(nValue); break;
				case 80:
				{
					// Typ: 6 zón jako reface CP (0-21 Rd I … 107-127 CP)
					static const u8 Zones[TypeCount - 1] = {21, 42, 64, 85, 106};
					int nType = 0;
					while (nType < static_cast<int>(TypeCount) - 1 && nData2 > Zones[nType])
						++nType;
					m_pPiano->setInstrument(nType);
					m_pEffects->setVoiceType(m_pPiano->getCurrentInstrument());
					break;
				}
				case 81: m_pEffects->setDrive(nValue); break;
				case 85: m_pEffects->setChoPhaMode(Zone3(nData2)); break;
				case 86: m_pEffects->setChoPhaDepth(nValue); break;
				case 87: m_pEffects->setChoPhaSpeed(nValue); break;
				case 88: m_pEffects->setDelayMode(Zone3(nData2)); break;
				case 89: m_pEffects->setDelayDepth(nValue); break;
				case 90: m_pEffects->setDelayTime(nValue); break;
				case 91: m_pEffects->setReverbDepth(nValue); break;
				case 71: m_pPiano->setParameter(MDA_EP_HARDNESS, nValue); break;
				case 72: m_pPiano->setParameter(MDA_EP_RELEASE, nValue); break;
				case 74: m_pPiano->setParameter(MDA_EP_TREBLE, nValue); break;
				case 75: m_pPiano->setParameter(MDA_EP_DECAY, nValue); break;
				case 120:
					m_pPiano->resetVoices();
					m_pEffects->reset();
					break;
				case 121:
					m_pPiano->setPitchBend(8192);
					m_pEffects->setExpression(1.0f);
					m_bSoftPedal = false;
					m_pPiano->processMidiController(0x40, 0);
					m_pPiano->processMidiController(0x42, 0);
					m_pPiano->processMidiController(0x79, 0);
					break;
				case 123: m_pPiano->processMidiController(0x7B, 0); break;
				default: break;
			}
			break;

		case 0xC0:
			if (nData1 < PresetCount)
				ApplyPreset(nData1);
			break;

		case 0xE0:
			m_pPiano->setPitchBend(nData1 | (nData2 << 7));
			break;

		default:
			break;
	}
	m_Lock.Release();

	CSynthBase::HandleMIDIShortMessage(nMessage);
}

void CRefaceCPSynth::HandleMIDISysExMessage(const u8* pData, size_t nSize)
{
	// SysEx reface CP (blok TG) obal nepodporuje
}

bool CRefaceCPSynth::IsActive()
{
	m_Lock.Acquire();
	const bool bActive = m_pPiano->getActiveVoices() > 0 || m_nSilentFrames < m_nSampleRate / 2;
	m_Lock.Release();

	return bActive;
}

void CRefaceCPSynth::AllSoundOff()
{
	m_Lock.Acquire();
	m_pPiano->resetVoices();
	m_pEffects->reset();
	m_Lock.Release();

	CSynthBase::AllSoundOff();
}

void CRefaceCPSynth::SetMasterVolume(u8 nVolume)
{
	m_Lock.Acquire();
	m_nVolume = Utility::Clamp(nVolume, static_cast<u8>(0), static_cast<u8>(100)) / 100.0f;
	m_Lock.Release();
}

// Blok 16 vzorků: mdaEPiano (int16, pořadí výstupů R, L) a řetězec efektů
void CRefaceCPSynth::RenderBlock()
{
	s16 Left[BlockFrames], Right[BlockFrames];
	m_pPiano->process(Right, Left);
	for (unsigned i = 0; i < BlockFrames; ++i)
	{
		m_BlockL[i] = Left[i] / 32768.0f;
		m_BlockR[i] = Right[i] / 32768.0f;
	}
	m_pEffects->process(m_BlockL, m_BlockR, BlockFrames);
	m_nBlockPos = 0;
}

size_t CRefaceCPSynth::Render(float* pOutBuffer, size_t nFrames)
{
	m_Lock.Acquire();

	const float nGain = OutputGain * m_nGain * m_nVolume;
	float nPeak = 0.0f;
	for (size_t i = 0; i < nFrames; ++i)
	{
		if (m_nBlockPos == BlockFrames)
			RenderBlock();
		const float nL = m_BlockL[m_nBlockPos] * nGain, nR = m_BlockR[m_nBlockPos] * nGain;
		++m_nBlockPos;
		nPeak = Utility::Max(nPeak, Utility::Max(std::fabs(nL), std::fabs(nR)));
		pOutBuffer[i * 2] = SoftLimit(nL);
		pOutBuffer[i * 2 + 1] = SoftLimit(nR);
	}

	if (nPeak > SilenceThreshold)
		m_nSilentFrames = 0;
	else if (m_nSilentFrames < m_nSampleRate)
		m_nSilentFrames += nFrames;

	m_Lock.Release();
	return nFrames;
}

size_t CRefaceCPSynth::Render(s16* pOutBuffer, size_t nFrames)
{
	constexpr size_t ChunkFrames = 128;
	float FloatBuffer[ChunkFrames * 2];

	size_t nWritten = 0;
	while (nWritten < nFrames)
	{
		const size_t nCount = Utility::Min(nFrames - nWritten, ChunkFrames);
		Render(FloatBuffer, nCount);
		for (size_t i = 0; i < nCount * 2; ++i)
			pOutBuffer[nWritten * 2 + i] = static_cast<s16>(FloatBuffer[i] * 32767.0f);
		nWritten += nCount;
	}

	return nFrames;
}

void CRefaceCPSynth::ReportStatus() const
{
	if (!m_pUI)
		return;

	char Text[32];
	snprintf(Text, sizeof(Text), "reface CP %.16s", Presets[m_nPreset].name);
	m_pUI->ShowSystemMessage(Text);
}

void CRefaceCPSynth::UpdateLCD(CLCD& LCD, unsigned int nTicks)
{
	const unsigned nColumns = LCD.GetType() == CLCD::TType::Graphical ? 21 : LCD.Width();
	char Text[64];

	// Řádek 1 = preset, řádek 2 = skutečně hraný typ piana a hlasy
	snprintf(Text, sizeof(Text), "%-*.*s", static_cast<int>(nColumns - 2), static_cast<int>(nColumns - 2),
	         Presets[m_nPreset].name);
	LCD.Print(Text, 0, 0, true, false);

	if (LCD.Height() < 2)
		return;
	snprintf(Text, sizeof(Text), "CP %-8.8s %2u/%u", GetTypeName(), GetActiveVoices(), m_nVoices);
	LCD.Print(Text, 0, 1, true, false);

	if (LCD.GetType() == CLCD::TType::Graphical)
	{
		float ChannelLevels[16], PeakLevels[16];
		m_MIDIMonitor.GetChannelLevels(nTicks, ChannelLevels, PeakLevels, 0);
		float nLevel = 0.0f, nPeak = 0.0f;
		for (u8 i = 0; i < 16; ++i)
		{
			nLevel = Utility::Max(nLevel, ChannelLevels[i]);
			nPeak = Utility::Max(nPeak, PeakLevels[i]);
		}

		const u8 nHeight = LCD.Height();
		const u8 nWidth = LCD.Width();
		const u8 nX1 = nWidth - 5, nX2 = nWidth - 1;
		const u8 nBarHeight = static_cast<u8>(Utility::Clamp(nLevel, 0.0f, 1.0f) * nHeight);
		if (nBarHeight > 0)
			LCD.DrawFilledRect(nX1, nHeight - nBarHeight, nX2, nHeight - 1);
		const u8 nPeakY = nHeight - 1 - static_cast<u8>(Utility::Clamp(nPeak, 0.0f, 1.0f) * (nHeight - 1));
		LCD.DrawFilledRect(nX1, nPeakY, nX2, nPeakY);
	}
}
