//
// imfccore.cpp
//
// ACRSynth: IBM Music Feature Card = IMFC firmware (DOSBox Staging port) +
// YM2164 (ymfm). See imfccore.h.
//
// This file is part of ACRSynth (mt32-pi fork), GPLv3+.
//

#include "synth/imfc/imfccore.h"

// CChip::GenerateUnclipped() calls fm_engine_base<opm_registers>::clock() and
// output(); ymfm_opm.cpp instantiates them only implicitly (inlined there), so
// the template definitions are needed here too
#include "ymfm_fm.ipp"

#if defined(__SSE__) || defined(__x86_64__)
#include <xmmintrin.h>
#endif

namespace
{
	// Samples per chip sample: the OPM core makes one sample per 64 clocks
	constexpr uint32_t ClocksPerSample = 64;

	// Sum of the 8 channels (14 bits each, unclipped) to float: the loudest
	// 8-note chord at velocity 127 over all 240 ROM voices (rom3 Pizzic2,
	// 2.19 at 1 / 32768) peaks at ~0.8, the mean of the voices is ~0.37
	// (tests/imfc)
	constexpr float OutputScale = 0.37f / 32768.0f;

	// Denormal numbers are very slow on x86 (and Circle leaves FPCR.FZ off):
	// flush them to zero on the rendering core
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

CImfcCore::CImfcCore(unsigned nSampleRate)
	: m_Chip(*this),
	  m_Firmware(*this),
	  m_nTimerSamples{-1, -1},
	  m_nKeyOnMask(0),
	  m_nStep(static_cast<double>(m_Chip.sample_rate(ChipClock)) / nSampleRate),
	  m_nPhase(1.0),
	  m_PrevSample{0.0f, 0.0f},
	  m_NextSample{0.0f, 0.0f}
{
	m_Chip.reset();

	// Power-on of the card: memory initialised, configuration 16 ("single")
	m_Firmware.ColdStart();
}

CImfcCore::~CImfcCore()
{
}

void CImfcCore::WriteRegister(uint8_t nRegister, uint8_t nValue)
{
	m_Chip.write_address(nRegister);
	m_Chip.write_data(nValue);

	// Key on / off: bits 6-3 = operators, bits 2-0 = channel
	if (nRegister == 0x08)
	{
		const uint8_t nChannel = nValue & 7;
		if (nValue & 0x78)
			m_nKeyOnMask |= 1u << nChannel;
		else
			m_nKeyOnMask &= ~(1u << nChannel);
	}
}

void CImfcCore::ymfm_set_timer(uint32_t nTimer, int32_t nDurationClocks)
{
	if (nTimer < 2)
		m_nTimerSamples[nTimer] = nDurationClocks < 0 ? -1 : static_cast<int32_t>(nDurationClocks / ClocksPerSample);
}

// One chip sample: count the timers down; an expired timer reloads in ymfm
// (engine_timer_expired) and interrupts the firmware, as the YM IRQ line did
void CImfcCore::ClockTimers()
{
	uint8_t nExpired = 0;
	for (uint32_t i = 0; i < 2; ++i)
	{
		if (m_nTimerSamples[i] < 0)
			continue;
		if (--m_nTimerSamples[i] <= 0)
		{
			m_nTimerSamples[i] = -1;
			m_engine->engine_timer_expired(i);
			nExpired |= 1u << i;
		}
	}

	if (nExpired)
		m_Firmware.TimerInterrupt(nExpired);
}

void CImfcCore::ShortMessage(uint32_t nMessage)
{
	const uint8_t nStatus = nMessage & 0xFF;
	uint8_t Bytes[3] = {nStatus, static_cast<uint8_t>((nMessage >> 8) & 0x7F), static_cast<uint8_t>((nMessage >> 16) & 0x7F)};

	size_t nSize;
	if (nStatus < 0x80)
		return;
	else if (nStatus < 0xF0)
		nSize = (nStatus & 0xE0) == 0xC0 ? 2 : 3;
	else if (nStatus == 0xF8 || nStatus == 0xFA || nStatus == 0xFB || nStatus == 0xFC)
		nSize = 1;
	else
		return;

	m_Firmware.MidiIn(Bytes, nSize);
}

void CImfcCore::SysEx(const uint8_t* pData, size_t nSize)
{
	if (nSize < 2 || pData[0] != 0xF0 || pData[nSize - 1] != 0xF7)
		return;

	m_Firmware.MidiIn(pData, nSize);
}

void CImfcCore::AllSoundOff()
{
	// Key off with the fastest release on all YM channels, instruments to
	// their default state (sustain off, pitch bend centred)
	m_Firmware.AllNotesOff();
}

unsigned CImfcCore::GetActiveVoices() const
{
	unsigned nCount = 0;
	for (unsigned i = 0; i < Voices; ++i)
		if (m_nKeyOnMask & (1u << i))
			++nCount;
	return nCount;
}

void CImfcCore::Render(float* pOutBuffer, size_t nFrames)
{
	EnableFlushToZero();

	CChip::output_data Output;

	for (size_t i = 0; i < nFrames; ++i)
	{
		// Linear interpolation from the chip rate (62 500 Hz) to the output rate
		while (m_nPhase >= 1.0)
		{
			ClockTimers();
			m_Chip.GenerateUnclipped(&Output);
			m_PrevSample[0] = m_NextSample[0];
			m_PrevSample[1] = m_NextSample[1];
			m_NextSample[0] = Output.data[0] * OutputScale;
			m_NextSample[1] = Output.data[1] * OutputScale;
			m_nPhase -= 1.0;
		}

		const float nFrac = static_cast<float>(m_nPhase);
		pOutBuffer[i * 2] = m_PrevSample[0] + (m_NextSample[0] - m_PrevSample[0]) * nFrac;
		pOutBuffer[i * 2 + 1] = m_PrevSample[1] + (m_NextSample[1] - m_PrevSample[1]) * nFrac;
		m_nPhase += m_nStep;
	}
}
