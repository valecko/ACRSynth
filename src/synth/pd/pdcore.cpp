//
// pdcore.cpp
//
// ACRSynth: jádro enginu Pd (viz pdcore.h).
//
// This file is part of ACRSynth (mt32-pi fork), GPLv3+.
//

#include "synth/pd/pdcore.h"

#include <cstdio>
#include <cstring>

#if defined(__SSE__) || defined(__x86_64__)
#include <xmmintrin.h>
#endif

#include "z_libpd.h"
#include "util/z_print_util.h"

namespace
{
	// Pd má globální stav: jediné jádro, kterému jdou výpisy
	CPdCore* pPrintTarget = nullptr;
	bool bLibPdInitialized = false;

	void PrintHook(const char* pText)
	{
		if (pPrintTarget)
			pPrintTarget->Print(pText);
	}

	// Doznívající dozvuky a filtry dávají denormální čísla (pomalá na x86, Circle
	// nechává FPCR.FZ vypnuté): vynulovat je na jádru, které renderuje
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
}

CPdCore::CPdCore()
	: m_pPatch(nullptr),
	  m_pError(""),
	  m_nCreateErrors(0),
	  m_Out{},
	  m_nOutPos(BlockSize),
	  m_Held{},
	  m_nHeldNotes(0),
	  m_Log{},
	  m_nLogRead(0),
	  m_nLogWrite(0)
{
}

CPdCore::~CPdCore()
{
	Close();
	if (pPrintTarget == this)
		pPrintTarget = nullptr;
}

bool CPdCore::Initialize(unsigned nSampleRate)
{
	pPrintTarget = this;
	if (!bLibPdInitialized)
	{
		libpd_set_printhook(libpd_print_concatenator);
		libpd_set_concatenated_printhook(PrintHook);
		if (libpd_init() != 0)
		{
			m_pError = "libpd init failed";
			return false;
		}
		bLibPdInitialized = true;
	}

	// Bez vstupů, stereo výstup; zapnout DSP ("pd dsp 1")
	libpd_init_audio(0, Channels, static_cast<int>(nSampleRate));
	libpd_start_message(1);
	libpd_add_float(1.0f);
	libpd_finish_message("pd", "dsp");
	return true;
}

void CPdCore::AddSearchPath(const char* pDir)
{
	libpd_add_to_search_path(pDir);
}

bool CPdCore::Open(const char* pFile, const char* pDir)
{
	Close();
	m_nCreateErrors = 0;
	m_pError = "";
	m_pPatch = libpd_openfile(pFile, pDir);
	if (!m_pPatch)
	{
		m_pError = "Cannot read patch";
		return false;
	}
	return true;
}

void CPdCore::Close()
{
	if (!m_pPatch)
		return;
	AllNotesOff();
	libpd_closefile(m_pPatch);
	m_pPatch = nullptr;
	m_nOutPos = BlockSize;
}

bool CPdCore::IsPatchText(const char* pText, size_t nSize)
{
	// Patch začíná "#N canvas" (případně po BOM nebo bílých znacích)
	size_t i = 0;
	if (nSize >= 3 && static_cast<uint8_t>(pText[0]) == 0xEF && static_cast<uint8_t>(pText[1]) == 0xBB &&
	    static_cast<uint8_t>(pText[2]) == 0xBF)
		i = 3;
	while (i < nSize && (pText[i] == ' ' || pText[i] == '\t' || pText[i] == '\r' || pText[i] == '\n'))
		++i;
	static const char Header[] = "#N canvas";
	return nSize - i >= sizeof(Header) - 1 && memcmp(pText + i, Header, sizeof(Header) - 1) == 0;
}

void CPdCore::NoteOn(unsigned nChannel, unsigned nNote, unsigned nVelocity)
{
	uint8_t& Held = m_Held[nChannel][nNote];
	if (nVelocity && !Held)
		++m_nHeldNotes;
	else if (!nVelocity && Held && m_nHeldNotes)
		--m_nHeldNotes;
	Held = nVelocity ? 1 : 0;
	libpd_noteon(static_cast<int>(nChannel), static_cast<int>(nNote), static_cast<int>(nVelocity));
}

