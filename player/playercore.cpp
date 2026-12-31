//
// playercore.cpp
//
// ACRMidiPlayer: jádro bez okna (viz playercore.h).
//
// This file is part of ACRSynth (mt32-pi fork), GPLv3+.
//

#include "playercore.h"

#include <string.h>

#include <circle/timer.h>

#include "synth/synthbase.h"

CPlayerCore::CPlayerCore()
	: m_nClock(0),
	  m_nClockRemainder(0)
{
	memset(m_Programs, Unknown, sizeof(m_Programs));
	memset(m_Used, 0, sizeof(m_Used));
	memset(m_Notes, 0, sizeof(m_Notes));
	m_Player.SetHost(this);
}

void CPlayerCore::Initialize()
{
	m_Engines.Initialize();
}

bool CPlayerCore::SelectEngine(unsigned nIndex)
{
	// Přehrávač si pamatuje ukazatel na engine: starý utiší a pustí, než zanikne;
	// nový (jiný než nullptr) pak dostane programy a ovladače kanálů
	m_Player.Update(m_nClock, nullptr, false);
	return m_Engines.Select(nIndex);
}

bool CPlayerCore::StepVariant(int nDelta)
{
	if (!m_Engines.StepVariant(nDelta))
		return false;
	m_Player.RequestChase();
	return true;
}

bool CPlayerCore::Play(const u8* pData, size_t nSize, const char* pName)
{
	const bool bResult = m_Player.PlayData(pData, nSize, pName);
	memset(m_Programs, Unknown, sizeof(m_Programs));
	memset(m_Used, 0, sizeof(m_Used));
	memset(m_Notes, 0, sizeof(m_Notes));
	m_Monitor.AllNotesOff();
	return bResult;
}

void CPlayerCore::Render(s16* pOutBuffer, size_t nFrames)
{
	const unsigned nRate = GetSampleRate();
	while (nFrames)
	{
		const size_t nChunk = nFrames < ChunkFrames ? nFrames : ChunkFrames;

		// Čas skladby podle vyrobených vzorků, zlomek mikrosekundy se přenáší
		m_nClockRemainder += static_cast<u64>(nChunk) * 1000000;
		m_nClock += static_cast<unsigned>(m_nClockRemainder / nRate);
		m_nClockRemainder %= nRate;

		CSynthBase* const pSynth = m_Engines.GetSynth();
		m_Player.Update(m_nClock, pSynth, false);
		if (pSynth)
			pSynth->Render(pOutBuffer, nChunk);
		else
			memset(pOutBuffer, 0, nChunk * 2 * sizeof(s16));

		pOutBuffer += nChunk * 2;
		nFrames -= nChunk;
	}
}

int CPlayerCore::GetProgram(unsigned nChannel) const
{
	if (nChannel >= ChannelCount || !m_Used[nChannel])
		return -1;
	return m_Programs[nChannel] == Unknown ? 0 : m_Programs[nChannel];
}

int CPlayerCore::GetNote(unsigned nChannel) const
{
	if (nChannel >= ChannelCount)
		return -1;
	for (int nNote = 127; nNote >= 0; --nNote)
		if (m_Notes[nChannel][nNote / 32] & 1u << (nNote % 32))
			return nNote;
	return -1;
}

void CPlayerCore::GetLevels(float* pLevels, float* pPeaks)
{
	m_Monitor.GetChannelLevels(CTimer::GetClockTicks(), pLevels, pPeaks);
}

void CPlayerCore::PlayerShortMessage(u32 nMessage)
{
	const u8 nStatus = nMessage & 0xFF;
	const u8 nData1 = nMessage >> 8 & 0x7F;
	const u8 nData2 = nMessage >> 16 & 0x7F;
	const u8 nChannel = nStatus & 0x0F;

	switch (nStatus & 0xF0)
	{
		case 0x90:
			if (nData2)
			{
				m_Notes[nChannel][nData1 / 32] |= 1u << (nData1 % 32);
				m_Used[nChannel] = true;
				break;
			}
			// fallthrough: nota s nulovou rychlostí je note off
		case 0x80:
			m_Notes[nChannel][nData1 / 32] &= ~(1u << (nData1 % 32));
			break;
		case 0xB0:
			if (nData1 == 120 || nData1 == 123)
				memset(m_Notes[nChannel], 0, sizeof(m_Notes[nChannel]));
			break;
		case 0xC0:
			m_Programs[nChannel] = nData1;
			m_Used[nChannel] = true;
			break;
		default:
			break;
	}

	m_Monitor.OnShortMessage(nMessage);
	if (CSynthBase* const pSynth = m_Engines.GetSynth())
		pSynth->HandleMIDIShortMessage(nMessage);
}

void CPlayerCore::PlayerSysExMessage(const u8* pData, size_t nSize)
{
	if (CSynthBase* const pSynth = m_Engines.GetSynth())
		pSynth->HandleMIDISysExMessage(pData, nSize);
}
