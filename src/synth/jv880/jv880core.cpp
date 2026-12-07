//
// jv880core.cpp
//
// ACRSynth: Roland JV-880 engine core around the Mini-JV880 emulator.
// See jv880core.h (including the licence note).
//
// This file is part of ACRSynth (mt32-pi fork).
//

#include "synth/jv880/jv880core.h"

#include <cstring>
#include <new>

#include "emulator/mcu.h"

CJV880Core::CJV880Core(unsigned nOutputSampleRate)
	: m_pMCU(nullptr),
	  m_nStep(static_cast<double>(NativeSampleRate) / nOutputSampleRate),
	  m_nPhase(1.0),
	  m_Prev{0.0f, 0.0f},
	  m_Next{0.0f, 0.0f},
	  m_nChunkPos(ChunkFrames),
	  m_nChunkFrames(ChunkFrames)
{
}

CJV880Core::~CJV880Core()
{
	delete m_pMCU;
}

bool CJV880Core::Initialize(const uint8_t* pRom1, const uint8_t* pRom2, const uint8_t* pWaveRom1, const uint8_t* pWaveRom2,
                            const uint8_t* pNVRam)
{
	// The MCU object holds the ROMs and the unscrambled wave ROMs (~4.5 MB)
	m_pMCU = new (std::nothrow) MCU;
	if (!m_pMCU)
		return false;

	uint8_t* pClearNVRam = nullptr;
	if (!pNVRam)
	{
		pClearNVRam = new (std::nothrow) uint8_t[NVRamSize];
		if (!pClearNVRam)
			return false;
		memset(pClearNVRam, 0, NVRamSize);
	}

	const int nResult = m_pMCU->startSC55(pRom1, pRom2, pWaveRom1, pWaveRom2, pNVRam ? pNVRam : pClearNVRam);
	delete[] pClearNVRam;
	if (nResult != 0)
		return false;

	// Let the firmware boot (RAM check, display, default mode)
	RunSilent(3.0f);

	return pNVRam ? true : FactoryPreset();
}

void CJV880Core::RunSilent(float nSeconds)
{
	const int nChunks = static_cast<int>(nSeconds * NativeSampleRate / ChunkFrames);
	for (int i = 0; i < nChunks; ++i)
		m_pMCU->updateSC55(static_cast<int>(ChunkFrames * 2));
	m_nChunkPos = m_nChunkFrames; // discard what was rendered
}

void CJV880Core::PressButton(unsigned nButton)
{
	m_pMCU->mcu_button_pressed |= 1u << nButton;
	RunSilent(0.15f);
	m_pMCU->mcu_button_pressed &= ~(1u << nButton);
	RunSilent(0.35f);
}

void CJV880Core::TurnEncoder(int nDirection)
{
	m_pMCU->MCU_EncoderTrigger(nDirection > 0 ? 1 : 0);
	RunSilent(0.3f);
}

bool CJV880Core::FactoryPreset()
{
	auto LineContains = [this](unsigned nLine, const char* pText) { return strstr(GetLCDLine(nLine), pText) != nullptr; };

	// The firmware starts in performance mode; Utility is reached from patch mode
	if (LineContains(0, "Perf"))
		PressButton(MCU_BUTTON_PATCH_PERFORM);

	PressButton(MCU_BUTTON_UTILITY);
	for (int i = 0; i < 20 && !LineContains(0, "Factory preset"); ++i)
		TurnEncoder(1);
	if (!LineContains(0, "Factory preset"))
		return false;

	PressButton(MCU_BUTTON_ENTER); // "Are you sure?"
	RunSilent(1.0f);
	PressButton(MCU_BUTTON_ENTER);
	bool bComplete = false;
	for (int i = 0; i < 10 && !bComplete; ++i)
	{
		bComplete = LineContains(0, "Complete");
		RunSilent(0.2f);
	}
	RunSilent(3.0f);

	// Back to performance mode (multitimbral, factory power-up mode)
	if (!LineContains(0, "Perf"))
		PressButton(MCU_BUTTON_PATCH_PERFORM);
	RunSilent(0.5f);

	return bComplete;
}

void CJV880Core::TogglePatchPerform()
{
	m_pMCU->mcu_button_pressed |= 1u << MCU_BUTTON_PATCH_PERFORM;
	RunSilent(0.15f);
	m_pMCU->mcu_button_pressed &= ~(1u << MCU_BUTTON_PATCH_PERFORM);
}

const uint8_t* CJV880Core::GetNVRam() const
{
	return m_pMCU ? m_pMCU->nvram : nullptr;
}

void CJV880Core::ShortMessage(uint32_t nMessage)
{
	const uint8_t Data[3] = {static_cast<uint8_t>(nMessage), static_cast<uint8_t>(nMessage >> 8), static_cast<uint8_t>(nMessage >> 16)};
	const uint8_t nType = Data[0] & 0xF0;
	const int nLength = (nType == 0xC0 || nType == 0xD0) ? 2 : 3;
	m_pMCU->postMidiSC55(Data, nLength);
}

void CJV880Core::SysEx(const uint8_t* pData, size_t nSize)
{
	m_pMCU->postMidiSC55(pData, static_cast<int>(nSize));
}

void CJV880Core::AllNotesOff()
{
	for (uint8_t nChannel = 0; nChannel < 16; ++nChannel)
	{
		const uint8_t Off[3] = {static_cast<uint8_t>(0xB0 | nChannel), 123, 0};
		m_pMCU->postMidiSC55(Off, 3);
	}
}

void CJV880Core::NextSample()
{
	if (m_nChunkPos >= m_nChunkFrames)
	{
		// The emulator writes interleaved stereo int16 into sample_buffer from index 0
		m_pMCU->updateSC55(static_cast<int>(ChunkFrames * 2));
		m_nChunkPos = 0;
	}

	m_Prev[0] = m_Next[0];
	m_Prev[1] = m_Next[1];
	m_Next[0] = m_pMCU->sample_buffer[m_nChunkPos * 2] / 32768.0f;
	m_Next[1] = m_pMCU->sample_buffer[m_nChunkPos * 2 + 1] / 32768.0f;
	++m_nChunkPos;
}

void CJV880Core::Render(float* pOutBuffer, size_t nFrames)
{
	for (size_t i = 0; i < nFrames; ++i)
	{
		// Linear interpolation from 32 kHz to the output rate
		while (m_nPhase >= 1.0)
		{
			NextSample();
			m_nPhase -= 1.0;
		}

		const float nFrac = static_cast<float>(m_nPhase);
		pOutBuffer[i * 2] = m_Prev[0] + (m_Next[0] - m_Prev[0]) * nFrac;
		pOutBuffer[i * 2 + 1] = m_Prev[1] + (m_Next[1] - m_Prev[1]) * nFrac;
		m_nPhase += m_nStep;
	}
}

const char* CJV880Core::GetLCDLine(unsigned nLine) const
{
	// HD44780 display RAM as kept by the emulator: line n starts at n * 40, 24 characters
	static char Lines[2][25];
	if (!m_pMCU || nLine > 1)
		return "";
	char* Line = Lines[nLine];
	for (unsigned i = 0; i < 24; ++i)
	{
		const uint8_t ch = m_pMCU->lcd.LCD_Data[nLine * 40 + i];
		Line[i] = (ch >= 0x20 && ch < 0x7F) ? static_cast<char>(ch) : ' ';
	}
	Line[24] = '\0';
	return Line;
}
