// license:BSD-3-Clause
// copyright-holders:Olivier Galibert, Devin Acker

/***************************************************************************
    Casio GT913 (H8/300 based CPU + 24-voice DPCM sound), as used in the
    Casio GZ-70SP GM sound module

    ACRSynth: standalone port of MAME (mamedev/mame commit 148ff819fe7d)
      src/devices/cpu/h8/h8.cpp, h8.h            (Olivier Galibert)
      src/devices/cpu/h8/gt913.cpp, gt913.h      (Devin Acker)
      src/devices/cpu/h8/h8_intc.cpp             (Olivier Galibert, GT913 part)
      src/devices/cpu/h8/gt913_timer.cpp         (Devin Acker)
      src/devices/cpu/h8/h8_sci.cpp              (Olivier Galibert, registers)
      src/devices/cpu/h8/h8_port.cpp             (Olivier Galibert)
      src/devices/machine/gt913_kbd.cpp          (Devin Acker, without keys)
      src/devices/sound/gt913.cpp                (Devin Acker)
    and the generated instruction files h8.hxx / gt913.hxx (h8make.py from
    h8.lst / gt913.lst, unchanged). The H8/300 core (h8_device, h8.hxx) is
    shared with the engine XG: include/synth/h8/h8core.h, src/synth/h8/.

    Removed: the MAME device / scheduler / address space / save state /
    debugger framework. Everything runs in one thread: the host calls
    run_until() with a target CPU cycle, the sound part is brought up to
    date lazily (one output sample per 104 CPU cycles, 30 MHz / 208 =
    144.23 kHz stereo) before every sound command and at the end of a run.
    The memory map of the gz70sp machine (MAME src/mame/casio/ctk551.cpp,
    gz70sp_map) is built in. The bit level serial receiver is replaced by a
    byte queue: MIDI bytes are delivered to SCI1 with the MIDI byte time
    (320 us), see gt913_sci. Written for C++14 (the Circle build).

    ACRSynth: the other machines of ctk551.cpp (CTK-530/551/601/630, AP-10,
    engine Home Keys) differ only in the wiring: gt913_config selects the ROM
    and RAM size, the serial port used for MIDI and the clock; a subclass
    supplies the port / ADC inputs and the external area at 0x380000 (DSP
    ports) through the virtual hooks, and queues key matrix events
    (gt913_kbd_hle_device FIFO) with kbd_event().
***************************************************************************/

#ifndef ACRSYNTH_GT913EMU_H
#define ACRSYNTH_GT913EMU_H

#include "synth/h8/h8core.h"

namespace GT913Emu {

using namespace H8Emu;

class gt913_device;

/* interrupt controller (h8_intc_device with the GT913 settings) */
class gt913_intc {
public:
	explicit gt913_intc(gt913_device *cpu) : m_cpu(cpu) {}
	void reset();
	int interrupt_taken(int vector);
	void internal_interrupt(int vector);
	void clear_interrupt(int vector);
	void set_filter(int icr_filter, int ipr_filter);
	void set_nmi_edge(int state) { m_nmi_type = state ? EDGE_RISE : EDGE_FALL; }
	void set_nmi_input(bool state);

private:
	enum { LEVEL_LOW, EDGE_FALL, EDGE_RISE, EDGE_DUAL };
	enum { MAX_VECTORS = 256 };
	static constexpr int m_irq_vector_base = 4;
	static constexpr int m_irq_vector_count = 1;
	static constexpr int m_irq_vector_nmi = 3;

	gt913_device *m_cpu;
	u32 m_pending_irqs[MAX_VECTORS/32];
	u8 m_irq_type[8];
	u8 m_nmi_type;
	bool m_nmi_input = false;
	u8 m_ier, m_isr;
	int m_icr_filter, m_ipr_filter;

	void get_priority(int vect, int &icr_pri, int &ipr_pri) const;
	void update_irq_state();
};

/* timers (gt913_timer8_device / gt913_timer16_device) */
class gt913_timer {
public:
	gt913_timer(gt913_device *cpu, gt913_intc *intc, int vector) : m_cpu(cpu), m_intc(intc), m_intc_vector(vector) {}
	void reset();
	u64 internal_update(u64 current_time);
	void notify_standby(int state);

