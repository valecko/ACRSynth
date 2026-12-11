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
    h8.lst / gt913.lst, unchanged).

    Removed: the MAME device / scheduler / address space / save state /
    debugger framework. Everything runs in one thread: the host calls
    run_until() with a target CPU cycle, the sound part is brought up to
    date lazily (one output sample per 104 CPU cycles, 30 MHz / 208 =
    144.23 kHz stereo) before every sound command and at the end of a run.
    The memory map of the gz70sp machine (MAME src/mame/casio/ctk551.cpp,
    gz70sp_map) is built in. The bit level serial receiver is replaced by a
    byte queue: MIDI bytes are delivered to SCI1 with the MIDI byte time
    (320 us), see gt913_sci. Written for C++14 (the Circle build).
***************************************************************************/

#ifndef ACRSYNTH_GT913EMU_H
#define ACRSYNTH_GT913EMU_H

#include <stddef.h>
#include <stdint.h>

namespace GT913Emu {

typedef uint8_t u8;
typedef uint16_t u16;
typedef uint32_t u32;
typedef uint64_t u64;
typedef int8_t s8;
typedef int16_t s16;
typedef int32_t s32;
typedef int64_t s64;
typedef u32 offs_t;

inline unsigned BIT(unsigned x, unsigned n) { return (x >> n) & 1; }

class gt913_device;

// ACRSynth: DMA is not present on the GT913, the generated h8.hxx still
// references the DMA state (state_dma), so keep a minimal stub.
struct h8_dma_state {
	enum {
		ACTIVE                 = 0x0001,
		MODE_16                = 0x0002,
		BLOCK                  = 0x0004,
		REPEAT                 = 0x0008,
		SUSPENDED              = 0x0010,
		SUSPEND_AFTER_TRANSFER = 0x0020,
		EAT_INTERRUPT          = 0x0040
	};
	u32 m_source, m_dest;
	s32 m_incs, m_incd;
	u32 m_count;
	int m_id;
	int m_flags;
};

struct h8gen_dma_device {
	void count_last(int) {}
	void count_done(int) {}
};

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
	// ACRSynth: one MIDI byte (10 bits at 31250 baud) = 320 us = 4800 CPU cycles
	static constexpr u64 RX_BYTE_CYCLES = 4800;
	static constexpr unsigned RX_QUEUE = 8192; // power of two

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

/* H8/300 core (h8_device) */
class h8_device {
public:
	enum {
		STATE_RESET              = 0x10000,
		STATE_IRQ                = 0x10001,
		STATE_TRACE              = 0x10002,
		STATE_DMA                = 0x10003,
		STATE_DTC                = 0x10004,
		STATE_DTC_VECTOR         = 0x10005,
		STATE_DTC_WRITEBACK      = 0x10006
	};

	virtual ~h8_device() {}

	void set_irq(int irq_vector, int irq_level, bool irq_nmi);
	void update_active_dma_channel() {}

	// ACRSynth: cycle bookkeeping of the MAME scheduler
	u64 total_cycles() const { return m_total_base + u64(m_slice - m_icount); }
	u64 standby_time() const { return m_standby_time; }
	int standby() const { return m_suspended ? 1 : 0; }
	void internal_update() { internal_update(total_cycles()); }
	bool illegal_hit() const { return m_illegal; }
	u32 pc() const { return m_NPC; }

protected:
	enum {
		F_I  = 0x80,
		F_UI = 0x40,
		F_H  = 0x20,
		F_U  = 0x10,
		F_N  = 0x08,
		F_Z  = 0x04,
		F_V  = 0x02,
		F_C  = 0x01,

		EXR_T  = 0x80,
		EXR_NC = 0x78,
		EXR_I  = 0x07
	};

	enum { SUSPEND_REASON_CLOCK = 1 };

	h8_device();

	void reset();
	void execute_run();

	// ACRSynth: memory access, implemented by gt913_device (gz70sp map)
	virtual u8 program_read8(u32 adr) = 0;
	virtual void program_write8(u32 adr, u8 data) = 0;
	virtual u16 program_read16(u32 adr) = 0;
	virtual void program_write16(u32 adr, u16 data) = 0;

	// ACRSynth: MAME framework replacements
	bool access_to_be_redone() { return false; }
	void debugger_exception_hook(int) {}
	void suspend(int, bool) { m_suspended = true; m_icount = 0; }
	void resume(int) { m_suspended = false; }
	struct standby_cb_t { void operator()(int) {} } m_standby_cb;

