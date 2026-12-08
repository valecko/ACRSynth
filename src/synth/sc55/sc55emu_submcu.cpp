//
// sc55emu_submcu.cpp
//
// ACRSynth: Nuked-SC55 submcu.cpp (M37450M2 sub-MCU of the SC-55mk2: MIDI input),
// unchanged, compiled inside namespace NukedSC55 (see synth/sc55/sc55emu_prefix.h).
//
// This file is part of ACRSynth (mt32-pi fork).
//

#include "synth/sc55/sc55emu_prefix.h"
#include "synth/sc55/sc55emu.h"

namespace NukedSC55
{
#include "submcu.cpp"

	// ACRSynth: all state of this file (globals and the file statics of its UART)
	// back to the initial value, except sm_rom (loaded by Host_Start). Without this,
	// a stale uart_rx_delay from a previous run would block MIDI input after a restart.
	void Host_ResetSubMCUState()
	{
		memset(sm_ram, 0, sizeof(sm_ram));
		memset(sm_shared_ram, 0, sizeof(sm_shared_ram));
		memset(sm_access, 0, sizeof(sm_access));
		sm_p0_dir = 0;
		sm_p1_dir = 0;
		memset(sm_device_mode, 0, sizeof(sm_device_mode));
		sm_cts = 0;
		sm_timer_cycles = 0;
		sm_timer_prescaler = 0;
		sm_timer_counter = 0;
		memset(&sm, 0, sizeof(sm));
		uart_rx_gotbyte = 0;
		uart_rx_byte = 0;
		uart_rx_delay = 0;
	}
}
