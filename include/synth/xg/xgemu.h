// license:BSD-3-Clause
// copyright-holders:Olivier Galibert

/***************************************************************************
    Yamaha XG tone generators DB50XG, MU10 and MU50 (Hitachi H8/3002 or
    H8/3003 + Yamaha SWP00), engine XG

    ACRSynth: standalone port of MAME (mamedev/mame commit 148ff819fe7d)
      src/devices/cpu/h8/h83002.cpp, h83003.cpp   (Olivier Galibert)
      src/devices/cpu/h8/h8_intc.cpp              (H8H part)
      src/devices/cpu/h8/h8_timer16.cpp           (H8H channels)
      src/devices/cpu/h8/h8_sci.cpp               (registers, byte receiver)
      src/devices/cpu/h8/h8_adc.cpp               (3337 variant)
      src/devices/cpu/h8/h8_watchdog.cpp, h8_refresh.cpp, h8_port.cpp
      src/devices/bus/waveblaster/db50xg.cpp      (machine DB50XG)
      src/mame/yamaha/ymmu10.cpp, ymmu50.cpp      (machines MU10, MU50,
                                                   R. Belmont, O. Galibert)
    with the H8/300H core from include/synth/h8/h8h.h and the SWP00 from
    include/synth/xg/swp00.h.

    Removed: the MAME device / scheduler / address space / save state /
    debugger framework, DMA (register writes are only counted: the firmware
    does not start a transfer, see dma_writes()), the bit level serial
    receiver and transmitter (MIDI bytes are delivered to the SCI with the
    MIDI byte time, transmitted bytes are dropped), the MU50 LCD (HD44780
    replaced by a stub that is never busy and keeps the text) and buttons.
    Everything runs in one thread: the host calls run_until() with a target
    CPU cycle, the SWP00 is brought up to date lazily (44.1 kHz) before
    every register access and at the end of a run. Written for C++14.
***************************************************************************/

#ifndef ACRSYNTH_XGEMU_H
#define ACRSYNTH_XGEMU_H

#include "synth/h8/h8h.h"
#include "synth/xg/swp00.h"

namespace XGEmu {

class xg_device;

/* interrupt controller (h8h_intc_device) */
class xg_intc {
public:
	explicit xg_intc(xg_device *cpu) : m_cpu(cpu) {}
	void reset();
	int interrupt_taken(int vector);
	void internal_interrupt(int vector);
	void clear_interrupt(int vector);
	void set_input(int inputnum, bool state);
	void set_filter(int icr_filter, int ipr_filter);

	u8 ier_r() { return m_ier; }
	void ier_w(u8 data);
	u8 iscr_r() { return m_iscr; }
	void iscr_w(u8 data);
	u8 isr_r() { return m_isr; }
	void isr_w(u8 data);
	u8 icr_r(offs_t offset) { return u8(m_icr >> (8*offset)); }
	void icr_w(offs_t offset, u8 data);

private:
	enum { LEVEL_LOW, EDGE_FALL, EDGE_RISE, EDGE_DUAL };
	enum { MAX_VECTORS = 256 };
	static constexpr int m_irq_vector_base = 12;
	static constexpr int m_irq_vector_count = 8;
	static constexpr int m_irq_vector_nmi = 7;
	static const int vector_to_slot[64];

	xg_device *m_cpu;
	u32 m_pending_irqs[MAX_VECTORS/32];
	u8 m_irq_type[8];
	u8 m_irq_input;
	u8 m_ier, m_isr;
	u16 m_iscr;
	u32 m_icr;
	int m_icr_filter, m_ipr_filter;

	void get_priority(int vect, int &icr_pri, int &ipr_pri) const;
	void update_irq_state();
	void update_irq_types();
	void check_level_irqs(bool update);
};

/* 16-bit timer channel (h8h_timer16_channel_device) */
class xg_timer16_channel {
public:
	xg_timer16_channel(xg_device *cpu, xg_intc *intc, int irq_base);
	void reset();
	u64 internal_update(u64 current_time);
	void notify_standby(int state);
	void set_enable(bool enable);

	u8 tcr_r() { return m_tcr; }
	void tcr_w(u8 data);
	u8 tier_r() { return m_tier; }
	void tier_w(u8 data);
	u8 tsr_r();
	void tsr_w(u8 data);
	u16 tcnt_r();
	void tcnt_w(u16 data, u16 mem_mask);
	u16 tgr_r(offs_t offset) { return m_tgr[offset]; }
	void tgr_w(offs_t offset, u16 data, u16 mem_mask);
	u16 tbr_r(offs_t offset) { return m_tgr[offset + m_tgr_count]; }
	void tbr_w(offs_t offset, u16 data, u16 mem_mask);

private:
	enum { DIV_1, INPUT_A = 0x10 };
	enum { TGR_CLEAR_NONE = -1, TGR_CLEAR_EXT = -2 };
	enum { IRQ_A = 0x01, IRQ_B = 0x02, IRQ_V = 0x10 };

