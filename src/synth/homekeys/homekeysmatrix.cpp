//
// homekeysmatrix.cpp
//
// ACRSynth: engine Home Keys – převod MIDI na stisky klávesové matice a
// tlačítek panelu pro stroje bez MIDI (viz homekeysmachine.h).
//
// This file is part of ACRSynth (mt32-pi fork), GPLv3+.
//

#include "synth/homekeys/homekeysmachine.h"

namespace
{
	// Nejkratší stisk / uvolnění klávesy: firmware skenuje matici po několika ms
	constexpr unsigned KeyHoldMillis = 12;
	// Tlačítka panelu firmware čte pomaleji a s ošetřením zákmitů
	constexpr unsigned ButtonHoldMillis = 60;
	constexpr unsigned MaxButtons = 8;
}

CKeyMatrixMachine::CKeyMatrixMachine(unsigned nLowNote, unsigned nHighNote, double nNativeRate)
	: m_nTime(0),
	  m_nLowNote(nLowNote),
	  m_nHighNote(nHighNote),
	  m_nHold(static_cast<uint64_t>(nNativeRate * KeyHoldMillis / 1000.0)),
	  m_nPanelFree(0),
	  m_nQueued(0)
{
	for (unsigned i = 0; i < InputCount; ++i)
	{
		m_bDown[i] = false;
		m_bPlanned[i] = false;
		m_nFree[i] = 0;
	}
}

unsigned CKeyMatrixMachine::FoldNote(unsigned nNote) const
{
	while (nNote < m_nLowNote)
		nNote += 12;
	while (nNote > m_nHighNote)
		nNote -= 12;
	return nNote;
}

bool CKeyMatrixMachine::Schedule(unsigned nCode, bool bDown, uint64_t nEarliest)
{
	if (m_bPlanned[nCode] == bDown)
		return true;
	if (m_nQueued >= QueueSize)
		return false;

	const uint64_t nTime = nEarliest > m_nFree[nCode] ? nEarliest : m_nFree[nCode];
	m_Queue[m_nQueued++] = {nTime, static_cast<uint8_t>(nCode), bDown};
	m_bPlanned[nCode] = bDown;
	m_nFree[nCode] = nTime + m_nHold;
	return true;
}

bool CKeyMatrixMachine::ShortMessage(uint32_t nMessage)
{
	const uint8_t nStatus = nMessage & 0xFF;
	const uint8_t nData1 = (nMessage >> 8) & 0x7F;
	const uint8_t nData2 = (nMessage >> 16) & 0x7F;

	switch (nStatus & 0xF0)
	{
	case 0x90:
		if (nData2)
		{
			// klávesy nemají dynamiku: velocity se ignoruje
			const unsigned nKey = FoldNote(nData1);
			bool bOk = true;
			if (m_bPlanned[nKey])
				bOk = Schedule(nKey, false, m_nTime);
			return Schedule(nKey, true, m_nTime) && bOk;
		}
		// note on s velocity 0 = note off
		// fall through
	case 0x80:
		return Schedule(FoldNote(nData1), false, m_nTime);

	case 0xB0:
		if (nData1 == 120 || nData1 == 123)
			AllNotesOff();
		return true;

	case 0xC0:
	{
		unsigned Buttons[MaxButtons];
		const unsigned nCount = VoiceButtons(nData1, Buttons, MaxButtons);
		const uint64_t nButtonHold = m_nHold * ButtonHoldMillis / KeyHoldMillis;
		uint64_t nTime = m_nTime > m_nPanelFree ? m_nTime : m_nPanelFree;
		if (m_nQueued + 2 * nCount > QueueSize)
			return false;
		for (unsigned i = 0; i < nCount; ++i)
		{
			const unsigned nCode = Buttons[i];
			if (nCode >= InputCount)
				continue;
			// stisk a uvolnění tlačítka, mezera stejně dlouhá
			if (m_nFree[nCode] > nTime)
				nTime = m_nFree[nCode];
			m_Queue[m_nQueued++] = {nTime, static_cast<uint8_t>(nCode), true};
			m_Queue[m_nQueued++] = {nTime + nButtonHold, static_cast<uint8_t>(nCode), false};
			nTime += 2 * nButtonHold;
			m_nFree[nCode] = nTime;
		}
		m_nPanelFree = nTime;
		return true;
	}

	default:
		return true;
	}
}

bool CKeyMatrixMachine::SysEx(const uint8_t* pData, size_t nSize)
{
	// stroje bez MIDI nemají SysEx
	(void)pData;
	(void)nSize;
	return true;
}

void CKeyMatrixMachine::AllNotesOff()
{
	// čekající události kláves pryč, stisknuté klávesy uvolnit
	unsigned nKept = 0;
	for (unsigned i = 0; i < m_nQueued; ++i)
		if (m_Queue[i].nCode >= ButtonBase)
			m_Queue[nKept++] = m_Queue[i];
	m_nQueued = nKept;

	for (unsigned nCode = 0; nCode < ButtonBase; ++nCode)
	{
		m_bPlanned[nCode] = m_bDown[nCode];
		if (m_bDown[nCode])
			Schedule(nCode, false, m_nTime);
	}
}

unsigned CKeyMatrixMachine::GetPendingMIDIBytes() const
{
	return m_nQueued;
}

void CKeyMatrixMachine::ProcessEvents(uint64_t nNow)
{
	unsigned nKept = 0;
	for (unsigned i = 0; i < m_nQueued; ++i)
	{
		const TEvent& Event = m_Queue[i];
		if (Event.nTime <= nNow)
			m_bDown[Event.nCode] = Event.bDown;
		else
			m_Queue[nKept++] = Event;
	}
	m_nQueued = nKept;
}