	h8gen_dma_device *m_dma_device;
	h8_dma_state *m_dma_channel[8];
	int m_current_dma;

	u32 m_PPC;              // previous program counter
	u32 m_NPC;              // next start-of-instruction program counter
	u32 m_PC;               // program counter
	u16 m_PIR;              // Prefetched word
	u16 m_IR[5];            // Fetched instruction
	u16 m_R[16];            // Rn (0-7), En (8-15, h8-300h+)
	u8 m_EXR;               // Interrupt/trace register (h8s/2000+)
	u8 m_CCR;               // Condition-code register
	u32 m_TMP1, m_TMP2;

	u32 m_dma_dest;
	bool m_dma_mode16;

	bool m_has_mac, m_mode_advanced;
	bool m_has_hc; // GT913's CCR bit 5 is I, not H

	int m_inst_state, m_inst_substate;
	int m_icount, m_bcount, m_count_before_instruction_step;
	int m_irq_vector, m_taken_irq_vector;
	int m_irq_level, m_taken_irq_level;
	bool m_irq_nmi, m_standby_pending;
	u64 m_standby_time;

	// ACRSynth: ROM for fast instruction fetches (set by gt913_device)
	const u8 *m_fetch_rom;

	// ACRSynth: scheduler state
	u64 m_total_base;
	int m_slice;
	bool m_suspended;
	bool m_illegal;

	virtual void do_exec_full();
	virtual void do_exec_partial();
	static void add_event(u64 &event_time, u64 new_event);
	virtual void update_irq_filter() = 0;
	virtual void interrupt_taken() = 0;
	virtual void internal_update(u64 current_time) = 0;
	virtual void notify_standby(int state) = 0;
	void recompute_bcount(u64 event_time);
	virtual void irq_setup() = 0;

	u16 read16i(u32 adr);
	u8 read8(u32 adr);
	void write8(u32 adr, u8 data);
	u16 read16(u32 adr);
	void write16(u32 adr, u16 data);
	void internal(int cycles);
	void prefetch_switch(u32 pc, u16 ir) { m_NPC = pc & 0xffffff; m_PC = pc+2; m_PIR = ir; }
	void prefetch_done();
	void prefetch_done_noirq();
	void prefetch_done_notrace();
	void prefetch_done_noirq_notrace();
	void take_interrupt();
	void illegal();

	u8 do_addx8(u8 a, u8 b);
	u8 do_subx8(u8 a, u8 b);

	u8 do_inc8(u8 a, u8 b);
	u16 do_inc16(u16 a, u16 b);
	u32 do_inc32(u32 a, u32 b);

	u8 do_add8(u8 a, u8 b);
	u16 do_add16(u16 a, u16 b);
	u32 do_add32(u32 a, u32 b);

	u8 do_dec8(u8 a, u8 b);
	u16 do_dec16(u16 a, u16 b);
	u32 do_dec32(u32 a, u32 b);

	u8 do_sub8(u8 a, u8 b);
	u16 do_sub16(u16 a, u16 b);
	u32 do_sub32(u32 a, u32 b);

	u8 do_shal8(u8 v);
	u16 do_shal16(u16 v);
	u32 do_shal32(u32 v);

	u8 do_shar8(u8 v);
	u16 do_shar16(u16 v);
	u32 do_shar32(u32 v);

	u8 do_shll8(u8 v);
	u16 do_shll16(u16 v);
	u32 do_shll32(u32 v);

	u8 do_shlr8(u8 v);
	u16 do_shlr16(u16 v);
	u32 do_shlr32(u32 v);

	u8 do_rotl8(u8 v);
	u16 do_rotl16(u16 v);
	u32 do_rotl32(u32 v);

	u8 do_rotr8(u8 v);
	u16 do_rotr16(u16 v);
	u32 do_rotr32(u32 v);

	u8 do_rotxl8(u8 v);
	u16 do_rotxl16(u16 v);
	u32 do_rotxl32(u32 v);

	u8 do_rotxr8(u8 v);
	u16 do_rotxr16(u16 v);
	u32 do_rotxr32(u32 v);

	u8 do_shal2_8(u8 v);
	u16 do_shal2_16(u16 v);
	u32 do_shal2_32(u32 v);

	u8 do_shar2_8(u8 v);
	u16 do_shar2_16(u16 v);
	u32 do_shar2_32(u32 v);

	u8 do_shll2_8(u8 v);
	u16 do_shll2_16(u16 v);
	u32 do_shll2_32(u32 v);

