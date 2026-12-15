// license:BSD-3-Clause
// copyright-holders:Aaron Giles

/***************************************************************************
    Hitachi HD6301Y0 (6800 family MCU) for the engine Home Keys
    (Yamaha PSR-11, PSS-170)

    ACRSynth: standalone port of MAME (mamedev/mame commit 148ff819fe7d)
      src/devices/cpu/m6800/m6800.cpp, m6800.h  (Aaron Giles)
      src/devices/cpu/m6800/m6801.cpp, m6801.h  (Aaron Giles)
    and the instruction file 6800ops.hxx (unchanged). Kept: the 6800 core
    with the HD6301 instruction set and cycle table, the HD6301X/Y timers
    (free running counter, OCR1/OCR2, timer 2), ports 1-7, port 6 control,
    RAM control and software standby. Removed: the MAME device / scheduler /
    address space / save state / debugger framework, the SCI (no serial
    port is wired on these keyboards: the registers only store values),
    port 3 handshake, input capture, NVRAM and the other 6801 variants.
    The derived machine implements the external bus (ext_read / ext_write)
    and the port pins (port_input / port_output).
    Written for C++14 (the Circle build).
***************************************************************************/

#ifndef ACRSYNTH_HD6301EMU_H
#define ACRSYNTH_HD6301EMU_H

#include <stddef.h>
#include <stdint.h>

namespace HD6301Emu {

typedef uint8_t u8;
typedef uint16_t u16;
typedef uint32_t u32;
typedef uint64_t u64;
typedef int8_t s8;
typedef int16_t s16;
typedef int32_t s32;

inline unsigned BIT(unsigned x, unsigned n) { return (x >> n) & 1; }

// ACRSynth: MAME PAIR for a little-endian host (x86, ARM)
union PAIR {
	struct { u8 l, h, h2, h3; } b;
	struct { u16 l, h; } w;
	struct { s8 l, h, h2, h3; } sb;
	struct { s16 l, h; } sw;
	u32 d;
};

class m6800_cpu_device {
public:
	typedef void (m6800_cpu_device::*op_func)();

	virtual ~m6800_cpu_device() {}

	// ACRSynth: execution interface (cycles = E clock = XTAL / 4)
	void reset();
	void run(int cycles);
	u64 total_cycles() const { return m_total_cycles; }
	void set_irq_line(int line, int state);
	void set_nmi_line(int state);
	bool illegal_hit() const { return m_illegal_hit; }
	u16 pc() const { return m_pc.w.l; }

protected:
	enum {
		M6800_WAI = 8,    // set when WAI is waiting for an interrupt
		M6800_SLP = 0x10  // HD63701 only
	};
	enum { CLEAR_LINE = 0, ASSERT_LINE = 1 };

	m6800_cpu_device(const op_func *insn, const u8 *cycles);

	virtual void device_reset();
	virtual void execute_one();

	// ACRSynth: memory access of the derived CPU (MAME address space)
	virtual u8 read_byte(u16 address) = 0;
	virtual void write_byte(u16 address, u8 data) = 0;

	PAIR m_ppc;         // Previous program counter
	PAIR m_pc;          // Program counter
	PAIR m_s;           // Stack pointer
	PAIR m_x;           // Index register
	PAIR m_d;           // Accumulators
	PAIR m_ea;          // effective address (temporary variable)
	u8 m_cc;            // Condition codes
	u8 m_wai_state;     // WAI opcode state (or sleep opcode state)
	u8 m_nmi_state;     // NMI line state
	u8 m_nmi_pending;   // NMI pending
	u8 m_irq_state[5];  // IRQ line state [IRQ1,TIN,IS3,..]

	const op_func *m_insn;
	const u8 *m_cycles; // clock cycle of instruction table
	int m_icount;
	u64 m_total_cycles; // ACRSynth: cycles executed since construction
	bool m_illegal_hit; // ACRSynth: illegal opcode trap (bad ROM)
	bool m_halted;      // ACRSynth: clock stopped (standby) until reset

	static const u8 flags8i[256];
	static const u8 flags8d[256];

	u32 RM16(u32 Addr);
	void WM16(u32 Addr, PAIR *p);

	void enter_interrupt(const char *message, u16 irq_vector);
	virtual bool check_irq1_enabled();
	virtual void check_irq2() { }
	virtual void check_irq_lines();
	virtual void increment_counter(int amount);
	virtual void eat_cycles();
	virtual void cleanup_counters() { }
	virtual void take_trap() { }

