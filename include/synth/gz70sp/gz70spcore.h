//
// gz70spcore.h
//
// ACRSynth: engine GZ-70SP – GM modul Casio GZ-70SP (1996). Emuluje se celý stroj:
// CPU GT913 (jádro H8/300 15 MHz, časovače, sériový port) s firmwarem a 24hlasý
// zvuk DPCM čipu, port z MAME (BSD-3, include/synth/gz70sp/gt913emu.h). ROM je
// romsxgm.bin ze softsyntu Casio SW-10 (2 MB, firmware i vzorky), MAME ji používá
// pro gz70sp; vzorky jsou v ní little-endian, při načtení se prohodí bajty.
//
// MIDI jde jako na originálu do sériového vstupu SCI1 (po bajtech, rozestup
// 320 µs = rychlost MIDI). Firmware si GM zprávy (noty, program change,
// kontrolery, bicí na kanálu 10, GM reset) zpracuje sám.
//
// Nativní kmitočet 30 MHz / 208 = 144 230,77 Hz stereo se převádí na výstupní
// polyfázovým filtrem windowed-sinc (64 odboček, Kaiser, jako CZ-101 / TX81Z).
//
// Nezávisí na Circle (host test tests/gz70sp); zámky, LCD a zátěž řeší obal
// CGZ70SPSynth (src/synth/gz70spsynth.cpp).
//
// This file is part of ACRSynth (mt32-pi fork), GPLv3+.
//

#ifndef _gz70spcore_h
#define _gz70spcore_h

#include <stddef.h>
#include <stdint.h>

namespace GT913Emu
{
	class gt913_device;
}

class CGZ70SPCore
{
public:
	static constexpr size_t RomSize = 0x200000;
	static constexpr uint32_t RomCRC32 = 0xC392CF89;
	static constexpr unsigned ProgramCount = 128;
	static constexpr uint64_t CPUClock = 15000000; // 30 MHz / 2
	static constexpr double NativeRate = 30000000.0 / 208.0;

	CGZ70SPCore(unsigned nSampleRate);
	~CGZ70SPCore();

	// ROM se zkopíruje (prohodí se bajty vzorků), firmware naběhne do příjmu MIDI.
	// false = špatná velikost, nedostatek paměti nebo firmware MIDI nezapnul.
	bool Start(const uint8_t* pRom, size_t nSize);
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
	bool HasCrashed() const; // neplatná instrukce (špatná ROM)

	static const char* GetProgramName(unsigned nProgram);
	static uint32_t CRC32(const uint8_t* pData, size_t nSize);

private:
	bool QueueByte(uint8_t nByte);
	void FillInput();

	unsigned m_nSampleRate;
	uint8_t* m_pRom;
	GT913Emu::gt913_device* m_pCPU;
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
