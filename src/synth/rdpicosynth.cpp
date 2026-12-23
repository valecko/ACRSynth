//
// rdpicosynth.cpp
//
// mt32-pi - A baremetal MIDI synthesizer for Raspberry Pi
// Copyright (C) 2020-2023 Dale Whinham <daleyo@gmail.com>
//
// ACRSynth: RD instrument of the Pico engine (PicoFaceRD, see rdpicosynth.h
// and docs/README_PICO.md). MIDI a pedál podle RD_Midi.cpp a
// RD_Synth_Bridge_v2.cpp (PicoFaceRD).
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
#include "synth/rdpicosynth.h"
#include "utility.h"

#include "rd_cc_map.h"
#include "rd_effects.h"
#include "rd_engine/rd_new_engine.h"

LOGMODULE("rdpico");

// Tabulky a banky enginu PicoFaceRD (rom_tables.h): ukazatele do CRDPicoData
const uint32_t* rd_phase_exp_table = nullptr;
const uint16_t* rd_samples_exp_table = nullptr;
const uint32_t* rd_samples_pk4_a = nullptr;
const uint32_t* rd_samples_pk4_b = nullptr;
const uint32_t* rd_samples_pk4_m = nullptr;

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
	constexpr unsigned MaxSampleRate = 96000;
	constexpr unsigned EngineBlock = 32;

	// RD_Synth_Bridge_v2: rezerva 0,5 za efekty (akordy pod pedálem); zbytek
	// zesílení obalu (bez ROM neověřeno poslechem, viz TODO_PICO.md)
	constexpr float BridgeTrim = 0.5f;
	constexpr float OutputGain = 1.0f;

	// SA čip má pevný počet slotů: 16 hlasů při 20 kHz, 10 při 32 kHz (servisní manuály)
	unsigned VoiceLimit(unsigned nRate) { return 320000 / nRate; }

	struct TReadContext
	{
		char Directory[128];
	};

	// Soubor ROM ze složky na kartě (velikost musí sedět; FatFs nerozlišuje velikost písmen)
	bool ReadFile(const char* pName, u8* pBuffer, size_t nSize, void* pContext)
	{
		const TReadContext* pRead = static_cast<const TReadContext*>(pContext);
		char Path[192];
		snprintf(Path, sizeof(Path), "%s/%s", pRead->Directory, pName);

		FIL File;
		if (f_open(&File, Path, FA_READ | FA_OPEN_EXISTING) != FR_OK)
			return false;
		UINT nRead = 0;
		const bool bOk = f_size(&File) == nSize && f_read(&File, pBuffer, nSize, &nRead) == FR_OK && nRead == nSize;
		f_close(&File);
		return bOk;
	}
}

CRDPicoSynth::CRDPicoSynth(unsigned nSampleRate)
	: CSynthBase(nSampleRate),
	  m_pEngine(nullptr),
	  m_pFX(nullptr),
	  m_Patches{},
	  m_nPatches(0),
	  m_nPreset(0),
	  m_nVoiceLimit(16),
	  m_bPedal(false),
	  m_DeferredOff{},
	  m_nStep(1.0f),
	  m_nPhase(1.0f),
	  m_HistoryL{},
	  m_HistoryR{},
	  m_Block{},
	  m_BlockL{},
	  m_BlockR{},
	  m_nBlockPos(0),
	  m_nBlockLen(0),
	  m_nGain(1.0f),
	  m_nVolume(1.0f),
	  m_nSilentFrames(0)
{
}

CRDPicoSynth::~CRDPicoSynth()
{
	delete m_pEngine;
	delete m_pFX;
	rd_phase_exp_table = nullptr;
	rd_samples_exp_table = nullptr;
	rd_samples_pk4_a = rd_samples_pk4_b = rd_samples_pk4_m = nullptr;
}

