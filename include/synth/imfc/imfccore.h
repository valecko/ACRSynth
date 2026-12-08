//
// imfccore.h
//
// ACRSynth: IBM Music Feature Card (IMFC, FM module of the Sierra games; its
// core is a Yamaha FB-01). The card firmware is the C++ port of the Z80 ROM
// from DOSBox Staging (CImfcFirmware, GPL-2.0-or-later, no ROM needed), the
// FM chip a Yamaha YM2164 (OPP) emulated by ymfm (BSD-3-Clause).
//
// MIDI goes straight into the firmware's MIDI IN interpreter (8 instruments,
// 8 FM voices shared by the instruments of the active configuration). The
// YM timers drive the firmware's timer interrupt (portamento). The chip runs
// at its own rate (clock / 64), linear interpolation to the output rate.
//
// Portable C++ without Circle dependencies (tests/imfc runs the same code).
//
// This file is part of ACRSynth (mt32-pi fork), GPLv3+.
//

#ifndef _imfccore_h
#define _imfccore_h

#include <cstddef>
#include <cstdint>

#include "synth/imfc/imfcfirmware.h"
#include "ymfm_opm.h"

class CImfcCore : public ymfm::ymfm_interface, private CImfcFirmware::IChip
{
public:
	// YM2164 clock on the card (4 MHz, as the FB-01); the firmware's key code
	// table assumes it (A4 = 440 Hz, tests/imfc)
	static constexpr uint32_t ChipClock = 4000000;
	static constexpr unsigned Voices = 8;

	explicit CImfcCore(unsigned nSampleRate);
	virtual ~CImfcCore() override;

	CImfcCore(const CImfcCore&) = delete;
	CImfcCore& operator=(const CImfcCore&) = delete;

	// Channel messages and system real-time (F8, FA, FB, FC)
	void ShortMessage(uint32_t nMessage);
	// Complete SysEx message F0 ... F7 (IMFC / FB-01 format, manufacturer 0x43)
	void SysEx(const uint8_t* pData, size_t nSize);
	void AllSoundOff();

	// Interleaved stereo, overwrites the buffer
	void Render(float* pOutBuffer, size_t nFrames);

	// YM channels with a key on
	unsigned GetActiveVoices() const;

	CImfcFirmware& GetFirmware() { return m_Firmware; }
	const CImfcFirmware& GetFirmware() const { return m_Firmware; }

private:
	// CImfcFirmware::IChip
	virtual void WriteRegister(uint8_t nRegister, uint8_t nValue) override;

	// ymfm::ymfm_interface
	virtual void ymfm_set_timer(uint32_t nTimer, int32_t nDurationClocks) override;

	void ClockTimers();

	// YM2164 with the sum of the 8 channels taken before the 16-bit
	// saturation and float DAC (YM3012) step of ym2151::generate(): the
	// FB-01 voices summed at full level go far above 16 bits; the level is
	// scaled down afterwards instead (OutputScale in imfccore.cpp)
	class CChip : public ymfm::ym2164
	{
	public:
		explicit CChip(ymfm::ymfm_interface& Interface) : ymfm::ym2164(Interface) {}

		void GenerateUnclipped(output_data* pOutput)
		{
			m_fm.clock(fm_engine::ALL_CHANNELS);
			m_fm.output(pOutput->clear(), 0, 32767, fm_engine::ALL_CHANNELS);
		}
	};

	CChip m_Chip;
	CImfcFirmware m_Firmware;

	// Timers A and B in chip samples (-1 = stopped)
	int32_t m_nTimerSamples[2];
	uint8_t m_nKeyOnMask; // one bit per YM channel

	// Linear interpolation chip rate -> output rate
	double m_nStep;
	double m_nPhase;
	float m_PrevSample[2];
	float m_NextSample[2];
};

#endif
