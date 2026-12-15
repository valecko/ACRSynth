//
// csoundcore.cpp
//
// ACRSynth: jádro enginu Csound (viz csoundcore.h). Csound 7 přeložený jako statická
// knihovna bez pluginů, vláken a zvukových / MIDI modulů (seznam zdrojů csound.mk).
//
// This file is part of ACRSynth (mt32-pi fork), GPLv3+.
//

#include "synth/csound/csoundcore.h"

#include <csound.h>

#include <cmath>
#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <new>

namespace
{
	CCsoundCore* s_pCore = nullptr; // výpisy z csoundCreate přicházejí dřív než hostData
	bool s_bInitialized = false;

	CCsoundCore* CoreOf(CSOUND* pCsound)
	{
		void* pHost = pCsound ? csoundGetHostData(pCsound) : nullptr;
		return pHost ? static_cast<CCsoundCore*>(pHost) : s_pCore;
	}

	void MessageCallback(CSOUND* pCsound, int32_t /*nAttr*/, const char* pFormat, va_list Args)
	{
		CCsoundCore* pCore = CoreOf(pCsound);
		if (!pCore)
			return;
		char Text[256];
		vsnprintf(Text, sizeof(Text), pFormat, Args);
		pCore->Message(Text);
	}

	int32_t MIDIInOpen(CSOUND* pCsound, void** ppUserData, const char* /*pDevName*/)
	{
		*ppUserData = CoreOf(pCsound);
		return 0;
	}

	int32_t MIDIRead(CSOUND* /*pCsound*/, void* pUserData, unsigned char* pBuffer, int32_t nBytes)
	{
		CCsoundCore* pCore = static_cast<CCsoundCore*>(pUserData);
		return pCore ? pCore->ReadMIDI(pBuffer, nBytes) : 0;
	}

	int32_t MIDIInClose(CSOUND* /*pCsound*/, void* /*pUserData*/)
	{
		return 0;
	}

	// MIDI výstup (midiout, outkc, noteon...) se zahazuje. Bez otevřeného výstupu
	// tyto opcody v Csoundu 7 spadnou (NULL), proto prázdné zařízení.
	int32_t MIDIOutOpen(CSOUND* /*pCsound*/, void** ppUserData, const char* /*pDevName*/)
	{
		*ppUserData = nullptr;
		return 0;
	}

	int32_t MIDIWrite(CSOUND* /*pCsound*/, void* /*pUserData*/, const unsigned char* /*pBuffer*/, int32_t nBytes)
	{
		return nBytes;
	}

	int32_t MIDIOutClose(CSOUND* /*pCsound*/, void* /*pUserData*/)
	{
		return 0;
	}

	unsigned MessageLength(uint32_t nStatus)
	{
		switch (nStatus & 0xF0)
		{
			case 0xC0:
			case 0xD0:
				return 2;
			default:
				return 3;
		}
	}
}

CCsoundCore::CCsoundCore()
	: m_pCsound(nullptr),
	  m_pError(nullptr),
	  m_nSampleRate(48000),
	  m_nKsmps(0),
	  m_nOutChannels(2),
	  m_nScale(1.0f),
	  m_bFinished(false),
	  m_Out{},
	  m_nOutFrames(0),
	  m_nOutPos(0),
	  m_MIDIQueue{},
	  m_nMIDIRead(0),
	  m_nMIDIWrite(0),
	  m_LogPartial{},
	  m_nLogPartial(0),
	  m_Log{},
	  m_nLogRead(0),
	  m_nLogWrite(0)
{
}

CCsoundCore::~CCsoundCore()
{
	Close();
	if (s_pCore == this)
		s_pCore = nullptr;
}

void CCsoundCore::BlankOptions(char* pText)
{
	// <CsOptions> píše autor pro svůj počítač (-odac, -Ma, -Q, -+rtmidi=...). Takové
	// volby by přebily nastavení enginu (MIDI z hosta, bez zvukového zařízení), proto se
	// obsah nahradí mezerami; konce řádků zůstanou kvůli číslům řádků v chybách.
	char* pStart = strstr(pText, "<CsOptions>");
	char* pEnd = pStart ? strstr(pStart, "</CsOptions>") : nullptr;
	if (!pEnd)
		return;
	for (char* p = pStart + strlen("<CsOptions>"); p < pEnd; ++p)
		if (*p != '\n' && *p != '\r')
			*p = ' ';
}

bool CCsoundCore::Initialize(unsigned nSampleRate)
{
	m_nSampleRate = nSampleRate;
	s_pCore = this;
	if (!s_bInitialized)
	{
		// Bez obsluhy signálů a atexit (bare metal, host test)
		csoundInitialize(CSOUNDINIT_NO_SIGNAL_HANDLER | CSOUNDINIT_NO_ATEXIT);
		csoundSetDefaultMessageCallback(MessageCallback);
		s_bInitialized = true;
	}
	return true;
}