bool CRDPicoSynth::Initialize()
{
	if (m_nSampleRate > MaxSampleRate)
	{
		LOGERR("Sample rate %d Hz not supported (max. %d Hz)", m_nSampleRate, MaxSampleRate);
		m_pInitError = "Sample rate > 96 kHz";
		return false;
	}

	const CConfig* const pConfig = CConfig::Get();
	m_nGain = pConfig->PicoRDGain;
	const char* pPath = pConfig->PicoRDPath;
	TReadContext Read;
	snprintf(Read.Directory, sizeof(Read.Directory), strchr(pPath, ':') ? "%s" : "SD:%s", pPath);

	if (!m_Data.Load(ReadFile, &Read))
	{
		LOGERR("No complete MKS-20 or MK-80 ROM set in '%s' (missing %s)", Read.Directory,
		       m_Data.GetMissing() ? m_Data.GetMissing() : "?");
		m_pInitError = "Missing MKS-20 ROMs";
		return false;
	}

	m_pEngine = new (std::nothrow) RdNewEngine();
	m_pFX = new (std::nothrow) RD_VintageFX();
	if (!m_pEngine || !m_pFX)
	{
		m_pInitError = "Out of memory";
		return false;
	}

	rd_phase_exp_table = m_Data.GetPhaseExpTable();
	rd_samples_exp_table = m_Data.GetSamplesExpTable();
	// Chybějící model: banka ukazuje na jinou (jeho patche se nevyberou)
	const u32* pAny = m_Data.GetBank(0) ? m_Data.GetBank(0) : m_Data.GetBank(2);
	rd_samples_pk4_a = m_Data.GetBank(0) ? m_Data.GetBank(0) : pAny;
	rd_samples_pk4_b = m_Data.GetBank(1) ? m_Data.GetBank(1) : pAny;
	rd_samples_pk4_m = m_Data.GetBank(2) ? m_Data.GetBank(2) : pAny;

	for (unsigned nPatch = 0; nPatch < CRDPicoData::PatchCount; ++nPatch)
		if (m_Data.HasPatch(nPatch))
			m_Patches[m_nPatches++] = static_cast<u8>(nPatch);

	m_pFX->init(static_cast<float>(CRDPicoData::GetSampleRate(m_Patches[0])));
	if (!SelectPatch(0))
	{
		LOGERR("ROM set does not give a valid patch table");
		m_pInitError = "Bad MKS-20 ROMs";
		return false;
	}

	LOGNOTE("RD initialized at %d Hz: %s%s, %u patches, %u kB", m_nSampleRate, m_Data.HasModel(0) ? "MKS-20 " : "",
	        m_Data.HasModel(1) ? "MK-80" : "", static_cast<unsigned>(m_nPatches),
	        static_cast<unsigned>(m_Data.GetMemoryBytes() / 1024));
	return true;
}

// Balíček patche, limit hlasů, kmitočet efektů a převzorkování (pod zámkem volajícího)
bool CRDPicoSynth::SelectPatch(size_t nPreset)
{
	if (nPreset >= m_nPatches)
		return false;
	const unsigned nPatch = m_Patches[nPreset];
	std::vector<u8> Pack;
	if (!m_Data.MakePack(nPatch, Pack))
		return false;

	const unsigned nOldRate = GetEngineRate();
	m_Pack.swap(Pack);
	if (!m_pEngine->loadPack(m_Pack.data(), m_Pack.size()))
		return false;
	m_nPreset = nPreset;

	const unsigned nRate = CRDPicoData::GetSampleRate(nPatch);
	m_nVoiceLimit = VoiceLimit(nRate);
	m_pEngine->setVoiceLimit(static_cast<uint8_t>(m_nVoiceLimit));
	if (nRate != nOldRate)
		m_pFX->setSampleRate(static_cast<float>(nRate));
	m_nStep = static_cast<float>(nRate) / static_cast<float>(m_nSampleRate);
	m_bPedal = false;
	memset(m_DeferredOff, 0, sizeof(m_DeferredOff));
	return true;
}

void CRDPicoSynth::GetVariantName(char* pBuffer, size_t nSize) const
{
	if (nSize)
		snprintf(pBuffer, nSize, "RD");
}

void CRDPicoSynth::GetPresetName(char* pBuffer, size_t nSize) const
{
	if (nSize)
		snprintf(pBuffer, nSize, "%s", m_nPatches ? CRDPicoData::GetPatchName(GetPatch()) : "");
}

bool CRDPicoSynth::SetPreset(size_t nIndex)
{
	if (!m_pEngine || nIndex >= m_nPatches)
		return false;

	m_Lock.Acquire();
	const bool bOk = SelectPatch(nIndex);
	m_Lock.Release();
	return bOk;
}