	xg_device *m_cpu;
	xg_intc *m_intc;
	int m_interrupt[6];
	static constexpr int m_tgr_count = 2;

	int m_tgr_clearing;
	u8 m_tcr, m_tier, m_ier, m_isr;
	int m_clock_type, m_clock_divider;
	u16 m_tcnt, m_tgr[6];
	u64 m_last_clock_update, m_event_time;
	u32 m_phase, m_counter_cycle;
	bool m_channel_active;

	void update_counter(u64 cur_time = 0);
	void recalc_event(u64 cur_time = 0);
	void tier_update();
	void isr_update(u8 value);
	u8 isr_to_sr() const;
	void tcr_update();
};

/* serial port (h8_sci_device registers, byte level receiver) */
class xg_sci {
public:
	static constexpr unsigned RX_QUEUE = 8192; // power of two

	xg_sci(xg_device *cpu, xg_intc *intc, int eri, int rxi, int txi, int tei) :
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

	u8 smr_r() { return m_smr; }
	void smr_w(u8 data) { m_smr = data; }
	u8 brr_r() { return m_brr; }
	void brr_w(u8 data) { m_brr = data; }
	u8 scr_r() { return m_scr; }
	void scr_w(u8 data);
	u8 tdr_r() { return m_tdr; }
	void tdr_w(u8 data) { m_tdr = data; }
	u8 ssr_r() { m_ssr_read = m_ssr; return m_ssr; }
	void ssr_w(u8 data);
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

	xg_device *m_cpu;
	xg_intc *m_intc;
	int m_eri_int, m_rxi_int, m_txi_int, m_tei_int;

	u8 m_rdr, m_tdr, m_smr, m_scr, m_ssr, m_ssr_read, m_brr;

	u8 m_rxq[RX_QUEUE];
	unsigned m_rxq_read, m_rxq_write;
	u64 m_rx_next;
	u64 m_byte_cycles = 3840;
	unsigned m_overruns = 0;

	bool has_recv_error() const { return m_ssr & (SSR_ORER|SSR_PER|SSR_FER); }
	void rx_done(u8 data);
	void tx_start();
};

/* A/D converter (h8_adc_3337_device) */
class xg_adc {
public:
	xg_adc(xg_device *cpu, xg_intc *intc, int vector) : m_cpu(cpu), m_intc(intc), m_intc_vector(vector) {}
	void reset();
	u64 internal_update(u64 current_time);
	void notify_standby(int state);

	u8 addr8_r(offs_t offset) { return offset & 1 ? u8(m_addr[offset >> 1] << 6) : u8(m_addr[offset >> 1] >> 2); }
	u8 adcsr_r() { return m_adcsr; }
	void adcsr_w(u8 data);
	u8 adcr_r() { return m_adcr; }
	void adcr_w(u8 data) { m_adcr = data; mode_update(); }

private:
	enum { F_ADF = 0x80, F_ADIE = 0x40, F_ADST = 0x20 };
	enum { IDLE = 0, ACTIVE = 1, HALTED = 2, REPEAT = 4, ROTATE = 8 };

	xg_device *m_cpu;
	xg_intc *m_intc;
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

/* watchdog (h8_watchdog_device, type H) */
class xg_watchdog {
public:
	xg_watchdog(xg_device *cpu, xg_intc *intc, int irq) : m_cpu(cpu), m_intc(intc), m_irq(irq) {}
	void reset();
	u64 internal_update(u64 current_time);
	void notify_standby(int state);

	u16 wd_r();
	void wd_w(u16 data, u16 mem_mask);
	u16 rst_r() { return m_rst | 0x3f; }

private:
	enum { TCSR_CKS = 0x07, TCSR_TME = 0x20, TCSR_WT = 0x40, TCSR_OVF = 0x80 };
	static const int div_bh[8];

	xg_device *m_cpu;
	xg_intc *m_intc;
	int m_irq;
	u64 m_tcnt_cycle_base;
	u16 m_tcnt;
	u8 m_tcsr, m_rst;

	void tcnt_update(u64 cur_time = 0);
};

/* refresh controller compare match timer (h8_refresh_device) */
class xg_refresh {
public:
	xg_refresh(xg_device *cpu, xg_intc *intc, int irq) : m_cpu(cpu), m_intc(intc), m_irq(irq) {}
	void reset();
	u64 internal_update(u64 current_time);
	void notify_standby(int state);

	u8 rtmcsr_r() { rtcnt_update(); return m_rtmcsr | 0x07; }
	void rtmcsr_w(u8 data);
	u8 rtcnt_r() { rtcnt_update(); return m_rtcnt; }
	void rtcnt_w(u8 data);
	u8 rtcor_r() { return m_rtcor; }
	void rtcor_w(u8 data);

private:
	enum { RTMCSR_CMF = 0x80, RTMCSR_CMIE = 0x40, RTMCSR_CKS = 0x38 };

	xg_device *m_cpu;
	xg_intc *m_intc;
	int m_irq;
	u8 m_rtcnt, m_rtcor, m_rtmcsr;
	u64 m_cycle_base;

