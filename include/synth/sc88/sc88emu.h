// license:BSD-3-Clause
// copyright-holders:superctr, R. Belmont, AJR, Olivier Galibert

/***************************************************************************
    Roland Sound Canvas SC-88 / SC-88Pro (Hitachi H8/510 + Roland "XP"
    PCM chip MBCS30109 + LSP MB87837 on the Pro), engine SC-88

    ACRSynth: standalone port of MAME (mamedev/mame commit 148ff819fe7d)
      src/mame/roland/roland_sc88.cpp   (machine, superctr)
      src/mame/roland/sc88_sub.cpp      (sub CPU HLE, superctr)
      src/devices/cpu/h8500/h8510.cpp   (on-chip map, R. Belmont, AJR)
      src/devices/cpu/h8/h8_port.cpp    (Olivier Galibert)
    with the H8/500 core and peripherals from include/synth/h8500/, the XP
    from include/synth/sc88/roland_xp.h and the LSP from roland_lsp.h.

    Removed: the MAME device / scheduler / address space / save state /
    debugger framework, the front panel (keys never pressed, LEDs dropped),
    the HD44780 (replaced by a stub that is never busy and keeps the text),
    the sub CPU UARTs (MIDI bytes come from the host with the MIDI byte
    time, MIDI OUT bytes are dropped at once) and the computer port. The
    NVRAM starts all zero at every reset (DEFAULT_ALL_0, no battery file).
    Everything runs in one thread: the host calls run_until() with a target
    CPU cycle; the CPU runs in short slices and the XP is brought up to date
    after every slice and before every access. Written for C++14.
***************************************************************************/

#ifndef ACRSYNTH_SC88EMU_H
#define ACRSYNTH_SC88EMU_H

#include "synth/h8500/h8500periph.h"
#include "synth/sc88/roland_lsp.h"
#include "synth/sc88/roland_xp.h"

namespace SC88Emu {

using namespace H8500Emu;

class sc88_device;

/* sub CPU M38881M2 (sc88_sub_device), high level emulation */
class sc88_sub {
public:
	explicit sc88_sub(sc88_device *cpu) : m_cpu(cpu) {}

	void reset();   // ACRSynth: device_start() + device_reset()
	void reset_w(int state);
	u8 read(offs_t offset);
	void write(offs_t offset, u8 data);

	// ACRSynth: one received MIDI byte (rx_byte<N>)
	void midi_byte(int src, u8 data);

	// ACRSynth: timer of deliver_timer(), ~0 = never
	u64 next_event() const { return m_deliver_time; }
	void run_timers(u64 now);

	bool int_state() const { return m_int_state; }
	unsigned dropped() const { return m_dropped; }
	// ACRSynth: the main CPU has written the IPC mode register (it serves the sub CPU)
	bool host_ready() const { return m_host_ready; }

private:
	static constexpr int BLOCK_SIZE = 0x24;
	static constexpr int MAX_EXCLUSIVE = 0x8a;
	static constexpr int QUEUE_SIZE = 512;   // ACRSynth: fixed ring instead of std::deque
	static constexpr u64 NEVER = ~u64(0);

	struct message
	{
		u8 code, flags, d1, d2;
		u8 block_size;
		u8 block[BLOCK_SIZE];
	};
	struct source
	{
		u8 status;
		u8 data[2];
		u8 count;
		u8 sysex[MAX_EXCLUSIVE + 8];
		unsigned sysex_size;
		bool in_sysex;
	};

	sc88_device *m_cpu;

	u8 m_dpram[0xd8];
	u8 m_ipcm[4];
	u8 m_ipcer[4];
	u8 m_flags[0x1b];
	u8 m_sem;
	u8 m_spcon;
	u8 m_pa, m_pa_dir, m_pb, m_pb_dir;
	bool m_int_state;
	bool m_in_reset = false;
	source m_src[3];
	message m_queue[QUEUE_SIZE];
	unsigned m_queue_read, m_queue_count;
	bool m_busy;
	u64 m_deliver_time;
	int m_block_src;
	u8 m_block_size;
	bool m_block_read;
	u64 m_block_taken;
	unsigned m_dropped;
	u8 m_tx_rd;
	bool m_host_ready = false;

	void set_int(bool state);
	void send_sysex(int src, source &s);
	void queue(u8 code, u8 flags, u8 d1, u8 d2, const u8 *block = nullptr, unsigned size = 0);
	void deliver();
	void tx_drain();
	u8 port_r();
	void port_w(u8 data);
};

/* HD6415108 (H8/510) with the SC-88 / SC-88Pro memory map */
class sc88_device : public h8500_mcu {
public:
	enum model_t { MODEL_SC88 = 0, MODEL_SC88PRO = 1 };

	static constexpr u32 CLOCK = 10000000;   // 20 MHz XTAL, cycles = clock / 2
	static constexpr u32 XP_CLOCK = 8192000; // 24.576 MHz / 3

	// ACRSynth: prog = program ROM in big endian byte order (512 KB SC-88,
	// 1 MB Pro), wave = unscrambled wave ROM (8 MB SC-88, 20 MB Pro); both
	// must stay valid while the device is used
	sc88_device(model_t model, const u8 *prog, const u8 *wave);

