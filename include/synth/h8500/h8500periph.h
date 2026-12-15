// license:BSD-3-Clause
// copyright-holders:R. Belmont, AJR, Olivier Galibert

/***************************************************************************
    On-chip peripherals of the Hitachi H8/500 family (H8/510, H8/520),
    shared by the engines TG100 (H8/520) and SC-88 (H8/510)

    ACRSynth: standalone port of MAME (mamedev/mame commit 148ff819fe7d)
      src/devices/cpu/h8500/h8500_intc.cpp     (H8/510 and H8/520 tables)
      src/devices/cpu/h8500/h8500_frt.cpp      (R. Belmont) on top of
      src/devices/cpu/h8/h8_timer16.cpp        (channel, Olivier Galibert)
      src/devices/cpu/h8/h8_timer8.cpp, h8_sci.cpp (registers, byte
                                                receiver), h8_adc.cpp (3337),
      src/devices/cpu/h8/h8_watchdog.cpp       (type H, interval timer)
    Removed: the MAME device framework, the DTC (MAME only logs a vector
    that should use it), the NMI input (not connected on the TG100 and the
    SC-88) and the bit level serial receiver and transmitter (MIDI bytes
    are delivered to the SCI with the MIDI byte time, transmitted bytes are
    dropped). The CPU (h8500_mcu) provides the cycle counter, the IRQ input
    and the analog inputs. Written for C++14.
***************************************************************************/

#ifndef ACRSYNTH_H8500PERIPH_H
#define ACRSYNTH_H8500PERIPH_H

#include "synth/h8500/h8500core.h"

namespace H8500Emu {

class h8500_mcu;

// ACRSynth: h8500_intc tables of the two chips used
extern const int h8510_intc_irq_vectors[4];
extern const int h8510_intc_vector_to_slot[80];
extern const int h8520_intc_irq_vectors[8];
extern const int h8520_intc_vector_to_slot[80];

/* interrupt controller (h8500_intc_device: the H8/510 base, h8520_intc_device) */
class h8500_intc {
public:
	// ACRSynth: the chip variant is chosen by the tables (h8510_ / h8520_
	// intc_irq_vectors, intc_vector_to_slot) instead of a derived class
	h8500_intc(h8500_mcu *cpu, const int *irq_vectors, int irq_pin_count, const int *vector_to_slot, u8 irqcr_bits) :
		m_cpu(cpu), m_irq_vectors(irq_vectors), m_irq_pin_count(irq_pin_count),
		m_vector_to_slot(vector_to_slot), m_irqcr_bits(irqcr_bits), m_irq_input(0) {}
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
	u8 irqcr_r() const { return u8(~m_irqcr_bits | m_irqcr); }
	void irqcr_w(u8 data);

private:
	enum { MAX_VECTORS = 80, NMI_VECTOR = 11 };

	h8500_mcu *m_cpu;
	const int *m_irq_vectors;
	int m_irq_pin_count;
	const int *m_vector_to_slot;
	u8 m_irqcr_bits;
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
class h8500_frt {
public:
	h8500_frt(h8500_mcu *cpu, h8500_intc *intc, int irq_base);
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

	h8500_mcu *m_cpu;
	h8500_intc *m_intc;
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
class h8500_timer8 {
public:
	h8500_timer8(h8500_mcu *cpu, h8500_intc *intc, int irq_ca, int irq_cb, int irq_v) :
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

	h8500_mcu *m_cpu;
	h8500_intc *m_intc;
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
class h8500_sci {
public:
	static constexpr unsigned RX_QUEUE = 8192; // power of two

	h8500_sci(h8500_mcu *cpu, h8500_intc *intc, int eri, int rxi, int txi, int tei) :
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

	h8500_mcu *m_cpu;
	h8500_intc *m_intc;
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
class h8500_adc {
public:
	h8500_adc(h8500_mcu *cpu, h8500_intc *intc, int vector) : m_cpu(cpu), m_intc(intc), m_intc_vector(vector) {}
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

	h8500_mcu *m_cpu;
	h8500_intc *m_intc;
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

/* watchdog timer (h8_watchdog_device, type H: interval timer on the H8/510) */
class h8500_watchdog {
public:
	h8500_watchdog(h8500_mcu *cpu, h8500_intc *intc, int irq) : m_cpu(cpu), m_intc(intc), m_irq(irq) {}
	void reset();
	u64 internal_update(u64 current_time);
	void notify_standby(int state);

	// word access at 0xff10 (TCSR / TCNT)
	u16 wd_r();
	void wd_w(u16 data);

	// ACRSynth: times the watchdog would have reset the CPU (not done here)
	unsigned resets() const { return m_resets; }

private:
	enum {
		TCSR_CKS  = 0x07,
		TCSR_NMI  = 0x08,
		TCSR_TME  = 0x20,
		TCSR_WT   = 0x40,
		TCSR_OVF  = 0x80
	};
	static const int div_bh[8];

	h8500_mcu *m_cpu;
	h8500_intc *m_intc;
	int m_irq;
	u64 m_tcnt_cycle_base;
	u8 m_tcnt, m_tcsr;
	unsigned m_resets;

	void tcnt_update(u64 current_time = 0);
};

/* the CPU as the peripherals see it */
class h8500_mcu : public h8500_device {
public:
	explicit h8500_mcu(u8 mode) : h8500_device(mode) {}

	using h8500_device::internal_update;
	using h8500_device::total_cycles;
	using h8500_device::standby_time;

	// ACRSynth: analog input of the machine (h8_adc_device read_adc<n>)
	virtual u16 machine_adc_r(int channel) = 0;
};

} // namespace H8500Emu

#endif // ACRSYNTH_H8500PERIPH_H
