// license:BSD-3-Clause
// copyright-holders:Olivier Galibert
/***************************************************************************

    Hitachi H8/3002 and H8/3003 with the memory maps of the Yamaha DB50XG,
    MU10 and MU50

    ACRSynth: standalone port of MAME src/devices/cpu/h8/h83002.cpp,
    h83003.cpp, h8_intc.cpp (H8H part), h8_timer16.cpp (H8H channels),
    h8_sci.cpp (registers), h8_adc.cpp (3337), h8_watchdog.cpp,
    h8_refresh.cpp, h8_port.cpp and the machines db50xg.cpp, ymmu10.cpp,
    ymmu50.cpp (mamedev/mame commit 148ff819fe7d, see
    include/synth/xg/xgemu.h). The register handlers keep the MAME logic;
    the address maps are decoded by hand (16-bit big endian bus, the 8-bit
    devices are accessed byte by byte).

***************************************************************************/

#include "synth/xg/xgemu.h"

#include <string.h>

namespace XGEmu {

static inline unsigned BIT(unsigned x, unsigned n) { return (x >> n) & 1; }

/***************************************************************************
    interrupt controller (h8_intc.cpp, H8H)
***************************************************************************/

const int xg_intc::vector_to_slot[64] = {
	-1, -1, -1, -1, -1, -1, -1, -1, // NMI at 7
	-1, -1, -1, -1,  0,  1,  2,  2, // IRQ 0-3
	 3,  3,  3,  3,  4,  4,  4,  4, // IRQ 4-5, (reservedx2), WOVI, CMI, (reserved), ADI
	 5,  5,  5,  5,  6,  6,  6,  6, // IMIA0, IMIB0, OVI0, (reserved), IMIA1, IMIB1, OVI1, (reserved)
	 7,  7,  7,  7,  8,  8,  8,  8, // IMIA2, IMIB2, OVI2, (reserved), CMIA0, CMIB0, CMIx1, TOVI0/1
	 9,  9,  9,  9, 10, 10, 10, 10, // CMIA2, CMIB2, CMIx3, TOVI2/3, DEND0A, DEND0B, DEND1A, DEND1B
	11, 11, 11, 11, 12, 12, 12, 12, // (reservedx4), ERI0, RXI0, TXI0, TEI0
	13, 13, 13, 13, 14, 14, 14, 14  // ERI1, RXI1, TXI1, TEI1, ERI2, RXI2, TXI2, TEI2
};

void xg_intc::reset()
{
	memset(m_irq_type, 0, sizeof(m_irq_type)); // LEVEL_LOW
	memset(m_pending_irqs, 0, sizeof(m_pending_irqs));
	m_irq_input = 0;
	m_iscr = 0x0000;
	m_ier = m_isr = 0x00;
	m_icr_filter = 0;
	m_ipr_filter = 0;
	check_level_irqs(false);
	m_icr = 0x000000;
}

int xg_intc::interrupt_taken(int vector)
{
	m_pending_irqs[vector >> 5] &= ~(1 << (vector & 31));
	if(vector >= m_irq_vector_base && vector < m_irq_vector_base + m_irq_vector_count) {
		int irq = vector - m_irq_vector_base;
		u8 mask = 1 << irq;
		if(m_irq_type[irq] != LEVEL_LOW || !(m_irq_input & mask))
			m_isr &= ~mask;
		update_irq_state();
		return irq;
	}
	update_irq_state();
	return 8;
}

void xg_intc::internal_interrupt(int vector)
{
	// ACRSynth: no DMA, trigger_dma() never eats the interrupt
	m_pending_irqs[vector >> 5] |= 1 << (vector & 31);
	update_irq_state();
}

void xg_intc::clear_interrupt(int vector)
{
	m_pending_irqs[vector >> 5] &= ~(1 << (vector & 31));
	update_irq_state();
}

// ACRSynth: external IRQ inputs only (the NMI is not connected)
void xg_intc::set_input(int inputnum, bool state)
{
	bool set = false;
	u8 mask = 1 << inputnum;
	u8 cur = m_irq_input & mask;
	switch(m_irq_type[inputnum]) {
	case LEVEL_LOW: set = state; break; // has_isr: the level is latched
	case EDGE_FALL: set = state && !cur; break;
	case EDGE_RISE: set = !state && cur; break;
	case EDGE_DUAL: set = state != bool(cur); break;
	}
	if(state)
		m_irq_input |= mask;
	else
		m_irq_input &= ~mask;

	if(set) {
		m_isr |= mask;
		update_irq_state();
	}
}

void xg_intc::set_filter(int icr_filter, int ipr_filter)
{
	m_icr_filter = icr_filter;
	m_ipr_filter = ipr_filter;
	update_irq_state();
}

void xg_intc::ier_w(u8 data)
{
	m_ier = data;
	update_irq_state();
}

void xg_intc::check_level_irqs(bool update)
{
	bool set = false;
	for(int i = 0; i < m_irq_vector_count; i++) {
		u8 mask = 1 << i;
		if(m_irq_type[i] == LEVEL_LOW && (m_irq_input & mask) && !(m_isr & mask)) {
			m_isr |= mask;
			set = true;
		}
	}
	if(set && update)
		update_irq_state();
}

void xg_intc::iscr_w(u8 data)
{
	m_iscr = data;
	update_irq_types();
}

void xg_intc::update_irq_types()
{
	for(int i = 0; i < m_irq_vector_count; i++)
		m_irq_type[i] = ((m_iscr >> i) & 1) ? EDGE_FALL : LEVEL_LOW; // has_isr: isr kept
	check_level_irqs(true);
}

void xg_intc::isr_w(u8 data)
{
	m_isr &= data; // edge/level
	check_level_irqs(false);
	update_irq_state();
}

void xg_intc::icr_w(offs_t offset, u8 data)
{
	m_icr = (m_icr & (0xff << (8*offset))) | (data << (8*offset));
}

void xg_intc::update_irq_state()
{
	const u32 mask = (1 << m_irq_vector_count) - 1;

	m_pending_irqs[0] &= ~(mask << m_irq_vector_base);
	m_pending_irqs[0] |= (m_isr & m_ier & mask) << m_irq_vector_base;

	int cur_vector = 0;
	int cur_level = -1;

	for(int i = 0; i < MAX_VECTORS/32; i++) {
		u32 pending = m_pending_irqs[i];
		if(pending)
			for(int j = 0; j < 32; j++)
				if(pending & (1 << j)) {
					int vect = i*32+j;
					int icr_pri, ipr_pri;
					get_priority(vect, icr_pri, ipr_pri);
					if(icr_pri >= m_icr_filter && ipr_pri > m_ipr_filter) {
						int level = m_ipr_filter == -1 ? icr_pri : ipr_pri;
						if(level > cur_level) {
							cur_vector = vect;
							cur_level = level;
						}
					}
				}
	}
	m_cpu->set_irq(cur_vector, cur_level, cur_vector == m_irq_vector_nmi);
}

void xg_intc::get_priority(int vect, int &icr_pri, int &ipr_pri) const
{
	ipr_pri = 0;

	if(vect == 7) {
		icr_pri = 2;
		return;
	}
	int slot = vect < 64 ? vector_to_slot[vect] : -1;
	if(slot == -1) {
		icr_pri = 0;
		return;
	}

	icr_pri = (m_icr >> (slot ^ 7)) & 1;
}

/***************************************************************************
    16-bit timer channel (h8_timer16.cpp, H8H)
***************************************************************************/

xg_timer16_channel::xg_timer16_channel(xg_device *cpu, xg_intc *intc, int irq_base) :
	m_cpu(cpu), m_intc(intc), m_channel_active(false)
{
	m_interrupt[0] = irq_base++;
	m_interrupt[1] = irq_base++;
	m_interrupt[2] = -1;
	m_interrupt[3] = -1;
	m_interrupt[4] = irq_base;
	m_interrupt[5] = -1;
}

void xg_timer16_channel::reset()
{
	// Don't touch channel_active here, top level device handles it.
	m_tcr = 0;
	m_tcnt = 0;
	memset(m_tgr, 0xff, sizeof(m_tgr));
	m_tgr_clearing = TGR_CLEAR_NONE;
	m_clock_type = DIV_1;
	m_clock_divider = 0;
	m_counter_cycle = 0x10000;
	m_phase = 0;
	m_tier = 0;
	m_ier = 0;
	m_isr = 0;
	m_last_clock_update = 0;
	m_event_time = 0;
}

void xg_timer16_channel::tcr_w(u8 data)
{
	update_counter();
	m_tcr = data;
	tcr_update();
	recalc_event();
}

void xg_timer16_channel::set_enable(bool enable)
{
	update_counter();
	m_channel_active = enable;
	recalc_event();
}

void xg_timer16_channel::tier_w(u8 data)
{
	update_counter();
	m_tier = data;
	tier_update();
	recalc_event();
}

u8 xg_timer16_channel::tsr_r()
{
	update_counter();
	return isr_to_sr();
}

void xg_timer16_channel::tsr_w(u8 data)
{
	update_counter();
	isr_update(data);
	recalc_event();
}

u16 xg_timer16_channel::tcnt_r()
{
	update_counter();
	return m_tcnt;
}

void xg_timer16_channel::tcnt_w(u16 data, u16 mem_mask)
{
	update_counter();
	m_tcnt = (m_tcnt & ~mem_mask) | (data & mem_mask);
	recalc_event();
}

void xg_timer16_channel::tgr_w(offs_t offset, u16 data, u16 mem_mask)
{
	update_counter();
	m_tgr[offset] = (m_tgr[offset] & ~mem_mask) | (data & mem_mask);
	recalc_event();
}

void xg_timer16_channel::tbr_w(offs_t offset, u16 data, u16 mem_mask)
{
	m_tgr[offset + m_tgr_count] = (m_tgr[offset + m_tgr_count] & ~mem_mask) | (data & mem_mask);
}

u64 xg_timer16_channel::internal_update(u64 current_time)
{
	while(m_event_time && current_time >= m_event_time) {
		update_counter(m_event_time);
		recalc_event(m_event_time);
	}

	return m_event_time;
}

void xg_timer16_channel::notify_standby(int state)
{
	if(!state && m_event_time) {
		u64 delta = m_cpu->total_cycles() - m_cpu->standby_time();
		m_event_time += delta;
		m_last_clock_update += delta;
	}
}

void xg_timer16_channel::update_counter(u64 cur_time)
{
	if(m_clock_type != DIV_1)
		return;

	if(!cur_time)
		cur_time = m_cpu->total_cycles();

	if(!m_channel_active) {
		m_last_clock_update = cur_time;
		return;
	}

	u64 base_time = m_last_clock_update;
	m_last_clock_update = cur_time;
	u64 new_time = cur_time;
	if(m_clock_divider) {
		base_time = (base_time + m_phase) >> m_clock_divider;
		new_time = (new_time + m_phase) >> m_clock_divider;
	}
	if(new_time == base_time)
		return;

	// ACRSynth: the H8H channels always count up (m_counter_incrementing)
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

void xg_timer16_channel::recalc_event(u64 cur_time)
{
	if(!m_channel_active) {
		m_event_time = 0;
		return;
	}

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

void xg_timer16_channel::tier_update()
{
	m_tier = m_tier | 0xf8;
	m_ier =
		(m_tier & 0x01 ? IRQ_A : 0) |
		(m_tier & 0x02 ? IRQ_B : 0) |
		(m_tier & 0x04 ? IRQ_V : 0);
}

void xg_timer16_channel::isr_update(u8 val)
{
	if(!(val & 1))
		m_isr &= ~IRQ_A;
	if(!(val & 2))
		m_isr &= ~IRQ_B;
	if(!(val & 4))
		m_isr &= ~IRQ_V;
}

u8 xg_timer16_channel::isr_to_sr() const
{
	return 0xf8 | (m_isr & IRQ_V ? 4 : 0) | (m_isr & IRQ_B ? 2 : 0) | (m_isr & IRQ_A ? 1 : 0);
}

void xg_timer16_channel::tcr_update()
{
	switch(m_tcr & 0x60) {
	case 0x00:
		m_tgr_clearing = TGR_CLEAR_NONE;
		break;
	case 0x20: case 0x40: {
		m_tgr_clearing = m_tcr & 0x20 ? 0 : 1;
		break;
	}
	case 0x60:
		m_tgr_clearing = TGR_CLEAR_EXT;
		break;
	}

	int count_type = m_tcr & 7;
	if(count_type < 4) {
		m_clock_type = DIV_1;
		m_clock_divider = count_type;
		if(count_type <= 1) // DIV_2
			m_phase = 0;
		else {
			switch(m_tcr & 0x18) {
			case 0x00:
				m_phase = 0;
				break;
			case 0x08:
				m_phase = 1 << (m_clock_divider-1);
				break;
			case 0x10: case 0x18:
				m_phase = 0;
				m_clock_divider--;
				break;
			}
		}
	} else {
		m_clock_type = INPUT_A + (count_type-4);
		m_clock_divider = 0;
		m_phase = 0;
	}
}

/***************************************************************************
    serial port (h8_sci.cpp registers)
***************************************************************************/

void xg_sci::reset()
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

bool xg_sci::queue_rx(u8 data)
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
u64 xg_sci::internal_update(u64 current_time)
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

void xg_sci::scr_w(u8 data)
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

void xg_sci::ssr_w(u8 data)
{
	if((m_scr & SCR_TE) && (m_ssr & m_ssr_read & SSR_TDRE) && !(data & SSR_TDRE))
		m_ssr &= ~(SSR_TDRE | SSR_TEND);
	m_ssr = (m_ssr & (~m_ssr_read | data | SSR_TDRE | SSR_TEND | SSR_MPB) & ~SSR_MPBT) | (data & SSR_MPBT);
	m_ssr_read &= m_ssr;

	if(!(m_ssr & SSR_TDRE))
		tx_start();
}

// ACRSynth: the transmitter is not connected, a byte is sent at once
void xg_sci::tx_start()
{
	m_ssr |= SSR_TDRE;
	if(m_scr & SCR_TIE)
		m_intc->internal_interrupt(m_txi_int);
	if(m_scr & SCR_TEIE)
		m_intc->internal_interrupt(m_tei_int);
	m_ssr |= SSR_TEND;
}

void xg_sci::rx_done(u8 data)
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
    A/D converter (h8_adc.cpp, 3337)
***************************************************************************/

void xg_adc::reset()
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

void xg_adc::adcsr_w(u8 data)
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

void xg_adc::done()
{
	m_mode = IDLE;
	m_adcsr &= ~F_ADST;
}

u64 xg_adc::internal_update(u64 current_time)
{
	if(m_next_event && m_next_event <= current_time) {
		m_next_event = 0;
		timeout(current_time);
	}
	return m_next_event;
}

void xg_adc::notify_standby(int state)
{
	if(!state && m_next_event)
		m_next_event += m_cpu->total_cycles() - m_cpu->standby_time();
}

void xg_adc::conversion_wait(bool first, u64 current_time)
{
	if(current_time) {
		m_next_event = current_time + conversion_time(first);
	} else {
		m_next_event = m_cpu->total_cycles() + conversion_time(first);
		m_cpu->internal_update();
	}
}

void xg_adc::sampling()
{
	m_buf[0] = m_cpu->machine_adc_r(m_channel);
}

void xg_adc::start_conversion()
{
	m_mode = m_start_mode;
	m_channel = m_start_channel;
	sampling();
	conversion_wait(true);
}

void xg_adc::timeout(u64 current_time)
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

int xg_adc::conversion_time(bool first)
{
	int tm;
	if(first)
		tm = m_adcsr & 0x08 ? 134 : 266;
	else
		tm = m_adcsr & 0x08 ? 128 : 256;
	return tm;
}

void xg_adc::mode_update()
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
    watchdog (h8_watchdog.cpp, type H)
***************************************************************************/

const int xg_watchdog::div_bh[8] = { 1, 5, 6, 7,  8,  9, 11, 12 };

void xg_watchdog::reset()
{
	m_tcnt_cycle_base = m_cpu->total_cycles();
	m_tcnt = 0x00;
	m_tcsr = 0x00;
	m_rst = 0x00;
}

u64 xg_watchdog::internal_update(u64 current_time)
{
	tcnt_update(current_time);
	if(m_tcsr & TCSR_TME) {
		int shift = div_bh[m_tcsr & TCSR_CKS];
		u64 spos = m_tcnt_cycle_base >> shift;
		return (spos + 0x100 - m_tcnt) << shift;
	} else
		return 0;
}

void xg_watchdog::notify_standby(int state)
{
	if(state)
		tcnt_update();
	else
		m_tcnt_cycle_base = m_cpu->total_cycles();
}

void xg_watchdog::tcnt_update(u64 cur_time)
{
	if(m_tcsr & TCSR_TME) {
		int shift = div_bh[m_tcsr & TCSR_CKS];
		if(!cur_time)
			cur_time = m_cpu->total_cycles();
		u64 spos = m_tcnt_cycle_base >> shift;
		u64 epos = cur_time >> shift;

		u64 next_tcnt = m_tcnt + (epos - spos);
		m_tcnt = next_tcnt;
		m_tcnt_cycle_base = cur_time;

		if(next_tcnt >= 0x100) {
			if(m_tcsr & TCSR_WT) {
				// ACRSynth: type H resets the CPU, done between two run slices
				m_cpu->request_reset();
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

u16 xg_watchdog::wd_r()
{
	tcnt_update();
	return u16(((m_tcsr | 0x18) << 8) | (m_tcnt & 0xff));
}

void xg_watchdog::wd_w(u16 data, u16 mem_mask)
{
	if(mem_mask != 0xffff)
		return;

	if((data & 0xff00) == 0xa500) {
		tcnt_update();
		if(!(m_tcsr & TCSR_TME) && (data & TCSR_TME))
			m_tcnt_cycle_base = m_cpu->total_cycles();
		m_tcsr = (m_tcsr & data & TCSR_OVF) | (data & 0x7f);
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

/***************************************************************************
    refresh controller compare match timer (h8_refresh.cpp)
***************************************************************************/

static const int refresh_div_shift[8] = { -1, 1, 3, 5, 7, 9, 11, 12 };

void xg_refresh::reset()
{
	m_rtcnt = 0x00;
	m_rtcor = 0xff;
	m_rtmcsr = 0x00;
	m_cycle_base = m_cpu->total_cycles();
}

u64 xg_refresh::internal_update(u64 current_time)
{
	rtcnt_update(current_time);
	int shift = refresh_div_shift[(m_rtmcsr & RTMCSR_CKS) >> 3];
	if(shift >= 0 && (m_rtmcsr & RTMCSR_CMIE)) {
		u64 spos = m_cycle_base >> shift;
		// next compare match is (RTCOR+1 - current count) ticks away
		return (spos + (m_rtcor + 1) - m_rtcnt) << shift;
	}
	return 0;
}

void xg_refresh::notify_standby(int state)
{
	if(state)
		rtcnt_update();
	else
		m_cycle_base = m_cpu->total_cycles();
}

void xg_refresh::rtcnt_update(u64 cur_time)
{
	int shift = refresh_div_shift[(m_rtmcsr & RTMCSR_CKS) >> 3];
	if(shift < 0)
		return; // CKS2-CKS0 = 0: no clock selected, RTCNT does not advance
	if(!cur_time)
		cur_time = m_cpu->total_cycles();
	u64 spos = m_cycle_base >> shift;
	u64 epos = cur_time >> shift;
	u64 elapsed = epos - spos;
	m_cycle_base = cur_time;
	if(elapsed == 0)
		return;

	u32 period = m_rtcor + 1;
	u64 next = m_rtcnt + elapsed;
	if(next >= period) {
		if(!(m_rtmcsr & RTMCSR_CMF)) {
			m_rtmcsr |= RTMCSR_CMF;
			if(m_rtmcsr & RTMCSR_CMIE)
				m_intc->internal_interrupt(m_irq);
		}
		next %= period;
	}
	m_rtcnt = u8(next);
}

void xg_refresh::rtmcsr_w(u8 data)
{
	rtcnt_update();
	m_rtmcsr = (m_rtmcsr & RTMCSR_CMF) | (data & (RTMCSR_CMIE | RTMCSR_CKS));
	if(!(data & RTMCSR_CMF))
		m_rtmcsr &= ~RTMCSR_CMF;
	if((m_rtmcsr & RTMCSR_CMF) && (m_rtmcsr & RTMCSR_CMIE))
		m_intc->internal_interrupt(m_irq);
	m_cycle_base = m_cpu->total_cycles();
	m_cpu->internal_update();
}

void xg_refresh::rtcnt_w(u8 data)
{
	rtcnt_update();
	m_rtcnt = data;
	m_cpu->internal_update();
}

void xg_refresh::rtcor_w(u8 data)
{
	rtcnt_update();
	m_rtcor = data;
	m_cpu->internal_update();
}

/***************************************************************************
    H8/3002 / H8/3003 with the machine map
***************************************************************************/

xg_device::xg_device(model_t model, const u8 *fw, const u8 *wave) :
	m_model(model),
	m_fw(fw),
	m_intc(this),
	m_adc(this, &m_intc, 60),
	m_timer16{ { this, &m_intc, 24 }, { this, &m_intc, 28 }, { this, &m_intc, 32 }, { this, &m_intc, 36 }, { this, &m_intc, 40 } },
	m_sci0(this, &m_intc, 52, 53, 54, 55),
	m_sci1(this, &m_intc, 56, 57, 58, 59),
	m_watchdog(this, &m_intc, 20),
	m_refresh(this, &m_intc, 21)
{
	if(model == MU50) {
		m_ram_base = 0x200000;
		m_ram_size = 0x10000;
	} else {
		m_ram_base = 0x600000;
		m_ram_size = 0x8000;
	}

	// ACRSynth: fast paths for the firmware ROM and the work RAM
	map_fetch(0, FW_SIZE, fw);
	map_read(0, FW_SIZE, fw);
	map_fetch(m_ram_base, m_ram_base + m_ram_size, m_ram);
	map_read(m_ram_base, m_ram_base + m_ram_size, m_ram);
	map_write(m_ram_base, m_ram_base + m_ram_size, m_ram);

	// MIDI byte time: 320 us
	const u64 byte_cycles = u64(clock()) * 320 / 1000000;
	m_sci0.set_byte_cycles(byte_cycles);
	m_sci1.set_byte_cycles(byte_cycles);

	m_swp00.set_rom(wave, WAVE_SIZE - 1);
	m_swp00.set_sync(swp00_sync, this);

	reset();
}

void xg_device::reset()
{
	h8_device::reset();

	m_syscr = 0x09;
	m_unmapped = 0;
	m_unmapped_adr = 0;
	m_dma_writes = 0;
	m_reset_request = false;

	memset(m_ram, 0, sizeof(m_ram));
	memset(m_iram, 0, sizeof(m_iram));

	// h8_port_device (default ddr, mask) of the H8/3002 / H8/3003
	static const u8 default_ddr[PORT_COUNT] = { 0x00, 0x0f, 0x80, 0x00, 0xf0, 0x00, 0x00, 0x00, 0x00 };
	static const u8 mask[PORT_COUNT]        = { 0x00, 0x00, 0x80, 0x00, 0xe0, 0xc0, 0x00, 0x00, 0x00 };
	for(int i = 0; i != PORT_COUNT; i++) {
		m_port_ddr[i] = default_ddr[i];
		m_port_dr[i] = 0;
		m_port_mask[i] = mask[i];
		m_port_last[i] = 0;
	}
	m_port_pcr4 = 0;

	// machine_start(): cur_p6 = cur_p9 = cur_pa = cur_pb = cur_pc = 0xff
	m_cur_p6 = m_cur_p9 = m_cur_pa = m_cur_pb = m_cur_pc = 0xff;
	memset(m_lcd_ddram, ' ', sizeof(m_lcd_ddram));
	m_lcd_ac = 0;
	m_lcd_cg = false;
	for(int l = 0; l != 2; l++) {
		memset(m_lcd_text[l], ' ', 16);
		m_lcd_text[l][16] = 0;
	}

	m_intc.reset();
	m_adc.reset();
	for(auto &t : m_timer16)
		t.reset();
	tstr_w(0xe0);
	m_sci0.reset();
	m_sci1.reset();
	m_watchdog.reset();
	m_refresh.reset();
	m_swp00.device_reset();

	for(int i = 0; i != PORT_COUNT; i++)
		port_output(i);

	// machine_reset(): IRQ0 is active-low, wired to gnd
	m_intc.set_input(0, true);

	m_snd_count = 0;
	m_snd_samples = 0;
}

void xg_device::run_until(u64 target_cycle)
{
	while(total_cycles() < target_cycle) {
		u64 chunk = target_cycle - total_cycles();
		if(chunk > 0x100000)
			chunk = 0x100000;
		m_slice = m_icount = int(chunk);
		if(m_suspended) {
			// ACRSynth: software standby, only the peripherals' events run
			m_icount = 0;
			internal_update(total_cycles());
		} else
			execute_run();
		m_total_base += u64(m_slice);
		m_slice = 0;
		m_icount = 0;

		if(m_reset_request) {
			// ACRSynth: watchdog reset (type H), the time base continues
			const u64 base = m_total_base;
			sound_update();
			const unsigned count = m_snd_count;
			const u64 samples = m_snd_samples;
			reset();
			m_total_base = base;
			m_snd_count = count;
			m_snd_samples = samples;
		}
	}
	sound_update();
}

void xg_device::swp00_sync(void *ctx)
{
	static_cast<xg_device *>(ctx)->sound_update();
}

void xg_device::sound_update()
{
	const u64 target = total_cycles() * swp00_device::SAMPLE_RATE / clock();
	while(m_snd_samples < target) {
		u64 n = target - m_snd_samples;
		if(m_snd_count < MAX_SAMPLES) {
			if(n > MAX_SAMPLES - m_snd_count)
				n = MAX_SAMPLES - m_snd_count;
			m_swp00.generate(m_snd_buf + 2 * m_snd_count, int(n));
			m_snd_count += unsigned(n);
		} else {
			// ACRSynth: buffer full (host asked for too much), drop the overflow
			s32 scratch[2 * 256];
			if(n > 256)
				n = 256;
			m_swp00.generate(scratch, int(n));
		}
		m_snd_samples += n;
	}
}

/* program space */

u8 xg_device::program_read8(u32 adr)
{
	adr &= 0xffffff;
	if(adr >= 0xfffd10) {
		if(adr < 0xffff10)
			return m_iram[adr - 0xfffd10];
		return io_read8(adr);
	}
	if(adr < FW_SIZE)
		return m_fw[adr];
	if(adr - m_ram_base < m_ram_size)
		return m_ram[adr - m_ram_base];
	if(adr >= 0x400000 && adr < 0x400800)
		return m_swp00.read(adr & 0x7ff);
	{ m_unmapped++; m_unmapped_adr = adr; }
	return 0;
}

void xg_device::program_write8(u32 adr, u8 data)
{
	adr &= 0xffffff;
	if(adr >= 0xfffd10) {
		if(adr < 0xffff10)
			m_iram[adr - 0xfffd10] = data;
		else
			io_write8(adr, data);
		return;
	}
	if(adr - m_ram_base < m_ram_size)
		m_ram[adr - m_ram_base] = data;
	else if(adr >= 0x400000 && adr < 0x400800)
		m_swp00.write(adr & 0x7ff, data);
	else if(adr >= FW_SIZE)
		{ m_unmapped++; m_unmapped_adr = adr; }
}

u16 xg_device::program_read16(u32 adr)
{
	adr &= 0xfffffe;
	if(adr >= 0xffff10)
		return io_read16(adr);
	return u16((program_read8(adr) << 8) | program_read8(adr + 1));
}

void xg_device::program_write16(u32 adr, u16 data)
{
	adr &= 0xfffffe;
	if(adr >= 0xffff10) {
		io_write16(adr, data);
		return;
	}
	program_write8(adr, u8(data >> 8));
	program_write8(adr + 1, u8(data));
}

/* on-chip registers (h83002_device::map / h83003_device::map) */

// timer16 channel register blocks: tcr, tior, tier, tsr, tcnt, tgra, tgrb (tbra, tbrb)
static const u8 timer_base[5] = { 0x64, 0x6e, 0x78, 0x82, 0x92 };

static int timer_channel(u32 reg, u32 &off)
{
	for(int i = 0; i != 5; i++) {
		const u32 size = i >= 3 ? 0x0e : 0x0a;
		if(reg >= timer_base[i] && reg < timer_base[i] + size) {
			off = reg - timer_base[i];
			return i;
		}
	}
	return -1;
}

// 16-bit registers (tcnt, tgr, tbr, watchdog)
bool xg_device::io_word_reg(u32 adr) const
{
	const u32 reg = adr & 0xfe;
	if(reg == 0xa8 || reg == 0xaa)
		return true;
	u32 off;
	return timer_channel(reg, off) >= 0 && off >= 4;
}

u16 xg_device::io_read16(u32 adr)
{
	const u32 reg = adr & 0xfe;
	if(reg == 0xa8)
		return m_watchdog.wd_r();
	if(reg == 0xaa)
		return m_watchdog.rst_r();
	u32 off;
	const int ch = timer_channel(reg, off);
	if(ch >= 0 && off >= 4) {
		if(off == 4)
			return m_timer16[ch].tcnt_r();
		if(off < 0x0a)
			return m_timer16[ch].tgr_r((off - 6) >> 1);
		return m_timer16[ch].tbr_r((off - 0x0a) >> 1);
	}
	return u16((io_read8(adr) << 8) | io_read8(adr + 1));
}

void xg_device::io_write16(u32 adr, u16 data)
{
	const u32 reg = adr & 0xfe;
	if(reg == 0xa8) {
		m_watchdog.wd_w(data, 0xffff);
		return;
	}
	if(reg == 0xaa)
		return; // rst_w only logs
	u32 off;
	const int ch = timer_channel(reg, off);
	if(ch >= 0 && off >= 4) {
		if(off == 4)
			m_timer16[ch].tcnt_w(data, 0xffff);
		else if(off < 0x0a)
			m_timer16[ch].tgr_w((off - 6) >> 1, data, 0xffff);
		else
			m_timer16[ch].tbr_w((off - 0x0a) >> 1, data, 0xffff);
		return;
	}
	io_write8(adr, u8(data >> 8));
	io_write8(adr + 1, u8(data));
}

u8 xg_device::io_read8(u32 adr)
{
	const u32 reg = adr & 0xff;
	if(io_word_reg(reg)) {
		const u16 w = io_read16(adr & ~1u);
		return (adr & 1) ? u8(w) : u8(w >> 8);
	}

	u32 off;
	const int ch = timer_channel(reg, off);
	if(ch >= 0) {
		switch(off) {
		case 0: return m_timer16[ch].tcr_r();
		case 1: return 0x00; // tior
		case 2: return m_timer16[ch].tier_r();
		case 3: return m_timer16[ch].tsr_r();
		}
	}

	const bool h3003 = m_model == MU50;
	switch(reg) {
	case 0x60: return m_tstr;
	case 0x61: case 0x62: case 0x63: case 0x90: case 0x91: return 0x00; // tsyr, tmdr, tfcr, toer, tocr

	case 0xad: return m_refresh.rtmcsr_r();
	case 0xae: return m_refresh.rtcnt_r();
	case 0xaf: return m_refresh.rtcor_r();

	case 0xb0: return m_sci0.smr_r();
	case 0xb1: return m_sci0.brr_r();
	case 0xb2: return m_sci0.scr_r();
	case 0xb3: return m_sci0.tdr_r();
	case 0xb4: return m_sci0.ssr_r();
	case 0xb5: return m_sci0.rdr_r();
	case 0xb8: return m_sci1.smr_r();
	case 0xb9: return m_sci1.brr_r();
	case 0xba: return m_sci1.scr_r();
	case 0xbb: return m_sci1.tdr_r();
	case 0xbc: return m_sci1.ssr_r();
	case 0xbd: return m_sci1.rdr_r();

	case 0xc5: case 0xc9: case 0xcd: case 0xd0: case 0xd1: case 0xd4: return 0xff; // ddr (ff_r)
	case 0xc8: case 0xd5: if(h3003) return 0xff; break;
	case 0xc7: return port_r(P4);
	case 0xca: if(h3003) return port_r(P5); break;
	case 0xcb: return port_r(P6);
	case 0xce: return port_r(P7);
	case 0xcf: return port_r(P8);
	case 0xd2: return port_r(P9);
	case 0xd3: return port_r(PA);
	case 0xd6: return port_r(PB);
	case 0xd7: if(h3003) return port_r(PC); break;
	case 0xda: return m_port_pcr4 | m_port_mask[P4];

	case 0xe0: case 0xe1: case 0xe2: case 0xe3: case 0xe4: case 0xe5: case 0xe6: case 0xe7:
		return m_adc.addr8_r(reg - 0xe0);
	case 0xe8: return m_adc.adcsr_r();
	case 0xe9: return m_adc.adcr_r();

	case 0xf2: return m_syscr;
	case 0xf4: return m_intc.iscr_r();
	case 0xf5: return m_intc.ier_r();
	case 0xf6: return m_intc.isr_r();
	case 0xf8: return m_intc.icr_r(0);
	case 0xf9: return m_intc.icr_r(1);
	}

	if(reg >= 0x20 && reg < 0x60)
		return 0x00; // DMA channels
	{ m_unmapped++; m_unmapped_adr = adr; }
	return 0;
}

void xg_device::io_write8(u32 adr, u8 data)
{
	const u32 reg = adr & 0xff;
	if(io_word_reg(reg)) {
		// byte write to a 16-bit register (COMBINE_DATA); the watchdog
		// only accepts word writes
		const u32 r = reg & 0xfe;
		const u16 w = (reg & 1) ? data : u16(data << 8);
		const u16 mask = (reg & 1) ? 0x00ff : 0xff00;
		u32 off;
		const int ch = timer_channel(r, off);
		if(ch >= 0) {
			if(off == 4)
				m_timer16[ch].tcnt_w(w, mask);
			else if(off < 0x0a)
				m_timer16[ch].tgr_w((off - 6) >> 1, w, mask);
			else
				m_timer16[ch].tbr_w((off - 0x0a) >> 1, w, mask);
		} else if(r == 0xa8)
			m_watchdog.wd_w(w, mask);
		return;
	}

	u32 off;
	const int ch = timer_channel(reg, off);
	if(ch >= 0) {
		switch(off) {
		case 0: m_timer16[ch].tcr_w(data); return;
		case 1: return; // tior
		case 2: m_timer16[ch].tier_w(data); return;
		case 3: m_timer16[ch].tsr_w(data); return;
		}
	}

	const bool h3003 = m_model == MU50;
	switch(reg) {
	case 0x60: tstr_w(data); return;
	case 0x61: case 0x62: case 0x63: case 0x90: case 0x91: return; // tsyr, tmdr, tfcr, toer, tocr (log only)

	case 0xad: m_refresh.rtmcsr_w(data); return;
	case 0xae: m_refresh.rtcnt_w(data); return;
	case 0xaf: m_refresh.rtcor_w(data); return;

	case 0xb0: m_sci0.smr_w(data); return;
	case 0xb1: m_sci0.brr_w(data); return;
	case 0xb2: m_sci0.scr_w(data); return;
	case 0xb3: m_sci0.tdr_w(data); return;
	case 0xb4: m_sci0.ssr_w(data); return;
	case 0xb8: m_sci1.smr_w(data); return;
	case 0xb9: m_sci1.brr_w(data); return;
	case 0xba: m_sci1.scr_w(data); return;
	case 0xbb: m_sci1.tdr_w(data); return;
	case 0xbc: m_sci1.ssr_w(data); return;

	case 0xc5: port_ddr_w(P4, data); return;
	case 0xc7: port_dr_w(P4, data); return;
	case 0xc8: if(h3003) { port_ddr_w(P5, data); return; } break;
	case 0xc9: port_ddr_w(P6, data); return;
	case 0xca: if(h3003) { port_dr_w(P5, data); return; } break;
	case 0xcb: port_dr_w(P6, data); return;
	case 0xcd: port_ddr_w(P8, data); return;
	case 0xcf: port_dr_w(P8, data); return;
	case 0xd0: port_ddr_w(P9, data); return;
	case 0xd1: port_ddr_w(PA, data); return;
	case 0xd2: port_dr_w(P9, data); return;
	case 0xd3: port_dr_w(PA, data); return;
	case 0xd4: port_ddr_w(PB, data); return;
	case 0xd5: if(h3003) { port_ddr_w(PC, data); return; } break;
	case 0xd6: port_dr_w(PB, data); return;
	case 0xd7: if(h3003) { port_dr_w(PC, data); return; } break;
	case 0xda: m_port_pcr4 = data; return;

	case 0xe8: m_adc.adcsr_w(data); return;
	case 0xe9: m_adc.adcr_w(data); return;

	case 0xf2: syscr_w(data); return;
	case 0xf4: m_intc.iscr_w(data); return;
	case 0xf5: m_intc.ier_w(data); return;
	case 0xf6: m_intc.isr_w(data); return;
	case 0xf8: m_intc.icr_w(0, data); return;
	case 0xf9: m_intc.icr_w(1, data); return;
	}

	if(reg >= 0x20 && reg < 0x60) {
		m_dma_writes++; // ACRSynth: DMA is not emulated
		return;
	}
	{ m_unmapped++; m_unmapped_adr = adr; }
}

void xg_device::tstr_w(u8 data)
{
	m_tstr = data;
	for(int i = 0; i < 5; i++)
		m_timer16[i].set_enable((m_tstr >> i) & 1);
}

void xg_device::syscr_w(u8 data)
{
	m_syscr = data;
	update_irq_filter();
}

/* I/O ports (h8_port.cpp) */

u8 xg_device::port_r(int port)
{
	const u8 mask = m_port_mask[port], ddr = m_port_ddr[port];
	u8 res = mask | (m_port_dr[port] & ddr);
	if((ddr & ~mask) != u8(~mask))
		res |= machine_port_r(port) & ~ddr;
	return res;
}

void xg_device::port_dr_w(int port, u8 data)
{
	m_port_dr[port] = data;
	port_output(port);
}

void xg_device::port_ddr_w(int port, u8 data)
{
	m_port_ddr[port] = data;
	port_output(port);
}

void xg_device::port_output(int port)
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

/* machines (db50xg_device, mu10_state, mu50_state) */

u8 xg_device::machine_port_r(int port)
{
	if(m_model == MU10) {
		if(port == PB)
			return 0x08; // bit 3 = a/d plugged in: "No"
	} else if(m_model == MU50) {
		switch(port) {
		case P6: return m_cur_p6;
		case P7: case P9: return 0;
		case PA:
			if(m_cur_p6 & 0x01) { // P6_LCD_ENABLE
				if(m_cur_p6 & 0x02) { // P6_LCD_RW
					if(m_cur_p6 & 0x04) // P6_LCD_RS: data_r
						return m_lcd_cg ? 0 : m_lcd_ddram[m_lcd_ac++ & 0x7f];
					return m_lcd_ac & 0x7f; // control_r: never busy
				}
				return 0x00;
			}
			return m_cur_pa;
		case PB: return m_cur_pb;
		case PC: return m_cur_pc | 0x7c; // no button pressed
		}
	}
	return 0xff; // port_default_r: not connected
}

void xg_device::machine_port_w(int port, u8 data)
{
	if(m_model == MU10) {
		switch(port) {
		case P6: m_cur_p6 = data; break; // swp / dac reset
		case PA: m_cur_pa = data; break;
		case PB: m_cur_pb = data; break; // led, gain
		}
	} else if(m_model == MU50) {
		switch(port) {
		case P6:
			data ^= 0x01; // P6_LCD_ENABLE
			if((m_cur_p6 & 0x01) && !(data & 0x01)) {
				if(!(m_cur_p6 & 0x02))
					lcd_write(m_cur_p6 & 0x04, m_cur_pa);
			}
			m_cur_p6 = data;
			break;
		case P9: m_cur_p9 = data; break; // contrast
		case PA: m_cur_pa = data; break;
		case PB: m_cur_pb = data; break; // leds, contrast
		case PC: m_cur_pc = data; break;
		}
	}
}

u16 xg_device::machine_adc_r(int channel)
{
	if(m_model == MU10) {
		if(channel == 0)
			return 0x200; // battery level
		return 0; // 7: host switch to pure midi
	}
	if(m_model == MU50) {
		switch(channel) {
		case 0: case 2: return 0x3ff; // silent analog inputs
		case 6: return 0x200;        // battery level
		}
		return 0; // 4: host switch to pure midi
	}
	return 0; // adc_default
}

// ACRSynth: HD44780 stub of the MU50 LCD, keeps the DDRAM text
void xg_device::lcd_write(bool rs, u8 data)
{
	if(rs) {
		if(!m_lcd_cg) {
			m_lcd_ddram[m_lcd_ac & 0x7f] = data;
			const u8 a = m_lcd_ac & 0x7f;
			if(a < 0x10)
				m_lcd_text[0][a] = (data >= 0x20 && data < 0x7f) ? char(data) : ' ';
			else if(a >= 0x40 && a < 0x50)
				m_lcd_text[1][a - 0x40] = (data >= 0x20 && data < 0x7f) ? char(data) : ' ';
		}
		m_lcd_ac = (m_lcd_ac + 1) & 0x7f;
		return;
	}
	if(data & 0x80) {
		m_lcd_cg = false;
		m_lcd_ac = data & 0x7f;
	} else if(data & 0x40) {
		m_lcd_cg = true;
		m_lcd_ac = data & 0x3f;
	} else if(data == 0x01) {
		memset(m_lcd_ddram, ' ', sizeof(m_lcd_ddram));
		for(int l = 0; l != 2; l++)
			memset(m_lcd_text[l], ' ', 16);
		m_lcd_ac = 0;
		m_lcd_cg = false;
	} else if((data & 0xfe) == 0x02) {
		m_lcd_ac = 0;
		m_lcd_cg = false;
	}
}

/* CPU interface (h83002.cpp / h83003.cpp) */

int xg_device::trapa_setup()
{
	if(m_syscr & 0x08)
		m_CCR |= F_I;
	else
		m_CCR |= F_I|F_UI;
	return 8;
}

void xg_device::irq_setup()
{
	if(m_syscr & 0x08)
		m_CCR |= F_I;
	else
		m_CCR |= F_I|F_UI;
}

void xg_device::update_irq_filter()
{
	switch(m_syscr & 0x08) {
	case 0x00:
		if((m_CCR & (F_I|F_UI)) == (F_I|F_UI))
			m_intc.set_filter(2, -1);
		else if(m_CCR & F_I)
			m_intc.set_filter(1, -1);
		else
			m_intc.set_filter(0, -1);
		break;
	case 0x08:
		if(m_CCR & F_I)
			m_intc.set_filter(2, -1);
		else
			m_intc.set_filter(0, -1);
		break;
	}
}

void xg_device::interrupt_taken()
{
	m_intc.interrupt_taken(m_taken_irq_vector);
}

void xg_device::internal_update(u64 current_time)
{
	u64 event_time = 0;

	add_event(event_time, m_adc.internal_update(current_time));
	add_event(event_time, m_sci0.internal_update(current_time));
	add_event(event_time, m_sci1.internal_update(current_time));
	for(auto &t : m_timer16)
		add_event(event_time, t.internal_update(current_time));
	add_event(event_time, m_watchdog.internal_update(current_time));
	add_event(event_time, m_refresh.internal_update(current_time));

	recompute_bcount(event_time);
}

void xg_device::notify_standby(int state)
{
	m_adc.notify_standby(state);
	m_sci0.notify_standby(state);
	m_sci1.notify_standby(state);
	for(auto &t : m_timer16)
		t.notify_standby(state);
	m_watchdog.notify_standby(state);
	m_refresh.notify_standby(state);
}

} // namespace XGEmu
