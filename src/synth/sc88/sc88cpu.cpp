// license:BSD-3-Clause
// copyright-holders:superctr, R. Belmont, AJR, Olivier Galibert
/***************************************************************************

    Roland SC-88 / SC-88Pro: H8/510 with the machine memory map, the gate
    array, the sub CPU HLE and the LCD stub

    ACRSynth: standalone port of MAME src/mame/roland/roland_sc88.cpp,
    roland/sc88_sub.cpp, cpu/h8500/h8510.cpp (internal map) and
    cpu/h8/h8_port.cpp (mamedev/mame commit 148ff819fe7d, see
    include/synth/sc88/sc88emu.h). The register handlers keep the MAME
    logic; the address map is decoded by hand (16-bit bus, 24-bit addresses
    in maximum mode).

***************************************************************************/

#include "synth/sc88/sc88emu.h"

#include <string.h>

namespace SC88Emu {

/***************************************************************************
    sub CPU HLE (sc88_sub.cpp)
***************************************************************************/

namespace {

constexpr u8 SOURCE_FLAGS[3] = { 0x00, 0x10, 0x20 };
constexpr int TX_RING_START = 0x24;
constexpr int TX_RING_END = 0xc0;
constexpr int TX_WRITE_PTR = 0xd5;
constexpr int TX_READ_PTR = 0xd4;

// sub CPU times in main CPU cycles (10 MHz)
constexpr u64 US = 10;

struct exclusive_block { u8 model; u8 address; u8 code; bool paged; };

constexpr exclusive_block BLOCKS[] = {
	{ 0x42, 0x00, 0x20, true }, { 0x42, 0x08, 0x28, true },
	{ 0x42, 0x20, 0x40, true }, { 0x42, 0x28, 0x48, true },
	{ 0x42, 0x21, 0x50, true }, { 0x42, 0x29, 0x58, true },
	{ 0x42, 0x40, 0x60, true }, { 0x42, 0x48, 0x68, true },
	{ 0x42, 0x50, 0x70, true }, { 0x42, 0x58, 0x78, true },
	{ 0x42, 0x41, 0x80, true }, { 0x42, 0x49, 0x88, true },
	{ 0x42, 0x51, 0x90, true }, { 0x42, 0x59, 0x98, true },
	{ 0x42, 0x22, 0xa0, true }, { 0x42, 0x2a, 0xa8, true },
	{ 0x42, 0x23, 0xb0, false }, { 0x42, 0x24, 0xb1, false }, { 0x42, 0x25, 0xb2, false },
	{ 0x42, 0x26, 0xb3, false }, { 0x42, 0x27, 0xb4, false },
	{ 0x42, 0x2b, 0xb8, true },
	{ 0x45, 0x10, 0x10, true },
};

u8 ring_advance(u8 offset, u8 count)
{
	unsigned o = unsigned(offset) + count;
	if (o >= TX_RING_END)
		o -= TX_RING_END - TX_RING_START;
	return u8(o);
}

} // anonymous namespace

void sc88_sub::reset()
{
	memset(m_dpram, 0, sizeof(m_dpram));
	memset(m_ipcm, 0, sizeof(m_ipcm));
	memset(m_ipcer, 0, sizeof(m_ipcer));
	memset(m_flags, 0, sizeof(m_flags));
	m_sem = 0x80; // ready: the sub CPU has finished its own initialisation
	m_spcon = 0;
	m_pa = m_pa_dir = m_pb = m_pb_dir = 0;
	set_int(false);

	for (source &s : m_src)
	{
		s.status = 0;
		s.data[0] = s.data[1] = 0;
		s.count = 0;
		s.sysex_size = 0;
		s.in_sysex = false;
	}
	m_queue_read = m_queue_count = 0;
	m_busy = false;
	m_deliver_time = NEVER;
	m_block_src = -1;
	m_block_size = 0;
	m_block_read = false;
	m_block_taken = NEVER;
	m_dropped = 0;

	m_dpram[TX_READ_PTR] = m_dpram[TX_WRITE_PTR] = TX_RING_START;
	m_tx_rd = TX_RING_START;
}

void sc88_sub::set_int(bool state)
{
	m_int_state = state;
	m_cpu->sub_int_w(state ? 1 : 0);
}

u8 sc88_sub::port_r()
{
	switch ((m_spcon >> 2) & 7)
	{
	case 0: return m_pa;
	case 1: return m_pa_dir;
	case 2: return m_pb;
	case 3: return m_pb_dir;
	case 4:
		// ACRSynth: switch matrix, no key pressed; the first panel scan means
		// the firmware main loop runs (the firmware never writes IPC mode 0xd8)
		m_host_ready = true;
		return 0xff;
	default: return 0xff;
	}
}

void sc88_sub::port_w(u8 data)
{
	switch ((m_spcon >> 2) & 7)
	{
	case 0: m_pa = data; break;
	case 1: m_pa_dir = data; break;
	case 2: m_pb = data; break;
	case 3: m_pb_dir = data; break;
	default: break;
	}
}

void sc88_sub::reset_w(int state)
{
	if (m_in_reset == !state)
		return;
	m_in_reset = !state;
	if (m_in_reset)
		reset();
}

u8 sc88_sub::read(offs_t offset)
{
	offset &= 0xff;
	if (offset < 0xd8)
	{
		m_flags[offset >> 3] &= ~(1 << (offset & 7));
		if (offset < m_block_size)
			m_block_read = true;
		return m_dpram[offset];
	}
	if (offset < 0xdc)
		return m_ipcm[offset & 3];
	if (offset < 0xe0)
	{
		const u8 data = m_ipcer[offset & 3];
		m_ipcer[offset & 3] = 0;
		if (offset == 0xdc && m_int_state)
		{
			if (m_block_src >= 0 && m_block_taken == NEVER)
				m_block_taken = m_cpu->total_cycles();
			// the message has been taken; the next one may follow
			set_int(false);
			m_deliver_time = m_cpu->total_cycles() + 20 * US;
		}
		return data;
	}
	if (offset < 0xfb)
		return m_flags[offset - 0xe0];
	if (offset == 0xfd)
		return m_sem;
	if (offset == 0xfe)
		return port_r();
	if (offset == 0xff)
		return m_spcon;
	return 0xff;
}

void sc88_sub::write(offs_t offset, u8 data)
{
	offset &= 0xff;
	if (offset < 0xd8)
	{
		m_dpram[offset] = data;
		m_flags[offset >> 3] |= 1 << (offset & 7);
		if (offset == TX_WRITE_PTR)
			tx_drain();
		return;
	}

	if (offset < 0xdc)
	{
		m_ipcm[offset & 3] = data;
		if (offset == 0xd8)
		{
			m_sem &= 0x7f;
			m_host_ready = true;
		}
	}
	else if (offset == 0xfd)
	{
		const u8 bit = 1 << (data & 7);
		if (BIT(data, 7))
			m_sem |= bit;
		else
		{
			m_sem &= ~bit;
			if (int(data & 7) == m_block_src)
				m_block_src = -1;
		}
		if (!m_busy && m_queue_count)
			m_deliver_time = m_cpu->total_cycles() + 20 * US;
	}
	else if (offset == 0xfe)
		port_w(data);
	else if (offset == 0xff)
		m_spcon = data;
}

void sc88_sub::midi_byte(int src, u8 data)
{
	source &s = m_src[src];

	if (data >= 0xf8)
		return; // system realtime

	if (data >= 0x80)
	{
		if (s.in_sysex)
		{
			if (data == 0xf7)
			{
				s.sysex[s.sysex_size++] = data;
				send_sysex(src, s);
			}
			s.in_sysex = false;
			s.sysex_size = 0;
		}
		if (data == 0xf0)
		{
			s.in_sysex = true;
			s.status = 0;
		}
		else if (data < 0xf0)
		{
			s.status = data;
			s.count = 0;
		}
		else
			s.status = 0; // other system common messages cancel running status
		return;
	}

	if (s.in_sysex)
	{
		// ACRSynth: one byte stays free for the F7
		if (s.sysex_size < MAX_EXCLUSIVE + 7)
			s.sysex[s.sysex_size++] = data;
		return;
	}
	if (s.status == 0)
		return;

	s.data[s.count++] = data;
	const int type = s.status >> 4;
	const int length = (type == 0xc || type == 0xd) ? 1 : 2;
	if (s.count < length)
		return;
	s.count = 0;

	queue(u8(type - 7), (s.status & 0x0f) | SOURCE_FLAGS[src], s.data[0], (length == 2) ? s.data[1] : 0);
}

// s.sysex holds the bytes after F0, ending with F7
void sc88_sub::send_sysex(int src, source &s)
{
	const u8 *x = s.sysex;
	const unsigned size = s.sysex_size;
	u8 code;
	u8 chan = 0;
	u8 request = 0;
	if (size >= 8 && x[0] == 0x41 && (x[2] == 0x42 || x[2] == 0x45) && (x[3] == 0x12 || x[3] == 0x11))
	{
		const exclusive_block *block = nullptr;
		for (const exclusive_block &b : BLOCKS)
			if (b.model == x[2] && b.address == x[4] && (b.paged || (x[5] & 0xf0) == 0))
				block = &b;
		if (!block)
			return;
		code = block->code + (block->paged ? (x[5] >> 4) : 0);
		chan = x[5] & 0x0f;
		request = (x[3] == 0x11) ? 0x80 : 0x00;
	}
	else if (size >= 5 && x[0] == 0x7e)
		code = 0xee;
	else if (size >= 5 && x[0] == 0x7f)
		code = 0xef;
	else
		return;

	if (size > MAX_EXCLUSIVE)
		return;

	// long messages are split into blocks the main CPU reassembles; the
	// length counts the bytes up to the checksum, not the F7
	const unsigned total = size - 1;
	for (unsigned pos = 0; pos < total; pos += BLOCK_SIZE)
	{
		const unsigned len = total - pos < unsigned(BLOCK_SIZE) ? total - pos : unsigned(BLOCK_SIZE);
		const bool more = pos + len < total;
		queue(pos ? 0xe7 : code, SOURCE_FLAGS[src] | 0x80 | (more ? 0x40 : 0) | chan,
				u8(len) | (pos ? 0 : request), 0, x + pos, len);
	}
}

void sc88_sub::queue(u8 code, u8 flags, u8 d1, u8 d2, const u8 *block, unsigned size)
{
	if (m_queue_count == QUEUE_SIZE)
	{
		m_dropped++;   // ACRSynth: fixed queue full
		return;
	}
	message &m = m_queue[(m_queue_read + m_queue_count) % QUEUE_SIZE];
	m.code = code;
	m.flags = flags;
	m.d1 = d1;
	m.d2 = d2;
	m.block_size = u8(size);
	if (size)
		memcpy(m.block, block, size);
	m_queue_count++;
	if (!m_busy)
		deliver();
}

void sc88_sub::deliver()
{
	if (m_busy || !m_queue_count)
		return;

	message &m = m_queue[m_queue_read];
	const int src = (m.flags >> 4) & 3;
	if (m.block_size)
	{
		const u64 now = m_cpu->total_cycles();
		// a block the main CPU took but never read was dropped (its buffer pool was empty)
		if (m_block_src >= 0 && !m_block_read && m_block_taken != NEVER && now - m_block_taken >= 1000 * US)
		{
			m_sem &= ~(1 << m_block_src);
			m_block_src = -1;
		}

		// the previous block of this source must have been consumed
		if (BIT(m_sem, src))
		{
			m_deliver_time = now + 100 * US;
			return;
		}
		memcpy(m_dpram, m.block, m.block_size);
		m_sem |= 1 << src;
		m_block_src = src;
		m_block_size = m.block_size;
		m_block_read = false;
		m_block_taken = NEVER;
	}

	m_ipcer[0] = m.code;
	m_ipcer[1] = m.flags;
	m_ipcer[2] = m.d1;
	m_ipcer[3] = m.d2;
	m_queue_read = (m_queue_read + 1) % QUEUE_SIZE;
	m_queue_count--;
	m_busy = true;
	set_int(true);
}

void sc88_sub::run_timers(u64 now)
{
	// deliver_timer()
	if (m_deliver_time <= now)
	{
		m_deliver_time = NEVER;
		m_busy = false;
		deliver();
	}
}

// ACRSynth: tx_timer() without the serial line: the packets the main CPU
// put in the ring are sent (dropped) at once
void sc88_sub::tx_drain()
{
	for (int guard = 0; m_tx_rd != m_dpram[TX_WRITE_PTR] && guard < 64; guard++)
	{
		const u8 left = m_dpram[m_tx_rd];
		m_tx_rd = ring_advance(m_tx_rd, u8((left + 4) & ~3));
		m_dpram[TX_READ_PTR] = m_tx_rd;
	}
}

/***************************************************************************
    H8/510 with the SC-88 map
***************************************************************************/

sc88_device::sc88_device(model_t model, const u8 *prog, const u8 *wave) :
	h8500_mcu(4),      // mode 4: expanded maximum mode, 16-bit bus
	m_model(model),
	m_prog(prog),
	m_prog_size(model == MODEL_SC88PRO ? 0x100000 : 0x80000),
	m_intc(this, h8510_intc_irq_vectors, 4, h8510_intc_vector_to_slot, 0x0f),
	m_adc(this, &m_intc, 60),
	m_frt1(this, &m_intc, 40),
	m_frt2(this, &m_intc, 44),
	m_tmr(this, &m_intc, 48, 49, 50),
	m_sci0(this, &m_intc, 52, 53, 54, 55),
	m_sci1(this, &m_intc, 56, 57, 58, 59),
	m_watchdog(this, &m_intc, 33),
	m_sub(this)
{
	// wave ROM regions of the XP (xp_rom_map, pro_xp_rom_map): one chip per 16 MB
	if (model == MODEL_SC88PRO)
	{
		for (int chip = 0; chip < 5; chip++)
			for (int mb = 0; mb < 4; mb++)
				m_xp.set_wave_region(chip * 16 + mb, wave + (u32(chip * 4 + mb) << 20));
	}
	else
	{
		for (int chip = 0; chip < 4; chip++)
			for (int mb = 0; mb < 2; mb++)
				m_xp.set_wave_region(chip * 16 + mb, wave + (u32(chip * 2 + mb) << 20));
	}
	m_xp.set_int_callback(xp_int_cb, this);
	m_xp.set_frame_callback(xp_frame_cb, this);
	if (model == MODEL_SC88PRO)
	{
		// the EFX send leaves on port B; TRS0 comes back on port A
		m_xp.set_port_out_callback(lsp_serial_w, this);
		m_xp.set_port_a_in_callback(lsp_serial_r, this);
	}

	reset();
}

void sc88_device::reset()
{
	h8500_device::reset();

	m_unmapped = 0;
	m_unmapped_adr = 0;

	memset(m_nvram, 0, sizeof(m_nvram));   // nvram_device::DEFAULT_ALL_0

	// h8_port_device (ddr, mask) of the H8/510
	for (int i = 0; i != PORT_COUNT; i++)
	{
		m_port_ddr[i] = i == 7 ? 0x00 : 0xff;
		m_port_dr[i] = 0;
		m_port_mask[i] = i == 6 ? 0xf0 : 0x00;
		m_port_last[i] = 0xffff;   // m_last_output = -1
	}

	// machine_reset()
	memset(m_ga_regs, 0, sizeof(m_ga_regs));
	m_ga_int_mask = 0xff;
	m_ga_int_pending = 0;
	m_lcd_fifo_count = 0;
	m_lcd_command_pending = false;
	m_lcd_time = NEVER;
	m_xp_int = false;
	m_lsp_mute = true;

	memset(m_lcd_ddram, ' ', sizeof(m_lcd_ddram));
	m_lcd_ac = 0;
	m_lcd_cg = false;
	for (auto &line : m_lcd_text)
	{
		memset(line, ' ', 40);
		line[40] = 0;
	}

	m_midi_read = m_midi_write = 0;
	m_midi_next = 0;

	m_intc.reset();
	m_adc.reset();
	m_frt1.reset();
	m_frt2.reset();
	m_tmr.reset();
	m_sci0.reset();
	m_sci1.reset();
	m_watchdog.reset();
	m_sub.reset();
	m_xp.reset();
	m_lsp.reset();

	m_xp_done = 0;
	m_snd_count = 0;
	ga_int_update();
}

/* scheduling */

void sc88_device::xp_sync()
{
	// XP cycles = CPU cycles * 8.192 / 10
	const u64 target = total_cycles() * 512 / 625;
	if (target > m_xp_done)
	{
		m_xp.run_cycles(target - m_xp_done);
		m_xp_done = target;
	}
}

u64 sc88_device::next_event() const
{
	u64 t = m_lcd_time;
	if (m_sub.next_event() < t)
		t = m_sub.next_event();
	if (midi_pending() && m_midi_next < t)
		t = m_midi_next;
	return t;
}

void sc88_device::run_events()
{
	const u64 now = total_cycles();

	// lcd_done()
	if (m_lcd_time <= now)
	{
		m_lcd_time = NEVER;
		m_ga_int_pending |= 1;
		ga_int_update();
	}

	m_sub.run_timers(now);

	// ACRSynth: MIDI IN A, one byte per MIDI byte time
	while (midi_pending() && m_midi_next <= now)
	{
		const u8 b = m_midi[m_midi_read];
		m_midi_read = (m_midi_read + 1) & (MIDI_QUEUE - 1);
		m_midi_next += MIDI_BYTE_CYCLES;
		m_sub.midi_byte(0, b);
	}
}

void sc88_device::run_until(u64 target_cycle)
{
	while (total_cycles() < target_cycle)
	{
		run_events();
		u64 end = total_cycles() + SLICE;
		if (end > target_cycle)
			end = target_cycle;
		const u64 ev = next_event();
		if (ev < end && ev > total_cycles())
			end = ev;

		u64 chunk = end - total_cycles();
		m_slice = m_icount = int(chunk);
		if (m_suspended || m_illegal)
		{
			// ACRSynth: stopped CPU, only the peripherals' events run
			m_icount = 0;
			internal_update(total_cycles());
		}
		else
			execute_run();
		m_total_base += u64(m_slice);
		m_slice = 0;
		m_icount = 0;

		xp_sync();
	}
	run_events();
}

void sc88_device::run_samples(unsigned n)
{
	if (n > MAX_SAMPLES)
		n = MAX_SAMPLES;
	// one frame = 256 XP cycles = 312.5 CPU cycles with 64 voices
	for (int guard = 0; m_snd_count < n && guard < 64; guard++)
		run_until(total_cycles() + u64(n - m_snd_count) * 313 + 1);
}

void sc88_device::take_samples(unsigned n)
{
	if (n >= m_snd_count)
	{
		m_snd_count = 0;
		return;
	}
	memmove(m_snd_buf, m_snd_buf + 2 * n, sizeof(s32) * 2 * (m_snd_count - n));
	m_snd_count -= n;
}

bool sc88_device::midi_in(u8 data)
{
	if (midi_pending() == MIDI_QUEUE - 1)
		return false;
	if (!midi_pending() && m_midi_next < total_cycles())
		m_midi_next = total_cycles();
	m_midi[m_midi_write] = data;
	m_midi_write = (m_midi_write + 1) & (MIDI_QUEUE - 1);
	return true;
}

/* XP and LSP connections (roland_sc88_state) */

void sc88_device::xp_int_cb(void *ctx, int state)
{
	sc88_device *self = static_cast<sc88_device *>(ctx);
	self->m_xp_int = state != 0;
	self->m_intc.set_input(1, state != 0);
}

// ACRSynth: sound_stream_update(): one DAC on SDOC (OUTPUT 1), the frame
// half picking left or right; the Pro adds OUTPUT 2 on SDOD
void sc88_device::xp_frame_cb(void *ctx, int)
{
	sc88_device *self = static_cast<sc88_device *>(ctx);
	if (self->m_snd_count >= MAX_SAMPLES)
		return;
	s32 l = self->m_xp.port_word(roland_xp_device::PORT_C, 0);
	s32 r = self->m_xp.port_word(roland_xp_device::PORT_C, 1);
	if (self->m_model == MODEL_SC88PRO)
	{
		l += self->m_xp.port_word(roland_xp_device::PORT_D, 0);
		r += self->m_xp.port_word(roland_xp_device::PORT_D, 1);
	}
	s32 *out = self->m_snd_buf + 2 * self->m_snd_count++;
	out[0] = l;
	out[1] = r;
}

void sc88_device::lsp_serial_w(void *ctx, int port, u32 data)
{
	sc88_device *self = static_cast<sc88_device *>(ctx);
	if ((port >> 1) != roland_xp_device::PORT_B)
		return;
	self->m_lsp.ser_w(port & 1, s32(data));
	if (port & 1)
		self->m_lsp.run_once();
}

u32 sc88_device::lsp_serial_r(void *ctx, int strobe)
{
	sc88_device *self = static_cast<sc88_device *>(ctx);
	return self->m_lsp_mute ? 0 : u32(-(self->m_lsp.ser_r(strobe & 1) >> 8));
}

/* gate array */

void sc88_device::ga_int_update()
{
	m_intc.set_input(0, (m_ga_int_pending & ~m_ga_int_mask) != 0);
}

u8 sc88_device::ga_r(offs_t offset)
{
	offset &= 0xff;
	u8 data = m_ga_regs[offset];
	if (offset == 0x04)
	{
		const u8 active = m_ga_int_pending & ~m_ga_int_mask;
		data = 0;
		for (int source = 0; source < 8 && !data; source++)
			if (BIT(active, source))
			{
				data = u8(source + 1);
				m_ga_int_pending &= ~(1 << source);
				ga_int_update();
			}
	}
	return data;
}

void sc88_device::ga_w(offs_t offset, u8 data)
{
	offset &= 0xff;
	m_ga_regs[offset] = data;
	switch (offset)
	{
	case 0x05:
		m_ga_int_mask = data;
		ga_int_update();
		break;
	case 0x1e:
	{
		int bytes = m_lcd_fifo_count;
		if (m_lcd_command_pending)
		{
			lcd_write(false, m_ga_regs[0x1f]);
			bytes++;
		}
		for (int i = 0; i < m_lcd_fifo_count; i++)
			lcd_write(true, m_lcd_fifo[i]);
		m_lcd_command_pending = false;
		m_lcd_fifo_count = 0;
		m_lcd_time = total_cycles() + u64(40 * (bytes + 1)) * 10;
		break;
	}
	case 0x1f:
		m_lcd_command_pending = true;
		break;
	case 0x20: case 0x21: case 0x22: case 0x23: case 0x24: case 0x25:
	case 0x26: case 0x27: case 0x28: case 0x29: case 0x2a: case 0x2b: case 0x2c:
		if (m_lcd_fifo_count < 13)
			m_lcd_fifo[m_lcd_fifo_count++] = data;
		break;
	default:
		break;   // 00/01: front panel LEDs (dropped)
	}
}

// ACRSynth: HD44780 stub (2 x 40), never busy, keeps the DDRAM text
void sc88_device::lcd_write(bool rs, u8 data)
{
	if (!rs)
	{
		if (data & 0x80)
		{
			m_lcd_ac = data & 0x7f;
			m_lcd_cg = false;
		}
		else if (data & 0x40)
		{
			m_lcd_ac = data & 0x3f;
			m_lcd_cg = true;
		}
		else if (data == 0x01)
		{
			memset(m_lcd_ddram, ' ', sizeof(m_lcd_ddram));
			m_lcd_ac = 0;
			m_lcd_cg = false;
		}
		else if ((data & 0xfe) == 0x02)
		{
			m_lcd_ac = 0;
			m_lcd_cg = false;
		}
		return;
	}

	if (m_lcd_cg)
	{
		m_lcd_ac = (m_lcd_ac + 1) & 0x3f;
		return;
	}
	const u8 a = m_lcd_ac & 0x7f;
	m_lcd_ddram[a] = data;
	// two line mode: 00-27 and 40-67
	if (a == 0x27)
		m_lcd_ac = 0x40;
	else if (a >= 0x67)
		m_lcd_ac = 0x00;
	else
		m_lcd_ac = a + 1;

	const int line = a >= 0x40 ? 1 : 0;
	const int pos = a - (line ? 0x40 : 0);
	if (pos < 40)
		m_lcd_text[line][pos] = data >= 0x20 && data < 0x7f ? char(data) : ' ';
}

/* program space (main_map / sc88pro_map + h8510_device::internal_map) */

u8 sc88_device::program_read8(u32 adr)
{
	adr &= 0xffffff;
	if (adr < 0x10000)
	{
		if (adr >= 0xfe80 && adr < 0xff20)
		{
			bool hit;
			const u8 v = io_read8(adr, hit);
			if (hit)
				return v;
		}
		if (m_model == MODEL_SC88 && adr >= 0x8000)
			return m_nvram[adr];   // ram_alias_r
		return m_prog[adr];
	}

	if (m_model == MODEL_SC88)
	{
		if (adr < 0x80000)
			return m_prog[adr];
		if (adr < 0x90000)
			return m_nvram[adr - 0x80000];
		if (adr >= 0xe0000 && adr < 0xe4000)
		{
			xp_sync();
			const u16 w = m_xp.read((adr - 0xe0000) >> 1);
			return adr & 1 ? u8(w) : u8(w >> 8);
		}
		if (adr >= 0xe8000 && adr < 0xf0000)
			return m_nvram[0x8000 + (adr - 0xe8000)];
		if (adr >= 0xf0000 && adr < 0xf0100)
			return m_sub.read(adr - 0xf0000);
		if (adr >= 0xfc100 && adr < 0xfc200)
			return ga_r(adr - 0xfc100);
	}
	else
	{
		if (adr < 0x100000)
			return m_prog[adr];
		if (adr >= 0xc00000 && adr < 0xc10000)
			return m_nvram[adr - 0xc00000];
		if (adr >= 0xc80000 && adr < 0xc84000)
		{
			xp_sync();
			const u16 w = m_xp.read((adr - 0xc80000) >> 1);
			return adr & 1 ? u8(w) : u8(w >> 8);
		}
		if (adr >= 0xe00000 && adr < 0xe00100)
			return m_sub.read(adr - 0xe00000);
		if (adr >= 0xefc100 && adr < 0xefc200)
			return ga_r(adr - 0xefc100);
		if (adr >= 0xf00000 && adr < 0xf00100)
		{
			xp_sync();
			return m_lsp.host_r(adr & 0x0f);
		}
	}
	m_unmapped++;
	m_unmapped_adr = adr;
	return 0;
}

void sc88_device::program_write8(u32 adr, u8 data)
{
	adr &= 0xffffff;
	if (adr < 0x10000)
	{
		if (adr >= 0xfe80 && adr < 0xff20 && io_write8(adr, data))
			return;
		if (m_model == MODEL_SC88 && adr >= 0x8000)
		{
			m_nvram[adr] = data;   // ram_alias_w
			return;
		}
		return;   // ROM
	}

	if (m_model == MODEL_SC88)
	{
		if (adr < 0x80000)
			return;   // ROM
		if (adr < 0x90000)
		{
			m_nvram[adr - 0x80000] = data;
			return;
		}
		if (adr >= 0xe0000 && adr < 0xe4000)
		{
			// 16-bit device: the byte travels in its lane
			xp_sync();
			m_xp.write((adr - 0xe0000) >> 1, adr & 1 ? u16(data) : u16(data << 8));
			return;
		}
		if (adr >= 0xe8000 && adr < 0xf0000)
		{
			m_nvram[0x8000 + (adr - 0xe8000)] = data;
			return;
		}
		if (adr >= 0xf0000 && adr < 0xf0100)
		{
			m_sub.write(adr - 0xf0000, data);
			return;
		}
		if (adr >= 0xfc100 && adr < 0xfc200)
		{
			ga_w(adr - 0xfc100, data);
			return;
		}
	}
	else
	{
		if (adr < 0x100000)
			return;   // ROM
		if (adr >= 0xc00000 && adr < 0xc10000)
		{
			m_nvram[adr - 0xc00000] = data;
			return;
		}
		if (adr >= 0xc80000 && adr < 0xc84000)
		{
			xp_sync();
			m_xp.write((adr - 0xc80000) >> 1, adr & 1 ? u16(data) : u16(data << 8));
			return;
		}
		if (adr >= 0xe00000 && adr < 0xe00100)
		{
			m_sub.write(adr - 0xe00000, data);
			return;
		}
		if (adr >= 0xefc100 && adr < 0xefc200)
		{
			ga_w(adr - 0xefc100, data);
			return;
		}
		if (adr >= 0xf00000 && adr < 0xf00100)
		{
			xp_sync();
			m_lsp.host_w(adr & 0x0f, data);
			return;
		}
	}
	m_unmapped++;
	m_unmapped_adr = adr;
}

u16 sc88_device::program_read16(u32 adr)
{
	adr &= 0xffffff;
	if (adr == 0xff10)
		return m_watchdog.wd_r();
	const u32 xp_base = m_model == MODEL_SC88PRO ? 0xc80000 : 0xe0000;
	if (adr >= xp_base && adr < xp_base + 0x4000)
	{
		xp_sync();
		return m_xp.read((adr - xp_base) >> 1);
	}
	// memory and the 8-bit handlers: two byte accesses, big endian
	return u16((program_read8(adr) << 8) | program_read8(adr + 1));
}

void sc88_device::program_write16(u32 adr, u16 data)
{
	adr &= 0xffffff;
	if (adr == 0xff10)
	{
		m_watchdog.wd_w(data);
		return;
	}
	const u32 xp_base = m_model == MODEL_SC88PRO ? 0xc80000 : 0xe0000;
	if (adr >= xp_base && adr < xp_base + 0x4000)
	{
		xp_sync();
		m_xp.write((adr - xp_base) >> 1, data);
		return;
	}
	program_write8(adr, u8(data >> 8));
	program_write8(adr + 1, u8(data));
}

/* on-chip registers (h8510_device::internal_map) */

u8 sc88_device::io_read8(u32 adr, bool &hit)
{
	hit = true;
	switch (adr & 0xffff)
	{
	case 0xfe80: case 0xfe81: case 0xfe84: case 0xfe85:
	case 0xfe88: case 0xfe89: case 0xfe8d:
		return 0xff;   // DDR (h8_port_device::ff_r)
	case 0xfe82: return port_r(0);
	case 0xfe83: return port_r(1);
	case 0xfe86: return port_r(2);
	case 0xfe87: return port_r(3);
	case 0xfe8a: return port_r(4);
	case 0xfe8b: return port_r(5);
	case 0xfe8e: return port_r(6);
	case 0xfe8f: return port_r(7);

	case 0xfe90: case 0xfe91: case 0xfe92: case 0xfe93:
	case 0xfe94: case 0xfe95: case 0xfe96: case 0xfe97:
		return m_adc.addr8_r(adr & 7);
	case 0xfe98: return m_adc.adcsr_r();
	case 0xfe99: return m_adc.adcr_r();

	case 0xfea0: return m_frt1.tcr_r();
	case 0xfea1: return m_frt1.tsr_r();
	case 0xfea2: case 0xfea3: return m_frt1.frc8_r(adr & 1);
	case 0xfea4: case 0xfea5: return m_frt1.ocra8_r(adr & 1);
	case 0xfea6: case 0xfea7: return m_frt1.ocrb8_r(adr & 1);
	case 0xfea8: case 0xfea9: return m_frt1.icr8_r(adr & 1);
	case 0xfeb0: return m_frt2.tcr_r();
	case 0xfeb1: return m_frt2.tsr_r();
	case 0xfeb2: case 0xfeb3: return m_frt2.frc8_r(adr & 1);
	case 0xfeb4: case 0xfeb5: return m_frt2.ocra8_r(adr & 1);
	case 0xfeb6: case 0xfeb7: return m_frt2.ocrb8_r(adr & 1);
	case 0xfeb8: case 0xfeb9: return m_frt2.icr8_r(adr & 1);

	case 0xfec0: return m_tmr.tcr_r();
	case 0xfec1: return m_tmr.tcsr_r();
	case 0xfec2: case 0xfec3: return m_tmr.tcor_r(adr & 1);
	case 0xfec4: return m_tmr.tcnt_r();

	case 0xfec8: return m_sci0.smr_r();
	case 0xfec9: return m_sci0.brr_r();
	case 0xfeca: return m_sci0.scr_r();
	case 0xfecb: return m_sci0.tdr_r();
	case 0xfecc: return m_sci0.ssr_r();
	case 0xfecd: return m_sci0.rdr_r();
	case 0xfed0: return m_sci1.smr_r();
	case 0xfed1: return m_sci1.brr_r();
	case 0xfed2: return m_sci1.scr_r();
	case 0xfed3: return m_sci1.tdr_r();
	case 0xfed4: return m_sci1.ssr_r();
	case 0xfed5: return m_sci1.rdr_r();

	case 0xff00: case 0xff01: case 0xff02: case 0xff03:
		return m_intc.ipr_r(adr & 3);
	case 0xff08: case 0xff09: case 0xff0a: case 0xff0b:
		return m_intc.dte_r(adr & 3);
	case 0xff10: return u8(m_watchdog.wd_r() >> 8);
	case 0xff11: return u8(m_watchdog.wd_r());
	case 0xff1c: return m_intc.nmicr_r();
	case 0xff1d: return m_intc.irqcr_r();
	}
	hit = false;   // not decoded on chip: the machine map answers
	return 0;
}

bool sc88_device::io_write8(u32 adr, u8 data)
{
	switch (adr & 0xffff)
	{
	case 0xfe80: port_ddr_w(0, data); return true;
	case 0xfe81: port_ddr_w(1, data); return true;
	case 0xfe82: port_dr_w(0, data); return true;
	case 0xfe83: port_dr_w(1, data); return true;
	case 0xfe84: port_ddr_w(2, data); return true;
	case 0xfe85: port_ddr_w(3, data); return true;
	case 0xfe86: port_dr_w(2, data); return true;
	case 0xfe87: port_dr_w(3, data); return true;
	case 0xfe88: port_ddr_w(4, data); return true;
	case 0xfe89: port_ddr_w(5, data); return true;
	case 0xfe8a: port_dr_w(4, data); return true;
	case 0xfe8b: port_dr_w(5, data); return true;
	case 0xfe8d: port_ddr_w(7, data); return true;
	case 0xfe8e: port_dr_w(6, data); return true;
	case 0xfe8f: port_dr_w(7, data); return true;

	case 0xfe90: case 0xfe91: case 0xfe92: case 0xfe93:
	case 0xfe94: case 0xfe95: case 0xfe96: case 0xfe97:
		return true;   // ADDR is read only
	case 0xfe98: m_adc.adcsr_w(data); return true;
	case 0xfe99: m_adc.adcr_w(data); return true;

	case 0xfea0: m_frt1.tcr_w(data); return true;
	case 0xfea1: m_frt1.tsr_w(data); return true;
	case 0xfea2: case 0xfea3: m_frt1.frc8_w(adr & 1, data); return true;
	case 0xfea4: case 0xfea5: m_frt1.ocra8_w(adr & 1, data); return true;
	case 0xfea6: case 0xfea7: m_frt1.ocrb8_w(adr & 1, data); return true;
	case 0xfeb0: m_frt2.tcr_w(data); return true;
	case 0xfeb1: m_frt2.tsr_w(data); return true;
	case 0xfeb2: case 0xfeb3: m_frt2.frc8_w(adr & 1, data); return true;
	case 0xfeb4: case 0xfeb5: m_frt2.ocra8_w(adr & 1, data); return true;
	case 0xfeb6: case 0xfeb7: m_frt2.ocrb8_w(adr & 1, data); return true;
	case 0xfea8: case 0xfea9: case 0xfeb8: case 0xfeb9:
		return true;   // ICR is read only

	case 0xfec0: m_tmr.tcr_w(data); return true;
	case 0xfec1: m_tmr.tcsr_w(data); return true;
	case 0xfec2: case 0xfec3: m_tmr.tcor_w(adr & 1, data); return true;
	case 0xfec4: m_tmr.tcnt_w(data); return true;

	case 0xfec8: m_sci0.smr_w(data); return true;
	case 0xfec9: m_sci0.brr_w(data); return true;
	case 0xfeca: m_sci0.scr_w(data); return true;
	case 0xfecb: m_sci0.tdr_w(data); return true;
	case 0xfecc: m_sci0.ssr_w(data); return true;
	case 0xfecd: return true;
	case 0xfed0: m_sci1.smr_w(data); return true;
	case 0xfed1: m_sci1.brr_w(data); return true;
	case 0xfed2: m_sci1.scr_w(data); return true;
	case 0xfed3: m_sci1.tdr_w(data); return true;
	case 0xfed4: m_sci1.ssr_w(data); return true;
	case 0xfed5: return true;

	case 0xff00: case 0xff01: case 0xff02: case 0xff03:
		m_intc.ipr_w(adr & 3, data); return true;
	case 0xff08: case 0xff09: case 0xff0a: case 0xff0b:
		m_intc.dte_w(adr & 3, data); return true;
	case 0xff10: case 0xff11:
		return true;   // watchdog: byte writes are ignored (wd_w needs a word)
	case 0xff1c: m_intc.nmicr_w(data); return true;
	case 0xff1d: m_intc.irqcr_w(data); return true;
	}
	return false;
}

/* I/O ports (h8_port.cpp) */

u8 sc88_device::port_r(int port)
{
	const u8 mask = m_port_mask[port], ddr = m_port_ddr[port];
	u8 res = mask | (m_port_dr[port] & ddr);
	if ((ddr & ~mask) != u8(~mask))
		res |= machine_port_r(port) & ~ddr;
	return res;
}

void sc88_device::port_dr_w(int port, u8 data)
{
	m_port_dr[port] = data;
	port_output(port);
}

void sc88_device::port_ddr_w(int port, u8 data)
{
	m_port_ddr[port] = data;
	port_output(port);
}

void sc88_device::port_output(int port)
{
	const u8 mask = m_port_mask[port];
	const u8 data = (m_port_dr[port] | ~m_port_ddr[port]) & ~mask;
	const u8 ddr = m_port_ddr[port] & ~mask;
	const u16 res = u16(ddr << 8 | data);
	if (res != m_port_last[port])
	{
		m_port_last[port] = res;
		machine_port_w(port, data);
	}
}

/* machine (roland_sc88_state) */

u8 sc88_device::machine_port_r(int port)
{
	switch (port)
	{
	case 3: return 0xff;   // port4_r
	case 4: return 0x2d;   // port5_r
	case 7:                // port8_r: the IRQ1 pin of the XP read back
		xp_sync();
		return m_xp_int ? 0xfd : 0xff;
	default: return 0xff;  // h8500_device::port_default_r
	}
}

void sc88_device::machine_port_w(int port, u8 data)
{
	if (port == 3)   // port4_w: bit 0 = sub CPU reset (active low)
		m_sub.reset_w(BIT(data, 0));
	else if (port == 2 && m_model == MODEL_SC88PRO)   // lsp_mute_w
		m_lsp_mute = !BIT(data, 7);
}

u16 sc88_device::machine_adc_r(int channel)
{
	// AN0 = backup battery (battery_r), AN1-AN3 = COMPUTER switch at MIDI
	return channel == 0 ? 0x2a0 : 0;
}

/* CPU interface (h8510.cpp) */

void sc88_device::interrupt_taken()
{
	m_intc.interrupt_taken(m_taken_irq_vector);
}

void sc88_device::update_irq_filter()
{
	m_intc.set_filter((m_sr & (SR_I2 | SR_I1 | SR_I0)) >> 8);
}

void sc88_device::irq_setup()
{
	m_sr &= ~(SR_T | SR_I2 | SR_I1 | SR_I0);
	m_sr |= (m_taken_irq_level < 7 ? m_taken_irq_level : 7) << 8;
}

void sc88_device::internal_update(u64 current_time)
{
	u64 event_time = 0;

	add_event(event_time, m_adc.internal_update(current_time));
	add_event(event_time, m_frt1.internal_update(current_time));
	add_event(event_time, m_frt2.internal_update(current_time));
	add_event(event_time, m_tmr.internal_update(current_time));
	add_event(event_time, m_sci0.internal_update(current_time));
	add_event(event_time, m_sci1.internal_update(current_time));
	add_event(event_time, m_watchdog.internal_update(current_time));

	recompute_bcount(event_time);
}

void sc88_device::notify_standby(int state)
{
	m_adc.notify_standby(state);
	m_frt1.notify_standby(state);
	m_frt2.notify_standby(state);
	m_tmr.notify_standby(state);
	m_sci0.notify_standby(state);
	m_sci1.notify_standby(state);
	m_watchdog.notify_standby(state);
}

} // namespace SC88Emu
