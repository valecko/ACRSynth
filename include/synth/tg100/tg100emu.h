// license:BSD-3-Clause
// copyright-holders:R. Belmont, AJR, Olivier Galibert, Aaron Giles

/***************************************************************************
    Yamaha TG100 AWM tone generator (Hitachi H8/520 + Yamaha YMW258-F GEW8
    + YM3413 LDSP), engine TG100

    ACRSynth: standalone port of MAME (mamedev/mame commit 148ff819fe7d)
      src/devices/cpu/h8500/h8520.cpp          (R. Belmont, AJR)
      src/devices/cpu/h8500/h8500_intc.cpp     (H8/520 part)
      src/devices/cpu/h8500/h8500_frt.cpp      (R. Belmont) on top of
      src/devices/cpu/h8/h8_timer16.cpp        (channel, Olivier Galibert)
      src/devices/cpu/h8/h8_timer8.cpp, h8_sci.cpp (registers, byte
                                                receiver), h8_adc.cpp (3337),
                                                h8_port.cpp
      src/devices/machine/eepromser.cpp, eeprom.cpp (93C46, Aaron Giles)
      src/mame/yamaha/tg100.cpp                (machine, R. Belmont,
                                                superctr)
    with the H8/500 core from include/synth/tg100/h8500core.h and the
    sound chips from include/synth/tg100/tg100sound.h.

    Removed: the MAME device / scheduler / address space / save state /
    debugger framework, the bit level serial receiver and transmitter (MIDI
    bytes are delivered to the SCI with the MIDI byte time, transmitted
    bytes are dropped), the watchdog (its registers are not mapped in MAME
    either), the HD44780 LCD (replaced by a stub that is never busy and
    keeps the text) and the buttons (never pressed). The EEPROM starts
    blank at every reset. Everything runs in one thread: the host calls
    run_until() with a target CPU cycle, the sound chips are brought up to
    date lazily before every register access and at the end of a run.
    Written for C++14.
***************************************************************************/

#ifndef ACRSYNTH_TG100EMU_H
#define ACRSYNTH_TG100EMU_H

#include "synth/tg100/h8500core.h"
#include "synth/tg100/tg100sound.h"

namespace TG100Emu {

class tg100_device;

/* interrupt controller (h8520_intc_device) */
class tg_intc {
public:
	explicit tg_intc(tg100_device *cpu) : m_cpu(cpu), m_irq_input(0) {}
	void reset();
	int interrupt_taken(int vector);
	void internal_interrupt(int vector);
	void clear_interrupt(int vector);
	void set_input(int inputnum, bool state);
	void set_filter(int ipr_filter);

	u8 ipr_r(int n) const { return m_ipr[n]; }
	void ipr_w(int n, u8 data);
	u8 dte_r(int n) const { return m_dte[n]; }
	void dte_w(int n, u8 data) { m_dte[n] = data; }
	u8 nmicr_r() const { return 0xfe | m_nmicr; }
	void nmicr_w(u8 data) { m_nmicr = data & 0x01; }
	u8 irqcr_r() const { return m_irqcr; }   // ~0xff | irqcr
	void irqcr_w(u8 data);

private:
	enum { MAX_VECTORS = 80, NMI_VECTOR = 11, IRQ_PINS = 8 };
	static const int vector_to_slot[MAX_VECTORS];

	tg100_device *m_cpu;
	u32 m_pending_irqs[(MAX_VECTORS + 31) / 32];
	int m_ipr_filter;
	u8 m_irq_input, m_irq_req;
	u8 m_ipr[4], m_dte[4];
	u8 m_nmicr, m_irqcr;

	void set_irq_request(int pin, bool state);
	void check_external_irqs();
	void update_irq_state();
	int get_priority(int vect) const;
};

/* 16-bit free-running timer (h8500_frt_device on h8_timer16_channel_device) */
class tg_frt {
public:
	tg_frt(tg100_device *cpu, tg_intc *intc, int irq_base);
	void reset();
	u64 internal_update(u64 current_time);
	void notify_standby(int state);

	u8 tcr_r() const { return m_tcr; }
	void tcr_w(u8 data);
	u8 tsr_r();
	void tsr_w(u8 data);
	u8 frc8_r(offs_t offset);
	void frc8_w(offs_t offset, u8 data);
	u8 ocra8_r(offs_t offset) const { return offset ? u8(m_tgr[0]) : u8(m_tgr[0] >> 8); }
	void ocra8_w(offs_t offset, u8 data);
	u8 ocrb8_r(offs_t offset) const { return offset ? u8(m_tgr[1]) : u8(m_tgr[1] >> 8); }
	void ocrb8_w(offs_t offset, u8 data);
	u8 icr8_r(offs_t offset);

private:
	enum { DIV_1 = 0 };
	enum { TGR_CLEAR_NONE = -1 };
	enum { IRQ_A = 0x01, IRQ_B = 0x02, IRQ_C = 0x04, IRQ_V = 0x10 };
	static constexpr int m_tgr_count = 2;   // OCRA and OCRB; ICR is capture-only

