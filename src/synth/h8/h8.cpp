// license:BSD-3-Clause
// copyright-holders:Olivier Galibert
/***************************************************************************

    h8.cpp

    H8-300 base cpu emulation

    ACRSynth: standalone port of MAME src/devices/cpu/h8/h8.cpp (mamedev/mame
    commit 148ff819fe7d, see include/synth/h8/h8core.h). The ALU
    helpers (do_addx8() .. set_nz32()) and the generated h8.hxx are
    unchanged; execute_run(), recompute_bcount(), the memory accessors and
    the prefetch / interrupt helpers keep the MAME logic without the device
    framework, debugger, DTC, trace and requested states (not used by the
    GT913 and the H8/300H). Shared by the engines GZ-70SP and XG.

***************************************************************************/

#include "synth/h8/h8core.h"

namespace H8Emu {

h8_device::h8_device() :
	m_dma_device(nullptr), m_current_dma(-1),
	m_PPC(0), m_NPC(0), m_PC(0), m_PIR(0), m_EXR(0), m_CCR(0),
	m_TMP1(0), m_TMP2(0), m_dma_dest(0), m_dma_mode16(false),
	m_has_mac(false), m_mode_advanced(false), m_has_hc(true),
	m_inst_state(STATE_RESET), m_inst_substate(0), m_icount(0), m_bcount(0), m_count_before_instruction_step(0),
	m_irq_vector(0), m_taken_irq_vector(0), m_irq_level(-1), m_taken_irq_level(-1), m_irq_nmi(false),
	m_standby_pending(false), m_standby_time(0), m_addr_mask(0xffff),
	m_total_base(0), m_slice(0), m_suspended(false), m_illegal(false)
{
	for(int i = 0; i != 5; i++)
		m_IR[i] = 0;
	for(int i = 0; i != 16; i++)
		m_R[i] = 0;
	for(int i = 0; i != 8; i++)
		m_dma_channel[i] = nullptr;
	for(unsigned i = 0; i != PAGE_COUNT; i++) {
		m_fetch_page[i] = nullptr;
		m_read_page[i] = nullptr;
		m_write_page[i] = nullptr;
	}
}

// ACRSynth: fast path pages, p[adr] addresses mem[adr - start]
void h8_device::map_fetch(u32 start, u32 end, const u8 *mem)
{
	for(u32 a = start; a < end; a += 1u << PAGE_SHIFT)
		m_fetch_page[a >> PAGE_SHIFT] = mem - start;
}

void h8_device::map_read(u32 start, u32 end, const u8 *mem)
{
	for(u32 a = start; a < end; a += 1u << PAGE_SHIFT)
		m_read_page[a >> PAGE_SHIFT] = mem - start;
}

void h8_device::map_write(u32 start, u32 end, u8 *mem)
{
	for(u32 a = start; a < end; a += 1u << PAGE_SHIFT)
		m_write_page[a >> PAGE_SHIFT] = mem - start;
}

// ACRSynth: device_start() + device_reset()
void h8_device::reset()
{
	m_PC = 0;
	m_PPC = 0;
	m_NPC = 0;
	for(int i = 0; i != 5; i++)
		m_IR[i] = 0;
	for(int i = 0; i != 16; i++)
		m_R[i] = 0;
	m_EXR = 0;
	m_CCR = 0;
	m_inst_state = STATE_RESET;
	m_inst_substate = 0;
	m_count_before_instruction_step = 0;

	m_irq_vector = 0;
	m_irq_level = -1;
	m_irq_nmi = false;
	m_taken_irq_vector = 0;
	m_taken_irq_level = -1;
	m_current_dma = -1;

	m_standby_pending = false;
	m_suspended = false;
	m_illegal = false;
	m_icount = 0;
	m_bcount = 0;
	m_slice = 0;
	m_total_base = 0;
}

void h8_device::recompute_bcount(u64 event_time)
{
	if(!event_time || event_time >= total_cycles() + m_icount) {
		m_bcount = 0;
		return;
	}
	m_bcount = total_cycles() + m_icount - event_time;
}

// ACRSynth: the caller sets m_slice = m_icount = cycles to run, like the
// MAME scheduler, and adds m_slice to m_total_base afterwards
void h8_device::execute_run()
{
	internal_update(total_cycles());

	m_icount -= m_count_before_instruction_step;
	if(m_icount < 0) {
		m_count_before_instruction_step = -m_icount;
		m_icount = 0;
	} else
		m_count_before_instruction_step = 0;

	while(m_bcount && m_icount <= m_bcount)
		internal_update(total_cycles() + m_icount - m_bcount);

	if(m_icount > 0 && m_inst_substate)
		do_exec_partial();

	while(m_icount > 0) {
		while(m_icount > m_bcount) {
			if(m_inst_state < 0x10000)
				m_PPC = m_NPC;
			do_exec_full();
		}
		if(m_icount > 0)
			while(m_bcount && m_icount <= m_bcount)
				internal_update(total_cycles() + m_icount - m_bcount);
		if(m_icount > 0 && m_inst_substate)
			do_exec_partial();
	}
	if(m_icount < 0) {
		m_count_before_instruction_step = -m_icount;
		m_icount = 0;
	}
}

void h8_device::add_event(u64 &event_time, u64 new_event)
{
	if(!new_event)
		return;
	if(!event_time || event_time > new_event)
		event_time = new_event;
}

// FIXME: one-state bus cycles are only provided for on-chip ROM & RAM in H8S/2000 and H8S/2600.
// All other accesses take *at least* two states each, and additional wait states are often programmed for external memory!
// ACRSynth: the GT913 and the H8/300H have no EXR, every access takes two
// states. Accesses go through the fast path pages when mapped, everything
// else through the memory map of the CPU.

u16 h8_device::read16i(u32 adr)
{
	m_icount -= 2;
	adr &= m_addr_mask & ~1u;
	const u8 *p = m_fetch_page[adr >> PAGE_SHIFT];
	if(p)
		return u16((p[adr] << 8) | p[adr + 1]);
	return program_read16(adr);
}

u8 h8_device::read8(u32 adr)
{
	m_icount -= 2;
	const u8 *p = m_read_page[(adr & m_addr_mask) >> PAGE_SHIFT];
	if(p)
		return p[adr & m_addr_mask];
	return program_read8(adr);
}

void h8_device::write8(u32 adr, u8 data)
{
	m_icount -= 2;
	u8 *p = m_write_page[(adr & m_addr_mask) >> PAGE_SHIFT];
	if(p) {
		p[adr & m_addr_mask] = data;
		return;
	}
	program_write8(adr, data);
}

u16 h8_device::read16(u32 adr)
{
	m_icount -= 2;
	u32 a = adr & m_addr_mask & ~1u;
	const u8 *p = m_read_page[a >> PAGE_SHIFT];
	if(p)
		return u16((p[a] << 8) | p[a + 1]);
	return program_read16(adr & ~1);
}

void h8_device::write16(u32 adr, u16 data)
{
	m_icount -= 2;
	u32 a = adr & m_addr_mask & ~1u;
	u8 *p = m_write_page[a >> PAGE_SHIFT];
	if(p) {
		p[a] = u8(data >> 8);
		p[a + 1] = u8(data);
		return;
	}
	program_write16(adr & ~1, data);
}

void h8_device::take_interrupt()
{
	m_inst_state = STATE_IRQ;
	m_taken_irq_vector = m_irq_vector;
	m_taken_irq_level = m_irq_level;
}

// ACRSynth: no requested states, DTC or trace on the GT913
void h8_device::prefetch_done()
{
	if(m_current_dma != -1)
		m_inst_state = STATE_DMA;
	else if(m_irq_vector)
		take_interrupt();
	else
		m_inst_state = m_IR[0] = m_PIR;
}

void h8_device::prefetch_done_noirq()
{
	m_inst_state = m_IR[0] = m_PIR;
}

void h8_device::prefetch_done_notrace()
{
	prefetch_done();
}

void h8_device::prefetch_done_noirq_notrace()
{
	m_inst_state = m_IR[0] = m_PIR;
}

void h8_device::set_irq(int irq_vector, int irq_level, bool irq_nmi)
{
	m_irq_vector = irq_vector;
	m_irq_level = irq_level;
	m_irq_nmi = irq_nmi;

	// wake up from software standby with an external interrupt
	if(standby() && m_irq_vector) {
		notify_standby(0);
		resume(SUSPEND_REASON_CLOCK);
		m_standby_cb(0);
		take_interrupt();
	}
}

void h8_device::internal(int cycles)
{
	// on H8/300, H8/300L, H8/300H (not H8S), all internal operations take an even number of states (at least 2 each)
	m_icount -= cycles + 1;
}

// ACRSynth: stop the run and report it to the host instead of logerror()
void h8_device::illegal()
{
	m_illegal = true;
	m_icount = -10000000;
}

u8 h8_device::do_addx8(u8 v1, u8 v2)
{
	u8 c = m_CCR & F_C ? 1 : 0;
	u16 res = v1 + v2 + c;
	m_CCR &= ~(F_N|F_V|F_C);
	if(m_has_hc) {
		if(((v1 & 0xf) + (v2 & 0xf) + c) & 0x10)
			m_CCR |= F_H;
		else
			m_CCR &= ~F_H;
	}
	if(u8(res))
		m_CCR &= ~F_Z;
	if(s8(res) < 0)
		m_CCR |= F_N;
	if(~(v1^v2) & (v1^res) & 0x80)
		m_CCR |= F_V;
	if(res & 0x100)
		m_CCR |= F_C;
	return res;
}

u8 h8_device::do_subx8(u8 v1, u8 v2)
{
	u8 c = m_CCR & F_C ? 1 : 0;
	u16 res = v1 - v2 - c;
	m_CCR &= ~(F_N|F_V|F_C);
	if(m_has_hc) {
		if(((v1 & 0xf) - (v2 & 0xf) - c) & 0x10)
			m_CCR |= F_H;
		else
			m_CCR &= ~F_H;
	}
	if(u8(res))
		m_CCR &= ~F_Z;
	if(s8(res) < 0)
		m_CCR |= F_N;
	if((v1^v2) & (v1^res) & 0x80)
		m_CCR |= F_V;
	if(res & 0x100)
		m_CCR |= F_C;
	return res;
}

u8 h8_device::do_inc8(u8 v1, u8 v2)
{
	u8 res = v1 + v2;
	m_CCR &= ~(F_N|F_V|F_Z);
	if(!res)
		m_CCR |= F_Z;
	else if(s8(res) < 0)
		m_CCR |= F_N;
	if(~(v1^v2) & (v1^res) & 0x80)
		m_CCR |= F_V;
	return res;
}

u16 h8_device::do_inc16(u16 v1, u16 v2)
{
	u16 res = v1 + v2;
	m_CCR &= ~(F_N|F_V|F_Z);
	if(!res)
		m_CCR |= F_Z;
	else if(s16(res) < 0)
		m_CCR |= F_N;
	if(~(v1^v2) & (v1^res) & 0x8000)
		m_CCR |= F_V;
	return res;
}

u32 h8_device::do_inc32(u32 v1, u32 v2)
{
	u32 res = v1 + v2;
	m_CCR &= ~(F_N|F_V|F_Z);
	if(!res)
		m_CCR |= F_Z;
	else if(s32(res) < 0)
		m_CCR |= F_N;
	if(~(v1^v2) & (v1^res) & 0x80000000)
		m_CCR |= F_V;
	return res;
}

u8 h8_device::do_add8(u8 v1, u8 v2)
{
	u16 res = v1 + v2;
	m_CCR &= ~(F_N|F_V|F_Z|F_C);
	if(m_has_hc) {
		if(((v1 & 0xf) + (v2 & 0xf)) & 0x10)
			m_CCR |= F_H;
		else
			m_CCR &= ~F_H;
	}
	if(!u8(res))
		m_CCR |= F_Z;
	else if(s8(res) < 0)
		m_CCR |= F_N;
	if(~(v1^v2) & (v1^res) & 0x80)
		m_CCR |= F_V;
	if(res & 0x100)
		m_CCR |= F_C;
	return res;
}

u16 h8_device::do_add16(u16 v1, u16 v2)
{
	u32 res = v1 + v2;
	m_CCR &= ~(F_N|F_V|F_Z|F_C);
	if(m_has_hc) {
		if(((v1 & 0xfff) + (v2 & 0xfff)) & 0x1000)
			m_CCR |= F_H;
		else
			m_CCR &= ~F_H;
	}
	if(!u16(res))
		m_CCR |= F_Z;
	else if(s16(res) < 0)
		m_CCR |= F_N;
	if(~(v1^v2) & (v1^res) & 0x8000)
		m_CCR |= F_V;
	if(res & 0x10000)
		m_CCR |= F_C;
	return res;
}

u32 h8_device::do_add32(u32 v1, u32 v2)
{
	u64 res = u64(v1) + u64(v2);
	m_CCR &= ~(F_N|F_V|F_Z|F_C);
	if(m_has_hc) {
		if(((v1 & 0xfffffff) + (v2 & 0xfffffff)) & 0x10000000)
			m_CCR |= F_H;
		else
			m_CCR &= ~F_H;
	}
	if(!u32(res))
		m_CCR |= F_Z;
	else if(s32(res) < 0)
		m_CCR |= F_N;
	if(~(v1^v2) & (v1^res) & 0x80000000)
		m_CCR |= F_V;
	if(res & 0x100000000ULL)
		m_CCR |= F_C;
	return res;
}

u8 h8_device::do_dec8(u8 v1, u8 v2)
{
	u8 res = v1 - v2;
	m_CCR &= ~(F_N|F_V|F_Z);
	if(!res)
		m_CCR |= F_Z;
	else if(s8(res) < 0)
		m_CCR |= F_N;
	if((v1^v2) & (v1^res) & 0x80)
		m_CCR |= F_V;
	return res;
}

u16 h8_device::do_dec16(u16 v1, u16 v2)
{
	u16 res = v1 - v2;
	m_CCR &= ~(F_N|F_V|F_Z);
	if(!res)
		m_CCR |= F_Z;
	else if(s16(res) < 0)
		m_CCR |= F_N;
	if((v1^v2) & (v1^res) & 0x8000)
		m_CCR |= F_V;
	return res;
}

u32 h8_device::do_dec32(u32 v1, u32 v2)
{
	u32 res = v1 - v2;
	m_CCR &= ~(F_N|F_V|F_Z);
	if(!res)
		m_CCR |= F_Z;
	else if(s32(res) < 0)
		m_CCR |= F_N;
	if((v1^v2) & (v1^res) & 0x80000000)
		m_CCR |= F_V;
	return res;
}

u8 h8_device::do_sub8(u8 v1, u8 v2)
{
	u16 res = v1 - v2;
	m_CCR &= ~(F_N|F_V|F_Z|F_C);
	if(m_has_hc) {
		if(((v1 & 0xf) - (v2 & 0xf)) & 0x10)
			m_CCR |= F_H;
		else
			m_CCR &= ~F_H;
	}
	if(!u8(res))
		m_CCR |= F_Z;
	else if(s8(res) < 0)
		m_CCR |= F_N;
	if((v1^v2) & (v1^res) & 0x80)
		m_CCR |= F_V;
	if(res & 0x100)
		m_CCR |= F_C;
	return res;
}

u16 h8_device::do_sub16(u16 v1, u16 v2)
{
	u32 res = v1 - v2;
	m_CCR &= ~(F_N|F_V|F_Z|F_C);
	if(m_has_hc) {
		if(((v1 & 0xfff) - (v2 & 0xfff)) & 0x1000)
			m_CCR |= F_H;
		else
			m_CCR &= ~F_H;
	}
	if(!u16(res))
		m_CCR |= F_Z;
	else if(s16(res) < 0)
		m_CCR |= F_N;
	if((v1^v2) & (v1^res) & 0x8000)
		m_CCR |= F_V;
	if(res & 0x10000)
		m_CCR |= F_C;
	return res;
}

u32 h8_device::do_sub32(u32 v1, u32 v2)
{
	u64 res = u64(v1) - u64(v2);
	m_CCR &= ~(F_N|F_V|F_Z|F_C);
	if(m_has_hc) {
		if(((v1 & 0xfffffff) - (v2 & 0xfffffff)) & 0x10000000)
			m_CCR |= F_H;
		else
			m_CCR &= ~F_H;
	}
	if(!u32(res))
		m_CCR |= F_Z;
	else if(s32(res) < 0)
		m_CCR |= F_N;
	if((v1^v2) & (v1^res) & 0x80000000)
		m_CCR |= F_V;
	if(res & 0x100000000ULL)
		m_CCR |= F_C;
	return res;
}

u8 h8_device::do_shal8(u8 v)
{
	m_CCR &= ~(F_N|F_V|F_Z|F_C);
	if(v & 0x80)
		m_CCR |= F_C;
	if((v & 0xc0) == 0x40 || (v & 0xc0) == 0x80)
		m_CCR |= F_V;
	v <<= 1;
	if(!v)
		m_CCR |= F_Z;
	else if(s8(v) < 0)
		m_CCR |= F_N;
	return v;
}

u16 h8_device::do_shal16(u16 v)
{
	m_CCR &= ~(F_N|F_V|F_Z|F_C);
	if(v & 0x8000)
		m_CCR |= F_C;
	if((v & 0xc000) == 0x4000 || (v & 0xc000) == 0x8000)
		m_CCR |= F_V;
	v <<= 1;
	if(!v)
		m_CCR |= F_Z;
	else if(s16(v) < 0)
		m_CCR |= F_N;
	return v;
}

u32 h8_device::do_shal32(u32 v)
{
	m_CCR &= ~(F_N|F_V|F_Z|F_C);
	if(v & 0x80000000)
		m_CCR |= F_C;
	if((v & 0xc0000000) == 0x40000000 || (v & 0xc0000000) == 0x80000000)
		m_CCR |= F_V;
	v <<= 1;
	if(!v)
		m_CCR |= F_Z;
	else if(s32(v) < 0)
		m_CCR |= F_N;
	return v;
}

u8 h8_device::do_shar8(u8 v)
{
	m_CCR &= ~(F_N|F_V|F_Z|F_C);
	if(v & 1)
		m_CCR |= F_C;
	v >>= 1;
	if(!v)
		m_CCR |= F_Z;
	else if(v & 0x40) {
		v |= 0x80;
		m_CCR |= F_N;
	}
	return v;
}

u16 h8_device::do_shar16(u16 v)
{
	m_CCR &= ~(F_N|F_V|F_Z|F_C);
	if(v & 1)
		m_CCR |= F_C;
	v >>= 1;
	if(!v)
		m_CCR |= F_Z;
	else if(v & 0x4000) {
		v |= 0x8000;
		m_CCR |= F_N;
	}
	return v;
}

u32 h8_device::do_shar32(u32 v)
{
	m_CCR &= ~(F_N|F_V|F_Z|F_C);
	if(v & 1)
		m_CCR |= F_C;
	v >>= 1;
	if(!v)
		m_CCR |= F_Z;
	else if(v & 0x40000000) {
		v |= 0x80000000;
		m_CCR |= F_N;
	}
	return v;
}

u8 h8_device::do_shll8(u8 v)
{
	m_CCR &= ~(F_N|F_V|F_Z|F_C);
	if(v & 0x80)
		m_CCR |= F_C;
	v <<= 1;
	if(!v)
		m_CCR |= F_Z;
	else if(s8(v) < 0)
		m_CCR |= F_N;
	return v;
}

u16 h8_device::do_shll16(u16 v)
{
	m_CCR &= ~(F_N|F_V|F_Z|F_C);
	if(v & 0x8000)
		m_CCR |= F_C;
	v <<= 1;
	if(!v)
		m_CCR |= F_Z;
	else if(s16(v) < 0)
		m_CCR |= F_N;
	return v;
}

u32 h8_device::do_shll32(u32 v)
{
	m_CCR &= ~(F_N|F_V|F_Z|F_C);
	if(v & 0x80000000)
		m_CCR |= F_C;
	v <<= 1;
	if(!v)
		m_CCR |= F_Z;
	else if(s32(v) < 0)
		m_CCR |= F_N;
	return v;
}

u8 h8_device::do_shlr8(u8 v)
{
	m_CCR &= ~(F_N|F_V|F_Z|F_C);
	if(v & 1)
		m_CCR |= F_C;
	v >>= 1;
	if(!v)
		m_CCR |= F_Z;
	return v;
}

u16 h8_device::do_shlr16(u16 v)
{
	m_CCR &= ~(F_N|F_V|F_Z|F_C);
	if(v & 1)
		m_CCR |= F_C;
	v >>= 1;
	if(!v)
		m_CCR |= F_Z;
	return v;
}

u32 h8_device::do_shlr32(u32 v)
{
	m_CCR &= ~(F_N|F_V|F_Z|F_C);
	if(v & 1)
		m_CCR |= F_C;
	v >>= 1;
	if(!v)
		m_CCR |= F_Z;
	return v;
}

u8 h8_device::do_shal2_8(u8 v)
{
	m_CCR &= ~(F_N|F_V|F_Z|F_C);
	if(v & 0x40)
		m_CCR |= F_C;
	if((v & 0xc0) == 0x40 || (v & 0xc0) == 0x80 ||
		(v & 0x60) == 0x20 || (v & 0x60) == 0x40)
		m_CCR |= F_V;
	v <<= 2;
	if(!v)
		m_CCR |= F_Z;
	else if(s8(v) < 0)
		m_CCR |= F_N;
	return v;
}

u16 h8_device::do_shal2_16(u16 v)
{
	m_CCR &= ~(F_N|F_V|F_Z|F_C);
	if(v & 0x4000)
		m_CCR |= F_C;
	if((v & 0xc000) == 0x4000 || (v & 0xc000) == 0x8000 ||
		(v & 0x6000) == 0x2000 || (v & 0x6000) == 0x4000)
		m_CCR |= F_V;
	v <<= 2;
	if(!v)
		m_CCR |= F_Z;
	else if(s16(v) < 0)
		m_CCR |= F_N;
	return v;
}

u32 h8_device::do_shal2_32(u32 v)
{
	m_CCR &= ~(F_N|F_V|F_Z|F_C);
	if(v & 0x40000000)
		m_CCR |= F_C;
	if((v & 0xc0000000) == 0x40000000 || (v & 0xc0000000) == 0x80000000 ||
		(v & 0x60000000) == 0x20000000 || (v & 0x60000000) == 0x40000000)
		m_CCR |= F_V;
	v <<= 2;
	if(!v)
		m_CCR |= F_Z;
	else if(s32(v) < 0)
		m_CCR |= F_N;
	return v;
}

u8 h8_device::do_shar2_8(u8 v)
{
	m_CCR &= ~(F_N|F_V|F_Z|F_C);
	if(v & 2)
		m_CCR |= F_C;
	v >>= 2;
	if(!v)
		m_CCR |= F_Z;
	else if(v & 0x20) {
		v |= 0xc0;
		m_CCR |= F_N;
	}
	return v;
}

u16 h8_device::do_shar2_16(u16 v)
{
	m_CCR &= ~(F_N|F_V|F_Z|F_C);
	if(v & 2)
		m_CCR |= F_C;
	v >>= 2;
	if(!v)
		m_CCR |= F_Z;
	else if(v & 0x2000) {
		v |= 0xc000;
		m_CCR |= F_N;
	}
	return v;
}

u32 h8_device::do_shar2_32(u32 v)
{
	m_CCR &= ~(F_N|F_V|F_Z|F_C);
	if(v & 2)
		m_CCR |= F_C;
	v >>= 2;
	if(!v)
		m_CCR |= F_Z;
	else if(v & 0x20000000) {
		v |= 0xc0000000;
		m_CCR |= F_N;
	}
	return v;
}

u8 h8_device::do_shll2_8(u8 v)
{
	m_CCR &= ~(F_N|F_V|F_Z|F_C);
	if(v & 0x40)
		m_CCR |= F_C;
	v <<= 2;
	if(!v)
		m_CCR |= F_Z;
	else if(s8(v) < 0)
		m_CCR |= F_N;
	return v;
}

u16 h8_device::do_shll2_16(u16 v)
{
	m_CCR &= ~(F_N|F_V|F_Z|F_C);
	if(v & 0x4000)
		m_CCR |= F_C;
	v <<= 2;
	if(!v)
		m_CCR |= F_Z;
	else if(s16(v) < 0)
		m_CCR |= F_N;
	return v;
}

u32 h8_device::do_shll2_32(u32 v)
{
	m_CCR &= ~(F_N|F_V|F_Z|F_C);
	if(v & 0x40000000)
		m_CCR |= F_C;
	v <<= 2;
	if(!v)
		m_CCR |= F_Z;
	else if(s32(v) < 0)
		m_CCR |= F_N;
	return v;
}

u8 h8_device::do_shlr2_8(u8 v)
{
	m_CCR &= ~(F_N|F_V|F_Z|F_C);
	if(v & 2)
		m_CCR |= F_C;
	v >>= 2;
	if(!v)
		m_CCR |= F_Z;
	return v;
}

u16 h8_device::do_shlr2_16(u16 v)
{
	m_CCR &= ~(F_N|F_V|F_Z|F_C);
	if(v & 2)
		m_CCR |= F_C;
	v >>= 2;
	if(!v)
		m_CCR |= F_Z;
	return v;
}

u32 h8_device::do_shlr2_32(u32 v)
{
	m_CCR &= ~(F_N|F_V|F_Z|F_C);
	if(v & 2)
		m_CCR |= F_C;
	v >>= 2;
	if(!v)
		m_CCR |= F_Z;
	return v;
}

u8 h8_device::do_rotl8(u8 v)
{
	m_CCR &= ~(F_N|F_V|F_Z|F_C);
	if(v & 0x80)
		m_CCR |= F_C;
	v = (v << 1) | (v >> 7);
	if(!v)
		m_CCR |= F_Z;
	else if(s8(v) < 0)
		m_CCR |= F_N;
	return v;
}

u16 h8_device::do_rotl16(u16 v)
{
	m_CCR &= ~(F_N|F_V|F_Z|F_C);
	if(v & 0x8000)
		m_CCR |= F_C;
	v = (v << 1) | (v >> 15);
	if(!v)
		m_CCR |= F_Z;
	else if(s16(v) < 0)
		m_CCR |= F_N;
	return v;
}

u32 h8_device::do_rotl32(u32 v)
{
	m_CCR &= ~(F_N|F_V|F_Z|F_C);
	if(v & 0x80000000)
		m_CCR |= F_C;
	v = (v << 1) | (v >> 31);
	if(!v)
		m_CCR |= F_Z;
	else if(s32(v) < 0)
		m_CCR |= F_N;
	return v;
}

u8 h8_device::do_rotr8(u8 v)
{
	m_CCR &= ~(F_N|F_V|F_Z|F_C);
	if(v & 0x01)
		m_CCR |= F_C;
	v = (v << 7) | (v >> 1);
	if(!v)
		m_CCR |= F_Z;
	else if(s8(v) < 0)
		m_CCR |= F_N;
	return v;
}

u16 h8_device::do_rotr16(u16 v)
{
	m_CCR &= ~(F_N|F_V|F_Z|F_C);
	if(v & 0x0001)
		m_CCR |= F_C;
	v = (v << 15) | (v >> 1);
	if(!v)
		m_CCR |= F_Z;
	else if(s16(v) < 0)
		m_CCR |= F_N;
	return v;
}

u32 h8_device::do_rotr32(u32 v)
{
	m_CCR &= ~(F_N|F_V|F_Z|F_C);
	if(v & 0x00000001)
		m_CCR |= F_C;
	v = (v << 31) | (v >> 1);
	if(!v)
		m_CCR |= F_Z;
	else if(s32(v) < 0)
		m_CCR |= F_N;
	return v;
}

u8 h8_device::do_rotxl8(u8 v)
{
	u8 c = m_CCR & F_C ? 1 : 0;
	m_CCR &= ~(F_N|F_V|F_Z|F_C);
	if(v & 0x80)
		m_CCR |= F_C;
	v = (v << 1) | c;
	if(!v)
		m_CCR |= F_Z;
	else if(s8(v) < 0)
		m_CCR |= F_N;
	return v;
}

u16 h8_device::do_rotxl16(u16 v)
{
	u16 c = m_CCR & F_C ? 1 : 0;
	m_CCR &= ~(F_N|F_V|F_Z|F_C);
	if(v & 0x8000)
		m_CCR |= F_C;
	v = (v << 1) | c;
	if(!v)
		m_CCR |= F_Z;
	else if(s16(v) < 0)
		m_CCR |= F_N;
	return v;
}

u32 h8_device::do_rotxl32(u32 v)
{
	u32 c = m_CCR & F_C ? 1 : 0;
	m_CCR &= ~(F_N|F_V|F_Z|F_C);
	if(v & 0x80000000)
		m_CCR |= F_C;
	v = (v << 1) | c;
	if(!v)
		m_CCR |= F_Z;
	else if(s32(v) < 0)
		m_CCR |= F_N;
	return v;
}

u8 h8_device::do_rotxr8(u8 v)
{
	u8 c = m_CCR & F_C ? 1 : 0;
	m_CCR &= ~(F_N|F_V|F_Z|F_C);
	if(v & 0x01)
		m_CCR |= F_C;
	v = (v >> 1) | (c << 7);
	if(!v)
		m_CCR |= F_Z;
	else if(s8(v) < 0)
		m_CCR |= F_N;
	return v;
}

u16 h8_device::do_rotxr16(u16 v)
{
	u8 c = m_CCR & F_C ? 1 : 0;
	m_CCR &= ~(F_N|F_V|F_Z|F_C);
	if(v & 0x0001)
		m_CCR |= F_C;
	v = (v >> 1) | (c << 15);
	if(!v)
		m_CCR |= F_Z;
	else if(s16(v) < 0)
		m_CCR |= F_N;
	return v;
}

u32 h8_device::do_rotxr32(u32 v)
{
	u8 c = m_CCR & F_C ? 1 : 0;
	m_CCR &= ~(F_N|F_V|F_Z|F_C);
	if(v & 0x00000001)
		m_CCR |= F_C;
	v = (v >> 1) | (c << 31);
	if(!v)
		m_CCR |= F_Z;
	else if(s32(v) < 0)
		m_CCR |= F_N;
	return v;
}

u8 h8_device::do_rotl2_8(u8 v)
{
	m_CCR &= ~(F_N|F_V|F_Z|F_C);
	if(v & 0x40)
		m_CCR |= F_C;
	v = (v << 2) | (v >> 6);
	if(!v)
		m_CCR |= F_Z;
	else if(s8(v) < 0)
		m_CCR |= F_N;
	return v;
}

u16 h8_device::do_rotl2_16(u16 v)
{
	m_CCR &= ~(F_N|F_V|F_Z|F_C);
	if(v & 0x4000)
		m_CCR |= F_C;
	v = (v << 2) | (v >> 14);
	if(!v)
		m_CCR |= F_Z;
	else if(s16(v) < 0)
		m_CCR |= F_N;
	return v;
}

u32 h8_device::do_rotl2_32(u32 v)
{
	m_CCR &= ~(F_N|F_V|F_Z|F_C);
	if(v & 0x40000000)
		m_CCR |= F_C;
	v = (v << 2) | (v >> 30);
	if(!v)
		m_CCR |= F_Z;
	else if(s32(v) < 0)
		m_CCR |= F_N;
	return v;
}

u8 h8_device::do_rotr2_8(u8 v)
{
	m_CCR &= ~(F_N|F_V|F_Z|F_C);
	if(v & 0x02)
		m_CCR |= F_C;
	v = (v << 6) | (v >> 2);
	if(!v)
		m_CCR |= F_Z;
	else if(s8(v) < 0)
		m_CCR |= F_N;
	return v;
}

u16 h8_device::do_rotr2_16(u16 v)
{
	m_CCR &= ~(F_N|F_V|F_Z|F_C);
	if(v & 0x0002)
		m_CCR |= F_C;
	v = (v << 14) | (v >> 2);
	if(!v)
		m_CCR |= F_Z;
	else if(s16(v) < 0)
		m_CCR |= F_N;
	return v;
}

u32 h8_device::do_rotr2_32(u32 v)
{
	m_CCR &= ~(F_N|F_V|F_Z|F_C);
	if(v & 0x00000002)
		m_CCR |= F_C;
	v = (v << 30) | (v >> 2);
	if(!v)
		m_CCR |= F_Z;
	else if(s32(v) < 0)
		m_CCR |= F_N;
	return v;
}

u8 h8_device::do_rotxl2_8(u8 v)
{
	u8 c = m_CCR & F_C ? 1 : 0;
	m_CCR &= ~(F_N|F_V|F_Z|F_C);
	if(v & 0x40)
		m_CCR |= F_C;
	v = (v << 2) | (c << 1) | (v >> 7);
	if(!v)
		m_CCR |= F_Z;
	else if(s8(v) < 0)
		m_CCR |= F_N;
	return v;
}

u16 h8_device::do_rotxl2_16(u16 v)
{
	u16 c = m_CCR & F_C ? 1 : 0;
	m_CCR &= ~(F_N|F_V|F_Z|F_C);
	if(v & 0x4000)
		m_CCR |= F_C;
	v = (v << 2) | (c << 1) | (v >> 15);
	if(!v)
		m_CCR |= F_Z;
	else if(s16(v) < 0)
		m_CCR |= F_N;
	return v;
}

u32 h8_device::do_rotxl2_32(u32 v)
{
	u32 c = m_CCR & F_C ? 1 : 0;
	m_CCR &= ~(F_N|F_V|F_Z|F_C);
	if(v & 0x40000000)
		m_CCR |= F_C;
	v = (v << 2) | (c << 1) | (v >> 31);
	if(!v)
		m_CCR |= F_Z;
	else if(s32(v) < 0)
		m_CCR |= F_N;
	return v;
}

u8 h8_device::do_rotxr2_8(u8 v)
{
	u8 c = m_CCR & F_C ? 1 : 0;
	m_CCR &= ~(F_N|F_V|F_Z|F_C);
	if(v & 0x02)
		m_CCR |= F_C;
	v = (v >> 2) | (c << 6) | (v << 7);
	if(!v)
		m_CCR |= F_Z;
	else if(s8(v) < 0)
		m_CCR |= F_N;
	return v;
}

u16 h8_device::do_rotxr2_16(u16 v)
{
	u16 c = m_CCR & F_C ? 1 : 0;
	m_CCR &= ~(F_N|F_V|F_Z|F_C);
	if(v & 0x0002)
		m_CCR |= F_C;
	v = (v >> 2) | (c << 14) | (v << 15);
	if(!v)
		m_CCR |= F_Z;
	else if(s16(v) < 0)
		m_CCR |= F_N;
	return v;
}

u32 h8_device::do_rotxr2_32(u32 v)
{
	u32 c = m_CCR & F_C ? 1 : 0;
	m_CCR &= ~(F_N|F_V|F_Z|F_C);
	if(v & 0x00000002)
		m_CCR |= F_C;
	v = (v >> 2) | (c << 30) | (v << 31);
	if(!v)
		m_CCR |= F_Z;
	else if(s32(v) < 0)
		m_CCR |= F_N;
	return v;
}

void h8_device::set_nzv8(u8 v)
{
	m_CCR &= ~(F_N|F_V|F_Z);
	if(!v)
		m_CCR |= F_Z;
	else if(s8(v) < 0)
		m_CCR |= F_N;
}

void h8_device::set_nzv16(u16 v)
{
	m_CCR &= ~(F_N|F_V|F_Z);
	if(!v)
		m_CCR |= F_Z;
	else if(s16(v) < 0)
		m_CCR |= F_N;
}

void h8_device::set_nzv32(u32 v)
{
	m_CCR &= ~(F_N|F_V|F_Z);
	if(!v)
		m_CCR |= F_Z;
	else if(s32(v) < 0)
		m_CCR |= F_N;
}

void h8_device::set_nz16(u16 v)
{
	m_CCR &= ~(F_N|F_Z);
	if(!v)
		m_CCR |= F_Z;
	else if(s16(v) < 0)
		m_CCR |= F_N;
}

void h8_device::set_nz32(u32 v)
{
	m_CCR &= ~(F_N|F_Z);
	if(!v)
		m_CCR |= F_Z;
	else if(s32(v) < 0)
		m_CCR |= F_N;
}

#include "h8.hxx"

} // namespace H8Emu