	// ACRSynth: MAME logging is dropped
	void logerror(const char *, ...) { }

	void aba();
	void abx();
	void adca_di();
	void adca_ex();
	void adca_im();
	void adca_ix();
	void adcb_di();
	void adcb_ex();
	void adcb_im();
	void adcb_ix();
	void adcx_im();
	void adda_di();
	void adda_ex();
	void adda_im();
	void adda_ix();
	void addb_di();
	void addb_ex();
	void addb_im();
	void addb_ix();
	void addd_di();
	void addd_ex();
	void addx_ex();
	void addd_im();
	void addd_ix();
	void aim_di();
	void aim_ix();
	void anda_di();
	void anda_ex();
	void anda_im();
	void anda_ix();
	void andb_di();
	void andb_ex();
	void andb_im();
	void andb_ix();
	void asl_ex();
	void asl_ix();
	void asla();
	void aslb();
	void asld();
	void asr_ex();
	void asr_ix();
	void asra();
	void asrb();
	void bcc();
	void bcs();
	void beq();
	void bge();
	void bgt();
	void bhi();
	void bita_di();
	void bita_ex();
	void bita_im();
	void bita_ix();
	void bitb_di();
	void bitb_ex();
	void bitb_im();
	void bitb_ix();
	void ble();
	void bls();
	void blt();
	void bmi();
	void bne();
	void bpl();
	void bra();
	void brn();
	void bsr();
	void bvc();
	void bvs();
	void cba();
	void clc();
	void cli();
	void clr_ex();
	void clr_ix();
	void clra();
	void clrb();
	void clv();
	void cmpa_di();
	void cmpa_ex();
	void cmpa_im();
	void cmpa_ix();
	void cmpb_di();
	void cmpb_ex();
	void cmpb_im();
	void cmpb_ix();
	void cmpx_di();
	void cmpx_ex();
	void cmpx_im();
	void cmpx_ix();
	void com_ex();
	void com_ix();
	void coma();
	void comb();
	void daa();
	void dec_ex();
	void dec_ix();
	void deca();
	void decb();
	void des();
	void dex();
	void eim_di();
	void eim_ix();
	void eora_di();
	void eora_ex();
	void eora_im();
	void eora_ix();
	void eorb_di();
	void eorb_ex();
	void eorb_im();
	void eorb_ix();
	void illegl1();
	void illegl2();
	void illegl3();
	void inc_ex();
	void inc_ix();
	void inca();
	void incb();
	void ins();
	void inx();
	void jmp_ex();
	void jmp_ix();
	void jsr_di();
	void jsr_ex();
	void jsr_ix();
	void lda_di();
	void lda_ex();
	void lda_im();
	void lda_ix();
	void ldb_di();
	void ldb_ex();
	void ldb_im();
	void ldb_ix();
	void ldd_di();
	void ldd_ex();
	void ldd_im();
	void ldd_ix();
	void lds_di();
	void lds_ex();
	void lds_im();
	void lds_ix();
	void ldx_di();
	void ldx_ex();
	void ldx_im();
	void ldx_ix();
	void lsr_ex();
	void lsr_ix();
	void lsra();
	void lsrb();
	void lsrd();
	void mul();
	void neg_ex();
	void neg_ix();
	void nega();
	void negb();
	void nop();
	void oim_di();
	void oim_ix();
	void ora_di();
	void ora_ex();
	void ora_im();
	void ora_ix();
	void orb_di();
	void orb_ex();
	void orb_im();
	void orb_ix();
	void psha();
	void pshb();
	void pshx();
	void pula();
	void pulb();
	void pulx();
	void rol_ex();
	void rol_ix();
	void rola();
	void rolb();
	void ror_ex();
	void ror_ix();
	void rora();
	void rorb();
	void rti();
	void rts();
	void sba();
	void sbca_di();
	void sbca_ex();
	void sbca_im();
	void sbca_ix();
	void sbcb_di();
	void sbcb_ex();
	void sbcb_im();
	void sbcb_ix();
	void sec();
	void sei();
	void sev();
	void slp();
	void sta_di();
	void sta_ex();
	void sta_im();
	void sta_ix();
	void stb_di();
	void stb_ex();
	void stb_im();
	void stb_ix();
	void std_di();
	void std_ex();
	void std_im();
	void std_ix();
	void sts_di();
	void sts_ex();
	void sts_im();
	void sts_ix();
	void stx_di();
	void stx_ex();
	void stx_im();
	void stx_ix();
	void suba_di();
	void suba_ex();
	void suba_im();
	void suba_ix();
	void subb_di();
	void subb_ex();
	void subb_im();
	void subb_ix();
	void subd_di();
	void subd_ex();
	void subd_im();
	void subd_ix();
	void swi();
	void tab();
	void tap();
	void tba();
	void tim_di();
	void tim_ix();
	void tpa();
	void tst_ex();
	void tst_ix();
	void tsta();
	void tstb();
	void tsx();
	void txs();
	void undoc1();
	void undoc2();
	void wai();
	void xgdx();
	void cpx_di();
	void cpx_ex();
	void cpx_im();
	void cpx_ix();
	void trap();
	void btst_ix();
	void stx_nsc();
};

// HD6301X / HD6301Y peripherals (m6801_cpu_device .. hd6301y_cpu_device)
class hd6301y_device : public m6800_cpu_device {
public:
	enum {
		M6801_IRQ_LINE = 0,
		M6801_TIN_LINE,  // P20/TIN Input Capture line (edge sense)
		M6801_IS3_LINE,  // SC1/IOS/IS3 (P54/IS on HD6301Y)
		HD6301_IRQ1_LINE = M6801_IRQ_LINE,
		HD6301_IRQ2_LINE = M6801_IS3_LINE + 1
	};