	tg100_device *m_cpu;
	tg_intc *m_intc;
	int m_interrupt[6];

	int m_tgr_clearing;
	u8 m_tcr, m_ier, m_isr, m_tcsr, m_temp;
	int m_clock_type, m_clock_divider;
	u16 m_tcnt, m_tgr[6];
	u64 m_last_clock_update, m_event_time;
	u32 m_phase, m_counter_cycle;

	u16 tcnt_r();
	void tcnt_w(u16 data);
	void tgr_w(offs_t offset, u16 data);
	void update_counter(u64 cur_time = 0);
	void recalc_event(u64 cur_time = 0);
	void isr_update(u8 value);
	u8 isr_to_sr() const;
	void tcr_update();
};

/* 8-bit timer (h8_timer8_channel_device) */
class tg_timer8 {
public:
	tg_timer8(tg100_device *cpu, tg_intc *intc, int irq_ca, int irq_cb, int irq_v) :
		m_cpu(cpu), m_intc(intc), m_irq_ca(irq_ca), m_irq_cb(irq_cb), m_irq_v(irq_v) {}
	void reset();
	u64 internal_update(u64 current_time);
	void notify_standby(int state);

	u8 tcr_r() const { return m_tcr; }
	void tcr_w(u8 data);
	u8 tcsr_r() const { return m_tcsr; }
	void tcsr_w(u8 data);
	u8 tcor_r(offs_t offset) const { return m_tcor[offset]; }
	void tcor_w(offs_t offset, u8 data);
	u8 tcnt_r();
	void tcnt_w(u8 data);

private:
	enum { STOPPED, DIV };
	enum { CLEAR_NONE, CLEAR_A, CLEAR_B, CLEAR_EXTERNAL };
	enum {
		TCR_CKS   = 0x07,
		TCR_CCLR  = 0x18,
		TCR_OVIE  = 0x20,
		TCR_CMIEA = 0x40,
		TCR_CMIEB = 0x80,

		TCSR_OVF  = 0x20,
		TCSR_CMFA = 0x40,
		TCSR_CMFB = 0x80
	};
	static const int m_div_tab[6];

	tg100_device *m_cpu;
	tg_intc *m_intc;
	int m_irq_ca, m_irq_cb, m_irq_v;

	u8 m_tcor[2];
	u8 m_tcr, m_tcsr, m_tcnt;
	int m_clock_type, m_clock_divider, m_clear_type;
	u32 m_counter_cycle;
	u64 m_last_clock_update, m_event_time;

	void update_tcr();
	void update_counter(u64 cur_time = 0, u64 delta = 0);
	void recalc_event(u64 cur_time = 0);
};

/* serial port (h8_sci_device registers, byte level receiver) */
class tg_sci {
public:
	static constexpr unsigned RX_QUEUE = 8192; // power of two

	tg_sci(tg100_device *cpu, tg_intc *intc, int eri, int rxi, int txi, int tei) :
		m_cpu(cpu), m_intc(intc), m_eri_int(eri), m_rxi_int(rxi), m_txi_int(txi), m_tei_int(tei) {}
	void reset();
	u64 internal_update(u64 current_time);
	void notify_standby(int) {}

	// ACRSynth: one MIDI byte (10 bits at 31250 baud) = 320 us in CPU cycles
	void set_byte_cycles(u64 cycles) { m_byte_cycles = cycles; }
	// ACRSynth: queue a received byte (false when the queue is full)
	bool queue_rx(u8 data);
	bool rx_enabled() const { return m_scr & SCR_RE; }
	unsigned rx_pending() const { return (m_rxq_write - m_rxq_read) & (RX_QUEUE - 1); }
	void flush_rx() { m_rxq_read = m_rxq_write; }
	// ACRSynth: received bytes lost because the firmware did not read RDR in time
	unsigned overruns() const { return m_overruns; }

