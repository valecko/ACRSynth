//
// mellotronsynth.cpp
//
// mt32-pi - A baremetal MIDI synthesizer for Raspberry Pi
// Copyright (C) 2020-2023 Dale Whinham <daleyo@gmail.com>
//
// ACRSynth: Mellotron instrument of the Pico engine (PicoFaceMT, see
// mellotronsynth.h and docs/README_PICO.md).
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
#include "synth/mellotronsynth.h"
#include "utility.h"

#include "mello/engine.h"

LOGMODULE("mellotron");

// Banka enginu PicoFaceMT (bank.h): ukazatel na pásky načtené z SD karty
namespace mello
{
	const Instrument* kBank = nullptr;
	int kBankSize = 0;
}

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
	constexpr size_t ChunkFrames = 128;

	// Zesílení na úroveň ostatních nástrojů Pico: akord C-E-G-C 10 pásek bez něj
	// medián špiček 0,65, s 0,6 ~0,39 (tests/pico/pico_mellotron_test.cpp)
	constexpr float OutputGain = 0.6f;

	// Pásky v pořadí PicoFaceMT (mello_bank.cpp): název složky = název pásku
	// (tests/tape/make_ccby_sets.py), krátký název pro displej
	struct TTapeName
	{
		const char* pName;
		const char* pLabel;
	};
	const TTapeName TapeNames[CMellotronSynth::MaxTapes] = {
		{"Gc3 Brass", "Gc3Brass"},       {"M300A Violins", "M300A Vn"},  {"M300B Violin", "M300B Vn"},
		{"M400 Cello", "Cello"},         {"M400 Cmb Choir", "Choir"},    {"M400 String Section", "Strings"},
		{"M400 Woodwind2", "Woodwind"},  {"MKII 3 Violins", "3Violins"}, {"MKII Brass", "Brass"},
		{"MKII Flute", "Flute"},
	};

	// Klávesy G2-F5 (43-77) po třech na nahrávku jako PicoFaceMT; kořeny 43-79
	constexpr u8 FirstKey = 43;
	constexpr u8 LastKey = 77;
	constexpr unsigned MaxZones = 12;
	constexpr u8 LastRoot = 79;

	const char* const NoteNames[12] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};

	u32 ReadU32(const u8* p) { return p[0] | (p[1] << 8) | (p[2] << 16) | (static_cast<u32>(p[3]) << 24); }
	u16 ReadU16(const u8* p) { return static_cast<u16>(p[0] | (p[1] << 8)); }

	// Jedna nahrávka sady Tape: 16 bitů mono, smpl = kořenová nota a smyčka
	// (konec včetně); načte vzorky [0, konec smyčky + 1] (+1 pro interpolaci)
	struct TRecording
	{
		u8 nRoot;
		u32 nRate;
		u32 nLoopStart, nLoopEnd; // nLoopEnd za smyčkou; shodné = bez smyčky
		u32 nSamples;             // kolik vzorků načíst
		u32 nDataOffset;
	};

	bool ReadRecordingHeader(FIL& File, TRecording& Rec)
	{
		u8 Header[12];
		UINT nRead;
		if (f_read(&File, Header, sizeof(Header), &nRead) != FR_OK || nRead != sizeof(Header) ||
		    memcmp(Header, "RIFF", 4) || memcmp(Header + 8, "WAVE", 4))
			return false;

		bool bFormat = false, bSmpl = false;
		u32 nPos = 12, nDataBytes = 0;
		Rec.nDataOffset = 0;
		while (!Rec.nDataOffset)
		{
			u8 Chunk[8];
			if (f_read(&File, Chunk, sizeof(Chunk), &nRead) != FR_OK || nRead != sizeof(Chunk))
				return false;
			const u32 nSize = ReadU32(Chunk + 4);
			nPos += 8;
			if (!memcmp(Chunk, "data", 4))
			{
				Rec.nDataOffset = nPos;
				nDataBytes = nSize;
				break;
			}

			u8 Body[64];
			const u32 nBody = nSize < sizeof(Body) ? nSize : sizeof(Body);
			if (f_read(&File, Body, nBody, &nRead) != FR_OK || nRead != nBody)
				return false;
			if (!memcmp(Chunk, "fmt ", 4) && nBody >= 16)
			{
				bFormat = ReadU16(Body) == 1 && ReadU16(Body + 2) == 1 && ReadU16(Body + 14) == 16;
				Rec.nRate = ReadU32(Body + 4);
			}
			else if (!memcmp(Chunk, "smpl", 4) && nBody >= 36)
			{
				Rec.nRoot = static_cast<u8>(ReadU32(Body + 12));
				Rec.nLoopStart = Rec.nLoopEnd = 0;
				if (ReadU32(Body + 28) >= 1 && nBody >= 60)
				{
					Rec.nLoopStart = ReadU32(Body + 44);
					Rec.nLoopEnd = ReadU32(Body + 48) + 1;
				}
				bSmpl = true;
			}
			nPos += nSize + (nSize & 1);
			if (f_lseek(&File, nPos) != FR_OK)
				return false;
		}

		const u32 nTotal = nDataBytes / 2;
		if (!bFormat || !bSmpl || nTotal < 2 || Rec.nLoopStart > Rec.nLoopEnd || Rec.nLoopEnd >= nTotal)
			return false;
		Rec.nSamples = Rec.nLoopEnd > Rec.nLoopStart ? Rec.nLoopEnd + 1 : nTotal;
		return true;
	}
}