unsigned CRDPicoSynth::GetActiveVoices() const
{
	return m_pEngine ? static_cast<unsigned>(m_pEngine->activeVoices()) : 0;
}

// RD_Midi: noty mimo 21-108 o oktávy do rozsahu balíčků
u8 CRDPicoSynth::FoldNote(u8 nNote)
{
	while (nNote < 21)
		nNote += 12;
	while (nNote > 108)
		nNote -= 12;
	return nNote;
}

void CRDPicoSynth::SetFxParam(u8 nParam, float nValue)
{
	m_pFX->setParam(nParam, nValue);
}

// Omni; CC podle PicoFaceRD (rd_cc_map.h): 64 pedál, 92 / 93 / 95 tremolo / chorus /
// phaser zap., 94 ladění ±50 centů, 102-111 parametry efektů, 108 hlasitost, 121, 123;
// navíc ACRSynth: 7 hlasitost (jako 108), 120. Program change mod 16 = patch.
void CRDPicoSynth::HandleMIDIShortMessage(u32 nMessage)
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
	RdNewEngine& E = *m_pEngine;

	m_Lock.Acquire();
	switch (nStatus & 0xF0)
	{
		case 0x80:
		case 0x90:
		{
			const u8 nNote = FoldNote(nData1);
			if ((nStatus & 0xF0) == 0x90 && nData2)
			{
				E.noteOn(nNote, nData2);
				m_DeferredOff[nNote >> 5] &= ~(1u << (nNote & 31));
			}
			else if (m_bPedal)
				m_DeferredOff[nNote >> 5] |= 1u << (nNote & 31);
			else
				E.noteOff(nNote);
			break;
		}

		case 0xB0:
			switch (nData1)
			{
				case 7:
					SetFxParam(RD_PARAM_VOLUME, nData2 / 127.0f);
					break;

				case 64:
					m_bPedal = nData2 >= 64;
					if (!m_bPedal)
					{
						for (unsigned w = 0; w < 4; ++w)
							for (unsigned b = 0; b < 32; ++b)
								if (m_DeferredOff[w] & (1u << b))
									E.noteOff(static_cast<u8>(w * 32 + b));
						memset(m_DeferredOff, 0, sizeof(m_DeferredOff));
					}
					break;

				case 94:
				{
					const int nCents = (nData2 * 100 + 63) / 127 - 50;
					E.setMasterTune(static_cast<u32>(powf(2.0f, nCents / 1200.0f) * 65536.0f + 0.5f));
					break;
				}

				case 120:
				case 123:
					m_bPedal = false;
					memset(m_DeferredOff, 0, sizeof(m_DeferredOff));
					E.allNotesOff();
					break;

				case 121:
					m_bPedal = false;
					memset(m_DeferredOff, 0, sizeof(m_DeferredOff));
					E.setPitchBend(65536);
					break;

				default:
				{
					const int nParam = rdParamForCc(nData1);
					if (nParam < 0 || nParam == RD_PARAM_MASTER_TUNE)
						break;
					const bool bToggle = nParam == RD_PARAM_CHORUS_ON || nParam == RD_PARAM_TREM_ON ||
					                     nParam == RD_PARAM_PHASER_ON || nParam == RD_PARAM_DAC_FILTER_ON;
					SetFxParam(static_cast<u8>(nParam), bToggle ? (nData2 >= 64 ? 1.0f : 0.0f) : nData2 / 127.0f);
					break;
				}
			}
			break;

		case 0xC0:
			for (size_t i = 0; i < m_nPatches; ++i)
				if (m_Patches[i] == nData1 % CRDPicoData::PatchCount)
					SelectPatch(i);
			break;

		case 0xE0:
		{
			// MK-80: bender ±2 půltóny
			const float nSemitones = (static_cast<int>(nData1 | (nData2 << 7)) - 8192) * (2.0f / 8192.0f);
			E.setPitchBend(static_cast<u32>(powf(2.0f, nSemitones / 12.0f) * 65536.0f + 0.5f));
			break;
		}

		default:
			break;
	}
	m_Lock.Release();

	CSynthBase::HandleMIDIShortMessage(nMessage);
}

void CRDPicoSynth::HandleMIDISysExMessage(const u8* pData, size_t nSize)
{
	// PicoFaceRD SysEx nemá (MK-80 jím mění RAM patchů, balíčky jsou pevné)
}

