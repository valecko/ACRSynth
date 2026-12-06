//
// amycore.cpp
//
// ACRSynth: engine core around AMY. See amycore.h.
//
// This file is part of ACRSynth (mt32-pi fork), GPLv3+.
//

#include "synth/amy/amycore.h"

#include "synth/amy/amyglue.h"

CAmyCore::CAmyCore(unsigned nOutputSampleRate)
	: m_bStarted(false),
	  m_nStep(static_cast<double>(acr_amy_sample_rate()) / nOutputSampleRate),
	  m_nPhase(1.0),
	  m_Prev{0.0f, 0.0f},
	  m_Next{0.0f, 0.0f},
	  m_pBlock(nullptr),
	  m_nBlockFrames(0),
	  m_nBlockPos(0),
	  m_Programs{0}
{
}

CAmyCore::~CAmyCore()
{
	if (m_bStarted)
		acr_amy_stop();
}

bool CAmyCore::Initialize(unsigned nJunoVoices, unsigned nDX7Voices)
{
	m_bStarted = acr_amy_start(nJunoVoices, nDX7Voices) != 0;
	m_nBlockFrames = acr_amy_block_size();
	m_nBlockPos = m_nBlockFrames;
	return m_bStarted;
}

void CAmyCore::ShortMessage(uint32_t nMessage)
{
	uint8_t Data[3] = {static_cast<uint8_t>(nMessage), static_cast<uint8_t>(nMessage >> 8), static_cast<uint8_t>(nMessage >> 16)};
	const uint8_t nType = Data[0] & 0xF0;
	const unsigned nLength = (nType == 0xC0 || nType == 0xD0) ? 2 : 3;

	if (nType == 0xC0)
		m_Programs[Data[0] & 0x0F] = Data[1];

	acr_amy_midi(Data, nLength);
}

void CAmyCore::SysEx(const uint8_t* pData, size_t nSize)
{
	acr_amy_midi(pData, static_cast<unsigned>(nSize));
}

void CAmyCore::AllNotesOff()
{
	// All sound off + reset controllers on every channel
	for (uint8_t nChannel = 0; nChannel < 16; ++nChannel)
	{
		uint8_t Message[3] = {static_cast<uint8_t>(0xB0 | nChannel), 120, 0};
		acr_amy_midi(Message, 3);
		Message[1] = 123;
		acr_amy_midi(Message, 3);
	}
}

void CAmyCore::NextSample()
{
	if (m_nBlockPos >= m_nBlockFrames)
	{
		m_pBlock = acr_amy_render();
		m_nBlockPos = 0;
	}

	m_Prev[0] = m_Next[0];
	m_Prev[1] = m_Next[1];
	m_Next[0] = m_pBlock[m_nBlockPos * 2] / 32768.0f;
	m_Next[1] = m_pBlock[m_nBlockPos * 2 + 1] / 32768.0f;
	++m_nBlockPos;
}

void CAmyCore::Render(float* pOutBuffer, size_t nFrames)
{
	for (size_t i = 0; i < nFrames; ++i)
	{
		// Linear interpolation from AMY's rate (44.1 kHz) to the output rate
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
