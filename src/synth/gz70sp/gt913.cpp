// license:BSD-3-Clause
// copyright-holders:Devin Acker, Olivier Galibert
/***************************************************************************

    Casio GT913 (uPD913)

    This chip powers several late-90s/early-2000s Casio keyboards.
    It's based on the H8/300 instruction set, but with different encoding
    for many opcodes, as well as:

    - Dedicated bank switching instructions
      (20-bit external address bus + 3 chip select outputs, can address a total of 4MB)
    - Two timers, three 8-bit ports, two 8-bit ADCs
    - Keyboard controller w/ key velocity detection
    - MIDI UART
    - 24-voice DPCM sound

    Variants include the uPD912 and GT915/uPD915.
    These were later succeeded by the uPD914.

    ACRSynth: standalone port of MAME src/devices/cpu/h8/gt913.cpp,
    h8_intc.cpp (GT913 part), gt913_timer.cpp, h8_sci.cpp (registers),
    h8_port.cpp and machine/gt913_kbd.cpp (mamedev/mame commit 148ff819fe7d,
    see include/synth/gz70sp/gt913emu.h), with the memory map of the gz70sp
    machine from src/mame/casio/ctk551.cpp. The register handlers keep the
    MAME logic; the address maps are decoded by hand (16-bit big endian bus,
    8-bit handlers on even addresses use the upper byte lane).
    ACRSynth: the ROM / RAM size, MIDI serial port and clock come from
    gt913_config, the external inputs from virtual hooks (engine Home Keys).

***************************************************************************/

#include "synth/gz70sp/gt913emu.h"

#include <string.h>

