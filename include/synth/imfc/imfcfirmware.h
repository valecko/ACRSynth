//
// imfcfirmware.h
//
// ACRSynth: firmware of the IBM Music Feature Card (Yamaha FB-01 core) after
// the C++ port of its Z80 ROM by Loris Chiocca in DOSBox Staging
// (src/hardware/audio/imfc.cpp, GPL-2.0-or-later). Only the firmware: MIDI IN
// bytes go straight to its MIDI interpreter, YM register writes come out
// through IChip. Portable C++ without Circle (also used by tests/imfc).
//
// The DOSBox code is compiled only in imfcfirmware.cpp (its own macros and
// type names stay in that translation unit).
//
// This file is part of ACRSynth (mt32-pi fork), GPLv3+.
//

#ifndef _imfcfirmware_h
#define _imfcfirmware_h

#include <cstddef>
#include <cstdint>

class MusicFeatureCard;

class CImfcFirmware
{
public:
	// YM2151/YM2164 register interface (address + data write)
	class IChip
	{
	public:
		virtual ~IChip() = default;
		virtual void WriteRegister(uint8_t nRegister, uint8_t nValue) = 0;
	};

	static constexpr unsigned Instruments = 8;
	// Configurations 0-15 are in RAM (" user  1" ...), 16-19 in ROM
	static constexpr unsigned Configurations = 20;
	static constexpr unsigned FirstROMConfiguration = 16;
	// Voice banks 0-1 are in RAM ("user 1", "user 2"), 2-6 in ROM ("rom1" ...)
	static constexpr unsigned Banks = 7;
	static constexpr unsigned FirstROMBank = 2;
	static constexpr unsigned VoicesPerBank = 48;

	explicit CImfcFirmware(IChip& Chip);
	~CImfcFirmware();

	CImfcFirmware(const CImfcFirmware&) = delete;
	CImfcFirmware& operator=(const CImfcFirmware&) = delete;

	// Power-on: memory initialised, configuration 16 ("single") active
	void ColdStart();

	// Complete MIDI messages (short or SysEx F0 ... F7), as from MIDI IN
	void MidiIn(const uint8_t* pData, size_t nSize);

	// YM timer interrupt (bit 0 = timer A, bit 1 = timer B)
	void TimerInterrupt(uint8_t nMask);

	// Key off on all YM channels (as on a MIDI IN error)
	void AllNotesOff();

	// Configuration (node parameter "configuration number")
	unsigned GetConfiguration() const;
	void SetConfiguration(unsigned nConfiguration);
	// Name without the leading spaces, max. 8 characters
	void GetConfigurationName(unsigned nConfiguration, char* pBuffer, size_t nSize) const;

	// Instruments of the active configuration
	unsigned GetInstrumentNotes(unsigned nInstrument) const;
	unsigned GetInstrumentChannel(unsigned nInstrument) const;
	unsigned GetInstrumentBank(unsigned nInstrument) const;
	unsigned GetInstrumentVoice(unsigned nInstrument) const;
	void SetInstrumentVoice(unsigned nInstrument, unsigned nBank, unsigned nVoice);

	// Names from the voice banks (trailing spaces removed)
	void GetBankName(unsigned nBank, char* pBuffer, size_t nSize) const;
	void GetVoiceName(unsigned nBank, unsigned nVoice, char* pBuffer, size_t nSize) const;

private:
	MusicFeatureCard* m_pCard;
};

#endif