CMellotronSynth::CMellotronSynth(unsigned nSampleRate)
	: CSynthBase(nSampleRate),
	  m_pEngine(nullptr),
	  m_pTapes(nullptr),
	  m_pZones(nullptr),
	  m_pPCM{},
	  m_nTapes(0),
	  m_nPreset(0),
	  m_nGain(1.0f),
	  m_nVolume(1.0f),
	  m_nSilentFrames(0)
{
}

CMellotronSynth::~CMellotronSynth()
{
	delete m_pEngine;
	mello::kBank = nullptr;
	mello::kBankSize = 0;
	for (s16* pPCM : m_pPCM)
		delete[] pPCM;
	delete[] m_pZones;
	delete[] m_pTapes;
}

unsigned CMellotronSynth::GetVoices()
{
	return mello::kMaxVoices;
}

// Načte jeden pásek (složka <adresář>/<název>/, soubory <nota>.wav); nahrávky
// seřazené podle kořene, rozsahy kláves po třech od G2 jako PicoFaceMT
bool CMellotronSynth::LoadTape(const char* pDirectory, unsigned nTape)
{
	struct TFound
	{
		TRecording Rec;
		char Path[160];
	};
	TFound* pFound = new (std::nothrow) TFound[MaxZones];
	if (!pFound)
		return false;

	unsigned nZones = 0;
	u32 nTotal = 0, nRate = 0;
	for (u8 nNote = FirstKey; nNote <= LastRoot && nZones < MaxZones; ++nNote)
	{
		TFound& F = pFound[nZones];
		snprintf(F.Path, sizeof(F.Path), "%s/%s/%s%d.wav", pDirectory, TapeNames[nTape].pName, NoteNames[nNote % 12],
		         nNote / 12 - 1);
		FIL File;
		if (f_open(&File, F.Path, FA_READ | FA_OPEN_EXISTING) != FR_OK)
			continue;
		const bool bOk = ReadRecordingHeader(File, F.Rec) && F.Rec.nRoot == nNote && (!nRate || nRate == F.Rec.nRate);
		f_close(&File);
		if (!bOk)
		{
			LOGWARN("'%s': not a tape recording (16-bit mono WAV with smpl)", F.Path);
			continue;
		}
		nRate = F.Rec.nRate;
		nTotal += F.Rec.nSamples;
		++nZones;
	}

	if (!nZones)
	{
		delete[] pFound;
		return false;
	}

	s16* pPCM = new (std::nothrow) s16[nTotal];
	bool bOk = pPCM != nullptr;
	mello::Zone* pZones = m_pZones + m_nTapes * MaxZones;
	u32 nOffset = 0;
	for (unsigned i = 0; bOk && i < nZones; ++i)
	{
		const TRecording& Rec = pFound[i].Rec;
		FIL File;
		UINT nRead = 0;
		const UINT nBytes = Rec.nSamples * 2;
		bOk = f_open(&File, pFound[i].Path, FA_READ | FA_OPEN_EXISTING) == FR_OK;
		if (bOk)
		{
			bOk = f_lseek(&File, Rec.nDataOffset) == FR_OK && f_read(&File, pPCM + nOffset, nBytes, &nRead) == FR_OK &&
			      nRead == nBytes;
			f_close(&File);
		}

		const u8 nKeyLo = static_cast<u8>(FirstKey + i * 3);
		mello::Zone& Z = pZones[i];
		Z.keyLo = nKeyLo;
		Z.keyHi = static_cast<u8>(Utility::Min(nKeyLo + 2, static_cast<int>(LastKey)));
		Z.root = Rec.nRoot;
		Z.cents = 0;
		Z.start = nOffset;
		// engine čte i vzorek za pozicí (interpolace): poslední načtený je jen pro ni
		Z.end = nOffset + Rec.nSamples - 1;
		Z.loopStart = nOffset + Rec.nLoopStart;
		Z.loopEnd = nOffset + Rec.nLoopEnd;
		if (Rec.nLoopEnd <= Rec.nLoopStart)
			Z.loopStart = Z.loopEnd = Z.end;
		nOffset += Rec.nSamples;
	}
	delete[] pFound;

	if (!bOk)
	{
		delete[] pPCM;
		LOGWARN("Tape '%s': read error", TapeNames[nTape].pName);
		return false;
	}

	mello::Instrument& In = m_pTapes[m_nTapes];
	In.name = TapeNames[nTape].pName;
	In.label = TapeNames[nTape].pLabel;
	In.pcm = pPCM;
	In.zones = pZones;
	In.numZones = static_cast<u8>(nZones);
	In.sampleRate = nRate;
	m_pPCM[m_nTapes++] = pPCM;
	LOGNOTE("Tape '%s': %u recordings, %u kB", In.name, nZones, static_cast<unsigned>(nTotal * 2 / 1024));
	return true;
}

