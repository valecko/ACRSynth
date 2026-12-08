//
// sc55emu_opcodes.cpp
//
// ACRSynth: Nuked-SC55 mcu_opcodes.cpp (H8/532 instruction set), unchanged,
// compiled inside namespace NukedSC55 (see synth/sc55/sc55emu_prefix.h).
//
// This file is part of ACRSynth (mt32-pi fork).
//

#include "synth/sc55/sc55emu_prefix.h"
#include "synth/sc55/sc55emu.h"

namespace NukedSC55
{
#include "mcu_opcodes.cpp"

	// ACRSynth: operand decoding state of this file back to its initial value
	void Host_ResetOpcodeState()
	{
		operand_type = 0;
		operand_ea = 0;
		operand_ep = 0;
		operand_size = 0;
		operand_reg = 0;
		operand_status = 0;
		operand_data = 0;
		opcode_extended = 0;
	}
}