bool CCsoundCore::IsCsdText(const char* pText, size_t nSize)
{
	static const char Tag[] = "<CsoundSynthesizer>";
	const size_t nTag = sizeof(Tag) - 1;
	for (size_t i = 0; i + nTag <= nSize; ++i)
		if (memcmp(pText + i, Tag, nTag) == 0)
			return true;
	return false;
}

void CCsoundCore::Close()
{
	if (m_pCsound)
	{
		csoundDestroy(static_cast<CSOUND*>(m_pCsound));
		m_pCsound = nullptr;
	}
	m_nKsmps = 0;
	m_nOutFrames = 0;
	m_nOutPos = 0;
	m_nMIDIRead = m_nMIDIWrite = 0;
	m_bFinished = false;
}

bool CCsoundCore::Load(const char* pText, size_t nSize, const char* pName)
{
	Close();
	m_pError = nullptr;

	CSOUND* pCsound = csoundCreate(this, nullptr);
	if (!pCsound)
	{
		m_pError = "Out of memory";
		return false;
	}
	m_pCsound = pCsound;

	// Bez zvukového výstupu (výstup čte Render ze spout), MIDI z fronty přes callbacky,
	// sr podle výstupu ACRSynth (přebije sr v .csd)
	char Option[48];
	csoundSetOption(pCsound, "-n");
	csoundSetOption(pCsound, "-d");
	csoundSetOption(pCsound, "-m0");
	csoundSetOption(pCsound, "-M0");
	csoundSetOption(pCsound, "-Q0");
	snprintf(Option, sizeof(Option), "--sample-rate=%u", m_nSampleRate);
	csoundSetOption(pCsound, Option);
	csoundSetHostMIDIIO(pCsound);
	csoundSetExternalMidiInOpenCallback(pCsound, MIDIInOpen);
	csoundSetExternalMidiReadCallback(pCsound, MIDIRead);
	csoundSetExternalMidiInCloseCallback(pCsound, MIDIInClose);
	csoundSetExternalMidiOutOpenCallback(pCsound, MIDIOutOpen);
	csoundSetExternalMidiWriteCallback(pCsound, MIDIWrite);
	csoundSetExternalMidiOutCloseCallback(pCsound, MIDIOutClose);

	// Csound potřebuje text ukončený nulou
	char* pCopy = new (std::nothrow) char[nSize + 1];
	if (!pCopy)
	{
		Close();
		m_pError = "Out of memory";
		return false;
	}
	memcpy(pCopy, pText, nSize);
	pCopy[nSize] = '\0';
	BlankOptions(pCopy);
	const int32_t nCompile = csoundCompileCSD(pCsound, pCopy, 1, 0);
	delete[] pCopy;
	if (nCompile != 0)
	{
		Close();
		m_pError = "Compile error";
		return false;
	}
	if (csoundStart(pCsound) != 0)
	{
		Close();
		m_pError = "Start failed";
		return false;
	}

	m_nKsmps = csoundGetKsmps(pCsound);
	m_nOutChannels = csoundGetChannels(pCsound, 0);
	const float n0dBFS = csoundGet0dBFS(pCsound);
	m_nScale = n0dBFS > 0.0f ? 1.0f / n0dBFS : 1.0f;
	if (m_nKsmps == 0 || m_nOutChannels == 0 || m_nKsmps * Channels > MaxBlock)
	{
		Close();
		m_pError = "ksmps too large";
		return false;
	}
	(void)pName;
	return true;
}

void CCsoundCore::ShortMessage(uint32_t nMessage)
{
	const uint32_t nStatus = nMessage & 0xFF;
	if (nStatus < 0x80 || nStatus >= 0xF0)
		return;
	const unsigned nLength = MessageLength(nStatus);
	const unsigned nUsed = (m_nMIDIWrite - m_nMIDIRead) % MIDIQueueSize;
	if (nUsed + nLength >= MIDIQueueSize)
		return; // fronta plná: Csound nečte (žádný .csd)
	for (unsigned i = 0; i < nLength; ++i)
	{
		m_MIDIQueue[m_nMIDIWrite] = static_cast<uint8_t>(nMessage >> (8 * i));
		m_nMIDIWrite = (m_nMIDIWrite + 1) % MIDIQueueSize;
	}
}

