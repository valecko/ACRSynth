//
// sc55emu.h
//
// ACRSynth: host interface of the Nuked-SC55 emulator (namespace NukedSC55,
// src/synth/sc55/sc55emu_*.cpp). Replaces the SDL main loop, audio, MIDI and
// window of upstream mcu.cpp / lcd.cpp; used only by CNukedSC55Core.
//
// The emulator state is global (one emulated unit per program). Host_Start()
// clears and re-initialises all of it, so another ROM set can be started after
// Host_Stop() without restarting the program.
//
// This file is part of ACRSynth (mt32-pi fork).
//

#ifndef _sc55emu_h
#define _sc55emu_h

#include <cstddef>
#include <cstdint>

namespace NukedSC55
{
	// Same order as upstream ROM_SET_* (mcu.h)
	enum THostRomSet
	{
		HostRomSetMK2 = 0,
		HostRomSetST,
		HostRomSetMK1,
		HostRomSetCM300,
		HostRomSetJV880,
		HostRomSetSCB55,
		HostRomSetRLP3237,
		HostRomSetSC155,
		HostRomSetSC155MK2,
		HostRomSetCount
	};

	// ROM images of one set in upstream file order: rom1, rom2, waverom1, waverom2,
	// waverom3 / rom_sm / JV-880 expansion, JV-880 PCM card (null = not present)
	struct THostRoms
	{
		const uint8_t* pData[6];
		size_t nSize[6];
	};

	// Copies (and unscrambles) the ROMs, resets MCU, sub-MCU, PCM and timers.
	// Returns false on a missing or wrongly sized required ROM or out of memory.
	bool Host_Start(int nRomSet, const THostRoms& Roms);
	void Host_Stop();

	// Runs the emulation until nFrames stereo frames have been produced (native
	// rate, see Host_GetSampleRate) and writes them interleaved to pOut
	void Host_Render(int16_t* pOut, size_t nFrames);

	// Native output rate of the started ROM set (Hz)
	unsigned Host_GetSampleRate();

	// MIDI bytes into the emulated serial port (received in order while running)
	void Host_PostMIDI(const uint8_t* pData, size_t nSize);

	// Front panel: bit mask of pressed buttons (MCU_BUTTON_*), JV-880 encoder
	void Host_SetButtons(uint32_t nMask);
	void Host_TriggerEncoder(int nDirection);

	// HD44780 display RAM (80 bytes, line 2 from offset 40); null if not started
	const uint8_t* Host_GetLCDData();

	// JV-880 battery-backed RAM (0x8000 bytes)
	uint8_t* Host_GetNVRAM();
	constexpr size_t HostNVRAMSize = 0x8000;

	// Emulated MCU cycles since Host_Start (24 MHz)
	uint64_t Host_GetCycles();

	// Reset functions of the unchanged upstream translation units (statics included)
	void Host_ResetOpcodeState();
	void Host_ResetTimerState();
	void Host_ResetSubMCUState();
	void Host_ResetPCMState(uint8_t* pWave1, uint8_t* pWave2, uint8_t* pWave3, uint8_t* pCard, uint8_t* pExp);
}

#endif
