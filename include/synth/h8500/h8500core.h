// license:BSD-3-Clause
// copyright-holders:R. Belmont, AJR, Olivier Galibert

/***************************************************************************
    Hitachi H8/500 family base cpu emulation (h8500_device), used by the
    engines TG100 (H8/520) and SC-88 (H8/510)

    ACRSynth: standalone port of MAME (mamedev/mame commit 148ff819fe7d)
      src/devices/cpu/h8500/h8500.cpp, h8500.h   (R. Belmont, AJR,
                                                   Olivier Galibert)
    and the generated instruction file h8500.hxx (h8500make.py from
    h8500.lst, mode s, unchanged). Removed: the MAME device / scheduler /
    address space / save state / debugger framework, DTC / DMA and
    requested states (not used by the H8/520 core). The derived CPU
    implements the memory map (program_read8() ..), the interrupt filter
    and the peripherals. An unimplemented instruction stops the CPU and
    sets illegal_hit() instead of fatalerror(). Written for C++14.
***************************************************************************/

#ifndef ACRSYNTH_H8500CORE_H
#define ACRSYNTH_H8500CORE_H

#include <stddef.h>
#include <stdint.h>

namespace H8500Emu {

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

class h8500_device {
public:
	virtual ~h8500_device() {}

	void set_irq(int irq_vector, int irq_level, bool irq_nmi);

	// ACRSynth: cycle bookkeeping of the MAME scheduler (CPU cycles =
	// clock / 2, execute_clocks_to_cycles)
	u64 total_cycles() const { return m_total_base + u64(m_slice - m_icount); }
	u64 standby_time() const { return m_standby_time; }
	int standby() const { return m_suspended ? 1 : 0; }
	void internal_update() { internal_update(total_cycles()); }
	bool illegal_hit() const { return m_illegal; }
	u32 pc() const { return u32(m_cp) << 16 | m_ppc; }

protected:
	// Execution states, must match what's in the .lst file
	enum {
		STATE_RESET = 0x10000,
		STATE_IRQ   = 0x10001,
		STATE_DMA   = 0x10002,
		STATE_DTC   = 0x10003
	};

	// Status register bit layout
	enum : u16 {
		SR_C  = 0x0001,
		SR_V  = 0x0002,
		SR_Z  = 0x0004,
		SR_N  = 0x0008,
		SR_I0 = 0x0100,
		SR_I1 = 0x0200,
		SR_I2 = 0x0400,
		SR_T  = 0x8000,

		SR_MASK = SR_T | SR_I2 | SR_I1 | SR_I0 | SR_N | SR_Z | SR_V | SR_C
	};

	enum { SUSPEND_REASON_CLOCK = 1 };

	// Bit position in the EA prefix byte (m_ir[0]) that selects the
	// operation size for general-form opcodes: 0 -> byte, 1 -> word.
	static constexpr u8 OP_WIDTH = 3;

	explicit h8500_device(u8 mode);

	// ACRSynth: device_start() + device_reset()
	void reset();
	void execute_run();

	// ACRSynth: memory access, implemented by the CPU with its machine map
	virtual u8 program_read8(u32 adr) = 0;
	virtual void program_write8(u32 adr, u8 data) = 0;
	virtual u16 program_read16(u32 adr) = 0;
	virtual void program_write16(u32 adr, u16 data) = 0;

	// ACRSynth: the generated code reads single bytes through m_program
	struct program_space {
		h8500_device *m_cpu;
		u8 read_byte(u32 adr) { return m_cpu->program_read8(adr); }
	} m_program_space, *m_program;

	virtual void internal_update(u64 current_time) = 0;
	virtual void notify_standby(int state) = 0;

	// ACRSynth: MAME framework replacements
	bool access_to_be_redone() { return false; }
	bool access_to_be_redone_noclear() { return false; }
	void debugger_exception_hook(int) {}
	void suspend(int, bool) { m_suspended = true; m_icount = 0; }
	void resume(int) { m_suspended = false; }
	struct standby_cb_t { void operator()(int) {} } m_standby_cb;
	void logerror(const char *, ...) {}
	void fatalerror(const char *, ...) { m_illegal = true; m_icount = 0; }