	u8 do_shlr2_8(u8 v);
	u16 do_shlr2_16(u16 v);
	u32 do_shlr2_32(u32 v);

	u8 do_rotl2_8(u8 v);
	u16 do_rotl2_16(u16 v);
	u32 do_rotl2_32(u32 v);

	u8 do_rotr2_8(u8 v);
	u16 do_rotr2_16(u16 v);
	u32 do_rotr2_32(u32 v);

	u8 do_rotxl2_8(u8 v);
	u16 do_rotxl2_16(u16 v);
	u32 do_rotxl2_32(u32 v);

	u8 do_rotxr2_8(u8 v);
	u16 do_rotxr2_16(u16 v);
	u32 do_rotxr2_32(u32 v);

	void set_nzv8(u8 v);
	void set_nzv16(u16 v);
	void set_nzv32(u32 v);

	void set_nz16(u16 v);
	void set_nz32(u32 v);

	inline void r8_w(int reg, u8 val) {
		if(reg & 8)
			m_R[reg & 7] = (m_R[reg & 7] & 0xff00) | val;
		else
			m_R[reg & 7] = (m_R[reg & 7] & 0xff) | (val << 8);
	}

	inline u8 r8_r(int reg) {
		if(reg & 8)
			return m_R[reg & 7];
		else
			return m_R[reg & 7] >> 8;
	}

	inline void r16_w(int reg, u16 val) { m_R[reg & 0xf] = val; }
	inline u16 r16_r(int reg) { return m_R[reg & 0xf]; }

#define O(o) void o ## _full(); void o ## _partial()
	O(add_b_imm8_r8u); O(add_b_r8h_r8l); O(add_w_r16h_r16l);
	O(adds_l_one_r16l); O(adds_l_two_r16l);
	O(addx_b_imm8_r8u); O(addx_b_r8h_r8l);
	O(and_b_imm8_r8u); O(and_b_r8h_r8l);
	O(andc_imm8_ccr);
	O(band_imm3_abs8); O(band_imm3_r8l); O(band_imm3_r16ihh);
	O(bcc_rel8);
	O(bclr_imm3_abs8); O(bclr_imm3_r8l); O(bclr_imm3_r16ihh); O(bclr_r8h_abs8); O(bclr_r8h_r8l); O(bclr_r8h_r16ihh);
	O(bcs_rel8);
	O(beq_rel8);
	O(bf_rel8);
	O(bge_rel8);
	O(bgt_rel8);
	O(bhi_rel8);
	O(biand_imm3_abs8); O(biand_imm3_r8l); O(biand_imm3_r16ihh);
	O(bild_imm3_abs8); O(bild_imm3_r8l); O(bild_imm3_r16ihh);
	O(bior_imm3_abs8); O(bior_imm3_r8l); O(bior_imm3_r16ihh);
	O(bist_imm3_abs8); O(bist_imm3_r8l); O(bist_imm3_r16ihh);
	O(bixor_imm3_abs8); O(bixor_imm3_r8l); O(bixor_imm3_r16ihh);
	O(bld_imm3_abs8); O(bld_imm3_r8l); O(bld_imm3_r16ihh);
	O(ble_rel8);
	O(bls_rel8);
	O(blt_rel8);
	O(bmi_rel8);
	O(bne_rel8);
	O(bnot_imm3_abs8); O(bnot_imm3_r8l); O(bnot_imm3_r16ihh); O(bnot_r8h_abs8); O(bnot_r8h_r8l); O(bnot_r8h_r16ihh);
	O(bor_imm3_abs8); O(bor_imm3_r8l); O(bor_imm3_r16ihh);
	O(bpl_rel8);
	O(bset_imm3_abs8); O(bset_imm3_r8l); O(bset_imm3_r16ihh); O(bset_r8h_abs8); O(bset_r8h_r8l); O(bset_r8h_r16ihh);
	O(bsr_rel8);
	O(bst_imm3_abs8); O(bst_imm3_r8l); O(bst_imm3_r16ihh);
	O(bt_rel8);
	O(btst_imm3_abs8); O(btst_imm3_r8l); O(btst_imm3_r16ihh); O(btst_r8h_abs8); O(btst_r8h_r8l); O(btst_r8h_r16ihh);
	O(bvc_rel8);
	O(bvs_rel8);
	O(bxor_imm3_abs8); O(bxor_imm3_r8l); O(bxor_imm3_r16ihh);
	O(cmp_b_imm8_r8u); O(cmp_b_r8h_r8l); O(cmp_w_r16h_r16l);
	O(daa_b_r8l);
	O(das_b_r8l);
	O(dec_b_one_r8l);
	O(divxu_b_r8h_r16l);
	O(eepmov_b);
	O(inc_b_one_r8l);
	O(jmp_abs8i); O(jmp_abs16e); O(jmp_r16h);
	O(jsr_abs8i); O(jsr_abs16e); O(jsr_r16h);
	O(ldc_imm8_ccr); O(ldc_r8l_ccr);
	O(mov_b_abs16_r8l); O(mov_b_abs8_r8u); O(mov_b_imm8_r8u); O(mov_b_r8h_r8l); O(mov_b_r8l_abs16); O(mov_b_r8u_abs8); O(mov_b_r16ih_r8l); O(mov_b_r8l_r16ih); O(mov_b_r16d16h_r8l); O(mov_b_r8l_r16d16h); O(mov_b_r16ph_r8l); O(mov_b_r8l_pr16h);
	O(mov_w_abs16_r16l); O(mov_w_imm16_r16l); O(mov_w_r16h_r16l); O(mov_w_r16l_abs16); O(mov_w_r16ih_r16l); O(mov_w_r16l_r16ih); O(mov_w_r16ph_r16l); O(mov_w_r16l_pr16h); O(mov_w_r16l_r16d16h); O(mov_w_r16d16h_r16l);
	O(movfpe_abs16_r8l);
	O(movtpe_r8l_abs16);
	O(mulxu_b_r8h_r16l);
	O(neg_b_r8l);
	O(nop);
	O(not_b_r8l);
	O(or_b_imm8_r8u); O(or_b_r8h_r8l);
	O(orc_imm8_ccr);
	O(rotl_b_r8l);
	O(rotr_b_r8l);
	O(rotxl_b_r8l);
	O(rotxr_b_r8l);
	O(rte);
	O(rts);
	O(shal_b_r8l);
	O(shar_b_r8l);
	O(shll_b_r8l);
	O(shlr_b_r8l);
	O(sleep);
	O(stc_ccr_r8l); O(stc_exr_r8l);
	O(sub_b_r8h_r8l); O(sub_w_r16h_r16l);
	O(subs_l_one_r16l); O(subs_l_two_r16l);
	O(subx_b_imm8_r8u); O(subx_b_r8h_r8l);
	O(xor_b_imm8_r8u); O(xor_b_r8h_r8l);
	O(xorc_imm8_ccr);