bool CMellotronSynth::Initialize()
{
	if (m_nSampleRate > MaxSampleRate)
	{
		LOGERR("Sample rate %d Hz not supported (max. %d Hz)", m_nSampleRate, MaxSampleRate);
		m_pInitError = "Sample rate > 96 kHz";
		return false;
	}

	const CConfig* const pConfig = CConfig::Get();
	m_nGain = pConfig->PicoMellotronGain;
	const char* pPath = pConfig->PicoMellotronPath;
	char Directory[128];
	snprintf(Directory, sizeof(Directory), strchr(pPath, ':') ? "%s" : "SD:%s", pPath);

	m_pTapes = new (std::nothrow) mello::Instrument[MaxTapes];
	m_pZones = new (std::nothrow) mello::Zone[MaxTapes * MaxZones];
	m_pEngine = new (std::nothrow) mello::Engine();
	if (!m_pTapes || !m_pZones || !m_pEngine)
	{
		m_pInitError = "Out of memory";
		return false;
	}

	for (unsigned i = 0; i < MaxTapes; ++i)
		LoadTape(Directory, i);
	if (!m_nTapes)
	{
		LOGERR("No Mellotron tapes in '%s' (tape/<tape>/<note>.wav)", Directory);
		m_pInitError = "No tapes in tape/";
		return false;
	}

	mello::kBank = m_pTapes;
	mello::kBankSize = static_cast<int>(m_nTapes);
	m_pEngine->init(static_cast<float>(m_nSampleRate));
	m_nPreset = static_cast<size_t>(m_pEngine->trackInstrument(0));

	LOGNOTE("Mellotron initialized at %d Hz, %u tapes, %u voices", m_nSampleRate, static_cast<unsigned>(m_nTapes),
	        GetVoices());
	return true;
}