	u8 tcr_r() { return m_tcr; }
	void tcr_w(u8 data);
	u16 tcor_r() { return m_tcor; }
	void tcor_w(u16 data, u16 mem_mask);
	u16 tcnt_r();
	void tcnt_w(u16 data, u16 mem_mask);

private:
	gt913_device *m_cpu;
	gt913_intc *m_intc;
	int m_intc_vector;

	u8 m_tcr;
	u16 m_tcor;
	u16 m_tcnt;
	u64 m_last_clock_update;
	u64 m_event_time;
	u32 m_clock_divider;

	void update_counter(u64 cur_time = 0);
	void recalc_event(u64 cur_time = 0);
	void update_irq();
	void update_tcr();
};

/* serial port (h8_sci_device registers, byte level receiver) */
class gt913_sci {
public:
	// ACRSynth: one MIDI byte (10 bits at 31250 baud) = 320 us = 4800 CPU
	// cycles at 15 MHz (set_rx_byte_cycles for other clocks)
	static constexpr u64 RX_BYTE_CYCLES = 4800;
	static constexpr unsigned RX_QUEUE = 8192; // power of two
	void set_rx_byte_cycles(u64 cycles) { m_rx_byte_cycles = cycles; }

	gt913_sci(gt913_device *cpu, gt913_intc *intc, int eri, int rxi, int txi) :
		m_cpu(cpu), m_intc(intc), m_eri_int(eri), m_rxi_int(rxi), m_txi_int(txi) {}
	void reset();
	u64 internal_update(u64 current_time);
	void notify_standby(int) {}

	// ACRSynth: queue a received byte (false when the queue is full)
	bool queue_rx(u8 data);
	unsigned rx_pending() const { return (m_rxq_write - m_rxq_read) & (RX_QUEUE - 1); }
	void flush_rx() { m_rxq_read = m_rxq_write; }
	bool rx_enabled() const { return m_scr & SCR_RE; }

	void brr_w(u8 data) { m_brr = data; }
	void scr_w(u8 data);
	u8 scr_r() { return m_scr; }
	void tdr_w(u8 data) { m_tdr = data; }
	void ssr_w(u8 data);
	u8 ssr_r() { m_ssr_read = m_ssr; return m_ssr; }
	u8 rdr_r() { return m_rdr; }

private:
	enum {
		SCR_TIE  = 0x80,
		SCR_RIE  = 0x40,
		SCR_TE   = 0x20,
		SCR_RE   = 0x10,
		SCR_TEIE = 0x04,

		SSR_TDRE = 0x80,
		SSR_RDRF = 0x40,
		SSR_ORER = 0x20,
		SSR_FER  = 0x10,
		SSR_PER  = 0x08,
		SSR_TEND = 0x04,
		SSR_MPB  = 0x02,
		SSR_MPBT = 0x01
	};

	gt913_device *m_cpu;
	gt913_intc *m_intc;
	int m_eri_int, m_rxi_int, m_txi_int;

	u8 m_rdr, m_tdr, m_scr, m_ssr, m_ssr_read, m_brr;

	u8 m_rxq[RX_QUEUE];
	unsigned m_rxq_read, m_rxq_write;
	u64 m_rx_next; // earliest CPU cycle of the next received byte
	u64 m_rx_byte_cycles = RX_BYTE_CYCLES;

	bool has_recv_error() const { return m_ssr & (SSR_ORER|SSR_PER|SSR_FER); }
	void rx_done(u8 data);
	void tx_start();
	void update_cpu_events();
};

/* sound (gt913_sound_device) */
class gt913_sound {
public:
	static constexpr unsigned CLOCKS_PER_SAMPLE = 208;

	void set_rom(const u8 *rom, u32 mask) { m_rom = rom; m_rom_mask = mask; }
	void reset();

	// ACRSynth: generate n stereo samples (interleaved, clamped to 16 bits)
	void generate(s16 *out, unsigned n);
	unsigned active_voices() const;

