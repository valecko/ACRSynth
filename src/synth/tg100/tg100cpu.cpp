// license:BSD-3-Clause
// copyright-holders:R. Belmont, AJR, Olivier Galibert, Aaron Giles
/***************************************************************************

    Hitachi HD6435208 (H8/520) with the memory map of the Yamaha TG100

    ACRSynth: standalone port of MAME src/devices/cpu/h8500/h8520.cpp,
    h8500_intc.cpp (H8/520 part), h8500_frt.cpp + h8/h8_timer16.cpp
    (channel), h8/h8_timer8.cpp, h8/h8_sci.cpp (registers), h8/h8_adc.cpp
    (3337), h8/h8_port.cpp, machine/eepromser.cpp + eeprom.cpp (93C46,
    16 bit) and the machine yamaha/tg100.cpp (mamedev/mame commit
    148ff819fe7d, see include/synth/tg100/tg100emu.h). The register
    handlers keep the MAME logic; the address map is decoded by hand (8-bit
    bus, 20-bit addresses in maximum mode).

***************************************************************************/

#include "synth/tg100/tg100emu.h"

#include <string.h>

namespace TG100Emu {

/***************************************************************************
    interrupt controller (h8500_intc.cpp, H8/520)
***************************************************************************/

const int tg_intc::vector_to_slot[MAX_VECTORS] =
{
	-1, -1, -1, -1, -1, -1, -1, -1, // 0-7: reset, CPU exceptions
	-1, -1, -1, -1, -1, -1, -1, -1, // 8-15: NMI at 11 (fixed level 8)
	-1, -1, -1, -1, -1, -1, -1, -1, // 16-31: TRAPA
	-1, -1, -1, -1, -1, -1, -1, -1,
	 0,  1,  1,  1,  1,  1,  1,  1, // IRQ0 (+WDT), IRQ1-IRQ7 (one shared level)
	 2,  2,  2,  2,  3,  3,  3,  3, // FRT1 ICI/OCIA/OCIB/FOVI, FRT2 same
	 4,  4,  4, -1,  5,  5,  5, -1, // 8-bit timer CMIA/CMIB/OVI, SCI1 ERI/RXI/TXI
	 6,  6,  6, -1,  7, -1, -1, -1, // SCI2 ERI/RXI/TXI, A/D ADI
	-1, -1, -1, -1, -1, -1, -1, -1, // 64-79: unused
	-1, -1, -1, -1, -1, -1, -1, -1
};

// h8520_irq_vectors
static const int irq_vectors[8] = { 32, 33, 34, 35, 36, 37, 38, 39 };

void tg_intc::reset()
{
	memset(m_pending_irqs, 0, sizeof(m_pending_irqs));
	memset(m_ipr, 0, sizeof(m_ipr));
	memset(m_dte, 0, sizeof(m_dte));
	m_nmicr = 0x00;
	m_irqcr = 0x00;
	m_irq_req = 0;
	m_ipr_filter = 7;
}

void tg_intc::internal_interrupt(int vector)
{
	m_pending_irqs[vector >> 5] |= 1U << (vector & 31);
	update_irq_state();
}

void tg_intc::clear_interrupt(int vector)
{
	m_pending_irqs[vector >> 5] &= ~(1U << (vector & 31));
	update_irq_state();
}

int tg_intc::interrupt_taken(int vector)
{
	// ACRSynth: the DTC is not emulated (MAME only logs a vector that should use it)
	if (vector == NMI_VECTOR)
	{
		m_pending_irqs[vector >> 5] &= ~(1U << (vector & 31));
		update_irq_state();
		return -1;
	}

	for (int i = 0; i < IRQ_PINS; i++)
	{
		if (vector == irq_vectors[i])
		{
			if (i != 0)
			{
				m_irq_req &= ~(1 << i);
			}
			if (!BIT(m_irq_req, i))
			{
				m_pending_irqs[vector >> 5] &= ~(1U << (vector & 31));
			}
			update_irq_state();
			return i;
		}
	}

	m_pending_irqs[vector >> 5] &= ~(1U << (vector & 31));
	update_irq_state();
	return 8;   // internal sources have no input line
}

void tg_intc::set_irq_request(int pin, bool state)
{
	if (state == bool(BIT(m_irq_req, pin)))
	{
		return;
	}

	const int vect = irq_vectors[pin];
	if (state)
	{
		m_irq_req |= 1 << pin;
		m_pending_irqs[vect >> 5] |= 1U << (vect & 31);
	}
	else
	{
		m_irq_req &= ~(1 << pin);
		m_pending_irqs[vect >> 5] &= ~(1U << (vect & 31));
	}
}

// ACRSynth: only the IRQ pins, NMI is not connected on the TG100
void tg_intc::set_input(int inputnum, bool state)
{
	if (inputnum >= 0 && inputnum < IRQ_PINS)
	{
		const u8 mask = 1 << inputnum;
		const bool was_asserted = (m_irq_input & mask) != 0;
		if (state)
		{
			m_irq_input |= mask;
		}
		else
		{
			m_irq_input &= ~mask;
		}

		if (inputnum == 0)
		{
			set_irq_request(0, state && BIT(m_irqcr, 0));
			update_irq_state();
		}
		else if (state && !was_asserted && BIT(m_irqcr, inputnum))
		{
			set_irq_request(inputnum, true);
			update_irq_state();
		}
	}
}

void tg_intc::set_filter(int ipr_filter)
{
	if (m_ipr_filter != ipr_filter)
	{
		m_ipr_filter = ipr_filter;
		update_irq_state();
	}
}

void tg_intc::check_external_irqs()
{
	set_irq_request(0, BIT(m_irq_input, 0) && BIT(m_irqcr, 0));
	for (int i = 1; i < IRQ_PINS; i++)
	{
		if (!BIT(m_irqcr, i))
		{
			set_irq_request(i, false);
		}
	}
}

void tg_intc::update_irq_state()
{
	int cur_vector = 0;
	int cur_level = -1;

	for (int i = 0; i < (MAX_VECTORS + 31) / 32; i++)
	{
		const u32 pending = m_pending_irqs[i];
		if (pending)
		{
			for (int j = 0; j < 32; j++)
			{
				if (BIT(pending, j))
				{
					const int vect = i * 32 + j;
					const int level = get_priority(vect);
					if (level > m_ipr_filter && level > cur_level)
					{
						cur_vector = vect;
						cur_level = level;
					}
				}
			}
		}
	}

	m_cpu->set_irq(cur_vector, cur_level, cur_vector == NMI_VECTOR);
}

int tg_intc::get_priority(int vect) const
{
	if (vect == NMI_VECTOR)
	{
		return 8;
	}

	const int slot = (vect >= 0 && vect < MAX_VECTORS) ? vector_to_slot[vect] : -1;
	if (slot < 0)
	{
		return 0;
	}

	return (m_ipr[slot >> 1] >> (BIT(slot, 0) ? 0 : 4)) & 7;
}

void tg_intc::ipr_w(int n, u8 data)
{
	m_ipr[n] = data & 0x77;
	update_irq_state();
}

void tg_intc::irqcr_w(u8 data)
{
	m_irqcr = data;   // m_irqcr_bits = 0xff
	check_external_irqs();
	update_irq_state();
}

/***************************************************************************
    16-bit free-running timer (h8500_frt.cpp on h8_timer16.cpp)
***************************************************************************/

tg_frt::tg_frt(tg100_device *cpu, tg_intc *intc, int irq_base) :
	m_cpu(cpu), m_intc(intc)
{
	m_interrupt[0] = irq_base + 1; // OCIA
	m_interrupt[1] = irq_base + 2; // OCIB
	m_interrupt[2] = irq_base;     // ICI
	m_interrupt[3] = -1;
	m_interrupt[4] = irq_base + 3; // FOVI
	m_interrupt[5] = -1;
}

void tg_frt::reset()
{
	// h8_timer16_channel_device::device_reset() (the channel is always
	// active: H8_TIMER16 default tstr 0xff)
	m_tcr = 0;
	m_tcnt = 0;
	memset(m_tgr, 0xff, sizeof(m_tgr));
	m_tgr_clearing = TGR_CLEAR_NONE;
	m_clock_type = DIV_1;
	m_clock_divider = 0;
	m_counter_cycle = 0x10000;
	m_phase = 0;
	m_ier = 0;
	m_isr = 0;
	m_last_clock_update = 0;
	m_event_time = 0;

	// h8500_frt_device::device_reset()
	m_tcsr = 0;
	m_temp = 0;
	m_tgr[2] = 0;
	m_clock_divider = 2;
}

void tg_frt::tcr_w(u8 data)
{
	update_counter();
	m_tcr = data;
	tcr_update();
	recalc_event();
}

u8 tg_frt::tsr_r()
{
	update_counter();
	return isr_to_sr();
}

void tg_frt::tsr_w(u8 data)
{
	update_counter();
	isr_update(data);
	recalc_event();
}

u16 tg_frt::tcnt_r()
{
	update_counter();
	return m_tcnt;
}

void tg_frt::tcnt_w(u16 data)
{
	update_counter();
	m_tcnt = data;
	recalc_event();
}

void tg_frt::tgr_w(offs_t offset, u16 data)
{
	update_counter();
	m_tgr[offset] = data;
	recalc_event();
}

u64 tg_frt::internal_update(u64 current_time)
{
	while(m_event_time && current_time >= m_event_time) {
		update_counter(m_event_time);
		recalc_event(m_event_time);
	}

	return m_event_time;
}

void tg_frt::notify_standby(int state)
{
	if(!state && m_event_time) {
		u64 delta = m_cpu->total_cycles() - m_cpu->standby_time();
		m_event_time += delta;
		m_last_clock_update += delta;
	}
}

void tg_frt::update_counter(u64 cur_time)
{
	if(m_clock_type != DIV_1)
		return;

	if(!cur_time)
		cur_time = m_cpu->total_cycles();

	u64 base_time = m_last_clock_update;
	m_last_clock_update = cur_time;
	u64 new_time = cur_time;
	if(m_clock_divider) {
		base_time = (base_time + m_phase) >> m_clock_divider;
		new_time = (new_time + m_phase) >> m_clock_divider;
	}
	if(new_time == base_time)
		return;

	// ACRSynth: the FRT always counts up (m_counter_incrementing)
	u16 prev = m_tcnt;
	u64 delta = new_time - base_time;
	u64 tt = m_tcnt + delta;

	if(prev >= m_counter_cycle) {
		if(tt >= 0x10000)
			m_tcnt = (tt - 0x10000) % m_counter_cycle;
		else
			m_tcnt = tt;
	} else
		m_tcnt = tt % m_counter_cycle;

	for(int i = 0; i < m_tgr_count; i++) {
		u16 cmp = m_tgr[i] + 1;
		bool match = m_tcnt == cmp || (tt == cmp && tt == m_counter_cycle);
		if(!match) {
			// Need to do additional checks here for software that polls the flags with interrupts disabled, since recalc_event only schedules IRQ events.
			if(prev >= m_counter_cycle)
				match = (cmp > prev && tt >= cmp) || (cmp <= m_counter_cycle && m_tcnt < m_counter_cycle && (delta - (0x10000 - prev)) >= cmp);
			else if(cmp <= m_counter_cycle)
				match = delta >= m_counter_cycle || (prev < cmp && tt >= cmp) || (m_tcnt <= prev && m_tcnt >= cmp);
		}

		if(match) {
			m_isr |= 1 << i;
			if(BIT(m_ier, i) && m_interrupt[i] != -1)
				m_intc->internal_interrupt(m_interrupt[i]);
		}
	}
	if(tt >= 0x10000 && (m_counter_cycle == 0x10000 || prev >= m_counter_cycle)) {
		m_isr |= IRQ_V;
		if(m_ier & IRQ_V && m_interrupt[4] != -1)
			m_intc->internal_interrupt(m_interrupt[4]);
	}
}

void tg_frt::recalc_event(u64 cur_time)
{
	bool update_cpu = cur_time == 0;
	u64 old_event_time = m_event_time;

	if(m_clock_type != DIV_1) {
		m_event_time = 0;
		if(old_event_time && update_cpu)
			m_cpu->internal_update();

		return;
	}

	if(!cur_time)
		cur_time = m_cpu->total_cycles();

	u32 event_delay = 0xffffffff;
	if(m_tgr_clearing >= 0)
		m_counter_cycle = m_tgr[m_tgr_clearing] + 1;
	else
		m_counter_cycle = 0x10000;
	if((m_ier & IRQ_V && m_interrupt[4] != -1) && (m_counter_cycle == 0x10000 || m_tcnt >= m_counter_cycle))
		event_delay = 0x10000 - m_tcnt;

	for(int i = 0; i < m_tgr_count; i++)
		if(BIT(m_ier, i) && m_interrupt[i] != -1) {
			u32 new_delay = 0xffffffff;
			u16 cmp = m_tgr[i] + 1;
			if(cmp > m_tcnt) {
				if(m_tcnt >= m_counter_cycle || cmp <= m_counter_cycle)
					new_delay = cmp - m_tcnt;
			} else if(cmp <= m_counter_cycle) {
				if(m_tcnt < m_counter_cycle)
					new_delay = (m_counter_cycle - m_tcnt) + cmp;
				else
					new_delay = (0x10000 - m_tcnt) + cmp;
			}
			if(event_delay > new_delay)
				event_delay = new_delay;
		}

	if(event_delay != 0xffffffff)
		m_event_time = ((((cur_time + (1ULL << m_clock_divider) - m_phase) >> m_clock_divider) + event_delay - 1) << m_clock_divider) + m_phase;
	else
		m_event_time = 0;

	if(old_event_time != m_event_time && update_cpu)
		m_cpu->internal_update();
}

void tg_frt::tcr_update()
{
	m_ier =
		(m_tcr & 0x10 ? IRQ_V : 0) |
		(m_tcr & 0x20 ? IRQ_A : 0) |
		(m_tcr & 0x40 ? IRQ_B : 0) |
		(m_tcr & 0x80 ? IRQ_C : 0);

	m_clock_type = DIV_1;
	switch (m_tcr & 3)
	{
	case 0: // o/4
		m_clock_divider = 2;
		break;
	case 1: // o/8
		m_clock_divider = 3;
		break;
	case 2: // o/32
		m_clock_divider = 5;
		break;
	case 3: // external clock input, counted on the rising edge
		m_clock_type = -1;
		break;
	}
}

// The flag bits (7-4) can be cleared by writing 0 but never set by software.
void tg_frt::isr_update(u8 val)
{
	m_tcsr = val;

	if (val & 0x01)
	{
		m_tgr_clearing = 0;    // CCLRA: clear the FRC on compare-match A
	}
	else
	{
		m_tgr_clearing = TGR_CLEAR_NONE;
	}

	if (!(val & 0x10))
	{
		m_isr &= ~IRQ_V;
	}
	if (!(val & 0x20))
	{
		m_isr &= ~IRQ_A;
	}
	if (!(val & 0x40))
	{
		m_isr &= ~IRQ_B;
	}
	if (!(val & 0x80))
	{
		m_isr &= ~IRQ_C;
	}
}

u8 tg_frt::isr_to_sr() const
{
	return (m_tcsr & 0x0f) |
		(m_isr & IRQ_V ? 0x10 : 0) |
		(m_isr & IRQ_A ? 0x20 : 0) |
		(m_isr & IRQ_B ? 0x40 : 0) |
		(m_isr & IRQ_C ? 0x80 : 0);
}

// 8-bit-bus accessors: a read of the high byte latches the low byte in
// TEMP, a write to the high byte is latched in TEMP and committed when
// the low byte is written (section 10.3)
u8 tg_frt::frc8_r(offs_t offset)
{
	if (!offset)
	{
		const u16 v = tcnt_r();
		m_temp = v & 0xff;
		return v >> 8;
	}
	return m_temp;
}

void tg_frt::frc8_w(offs_t offset, u8 data)
{
	if (!offset)
		m_temp = data;
	else
		tcnt_w((u16(m_temp) << 8) | data);
}

void tg_frt::ocra8_w(offs_t offset, u8 data)
{
	if (!offset)
		m_temp = data;
	else
		tgr_w(0, (u16(m_temp) << 8) | data);
}

void tg_frt::ocrb8_w(offs_t offset, u8 data)
{
	if (!offset)
		m_temp = data;
	else
		tgr_w(1, (u16(m_temp) << 8) | data);
}

u8 tg_frt::icr8_r(offs_t offset)
{
	if (!offset)
	{
		const u16 v = m_tgr[2];
		m_temp = v & 0xff;
		return v >> 8;
	}
	return m_temp;
}

/***************************************************************************
    8-bit timer (h8_timer8.cpp)
***************************************************************************/

// H8_TIMER8_CHANNEL(config, m_tmr, *this, m_intc, 48, 49, 50, 8, 8, 64, 64, 1024, 1024)
const int tg_timer8::m_div_tab[6] = { 8, 8, 64, 64, 1024, 1024 };

void tg_timer8::reset()
{
	m_tcr = 0x00;
	m_tcsr = 0x10;   // no ADTE / ICE
	m_tcor[0] = 0xff;
	m_tcor[1] = 0xff;
	m_tcnt = 0x00;
	m_counter_cycle = 0x100;
	m_clock_type = STOPPED;
	m_clock_divider = 0;
	m_clear_type = CLEAR_NONE;
	m_last_clock_update = 0;
	m_event_time = 0;
}

void tg_timer8::tcr_w(u8 data)
{
	update_counter();

	const u8 prev = m_tcr;
	m_tcr = data;
	update_tcr();

	// fire any pending interrupts if they're being enabled now
	if(!(prev & TCR_CMIEA) && (m_tcr & TCR_CMIEA) && (m_tcsr & TCSR_CMFA))
		m_intc->internal_interrupt(m_irq_ca);
	if(!(prev & TCR_CMIEB) && (m_tcr & TCR_CMIEB) && (m_tcsr & TCSR_CMFB))
		m_intc->internal_interrupt(m_irq_cb);
	if(!(prev & TCR_OVIE) && (m_tcr & TCR_OVIE) && (m_tcsr & TCSR_OVF))
		m_intc->internal_interrupt(m_irq_v);

	recalc_event();
}

void tg_timer8::update_tcr()
{
	// ACRSynth: no chained timer, no external clock input (m_extra_clock_bit = false)
	switch(m_tcr & TCR_CKS) {
	case 1: case 2: case 3:
		m_clock_type = DIV;
		m_clock_divider = m_div_tab[((m_tcr & TCR_CKS)-1)*2];
		break;
	default:
		m_clock_type = STOPPED;
		m_clock_divider = 0;
		break;
	}

	switch(m_tcr & TCR_CCLR) {
	case 0x00:
		m_clear_type = CLEAR_NONE;
		break;
	case 0x08:
		m_clear_type = CLEAR_A;
		break;
	case 0x10:
		m_clear_type = CLEAR_B;
		break;
	case 0x18:
		m_clear_type = CLEAR_EXTERNAL;
		break;
	}
}

void tg_timer8::tcsr_w(u8 data)
{
	update_counter();

	const u8 mask = 0x0f;
	m_tcsr = (m_tcsr & ~mask) | (data & mask);
	m_tcsr &= data | 0x1f;

	recalc_event();
}

void tg_timer8::tcor_w(offs_t offset, u8 data)
{
	update_counter();
	m_tcor[offset] = data;
	recalc_event();
}

u8 tg_timer8::tcnt_r()
{
	update_counter();
	recalc_event();
	return m_tcnt;
}

void tg_timer8::tcnt_w(u8 data)
{
	update_counter();
	m_tcnt = data;
	recalc_event();
}

u64 tg_timer8::internal_update(u64 current_time)
{
	while(m_event_time && current_time >= m_event_time) {
		update_counter(m_event_time);
		recalc_event(m_event_time);
	}

	return m_event_time;
}

void tg_timer8::notify_standby(int state)
{
	if(!state && m_event_time) {
		u64 delta = m_cpu->total_cycles() - m_cpu->standby_time();
		m_event_time += delta;
		m_last_clock_update += delta;
	}
}

void tg_timer8::update_counter(u64 cur_time, u64 delta)
{
	if(m_clock_type == DIV) {
		if(!cur_time)
			cur_time = m_cpu->total_cycles();

		u64 base_time = (m_last_clock_update + m_clock_divider/2) / m_clock_divider;
		m_last_clock_update = cur_time;
		u64 new_time = (cur_time + m_clock_divider/2) / m_clock_divider;
		delta = new_time - base_time;
	}

	if(!delta)
		return;

	u8 prev = m_tcnt;
	u64 tt = m_tcnt + delta;

	if(prev >= m_counter_cycle) {
		if(tt >= 0x100)
			m_tcnt = (tt - 0x100) % m_counter_cycle;
		else
			m_tcnt = tt;
	} else
		m_tcnt = tt % m_counter_cycle;

	u8 cmp = m_tcor[0] + 1;
	if(m_tcnt == cmp || (tt == cmp && tt == m_counter_cycle)) {
		if(!(m_tcsr & TCSR_CMFA)) {
			m_tcsr |= TCSR_CMFA;
			if(m_tcr & TCR_CMIEA)
				m_intc->internal_interrupt(m_irq_ca);
		}
	}

	cmp = m_tcor[1] + 1;
	if(m_tcnt == cmp || (tt == cmp && tt == m_counter_cycle)) {
		if(!(m_tcsr & TCSR_CMFB)) {
			m_tcsr |= TCSR_CMFB;
			if(m_tcr & TCR_CMIEB)
				m_intc->internal_interrupt(m_irq_cb);
		}
	}

	if(tt >= 0x100 && (m_counter_cycle == 0x100 || prev >= m_counter_cycle)) {
		if(!(m_tcsr & TCSR_OVF)) {
			m_tcsr |= TCSR_OVF;
			if(m_tcr & TCR_OVIE)
				m_intc->internal_interrupt(m_irq_v);
		}
	}
}

void tg_timer8::recalc_event(u64 cur_time)
{
	bool update_cpu = cur_time == 0;
	u64 old_event_time = m_event_time;

	if(m_clock_type != DIV) {
		m_event_time = 0;
		if(old_event_time && update_cpu)
			m_cpu->internal_update();
		return;
	}

	if(!cur_time)
		cur_time = m_cpu->total_cycles();

	u32 event_delay = 0xffffffff;
	if(m_clear_type == CLEAR_A || m_clear_type == CLEAR_B)
		m_counter_cycle = m_tcor[m_clear_type - CLEAR_A] + 1;
	else
		m_counter_cycle = 0x100;
	if(m_counter_cycle == 0x100 || m_tcnt >= m_counter_cycle)
		event_delay = 0x100 - m_tcnt;

	for(auto &tcor : m_tcor) {
		u32 new_delay = 0xffffffff;
		u8 cmp = tcor + 1;
		if(cmp > m_tcnt) {
			if(m_tcnt >= m_counter_cycle || cmp <= m_counter_cycle)
				new_delay = cmp - m_tcnt;
		} else if(cmp <= m_counter_cycle) {
			if(m_tcnt < m_counter_cycle)
				new_delay = (m_counter_cycle - m_tcnt) + cmp;
			else
				new_delay = (0x100 - m_tcnt) + cmp;
		}
		if(event_delay > new_delay)
			event_delay = new_delay;
	}

	if(event_delay != 0xffffffff)
		m_event_time = ((((cur_time + m_clock_divider/2) / m_clock_divider) + event_delay - 1) * m_clock_divider) + m_clock_divider/2;
	else
		m_event_time = 0;

	if(old_event_time != m_event_time && update_cpu)
		m_cpu->internal_update();
}

/***************************************************************************
    serial port (h8_sci.cpp registers, as include/synth/xg/xgemu.h)
***************************************************************************/

void tg_sci::reset()
{
	m_rdr = 0x00;
	m_tdr = 0xff;
	m_smr = 0x00;
	m_scr = 0x00;
	m_ssr = 0x84;
	m_ssr_read = 0x00;
	m_brr = 0xff;
	m_rxq_read = m_rxq_write = 0;
	m_rx_next = 0;
}

bool tg_sci::queue_rx(u8 data)
{
	const unsigned next = (m_rxq_write + 1) & (RX_QUEUE - 1);
	if(next == m_rxq_read)
		return false;
	m_rxq[m_rxq_write] = data;
	m_rxq_write = next;
	return true;
}

// ACRSynth: replaces the bit level receiver. A queued byte is received
// (rx_done) when the receiver is enabled, at least one MIDI byte time after
// the previous one. Bytes wait in the queue while the receiver is off
// (firmware boot) instead of being lost.
u64 tg_sci::internal_update(u64 current_time)
{
	if(m_rxq_read == m_rxq_write || !(m_scr & SCR_RE))
		return 0;

	if(current_time >= m_rx_next) {
		const u8 data = m_rxq[m_rxq_read];
		m_rxq_read = (m_rxq_read + 1) & (RX_QUEUE - 1);
		m_rx_next = current_time + m_byte_cycles;
		rx_done(data);
		if(m_rxq_read == m_rxq_write)
			return 0;
	}

	return m_rx_next ? m_rx_next : 1;
}

void tg_sci::scr_w(u8 data)
{
	u8 delta = m_scr ^ data;
	m_scr = data;

	if((delta & SCR_TIE) && (m_scr & SCR_TIE) && (m_ssr & SSR_TDRE))
		m_intc->internal_interrupt(m_txi_int);
	if((delta & SCR_TEIE) && (m_scr & SCR_TEIE) && (m_ssr & SSR_TEND))
		m_intc->internal_interrupt(m_tei_int);
	if((delta & SCR_RIE) && (m_scr & SCR_RIE) && (m_ssr & SSR_RDRF))
		m_intc->internal_interrupt(m_rxi_int);
	if((delta & SCR_RIE) && (m_scr & SCR_RIE) && has_recv_error())
		m_intc->internal_interrupt(m_eri_int);

	if((delta & SCR_TIE) && !(m_scr & SCR_TIE))
		m_intc->clear_interrupt(m_txi_int);
	if((delta & SCR_TEIE) && !(m_scr & SCR_TEIE))
		m_intc->clear_interrupt(m_tei_int);
	if((delta & SCR_RIE) && !(m_scr & SCR_RIE)) {
		m_intc->clear_interrupt(m_rxi_int);
		m_intc->clear_interrupt(m_eri_int);
	}

	// ACRSynth: the receiver may have been enabled, reschedule the queue
	if(delta & SCR_RE)
		m_cpu->internal_update();
}

void tg_sci::ssr_w(u8 data)
{
	if((m_scr & SCR_TE) && (m_ssr & m_ssr_read & SSR_TDRE) && !(data & SSR_TDRE))
		m_ssr &= ~(SSR_TDRE | SSR_TEND);
	m_ssr = (m_ssr & (~m_ssr_read | data | SSR_TDRE | SSR_TEND | SSR_MPB) & ~SSR_MPBT) | (data & SSR_MPBT);
	m_ssr_read &= m_ssr;

	if(!(m_ssr & SSR_TDRE))
		tx_start();
}

// ACRSynth: the transmitter is not connected (MIDI OUT), a byte is sent at once
void tg_sci::tx_start()
{
	m_ssr |= SSR_TDRE;
	if(m_scr & SCR_TIE)
		m_intc->internal_interrupt(m_txi_int);
	if(m_scr & SCR_TEIE)
		m_intc->internal_interrupt(m_tei_int);
	m_ssr |= SSR_TEND;
}

void tg_sci::rx_done(u8 data)
{
	if(!(m_ssr & SSR_FER)) {
		if(m_ssr & SSR_RDRF) {
			m_ssr |= SSR_ORER;
			m_overruns++;
		} else {
			m_ssr |= SSR_RDRF;
			m_rdr = data;
		}
	}
	if(m_scr & SCR_RIE) {
		if(has_recv_error())
			m_intc->internal_interrupt(m_eri_int);
		else
			m_intc->internal_interrupt(m_rxi_int);
	}
}

/***************************************************************************
    A/D converter (h8_adc.cpp, 3337, as include/synth/xg/xgemu.h)
***************************************************************************/

void tg_adc::reset()
{
	memset(m_addr, 0, sizeof(m_addr));
	memset(m_buf, 0, sizeof(m_buf));
	m_adcsr = m_adcr = 0;
	m_start_mode = IDLE;
	m_start_channel = m_end_channel = 0;
	m_mode = IDLE;
	m_channel = 0;
	m_next_event = 0;
	mode_update();
}

void tg_adc::adcsr_w(u8 data)
{
	u8 prev = m_adcsr;
	m_adcsr = (data & 0x7f) | (m_adcsr & data & F_ADF);
	mode_update();
	if((prev & F_ADF) && !(m_adcsr & F_ADF)) {
		if(m_mode & HALTED) {
			m_mode &= ~HALTED;
			if(!(m_adcsr & F_ADST)) {
				sampling();
				conversion_wait(false);
			} else
				done();
		}
	}

	if(!(prev & F_ADST) && (m_adcsr & F_ADST))
		start_conversion();
}

void tg_adc::done()
{
	m_mode = IDLE;
	m_adcsr &= ~F_ADST;
}

u64 tg_adc::internal_update(u64 current_time)
{
	if(m_next_event && m_next_event <= current_time) {
		m_next_event = 0;
		timeout(current_time);
	}
	return m_next_event;
}

void tg_adc::notify_standby(int state)
{
	if(!state && m_next_event)
		m_next_event += m_cpu->total_cycles() - m_cpu->standby_time();
}

void tg_adc::conversion_wait(bool first, u64 current_time)
{
	if(current_time) {
		m_next_event = current_time + conversion_time(first);
	} else {
		m_next_event = m_cpu->total_cycles() + conversion_time(first);
		m_cpu->internal_update();
	}
}

void tg_adc::sampling()
{
	m_buf[0] = m_cpu->machine_adc_r(m_channel);
}

void tg_adc::start_conversion()
{
	m_mode = m_start_mode;
	m_channel = m_start_channel;
	sampling();
	conversion_wait(true);
}

void tg_adc::timeout(u64 current_time)
{
	m_addr[m_channel & 3] = m_buf[0]; // commit_value, register mask 3

	if(m_mode & ROTATE) {
		if(m_channel != m_end_channel) {
			m_channel = (m_channel + 1) & 7;
			sampling();
			conversion_wait(false, current_time);
			return;
		}
		m_channel = m_start_channel;
	}

	m_adcsr |= F_ADF;
	if(m_adcsr & F_ADIE)
		m_intc->internal_interrupt(m_intc_vector);

	if(m_mode & REPEAT) {
		// suspend_on_interrupt is false for the 3337
		m_channel = m_start_channel;
		sampling();
		conversion_wait(false, current_time);
		return;
	}

	done();
}

int tg_adc::conversion_time(bool first)
{
	int tm;
	if(first)
		tm = m_adcsr & 0x08 ? 134 : 266;
	else
		tm = m_adcsr & 0x08 ? 128 : 256;
	return tm;
}

void tg_adc::mode_update()
{
	// ACRSynth: the external trigger (adcr bit 7) is not connected
	if(m_adcsr & 0x10) {
		m_start_mode = ACTIVE | REPEAT | ROTATE;
		m_start_channel = m_adcsr & 4;
		m_end_channel = m_adcsr & 7;
	} else {
		m_start_mode = ACTIVE;
		m_start_channel = m_end_channel = m_adcsr & 7;
	}
}

/***************************************************************************
    serial EEPROM 93C46 16 bit (eepromser.cpp, eeprom.cpp)
***************************************************************************/

// eeprom_base_device operation times in CPU cycles (10 MHz)
static constexpr u64 EEPROM_WRITE_TIME = 17500;       // 1750 us
static constexpr u64 EEPROM_WRITE_ALL_TIME = 80000;   // 8000 us
static constexpr u64 EEPROM_ERASE_TIME = 10000;       // 1000 us
static constexpr u64 EEPROM_ERASE_ALL_TIME = 80000;   // 8000 us

void tg_eeprom::reset()
{
	// nvram_default(): blank
	for (auto &d : m_data)
		d = 0xffff;
	m_completion_time = 0;
	m_state = STATE_IN_RESET;
	m_cs_state = m_clk_state = m_di_state = 0;
	m_last_cs_rising_edge_time = 0;
	m_locked = true;
	m_bits_accum = 0;
	m_command_address_accum = 0;
	m_command = COMMAND_INVALID;
	m_address = 0;
	m_shift_register = 0;
	m_writes = 0;
}

bool tg_eeprom::ready() const
{
	return m_cpu->total_cycles() >= m_completion_time;
}

void tg_eeprom::write(u32 address, u16 data, u64 time)
{
	m_data[address] = data;
	m_completion_time = m_cpu->total_cycles() + time;
	m_writes++;
}

void tg_eeprom::cs_write(int state)
{
	state &= 1;
	if (state == m_cs_state)
		return;

	m_cs_state = state;

	if (state)
		m_last_cs_rising_edge_time = m_cpu->total_cycles();
	handle_event(m_cs_state ? EVENT_CS_RISING_EDGE : EVENT_CS_FALLING_EDGE);
}

void tg_eeprom::clk_write(int state)
{
	state &= 1;
	if (state == m_clk_state)
		return;

	m_clk_state = state;
	handle_event(m_clk_state ? EVENT_CLK_RISING_EDGE : EVENT_CLK_FALLING_EDGE);
}

// eeprom_serial_93cxx_device::do_read()
int tg_eeprom::do_read() const
{
	if (m_state == STATE_WAIT_FOR_START_BIT)
		return ready() ? 1 : 0;
	if (m_state == STATE_READING_DATA)
		return (m_shift_register & 0x80000000) != 0 ? 1 : 0;
	return 1;   // m_do_tristate = ASSERT_LINE
}

void tg_eeprom::handle_event(event_t event)
{
	switch (m_state)
	{
		case STATE_IN_RESET:
			if (event == EVENT_CS_RISING_EDGE)
				m_state = STATE_WAIT_FOR_START_BIT;
			break;

		case STATE_WAIT_FOR_START_BIT:
			if (event == EVENT_CLK_RISING_EDGE && m_di_state && ready() && m_cpu->total_cycles() > m_last_cs_rising_edge_time)
			{
				m_command_address_accum = m_bits_accum = 0;
				m_state = STATE_WAIT_FOR_COMMAND;
			}
			else if (event == EVENT_CS_FALLING_EDGE)
				m_state = STATE_IN_RESET;
			break;

		case STATE_WAIT_FOR_COMMAND:
			if (event == EVENT_CLK_RISING_EDGE)
			{
				m_command_address_accum = (m_command_address_accum << 1) | m_di_state;
				if (++m_bits_accum == 2 + m_address_bits)
					execute_command();
			}
			else if (event == EVENT_CS_FALLING_EDGE)
				m_state = STATE_IN_RESET;
			break;

		case STATE_READING_DATA:
			// streaming disabled, output on the rising clock
			if (event == EVENT_CLK_RISING_EDGE)
			{
				int bit_index = m_bits_accum++;

				if (bit_index % m_data_bits == 0 && bit_index == 0)
					m_shift_register = u32(m_data[(m_address + m_bits_accum / m_data_bits) & ((1 << m_address_bits) - 1)]) << (32 - m_data_bits);
				else
					m_shift_register = (m_shift_register << 1) | 1;
			}
			else if (event == EVENT_CS_FALLING_EDGE)
				m_state = STATE_IN_RESET;
			break;

		case STATE_WAIT_FOR_DATA:
			if (event == EVENT_CLK_RISING_EDGE)
			{
				m_shift_register = (m_shift_register << 1) | m_di_state;
				if (++m_bits_accum == m_data_bits)
					execute_write_command();
			}
			else if (event == EVENT_CS_FALLING_EDGE)
				m_state = STATE_IN_RESET;
			break;

		case STATE_WAIT_FOR_COMPLETION:
			if (event == EVENT_CS_FALLING_EDGE)
				m_state = STATE_IN_RESET;
			break;
	}
}

void tg_eeprom::execute_command()
{
	parse_command_and_address();
	m_bits_accum = 0;

	switch (m_command)
	{
		case COMMAND_READ:
			m_shift_register = 0;
			m_state = STATE_READING_DATA;
			break;

		case COMMAND_WRITE:
		case COMMAND_WRITEALL:
			m_shift_register = 0;
			m_state = STATE_WAIT_FOR_DATA;
			break;

		case COMMAND_ERASE:
			if (m_locked)
			{
				m_state = STATE_IN_RESET;
				break;
			}
			write(m_address, 0xffff, EEPROM_ERASE_TIME);
			m_state = STATE_WAIT_FOR_COMPLETION;
			break;

		case COMMAND_LOCK:
			m_locked = true;
			m_state = STATE_IN_RESET;
			break;

		case COMMAND_UNLOCK:
			m_locked = false;
			m_state = STATE_IN_RESET;
			break;

		case COMMAND_ERASEALL:
			if (m_locked)
			{
				m_state = STATE_IN_RESET;
				break;
			}
			for (u32 a = 0; a < (1 << m_address_bits); a++)
				m_data[a] = 0xffff;
			write(0, 0xffff, EEPROM_ERASE_ALL_TIME);
			m_state = STATE_WAIT_FOR_COMPLETION;
			break;

		default:
			m_state = STATE_IN_RESET;
			break;
	}
}

void tg_eeprom::execute_write_command()
{
	switch (m_command)
	{
		case COMMAND_WRITE:
			if (m_locked)
			{
				m_state = STATE_IN_RESET;
				break;
			}
			write(m_address, u16(m_shift_register), EEPROM_WRITE_TIME);
			m_state = STATE_WAIT_FOR_COMPLETION;
			break;

		case COMMAND_WRITEALL:
			if (m_locked)
			{
				m_state = STATE_IN_RESET;
				break;
			}
			// write_all() assumes a previous erase
			for (u32 a = 0; a < (1 << m_address_bits); a++)
				m_data[a] &= u16(m_shift_register);
			write(0, m_data[0], EEPROM_WRITE_ALL_TIME);
			m_state = STATE_WAIT_FOR_COMPLETION;
			break;

		default:
			m_state = STATE_IN_RESET;
			break;
	}
}

void tg_eeprom::parse_command_and_address()
{
	m_command = COMMAND_INVALID;
	m_address = m_command_address_accum & ((1 << m_address_bits) - 1);

	switch (m_command_address_accum >> m_address_bits)
	{
		case 0:
			switch (m_address >> (m_address_bits - 2))
			{
				case 0: m_command = COMMAND_LOCK;       break;
				case 1: m_command = COMMAND_WRITEALL;   break;
				case 2: m_command = COMMAND_ERASEALL;   break;
				case 3: m_command = COMMAND_UNLOCK;     break;
			}
			m_address = 0;
			break;
		case 1: m_command = COMMAND_WRITE;  break;
		case 2: m_command = COMMAND_READ;   break;
		case 3: m_command = COMMAND_ERASE;  break;
	}
}

/***************************************************************************
    H8/520 with the TG100 map
***************************************************************************/

tg100_device::tg100_device(const u8 *fw, const u8 *wave) :
	h8500_device(4),   // mode bits 0,1 high, 2 low: maximum mode with internal ROM
	m_fw(fw),
	m_intc(this),
	m_adc(this, &m_intc, 60),
	m_frt1(this, &m_intc, 40),
	m_frt2(this, &m_intc, 44),
	m_tmr(this, &m_intc, 48, 49, 50),
	m_sci0(this, &m_intc, 52, 53, 54, 55),
	m_sci1(this, &m_intc, 56, 57, 58, 59),
	m_eeprom(this)
{
	// MIDI byte time: 320 us
	const u64 byte_cycles = u64(CLOCK) * 320 / 1000000;
	m_sci0.set_byte_cycles(byte_cycles);
	m_sci1.set_byte_cycles(byte_cycles);

	m_gew.set_rom(wave, WAVE_SIZE - 1);
	m_gew.start(9400000);
	m_gew.set_dsp_cd([](void *ctx, u8 data) { static_cast<ym3413_device *>(ctx)->cd_w(data); }, &m_ldsp);

	reset();
}

void tg100_device::reset()
{
	h8500_device::reset();

	m_unmapped = 0;
	m_unmapped_adr = 0;
	m_send_peak = m_dsp_peak = 0;

	memset(m_ram, 0, sizeof(m_ram));
	memset(m_iram, 0, sizeof(m_iram));

	// h8_port_device (default ddr 0xff, mask) of the H8/520
	for(int i = 0; i != PORT_COUNT; i++) {
		m_port_ddr[i] = 0xff;
		m_port_dr[i] = 0;
		m_port_mask[i] = i == 6 ? 0xf0 : 0x00;
		m_port_last[i] = 0xffff;   // m_last_output = -1
	}

	memset(m_lcd_ddram, ' ', sizeof(m_lcd_ddram));
	m_lcd_ac = 0;
	m_lcd_cg = false;
	memset(m_lcd_text, ' ', 16);
	m_lcd_text[16] = 0;

	m_intc.reset();
	m_adc.reset();
	m_frt1.reset();
	m_frt2.reset();
	m_tmr.reset();
	m_sci0.reset();
	m_sci1.reset();
	m_eeprom.reset();
	m_gew.reset();
	m_ldsp.reset();

	// machine_reset(): IRQ0 is level triggered and tied high. The firmware
	// uses it as a sort of software interrupt by toggling it on in the
	// interrupt controller whenever it needs that particular task to run.
	m_intc.set_input(0, true);

	m_snd_count = 0;
	m_snd_samples = 0;
}

void tg100_device::run_until(u64 target_cycle)
{
	while(total_cycles() < target_cycle) {
		u64 chunk = target_cycle - total_cycles();
		if(chunk > 0x100000)
			chunk = 0x100000;
		m_slice = m_icount = int(chunk);
		if(m_suspended || m_illegal) {
			// ACRSynth: stopped CPU, only the peripherals' events run
			m_icount = 0;
			internal_update(total_cycles());
		} else
			execute_run();
		m_total_base += u64(m_slice);
		m_slice = 0;
		m_icount = 0;
	}
	sound_update();
}

void tg100_device::sound_update()
{
	const u64 target = total_cycles() * SND_NUM / SND_DEN;
	while(m_snd_samples < target) {
		u64 n = target - m_snd_samples;
		if(m_snd_count < MAX_SAMPLES) {
			if(n > MAX_SAMPLES - m_snd_count)
				n = MAX_SAMPLES - m_snd_count;
			sound_generate(m_snd_buf + 2 * m_snd_count, unsigned(n));
			m_snd_count += unsigned(n);
		} else {
			// ACRSynth: buffer full (host asked for too much), drop the overflow
			s32 scratch[2 * 256];
			if(n > 256)
				n = 256;
			sound_generate(scratch, unsigned(n));
		}
		m_snd_samples += n;
	}
}

// ACRSynth: speaker = GEW8 left/right + LDSP left/right; LDSP input 0 =
// GEW8 effect send (route 2), input 1 is not connected
void tg100_device::sound_generate(s32 *out, unsigned n)
{
	s32 gew[3 * 256];
	while(n) {
		const unsigned k = n > 256 ? 256 : n;
		m_gew.generate(gew, k);
		for(unsigned i = 0; i != k; i++) {
			s32 dl, dr;
			m_ldsp.frame(gew[3 * i + 2], 0, dl, dr);
			const s32 send = gew[3 * i + 2] < 0 ? -gew[3 * i + 2] : gew[3 * i + 2];
			const s32 dsp = dl < 0 ? -dl : dl;
			if(send > m_send_peak)
				m_send_peak = send;
			if(dsp > m_dsp_peak)
				m_dsp_peak = dsp;
			out[2 * i] = gew[3 * i] + dl;
			out[2 * i + 1] = gew[3 * i + 1] + dr;
		}
		out += 2 * k;
		n -= k;
	}
}

/* program space (tg100_map + h8520_device::internal_map) */

u8 tg100_device::program_read8(u32 adr)
{
	adr &= 0xfffff;
	if(adr < 0x10000) {
		if(adr < 0x8000)
			return m_fw[adr];
		if(adr >= 0xfd80) {
			if(adr < 0xff80)
				return m_iram[adr - 0xfd80];
			return io_read8(adr);
		}
		if((adr & 0xfff0) == 0x9000)
			return m_gew.read();
		if(adr == 0xa000)
			return 0xff;   // BUTTONS, active low, none pressed
		if((adr & 0xfffe) == 0xf000)
			return lcd_read(adr & 1);
	} else if(adr >= 0x80000 && adr < 0xa0000)
		return m_fw[adr - 0x80000];
	else if(adr >= 0xc0000 && adr < 0xc8000)
		return m_ram[adr - 0xc0000];
	m_unmapped++;
	m_unmapped_adr = adr;
	return 0;
}

void tg100_device::program_write8(u32 adr, u8 data)
{
	adr &= 0xfffff;
	if(adr < 0x10000) {
		if(adr < 0x8000)
			return;   // ROM
		if(adr >= 0xfd80) {
			if(adr < 0xff80)
				m_iram[adr - 0xfd80] = data;
			else
				io_write8(adr, data);
			return;
		}
		if((adr & 0xfff0) == 0x9000) {
			sound_update();
			m_gew.write(adr & 0xf, data);
			return;
		}
		if((adr & 0xfffe) == 0xe000) {
			lcd_write(adr & 1, data);
			return;
		}
	} else if(adr >= 0x80000 && adr < 0xa0000)
		return;   // ROM
	else if(adr >= 0xc0000 && adr < 0xc8000) {
		m_ram[adr - 0xc0000] = data;
		return;
	}
	m_unmapped++;
	m_unmapped_adr = adr;
}

u16 tg100_device::program_read16(u32 adr)
{
	// 8-bit bus: two byte accesses, big endian
	return u16((program_read8(adr) << 8) | program_read8(adr + 1));
}

void tg100_device::program_write16(u32 adr, u16 data)
{
	program_write8(adr, u8(data >> 8));
	program_write8(adr + 1, u8(data));
}

/* on-chip registers (h8520_device::internal_map) */

u8 tg100_device::io_read8(u32 adr)
{
	switch(adr & 0xffff) {
	case 0xff80: case 0xff81: case 0xff84: case 0xff85:
	case 0xff88: case 0xff89: case 0xff8c:
		return 0xff;   // DDR (h8_port_device::ff_r)
	case 0xff82: return port_r(0);
	case 0xff83: return port_r(1);
	case 0xff86: return port_r(2);
	case 0xff87: return port_r(3);
	case 0xff8a: return port_r(4);
	case 0xff8b: return port_r(5);
	case 0xff8e: return port_r(6);

	case 0xff90: return m_frt1.tcr_r();
	case 0xff91: return m_frt1.tsr_r();
	case 0xff92: case 0xff93: return m_frt1.frc8_r(adr & 1);
	case 0xff94: case 0xff95: return m_frt1.ocra8_r(adr & 1);
	case 0xff96: case 0xff97: return m_frt1.ocrb8_r(adr & 1);
	case 0xff98: case 0xff99: return m_frt1.icr8_r(adr & 1);
	case 0xffa0: return m_frt2.tcr_r();
	case 0xffa1: return m_frt2.tsr_r();
	case 0xffa2: case 0xffa3: return m_frt2.frc8_r(adr & 1);
	case 0xffa4: case 0xffa5: return m_frt2.ocra8_r(adr & 1);
	case 0xffa6: case 0xffa7: return m_frt2.ocrb8_r(adr & 1);
	case 0xffa8: case 0xffa9: return m_frt2.icr8_r(adr & 1);

	case 0xffc0: return m_sci1.smr_r();
	case 0xffc1: return m_sci1.brr_r();
	case 0xffc2: return m_sci1.scr_r();
	case 0xffc3: return m_sci1.tdr_r();
	case 0xffc4: return m_sci1.ssr_r();
	case 0xffc5: return m_sci1.rdr_r();

	case 0xffd0: return m_tmr.tcr_r();
	case 0xffd1: return m_tmr.tcsr_r();
	case 0xffd2: case 0xffd3: return m_tmr.tcor_r(adr & 1);
	case 0xffd4: return m_tmr.tcnt_r();

	case 0xffd8: return m_sci0.smr_r();
	case 0xffd9: return m_sci0.brr_r();
	case 0xffda: return m_sci0.scr_r();
	case 0xffdb: return m_sci0.tdr_r();
	case 0xffdc: return m_sci0.ssr_r();
	case 0xffdd: return m_sci0.rdr_r();

	case 0xffe0: case 0xffe1: case 0xffe2: case 0xffe3:
	case 0xffe4: case 0xffe5: case 0xffe6: case 0xffe7:
		return m_adc.addr8_r(adr & 7);
	case 0xffe8: return m_adc.adcsr_r();
	case 0xffe9: return m_adc.adcr_r();

	case 0xfff0: case 0xfff1: case 0xfff2: case 0xfff3:
		return m_intc.ipr_r(adr & 3);
	case 0xfff4: case 0xfff5: case 0xfff6: case 0xfff7:
		return m_intc.dte_r(adr & 3);
	case 0xfffc: return m_intc.nmicr_r();
	case 0xfffd: return m_intc.irqcr_r();
	}
	m_unmapped++;
	m_unmapped_adr = adr;
	return 0;
}

void tg100_device::io_write8(u32 adr, u8 data)
{
	switch(adr & 0xffff) {
	case 0xff80: port_ddr_w(0, data); return;
	case 0xff81: port_ddr_w(1, data); return;
	case 0xff82: port_dr_w(0, data); return;
	case 0xff83: port_dr_w(1, data); return;
	case 0xff84: port_ddr_w(2, data); return;
	case 0xff85: port_ddr_w(3, data); return;
	case 0xff86: port_dr_w(2, data); return;
	case 0xff87: port_dr_w(3, data); return;
	case 0xff88: port_ddr_w(4, data); return;
	case 0xff89: port_ddr_w(5, data); return;
	case 0xff8a: port_dr_w(4, data); return;
	case 0xff8b: port_dr_w(5, data); return;
	case 0xff8c: port_ddr_w(6, data); return;
	case 0xff8e: port_dr_w(6, data); return;

	case 0xff90: m_frt1.tcr_w(data); return;
	case 0xff91: m_frt1.tsr_w(data); return;
	case 0xff92: case 0xff93: m_frt1.frc8_w(adr & 1, data); return;
	case 0xff94: case 0xff95: m_frt1.ocra8_w(adr & 1, data); return;
	case 0xff96: case 0xff97: m_frt1.ocrb8_w(adr & 1, data); return;
	case 0xffa0: m_frt2.tcr_w(data); return;
	case 0xffa1: m_frt2.tsr_w(data); return;
	case 0xffa2: case 0xffa3: m_frt2.frc8_w(adr & 1, data); return;
	case 0xffa4: case 0xffa5: m_frt2.ocra8_w(adr & 1, data); return;
	case 0xffa6: case 0xffa7: m_frt2.ocrb8_w(adr & 1, data); return;
	case 0xff98: case 0xff99: case 0xffa8: case 0xffa9:
		return;   // ICR is read only

	case 0xffc0: m_sci1.smr_w(data); return;
	case 0xffc1: m_sci1.brr_w(data); return;
	case 0xffc2: m_sci1.scr_w(data); return;
	case 0xffc3: m_sci1.tdr_w(data); return;
	case 0xffc4: m_sci1.ssr_w(data); return;
	case 0xffc5: return;

	case 0xffd0: m_tmr.tcr_w(data); return;
	case 0xffd1: m_tmr.tcsr_w(data); return;
	case 0xffd2: case 0xffd3: m_tmr.tcor_w(adr & 1, data); return;
	case 0xffd4: m_tmr.tcnt_w(data); return;

	case 0xffd8: m_sci0.smr_w(data); return;
	case 0xffd9: m_sci0.brr_w(data); return;
	case 0xffda: m_sci0.scr_w(data); return;
	case 0xffdb: m_sci0.tdr_w(data); return;
	case 0xffdc: m_sci0.ssr_w(data); return;
	case 0xffdd: return;

	case 0xffe8: m_adc.adcsr_w(data); return;
	case 0xffe9: m_adc.adcr_w(data); return;

	case 0xfff0: case 0xfff1: case 0xfff2: case 0xfff3:
		m_intc.ipr_w(adr & 3, data); return;
	case 0xfff4: case 0xfff5: case 0xfff6: case 0xfff7:
		m_intc.dte_w(adr & 3, data); return;
	case 0xfffc: m_intc.nmicr_w(data); return;
	case 0xfffd: m_intc.irqcr_w(data); return;
	}
	m_unmapped++;
	m_unmapped_adr = adr;
}

/* I/O ports (h8_port.cpp) */

u8 tg100_device::port_r(int port)
{
	const u8 mask = m_port_mask[port], ddr = m_port_ddr[port];
	u8 res = mask | (m_port_dr[port] & ddr);
	if((ddr & ~mask) != u8(~mask))
		res |= machine_port_r(port) & ~ddr;
	return res;
}

void tg100_device::port_dr_w(int port, u8 data)
{
	m_port_dr[port] = data;
	port_output(port);
}

void tg100_device::port_ddr_w(int port, u8 data)
{
	m_port_ddr[port] = data;
	port_output(port);
}

void tg100_device::port_output(int port)
{
	const u8 mask = m_port_mask[port];
	const u8 data = (m_port_dr[port] | ~m_port_ddr[port]) & ~mask;
	const u8 ddr = m_port_ddr[port] & ~mask;
	const u16 res = u16(ddr << 8 | data);
	if(res != m_port_last[port]) {
		m_port_last[port] = res;
		machine_port_w(port, data);
	}
}

/* machine (tg100_state) */

u8 tg100_device::machine_port_r(int port)
{
	if(port == 4)   // port 5: EEPROM DO
		return m_eeprom.do_read() ? 0x01 : 0x00;
	return 0xff;    // h8500_device::port_default_r
}

void tg100_device::machine_port_w(int port, u8 data)
{
	if(port == 4) {   // port 5: EEPROM CS, CLK, DI
		m_eeprom.cs_write(BIT(data, 3));
		m_eeprom.clk_write(BIT(data, 2));
		m_eeprom.di_write(BIT(data, 1));
	}
}

u16 tg100_device::machine_adc_r(int)
{
	// AN0 is not connected; AN1 = HOST SELECT switch, 0 V = MIDI
	return 0;
}

// ACRSynth: HD44780 stub, never busy, keeps the DDRAM text. The 1 x 16
// character module is wired to the HD44780 as 2 x 8 (lines at DDRAM 0x00
// and 0x40).
void tg100_device::lcd_write(bool rs, u8 data)
{
	if(!rs) {
		if(data & 0x80) {
			m_lcd_ac = data & 0x7f;
			m_lcd_cg = false;
		} else if(data & 0x40) {
			m_lcd_ac = data & 0x3f;
			m_lcd_cg = true;
		} else if(data == 0x01) {
			memset(m_lcd_ddram, ' ', sizeof(m_lcd_ddram));
			m_lcd_ac = 0;
			m_lcd_cg = false;
		} else if((data & 0xfe) == 0x02) {
			m_lcd_ac = 0;
			m_lcd_cg = false;
		}
	} else {
		if(m_lcd_cg)
			m_lcd_ac = (m_lcd_ac + 1) & 0x3f;
		else {
			m_lcd_ddram[m_lcd_ac & 0x7f] = data;
			m_lcd_ac = (m_lcd_ac + 1) & 0x7f;
		}
	}

	for(int i = 0; i != 8; i++) {
		const u8 c0 = m_lcd_ddram[i], c1 = m_lcd_ddram[0x40 + i];
		m_lcd_text[i] = c0 >= 0x20 && c0 < 0x7f ? char(c0) : ' ';
		m_lcd_text[8 + i] = c1 >= 0x20 && c1 < 0x7f ? char(c1) : ' ';
	}
}

u8 tg100_device::lcd_read(bool rs)
{
	if(!rs)
		return m_lcd_ac & 0x7f;   // busy flag never set
	const u8 v = m_lcd_cg ? 0 : m_lcd_ddram[m_lcd_ac & 0x7f];
	m_lcd_ac = (m_lcd_ac + 1) & 0x7f;
	return v;
}

/* CPU interface (h8520.cpp) */

void tg100_device::interrupt_taken()
{
	m_intc.interrupt_taken(m_taken_irq_vector);
}

void tg100_device::update_irq_filter()
{
	m_intc.set_filter((m_sr & (SR_I2 | SR_I1 | SR_I0)) >> 8);
}

void tg100_device::irq_setup()
{
	m_sr &= ~(SR_T | SR_I2 | SR_I1 | SR_I0);
	m_sr |= (m_taken_irq_level < 7 ? m_taken_irq_level : 7) << 8;
}

void tg100_device::internal_update(u64 current_time)
{
	u64 event_time = 0;

	add_event(event_time, m_adc.internal_update(current_time));
	add_event(event_time, m_frt1.internal_update(current_time));
	add_event(event_time, m_frt2.internal_update(current_time));
	add_event(event_time, m_tmr.internal_update(current_time));
	add_event(event_time, m_sci0.internal_update(current_time));
	add_event(event_time, m_sci1.internal_update(current_time));

	recompute_bcount(event_time);
}

void tg100_device::notify_standby(int state)
{
	m_adc.notify_standby(state);
	m_frt1.notify_standby(state);
	m_frt2.notify_standby(state);
	m_tmr.notify_standby(state);
	m_sci0.notify_standby(state);
	m_sci1.notify_standby(state);
}

} // namespace TG100Emu