bool CRDPicoSynth::IsActive()
{
	m_Lock.Acquire();
	const bool bActive = m_pEngine->activeVoices() > 0 || m_nSilentFrames < m_nSampleRate / 2;
	m_Lock.Release();

	return bActive;
}

void CRDPicoSynth::AllSoundOff()
{
	m_Lock.Acquire();
	m_bPedal = false;
	memset(m_DeferredOff, 0, sizeof(m_DeferredOff));
	m_pEngine->allNotesOff();
	m_Lock.Release();

	CSynthBase::AllSoundOff();
}

void CRDPicoSynth::SetMasterVolume(u8 nVolume)
{
	m_Lock.Acquire();
	m_nVolume = Utility::Clamp(nVolume, static_cast<u8>(0), static_cast<u8>(100)) / 100.0f;
	m_Lock.Release();
}

// Další vzorek enginu (na jeho kmitočtu) přes efekty do historie převzorkování
void CRDPicoSynth::PullEngineFrame()
{
	if (m_nBlockPos == m_nBlockLen)
	{
		memset(m_Block, 0, sizeof(s32) * EngineBlock);
		m_pEngine->renderBlock(m_Block, EngineBlock);
		for (unsigned i = 0; i < EngineBlock; ++i)
		{
			m_pFX->process(m_Block[i] * (1.0f / 131072.0f), &m_BlockL[i], &m_BlockR[i]);
			m_BlockL[i] *= BridgeTrim;
			m_BlockR[i] *= BridgeTrim;
		}
		m_nBlockPos = 0;
		m_nBlockLen = EngineBlock;
	}

	for (unsigned k = 0; k < 3; ++k)
	{
		m_HistoryL[k] = m_HistoryL[k + 1];
		m_HistoryR[k] = m_HistoryR[k + 1];
	}
	m_HistoryL[3] = m_BlockL[m_nBlockPos];
	m_HistoryR[3] = m_BlockR[m_nBlockPos];
	++m_nBlockPos;
}

size_t CRDPicoSynth::Render(float* pOutBuffer, size_t nFrames)
{
	// Hermite (4 body): výstup leží mezi History[1] a History[2] ve fázi m_nPhase
	auto Hermite = [](const float* x, float t) {
		const float c1 = 0.5f * (x[2] - x[0]);
		const float c2 = x[0] - 2.5f * x[1] + 2.0f * x[2] - 0.5f * x[3];
		const float c3 = 0.5f * (x[3] - x[0]) + 1.5f * (x[1] - x[2]);
		return ((c3 * t + c2) * t + c1) * t + x[1];
	};

	m_Lock.Acquire();

	const float nGain = OutputGain * m_nGain * m_nVolume;
	float nPeak = 0.0f;
	for (size_t i = 0; i < nFrames; ++i)
	{
		while (m_nPhase >= 1.0f)
		{
			PullEngineFrame();
			m_nPhase -= 1.0f;
		}

		const float nL = Hermite(m_HistoryL, m_nPhase) * nGain;
		const float nR = Hermite(m_HistoryR, m_nPhase) * nGain;
		m_nPhase += m_nStep;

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

size_t CRDPicoSynth::Render(s16* pOutBuffer, size_t nFrames)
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

void CRDPicoSynth::ReportStatus() const
{
	if (!m_pUI)
		return;

	char Name[32], Text[40];
	GetPresetName(Name, sizeof(Name));
	snprintf(Text, sizeof(Text), "RD %.20s", Name);
	m_pUI->ShowSystemMessage(Text);
}

void CRDPicoSynth::UpdateLCD(CLCD& LCD, unsigned int nTicks)
{
	const unsigned nColumns = LCD.GetType() == CLCD::TType::Graphical ? 21 : LCD.Width();
	char Text[64], Name[48];

	// Řádek 1 = patch, řádek 2 = kmitočet patche a hlasy
	GetPresetName(Name, sizeof(Name));
	snprintf(Text, sizeof(Text), "%-*.*s", static_cast<int>(nColumns - 2), static_cast<int>(nColumns - 2), Name);
	LCD.Print(Text, 0, 0, true, false);

	if (LCD.Height() < 2)
		return;
	snprintf(Text, sizeof(Text), "RD %2ukHz %2u/%u", GetEngineRate() / 1000, GetActiveVoices(), m_nVoiceLimit);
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