	void data_w(offs_t offset, u16 data);
	u16 data_r(offs_t offset);
	void command_w(u16 data);
	u16 status_r();

private:
	const u8 *m_rom = nullptr;
	u32 m_rom_mask = 0;

	u8 m_gain;
	u16 m_data[3];

	static const u8 exp_2_to_3[4];
	static const s8 sample_7_to_8[128];
	static const u16 volume_ramp[17];

	struct voice_t
	{
		bool m_enable;

		u32 m_addr_start;
		u32 m_addr_end;
		u32 m_addr_loop;

		u32 m_addr_current;
		u32 m_addr_frac, m_pitch;

		s16 m_sample, m_sample_next;
		u8 m_exp;

		u16 m_volume_data;
		u32 m_volume_current, m_volume_target;
		u32 m_volume_rate;

		u8 m_balance[2];
		u8 m_gain;
	};

	u16 read_word(u32 addr) const { addr &= m_rom_mask & ~1u; return u16((m_rom[addr] << 8) | m_rom[addr + 1]); }
	void mix_sample(voice_t& voice, s64& left, s64& right);
	void update_envelope(voice_t& voice);
	void update_sample(voice_t& voice);

	voice_t m_voices[24];
};


/* ACRSynth: wiring of one machine (MAME ctk551.cpp machine configs), the
   defaults are the gz70sp */
struct gt913_config {
	u32 rom_size = 0x200000;  // 0x100000 (mirrored in 0-0x1fffff) or 0x200000
	u32 ram_size = 0x2000;    // external RAM at 0x300000 (mirrored), 0 = none
	int midi_sci = 1;         // serial port connected to MIDI IN
	u32 cpu_clock = 15000000; // crystal / 2
};

/* GT913 with the gz70sp memory map (or another gt913_config) */
class gt913_device : public h8_device {
public:
	static constexpr u32 ROM_SIZE = 0x200000;
	static constexpr u32 RAM_MAX = 0x8000;
	static constexpr unsigned CYCLES_PER_SAMPLE = gt913_sound::CLOCKS_PER_SAMPLE / 2; // 104

	// ACRSynth: rom = 2 MB ROM (sample area already byteswapped by the host),
	// it must stay valid while the device is used
	explicit gt913_device(const u8 *rom, const gt913_config &config = gt913_config());
	virtual ~gt913_device() {}

	void reset();

	// ACRSynth: key matrix event (gt913_kbd_hle_device::key_add): code =
	// (row << 3) | column, rows FI0-FI10 = 0-10, KI0-KI2 = 11-13; make = key
	// pressed. velocity = 1-127 (read with the event).
	void kbd_event(u8 code, bool make, u8 velocity = 0x7f);

	// ACRSynth: NMI input line (h8_intc_device::set_input, INPUT_LINE_NMI)
	void set_nmi(bool state);

	// ACRSynth: run the CPU up to the given total cycle (15 MHz CPU cycles)
	// and bring the sound output up to date
	void run_until(u64 target_cycle);

	// ACRSynth: sound output since the last take_samples(), interleaved
	// stereo at 144.23 kHz; the buffer holds MAX_SAMPLES frames, run_until()
	// must not be asked for more than that
	static constexpr unsigned MAX_SAMPLES = 8192;
	const s16 *samples() const { return m_snd_buf; }
	unsigned sample_count() const { return m_snd_count; }
	void take_samples() { m_snd_count = 0; }

	gt913_sci &midi_sci() { return m_cfg.midi_sci ? m_sci1 : m_sci0; }
	const gt913_sound &sound() const { return m_sound; }

	// h8_device / peripherals interface
	using h8_device::internal_update;
	gt913_intc &intc() { return m_intc; }

protected:
	u8 program_read8(u32 adr) override;
	void program_write8(u32 adr, u8 data) override;
	u16 program_read16(u32 adr) override;
	void program_write16(u32 adr, u16 data) override;

	void update_irq_filter() override;
	void interrupt_taken() override;
	void internal_update(u64 current_time) override;
	void notify_standby(int state) override;
	void irq_setup() override;

