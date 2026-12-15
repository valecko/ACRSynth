// license:BSD-3-Clause
// copyright-holders:superctr
/***************************************************************************
    Roland LSP (Fujitsu MB87837) insertion effect DSP of the SC-88Pro,
    engine SC-88

    ACRSynth: standalone port of MAME (mamedev/mame commit 148ff819fe7d)
      src/devices/sound/roland_lsp.cpp, roland_lsp.h  (superctr)
    made by tests/sc88/port_lsp.py. Removed: the device / scheduler /
    address space / save state / debugger framework and the disassembler.
    The XP pumps it: run_once() is one sample. Written for C++14.
***************************************************************************/

#ifndef ACRSYNTH_ROLAND_LSP_H
#define ACRSYNTH_ROLAND_LSP_H

#include "synth/h8500/h8500core.h"

namespace SC88Emu {

using namespace H8500Emu;

class roland_lsp_device
{
public:
	static constexpr int PROGRAM_SIZE = 384;
	static constexpr int PROGRAM_BASE = 0x080;
	static constexpr u16 ADDRESS_MASK = 0x1ff;
	static constexpr int IRAM_SIZE = 0x80;
	static constexpr int ERAM_SIZE = 0x10000;

	enum special_slot
	{
		SLOT_JUMP_NEGATIVE = 0x0d, SLOT_JUMP_POSITIVE = 0x0e, SLOT_JUMP = 0x0f,
		SLOT_ERAM_WRITE = 0x10, SLOT_TAP = 0x13, SLOT_MULTIPLIER = 0x14,
		SLOT_AUDIO_OUT = 0x18, SLOT_ERAM_READ = 0x1a, SLOT_AUDIO_IN = 0x1e
	};

	enum host_register
	{
		HOST_ADDRESS_LOW = 0x00, HOST_ADDRESS_HIGH = 0x01, HOST_DATA_LOW = 0x02,
		HOST_DATA_MID = 0x03, HOST_DATA_HIGH = 0x04, HOST_CONFIGURE = 0x06,
		HOST_READ_LOW = 0x08, HOST_READ_HIGH = 0x09
	};

	roland_lsp_device() { reset(); }

	// ACRSynth: device_start() + device_reset()
	void reset();

	u8 host_r(offs_t offset);
	void host_w(offs_t offset, u8 data);

	void ser_w(int channel, s32 sample) { m_serial_in[channel & 1] = sample; }
	s32 ser_r(int channel) const { return m_serial_out[channel & 1]; }

	void run_once();

	// ACRSynth: diagnostics
	bool running() const { return m_running; }

protected:
	struct instruction
	{
		u8 opcode;
		u8 store;
		u8 eram_cmd;
		u8 offset;
		u8 coefficient;
		u8 shift;

		int slot() const { return offset & 0x1f; }
		bool replace() const { return BIT(offset, 5); }
		bool immediate() const { return offset >= 1 && offset <= 4; }
	};

	enum opcode_family
	{
		OP_MAC_A = 0, OP_SET_A = 1, OP_MAC_B = 2, OP_SET_B = 3,
		OP_MUL = 4, OP_ABS = 5, OP_SPECIAL_A = 6, OP_SPECIAL_B = 7
	};

	static instruction decode(u32 word);
	static s32 saturate(s32 value) { return value < -0x800000 ? -0x800000 : value > 0x7fffff ? 0x7fffff : value; }
	static s32 narrow(s32 value) { return s32(u32(value) << 8) >> 8; }
	static s32 add(s32 accumulator, s32 term) { return s32(u32(accumulator) + u32(term)); }

	u32 internal_r(offs_t address);
	void internal_w(offs_t address, u32 data);
	void configure(u16 word);
	void eram_clock(u8 command);
	u16 eram_address(bool read) const;
	int iram_address(int offset) const { return (offset + m_buffer_pos) & 0x7f; }
	bool first_half() const { return m_slot < PROGRAM_SIZE / 2; }
	s32 source(const instruction &s) const;
	void multiply(const instruction &s, s32 operand);
	void special(const instruction &s);
	void step();
	void finish_sample();

	s32 m_eram[ERAM_SIZE];
	u32 m_program[PROGRAM_SIZE];
	s32 m_iram[IRAM_SIZE];

	int m_icount;
	u16 m_pc;
	u16 m_slot;
	u16 m_configuration;
	bool m_running;
	bool m_halted;

	s32 m_acc[2];
	s32 m_history[2][3];
	s32 m_eram_read;
	u8 m_prev_offset;
	s32 m_multiplier[2];
	u8 m_eram_cmd[16];
	u16 m_eram_base[2];
	bool m_eram_tap2[2];
	s32 m_eram_latch;
	u16 m_tap;
	u8 m_buffer_pos;
	u16 m_eram_pos;
	u16 m_jump_target;
	u8 m_jump_delay;

	s32 m_serial_in[2];
	s32 m_serial_out[2];
	s32 m_audio_out;

	u32 m_host_data;
	u32 m_host_read;
	u16 m_host_address;
};

} // namespace SC88Emu

#endif // ACRSYNTH_ROLAND_LSP_H