namespace GT913Emu {

/***************************************************************************
    interrupt controller (h8_intc.cpp)
***************************************************************************/

void gt913_intc::reset()
{
	memset(m_irq_type, 0, sizeof(m_irq_type)); // LEVEL_LOW
	m_nmi_type = EDGE_FALL;
	memset(m_pending_irqs, 0, sizeof(m_pending_irqs));
	m_isr = 0x00;
	m_icr_filter = 0;
	m_ipr_filter = 0;
	// gt913_intc_device::device_reset()
	m_ier = 0x01;
}

int gt913_intc::interrupt_taken(int vector)
{
	m_pending_irqs[vector >> 5] &= ~(1 << (vector & 31));
	if(vector >= m_irq_vector_base && vector < m_irq_vector_base + m_irq_vector_count) {
		int irq = vector - m_irq_vector_base;
		u8 mask = 1 << irq;
		// ACRSynth: the external IRQ inputs are not connected (m_irq_input = 0)
		m_isr &= ~mask;
		update_irq_state();
		return irq;
	}
	update_irq_state();
	return 8;
}

void gt913_intc::internal_interrupt(int vector)
{
	// ACRSynth: no DMA, trigger_dma() never eats the interrupt
	m_pending_irqs[vector >> 5] |= 1 << (vector & 31);
	update_irq_state();
}

void gt913_intc::clear_interrupt(int vector)
{
	m_pending_irqs[vector >> 5] &= ~(1 << (vector & 31));
	update_irq_state();
}

// h8_intc_device::set_input(INPUT_LINE_NMI)
void gt913_intc::set_nmi_input(bool state)
{
	bool set = false;
	switch(m_nmi_type) {
	case EDGE_FALL: set = state && !m_nmi_input; break;
	case EDGE_RISE: set = !state && m_nmi_input; break;
	default: break;
	}
	m_nmi_input = state;
	if(set) {
		m_pending_irqs[0] |= 1 << m_irq_vector_nmi;
		update_irq_state();
	}
}

void gt913_intc::set_filter(int icr_filter, int ipr_filter)
{
	m_icr_filter = icr_filter;
	m_ipr_filter = ipr_filter;
	update_irq_state();
}

void gt913_intc::update_irq_state()
{
	if(m_irq_vector_count > 0) {
		const u32 mask = (1 << m_irq_vector_count) - 1;

		m_pending_irqs[0] &= ~(mask << m_irq_vector_base);
		m_pending_irqs[0] |= (m_isr & m_ier & mask) << m_irq_vector_base;
	}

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

void gt913_intc::get_priority(int vect, int &icr_pri, int &ipr_pri) const
{
	icr_pri = vect == 3 ? 2 : 0; // NMI
	ipr_pri = 0;
}

/***************************************************************************
    timers (gt913_timer.cpp)
***************************************************************************/

void gt913_timer::reset()
{
	m_tcr = 0;
	m_tcor = 0;
	m_tcnt = 0;
	m_last_clock_update = 0;
	m_event_time = 0;
	update_tcr();
}

u64 gt913_timer::internal_update(u64 current_time)
{
	while(m_event_time && current_time >= m_event_time)
	{
		update_counter(m_event_time);
		recalc_event(m_event_time);
	}

	return m_event_time;
}

void gt913_timer::notify_standby(int state)
{
	if(!state && m_event_time)
	{
		u64 delta = m_cpu->total_cycles() - m_cpu->standby_time();
		m_event_time += delta;
		m_last_clock_update += delta;
	}
}

void gt913_timer::update_counter(u64 cur_time)
{
	if(!cur_time)
		cur_time = m_cpu->total_cycles();

	const u64 base_time = (m_last_clock_update + m_clock_divider/2) / m_clock_divider;
	m_last_clock_update = cur_time;
	const u64 new_time = (cur_time + m_clock_divider/2) / m_clock_divider;
	const u64 delta = new_time - base_time;

	if (!delta)
		return;

	u64 cnt = m_tcnt + delta;
	// TODO: how should a compare value of 0 actually be handled?
	if (m_tcor && cnt >= m_tcor)
	{
		cnt %= m_tcor;
		m_tcr |= 0x10;
		update_irq();
	}
	m_tcnt = cnt;
}

void gt913_timer::recalc_event(u64 cur_time)
{
	const bool update_cpu = cur_time == 0;
	const u64 old_event_time = m_event_time;

	if (m_tcnt)
	{
		if(!cur_time)
			cur_time = m_cpu->total_cycles();

		const u64 base_time = (cur_time + m_clock_divider/2) / m_clock_divider;
		const u16 event_delay = m_tcor - m_tcnt;
		m_event_time = ((base_time + event_delay) * m_clock_divider) + m_clock_divider/2;
	}
	else
	{
		m_event_time = 0;
	}

	if(old_event_time != m_event_time && update_cpu)
		m_cpu->internal_update();
}

void gt913_timer::tcr_w(u8 data)
{
	update_counter();

	// bit 4 is probably the timer irq flag
	m_tcr = (data & ~0x10) | ((data & m_tcr) & 0x10);
	update_irq();
	update_tcr();
	recalc_event();
}

void gt913_timer::update_irq()
{
	if (BIT(m_tcr, 4) && BIT(m_tcr, 3))
		m_intc->internal_interrupt(m_intc_vector);
}

void gt913_timer::update_tcr()
{
	/*
	On the CTK-551, this behavior provides the expected rate for timer 0, which is the MIDI PPQN timer.
	For timer 1, this is less certain, but it seems to provide an auto power off delay only a little
	longer than the "about six minutes" mentioned in the user manual.
	*/
	switch (m_tcr & 0x7)
	{
	default:
	case 0:
		m_clock_divider = (1 << 0);
		break;
	case 2:
		m_clock_divider = (1 << 9);
		break;
	}
}

// ACRSynth: one class for the 8-bit and 16-bit timer, the 8-bit registers
// are written with mem_mask = 0xffff
void gt913_timer::tcor_w(u16 data, u16 mem_mask)
{
	update_counter();
	m_tcor = (m_tcor & ~mem_mask) | (data & mem_mask);
	recalc_event();
}

u16 gt913_timer::tcnt_r()
{
	update_counter();
	recalc_event();
	return m_tcnt;
}

void gt913_timer::tcnt_w(u16 data, u16 mem_mask)
{
	update_counter();
	m_tcnt = (m_tcnt & ~mem_mask) | (data & mem_mask);
	recalc_event();
}

/***************************************************************************
    serial port (h8_sci.cpp registers)
***************************************************************************/

void gt913_sci::reset()
{
	m_rdr = 0x00;
	m_tdr = 0xff;
	m_scr = 0x00;
	m_ssr = 0x84;
	m_ssr_read = 0x00;
	m_brr = 0xff;
	m_rxq_read = m_rxq_write = 0;
	m_rx_next = 0;
}

bool gt913_sci::queue_rx(u8 data)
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
u64 gt913_sci::internal_update(u64 current_time)
{
	if(m_rxq_read == m_rxq_write || !(m_scr & SCR_RE))
		return 0;

	if(current_time >= m_rx_next) {
		const u8 data = m_rxq[m_rxq_read];
		m_rxq_read = (m_rxq_read + 1) & (RX_QUEUE - 1);
		m_rx_next = current_time + m_rx_byte_cycles;
		rx_done(data);
		if(m_rxq_read == m_rxq_write)
			return 0;
	}

	return m_rx_next ? m_rx_next : 1;
}

void gt913_sci::update_cpu_events()
{
	m_cpu->internal_update();
}

void gt913_sci::scr_w(u8 data)
{
	u8 delta = m_scr ^ data;
	m_scr = data;

	if((delta & SCR_TIE) && (m_scr & SCR_TIE) && (m_ssr & SSR_TDRE))
		m_intc->internal_interrupt(m_txi_int);
	if((delta & SCR_RIE) && (m_scr & SCR_RIE) && (m_ssr & SSR_RDRF))
		m_intc->internal_interrupt(m_rxi_int);
	if((delta & SCR_RIE) && (m_scr & SCR_RIE) && has_recv_error())
		m_intc->internal_interrupt(m_eri_int);

	if((delta & SCR_TIE) && !(m_scr & SCR_TIE))
		m_intc->clear_interrupt(m_txi_int);
	if((delta & SCR_RIE) && !(m_scr & SCR_RIE)) {
		m_intc->clear_interrupt(m_rxi_int);
		m_intc->clear_interrupt(m_eri_int);
	}

	// ACRSynth: the receiver may have been enabled, reschedule the queue
	if(delta & SCR_RE)
		update_cpu_events();
}

void gt913_sci::ssr_w(u8 data)
{
	if((m_scr & SCR_TE) && (m_ssr & m_ssr_read & SSR_TDRE) && !(data & SSR_TDRE))
		m_ssr &= ~(SSR_TDRE | SSR_TEND);
	m_ssr = (m_ssr & (~m_ssr_read | data | SSR_TDRE | SSR_TEND | SSR_MPB) & ~SSR_MPBT) | (data & SSR_MPBT);
	m_ssr_read &= m_ssr;

	if(!(m_ssr & SSR_TDRE))
		tx_start();
}

// ACRSynth: the transmitter is not connected, a byte is sent at once
void gt913_sci::tx_start()
{
	m_ssr |= SSR_TDRE;
	if(m_scr & SCR_TIE)
		m_intc->internal_interrupt(m_txi_int);
	m_ssr |= SSR_TEND;
}

void gt913_sci::rx_done(u8 data)
{
	if(!(m_ssr & SSR_FER)) {
		if(m_ssr & SSR_RDRF) {
			m_ssr |= SSR_ORER;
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
    GT913 (gt913.cpp) with the gz70sp memory map
***************************************************************************/

gt913_device::gt913_device(const u8 *rom, const gt913_config &config) :
	m_cfg(config),
	m_rom(rom),
	m_rom_mask(config.rom_size - 1),
	m_ram_mask(config.ram_size ? config.ram_size - 1 : 0),
	m_intc(this),
	m_timer0(this, &m_intc, 6),
	m_timer1(this, &m_intc, 7),
	m_sci0(this, &m_intc, 8, 9, 10),
	m_sci1(this, &m_intc, 11, 12, 13)
{
	m_has_hc = false;
	// ACRSynth: fast instruction fetches from the internal ROM areas
	// (0x0000-0x7fff, 0xc000-0xf7ff), everything else through the memory map
	map_fetch(0x0000, 0x8000, rom);
	map_fetch(0xc000, 0xf800, rom + 0xc000);
	m_sound.set_rom(rom, m_rom_mask);
	// ACRSynth: MIDI byte time (320 us) in CPU cycles
	const u64 rx_cycles = u64(config.cpu_clock) * 32 / 100000;
	m_sci0.set_rx_byte_cycles(rx_cycles);
	m_sci1.set_rx_byte_cycles(rx_cycles);
	reset();
}

void gt913_device::reset()
{
	h8_device::reset();

	m_banknum = 0;
	m_syscr = 0;

	m_adc_enable = false;
	m_adc_channel = false;
	m_adc_data[0] = m_adc_data[1] = 0;

	for(int i = 0; i != 3; i++)
		m_port_dr[i] = m_port_ddr[i] = 0;
	m_kbd_status = 0;
	memset(m_kbd_fifo, 0xff, sizeof(m_kbd_fifo));
	memset(m_kbd_vel, 0x7f, sizeof(m_kbd_vel));
	m_kbd_read = m_kbd_write = 0;
	m_nmi_input = false;

	memset(m_iram, 0, sizeof(m_iram));
	memset(m_xram, 0, sizeof(m_xram));

	m_intc.reset();
	m_sound.reset();
	m_timer0.reset();
	m_timer1.reset();
	m_sci0.reset();
	m_sci1.reset();

	m_snd_count = 0;
	m_snd_samples = 0;
}

void gt913_device::run_until(u64 target_cycle)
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
	}
	sound_update();
}

void gt913_device::sound_update()
{
	const u64 target = total_cycles() / CYCLES_PER_SAMPLE;
	while(m_snd_samples < target) {
		u64 n = target - m_snd_samples;
		if(m_snd_count < MAX_SAMPLES) {
			if(n > MAX_SAMPLES - m_snd_count)
				n = MAX_SAMPLES - m_snd_count;
			m_sound.generate(m_snd_buf + 2 * m_snd_count, unsigned(n));
			m_snd_count += unsigned(n);
		} else {
			// ACRSynth: buffer full (host asked for too much), drop the overflow
			s16 scratch[2 * 256];
			if(n > 256)
				n = 256;
			m_sound.generate(scratch, unsigned(n));
		}
		m_snd_samples += n;
	}
}

/* key controller (gt913_kbd_hle_device) */

void gt913_device::kbd_event(u8 code, bool make, u8 velocity)
{
	// key_make() = key_add(row, column, 0), key_break() = key_add(..., 1)
	m_kbd_fifo[m_kbd_write] = u8(code & 0x7f) | (make ? 0 : 0x80);
	m_kbd_vel[m_kbd_write] = velocity & 0x7f;
	if(((m_kbd_write + 1) & 15) != m_kbd_read) {
		m_kbd_write = (m_kbd_write + 1) & 15;
		kbd_update_status();
	}
}

void gt913_device::kbd_update_status()
{
	if(m_kbd_read == m_kbd_write)
		m_kbd_status &= 0x7fff;
	else
		m_kbd_status |= 0x8000;

	if(BIT(m_kbd_status, 15) && BIT(m_kbd_status, 14))
		m_intc.internal_interrupt(5);
	else
		m_intc.clear_interrupt(5);
}

u16 gt913_device::kbd_read()
{
	if(m_kbd_read == m_kbd_write)
		return 0xff00;
	const u16 data = u16((m_kbd_fifo[m_kbd_read] << 8) | m_kbd_vel[m_kbd_read]);
	m_kbd_read = (m_kbd_read + 1) & 15;
	kbd_update_status();
	return data;
}

void gt913_device::set_nmi(bool state)
{
	m_intc.set_nmi_input(state);
}

/* data space (gz70sp_map; ROM / RAM size from gt913_config) */

u8 gt913_device::data_read8(u32 adr)
{
	adr &= 0x3fffff;
	if(adr < ROM_SIZE)
		return m_rom[adr & m_rom_mask];
	if(adr >= 0x300000 && adr < 0x380000)
		return m_ram_mask ? m_xram[adr & m_ram_mask] : 0;
	if(adr >= 0x380000)
		return ext_read8(adr); // DSP (not present on the gz70sp)
	return 0;
}

void gt913_device::data_write8(u32 adr, u8 data)
{
	adr &= 0x3fffff;
	if(adr >= 0x300000 && adr < 0x380000) {
		if(m_ram_mask)
			m_xram[adr & m_ram_mask] = data;
	} else if(adr >= 0x380000)
		ext_write8(adr, data);
}

/* program space (gt913_device::map) */

u8 gt913_device::program_read8(u32 adr)
{
	adr &= 0xffff;
	if(adr < 0x8000)
		return m_rom[adr];
	if(adr < 0xc000)
		return data_read8((adr - 0x8000) | (u32(m_banknum & 0xff) << 14));
	if(adr < 0xf800)
		return m_rom[adr];
	if(adr < 0xfac0)
		return 0;
	if(adr < 0xffc0)
		return m_iram[adr - 0xfac0];
	const u16 w = io_read16(adr & ~1u, (adr & 1) ? 0x00ff : 0xff00);
	return (adr & 1) ? u8(w) : u8(w >> 8);
}

u16 gt913_device::program_read16(u32 adr)
{
	adr &= 0xfffe;
	if(adr < 0x8000 || (adr >= 0xc000 && adr < 0xf800))
		return u16((m_rom[adr] << 8) | m_rom[adr + 1]);
	if(adr < 0xc000)
		return data_read16((adr - 0x8000) | (u32(m_banknum & 0xff) << 14));
	if(adr < 0xfac0)
		return 0;
	if(adr < 0xffc0)
		return u16((m_iram[adr - 0xfac0] << 8) | m_iram[adr - 0xfac0 + 1]);
	return io_read16(adr, 0xffff);
}

void gt913_device::program_write8(u32 adr, u8 data)
{
	adr &= 0xffff;
	if(adr >= 0x8000 && adr < 0xc000)
		data_write8((adr - 0x8000) | (u32(m_banknum & 0xff) << 14), data);
	else if(adr >= 0xfac0 && adr < 0xffc0)
		m_iram[adr - 0xfac0] = data;
	else if(adr >= 0xffc0) {
		if(adr & 1)
			io_write16(adr & ~1u, data, 0x00ff);
		else
			io_write16(adr, u16(data << 8), 0xff00);
	}
	// ROM and 0xe000-0xe001 (PLE, not connected on the gz70sp): ignored
}

void gt913_device::program_write16(u32 adr, u16 data)
{
	adr &= 0xfffe;
	if(adr >= 0x8000 && adr < 0xc000)
		data_write16((adr - 0x8000) | (u32(m_banknum & 0xff) << 14), data);
	else if(adr >= 0xfac0 && adr < 0xffc0) {
		m_iram[adr - 0xfac0] = u8(data >> 8);
		m_iram[adr - 0xfac0 + 1] = u8(data);
	} else if(adr >= 0xffc0)
		io_write16(adr, data, 0xffff);
}

u8 gt913_device::port_input(int port, u8 ddr, u8 dr)
{
	// external inputs of the gz70sp: P1 = test mode output bit 1 read back,
	// P2 = 0xff (Demo off, MIDI connection mode, no ROM test), P3 = 0
	if(port == 0)
		return (dr | ~ddr) & 0x02;
	if(port == 1)
		return 0xff;
	return 0x00;
}

u8 gt913_device::port_r(int port)
{
	// h8_port_device::port_r() with mask 0
	const u8 ext = port_input(port, m_port_ddr[port], m_port_dr[port]);
	u8 res = m_port_dr[port] & m_port_ddr[port];
	if(m_port_ddr[port] != 0xff)
		res |= ext & ~m_port_ddr[port];
	return res;
}

u16 gt913_device::io_read16(u32 adr, u16 mem_mask)
{
	const bool hi = mem_mask & 0xff00;
	const bool lo = mem_mask & 0x00ff;
	switch(adr) {
	/* ffc0-ffcb: sound */
	case 0xffc0: case 0xffc2: case 0xffc4:
		return m_sound.data_r((adr - 0xffc0) >> 1);
	case 0xffca:
		return m_sound.status_r();

	/* ffd0-ffd5: key controller */
	case 0xffd0:
		return kbd_read();
	case 0xffd2:
		return m_kbd_status;

	/* ffd8-ffdf: timers */
	case 0xffd8:
		return u16((m_timer0.tcr_r() << 8) | m_timer1.tcr_r());
	case 0xffda:
		return m_timer0.tcnt_r();
	case 0xffdc:
		return m_timer0.tcor_r();
	case 0xffde:
		return u16(((hi ? m_timer1.tcnt_r() & 0xff : 0) << 8) | (m_timer1.tcor_r() & 0xff));

	/* ffe0-ffe7: serial */
	case 0xffe2:
		return u16(((hi ? uart_control_r(0) : 0) << 8) | (lo ? m_sci0.rdr_r() : 0));
	case 0xffe6:
		return u16(((hi ? uart_control_r(4) : 0) << 8) | (lo ? m_sci1.rdr_r() : 0));

	/* ffe9-ffea: ADC */
	case 0xffe8:
		return u16((m_adc_enable << 2) | (m_adc_channel << 3));
	case 0xffea:
		return u16(m_adc_data[m_adc_channel ? 1 : 0] << 8);

	/* fff0-fff5: I/O ports */
	case 0xfff0:
		return u16(m_port_ddr[0] << 8);
	case 0xfff2:
		return u16(((hi ? port_r(0) : 0) << 8) | (lo ? port_r(1) : 0));
	case 0xfff4:
		return u16(((hi ? port_r(2) : 0) << 8) | m_syscr);
	}
	return 0;
}

void gt913_device::io_write16(u32 adr, u16 data, u16 mem_mask)
{
	const bool hi = mem_mask & 0xff00;
	const bool lo = mem_mask & 0x00ff;
	const u8 dh = u8(data >> 8), dl = u8(data);
	switch(adr) {
	/* ffc0-ffcb: sound */
	case 0xffc0: case 0xffc2: case 0xffc4:
		m_sound.data_w((adr - 0xffc0) >> 1, data);
		break;
	case 0xffc6:
		// m_stream->update(): bring the sound output up to the current cycle
		sound_update();
		m_sound.command_w(data);
		break;

	/* ffd0-ffd5: key controller */
	case 0xffd2:
		// gt913_kbd_hle_device::status_w() + update_status()
		m_kbd_status = data;
		kbd_update_status();
		break;

	/* ffd8-ffdf: timers */
	case 0xffd8:
		if(hi) m_timer0.tcr_w(dh);
		if(lo) m_timer1.tcr_w(dl);
		break;
	case 0xffda:
		m_timer0.tcnt_w(data, mem_mask);
		break;
	case 0xffdc:
		m_timer0.tcor_w(data, mem_mask);
		break;
	case 0xffde:
		if(hi) m_timer1.tcnt_w(dh, 0xffff);
		if(lo) m_timer1.tcor_w(dl, 0xffff);
		break;

	/* ffe0-ffe7: serial */
	case 0xffe0:
		if(hi) uart_rate_w(dh);
		if(lo) m_sci0.tdr_w(dl);
		break;
	case 0xffe2:
		if(hi) uart_control_w(0, dh);
		break;
	case 0xffe4:
		if(lo) m_sci1.tdr_w(dl);
		break;
	case 0xffe6:
		if(hi) uart_control_w(4, dh);
		break;

	/* ffe9-ffea: ADC */
	case 0xffe8:
		if(lo) {
			m_adc_enable = BIT(dl, 2);
			m_adc_channel = BIT(dl, 3);
			if (m_adc_enable && BIT(dl, 0))
				m_adc_data[m_adc_channel ? 1 : 0] = adc_input(m_adc_channel ? 1 : 0);
		}
		break;

	/* fff0-fff5: I/O ports (outputs are not connected) */
	case 0xfff0:
		if(hi) m_port_ddr[0] = dh;
		// port 2 DDR - ctk601 and gz70sp both seem to use only bit 0 to indicate either all inputs or all outputs
		if(lo) m_port_ddr[1] = BIT(dl, 0) ? 0xff : 0x00;
		break;
	case 0xfff2:
		if(hi) m_port_dr[0] = dh;
		if(lo) m_port_dr[1] = dl;
		break;
	case 0xfff4:
		if(hi) m_port_dr[2] = dh;
		if(lo) syscr_w(dl);
		break;
	}
}

void gt913_device::uart_rate_w(u8 data)
{
	// TODO: how is SCI1 baud rate actually selected?
	// gz70sp writes 0x7e to ffe4 to select 31250 baud for MIDI, which doesn't seem right
	// ACRSynth: the receiver works on whole bytes, the rate is not used
	m_sci0.brr_w(data >> 2);
	m_sci1.brr_w(data >> 2);
}

void gt913_device::uart_control_w(offs_t offset, u8 data)
{
	gt913_sci &sci = BIT(offset, 2) ? m_sci1 : m_sci0;
	/*
	upper 4 bits seem to correspond to the upper bits of SSR (Tx/Rx/error status)
	lower 4 bits seem to correspond to the upper bits of SCR (Tx/Rx IRQ enable, Tx/Rx enable(?))
	*/
	sci.ssr_w(data & 0xf0);
	sci.scr_w((data & 0x0f) << 4);
}

u8 gt913_device::uart_control_r(offs_t offset)
{
	gt913_sci &sci = BIT(offset, 2) ? m_sci1 : m_sci0;
	return (sci.ssr_r() & 0xf0) | (sci.scr_r() >> 4);
}

void gt913_device::syscr_w(u8 data)
{
	// bit 0: select address space for register-indirect access (see gt913_device::read8ib, etc)
	// bit 2: NMI active edge
	m_intc.set_nmi_edge(BIT(data, 2));
	// bit 6: software standby enable (probably)
	m_standby_pending = BIT(data, 6);

	m_syscr = data;
}

u8 gt913_device::read8ib(u32 adr)
{
	if(BIT(m_syscr, 0))
		// indirect bank disabled
		return program_read8(adr);
	else if((m_IR[0] & 0x0070) == 0)
		// indirect bank enabled, using bankh for r0
		return data_read8(adr | ((m_banknum >> 6) << 16));
	else
		// indirect bank enabled, using bankl for other regs
		return data_read8(adr | ((m_banknum & 0x3f) << 16));
}

void gt913_device::write8ib(u32 adr, u8 data)
{
	if(BIT(m_syscr, 0))
		// indirect bank disabled
		program_write8(adr, data);
	else if((m_IR[0] & 0x0070) == 0)
		// indirect bank enabled, using bankh for r0
		data_write8(adr | ((m_banknum >> 6) << 16), data);
	else
		// indirect bank enabled, using bankl for other regs
		data_write8(adr | ((m_banknum & 0x3f) << 16), data);
}

u16 gt913_device::read16ib(u32 adr)
{
	adr &= ~1;

	if(BIT(m_syscr, 0))
		// indirect bank disabled
		return program_read16(adr);
	else if((m_IR[0] & 0x0070) == 0)
		// indirect bank enabled, using bankh for r0
		return data_read16(adr | ((m_banknum >> 6) << 16));
	else
		// indirect bank enabled, using bankl for other regs
		return data_read16(adr | ((m_banknum & 0x3f) << 16));
}

void gt913_device::write16ib(u32 adr, u16 data)
{
	adr &= ~1;

	if(BIT(m_syscr, 0))
		// indirect bank disabled
		program_write16(adr, data);
	else if((m_IR[0] & 0x0070) == 0)
		// indirect bank enabled, using bankh for r0
		data_write16(adr | ((m_banknum >> 6) << 16), data);
	else
		// indirect bank enabled, using bankl for other regs
		data_write16(adr | ((m_banknum & 0x3f) << 16), data);
}

void gt913_device::irq_setup()
{
	m_CCR |= F_H;
}

void gt913_device::update_irq_filter()
{
	if(m_CCR & F_H)
		m_intc.set_filter(2, -1);
	else
		m_intc.set_filter(0, -1);
}

void gt913_device::interrupt_taken()
{
	m_intc.interrupt_taken(m_taken_irq_vector);
}

void gt913_device::internal_update(u64 current_time)
{
	u64 event_time = 0;

	add_event(event_time, m_timer0.internal_update(current_time));
	add_event(event_time, m_timer1.internal_update(current_time));
	add_event(event_time, m_sci0.internal_update(current_time));
	add_event(event_time, m_sci1.internal_update(current_time));

	recompute_bcount(event_time);
}

void gt913_device::notify_standby(int state)
{
	m_timer0.notify_standby(state);
	m_timer1.notify_standby(state);
	m_sci0.notify_standby(state);
	m_sci1.notify_standby(state);
}

#include "gt913.hxx"

} // namespace GT913Emu