	u8 mode_control() const { return m_mode_control; }
	bool h8_maximum_mode() const { return m_mode_control == 3 || m_mode_control == 4; }

	// Instruction-fetch memory accessors (read from the code page).
	u8  read8i(u32 adr);
	u16 read16i(u32 adr);

	// Reads the next byte or word at the current PC and advance the PC.
	u8  read_imm8();
	u16 read_imm16();

	// General memory accessors
	u8   read8(u32 adr);
	void write8(u32 adr, u8 data);
	u16  read16(u32 adr);
	void write16(u32 adr, u16 data);

	// Cycle-count adjustments.
	void internal(int cycles) { m_icount -= cycles; }

	// Dispatch / prefetch state-machine hooks.
	void prefetch_done();
	void prefetch_done_noirq();
	void prefetch_switch(u32 pc, u8 ir) { m_npc = pc & 0xffffff; m_pc = pc + 1; m_pir = ir; }

	virtual void take_interrupt();
	virtual void interrupt_taken() {}
	virtual void irq_setup() {}
	virtual void update_irq_filter() {}
	virtual void illegal();

	static void add_event(u64 &event_time, u64 new_event);
	void recompute_bcount(u64 event_time);

	// Helper to get the current 24-bit CP:PC address
	u32 pc24() const { return (u32(m_cp) << 16) | m_pc; }

	// Effective address prefix helpers
	u32 ea_addr();
	void ea_commit();
	int ea_overhead() const;
	int ea_align() const;
	void ea_time(int reg, int mem, int imm)
	{
		const u8 ea = m_ir[0];
		internal(((ea & 0xf0) == 0xa0) ? reg : (ea == 0x04 || ea == 0x0c) ? imm : mem);
	}
	u8   read_ea_8();
	void write_ea_8(u8 val);
	u16  read_ea_16();
	void write_ea_16(u16 val);

	// For instructions with an EA prefix, this returns the actual
	// opcode byte that follows the prefix.
	u8 op_byte() const { return m_inst_state & 0xff; }

	// Register access helpers
	u8 r8_r(int reg) const { return m_r[reg & 7] & 0xff; }
	void r8_w(int reg, u8 val) {
		m_r[reg & 7] &= 0xff00;
		m_r[reg & 7] |= val;
	}
	u16  r16_r(int reg) const  { return m_r[reg & 7]; }
	void r16_w(int reg, u16 v) { m_r[reg & 7] = v; }

	void do_exec_full();
	void do_exec_partial();

	u16 m_pc;       // Current program counter
	u16 m_ppc;      // Previous program counter, the start of the currently executing instruction
	u16 m_sr;       // Status register (low 8 bits are CCR)
	u8 m_cp;        // Code page
	u8 m_dp;        // Data page
	u8 m_ep;        // Extra page
	u8 m_tp;        // sTack page
	u8 m_br;        // Base register
	u16 m_r[8];

	u32 m_npc;            // 24-bit address of the just-prefetched byte
	u8  m_pir;            // Prefetched byte
	u8  m_ir[8];          // Current instruction bytes
	u8  m_ea_op_bytes;    // Length of current EA prefix

	u32  m_ea_addr_cache;
	bool m_ea_addr_cached;
	bool m_ea_committed;

	u32 m_tmp1, m_tmp2, m_tmp3, m_tmp4;

	int m_inst_state, m_inst_substate, m_requested_state;
	int  m_irq_vector, m_taken_irq_vector;
	int  m_irq_level, m_taken_irq_level;
	bool m_irq_nmi, m_standby_pending;
	u64 m_standby_time;

	int m_icount, m_bcount;
	int m_count_before_instruction_step;

