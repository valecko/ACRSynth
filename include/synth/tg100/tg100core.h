//
// tg100core.h
//
// ACRSynth: engine TG100 – GM modul Yamaha TG100 (1991). Emuluje se celý stroj:
// CPU HD6435208 (H8/520, jádro H8/500, 10 MHz, časovače, sériové porty, A/D,
// EEPROM 93C46) s firmwarem, 28hlasý zvukový čip YMW258-F (GEW8, MultiPCM) a
// efektový procesor YM3413 (LDSP), port z MAME (BSD-3, include/synth/tg100/
// tg100emu.h, h8500/h8500core.h, tg100sound.h). Firmware (xk731c0.ic4, 128 kB) a
// vlnová ROM (xk992a0.ic6, 2 MB) nejsou volně šiřitelné, načítají se ze SD
// karty (tg100/).
//
// MIDI jde jako na originálu do sériového vstupu SCI2 (po bajtech s rozestupem
// 320 µs). Firmware si GM zprávy zpracuje sám.
//
// Nativní kmitočet 9,4 MHz / 224 = 41 964,29 Hz stereo (GEW8 + LDSP) se
// převádí na výstupní polyfázovým filtrem windowed-sinc (64 odboček, Kaiser,
// jako XG a GZ-70SP).
//
// Nezávisí na Circle (host test tests/tg100); zámky a zátěž řeší obal
// CTG100Synth (src/synth/tg100synth.cpp).
//
// This file is part of ACRSynth (mt32-pi fork), GPLv3+.
//

#ifndef _tg100core_h
#define _tg100core_h

#include <stddef.h>
#include <stdint.h>

namespace TG100Emu
{
	class tg100_device;
}

class CTG100Core
{
public:
	static constexpr size_t FirmwareSize = 0x20000;
	static constexpr size_t WaveSize = 0x200000;
	static constexpr uint32_t FirmwareCRC32 = 0x8FB6139C; // xk731c0.ic4
	static constexpr uint32_t WaveCRC32 = 0x01DC6954;     // xk992a0.ic6
	static constexpr unsigned ProgramCount = 128;
	static constexpr uint64_t CPUClock = 10000000;
	static constexpr double NativeRate = 9400000.0 / 224.0;

	CTG100Core(unsigned nSampleRate);
	~CTG100Core();

	// Obě ROM se zkopírují, firmware naběhne do příjmu MIDI.
	// false = špatná velikost, nedostatek paměti nebo firmware MIDI nezapnul.
	bool Start(const uint8_t* pFirmware, size_t nFirmwareSize, const uint8_t* pWave, size_t nWaveSize);
	bool IsRunning() const { return m_pCPU != nullptr; }

	// Doba náběhu firmwaru v emulovaném čase (ms) při posledním Start()
	unsigned GetBootMillis() const { return m_nBootMillis; }

	// MIDI do sériového vstupu (bajty čekají ve frontě, false = fronta plná)
	bool ShortMessage(uint32_t nMessage);
	bool SysEx(const uint8_t* pData, size_t nSize);
	void AllNotesOff();

	// Stereo float (L, P prokládaně), přepíše buffer
	void Render(float* pOut, size_t nFrames);

	unsigned GetActiveVoices() const;
	unsigned GetPendingMIDIBytes() const;
	unsigned GetMIDIOverruns() const; // bajty ztracené přetečením přijímače SCI
	bool HasCrashed() const;          // neplatná instrukce (špatná ROM)
	unsigned GetUnmappedAccesses() const;
	uint32_t GetLastUnmappedAddress() const;
	const char* GetLCDText() const;   // 16 znaků displeje TG100

	static const char* GetProgramName(unsigned nProgram);
	static uint32_t CRC32(const uint8_t* pData, size_t nSize);

private:
	bool QueueByte(uint8_t nByte);
	void FillInput();

	unsigned m_nSampleRate;
	uint8_t* m_pFirmware;
	uint8_t* m_pWave;
	TG100Emu::tg100_device* m_pCPU;
	unsigned m_nBootMillis;

	// Převzorkovač: polyfázový windowed-sinc (stereo)
	static constexpr unsigned Taps = 64;
	static constexpr unsigned Phases = 128;
	static constexpr unsigned InCap = 4096;
	static constexpr unsigned RunSamples = 64; // nativní vzorky na jeden běh CPU
	void InitResampler();
	float m_Coef[Phases + 1][Taps];
	float m_In[2][InCap];
	unsigned m_nFill;
	uint64_t m_nPos;  // pozice výstupu ve vstupních vzorcích, 32.32
	uint64_t m_nStep; // vstupní vzorky na výstupní, 32.32
	float m_nDCIn[2], m_nDCOut[2];
};

#endif