	void rtcnt_update(u64 cur_time = 0);
};

/* H8/3002 (DB50XG, MU10) or H8/3003 (MU50) with the machine memory map */
class xg_device : public H8Emu::h8h_device {
public:
	enum model_t { DB50XG, MU10, MU50 };

	static constexpr u32 FW_SIZE = 0x80000;
	static constexpr u32 WAVE_SIZE = 0x400000;

	// ACRSynth: fw = firmware in CPU (big endian) byte order, wave = 4 MB
	// wave ROM; both must stay valid while the device is used
	xg_device(model_t model, const u8 *fw, const u8 *wave);

	model_t model() const { return m_model; }
	u32 clock() const { return m_model == MU50 ? 10000000 : 12000000; }

	void reset();

	// ACRSynth: run the CPU up to the given total cycle and bring the
	// sound output up to date
	void run_until(u64 target_cycle);

	// ACRSynth: sound output since the last take_samples(), interleaved
	// stereo at 44.1 kHz in the 18-bit DAC range; the buffer holds
	// MAX_SAMPLES frames, run_until() must not be asked for more than that
	static constexpr unsigned MAX_SAMPLES = 4096;
	const s32 *samples() const { return m_snd_buf; }
	unsigned sample_count() const { return m_snd_count; }
	void take_samples() { m_snd_count = 0; }
	// ACRSynth: run until n more samples (44.1 kHz) are available
	void run_samples(unsigned n)
	{
		run_until(((m_snd_samples + n) * clock() + swp00_device::SAMPLE_RATE - 1) / swp00_device::SAMPLE_RATE);
	}

	xg_sci &midi_sci() { return m_model == DB50XG ? m_sci0 : m_sci1; }
	const swp00_device &swp00() const { return m_swp00; }

	// ACRSynth: MU50 LCD text (2 lines of 16 characters, HD44780 DDRAM)
	const char *lcd_line(int line) const { return m_lcd_text[line & 1]; }

	// ACRSynth: diagnostics (unhandled accesses, DMA register writes)
	unsigned unmapped_accesses() const { return m_unmapped; }
	u32 last_unmapped() const { return m_unmapped_adr; }
	unsigned dma_writes() const { return m_dma_writes; }

	// h8_device / peripherals interface
	using h8_device::internal_update;
	using h8_device::total_cycles;
	using h8_device::standby_time;
	void request_reset() { m_reset_request = true; }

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
	int trapa_setup() override;

private:
	model_t m_model;
	const u8 *m_fw;
	u8 m_ram[0x10000];      // work RAM (32 KB at 0x600000 or 64 KB at 0x200000)
	u32 m_ram_base, m_ram_size;
	u8 m_iram[0x200];       // on-chip RAM 0xfffd10-0xffff0f

	u8 m_syscr;

	/* I/O ports 4-9, A-C (h8_port_device), index = port number - 4 */
	enum { P4, P5, P6, P7, P8, P9, PA, PB, PC, PORT_COUNT };
	u8 m_port_ddr[PORT_COUNT], m_port_dr[PORT_COUNT], m_port_mask[PORT_COUNT];
	u16 m_port_last[PORT_COUNT];
	u8 m_port_pcr4;

	/* machine state (mu10_state / mu50_state) */
	u8 m_cur_p6, m_cur_p9, m_cur_pa, m_cur_pb, m_cur_pc;
	u8 m_lcd_ddram[0x80];
	u8 m_lcd_ac;
	bool m_lcd_cg;          // HD44780 address counter points to CGRAM
	char m_lcd_text[2][17];

	unsigned m_unmapped, m_dma_writes;
	u32 m_unmapped_adr;
	bool m_reset_request;   // watchdog reset, done between two run slices

	xg_intc m_intc;
	xg_adc m_adc;
	xg_timer16_channel m_timer16[5];
	u8 m_tstr;
	xg_sci m_sci0, m_sci1;
	xg_watchdog m_watchdog;
	xg_refresh m_refresh;
	swp00_device m_swp00;

	s32 m_snd_buf[MAX_SAMPLES * 2];
	unsigned m_snd_count;
	u64 m_snd_samples;      // samples generated since reset

	static void swp00_sync(void *ctx);
	void sound_update();

	u8 io_read8(u32 adr);
	void io_write8(u32 adr, u8 data);
	u16 io_read16(u32 adr);
	void io_write16(u32 adr, u16 data);
	bool io_word_reg(u32 adr) const;

	u8 port_r(int port);
	void port_dr_w(int port, u8 data);
	void port_ddr_w(int port, u8 data);
	void port_output(int port);
	u8 machine_port_r(int port);
	void machine_port_w(int port, u8 data);
	u16 machine_adc_r(int channel);

	void lcd_write(bool rs, u8 data);
	void tstr_w(u8 data);
	void syscr_w(u8 data);

	friend class xg_adc;
};

} // namespace XGEmu

#endif // ACRSYNTH_XGEMU_H