	u8 smr_r() const { return m_smr; }
	void smr_w(u8 data) { m_smr = data; }
	u8 brr_r() const { return m_brr; }
	void brr_w(u8 data) { m_brr = data; }
	u8 scr_r() const { return m_scr; }
	void scr_w(u8 data);
	u8 tdr_r() const { return m_tdr; }
	void tdr_w(u8 data) { m_tdr = data; }
	u8 ssr_r() { m_ssr_read = m_ssr; return m_ssr; }
	void ssr_w(u8 data);
	u8 rdr_r() const { return m_rdr; }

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

	tg100_device *m_cpu;
	tg_intc *m_intc;
	int m_eri_int, m_rxi_int, m_txi_int, m_tei_int;

	u8 m_rdr, m_tdr, m_smr, m_scr, m_ssr, m_ssr_read, m_brr;

	u8 m_rxq[RX_QUEUE];
	unsigned m_rxq_read, m_rxq_write;
	u64 m_rx_next;
	u64 m_byte_cycles = 3200;
	unsigned m_overruns = 0;

	bool has_recv_error() const { return m_ssr & (SSR_ORER|SSR_PER|SSR_FER); }
	void rx_done(u8 data);
	void tx_start();
};

/* A/D converter (h8_adc_3337_device) */
class tg_adc {
public:
	tg_adc(tg100_device *cpu, tg_intc *intc, int vector) : m_cpu(cpu), m_intc(intc), m_intc_vector(vector) {}
	void reset();
	u64 internal_update(u64 current_time);
	void notify_standby(int state);

	u8 addr8_r(offs_t offset) const { return offset & 1 ? u8(m_addr[offset >> 1] << 6) : u8(m_addr[offset >> 1] >> 2); }
	u8 adcsr_r() const { return m_adcsr; }
	void adcsr_w(u8 data);
	u8 adcr_r() const { return m_adcr; }
	void adcr_w(u8 data) { m_adcr = data; mode_update(); }

private:
	enum { F_ADF = 0x80, F_ADIE = 0x40, F_ADST = 0x20 };
	enum { IDLE = 0, ACTIVE = 1, HALTED = 2, REPEAT = 4, ROTATE = 8 };

	tg100_device *m_cpu;
	tg_intc *m_intc;
	int m_intc_vector;

	u16 m_addr[8], m_buf[2];
	u8 m_adcsr, m_adcr;
	int m_start_mode, m_start_channel, m_end_channel;
	int m_mode, m_channel;
	u64 m_next_event;

	void mode_update();
	int conversion_time(bool first);
	void conversion_wait(bool first, u64 current_time = 0);
	void sampling();
	void start_conversion();
	void timeout(u64 current_time);
	void done();
};

/* serial EEPROM 93C46, 64 x 16 bits (eeprom_serial_93cxx_device) */
class tg_eeprom {
public:
	explicit tg_eeprom(tg100_device *cpu) : m_cpu(cpu) {}
	void reset();   // ACRSynth: device_start() + device_reset(), blank contents

	void cs_write(int state);
	void clk_write(int state);
	void di_write(int state) { m_di_state = state & 1; }
	int do_read() const;

	const u16 *data() const { return m_data; }
	unsigned writes() const { return m_writes; }

private:
	enum state_t {
		STATE_IN_RESET,
		STATE_WAIT_FOR_START_BIT,
		STATE_WAIT_FOR_COMMAND,
		STATE_READING_DATA,
		STATE_WAIT_FOR_DATA,
		STATE_WAIT_FOR_COMPLETION
	};
	enum command_t {
		COMMAND_INVALID,
		COMMAND_READ,
		COMMAND_WRITE,
		COMMAND_ERASE,
		COMMAND_LOCK,
		COMMAND_UNLOCK,
		COMMAND_WRITEALL,
		COMMAND_ERASEALL
	};
	enum event_t {
		EVENT_CS_RISING_EDGE = 1 << 0,
		EVENT_CS_FALLING_EDGE = 1 << 1,
		EVENT_CLK_RISING_EDGE = 1 << 2,
		EVENT_CLK_FALLING_EDGE = 1 << 3
	};
	static constexpr int m_address_bits = 6;
	static constexpr int m_data_bits = 16;

	tg100_device *m_cpu;
	u16 m_data[1 << m_address_bits];
	u64 m_completion_time;
	state_t m_state;
	int m_cs_state, m_clk_state, m_di_state;
	u64 m_last_cs_rising_edge_time;
	bool m_locked;
	u32 m_bits_accum, m_command_address_accum;
	command_t m_command;
	u32 m_address, m_shift_register;
	unsigned m_writes;