void CPdCore::ShortMessage(uint32_t nMessage)
{
	const unsigned nStatus = nMessage & 0xFF;
	const unsigned nData1 = (nMessage >> 8) & 0x7F;
	const unsigned nData2 = (nMessage >> 16) & 0x7F;
	if (nStatus < 0x80 || nStatus >= 0xF0)
		return;
	const unsigned nChannel = nStatus & 0x0F;

	// [midiin]: syrové bajty
	const unsigned nLength = (nStatus & 0xE0) == 0xC0 ? 2 : 3;
	libpd_midibyte(0, static_cast<int>(nStatus));
	libpd_midibyte(0, static_cast<int>(nData1));
	if (nLength == 3)
		libpd_midibyte(0, static_cast<int>(nData2));

	switch (nStatus & 0xF0)
	{
	case 0x80:
		NoteOn(nChannel, nData1, 0);
		break;
	case 0x90:
		NoteOn(nChannel, nData1, nData2);
		break;
	case 0xA0:
		libpd_polyaftertouch(static_cast<int>(nChannel), static_cast<int>(nData1), static_cast<int>(nData2));
		break;
	case 0xB0:
		libpd_controlchange(static_cast<int>(nChannel), static_cast<int>(nData1), static_cast<int>(nData2));
		// All sound off / all notes off: uvolnit držené noty i v patchích, které CC 120 / 123 neznají
		if (nData1 == 120 || nData1 == 123)
			for (unsigned nNote = 0; nNote < 128; ++nNote)
				if (m_Held[nChannel][nNote])
					NoteOn(nChannel, nNote, 0);
		break;
	case 0xC0:
		libpd_programchange(static_cast<int>(nChannel), static_cast<int>(nData1));
		break;
	case 0xD0:
		libpd_aftertouch(static_cast<int>(nChannel), static_cast<int>(nData1));
		break;
	case 0xE0:
		libpd_pitchbend(static_cast<int>(nChannel), static_cast<int>((nData1 | (nData2 << 7)) - 8192));
		break;
	}
}

void CPdCore::SysEx(const uint8_t* pData, size_t nSize)
{
	// [sysexin]
	for (size_t i = 0; i < nSize; ++i)
		libpd_sysex(0, pData[i]);
}

void CPdCore::AllNotesOff()
{
	for (unsigned nChannel = 0; nChannel < 16; ++nChannel)
	{
		for (unsigned nNote = 0; nNote < 128; ++nNote)
			if (m_Held[nChannel][nNote])
				NoteOn(nChannel, nNote, 0);
		libpd_controlchange(static_cast<int>(nChannel), 64, 0);
		libpd_controlchange(static_cast<int>(nChannel), 123, 0);
	}
	m_nHeldNotes = 0;
}

void CPdCore::Render(float* pOut, size_t nFrames)
{
	if (!m_pPatch)
	{
		memset(pOut, 0, nFrames * Channels * sizeof(float));
		return;
	}

	EnableFlushToZero();
	static const float DummyIn[1] = {0.0f};
	while (nFrames)
	{
		if (m_nOutPos == BlockSize)
		{
			libpd_process_float(1, DummyIn, m_Out);
			m_nOutPos = 0;
		}
		const unsigned nCount = nFrames < BlockSize - m_nOutPos ? static_cast<unsigned>(nFrames) : BlockSize - m_nOutPos;
		memcpy(pOut, m_Out + m_nOutPos * Channels, nCount * Channels * sizeof(float));
		pOut += nCount * Channels;
		m_nOutPos += nCount;
		nFrames -= nCount;
	}
}

void CPdCore::Print(const char* pText)
{
	if (strstr(pText, "couldn't create"))
		++m_nCreateErrors;

	// Plná fronta: nejstarší řádek se zahodí
	const unsigned nNext = (m_nLogWrite + 1) % LogLines;
	if (nNext == m_nLogRead)
		m_nLogRead = (m_nLogRead + 1) % LogLines;
	snprintf(m_Log[m_nLogWrite], LogLineSize, "%s", pText);
	m_nLogWrite = nNext;
}

bool CPdCore::PopLog(char* pBuffer, size_t nSize)
{
	if (m_nLogRead == m_nLogWrite)
		return false;
	if (nSize)
		snprintf(pBuffer, nSize, "%s", m_Log[m_nLogRead]);
	m_nLogRead = (m_nLogRead + 1) % LogLines;
	return true;
}