	// ROM: 16 KB internal mask ROM at 0xc000 (copied by the caller, kept)
	hd6301y_device(const u8 *rom);

	// software standby (RAM control bit 5 cleared): the clock stops until reset
	bool standby() const { return m_standby; }

protected:
	virtual void device_reset() override;

	// ACRSynth: external bus and port pins of the machine
	// port: 0..6 = ports 1..7; output gets the pin levels (inputs = 1)
	virtual u8 ext_read(u16 address) { (void)address; return 0; }
	virtual void ext_write(u16 address, u8 data) { (void)address; (void)data; }
	virtual u8 port_input(int port) { (void)port; return 0xff; }
	virtual void port_output(int port, u8 data, u8 ddr) { (void)port; (void)data; (void)ddr; }

	virtual u8 read_byte(u16 address) override;
	virtual void write_byte(u16 address, u8 data) override;

	virtual bool check_irq1_enabled() override;
	virtual void check_irq2() override;
	virtual void increment_counter(int amount) override;
	virtual void eat_cycles() override;
	virtual void cleanup_counters() override;
	virtual void take_trap() override;

private:
	static const u8 cycles_63701[256];
	static const op_func hd63701_insn[256];

	u8 io_read(u8 offset);
	void io_write(u8 offset, u8 data);

	bool check_irq2_ici();
	bool check_irq2_oci();
	bool check_irq2_toi();
	bool check_irq2_sci();
	void take_irq2(const char *message, u16 irq_vector);
	void set_timer_event();
	void modified_counters();
	void check_timer_event();
	void increment_t2cnt(int amount);
	void write_port2();
	void clear_pending_isf();
	void out_port(int port);

	const u8 *m_rom;
	u8 m_internal_ram[256];

	u8 m_port_ddr[4];
	u8 m_port_data[4];
	u8 m_portx_ddr[2];   // ports 5, 6
	u8 m_portx_data[3];  // ports 5, 6, 7
	u8 m_tcsr;           // Timer Control and Status Register
	u8 m_pending_tcsr;   // pending IRQ flag for clear IRQflag process
	u8 m_tcsr2, m_pending_tcsr2;
	u8 m_ram_ctrl;
	u8 m_p6csr;
	bool m_pending_isf_clear;
	bool m_port2_written;
	PAIR m_counter;      // free running counter
	PAIR m_output_compare[2];
	PAIR m_timer_over;
	u32 m_timer_next;    // point of next timer event
	u16 m_input_capture;
	u8 m_latch09;

	u8 m_t2cnt, m_tconr, m_tcsr3;
	bool m_tout3, m_t2cnt_written;

	// SCI registers (not emulated, see above)
	u8 m_trcsr, m_rmcr, m_rdr, m_tdr;

	bool m_standby;
};

} // namespace HD6301Emu

#endif