	bool ready() const;
	void handle_event(event_t event);
	void execute_command();
	void execute_write_command();
	void parse_command_and_address();
	void write(u32 address, u16 data, u64 time);
};

/* HD6435208 (H8/520) with the TG100 memory map */
class tg100_device : public h8500_device {
public:
	static constexpr u32 FW_SIZE = 0x20000;
	static constexpr u32 WAVE_SIZE = 0x200000;
	static constexpr u32 CLOCK = 10000000;   // 20 MHz XTAL, cycles = clock / 2

	// ACRSynth: fw = 128 KB program ROM, wave = 2 MB sample ROM; both must
	// stay valid while the device is used
	tg100_device(const u8 *fw, const u8 *wave);

	void reset();

	// ACRSynth: run the CPU up to the given total cycle and bring the
	// sound output up to date
	void run_until(u64 target_cycle);

	// ACRSynth: sound output since the last take_samples(), interleaved
	// stereo at sample_rate() (about 41964 Hz), GEW8 + LDSP mix, 16-bit
	// range per chip (the sum may exceed it); the buffer holds MAX_SAMPLES
	// frames, run_until() must not be asked for more than that
	static constexpr unsigned MAX_SAMPLES = 4096;
	static double sample_rate() { return 9400000.0 / 224.0; }
	const s32 *samples() const { return m_snd_buf; }
	unsigned sample_count() const { return m_snd_count; }
	void take_samples() { m_snd_count = 0; }
	// ACRSynth: run until n more samples are available
	void run_samples(unsigned n)
	{
		run_until(((m_snd_samples + n) * SND_DEN + SND_NUM - 1) / SND_NUM);
	}

	tg_sci &midi_sci() { return m_sci1; }
	const gew8_device &gew() const { return m_gew; }
	const ym3413_device &ldsp() const { return m_ldsp; }
	const tg_eeprom &eeprom() const { return m_eeprom; }

	// ACRSynth: LCD text (1 x 16 characters wired as 2 x 8, HD44780 DDRAM)
	const char *lcd_text() const { return m_lcd_text; }

	// ACRSynth: diagnostics (unhandled accesses, peak of the GEW8 effect send
	// and of the LDSP output since reset)
	unsigned unmapped_accesses() const { return m_unmapped; }
	s32 send_peak() const { return m_send_peak; }
	s32 dsp_peak() const { return m_dsp_peak; }
	u32 last_unmapped() const { return m_unmapped_adr; }

	// h8500_device / peripherals interface
	using h8500_device::internal_update;
	using h8500_device::total_cycles;
	using h8500_device::standby_time;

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
	// sound samples per CPU cycle = SND_NUM / SND_DEN (9.4 MHz / 224 / 10 MHz)
	static constexpr u64 SND_NUM = 47;
	static constexpr u64 SND_DEN = 11200;

	const u8 *m_fw;
	u8 m_ram[0x8000];       // HM65256 PSRAM at 0xc0000
	u8 m_iram[0x200];       // on-chip RAM 0xfd80-0xff7f

	/* I/O ports 1-7 (h8_port_device), index = port number - 1 */
	enum { PORT_COUNT = 7 };
	u8 m_port_ddr[PORT_COUNT], m_port_dr[PORT_COUNT], m_port_mask[PORT_COUNT];
	u16 m_port_last[PORT_COUNT];

	/* LCD stub (hd44780_device) */
	u8 m_lcd_ddram[0x80];
	u8 m_lcd_ac;
	bool m_lcd_cg;          // address counter points to CGRAM
	char m_lcd_text[17];

	unsigned m_unmapped;
	u32 m_unmapped_adr;
	s32 m_send_peak, m_dsp_peak;

	tg_intc m_intc;
	tg_adc m_adc;
	tg_frt m_frt1, m_frt2;
	tg_timer8 m_tmr;
	tg_sci m_sci0, m_sci1;
	tg_eeprom m_eeprom;
	gew8_device m_gew;
	ym3413_device m_ldsp;

	s32 m_snd_buf[MAX_SAMPLES * 2];
	unsigned m_snd_count;
	u64 m_snd_samples;      // samples generated since reset

	void sound_update();
	void sound_generate(s32 *out, unsigned n);

	u8 io_read8(u32 adr);
	void io_write8(u32 adr, u8 data);

	u8 port_r(int port);
	void port_dr_w(int port, u8 data);
	void port_ddr_w(int port, u8 data);
	void port_output(int port);
	u8 machine_port_r(int port);
	void machine_port_w(int port, u8 data);
	u16 machine_adc_r(int channel);

	void lcd_write(bool rs, u8 data);
	u8 lcd_read(bool rs);

	friend class tg_adc;
};

} // namespace TG100Emu

#endif // ACRSYNTH_TG100EMU_H