	O(dispatch_0100);
	O(dispatch_01007800);
	O(dispatch_0110);
	O(dispatch_0120);
	O(dispatch_0130);
	O(dispatch_0140);
	O(dispatch_01407800);
	O(dispatch_01407880);
	O(dispatch_0141);
	O(dispatch_01417800);
	O(dispatch_01417880);
	O(dispatch_0160);
	O(dispatch_01c0);
	O(dispatch_01d0);
	O(dispatch_01e0);
	O(dispatch_01f0);
	O(dispatch_6a10);
	O(dispatch_6a18);
	O(dispatch_6a30);
	O(dispatch_6a38);
	O(dispatch_7800);
	O(dispatch_7b5c);
	O(dispatch_7bd4);
	O(dispatch_7c00);
	O(dispatch_7d00);
	O(dispatch_7e00);
	O(dispatch_7f00);

	O(state_reset);
	O(state_irq);
	O(state_dma);
#undef O
};

/* GT913 with the gz70sp memory map */
class gt913_device : public h8_device {
public:
	static constexpr u32 ROM_SIZE = 0x200000;
	static constexpr unsigned CYCLES_PER_SAMPLE = gt913_sound::CLOCKS_PER_SAMPLE / 2; // 104

	// ACRSynth: rom = 2 MB ROM (sample area already byteswapped by the host),
	// it must stay valid while the device is used
	explicit gt913_device(const u8 *rom);

	void reset();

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

	gt913_sci &midi_sci() { return m_sci1; }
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
	u8 m_iram[0x500];       // 0xfac0-0xffbf
	u8 m_xram[0x2000];      // data space 0x300000-0x301fff (mirrored)

	u16 m_banknum;
	u8 m_syscr;

	/* 2x ADC */
	bool m_adc_enable, m_adc_channel;
	u8 m_adc_data[2];

	/* 3x 8-bit I/O ports (h8_port_device, mask 0) */
	u8 m_port_dr[3], m_port_ddr[3];

	/* key controller (gt913_kbd_hle_device without keys) */
	u16 m_kbd_status;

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