	// ACRSynth: replaces the MAME scheduler (cycles before the current slice,
	// length of the current slice), software standby and the illegal stop
	u64 m_total_base;
	int m_slice;
	bool m_suspended;
	bool m_illegal;

#define O(o) void o ## _full(); void o ## _partial()
	O(nop); O(add); O(add_q); O(adds); O(addx); O(and); O(andc);
	O(bclr); O(bclr_imm); O(bnot); O(bnot_imm); O(bset); O(bset_imm);
	O(bsr); O(bsr_rel16); O(btst_imm); O(btst_rn);
	O(bt); O(bf); O(bhi); O(bls); O(bcc); O(bcs); O(bne); O(beq);
	O(bvc); O(bvs); O(bpl); O(bmi); O(bge); O(blt); O(bgt); O(ble);
	O(bt_w); O(bf_w); O(bhi_w); O(bls_w); O(bcc_w); O(bcs_w); O(bne_w); O(beq_w);
	O(bvc_w); O(bvs_w); O(bpl_w); O(bmi_w); O(bge_w); O(blt_w); O(bgt_w); O(ble_w);
	O(clr); O(cmp_b); O(cmp_w); O(cmp_ea_8); O(cmp_ea_16); O(cmp_ea_rd);
	O(dadd); O(divxu); O(exts); O(extu);
	O(jmp); O(jmp_d8r); O(jmp_d16r); O(jmp_rn);
	O(jsr); O(jsr_d8r); O(jsr_d16r); O(jsr_rn);
	O(ldc); O(ldm); O(link); O(link_16);
	O(mov_b_imm); O(mov_w_imm); O(mov_b_imm_ea); O(mov_w_imm_ea);
	O(mov_aa8_rn); O(mov_rn_aa8); O(movf_load); O(movf_store); O(movg_r); O(movg_w);
	O(mulxu); O(neg); O(not); O(or); O(orc);
	O(pjmp); O(pjmp_rn); O(pjsr); O(pjsr_rn); O(prtd); O(prtd_16); O(prts);
	O(rotl); O(rotr); O(rotxl); O(rotxr); O(rte); O(rtd); O(rtd_16); O(rts);
	O(scb_f); O(scb_ne); O(scb_eq);
	O(shal); O(shar); O(shll); O(shlr); O(sleep); O(stc); O(stm);
	O(sub); O(subs); O(subx); O(swap); O(tas); O(trapa); O(trap_vs); O(tst);
	O(unlk); O(xch); O(xor); O(xorc);
	O(dispatch_00); O(dispatch_01); O(dispatch_06); O(dispatch_07); O(dispatch_08); O(dispatch_11);
	O(state_reset); O(state_irq);
	O(ea_04); O(ea_0c);
	O(ea_05); O(ea_0d); O(ea_15); O(ea_1d);
	O(ea_a0); O(ea_b0); O(ea_c0); O(ea_d0);
	O(ea_e0); O(ea_f0);
#undef O

private:
	// flags helpers
	u16 nz8(u8 val);
	u16 nz16(u16 val);
	u16 nz32(u32 val);

	// opcode helpers
	u8 do_add8(u8 a, u8 b);
	u16 do_add16(u16 a, u16 b);
	u8 do_sub8(u8 a, u8 b);
	u16 do_sub16(u16 a, u16 b);
	u8 do_shll8(u8 a);
	u16 do_shll16(u16 a);
	u8 do_shlr8(u8 a);
	u16 do_shlr16(u16 a);
	u8 do_rotl8(u8 v);
	u16 do_rotl16(u16 v);
	u8 do_rotr8(u8 v);
	u16 do_rotr16(u16 v);
	u8 do_addx8(u8 a, u8 b);
	u16 do_addx16(u16 a, u16 b);
	u16 do_adds16(u16 a, u16 b);
	u8 do_subx8(u8 a, u8 b);
	u16 do_subx16(u16 a, u16 b);
	u8 do_subs8(u8 a, u8 b);
	u16 do_subs16(u16 a, u16 b);
	u8 do_dadd8(u8 a, u8 b);
	u8 do_rotxl8(u8 v);
	u16 do_rotxl16(u16 v);
	u8 do_rotxr8(u8 v);
	u16 do_rotxr16(u16 v);
	u8 do_shal8(u8 v);
	u16 do_shal16(u16 v);
	u8 do_shar8(u8 v);
	u16 do_shar16(u16 v);

	u8 m_mode_control;
};

} // namespace H8500Emu

#endif // ACRSYNTH_H8500CORE_H
