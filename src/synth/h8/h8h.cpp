// license:BSD-3-Clause
// copyright-holders:Olivier Galibert
/***************************************************************************

    h8h.cpp

    H8-300H base cpu emulation

    ACRSynth: standalone port of MAME src/devices/cpu/h8/h8h.cpp (commit
    148ff819fe7d), see include/synth/h8/h8h.h. The disassembler is removed.

***************************************************************************/

#include "synth/h8/h8h.h"

namespace H8Emu {

h8h_device::h8h_device()
{
	m_mode_advanced = true;
	m_addr_mask = 0xffffff;
}

#include "h8h.hxx"

} // namespace H8Emu