	void reset();
	model_t model() const { return m_model; }

	// ACRSynth: run the CPU up to the given total cycle, the XP follows
	void run_until(u64 target_cycle);

	// ACRSynth: output frames since the last take_samples(), interleaved
	// stereo, 24-bit range (port C, on the Pro + port D), one frame per XP
	// frame (32 kHz with the 64 voices the firmware sets)
	static constexpr unsigned MAX_SAMPLES = 8192;
	const s32 *samples() const { return m_snd_buf; }
	unsigned sample_count() const { return m_snd_count; }
	void take_samples(unsigned n);
	// ACRSynth: run until at least n frames are buffered
	void run_samples(unsigned n);

	// ACRSynth: a MIDI byte from the host (MIDI IN A), sent to the sub CPU
	// with the MIDI byte time (320 us); false when the queue is full
	bool midi_in(u8 data);
	unsigned midi_pending() const { return (m_midi_write - m_midi_read) & (MIDI_QUEUE - 1); }

	// ACRSynth: LCD text, 2 lines x 40 characters (HD44780 DDRAM 00-27, 40-67)
	const char *lcd_line(int line) const { return m_lcd_text[line & 1]; }

	const roland_xp_device &xp() const { return m_xp; }
	const roland_lsp_device &lsp() const { return m_lsp; }
	const sc88_sub &sub() const { return m_sub; }
	sc88_sub &sub() { return m_sub; }
	const u8 *nvram() const { return m_nvram; }

	// ACRSynth: diagnostics
	unsigned unmapped_accesses() const { return m_unmapped; }
	u32 last_unmapped() const { return m_unmapped_adr; }
	unsigned watchdog_resets() const { return m_watchdog.resets(); }
	u64 xp_cycles() const { return m_xp_done; }

	// ACRSynth: used by the sub CPU HLE
	void sub_int_w(int state) { m_intc.set_input(2, state != 0); }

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

private:
	static constexpr u64 SLICE = 200;          // CPU cycles (20 us)
	static constexpr u64 NEVER = ~u64(0);
	static constexpr unsigned MIDI_QUEUE = 8192; // power of two
	static constexpr u64 MIDI_BYTE_CYCLES = 3200; // 320 us

	model_t m_model;
	const u8 *m_prog;
	u32 m_prog_size;
	u8 m_nvram[0x10000];

	/* I/O ports 1-8 (h8_port_device), index = port number - 1 */
	enum { PORT_COUNT = 8 };
	u8 m_port_ddr[PORT_COUNT], m_port_dr[PORT_COUNT], m_port_mask[PORT_COUNT];
	u16 m_port_last[PORT_COUNT];

	/* gate array (roland_sc88_state) */
	u8 m_ga_regs[0x100];
	u8 m_ga_int_mask;
	u8 m_ga_int_pending;
	u8 m_lcd_fifo[13];
	u8 m_lcd_fifo_count;
	bool m_lcd_command_pending;
	u64 m_lcd_time;
	bool m_xp_int;
	bool m_lsp_mute;

	/* LCD stub (hd44780_device, 2 x 40) */
	u8 m_lcd_ddram[0x80];
	u8 m_lcd_ac;
	bool m_lcd_cg;
	char m_lcd_text[2][41];

	/* MIDI from the host */
	u8 m_midi[MIDI_QUEUE];
	unsigned m_midi_read, m_midi_write;
	u64 m_midi_next;

	unsigned m_unmapped;
	u32 m_unmapped_adr;

	h8500_intc m_intc;
	h8500_adc m_adc;
	h8500_frt m_frt1, m_frt2;
	h8500_timer8 m_tmr;
	h8500_sci m_sci0, m_sci1;
	h8500_watchdog m_watchdog;
	sc88_sub m_sub;
	roland_xp_device m_xp;
	roland_lsp_device m_lsp;

	u64 m_xp_done;   // XP cycles run since reset

	s32 m_snd_buf[MAX_SAMPLES * 2];
	unsigned m_snd_count;

	void xp_sync();
	void run_events();
	u64 next_event() const;

	u8 io_read8(u32 adr, bool &hit);
	bool io_write8(u32 adr, u8 data);

	u8 ga_r(offs_t offset);
	void ga_w(offs_t offset, u8 data);
	void ga_int_update();

	u8 port_r(int port);
	void port_dr_w(int port, u8 data);
	void port_ddr_w(int port, u8 data);
	void port_output(int port);
	u8 machine_port_r(int port);
	void machine_port_w(int port, u8 data);
	u16 machine_adc_r(int channel) override;

	void lcd_write(bool rs, u8 data);

	static void xp_int_cb(void *ctx, int state);
	static void xp_frame_cb(void *ctx, int state);
	static void lsp_serial_w(void *ctx, int port, u32 data);
	static u32 lsp_serial_r(void *ctx, int strobe);
};

} // namespace SC88Emu

#endif // ACRSYNTH_SC88EMU_H