void CMellotronSynth::GetVariantName(char* pBuffer, size_t nSize) const
{
	if (nSize)
		snprintf(pBuffer, nSize, "Mellotron");
}

void CMellotronSynth::GetPresetName(char* pBuffer, size_t nSize) const
{
	if (nSize)
		snprintf(pBuffer, nSize, "%s", m_nPreset < m_nTapes ? m_pTapes[m_nPreset].name : "");
}

// Pásek na stopu; platí od další noty (PicoFaceMT)
void CMellotronSynth::SelectTape(int nTrack, size_t nTape)
{
	if (nTape >= m_nTapes)
		return;
	m_pEngine->setTrackInstrument(nTrack, static_cast<int>(nTape));
	if (nTrack == 0)
		m_nPreset = nTape;
}

bool CMellotronSynth::SetPreset(size_t nIndex)
{
	if (!m_pEngine || nIndex >= m_nTapes)
		return false;

	// Preset = pásek na stopě A, volič na A
	m_Lock.Acquire();
	SelectTape(0, nIndex);
	m_pEngine->setParam(mello::kTrack, 0.0f);
	m_Lock.Release();
	return true;
}

const mello::Instrument* CMellotronSynth::GetTape(size_t nIndex) const
{
	return nIndex < m_nTapes ? &m_pTapes[nIndex] : nullptr;
}

int CMellotronSynth::GetTrackTape(int nTrack) const
{
	return m_pEngine ? m_pEngine->trackInstrument(nTrack) : -1;
}

unsigned CMellotronSynth::GetActiveVoices() const
{
	return m_pEngine ? static_cast<unsigned>(m_pEngine->activeVoices()) : 0;
}

// Omni; CC podle PicoFaceMT (3, 7, 12, 13, 64, 71-74, 120, 123, program change)
// a navíc ACRSynth: 14-16 pásek na stopě A / B / C, 75 cvaknutí, 76 tah pásku,
// 77 citlivost na velocity, 78 doběh pásku (8 s), 79 návrat pásku, 121 reset
void CMellotronSynth::HandleMIDIShortMessage(u32 nMessage)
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
	mello::Engine& E = *m_pEngine;

	m_Lock.Acquire();
	switch (nStatus & 0xF0)
	{
		case 0x80:
			E.noteOff(nData1);
			break;

		case 0x90:
			E.noteOn(nData1, nData2);
			break;

		case 0xB0:
			switch (nData1)
			{
				case 3: E.setParam(mello::kTrack, nValue); break;
				case 7: E.setParam(mello::kVolume, nValue); break;
				case 12: E.setParam(mello::kWow, nValue); break;
				case 13: E.setParam(mello::kFlutter, nValue); break;
				case 14:
				case 15:
				case 16:
					SelectTape(nData1 - 14, static_cast<size_t>(nData2) * m_nTapes / 128);
					break;
				case 64: E.sustainPedal(nData2 >= 64); break;
				case 71: E.setParam(mello::kDrive, nValue); break;
				case 72: E.setParam(mello::kRelease, nValue); break;
				case 73: E.setParam(mello::kAttack, nValue); break;
				case 74: E.setParam(mello::kTone, nValue); break;
				case 75: E.setParam(mello::kClick, nValue); break;
				case 76: E.setParam(mello::kKeyDrag, nValue); break;
				case 77: E.setParam(mello::kVelocity, nValue); break;
				case 78: E.setParam(mello::kTapeLimit, nValue); break;
				case 79: E.setParam(mello::kRewind, nValue); break;
				case 120:
				case 123:
					E.allNotesOff();
					break;
				case 121:
					E.pitchBend(0.0f);
					E.sustainPedal(false);
					break;
				default:
					break;
			}
			break;

		case 0xC0: // program change 0-9 = pásek na stopě A (PicoFaceMT)
			SelectTape(0, nData1);
			break;

		case 0xE0:
			E.pitchBend((static_cast<int>(nData1 | (nData2 << 7)) - 8192) / 8192.0f);
			break;

		default:
			break;
	}
	m_Lock.Release();

	CSynthBase::HandleMIDIShortMessage(nMessage);
}