	void do_exec_full() override;
	void do_exec_partial() override;

	// ACRSynth: external wiring, the defaults are the gz70sp
	// port: external input pins of port 1-3 (0-2); ddr/dr = current state
	virtual u8 port_input(int port, u8 ddr, u8 dr);
	// ADC channel 0/1 value
	virtual u8 adc_input(int) { return 0; }
	// data space 0x380000-0x3fffff (DSP; not present on the gz70sp)
	virtual u8 ext_read8(u32) { return 0; }
	virtual void ext_write8(u32, u8) {}

	const gt913_config m_cfg;

#define O(o) void o ## _full(); void o ## _partial()
	O(ldc_imm6l_ccr);
	O(ldbank_imm6l_bankl); O(ldbank_imm6l_bankh); O(ldbank_r8l_bankl); O(ldbank_r8l_bankh);

	O(jmp_abs22e);

	O(mov_b_r16ih_r8l); O(mov_w_r16ih_r16l); O(mov_b_r16ph_r8l); O(mov_w_r16ph_r16l);
	O(mov_b_r8l_r16ih); O(mov_w_r16l_r16ih); O(mov_b_r8l_pr16h); O(mov_w_r16l_pr16h);
	O(mov_b_r16d16h_r8l); O(mov_w_r16d16h_r16l); O(mov_b_r8l_r16d16h); O(mov_w_r16l_r16d16h);

	O(dispatch_6000); O(dispatch_6100); O(dispatch_6200); O(dispatch_6300);
	O(dispatch_6400); O(dispatch_6500); O(dispatch_6600); O(dispatch_6700);
	O(dispatch_7000); O(dispatch_7100); O(dispatch_7200); O(dispatch_7300);
	O(dispatch_7400); O(dispatch_7500); O(dispatch_7600); O(dispatch_7700);
#undef O

private:
	const u8 *m_rom;
	u32 m_rom_mask, m_ram_mask;
	u8 m_iram[0x500];       // 0xfac0-0xffbf
	u8 m_xram[RAM_MAX];     // data space 0x300000- (mirrored, ram_size bytes)

	u16 m_banknum;
	u8 m_syscr;

	/* 2x ADC */
	bool m_adc_enable, m_adc_channel;
	u8 m_adc_data[2];

	/* 3x 8-bit I/O ports (h8_port_device, mask 0) */
	u8 m_port_dr[3], m_port_ddr[3];

	/* key controller (gt913_kbd_hle_device) */
	u16 m_kbd_status;
	u8 m_kbd_fifo[16], m_kbd_vel[16];
	u8 m_kbd_read, m_kbd_write;
	u16 kbd_read();
	void kbd_update_status();
	bool m_nmi_input;

	gt913_intc m_intc;
	gt913_sound m_sound;
	gt913_timer m_timer0, m_timer1;
	gt913_sci m_sci0, m_sci1;

	s16 m_snd_buf[MAX_SAMPLES * 2];
	unsigned m_snd_count;
	u64 m_snd_samples;      // samples generated since reset

	void sound_update();

	u8 data_read8(u32 adr);
	void data_write8(u32 adr, u8 data);
	u16 data_read16(u32 adr) { adr &= ~1u; return u16((data_read8(adr) << 8) | data_read8(adr + 1)); }
	void data_write16(u32 adr, u16 data) { adr &= ~1u; data_write8(adr, data >> 8); data_write8(adr + 1, u8(data)); }

	u16 io_read16(u32 adr, u16 mem_mask);
	void io_write16(u32 adr, u16 data, u16 mem_mask);
	u8 port_r(int port);

	void uart_rate_w(u8 data);
	void uart_control_w(offs_t offset, u8 data);
	u8 uart_control_r(offs_t offset);
	void syscr_w(u8 data);

	/* indirect reads/writes with banking support */
	u8 read8ib(u32 adr);
	void write8ib(u32 adr, u8 data);
	u16 read16ib(u32 adr);
	void write16ib(u32 adr, u16 data);
};

} // namespace GT913Emu

#endif // ACRSYNTH_GT913EMU_H
