// license:BSD-3-Clause
// copyright-holders:Olivier Galibert

/***************************************************************************
    H8/300 base cpu emulation (h8_device), shared by the GT913 (engine
    GZ-70SP) and the H8/300H based CPUs (engine XG)

    ACRSynth: standalone port of MAME (mamedev/mame commit 148ff819fe7d)
      src/devices/cpu/h8/h8.cpp, h8.h            (Olivier Galibert)
    and the generated instruction file h8.hxx (h8make.py from h8.lst,
    unchanged). Removed: the MAME device / scheduler / address space /
    save state / debugger framework, DTC, trace and requested states.
    The derived CPU implements the memory map (program_read8() ..) and
    may register directly readable / writable 2 KB pages (fast paths).
    Written for C++14 (the Circle build).
***************************************************************************/

#ifndef ACRSYNTH_H8CORE_H
#define ACRSYNTH_H8CORE_H

#include <stddef.h>
#include <stdint.h>

namespace H8Emu {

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

// ACRSynth: DMA channel state used by the generated state_dma (h8.hxx);
// CPUs without DMA (GT913) never select a channel.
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
	virtual ~h8gen_dma_device() {}
	virtual void count_last(int) {}
	virtual void count_done(int) {}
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

	// ACRSynth: memory access, implemented by the CPU with its machine map
	// (slow path of the accessors below)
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

	// ACRSynth: fast paths. The address space is split into 2 KB pages; a
	// non-null entry is a pointer p with p[adr] = byte at address adr for
	// every adr in the page (set with map_fetch / map_read / map_write).
	static constexpr unsigned PAGE_SHIFT = 11;
	static constexpr unsigned PAGE_COUNT = 1u << (24 - PAGE_SHIFT);
	u32 m_addr_mask;        // 0xffff (16-bit space) or 0xffffff
	const u8 *m_fetch_page[PAGE_COUNT];
	const u8 *m_read_page[PAGE_COUNT];
	u8 *m_write_page[PAGE_COUNT];

	// map [start, end) (page aligned) to mem (mem[0] = byte at start)
	void map_fetch(u32 start, u32 end, const u8 *mem);
	void map_read(u32 start, u32 end, const u8 *mem);
	void map_write(u32 start, u32 end, u8 *mem);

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
	virtual bool exr_in_stack() const { return false; }
	// ACRSynth: only called by the H8/300H trapa instruction
	virtual int trapa_setup() { return 0; }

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

} // namespace H8Emu

#endif // ACRSYNTH_H8CORE_H