int CCsoundCore::ReadMIDI(uint8_t* pBuffer, int nBytes)
{
	// Jen celé zprávy (Csound je skládá z bajtů, ale neúplná zpráva by čekala
	// na další k-cyklus)
	int nCount = 0;
	while (m_nMIDIRead != m_nMIDIWrite)
	{
		const unsigned nLength = MessageLength(m_MIDIQueue[m_nMIDIRead]);
		if (nCount + static_cast<int>(nLength) > nBytes)
			break;
		for (unsigned i = 0; i < nLength; ++i)
		{
			pBuffer[nCount++] = m_MIDIQueue[m_nMIDIRead];
			m_nMIDIRead = (m_nMIDIRead + 1) % MIDIQueueSize;
		}
	}
	return nCount;
}

void CCsoundCore::AllNotesOff()
{
	// Pedál pustit, all sound off a all notes off na všech kanálech
	for (uint32_t nChannel = 0; nChannel < 16; ++nChannel)
	{
		ShortMessage(0xB0 | nChannel | (64 << 8));
		ShortMessage(0xB0 | nChannel | (120 << 8));
		ShortMessage(0xB0 | nChannel | (123 << 8));
	}
}

void CCsoundCore::SetChannel(const char* pName, float nValue)
{
	if (m_pCsound)
		csoundSetControlChannel(static_cast<CSOUND*>(m_pCsound), pName, nValue);
}

float CCsoundCore::GetChannel(const char* pName, bool* pNotFound)
{
	int32_t nError = 1;
	float nValue = 0.0f;
	if (m_pCsound)
		nValue = csoundGetControlChannel(static_cast<CSOUND*>(m_pCsound), pName, &nError);
	if (pNotFound)
		*pNotFound = nError != 0;
	return nError == 0 ? nValue : 0.0f;
}

unsigned CCsoundCore::GetVoices()
{
	bool bNotFound = true;
	const float nVoices = GetChannel("voices", &bNotFound);
	return bNotFound || nVoices < 0.0f ? 0 : static_cast<unsigned>(nVoices + 0.5f);
}

bool CCsoundCore::PerformBlock()
{
	CSOUND* pCsound = static_cast<CSOUND*>(m_pCsound);
	if (!pCsound || m_bFinished || csoundPerformKsmps(pCsound) != 0)
	{
		m_bFinished = m_pCsound != nullptr;
		return false;
	}

	const float* pSpout = csoundGetSpout(pCsound);
	for (unsigned i = 0; i < m_nKsmps; ++i)
	{
		const float* pFrame = pSpout + i * m_nOutChannels;
		m_Out[i * 2] = pFrame[0] * m_nScale;
		m_Out[i * 2 + 1] = (m_nOutChannels > 1 ? pFrame[1] : pFrame[0]) * m_nScale;
	}
	m_nOutFrames = m_nKsmps;
	m_nOutPos = 0;
	return true;
}

void CCsoundCore::Render(float* pOut, size_t nFrames)
{
	size_t nDone = 0;
	while (nDone < nFrames)
	{
		if (m_nOutPos >= m_nOutFrames && !PerformBlock())
		{
			memset(pOut + nDone * 2, 0, (nFrames - nDone) * 2 * sizeof(float));
			return;
		}
		size_t nCount = m_nOutFrames - m_nOutPos;
		if (nCount > nFrames - nDone)
			nCount = nFrames - nDone;
		memcpy(pOut + nDone * 2, m_Out + m_nOutPos * 2, nCount * 2 * sizeof(float));
		m_nOutPos += nCount;
		nDone += nCount;
	}
}

void CCsoundCore::Message(const char* pText)
{
	// Csound posílá výpisy po kouscích: skládat do řádků
	for (const char* p = pText; *p; ++p)
	{
		const bool bEnd = *p == '\n';
		if (!bEnd && m_nLogPartial < LogLineSize - 1)
			m_LogPartial[m_nLogPartial++] = *p;
		if (bEnd || m_nLogPartial >= LogLineSize - 1)
		{
			m_LogPartial[m_nLogPartial] = '\0';
			if (m_nLogPartial > 0)
			{
				memcpy(m_Log[m_nLogWrite], m_LogPartial, m_nLogPartial + 1);
				m_nLogWrite = (m_nLogWrite + 1) % LogLines;
				if (m_nLogWrite == m_nLogRead)
					m_nLogRead = (m_nLogRead + 1) % LogLines; // nejstarší zahodit
			}
			m_nLogPartial = 0;
		}
	}
}

bool CCsoundCore::PopLog(char* pBuffer, size_t nSize)
{
	if (m_nLogRead == m_nLogWrite)
		return false;
	snprintf(pBuffer, nSize, "%s", m_Log[m_nLogRead]);
	m_nLogRead = (m_nLogRead + 1) % LogLines;
	return true;
}
