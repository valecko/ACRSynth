// license:BSD-3-Clause
// copyright-holders:R. Belmont, AJR, Olivier Galibert
/***************************************************************************

    On-chip peripherals of the Hitachi H8/500 family, shared by the engines
    TG100 (H8/520) and SC-88 (H8/510)

    ACRSynth: standalone port of MAME src/devices/cpu/h8500/h8500_intc.cpp,
    h8500_frt.cpp + h8/h8_timer16.cpp (channel), h8/h8_timer8.cpp,
    h8/h8_sci.cpp (registers), h8/h8_adc.cpp (3337) and h8/h8_watchdog.cpp
    (mamedev/mame commit 148ff819fe7d, see
    include/synth/h8500/h8500periph.h). The register handlers keep the MAME
    logic.

***************************************************************************/

#include "synth/h8500/h8500periph.h"

#include <string.h>

namespace H8500Emu {

/***************************************************************************
    interrupt controller (h8500_intc.cpp)
***************************************************************************/

// External IRQ vectors and vector to IPR mapping (h8500_intc.cpp). Even
// slots are bits 6-4 of an IPR, odd slots are bits 2-0, and -1 means no
// programmable priority.
const int h8510_intc_irq_vectors[4] = { 32, 36, 37, 38 };
const int h8520_intc_irq_vectors[8] = { 32, 33, 34, 35, 36, 37, 38, 39 };

const int h8510_intc_vector_to_slot[80] =
{
	-1, -1, -1, -1, -1, -1, -1, -1, // 0-7: reset, CPU exceptions
	-1, -1, -1, -1, -1, -1, -1, -1, // 8-15: NMI at 11 (fixed level 8)
	-1, -1, -1, -1, -1, -1, -1, -1, // 16-31: TRAPA
	-1, -1, -1, -1, -1, -1, -1, -1,
	 0,  0, -1, -1,  1,  1,  1, -1, // IRQ0, WDT, (reserved x2), IRQ1-IRQ3
	 2,  2,  2,  2,  3,  3,  3,  3, // FRT1 ICI/OCIA/OCIB/FOVI, FRT2 same
	 4,  4,  4, -1,  5,  5,  5, -1, // 8-bit timer CMIA/CMIB/OVI, SCI1 ERI/RXI/TXI
	 6,  6,  6, -1,  7, -1, -1, -1, // SCI2 ERI/RXI/TXI, A/D ADI
	-1, -1, -1, -1, -1, -1, -1, -1, // 64-79: unused
	-1, -1, -1, -1, -1, -1, -1, -1
};

const int h8520_intc_vector_to_slot[80] =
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

void h8500_intc::reset()
{
	memset(m_pending_irqs, 0, sizeof(m_pending_irqs));
	memset(m_ipr, 0, sizeof(m_ipr));
	memset(m_dte, 0, sizeof(m_dte));
	m_nmicr = 0x00;
	m_irqcr = 0x00;
	m_irq_req = 0;
	m_ipr_filter = 7;
}

void h8500_intc::internal_interrupt(int vector)
{
	m_pending_irqs[vector >> 5] |= 1U << (vector & 31);
	update_irq_state();
}

void h8500_intc::clear_interrupt(int vector)
{
	m_pending_irqs[vector >> 5] &= ~(1U << (vector & 31));
	update_irq_state();
}

int h8500_intc::interrupt_taken(int vector)
{
	// ACRSynth: the DTC is not emulated (MAME only logs a vector that should use it)
	if (vector == NMI_VECTOR)
	{
		m_pending_irqs[vector >> 5] &= ~(1U << (vector & 31));
		update_irq_state();
		return -1;
	}

	for (int i = 0; i < m_irq_pin_count; i++)
	{
		if (vector == m_irq_vectors[i])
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

void h8500_intc::set_irq_request(int pin, bool state)
{
	if (state == bool(BIT(m_irq_req, pin)))
	{
		return;
	}

	const int vect = m_irq_vectors[pin];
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

// ACRSynth: only the IRQ pins, NMI is not connected on the TG100 and the SC-88
void h8500_intc::set_input(int inputnum, bool state)
{
	if (inputnum >= 0 && inputnum < m_irq_pin_count)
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

void h8500_intc::set_filter(int ipr_filter)
{
	if (m_ipr_filter != ipr_filter)
	{
		m_ipr_filter = ipr_filter;
		update_irq_state();
	}
}

void h8500_intc::check_external_irqs()
{
	set_irq_request(0, BIT(m_irq_input, 0) && BIT(m_irqcr, 0));
	for (int i = 1; i < m_irq_pin_count; i++)
	{
		if (!BIT(m_irqcr, i))
		{
			set_irq_request(i, false);
		}
	}
}

void h8500_intc::update_irq_state()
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

int h8500_intc::get_priority(int vect) const
{
	if (vect == NMI_VECTOR)
	{
		return 8;
	}

	const int slot = (vect >= 0 && vect < MAX_VECTORS) ? m_vector_to_slot[vect] : -1;
	if (slot < 0)
	{
		return 0;
	}

	return (m_ipr[slot >> 1] >> (BIT(slot, 0) ? 0 : 4)) & 7;
}

void h8500_intc::ipr_w(int n, u8 data)
{
	m_ipr[n] = data & 0x77;
	update_irq_state();
}

void h8500_intc::irqcr_w(u8 data)
{
	m_irqcr = data & m_irqcr_bits;
	check_external_irqs();
	update_irq_state();
}

/***************************************************************************
    16-bit free-running timer (h8500_frt.cpp on h8_timer16.cpp)
***************************************************************************/

h8500_frt::h8500_frt(h8500_mcu *cpu, h8500_intc *intc, int irq_base) :
	m_cpu(cpu), m_intc(intc)
{
	m_interrupt[0] = irq_base + 1; // OCIA
	m_interrupt[1] = irq_base + 2; // OCIB
	m_interrupt[2] = irq_base;     // ICI
	m_interrupt[3] = -1;
	m_interrupt[4] = irq_base + 3; // FOVI
	m_interrupt[5] = -1;
}

void h8500_frt::reset()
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

void h8500_frt::tcr_w(u8 data)
{
	update_counter();
	m_tcr = data;
	tcr_update();
	recalc_event();
}

u8 h8500_frt::tsr_r()
{
	update_counter();
	return isr_to_sr();
}

void h8500_frt::tsr_w(u8 data)
{
	update_counter();
	isr_update(data);
	recalc_event();
}

u16 h8500_frt::tcnt_r()
{
	update_counter();
	return m_tcnt;
}

void h8500_frt::tcnt_w(u16 data)
{
	update_counter();
	m_tcnt = data;
	recalc_event();
}

void h8500_frt::tgr_w(offs_t offset, u16 data)
{
	update_counter();
	m_tgr[offset] = data;
	recalc_event();
}

u64 h8500_frt::internal_update(u64 current_time)
{
	while(m_event_time && current_time >= m_event_time) {
		update_counter(m_event_time);
		recalc_event(m_event_time);
	}

	return m_event_time;
}

void h8500_frt::notify_standby(int state)
{
	if(!state && m_event_time) {
		u64 delta = m_cpu->total_cycles() - m_cpu->standby_time();
		m_event_time += delta;
		m_last_clock_update += delta;
	}
}

void h8500_frt::update_counter(u64 cur_time)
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

void h8500_frt::recalc_event(u64 cur_time)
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

void h8500_frt::tcr_update()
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
void h8500_frt::isr_update(u8 val)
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

u8 h8500_frt::isr_to_sr() const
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
u8 h8500_frt::frc8_r(offs_t offset)
{
	if (!offset)
	{
		const u16 v = tcnt_r();
		m_temp = v & 0xff;
		return v >> 8;
	}
	return m_temp;
}

void h8500_frt::frc8_w(offs_t offset, u8 data)
{
	if (!offset)
		m_temp = data;
	else
		tcnt_w((u16(m_temp) << 8) | data);
}

void h8500_frt::ocra8_w(offs_t offset, u8 data)
{
	if (!offset)
		m_temp = data;
	else
		tgr_w(0, (u16(m_temp) << 8) | data);
}

void h8500_frt::ocrb8_w(offs_t offset, u8 data)
{
	if (!offset)
		m_temp = data;
	else
		tgr_w(1, (u16(m_temp) << 8) | data);
}

u8 h8500_frt::icr8_r(offs_t offset)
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
const int h8500_timer8::m_div_tab[6] = { 8, 8, 64, 64, 1024, 1024 };

void h8500_timer8::reset()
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

void h8500_timer8::tcr_w(u8 data)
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

void h8500_timer8::update_tcr()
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

void h8500_timer8::tcsr_w(u8 data)
{
	update_counter();

	const u8 mask = 0x0f;
	m_tcsr = (m_tcsr & ~mask) | (data & mask);
	m_tcsr &= data | 0x1f;

	recalc_event();
}

void h8500_timer8::tcor_w(offs_t offset, u8 data)
{
	update_counter();
	m_tcor[offset] = data;
	recalc_event();
}

u8 h8500_timer8::tcnt_r()
{
	update_counter();
	recalc_event();
	return m_tcnt;
}

void h8500_timer8::tcnt_w(u8 data)
{
	update_counter();
	m_tcnt = data;
	recalc_event();
}

u64 h8500_timer8::internal_update(u64 current_time)
{
	while(m_event_time && current_time >= m_event_time) {
		update_counter(m_event_time);
		recalc_event(m_event_time);
	}

	return m_event_time;
}

void h8500_timer8::notify_standby(int state)
{
	if(!state && m_event_time) {
		u64 delta = m_cpu->total_cycles() - m_cpu->standby_time();
		m_event_time += delta;
		m_last_clock_update += delta;
	}
}

void h8500_timer8::update_counter(u64 cur_time, u64 delta)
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

void h8500_timer8::recalc_event(u64 cur_time)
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

void h8500_sci::reset()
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

bool h8500_sci::queue_rx(u8 data)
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
u64 h8500_sci::internal_update(u64 current_time)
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

void h8500_sci::scr_w(u8 data)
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

void h8500_sci::ssr_w(u8 data)
{
	if((m_scr & SCR_TE) && (m_ssr & m_ssr_read & SSR_TDRE) && !(data & SSR_TDRE))
		m_ssr &= ~(SSR_TDRE | SSR_TEND);
	m_ssr = (m_ssr & (~m_ssr_read | data | SSR_TDRE | SSR_TEND | SSR_MPB) & ~SSR_MPBT) | (data & SSR_MPBT);
	m_ssr_read &= m_ssr;

	if(!(m_ssr & SSR_TDRE))
		tx_start();
}

// ACRSynth: the transmitter is not connected (MIDI OUT), a byte is sent at once
void h8500_sci::tx_start()
{
	m_ssr |= SSR_TDRE;
	if(m_scr & SCR_TIE)
		m_intc->internal_interrupt(m_txi_int);
	if(m_scr & SCR_TEIE)
		m_intc->internal_interrupt(m_tei_int);
	m_ssr |= SSR_TEND;
}

void h8500_sci::rx_done(u8 data)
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

void h8500_adc::reset()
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

void h8500_adc::adcsr_w(u8 data)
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

void h8500_adc::done()
{
	m_mode = IDLE;
	m_adcsr &= ~F_ADST;
}

u64 h8500_adc::internal_update(u64 current_time)
{
	if(m_next_event && m_next_event <= current_time) {
		m_next_event = 0;
		timeout(current_time);
	}
	return m_next_event;
}

void h8500_adc::notify_standby(int state)
{
	if(!state && m_next_event)
		m_next_event += m_cpu->total_cycles() - m_cpu->standby_time();
}

void h8500_adc::conversion_wait(bool first, u64 current_time)
{
	if(current_time) {
		m_next_event = current_time + conversion_time(first);
	} else {
		m_next_event = m_cpu->total_cycles() + conversion_time(first);
		m_cpu->internal_update();
	}
}

void h8500_adc::sampling()
{
	m_buf[0] = m_cpu->machine_adc_r(m_channel);
}

void h8500_adc::start_conversion()
{
	m_mode = m_start_mode;
	m_channel = m_start_channel;
	sampling();
	conversion_wait(true);
}

void h8500_adc::timeout(u64 current_time)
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

int h8500_adc::conversion_time(bool first)
{
	int tm;
	if(first)
		tm = m_adcsr & 0x08 ? 134 : 266;
	else
		tm = m_adcsr & 0x08 ? 128 : 256;
	return tm;
}

void h8500_adc::mode_update()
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
    watchdog timer (h8_watchdog.cpp, type H)
***************************************************************************/

const int h8500_watchdog::div_bh[8] = { 1, 5, 6, 7,  8,  9, 11, 12 };

void h8500_watchdog::reset()
{
	m_tcnt_cycle_base = m_cpu->total_cycles();
	m_tcnt = 0x00;
	m_tcsr = 0x00;
	m_resets = 0;
}

u64 h8500_watchdog::internal_update(u64 current_time)
{
	tcnt_update(current_time);
	if(m_tcsr & TCSR_TME) {
		int shift = div_bh[m_tcsr & TCSR_CKS];
		u64 spos = m_tcnt_cycle_base >> shift;
		return (spos + 0x100 - m_tcnt) << shift;
	} else
		return 0;
}

void h8500_watchdog::notify_standby(int state)
{
	if(state)
		tcnt_update();
	else
		m_tcnt_cycle_base = m_cpu->total_cycles();
}

void h8500_watchdog::tcnt_update(u64 cur_time)
{
	if(m_tcsr & TCSR_TME) {
		int shift = div_bh[m_tcsr & TCSR_CKS];
		if(!cur_time)
			cur_time = m_cpu->total_cycles();
		u64 spos = m_tcnt_cycle_base >> shift;
		u64 epos = cur_time >> shift;

		u64 next_tcnt = m_tcnt + (epos - spos);
		m_tcnt = u8(next_tcnt);
		m_tcnt_cycle_base = cur_time;

		if(next_tcnt >= 0x100) {
			if(m_tcsr & TCSR_WT) {
				// ACRSynth: MAME resets the CPU, here it is only counted
				m_resets++;
			} else {
				if(!(m_tcsr & TCSR_OVF)) {
					m_tcsr |= TCSR_OVF;
					m_intc->internal_interrupt(m_irq);
				}
			}
		}
	} else
		m_tcnt = 0;
}

u16 h8500_watchdog::wd_r()
{
	tcnt_update();
	const u8 tcsr_mask = 0x18;
	return u16(((m_tcsr | tcsr_mask) << 8) | m_tcnt);
}

void h8500_watchdog::wd_w(u16 data)
{
	if((data & 0xff00) == 0xa500) {
		tcnt_update();
		if(!(m_tcsr & TCSR_TME) && (data & TCSR_TME))
			m_tcnt_cycle_base = m_cpu->total_cycles();
		m_tcsr = u8((m_tcsr & data & TCSR_OVF) | (data & 0x7f));
		m_cpu->internal_update();
	}

	if((data & 0xff00) == 0x5a00) {
		if(m_tcsr & TCSR_TME) {
			m_tcnt = data & 0xff;
			m_tcnt_cycle_base = m_cpu->total_cycles();
		}
		m_cpu->internal_update();
	}
}

} // namespace H8500Emu