void CMellotronSynth::HandleMIDISysExMessage(const u8* pData, size_t nSize)
{
	// PicoFaceMT SysEx nemá
}

bool CMellotronSynth::IsActive()
{
	m_Lock.Acquire();
	const bool bActive = m_pEngine->activeVoices() > 0 || m_nSilentFrames < m_nSampleRate / 2;
	m_Lock.Release();

	return bActive;
}

void CMellotronSynth::AllSoundOff()
{
	m_Lock.Acquire();
	m_pEngine->allNotesOff();
	m_Lock.Release();

	CSynthBase::AllSoundOff();
}

void CMellotronSynth::SetMasterVolume(u8 nVolume)
{
	m_Lock.Acquire();
	m_nVolume = Utility::Clamp(nVolume, static_cast<u8>(0), static_cast<u8>(100)) / 100.0f;
	m_Lock.Release();
}

size_t CMellotronSynth::Render(float* pOutBuffer, size_t nFrames)
{
	float Mono[ChunkFrames];

	m_Lock.Acquire();

	const float nGain = OutputGain * m_nGain * m_nVolume;
	float nPeak = 0.0f;
	size_t nDone = 0;
	while (nDone < nFrames)
	{
		const size_t nCount = Utility::Min(nFrames - nDone, ChunkFrames);
		m_pEngine->process(Mono, static_cast<int>(nCount));
		for (size_t i = 0; i < nCount; ++i)
		{
			const float nSample = Mono[i] * nGain;
			nPeak = Utility::Max(nPeak, std::fabs(nSample));
			pOutBuffer[(nDone + i) * 2] = pOutBuffer[(nDone + i) * 2 + 1] = SoftLimit(nSample);
		}
		nDone += nCount;
	}

	if (nPeak > SilenceThreshold)
		m_nSilentFrames = 0;
	else if (m_nSilentFrames < m_nSampleRate)
		m_nSilentFrames += nFrames;

	m_Lock.Release();
	return nFrames;
}

size_t CMellotronSynth::Render(s16* pOutBuffer, size_t nFrames)
{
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

void CMellotronSynth::ReportStatus() const
{
	if (!m_pUI)
		return;

	char Name[32], Text[40];
	GetPresetName(Name, sizeof(Name));
	snprintf(Text, sizeof(Text), "Mellotron %.20s", Name);
	m_pUI->ShowSystemMessage(Text);
}

void CMellotronSynth::UpdateLCD(CLCD& LCD, unsigned int nTicks)
{
	const unsigned nColumns = LCD.GetType() == CLCD::TType::Graphical ? 21 : LCD.Width();
	char Text[64], Name[48];

	// Řádek 1 = pásek na stopě A, řádek 2 = poloha voliče stop a hlasy
	GetPresetName(Name, sizeof(Name));
	snprintf(Text, sizeof(Text), "%-*.*s", static_cast<int>(nColumns - 2), static_cast<int>(nColumns - 2), Name);
	LCD.Print(Text, 0, 0, true, false);

	if (LCD.Height() < 2)
		return;
	static const char* const TrackNames[] = {"A", "A+B", "B", "B+C", "C"};
	const int nTrack = static_cast<int>(m_pEngine->param(mello::kTrack) * 4.0f + 0.5f);
	snprintf(Text, sizeof(Text), "MT trk %-3s %2u/%u", TrackNames[Utility::Clamp(nTrack, 0, 4)], GetActiveVoices(),
	         GetVoices());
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
