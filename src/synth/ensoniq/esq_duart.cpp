// license:BSD-3-Clause
// copyright-holders:R. Belmont, Joseph Zbiciak
//
// esq_duart.cpp
//
// ACRSynth: Motorola MC68681 DUART, after MAME src/devices/machine/mc68681.cpp
// (commit 148ff819). The register model (MR/SR/CR/ISR/IMR/ACR, RX FIFO, counter /
// timer, output port) follows MAME. The bit-level serial interface was replaced
// by byte-level timing: a byte written to THR is handed to the tx callback when
// its character time has passed, received bytes are pushed whole by the machine.
// Time is counted in CPU cycles of the host machine.
//

#include "synth/ensoniq/esqemu.h"

#include <string.h>

namespace EnsoniqEmu
{

namespace {

enum : uint8_t {
	INT_INPUT_PORT_CHANGE = 0x80,
	INT_DELTA_BREAK_B     = 0x40,
	INT_RXRDY_FFULLB      = 0x20,
	INT_TXRDYB            = 0x10,
	INT_COUNTER_READY     = 0x08,
	INT_DELTA_BREAK_A     = 0x04,
	INT_RXRDY_FFULLA      = 0x02,
	INT_TXRDYA            = 0x01
};

enum : uint8_t {
	STATUS_RECEIVED_BREAK    = 0x80,
	STATUS_FRAMING_ERROR     = 0x40,
	STATUS_PARITY_ERROR      = 0x20,
	STATUS_OVERRUN_ERROR     = 0x10,
	STATUS_TRANSMITTER_EMPTY = 0x08,
	STATUS_TRANSMITTER_READY = 0x04,
	STATUS_FIFO_FULL         = 0x02,
	STATUS_RECEIVER_READY    = 0x01
};

constexpr uint8_t MODE_RX_INT_SELECT_BIT = 0x40;
constexpr uint8_t MODE_BLOCK_ERROR = 0x20;

const int baud_rate_ACR_0[] = { 50, 110, 134, 200, 300, 600, 1200, 1050, 2400, 4800, 7200, 9600, 38400, 0, 0, 0 };
const int baud_rate_ACR_1[] = { 75, 110, 134, 150, 300, 600, 1200, 2000, 2400, 4800, 1800, 9600, 19200, 0, 0, 0 };

constexpr double NEVER = 1e300;

}

duart_device::duart_device()
	: m_cpu_clock(10000000.0)
	, m_clock(5000000)
	, m_ip3clk(0)
	, m_ip5clk(0)
	, m_now(0.0)
	, m_acr(0), m_imr(0), m_isr(0), m_opcr(0), m_opr(0), m_ipcr(0), m_ip_last_state(0), m_ivr(0x0f)
	, m_ctr(0)
	, m_half_period(false)
	, m_ct_running(false)
	, m_ct_time(NEVER)
	, m_ct_start(0.0)
	, m_overruns(0)
	, m_tx(nullptr)
	, m_tx_param(nullptr)
	, m_outport(nullptr)
	, m_outport_param(nullptr)
{
	memset(m_ch, 0, sizeof(m_ch));
}

void duart_device::start(double cpu_clock, uint32_t duart_clock, uint32_t ip3clk, uint32_t ip5clk)
{
	m_cpu_clock = cpu_clock;
	m_clock = duart_clock;
	m_ip3clk = ip3clk;
	m_ip5clk = ip5clk;
}

void duart_device::reset()
{
	m_now = 0.0;
	m_acr = 0;
	m_imr = 0;
	m_isr = 0;
	m_opcr = 0;
	m_opr = 0;
	m_ctr = 0;
	m_ipcr = 0;
	m_ivr = 0x0f;
	m_half_period = false;
	m_ct_running = false;
	m_ct_time = NEVER;
	m_overruns = 0;

	for (int ch = 0; ch < 2; ch++)
	{
		memset(&m_ch[ch], 0, sizeof(channel_t));
		write_CR(ch, 0x10); // reset MR
		write_CR(ch, 0x20); // reset Rx
		write_CR(ch, 0x30); // reset Tx
		write_CR(ch, 0x40); // reset errors
		m_ch[ch].CR = 0;
		m_ch[ch].tx_baud = 0;
	}
	m_isr = 0;
	update_outport();
}

void duart_device::update_outport()
{
	if (m_outport)
		m_outport(m_outport_param, m_opr ^ 0xff);
}

//-------------------------------------------------
//  interrupts
//-------------------------------------------------

void duart_device::set_ISR_bits(int mask)
{
	m_isr |= mask;
}

void duart_device::clear_ISR_bits(int mask)
{
	m_isr &= ~mask;
}

void duart_device::chan_update_interrupts(int ch)
{
	channel_t &c = m_ch[ch];

	switch (c.MR2 & 0xc0)
	{
	case 0x40: // automatic echo mode
	case 0xc0: // remote loopback mode
		c.SR &= ~STATUS_TRANSMITTER_READY;
		break;
	}

	if (c.SR & STATUS_TRANSMITTER_READY)
		set_ISR_bits(ch == 0 ? INT_TXRDYA : INT_TXRDYB);
	else
		clear_ISR_bits(ch == 0 ? INT_TXRDYA : INT_TXRDYB);

	const uint8_t rxbit = (c.MR1 & MODE_RX_INT_SELECT_BIT) ? STATUS_FIFO_FULL : STATUS_RECEIVER_READY;
	if (c.SR & rxbit)
		set_ISR_bits(ch == 0 ? INT_RXRDY_FFULLA : INT_RXRDY_FFULLB);
	else
		clear_ISR_bits(ch == 0 ? INT_RXRDY_FFULLA : INT_RXRDY_FFULLB);
}

//-------------------------------------------------
//  counter / timer
//-------------------------------------------------

double duart_device::ct_rate() const
{
	uint32_t rate;
	switch ((m_acr >> 4) & 3)
	{
	case 3:  rate = m_clock / 16; break; // X1/CLK / 16
	default: rate = m_clock; break;      // ACRSynth: IP2 / TxC sources treated as X1, like MAME
	}
	return rate ? static_cast<double>(rate) : 1.0;
}

void duart_device::start_ct(int count)
{
	m_ct_running = true;
	m_ct_start = m_now;
	m_ct_time = m_now + count * (m_cpu_clock / ct_rate());
}

//-------------------------------------------------
//  serial channels
//-------------------------------------------------

int duart_device::calc_baud(int ch, uint8_t data) const
{
	int baud_rate = (m_acr & 0x80) ? baud_rate_ACR_1[data & 0x0f] : baud_rate_ACR_0[data & 0x0f];
	const uint32_t ipclk = ch == 0 ? m_ip3clk : m_ip5clk;
	if ((data & 0xf) == 0xe)
		baud_rate = ipclk / 16;
	else if ((data & 0xf) == 0xf)
		baud_rate = ipclk;
	return baud_rate;
}

double duart_device::char_cycles(int ch) const
{
	const channel_t &c = m_ch[ch];
	double bits = 1.0 + ((c.MR1 & 3) + 5);         // start + data bits
	if (((c.MR1 >> 3) & 3) < 2)
		bits += 1.0;                              // parity
	switch ((c.MR2 >> 2) & 3)
	{
	case 2:  bits += 1.5; break;
	case 3:  bits += 2.0; break;
	default: bits += 1.0; break;
	}
	const int baud = c.tx_baud > 0 ? c.tx_baud : 31250; // ACRSynth: unknown clock, assume MIDI rate
	return bits * m_cpu_clock / baud;
}

void duart_device::write_CR(int ch, uint8_t data)
{
	channel_t &c = m_ch[ch];

	switch ((data >> 4) & 0x07)
	{
	case 1: // reset MR pointer
		c.MR_ptr = 0;
		break;
	case 2: // reset receiver (disable receiver and flush fifo)
		c.rx_enabled = false;
		c.SR &= ~(STATUS_RECEIVER_READY | STATUS_RECEIVED_BREAK | STATUS_FRAMING_ERROR | STATUS_PARITY_ERROR | STATUS_OVERRUN_ERROR | STATUS_FIFO_FULL);
		c.rx_fifo_read_ptr = 0;
		c.rx_fifo_write_ptr = 0;
		c.rx_fifo_num = 0;
		break;
	case 3: // reset transmitter
		c.SR &= ~(STATUS_TRANSMITTER_READY | STATUS_TRANSMITTER_EMPTY);
		clear_ISR_bits(ch == 0 ? INT_TXRDYA : INT_TXRDYB);
		c.tx_shift_busy = false;
		c.tx_data_in_buffer = false;
		c.tx_enabled = false;
		c.tx_ready_time = 0.0;
		break;
	case 4: // reset error status
		c.SR &= ~(STATUS_RECEIVED_BREAK | STATUS_FRAMING_ERROR | STATUS_PARITY_ERROR | STATUS_OVERRUN_ERROR);
		break;
	case 5: // reset channel break change interrupt
		clear_ISR_bits(ch == 0 ? INT_DELTA_BREAK_A : INT_DELTA_BREAK_B);
		break;
	default: // no command, start/stop break (not used here)
		break;
	}

	if (data & 0x01)
		c.rx_enabled = true;
	if (data & 0x02)
	{
		c.rx_enabled = false;
		c.SR &= ~STATUS_RECEIVER_READY;
	}

	if (!(c.CR & 0x04) && (data & 0x04))
	{
		c.SR |= STATUS_TRANSMITTER_READY | STATUS_TRANSMITTER_EMPTY;
		c.tx_data_in_buffer = false;
		c.tx_enabled = true;
	}
	if (data & 0x08)
	{
		c.SR &= ~(STATUS_TRANSMITTER_READY | STATUS_TRANSMITTER_EMPTY);
		c.tx_data_in_buffer = false;
		c.tx_enabled = false;
	}

	chan_update_interrupts(ch);
	c.CR = data;
}

void duart_device::write_TX(int ch, uint8_t data)
{
	channel_t &c = m_ch[ch];
	if (!(c.SR & STATUS_TRANSMITTER_READY))
		return; // transmitter not ready, data discarded (as in MAME)

	c.SR &= ~(STATUS_TRANSMITTER_READY | STATUS_TRANSMITTER_EMPTY);
	if (c.tx_shift_busy)
	{
		c.tx_data = data;
		c.tx_data_in_buffer = true;
	}
	else
	{
		const double t = char_cycles(ch);
		c.tx_shift_busy = true;
		c.tx_shift_data = data;
		c.tx_done_time = m_now + t;
		// TxRDY is not set until the end of start bit time (MAME: after the 2nd bit)
		c.tx_ready_time = m_now + 2.0 * t / 10.0;
	}
	chan_update_interrupts(ch);
}

uint8_t duart_device::read_rx_fifo(int ch)
{
	channel_t &c = m_ch[ch];
	if (c.rx_fifo_num == 0)
	{
		chan_update_interrupts(ch);
		return 0;
	}

	const uint8_t rv = c.rx_fifo[c.rx_fifo_read_ptr++];
	if (c.rx_fifo_read_ptr >= RX_FIFO_SIZE)
		c.rx_fifo_read_ptr = 0;

	c.rx_fifo_num--;
	c.SR &= ~STATUS_FIFO_FULL;
	if (!(c.MR1 & MODE_BLOCK_ERROR))
		c.SR &= ~(STATUS_RECEIVED_BREAK | STATUS_FRAMING_ERROR | STATUS_PARITY_ERROR);
	if (c.rx_fifo_num == 0)
		c.SR &= ~STATUS_RECEIVER_READY;
	chan_update_interrupts(ch);
	return rv;
}

bool duart_device::rx_byte(int ch, uint8_t data)
{
	channel_t &c = m_ch[ch];
	if (!c.rx_enabled)
		return false;

	if (c.rx_fifo_num == RX_FIFO_SIZE)
	{
		// ACRSynth: overrun, the tail entry is overwritten as in MAME
		c.SR |= STATUS_OVERRUN_ERROR;
		m_overruns++;
		c.rx_fifo_write_ptr = (c.rx_fifo_write_ptr + RX_FIFO_SIZE - 1) % RX_FIFO_SIZE;
		c.rx_fifo_num--;
	}

	c.rx_fifo[c.rx_fifo_write_ptr++] = data;
	if (c.rx_fifo_write_ptr >= RX_FIFO_SIZE)
		c.rx_fifo_write_ptr = 0;
	c.rx_fifo_num++;

	if (c.rx_fifo_num == 1)
	{
		c.SR |= STATUS_RECEIVER_READY;
		if (!(c.MR1 & MODE_BLOCK_ERROR))
			c.SR &= ~(STATUS_RECEIVED_BREAK | STATUS_FRAMING_ERROR | STATUS_PARITY_ERROR);
	}
	if (c.rx_fifo_num == RX_FIFO_SIZE)
		c.SR |= STATUS_FIFO_FULL;
	chan_update_interrupts(ch);
	return true;
}

uint8_t duart_device::read_chan_reg(int ch, int reg)
{
	channel_t &c = m_ch[ch];
	uint8_t rv = 0xff;

	switch (reg)
	{
	case 0: // MR1/MR2
		if (c.MR_ptr == 0)
		{
			rv = c.MR1;
			c.MR_ptr = 1;
		}
		else
			rv = c.MR2;
		break;
	case 1: // SR
		rv = c.SR;
		break;
	case 2: // CSR: reading this is prohibited
		break;
	case 3: // RHR
		rv = read_rx_fifo(ch);
		break;
	}
	return rv;
}

void duart_device::write_chan_reg(int ch, int reg, uint8_t data)
{
	channel_t &c = m_ch[ch];

	switch (reg)
	{
	case 0: // MR
		if (c.MR_ptr == 0)
		{
			c.MR1 = data;
			c.MR_ptr = 1;
		}
		else
			c.MR2 = data;
		chan_update_interrupts(ch);
		break;
	case 1: // CSR
		c.CSR = data;
		c.tx_baud = calc_baud(ch, data & 0xf);
		break;
	case 2: // CR
		write_CR(ch, data);
		break;
	case 3: // THR
		write_TX(ch, data);
		break;
	}
}

//-------------------------------------------------
//  time
//-------------------------------------------------

void duart_device::advance(double nCycles)
{
	const double end = m_now + nCycles;

	for (;;)
	{
		// next event
		double next = m_ct_running ? m_ct_time : NEVER;
		for (int ch = 0; ch < 2; ch++)
		{
			const channel_t &c = m_ch[ch];
			if (c.tx_ready_time > 0.0 && c.tx_ready_time < next)
				next = c.tx_ready_time;
			if (c.tx_shift_busy && c.tx_done_time < next)
				next = c.tx_done_time;
		}
		if (next > end)
			break;
		m_now = next;

		if (m_ct_running && m_ct_time <= m_now)
		{
			if (m_acr & 0x40)
			{
				// timer mode
				m_half_period = !m_half_period;
				if ((m_opcr & 0xc) == 0x4)
				{
					m_opr ^= 0x8;
					update_outport();
				}
				if (!m_half_period)
					set_ISR_bits(INT_COUNTER_READY);
				start_ct(m_ctr ? m_ctr : 1);
			}
			else
			{
				// counter mode
				if ((m_opcr & 0xc) == 0x4)
					m_opr |= 0x8;
				set_ISR_bits(INT_COUNTER_READY);
				start_ct(0xffff);
			}
		}

		for (int ch = 0; ch < 2; ch++)
		{
			channel_t &c = m_ch[ch];
			if (c.tx_ready_time > 0.0 && c.tx_ready_time <= m_now)
			{
				c.tx_ready_time = 0.0;
				if (!c.tx_data_in_buffer && c.tx_enabled)
				{
					c.SR |= STATUS_TRANSMITTER_READY;
					chan_update_interrupts(ch);
				}
			}
			if (c.tx_shift_busy && c.tx_done_time <= m_now)
			{
				const uint8_t sent = c.tx_shift_data;
				c.tx_shift_busy = false;
				if (c.tx_data_in_buffer)
				{
					// THR -> shift register, TxRDY again (one character of buffering)
					c.tx_shift_busy = true;
					c.tx_shift_data = c.tx_data;
					c.tx_data_in_buffer = false;
					c.tx_done_time = m_now + char_cycles(ch);
					c.tx_ready_time = 0.0;
					c.SR |= STATUS_TRANSMITTER_READY;
					chan_update_interrupts(ch);
				}
				else if (c.tx_enabled)
				{
					c.SR |= STATUS_TRANSMITTER_EMPTY;
					chan_update_interrupts(ch);
				}
				if (m_tx && (c.MR2 & 0xc0) != 0x80)
					m_tx(m_tx_param, ch, sent);
			}
		}
	}

	m_now = end;
}

//-------------------------------------------------
//  registers
//-------------------------------------------------

uint8_t duart_device::read(unsigned offset)
{
	offset &= 0xf;
	uint8_t r = 0xff;

	switch (offset)
	{
	case 0x00: case 0x01: case 0x02: case 0x03:
		r = read_chan_reg(0, offset & 3);
		break;

	case 0x04: // IPCR
		r = m_ipcr;
		m_ipcr &= 0x0f;
		clear_ISR_bits(INT_INPUT_PORT_CHANGE);
		break;

	case 0x05: // ISR
		r = m_isr;
		break;

	case 0x06: // CUR
	case 0x07: // CLR
	{
		uint16_t count = 0;
		if (m_ct_running && m_ct_time > m_now)
		{
			const double ticks = (m_ct_time - m_now) * ct_rate() / m_cpu_clock;
			count = ticks >= 65535.0 ? 0xffff : static_cast<uint16_t>(ticks);
		}
		r = offset == 0x06 ? (count >> 8) : (count & 0xff);
		break;
	}

	case 0x08: case 0x09: case 0x0a: case 0x0b:
		if (offset == 0x0a)
			r = 0x61; // 1X/16X test
		else
			r = read_chan_reg(1, offset & 3);
		break;

	case 0x0c: // IVR
		r = m_ivr;
		break;

	case 0x0d: // IP
		r = m_ip_last_state | 0x80;
		r |= 0x40; // ACRSynth: /IACK inactive (m_read_vector is never set on the 68681)
		break;

	case 0x0e: // start counter command
		if (m_acr & 0x40)
			m_half_period = false;
		start_ct(m_ctr ? m_ctr : 1);
		break;

	case 0x0f: // stop counter command
		if (!(m_acr & 0x40))
		{
			m_ct_running = false;
			if ((m_opcr & 0xc) == 0x4)
				m_opr &= ~0x8;
		}
		clear_ISR_bits(INT_COUNTER_READY);
		break;
	}
	return r;
}

void duart_device::write(unsigned offset, uint8_t data)
{
	offset &= 0xf;

	switch (offset)
	{
	case 0x00: case 0x01: case 0x02: case 0x03:
		write_chan_reg(0, offset & 3, data);
		break;

	case 0x04: // ACR
	{
		const uint8_t old_acr = m_acr;
		m_acr = data;
		if ((old_acr ^ data) & 0x40)
		{
			if (data & 0x40)
			{
				// entering timer mode
				m_half_period = false;
				start_ct(m_ctr ? m_ctr : 1);
			}
			else
			{
				m_ct_running = false;
			}
		}
		if ((((m_ipcr >> 4) & data) & 0x0f) != 0)
			set_ISR_bits(INT_INPUT_PORT_CHANGE);
		m_ch[0].tx_baud = calc_baud(0, m_ch[0].CSR & 0xf);
		m_ch[1].tx_baud = calc_baud(1, m_ch[1].CSR & 0xf);
		chan_update_interrupts(0);
		chan_update_interrupts(1);
		break;
	}

	case 0x05: // IMR
		m_imr = data;
		break;

	case 0x06: // CTUR
		m_ctr = (m_ctr & 0x00ff) | (data << 8);
		break;

	case 0x07: // CTLR
		m_ctr = (m_ctr & 0xff00) | data;
		break;

	case 0x08: case 0x09: case 0x0a: case 0x0b:
		write_chan_reg(1, offset & 3, data);
		break;

	case 0x0c: // IVR
		m_ivr = data;
		break;

	case 0x0d: // OPCR
		m_opcr = data;
		break;

	case 0x0e: // set output port bits
		m_opr |= data;
		update_outport();
		break;

	case 0x0f: // reset output port bits
		m_opr &= ~data;
		update_outport();
		break;
	}
}

void duart_device::ip_w(int bit, int state)
{
	const uint8_t mask = 1u << bit;
	const uint8_t newIP = (m_ip_last_state & ~mask) | (state ? mask : 0);

	if (newIP != m_ip_last_state && bit < 4)
	{
		m_ipcr &= ~0x0f;
		m_ipcr |= (newIP & 0x0f);
		m_ipcr |= (0x10 << bit);
		if (m_acr & mask)
			set_ISR_bits(INT_INPUT_PORT_CHANGE);
	}
	m_ip_last_state = newIP;
}

} // namespace EnsoniqEmu
