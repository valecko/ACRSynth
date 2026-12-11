// license:BSD-3-Clause
// copyright-holders:R. Belmont, AJR, Olivier Galibert
/***************************************************************************

    Hitachi H8/500 family base CPU device.
    Disassembler by AJR, execution core by R. Belmont

    The H8/500 is a 16-bit microcontroller architecture that's kind of a
    Thumb version of the H8/300, to draw an ARM analogy.  Instead of fixed
    16-bit instruction words, instructions vary from 1 to 6 bytes, and a set
    of smaller, faster instructions that go to a movable special area in
    the first 64K help to optimize code size.

    ACRSynth: standalone port of MAME commit 148ff819fe7d (see
    h8500core.h). The device framework, save states, debugger, DTC/DMA and
    the port/ADC callbacks are gone; memory goes through the virtual
    program_read8()/program_write8()/.. of the derived CPU.

***************************************************************************/

#include "synth/tg100/h8500core.h"

namespace TG100Emu {

h8500_device::h8500_device(u8 mode)
	: m_program(&m_program_space)
	, m_pc(0), m_ppc(0), m_sr(0)
	, m_cp(0), m_dp(0), m_ep(0), m_tp(0), m_br(0)
	, m_r{0, 0, 0, 0, 0, 0, 0, 0}
	, m_npc(0), m_pir(0), m_ir{0}, m_ea_op_bytes(0)
	, m_ea_addr_cache(0), m_ea_addr_cached(false), m_ea_committed(false)
	, m_tmp1(0), m_tmp2(0), m_tmp3(0), m_tmp4(0)
	, m_inst_state(STATE_RESET), m_inst_substate(0), m_requested_state(-1)
	, m_irq_vector(0), m_taken_irq_vector(0), m_irq_level(0), m_taken_irq_level(0), m_irq_nmi(false)
	, m_standby_pending(false), m_standby_time(0)
	, m_icount(0), m_bcount(0), m_count_before_instruction_step(0)
	, m_total_base(0), m_slice(0), m_suspended(false), m_illegal(false)
	, m_mode_control(mode)
{
	m_program_space.m_cpu = this;
}

// ACRSynth: device_reset() plus the cycle bookkeeping of this port
void h8500_device::reset()
{
	m_sr = 0x0700 | (m_sr & 0x000f);
	m_inst_state = STATE_RESET;
	m_inst_substate = 0;
	m_requested_state = -1;
	m_count_before_instruction_step = 0;

	m_irq_vector = 0;
	m_irq_level = -1;
	m_irq_nmi = false;
	m_taken_irq_vector = 0;
	m_taken_irq_level = -1;

	m_standby_pending = false;
	m_suspended = false;
	m_illegal = false;
	m_icount = 0;
	m_bcount = 0;
	m_slice = 0;
	m_total_base = 0;
}

u8 h8500_device::read8i(u32 adr)
{
	internal(1);
	return m_program->read_byte(adr);
}

u16 h8500_device::read16i(u32 adr)
{
	internal(1);
	if (adr & 1) {
		return m_program->read_byte(adr) << 8 | m_program->read_byte(adr + 1);
	}

	return program_read16(adr);
}

u8 h8500_device::read_imm8()
{
	u8 val = read8i(pc24());
	if (!access_to_be_redone_noclear()) {
		m_pc = (m_pc + 1) & 0xffff;
	}
	return val;
}

u16 h8500_device::read_imm16()
{
	u16 val = read16i(pc24());
	if (!access_to_be_redone_noclear()) {
		m_pc = (m_pc + 2) & 0xffff;
	}
	internal(1);
	return val;
}

u8 h8500_device::read8(u32 adr)
{
	internal(1);
	return m_program->read_byte(adr);
}

void h8500_device::write8(u32 adr, u8 data)
{
	internal(1);
	program_write8(adr, data);
}

u16 h8500_device::read16(u32 adr)
{
	internal(1);
	if (adr & 1) {
		return m_program->read_byte(adr) << 8 | m_program->read_byte(adr + 1);
	}

	return program_read16(adr);
}

void h8500_device::write16(u32 adr, u16 data)
{
	internal(1);
	if (adr & 1) {
		program_write8(adr, data >> 8);
		program_write8(adr + 1, data & 0xff);
		return;
	}

	program_write16(adr, data);
}

u32 h8500_device::ea_addr()
{
	// We cache the calculated effective address to save some effort on RMW instructions
	if (m_ea_addr_cached) {
		return m_ea_addr_cache;
	}

	const u8 ea = m_ir[0];
	u32 page = 0;
	if (h8_maximum_mode()) {
		switch (ea & 0x7) {
			case 0: case 1: case 2: case 3:
				page = m_dp << 16;
				break;

			case 4: case 5:
				page = m_ep << 16;
				break;

			case 6: case 7:
				page = m_tp << 16;
				break;
		}
	}

	// If there is a side effect (increment/decrement), that's done later by ea_commit() in
	// case the access needs to be restarted
	u32 addr;
	switch (ea & 0xf0) {
	case 0xb0: // @-Rn: address is Rn - step (pre-decrement, deferred commit)
		addr = ((r16_r(ea & 0x07) - (BIT(ea, OP_WIDTH) ? 2 : 1)) & 0xffff) | page;
		break;
	case 0xc0: // @Rn+: address is current Rn (post-increment, deferred commit)
		addr = r16_r(ea & 0x07) | page;
		break;
	case 0xd0: // @Rn
		addr = r16_r(ea & 0x07) | page;
		break;
	case 0xe0: // @(d:8, Rn)
		addr = ((r16_r(ea & 0x07) + s8(m_ir[1])) & 0xffff) | page;
		break;
	case 0xf0: // @(d:16, Rn)
		addr = ((r16_r(ea & 0x07) + s16((u16(m_ir[1]) << 8) | m_ir[2])) & 0xffff) | page;
		break;
	default:
		if (ea == 0x05 || ea == 0x0d) {
			addr = (m_br << 8) | m_ir[1];   // @aa:8 page-zero short
		} else if (ea == 0x15 || ea == 0x1d) {
			addr = (u16(m_ir[1]) << 8) | m_ir[2] | (m_dp << 16);   // @aa:16
		} else {
			logerror("h8500: ea_addr called on non-memory EA 0x%02x\n", ea);
			addr = 0;
		}
		break;
	}

	m_ea_addr_cache = addr;
	m_ea_addr_cached = true;
	internal(ea_overhead());
	return addr;
}

// Instruction execution cycles (H8/520 Hardware Manual table A-7, which applies to the whole
// H8/500 family) for a 16-bit 2-state bus: on top of the instruction's own bytes and its operand
// accesses, a memory operand takes 2 more states for @Rn and @-Rn, 3 for @Rn+, and 1 for the
// displacement and absolute modes.
int h8500_device::ea_overhead() const
{
	const u8 ea = m_ir[0];
	int states;
	switch (ea & 0xf0) {
	case 0xb0: case 0xd0: states = 2; break;   // @-Rn, @Rn
	case 0xc0: states = 3; break;              // @Rn+
	default: states = 1; break;                // @(d:8,Rn), @(d:16,Rn), @aa:8, @aa:16
	}
	return states + ea_align();
}

// Table A-8 (b): one more state for some addressing modes, depending on whether the instruction
// starts at an even or an odd address
int h8500_device::ea_align() const
{
	const u8 ea = m_ir[0];
	const bool odd = BIT(m_ppc, 0);
	switch (ea & 0xf0) {
	case 0xb0: case 0xc0: case 0xd0: case 0xf0: return odd ? 0 : 1;   // @-Rn, @Rn+, @Rn, @(d:16,Rn)
	case 0xe0: return odd ? 1 : 0;                                      // @(d:8,Rn)
	default:
		if (ea == 0x15 || ea == 0x1d) return odd ? 0 : 1;               // @aa:16
		if (ea == 0x05 || ea == 0x0d) return odd ? 1 : 0;               // @aa:8
		return 0;
	}
}

void h8500_device::ea_commit()
{
	// Prevent RMW instructions from incrementing/decrementing the register twice
	if (m_ea_committed)
		return;
	m_ea_committed = true;

	const u8 ea = m_ir[0];
	const int n = ea & 0x07;
	const int step = BIT(ea, OP_WIDTH) ? 2 : 1;
	switch (ea & 0xf0) {
	case 0xb0: // @-Rn: commit the predecrement
		r16_w(n, (r16_r(n) - step) & 0xffff);
		break;
	case 0xc0: // @Rn+: commit the postincrement
		r16_w(n, (r16_r(n) + step) & 0xffff);
		break;
	}
}

// @-R7 and @R7+ accesses always push/pop a full word so the stack stays
// word-aligned.  Detect those two EA byte values and forward to the
// word-size helpers - flipping bit 3 of m_ir[0] in the process so that
// ea_addr/ea_commit step by 2 and the access actually goes through
// read16/write16.  m_ir[0] is restored after the call so the opcode body
// still sees the EA byte it dispatched on.
static constexpr bool is_byte_sp_pushpop(u8 ea) { return ea == 0xb7 || ea == 0xc7; }

u8 h8500_device::read_ea_8()
{
	const u8 ea = m_ir[0];
	if (ea == 0x04)                               // #imm8 immediate
		return m_ir[1];
	if ((ea & 0xf8) == 0xa0)                      // Rn register direct, byte
		return r8_r((ea & 0x07) | 8);
	if (is_byte_sp_pushpop(ea)) {
		m_ir[0] = ea | (1 << OP_WIDTH);           // promote to word for the call
		u16 val = read_ea_16();
		m_ir[0] = ea;
		return val & 0xff;                        // returned byte is the low half
	}
	u8 val = read8(ea_addr());
	if (!access_to_be_redone_noclear())
		ea_commit();
	return val;
}

void h8500_device::write_ea_8(u8 val)
{
	const u8 ea = m_ir[0];
	if ((ea & 0xf8) == 0xa0) {
		r8_w((ea & 0x07) | 8, val);
		return;
	}
	if (is_byte_sp_pushpop(ea)) {
		m_ir[0] = ea | (1 << OP_WIDTH);           // promote to word for the call
		write_ea_16(val);                         // zero-extended to 16 bits
		m_ir[0] = ea;
		return;
	}
	write8(ea_addr(), val);
	if (!access_to_be_redone_noclear())
		ea_commit();
}

u16 h8500_device::read_ea_16()
{
	const u8 ea = m_ir[0];
	if (ea == 0x0c)                               // #imm16 immediate
		return (u16(m_ir[1]) << 8) | m_ir[2];
	if ((ea & 0xf8) == 0xa8)                      // Rn register direct, word
		return r16_r(ea & 0x07);
	u16 val = read16(ea_addr());
	if (!access_to_be_redone_noclear())
		ea_commit();
	return val;
}

void h8500_device::write_ea_16(u16 val)
{
	const u8 ea = m_ir[0];
	if ((ea & 0xf8) == 0xa8) {
		r16_w(ea & 0x07, val);
		return;
	}
	write16(ea_addr(), val);
	if (!access_to_be_redone_noclear())
		ea_commit();
}

// ---------------------------------------------------------------------------
//  Prefetch / dispatch helpers
// ---------------------------------------------------------------------------

void h8500_device::prefetch_done()
{
	// Instruction boundary: invalidate the EA address cache and clear
	// the one-shot ea_commit flag so the next instruction starts fresh.
	m_ea_addr_cached = false;
	m_ea_committed = false;

	// IRQ-aware prefetch completion: take a pending interrupt at the
	// instruction boundary if the interrupt controller presented one.
	if (m_requested_state != -1) {
		m_inst_state = m_requested_state;
		m_requested_state = -1;
	} else if (m_irq_vector) {
		take_interrupt();
	} else {
		m_inst_state = m_ir[0] = m_pir;
	}
}

void h8500_device::prefetch_done_noirq()
{
	m_ea_addr_cached = false;
	m_ea_committed = false;
	m_inst_state = m_ir[0] = m_pir;
}

void h8500_device::take_interrupt()
{
	m_inst_state = STATE_IRQ;
	m_taken_irq_vector = m_irq_vector;
	m_taken_irq_level = m_irq_level;
}

void h8500_device::illegal()
{
	// ACRSynth: no fatalerror(), stop the CPU and let the host report it
	m_illegal = true;
	m_icount = 0;
}

u16 h8500_device::nz8(u8 val)
{
	u16 rv = 0;

	if (BIT(val, 7)) {
		rv |= SR_N;
	}
	if (val == 0) {
		rv |= SR_Z;
	}
	return rv;
}

u16 h8500_device::nz16(u16 val)
{
	u16 rv = 0;

	if (BIT(val, 15)) {
		rv |= SR_N;
	}
	if (val == 0) {
		rv |= SR_Z;
	}
	return rv;
}

u16 h8500_device::nz32(u32 val)
{
	u16 rv = 0;

	if (BIT(val, 31)) {
		rv |= SR_N;
	}
	if (val == 0) {
		rv |= SR_Z;
	}
	return rv;
}

u8 h8500_device::do_add8(u8 v1, u8 v2)
{
	const u16 res = v1 + v2;
	m_sr &= ~(SR_N | SR_V | SR_Z | SR_C);
	if (!u8(res))
		m_sr |= SR_Z;
	else if (s8(res) < 0)
		m_sr |= SR_N;
	if (~(v1 ^ v2) & (v1 ^ res) & 0x80)
		m_sr |= SR_V;
	if (res & 0x100)
		m_sr |= SR_C;
	return res;
}

u16 h8500_device::do_add16(u16 v1, u16 v2)
{
	const u32 res = v1 + v2;
	m_sr &= ~(SR_N | SR_V | SR_Z | SR_C);
	if (!u16(res))
		m_sr |= SR_Z;
	else if (s16(res) < 0)
		m_sr |= SR_N;
	if (~(v1 ^ v2) & (v1 ^ res) & 0x8000)
		m_sr |= SR_V;
	if (res & 0x10000)
		m_sr |= SR_C;
	return res;
}

u8 h8500_device::do_sub8(u8 v1, u8 v2)
{
	const u16 res = v1 - v2;
	m_sr &= ~(SR_N | SR_V | SR_Z | SR_C);

	if (!u8(res))
		m_sr |= SR_Z;
	else if (s8(res) < 0)
		m_sr |= SR_N;
	if ((v1 ^ v2) & (v1 ^ res) & 0x80)
		m_sr |= SR_V;
	if (res & 0x100)
		m_sr |= SR_C;
	return res;
}

u16 h8500_device::do_sub16(u16 v1, u16 v2)
{
	const u32 res = v1 - v2;
	m_sr &= ~(SR_N | SR_V | SR_Z | SR_C);

	if (!u16(res))
		m_sr |= SR_Z;
	else if (s16(res) < 0)
		m_sr |= SR_N;
	if ((v1 ^ v2) & (v1 ^ res) & 0x8000)
		m_sr |= SR_V;
	if (res & 0x10000)
		m_sr |= SR_C;
	return res;
}

u8 h8500_device::do_shll8(u8 v)
{
	m_sr &= ~(SR_N | SR_V | SR_Z | SR_C);
	if (v & 0x80)
		m_sr |= SR_C;
	v <<= 1;
	if (!v)
		m_sr |= SR_Z;
	else if (s8(v) < 0)
		m_sr |= SR_N;
	return v;
}

u16 h8500_device::do_shll16(u16 v)
{
	m_sr &= ~(SR_N | SR_V | SR_Z | SR_C);
	if (v & 0x8000)
		m_sr |= SR_C;
	v <<= 1;
	if (!v)
		m_sr |= SR_Z;
	else if (s16(v) < 0)
		m_sr |= SR_N;
	return v;
}

u8 h8500_device::do_shlr8(u8 v)
{
	m_sr &= ~(SR_N | SR_V | SR_Z | SR_C);
	if (v & 1)
		m_sr |= SR_C;
	v >>= 1;
	if (!v)
		m_sr |= SR_Z;
	return v;
}

u16 h8500_device::do_shlr16(u16 v)
{
	m_sr &= ~(SR_N | SR_V | SR_Z | SR_C);
	if (v & 1)
		m_sr |= SR_C;
	v >>= 1;
	if (!v)
		m_sr |= SR_Z;
	return v;
}

u8 h8500_device::do_rotl8(u8 v)
{
	m_sr &= ~(SR_N | SR_V | SR_Z | SR_C);
	if (v & 0x80)
		m_sr |= SR_C;
	v = (v << 1) | (v >> 7);
	if (!v)
		m_sr |= SR_Z;
	else if (s8(v) < 0)
		m_sr |= SR_N;
	return v;
}

u16 h8500_device::do_rotl16(u16 v)
{
	m_sr &= ~(SR_N | SR_V | SR_Z | SR_C);
	if (v & 0x8000)
		m_sr |= SR_C;
	v = (v << 1) | (v >> 15);
	if (!v)
		m_sr |= SR_Z;
	else if (s16(v) < 0)
		m_sr |= SR_N;
	return v;
}

u8 h8500_device::do_rotr8(u8 v)
{
	m_sr &= ~(SR_N | SR_V | SR_Z | SR_C);
	if (v & 0x01)
		m_sr |= SR_C;
	v = (v << 7) | (v >> 1);
	if (!v)
		m_sr |= SR_Z;
	else if (s8(v) < 0)
		m_sr |= SR_N;
	return v;
}

u16 h8500_device::do_rotr16(u16 v)
{
	m_sr &= ~(SR_N | SR_V | SR_Z | SR_C);
	if (v & 0x0001)
		m_sr |= SR_C;
	v = (v << 15) | (v >> 1);
	if (!v)
		m_sr |= SR_Z;
	else if (s16(v) < 0)
		m_sr |= SR_N;
	return v;
}

u8 h8500_device::do_addx8(u8 v1, u8 v2)
{
	const u8 c = m_sr & SR_C ? 1 : 0;
	const u16 res = v1 + v2 + c;
	m_sr &= ~(SR_N | SR_V | SR_C);
	if(u8(res))
		m_sr &= ~SR_Z;
	if(s8(res) < 0)
		m_sr |= SR_N;
	if(~(v1^v2) & (v1^res) & 0x80)
		m_sr |= SR_V;
	if(res & 0x100)
		m_sr |= SR_C;
	return res;
}

u16 h8500_device::do_addx16(u16 v1, u16 v2)
{
	const u8 c = m_sr & SR_C ? 1 : 0;
	const u32 res = v1 + v2 + c;
	m_sr &= ~(SR_N | SR_V | SR_C);
	if (u16(res))
		m_sr &= ~SR_Z;
	if (s16(res) < 0)
		m_sr |= SR_N;
	if (~(v1 ^ v2) & (v1 ^ res) & 0x8000)
		m_sr |= SR_V;
	if (res & 0x10000)
		m_sr |= SR_C;
	return res;
}

u16 h8500_device::do_adds16(u16 v1, u16 v2)
{
	const u32 res = v1 + v2;
	return res;
}

u8 h8500_device::do_subx8(u8 v1, u8 v2)
{
	const u8 c = m_sr & SR_C ? 1 : 0;
	const u16 res = v1 - v2 - c;
	m_sr &= ~(SR_N | SR_V | SR_C);
	if(u8(res))
		m_sr &= ~SR_Z;
	if(s8(res) < 0)
		m_sr |= SR_N;
	if((v1^v2) & (v1^res) & 0x80)
		m_sr |= SR_V;
	if(res & 0x100)
		m_sr |= SR_C;
	return res;
}

u16 h8500_device::do_subx16(u16 v1, u16 v2)
{
	const u8 c = m_sr & SR_C ? 1 : 0;
	const u32 res = v1 - v2 - c;
	m_sr &= ~(SR_N | SR_V | SR_C);

	if (u16(res))
		m_sr &= ~SR_Z;
	if (s16(res) < 0)
		m_sr |= SR_N;
	if ((v1 ^ v2) & (v1 ^ res) & 0x8000)
		m_sr |= SR_V;
	if (res & 0x10000)
		m_sr |= SR_C;
	return res;
}

u8 h8500_device::do_subs8(u8 v1, u8 v2)
{
	const u16 res = v1 - (s8)v2;
	return res;
}

u16 h8500_device::do_subs16(u16 v1, u16 v2)
{
	const u32 res = v1 - v2;
	return res;
}

u8 h8500_device::do_dadd8(u8 v1, u8 v2)
{
	const u8 c = m_sr & SR_C ? 1 : 0;
	u16 res = (v1 & 0x0f) + (v2 & 0x0f) + c;
	if (res >= 0x0a)
		res += 0x06;
	res += (v1 & 0xf0) + (v2 & 0xf0);
	if (res >= 0xa0)
		res += 0x60;
	m_sr &= ~SR_C;
	if (u8(res))
		m_sr &= ~SR_Z;
	if (res & 0x100)
		m_sr |= SR_C;
	return res;
}

u8 h8500_device::do_rotxl8(u8 v)
{
	const u8 c = m_sr & SR_C ? 1 : 0;
	m_sr &= ~(SR_N | SR_V | SR_Z | SR_C);
	if (v & 0x80)
		m_sr |= SR_C;
	v = (v << 1) | c;
	if (!v)
		m_sr |= SR_Z;
	else if (s8(v) < 0)
		m_sr |= SR_N;
	return v;
}

u16 h8500_device::do_rotxl16(u16 v)
{
	const u16 c = m_sr & SR_C ? 1 : 0;
	m_sr &= ~(SR_N | SR_V | SR_Z | SR_C);
	if (v & 0x8000)
		m_sr |= SR_C;
	v = (v << 1) | c;
	if (!v)
		m_sr |= SR_Z;
	else if (s16(v) < 0)
		m_sr |= SR_N;
	return v;
}

u8 h8500_device::do_rotxr8(u8 v)
{
	const u8 c = m_sr & SR_C ? 1 : 0;
	m_sr &= ~(SR_N | SR_V | SR_Z | SR_C);
	if (v & 0x01)
		m_sr |= SR_C;
	v = (v >> 1) | (c << 7);
	if (!v)
		m_sr |= SR_Z;
	else if (s8(v) < 0)
		m_sr |= SR_N;
	return v;
}

u16 h8500_device::do_rotxr16(u16 v)
{
	const u16 c = m_sr & SR_C ? 1 : 0;
	m_sr &= ~(SR_N | SR_V | SR_Z | SR_C);
	if (v & 0x0001)
		m_sr |= SR_C;
	v = (v >> 1) | (c << 15);
	if (!v)
		m_sr |= SR_Z;
	else if (s16(v) < 0)
		m_sr |= SR_N;
	return v;
}

u8 h8500_device::do_shal8(u8 v)
{
	m_sr &= ~(SR_N | SR_V | SR_Z | SR_C);
	if (v & 0x80)
		m_sr |= SR_C;
	if ((v & 0xc0) == 0x40 || (v & 0xc0) == 0x80)
		m_sr |= SR_V;
	v <<= 1;
	if (!v)
		m_sr |= SR_Z;
	else if (s8(v) < 0)
		m_sr |= SR_N;
	return v;
}

u16 h8500_device::do_shal16(u16 v)
{
	m_sr &= ~(SR_N | SR_V | SR_Z | SR_C);
	if (v & 0x8000)
		m_sr |= SR_C;
	if ((v & 0xc000) == 0x4000 || (v & 0xc000) == 0x8000)
		m_sr |= SR_V;
	v <<= 1;
	if (!v)
		m_sr |= SR_Z;
	else if (s16(v) < 0)
		m_sr |= SR_N;
	return v;
}

u8 h8500_device::do_shar8(u8 v)
{
	m_sr &= ~(SR_N | SR_V | SR_Z | SR_C);
	if (v & 1)
		m_sr |= SR_C;
	v >>= 1;
	if (!v)
		m_sr |= SR_Z;
	else if (v & 0x40)
	{
		v |= 0x80;
		m_sr |= SR_N;
	}
	return v;
}

u16 h8500_device::do_shar16(u16 v)
{
	m_sr &= ~(SR_N | SR_V | SR_Z | SR_C);
	if (v & 1)
		m_sr |= SR_C;
	v >>= 1;
	if (!v)
		m_sr |= SR_Z;
	else if (v & 0x4000)
	{
		v |= 0x8000;
		m_sr |= SR_N;
	}
	return v;
}
// ---------------------------------------------------------------------------
//  Execution loop
// ---------------------------------------------------------------------------

// ACRSynth: the caller sets m_icount (cycles of the slice) and m_slice;
// stopped CPU (standby, illegal) just burns the slice
void h8500_device::execute_run()
{
	if (m_suspended || m_illegal) {
		m_icount = 0;
		return;
	}

	internal_update(total_cycles());

	m_icount -= m_count_before_instruction_step;
	if (m_icount < 0) {
		m_count_before_instruction_step = -m_icount;
		m_icount = 0;
	} else {
		m_count_before_instruction_step = 0;
	}

	while (m_bcount && m_icount <= m_bcount)
		internal_update(total_cycles() + m_icount - m_bcount);

	if (m_icount > 0 && m_inst_substate)
		do_exec_partial();

	while (m_icount > 0) {
		while(m_icount > m_bcount) {
			if (m_inst_state < 0x10000) {
				// m_pc has already been advanced past the prefetched byte;
				// m_npc holds the address of the byte we're about to execute.
				m_ppc = m_npc & 0xffff;
			}
			do_exec_full();
		}
		if (m_icount > 0)
			while (m_bcount && m_icount <= m_bcount)
				internal_update(total_cycles() + m_icount - m_bcount);
		if (m_icount > 0 && m_inst_substate)
			do_exec_partial();
	}
	if (m_icount < 0) {
		m_count_before_instruction_step = -m_icount;
		m_icount = 0;
	}
}

void h8500_device::add_event(u64 &event_time, u64 new_event)
{
	if (!new_event)
		return;
	if (!event_time || event_time > new_event)
		event_time = new_event;
}

void h8500_device::recompute_bcount(u64 event_time)
{
	if(!event_time || event_time >= total_cycles() + m_icount) {
		m_bcount = 0;
		return;
	}
	m_bcount = total_cycles() + m_icount - event_time;
}

void h8500_device::set_irq(int irq_vector, int irq_level, bool irq_nmi)
{
	m_irq_vector = irq_vector;
	m_irq_level = irq_level;
	m_irq_nmi = irq_nmi;

	// Only NMI brings the chip out of software standby mode
	if (standby() && irq_nmi)
	{
		notify_standby(0);
		resume(SUSPEND_REASON_CLOCK);
		m_standby_cb(0);
		take_interrupt();
	}
}

// ---------------------------------------------------------------------------
//  Generated dispatcher & opcode bodies
// ---------------------------------------------------------------------------

#include "h8500.hxx"

} // namespace TG100Emu
