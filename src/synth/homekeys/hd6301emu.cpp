// license:BSD-3-Clause
// copyright-holders:Aaron Giles

/***************************************************************************
    Hitachi HD6301Y0 for the engine Home Keys (see hd6301emu.h)

    ACRSynth: standalone port of MAME (mamedev/mame commit 148ff819fe7d)
    src/devices/cpu/m6800/m6800.cpp and m6801.cpp. The 6800 core and the
    HD6301X/Y code are copied with the MAME framework replaced by plain
    members; changes are marked "ACRSynth:".
***************************************************************************/

#include "synth/homekeys/hd6301emu.h"

namespace HD6301Emu {

#define pPPC    m_ppc
#define pPC     m_pc
#define pS      m_s
#define pX      m_x
#define pD      m_d

#define PC      m_pc.w.l
#define PCD     m_pc.d
#define S       m_s.w.l
#define SD      m_s.d
#define X       m_x.w.l
#define D       m_d.w.l
#define A       m_d.b.h
#define B       m_d.b.l
#define CC      m_cc

#define EAD     m_ea.d
#define EA      m_ea.w.l

/* memory interface */

/****************************************************************************/
/* Read a byte from given memory location                                   */
/****************************************************************************/
#define RM(Addr) (read_byte(Addr)) // ACRSynth: virtual memory access

/****************************************************************************/
/* Write a byte to given memory location                                    */
/****************************************************************************/
#define WM(Addr,Value) (write_byte(Addr,Value))

/****************************************************************************/
/* M6800_RDOP() is identical to M6800_RDMEM() except it is used for reading */
/* opcodes. In case of system with memory mapped I/O, this function can be  */
/* used to greatly speed up emulation                                       */
/****************************************************************************/
#define M_RDOP(Addr) (read_byte(Addr))

/****************************************************************************/
/* M6800_RDOP_ARG() is identical to M6800_RDOP() but it's used for reading  */
/* opcode arguments. This difference can be used to support systems that    */
/* use different encoding mechanisms for opcodes and opcode arguments       */
/****************************************************************************/
#define M_RDOP_ARG(Addr) (read_byte(Addr))

/* macros to access memory */
#define IMMBYTE(b)  b = M_RDOP_ARG(PCD); PC++
#define IMMWORD(w)  w.d = (M_RDOP_ARG(PCD)<<8) | M_RDOP_ARG((PCD+1)&0xffff); PC+=2

#define PUSHBYTE(b) WM(SD,b); --S
#define PUSHWORD(w) WM(SD,w.b.l); --S; WM(SD,w.b.h); --S
#define PULLBYTE(b) S++; b = RM(SD)
#define PULLWORD(w) S++; w.d = RM(SD)<<8; S++; w.d |= RM(SD)

/* CC masks                       HI NZVC
                                7654 3210   */
#define CLR_HNZVC   CC&=0xd0
#define CLR_NZV     CC&=0xf1
#define CLR_HNZC    CC&=0xd2
#define CLR_NZVC    CC&=0xf0
#define CLR_Z       CC&=0xfb
#define CLR_ZC      CC&=0xfa
#define CLR_C       CC&=0xfe

/* macros for CC -- CC bits affected should be reset before calling */
#define SET_Z(a)        if(!(a))SEZ
#define SET_Z8(a)       SET_Z(u8(a))
#define SET_Z16(a)      SET_Z(u16(a))
#define SET_N8(a)       CC|=(((a)&0x80)>>4)
#define SET_N16(a)      CC|=(((a)&0x8000)>>12)
#define SET_H(a,b,r)    CC|=((((a)^(b)^(r))&0x10)<<1)
#define SET_C8(a)       CC|=(((a)&0x100)>>8)
#define SET_C16(a)      CC|=(((a)&0x10000)>>16)
#define SET_V8(a,b,r)   CC|=((((a)^(b)^(r)^((r)>>1))&0x80)>>6)
#define SET_V16(a,b,r)  CC|=((((a)^(b)^(r)^((r)>>1))&0x8000)>>14)

const u8 m6800_cpu_device::flags8i[256]= /* increment */
{
0x04,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
0x0a,0x08,0x08,0x08,0x08,0x08,0x08,0x08,0x08,0x08,0x08,0x08,0x08,0x08,0x08,0x08,
0x08,0x08,0x08,0x08,0x08,0x08,0x08,0x08,0x08,0x08,0x08,0x08,0x08,0x08,0x08,0x08,
0x08,0x08,0x08,0x08,0x08,0x08,0x08,0x08,0x08,0x08,0x08,0x08,0x08,0x08,0x08,0x08,
0x08,0x08,0x08,0x08,0x08,0x08,0x08,0x08,0x08,0x08,0x08,0x08,0x08,0x08,0x08,0x08,
0x08,0x08,0x08,0x08,0x08,0x08,0x08,0x08,0x08,0x08,0x08,0x08,0x08,0x08,0x08,0x08,
0x08,0x08,0x08,0x08,0x08,0x08,0x08,0x08,0x08,0x08,0x08,0x08,0x08,0x08,0x08,0x08,
0x08,0x08,0x08,0x08,0x08,0x08,0x08,0x08,0x08,0x08,0x08,0x08,0x08,0x08,0x08,0x08,
0x08,0x08,0x08,0x08,0x08,0x08,0x08,0x08,0x08,0x08,0x08,0x08,0x08,0x08,0x08,0x08
};


const u8 m6800_cpu_device::flags8d[256]= /* decrement */
{
0x04,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x02,
0x08,0x08,0x08,0x08,0x08,0x08,0x08,0x08,0x08,0x08,0x08,0x08,0x08,0x08,0x08,0x08,
0x08,0x08,0x08,0x08,0x08,0x08,0x08,0x08,0x08,0x08,0x08,0x08,0x08,0x08,0x08,0x08,
0x08,0x08,0x08,0x08,0x08,0x08,0x08,0x08,0x08,0x08,0x08,0x08,0x08,0x08,0x08,0x08,
0x08,0x08,0x08,0x08,0x08,0x08,0x08,0x08,0x08,0x08,0x08,0x08,0x08,0x08,0x08,0x08,
0x08,0x08,0x08,0x08,0x08,0x08,0x08,0x08,0x08,0x08,0x08,0x08,0x08,0x08,0x08,0x08,
0x08,0x08,0x08,0x08,0x08,0x08,0x08,0x08,0x08,0x08,0x08,0x08,0x08,0x08,0x08,0x08,
0x08,0x08,0x08,0x08,0x08,0x08,0x08,0x08,0x08,0x08,0x08,0x08,0x08,0x08,0x08,0x08,
0x08,0x08,0x08,0x08,0x08,0x08,0x08,0x08,0x08,0x08,0x08,0x08,0x08,0x08,0x08,0x08
};

#define SET_FLAGS8I(a)      {CC|=flags8i[(a)&0xff];}
#define SET_FLAGS8D(a)      {CC|=flags8d[(a)&0xff];}

/* combos */
#define SET_NZ8(a)          {SET_N8(a);SET_Z8(a);}
#define SET_NZ16(a)         {SET_N16(a);SET_Z16(a);}
#define SET_FLAGS8(a,b,r)   {SET_N8(r);SET_Z8(r);SET_V8(a,b,r);SET_C8(r);}
#define SET_FLAGS16(a,b,r)  {SET_N16(r);SET_Z16(r);SET_V16(a,b,r);SET_C16(r);}

/* for treating an u8 as a signed s16 */
#define SIGNED(b) (s16(b&0x80?b|0xff00:b))

/* Macros for addressing modes */
#define DIRECT IMMBYTE(EAD)
#define IMM8 EA=PC++
#define IMM16 {EA=PC;PC+=2;}
#define EXTENDED IMMWORD(m_ea)
#define INDEXED {EA=X+(u8)M_RDOP_ARG(PCD);PC++;}

/* macros to set status flags */
#if defined(SEC)
#undef SEC
#endif
#define SEC CC|=0x01
#define CLC CC&=0xfe
#define SEZ CC|=0x04
#define CLZ CC&=0xfb
#define SEN CC|=0x08
#define CLN CC&=0xf7
#define SEV CC|=0x02
#define CLV CC&=0xfd
#define SEH CC|=0x20
#define CLH CC&=0xdf
#define SEI CC|=0x10
#define CLI CC&=~0x10

/* macros for convenience */
#define DIRBYTE(b) {DIRECT;b=RM(EAD);}
#define DIRWORD(w) {DIRECT;w.d=RM16(EAD);}
#define EXTBYTE(b) {EXTENDED;b=RM(EAD);}
#define EXTWORD(w) {EXTENDED;w.d=RM16(EAD);}

#define IDXBYTE(b) {INDEXED;b=RM(EAD);}
#define IDXWORD(w) {INDEXED;w.d=RM16(EAD);}

/* Macros for branch instructions */
#define BRANCH(f) {IMMBYTE(t);if(f){PC+=SIGNED(t);}}
#define NXORV  ((CC&0x08)^((CC&0x02)<<2))
#define NXORC  ((CC&0x08)^((CC&0x01)<<3))

/* include the opcode functions */
#include "6800ops.hxx"

/****************************************************************************/
/* 6800 core (m6800.cpp)                                                    */
/****************************************************************************/

// ACRSynth: constructor = MAME constructor + device_start
m6800_cpu_device::m6800_cpu_device(const op_func *insn, const u8 *cycles)
	: m_insn(insn), m_cycles(cycles), m_icount(0), m_total_cycles(0), m_illegal_hit(false), m_halted(false)
{
	m_ppc.d = 0;
	m_pc.d = 0;
	m_s.d = 0;
	m_x.d = 0;
	m_d.d = 0;
	m_ea.d = 0;
	m_cc = 0;
	m_wai_state = 0;
	m_nmi_state = 0;
	m_nmi_pending = 0;
	for (u8 &state : m_irq_state)
		state = 0;
}

u32 m6800_cpu_device::RM16(u32 Addr)
{
	u32 result = RM(Addr) << 8;
	return result | RM((Addr+1) & 0xffff);
}

void m6800_cpu_device::WM16(u32 Addr, PAIR *p)
{
	WM(Addr, p->b.h);
	WM((Addr+1) & 0xffff, p->b.l);
}

/* IRQ enter */
void m6800_cpu_device::enter_interrupt(const char *message, u16 irq_vector)
{
	(void)message;
	int cycles_to_eat = 0;

	if (m_wai_state & M6800_WAI)
	{
		cycles_to_eat = 4;
		m_wai_state &= ~M6800_WAI;
	}
	else
	{
		PUSHWORD(pPC);
		PUSHWORD(pX);
		PUSHBYTE(A);
		PUSHBYTE(B);
		PUSHBYTE(CC);
		cycles_to_eat = 12;
	}
	SEI;
	PCD = RM16(irq_vector);

	increment_counter(cycles_to_eat);
}

/* check the IRQ lines for pending interrupts */
void m6800_cpu_device::check_irq_lines()
{
	if (m_nmi_pending)
	{
		m_wai_state &= ~M6800_SLP;
		m_nmi_pending = false;
		enter_interrupt("NMI", 0xfffc);
	}
	else if (check_irq1_enabled())
	{
		/* standard IRQ */
		m_wai_state &= ~M6800_SLP;

		if (!(CC & 0x10))
			enter_interrupt("IRQ1", 0xfff8);
	}
	else
		check_irq2();
}

bool m6800_cpu_device::check_irq1_enabled()
{
	return m_irq_state[0] != CLEAR_LINE;
}

void m6800_cpu_device::increment_counter(int amount)
{
	m_icount -= amount;
	m_total_cycles += amount; // ACRSynth
}

void m6800_cpu_device::eat_cycles()
{
	if (m_icount > 0)
		increment_counter(m_icount);
}

void m6800_cpu_device::device_reset()
{
	m_cc = 0xc0;
	SEI; /* IRQ disabled */
	PCD = RM16(0xfffe);

	m_wai_state = 0;
	m_nmi_state = 0;
	m_nmi_pending = 0;
}

// ACRSynth: public reset
void m6800_cpu_device::reset()
{
	device_reset();
}

// ACRSynth: execute_set_input
void m6800_cpu_device::set_nmi_line(int state)
{
	if (!m_nmi_state && state != CLEAR_LINE)
		m_nmi_pending = true;
	m_nmi_state = state;
}

void m6800_cpu_device::set_irq_line(int line, int state)
{
	if (line >= 0 && line < 5)
		m_irq_state[line] = state;
}

// ACRSynth: execute_run for a given number of cycles
void m6800_cpu_device::run(int cycles)
{
	m_icount += cycles;
	if (m_icount <= 0)
		return;

	if (!m_halted)
	{
		check_irq_lines();

		cleanup_counters();

		do
		{
			if (m_wai_state & (M6800_WAI | M6800_SLP))
			{
				eat_cycles();
			}
			else
			{
				execute_one();
			}
		} while (m_icount > 0 && !m_halted);
	}

	// ACRSynth: a stopped clock still lets the emulated time pass
	if (m_icount > 0)
	{
		m_total_cycles += m_icount;
		m_icount = 0;
	}
}

void m6800_cpu_device::execute_one()
{
	pPPC = pPC;
	u8 ireg = M_RDOP(PCD);
	PC++;
	(this->*m_insn[ireg])();
	increment_counter(m_cycles[ireg]);
}

#undef XX

/****************************************************************************/
/* HD6301X / HD6301Y (m6801.cpp)                                            */
/****************************************************************************/

#define CT      m_counter.w.l
#define CTH     m_counter.w.h
#define CTD     m_counter.d
#define OC      m_output_compare[0].w.l
#define OCH     m_output_compare[0].w.h
#define OCD     m_output_compare[0].d
#define OC2     m_output_compare[1].w.l
#define OC2H    m_output_compare[1].w.h
#define OC2D    m_output_compare[1].d
#define TOH     m_timer_over.w.h
#define TOD     m_timer_over.d
#define M6801_TRCSR_TDRE        0x20 // Transmit Data Register Empty

/* mnemonics for the Timer Control and Status Register bits */
#define TCSR_OLVL   0x01
#define TCSR_IEDG   0x02
#define TCSR_ETOI   0x04
#define TCSR_EOCI   0x08
#define TCSR_EICI   0x10
#define TCSR_TOF    0x20
#define TCSR_OCF    0x40
#define TCSR_ICF    0x80

#define TCSR2_OE1   0x01
#define TCSR2_OE2   0x02
#define TCSR2_OLVL2 0x04
#define TCSR2_EOCI2 0x08
#define TCSR2_OCF2  0x20

// to prevent the possibility of MAME locking up, don't use 0 cycles here
#define XX 4 // illegal opcode unknown cycle count

const u8 hd6301y_device::cycles_63701[256] =
{
		/* 0  1  2  3  4  5  6  7  8  9  A  B  C  D  E  F */
	/*0*/ XX, 1,XX,XX, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
	/*1*/  1, 1,XX,XX,XX,XX, 1, 1, 2, 2, 4, 1,XX,XX,XX,XX,
	/*2*/  3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3,
	/*3*/  1, 1, 3, 3, 1, 1, 4, 4, 4, 5, 1,10, 5, 7, 9,12,
	/*4*/  1,XX,XX, 1, 1,XX, 1, 1, 1, 1, 1,XX, 1, 1,XX, 1,
	/*5*/  1,XX,XX, 1, 1,XX, 1, 1, 1, 1, 1,XX, 1, 1,XX, 1,
	/*6*/  6, 7, 7, 6, 6, 7, 6, 6, 6, 6, 6, 5, 6, 4, 3, 5,
	/*7*/  6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 4, 6, 4, 3, 5,
	/*8*/  2, 2, 2, 3, 2, 2, 2,XX, 2, 2, 2, 2, 3, 5, 3,XX,
	/*9*/  3, 3, 3, 4, 3, 3, 3, 3, 3, 3, 3, 3, 4, 5, 4, 4,
	/*A*/  4, 4, 4, 5, 4, 4, 4, 4, 4, 4, 4, 4, 5, 5, 5, 5,
	/*B*/  4, 4, 4, 5, 4, 4, 4, 4, 4, 4, 4, 4, 5, 6, 5, 5,
	/*C*/  2, 2, 2, 3, 2, 2, 2,XX, 2, 2, 2, 2, 3,XX, 3,XX,
	/*D*/  3, 3, 3, 4, 3, 3, 3, 3, 3, 3, 3, 3, 4, 4, 4, 4,
	/*E*/  4, 4, 4, 5, 4, 4, 4, 4, 4, 4, 4, 4, 5, 5, 5, 5,
	/*F*/  4, 4, 4, 5, 4, 4, 4, 4, 4, 4, 4, 4, 5, 5, 5, 5
};

#undef XX // /illegal opcode unknown cc

const m6800_cpu_device::op_func hd6301y_device::hd63701_insn[0x100] = {
// 0/8                     1/9                        2/A                        3/B                        4/C                        5/D                        6/E                        7/F
&hd6301y_device::trap,   &hd6301y_device::nop,    &hd6301y_device::trap,   &hd6301y_device::trap,   &hd6301y_device::lsrd,   &hd6301y_device::asld,   &hd6301y_device::tap,    &hd6301y_device::tpa,    // 0
&hd6301y_device::inx,    &hd6301y_device::dex,    &hd6301y_device::clv,    &hd6301y_device::sev,    &hd6301y_device::clc,    &hd6301y_device::sec,    &hd6301y_device::cli,    &hd6301y_device::sei,
&hd6301y_device::sba,    &hd6301y_device::cba,    &hd6301y_device::undoc1, &hd6301y_device::undoc2, &hd6301y_device::trap,   &hd6301y_device::trap,   &hd6301y_device::tab,    &hd6301y_device::tba,    // 1
&hd6301y_device::xgdx,   &hd6301y_device::daa,    &hd6301y_device::slp,    &hd6301y_device::aba,    &hd6301y_device::trap,   &hd6301y_device::trap,   &hd6301y_device::trap,   &hd6301y_device::trap,
&hd6301y_device::bra,    &hd6301y_device::brn,    &hd6301y_device::bhi,    &hd6301y_device::bls,    &hd6301y_device::bcc,    &hd6301y_device::bcs,    &hd6301y_device::bne,    &hd6301y_device::beq,    // 2
&hd6301y_device::bvc,    &hd6301y_device::bvs,    &hd6301y_device::bpl,    &hd6301y_device::bmi,    &hd6301y_device::bge,    &hd6301y_device::blt,    &hd6301y_device::bgt,    &hd6301y_device::ble,
&hd6301y_device::tsx,    &hd6301y_device::ins,    &hd6301y_device::pula,   &hd6301y_device::pulb,   &hd6301y_device::des,    &hd6301y_device::txs,    &hd6301y_device::psha,   &hd6301y_device::pshb,   // 3
&hd6301y_device::pulx,   &hd6301y_device::rts,    &hd6301y_device::abx,    &hd6301y_device::rti,    &hd6301y_device::pshx,   &hd6301y_device::mul,    &hd6301y_device::wai,    &hd6301y_device::swi,
&hd6301y_device::nega,   &hd6301y_device::trap,   &hd6301y_device::trap,   &hd6301y_device::coma,   &hd6301y_device::lsra,   &hd6301y_device::trap,   &hd6301y_device::rora,   &hd6301y_device::asra,   // 4
&hd6301y_device::asla,   &hd6301y_device::rola,   &hd6301y_device::deca,   &hd6301y_device::trap,   &hd6301y_device::inca,   &hd6301y_device::tsta,   &hd6301y_device::trap,   &hd6301y_device::clra,
&hd6301y_device::negb,   &hd6301y_device::trap,   &hd6301y_device::trap,   &hd6301y_device::comb,   &hd6301y_device::lsrb,   &hd6301y_device::trap,   &hd6301y_device::rorb,   &hd6301y_device::asrb,   // 5
&hd6301y_device::aslb,   &hd6301y_device::rolb,   &hd6301y_device::decb,   &hd6301y_device::trap,   &hd6301y_device::incb,   &hd6301y_device::tstb,   &hd6301y_device::trap,   &hd6301y_device::clrb,
&hd6301y_device::neg_ix, &hd6301y_device::aim_ix, &hd6301y_device::oim_ix, &hd6301y_device::com_ix, &hd6301y_device::lsr_ix, &hd6301y_device::eim_ix, &hd6301y_device::ror_ix, &hd6301y_device::asr_ix, // 6
&hd6301y_device::asl_ix, &hd6301y_device::rol_ix, &hd6301y_device::dec_ix, &hd6301y_device::tim_ix, &hd6301y_device::inc_ix, &hd6301y_device::tst_ix, &hd6301y_device::jmp_ix, &hd6301y_device::clr_ix,
&hd6301y_device::neg_ex, &hd6301y_device::aim_di, &hd6301y_device::oim_di, &hd6301y_device::com_ex, &hd6301y_device::lsr_ex, &hd6301y_device::eim_di, &hd6301y_device::ror_ex, &hd6301y_device::asr_ex, // 7
&hd6301y_device::asl_ex, &hd6301y_device::rol_ex, &hd6301y_device::dec_ex, &hd6301y_device::tim_di, &hd6301y_device::inc_ex, &hd6301y_device::tst_ex, &hd6301y_device::jmp_ex, &hd6301y_device::clr_ex,
&hd6301y_device::suba_im,&hd6301y_device::cmpa_im,&hd6301y_device::sbca_im,&hd6301y_device::subd_im,&hd6301y_device::anda_im,&hd6301y_device::bita_im,&hd6301y_device::lda_im, &hd6301y_device::trap,   // 8
&hd6301y_device::eora_im,&hd6301y_device::adca_im,&hd6301y_device::ora_im, &hd6301y_device::adda_im,&hd6301y_device::cpx_im ,&hd6301y_device::bsr,    &hd6301y_device::lds_im, &hd6301y_device::trap,
&hd6301y_device::suba_di,&hd6301y_device::cmpa_di,&hd6301y_device::sbca_di,&hd6301y_device::subd_di,&hd6301y_device::anda_di,&hd6301y_device::bita_di,&hd6301y_device::lda_di, &hd6301y_device::sta_di, // 9
&hd6301y_device::eora_di,&hd6301y_device::adca_di,&hd6301y_device::ora_di, &hd6301y_device::adda_di,&hd6301y_device::cpx_di ,&hd6301y_device::jsr_di, &hd6301y_device::lds_di, &hd6301y_device::sts_di,
&hd6301y_device::suba_ix,&hd6301y_device::cmpa_ix,&hd6301y_device::sbca_ix,&hd6301y_device::subd_ix,&hd6301y_device::anda_ix,&hd6301y_device::bita_ix,&hd6301y_device::lda_ix, &hd6301y_device::sta_ix, // A
&hd6301y_device::eora_ix,&hd6301y_device::adca_ix,&hd6301y_device::ora_ix, &hd6301y_device::adda_ix,&hd6301y_device::cpx_ix ,&hd6301y_device::jsr_ix, &hd6301y_device::lds_ix, &hd6301y_device::sts_ix,
&hd6301y_device::suba_ex,&hd6301y_device::cmpa_ex,&hd6301y_device::sbca_ex,&hd6301y_device::subd_ex,&hd6301y_device::anda_ex,&hd6301y_device::bita_ex,&hd6301y_device::lda_ex, &hd6301y_device::sta_ex, // B
&hd6301y_device::eora_ex,&hd6301y_device::adca_ex,&hd6301y_device::ora_ex, &hd6301y_device::adda_ex,&hd6301y_device::cpx_ex ,&hd6301y_device::jsr_ex, &hd6301y_device::lds_ex, &hd6301y_device::sts_ex,
&hd6301y_device::subb_im,&hd6301y_device::cmpb_im,&hd6301y_device::sbcb_im,&hd6301y_device::addd_im,&hd6301y_device::andb_im,&hd6301y_device::bitb_im,&hd6301y_device::ldb_im, &hd6301y_device::trap,   // C
&hd6301y_device::eorb_im,&hd6301y_device::adcb_im,&hd6301y_device::orb_im, &hd6301y_device::addb_im,&hd6301y_device::ldd_im, &hd6301y_device::trap,   &hd6301y_device::ldx_im, &hd6301y_device::trap,
&hd6301y_device::subb_di,&hd6301y_device::cmpb_di,&hd6301y_device::sbcb_di,&hd6301y_device::addd_di,&hd6301y_device::andb_di,&hd6301y_device::bitb_di,&hd6301y_device::ldb_di, &hd6301y_device::stb_di, // D
&hd6301y_device::eorb_di,&hd6301y_device::adcb_di,&hd6301y_device::orb_di, &hd6301y_device::addb_di,&hd6301y_device::ldd_di, &hd6301y_device::std_di, &hd6301y_device::ldx_di, &hd6301y_device::stx_di,
&hd6301y_device::subb_ix,&hd6301y_device::cmpb_ix,&hd6301y_device::sbcb_ix,&hd6301y_device::addd_ix,&hd6301y_device::andb_ix,&hd6301y_device::bitb_ix,&hd6301y_device::ldb_ix, &hd6301y_device::stb_ix, // E
&hd6301y_device::eorb_ix,&hd6301y_device::adcb_ix,&hd6301y_device::orb_ix, &hd6301y_device::addb_ix,&hd6301y_device::ldd_ix, &hd6301y_device::std_ix, &hd6301y_device::ldx_ix, &hd6301y_device::stx_ix,
&hd6301y_device::subb_ex,&hd6301y_device::cmpb_ex,&hd6301y_device::sbcb_ex,&hd6301y_device::addd_ex,&hd6301y_device::andb_ex,&hd6301y_device::bitb_ex,&hd6301y_device::ldb_ex, &hd6301y_device::stb_ex, // F
&hd6301y_device::eorb_ex,&hd6301y_device::adcb_ex,&hd6301y_device::orb_ex, &hd6301y_device::addb_ex,&hd6301y_device::ldd_ex, &hd6301y_device::std_ex, &hd6301y_device::ldx_ex, &hd6301y_device::stx_ex
};

// ACRSynth: constructor = MAME constructors + device_start (m6801, hd6301x, hd6301y)
hd6301y_device::hd6301y_device(const u8 *rom)
	: m6800_cpu_device(hd63701_insn, cycles_63701),
	  m_rom(rom),
	  m_tcsr(0), m_pending_tcsr(0), m_tcsr2(0), m_pending_tcsr2(0),
	  m_ram_ctrl(0), m_p6csr(0), m_pending_isf_clear(false), m_port2_written(false),
	  m_timer_next(0), m_input_capture(0), m_latch09(0),
	  m_t2cnt(0), m_tconr(0), m_tcsr3(0), m_tout3(false), m_t2cnt_written(false),
	  m_trcsr(0), m_rmcr(0), m_rdr(0), m_tdr(0),
	  m_standby(false)
{
	for (u8 &b : m_internal_ram) b = 0;
	for (u8 &b : m_port_ddr) b = 0;
	for (u8 &b : m_port_data) b = 0;
	for (u8 &b : m_portx_ddr) b = 0;
	for (u8 &b : m_portx_data) b = 0;
	m_counter.d = 0;
	m_output_compare[0].d = 0;
	m_output_compare[1].d = 0;
	m_timer_over.d = 0;
}

void hd6301y_device::device_reset()
{
	m6800_cpu_device::device_reset();

	// m6801_cpu_device::device_reset
	for (u8 &b : m_port_ddr) b = 0;
	m_pending_isf_clear = false;
	m_port2_written = false;
	m_tcsr = 0x00;
	m_pending_tcsr = 0x00;
	CTD = 0x0000;
	OCD = 0xffff;
	TOD = 0xffff;
	m_timer_next = 0xffff;
	m_ram_ctrl |= 0x40;
	m_latch09 = 0;
	m_trcsr = M6801_TRCSR_TDRE;
	m_rmcr = 0;

	// hd6301x_cpu_device::device_reset
	for (u8 &b : m_portx_ddr) b = 0;
	m_tcsr2 = 0x00;
	m_pending_tcsr2 = 0x00;
	OC2D = 0xffff;
	m_ram_ctrl = (m_ram_ctrl & 0x80) | 0x7c;
	m_t2cnt = 0x00;
	m_tconr = 0xff;
	m_tcsr3 = 0x00;
	m_tout3 = false;
	m_t2cnt_written = false;

	// hd6301y_cpu_device::device_reset
	m_ram_ctrl = (m_ram_ctrl & 0x80) | 0x78;
	m_p6csr = 7;

	m_standby = false;
	m_halted = false;
}

void hd6301y_device::take_trap()
{
	m_illegal_hit = true; // ACRSynth: a valid firmware never executes an illegal opcode
	enter_interrupt("TRAP", 0xffee);
}

// --- interrupts ------------------------------------------------------------

bool hd6301y_device::check_irq2_ici()
{
	return (m_tcsr & (TCSR_EICI|TCSR_ICF)) == (TCSR_EICI|TCSR_ICF);
}

bool hd6301y_device::check_irq2_oci()
{
	return (m_tcsr & (TCSR_EOCI|TCSR_OCF)) == (TCSR_EOCI|TCSR_OCF);
}

bool hd6301y_device::check_irq2_toi()
{
	return (m_tcsr & (TCSR_ETOI|TCSR_TOF)) == (TCSR_ETOI|TCSR_TOF);
}

bool hd6301y_device::check_irq2_sci()
{
	// ACRSynth: the SCI is not emulated, RDRF / ORFE are never set
	return (m_trcsr & (0x04|M6801_TRCSR_TDRE)) == (0x04|M6801_TRCSR_TDRE);
}

void hd6301y_device::take_irq2(const char *message, u16 irq_vector)
{
	m_wai_state &= ~M6800_SLP;

	if (!(m_cc & 0x10))
		enter_interrupt(message, irq_vector);
}

// hd6301y_cpu_device::check_irq2 + hd6301x_cpu_device::check_irq2
void hd6301y_device::check_irq2()
{
	if ((m_p6csr & 0xc0) == 0xc0)
	{
		take_irq2("ISI", 0xfff8);
	}
	else if (check_irq2_ici())
	{
		take_irq2("ICI", 0xfff6);
	}
	else if (check_irq2_oci() || (m_tcsr2 & (TCSR2_EOCI2|TCSR2_OCF2)) == (TCSR2_EOCI2|TCSR2_OCF2))
	{
		take_irq2("OCI", 0xfff4);
	}
	else if (check_irq2_toi())
	{
		take_irq2("TOI", 0xfff2);
	}
	else if ((m_tcsr3 & 0xc0) == 0xc0)
	{
		take_irq2("CMI", 0xffec);
	}
	else if (m_irq_state[HD6301_IRQ2_LINE] != CLEAR_LINE && m_ram_ctrl & 2)
	{
		take_irq2("IRQ2", 0xffea);
	}
	else if (check_irq2_sci())
	{
		take_irq2("SCI", 0xfff0);
	}
}

bool hd6301y_device::check_irq1_enabled()
{
	return m6800_cpu_device::check_irq1_enabled() && (m_ram_ctrl & 1);
}

// --- timers ----------------------------------------------------------------

void hd6301y_device::set_timer_event()
{
	m_timer_next = (OCD < TOD) ? OCD : TOD;

	if (OC2D < m_timer_next)
		m_timer_next = OC2D;
}

/* when change freerunningcounter or outputcapture */
void hd6301y_device::modified_counters()
{
	OCH = (OC >= CT) ? CTH : CTH+1;
	OC2H = (OC2 >= CT) ? CTH : CTH+1;
	set_timer_event();
}

void hd6301y_device::check_timer_event()
{
	// OCI
	if (CTD >= OCD)
	{
		OCH++; // next IRQ point
		m_tcsr |= TCSR_OCF;
		m_pending_tcsr |= TCSR_OCF;

		// if output on P21 is enabled, let's do it
		if (m_tcsr2 & TCSR2_OE1)
		{
			m_port_data[1] &= ~2;
			m_port_data[1] |= (m_tcsr & TCSR_OLVL) << 1;
			m_port2_written = true;
			write_port2();
		}
	}
	if (CTD >= OC2D)
	{
		OC2H++; // next IRQ point
		m_tcsr2 |= TCSR2_OCF2;
		m_pending_tcsr2 |= TCSR2_OCF2;

		// if output on P25 is enabled, let's do it
		if (m_tcsr2 & TCSR2_OE2)
		{
			if (m_tcsr2 & TCSR2_OLVL2)
				m_port_data[1] |= 0x20;
			else
				m_port_data[1] &= ~0x20;
			m_port2_written = true;
			write_port2();
		}
	}

	// TOI
	if (CTD >= TOD)
	{
		TOH++; // next IRQ point
		m_tcsr |= TCSR_TOF;
		m_pending_tcsr |= TCSR_TOF;
	}

	check_irq2();

	// set next event
	set_timer_event();
}

void hd6301y_device::increment_counter(int amount)
{
	m6800_cpu_device::increment_counter(amount);
	if (m_t2cnt_written)
		m_t2cnt_written = false;
	else if (BIT(m_tcsr3, 4))
	{
		switch (m_tcsr3 & 0x03)
		{
		case 0x00:
			// Timer 2 input = E clock
			increment_t2cnt(amount);
			break;

		case 0x01:
			// Timer 2 input = E clock/8
			increment_t2cnt((amount + (CTD & 0x0007)) >> 3);
			break;

		case 0x02:
			// Timer 2 input = E clock/128
			increment_t2cnt((amount + (CTD & 0x007f)) >> 7);
			break;

		case 0x03:
			// Timer 2 input = external Tclk
			break;
		}
	}
	CTD += amount;
	if (CTD >= m_timer_next || (m_tcsr3 & 0xc0) == 0xc0)
		check_timer_event();
}

void hd6301y_device::eat_cycles()
{
	if (BIT(m_tcsr3, 4))
	{
		while (m_icount > 0 && m_wai_state & (M6800_WAI | M6800_SLP))
			increment_counter(1);
	}
	else
	{
		int cycles_to_eat = int(m_timer_next - CTD);
		if (cycles_to_eat > m_icount)
			cycles_to_eat = m_icount;
		if (cycles_to_eat > 0)
			increment_counter(cycles_to_eat);
	}
}

/* cleanup high-word of counters */
void hd6301y_device::cleanup_counters()
{
	OC2H -= CTH;
	OCH -= CTH;
	TOH -= CTH;
	CTH = 0;
	set_timer_event();
	if (CTD >= m_timer_next)
		check_timer_event();
}

void hd6301y_device::increment_t2cnt(int amount)
{
	while (amount--)
	{
		if (++m_t2cnt == ((m_tconr + 1) & 0xff))
		{
			m_t2cnt = 0;

			if (BIT(m_tcsr3, 3))
			{
				if (m_tout3 != BIT(m_tcsr3, 2))
				{
					m_tout3 = BIT(m_tcsr3, 2);
					m_port2_written = true;
					write_port2();
				}
			}
			else if (BIT(m_tcsr3, 2))
			{
				m_tout3 = !m_tout3;
				m_port2_written = true;
				write_port2();
			}

			m_tcsr3 |= 0x80;
			m_timer_next = 0; // HACK
		}
	}
}

// --- ports -----------------------------------------------------------------

// ACRSynth: m_out_port_func[n](0, (data & ddr) | (ddr ^ 0xff), ddr)
void hd6301y_device::out_port(int port)
{
	if (port < 4)
		port_output(port, (m_port_data[port] & m_port_ddr[port]) | (m_port_ddr[port] ^ 0xff), m_port_ddr[port]);
	else
		port_output(port, (m_portx_data[port - 4] & m_portx_ddr[port - 4]) | (m_portx_ddr[port - 4] ^ 0xff), m_portx_ddr[port - 4]);
}

// hd6301x_cpu_device::write_port2
void hd6301y_device::write_port2()
{
	if (!m_port2_written) return;

	u8 ddr = m_port_ddr[1];
	if (m_tcsr2 & TCSR2_OE1)
		ddr |= 0x02;
	if (m_tcsr2 & TCSR2_OE2)
		ddr |= 0x20;

	u8 data = (m_port_data[1] & ddr) | (ddr ^ 0xff);

	if (m_trcsr & 0x02) // TE: transmitter idle (mark)
	{
		data = (data & 0xef) | 0x10;
		ddr |= 0x10;
	}
	if ((m_tcsr3 & 0x0c) != 0)
	{
		data = (data & 0xbf) | (m_tout3 << 6);
		ddr |= 0x40;
	}

	port_output(1, data, ddr);
}

void hd6301y_device::clear_pending_isf()
{
	// IS flag is cleared when reading/writing P6 after reading P6 CSR
	if (m_pending_isf_clear)
	{
		m_p6csr &= 0x7f;
		m_pending_isf_clear = false;
	}
}

// --- memory map (hd6301y_mem) -----------------------------------------------

u8 hd6301y_device::read_byte(u16 address)
{
	if (address >= 0xc000)
		return m_rom[address - 0xc000];
	if (address >= 0x0040 && address < 0x0140)
		return m_internal_ram[address - 0x0040];
	if (address < 0x0022 && address != 0x001e && address != 0x001f)
		return io_read(static_cast<u8>(address));
	return ext_read(address);
}

void hd6301y_device::write_byte(u16 address, u8 data)
{
	if (address >= 0xc000)
		return;
	if (address >= 0x0040 && address < 0x0140)
	{
		m_internal_ram[address - 0x0040] = data;
		return;
	}
	if (address < 0x0022 && address != 0x001e && address != 0x001f)
	{
		io_write(static_cast<u8>(address), data);
		return;
	}
	ext_write(address, data);
}

u8 hd6301y_device::io_read(u8 offset)
{
	u8 ddr;
	switch (offset)
	{
	case 0x02: case 0x03: case 0x06: case 0x07:
	{
		// p1_data_r, p2_data_r, p3_data_r (hd6301x: no handshake), p4_data_r
		const int port = offset == 0x02 ? 0 : offset == 0x03 ? 1 : offset == 0x06 ? 2 : 3;
		ddr = m_port_ddr[port];
		if (ddr == 0xff)
			return m_port_data[port];
		return (port_input(port) & ~ddr) | (m_port_data[port] & ddr);
	}

	case 0x08: // tcsr_r
		m_pending_tcsr = 0;
		return m_tcsr;

	case 0x09: // ch_r
		if (!(m_pending_tcsr & TCSR_TOF))
			m_tcsr &= ~TCSR_TOF;
		return m_counter.b.h;

	case 0x0a: return m_counter.b.l;
	case 0x0b: return m_output_compare[0].b.h;
	case 0x0c: return m_output_compare[0].b.l;

	case 0x0d: // icrh_r
		if (!(m_pending_tcsr & TCSR_ICF))
			m_tcsr &= ~TCSR_ICF;
		return (m_input_capture >> 8) & 0xff;

	case 0x0e: return m_input_capture & 0xff;

	case 0x0f: // tcsr2_r
		m_pending_tcsr &= ~(TCSR_ICF | TCSR_OCF);
		m_pending_tcsr2 = 0;
		return m_tcsr2 | (m_tcsr & (TCSR_ICF | TCSR_OCF)) | 0x10;

	case 0x10: return m_rmcr;
	case 0x11: return m_trcsr;
	case 0x12: return m_rdr;
	case 0x14: return m_ram_ctrl; // hd6301y rcr_r: no unused bits

	case 0x15: // hd6301y p5_data_r
	{
		ddr = m_portx_ddr[0];
		if (ddr == 0xff)
			return m_portx_data[0];
		u8 data = port_input(4);
		if (m_irq_state[HD6301_IRQ1_LINE])
			data &= 0xfe;
		if (m_irq_state[HD6301_IRQ2_LINE])
			data &= 0xfd;
		if (m_irq_state[M6801_IS3_LINE])
			data |= 0x10;
		return (data & ~ddr) | (m_portx_data[0] & ddr);
	}

	case 0x17: // hd6301y p6_data_r
		clear_pending_isf();
		ddr = m_portx_ddr[1];
		if (ddr == 0xff)
			return m_portx_data[1];
		return (port_input(5) & ~ddr) | (m_portx_data[1] & ddr);

	case 0x18: return 0xe0 | m_portx_data[2]; // p7_data_r
	case 0x19: return m_output_compare[1].b.h;
	case 0x1a: return m_output_compare[1].b.l;
	case 0x1b: return m_tcsr3;
	case 0x1d: return m_t2cnt;

	case 0x21: // p6_csr_r
		m_pending_isf_clear = true;
		return m_p6csr | 7;

	default: // DDRs, TDR, TCONR: ff_r
		return 0xff;
	}
}

void hd6301y_device::io_write(u8 offset, u8 data)
{
	switch (offset)
	{
	case 0x00: // p1_ddr_1bit_w
	case 0x04: // p3_ddr_1bit_w
	case 0x05: // p4_ddr_w
	{
		const int port = offset == 0x00 ? 0 : offset == 0x04 ? 2 : 3;
		if (offset != 0x05)
			data = BIT(data, 0) ? 0xff : 0x00;
		if (m_port_ddr[port] != data)
		{
			m_port_ddr[port] = data;
			out_port(port);
		}
		break;
	}

	case 0x01: // p2_ddr_w
		if (m_port_ddr[1] != data)
		{
			m_port_ddr[1] = data;
			write_port2();
		}
		break;

	case 0x02: m_port_data[0] = data; out_port(0); break;
	case 0x03: m_port_data[1] = data; m_port2_written = true; write_port2(); break;
	case 0x06: m_port_data[2] = data; out_port(2); break;
	case 0x07: m_port_data[3] = data; out_port(3); break;

	case 0x08: // tcsr_w
		data &= 0x1f;
		m_tcsr = data | (m_tcsr & 0xe0);
		m_pending_tcsr &= m_tcsr;
		check_irq2();
		break;

	case 0x09: // ch_w
		m_latch09 = data & 0xff;    /* 6301 only */
		CT  = 0xfff8;
		TOH = CTH;
		modified_counters();
		break;

	case 0x0a: // cl_w
		CT = (m_latch09 << 8) | (data & 0xff);
		TOH = CTH;
		modified_counters();
		break;

	case 0x0b: // ocrh_w
	case 0x0c: // ocrl_w
	{
		if (!(m_pending_tcsr & TCSR_OCF))
			m_tcsr &= ~TCSR_OCF;
		u8 &reg = offset == 0x0b ? m_output_compare[0].b.h : m_output_compare[0].b.l;
		if (reg != data)
		{
			reg = data;
			modified_counters();
		}
		break;
	}

	case 0x0f: // tcsr2_w
		data &= TCSR2_OE1 | TCSR2_OE2 | TCSR2_OLVL2 | TCSR2_EOCI2;
		m_tcsr2 = data | (m_tcsr2 & TCSR2_OCF2);
		m_pending_tcsr2 &= m_tcsr2;
		check_irq2();
		break;

	case 0x10: m_rmcr = data; break;
	case 0x11: m_trcsr = (m_trcsr & 0xe0) | (data & 0x1f); break;
	case 0x13: m_tdr = data; break;

	case 0x14: // hd6301y rcr_w
		m_ram_ctrl = data;
		check_irq_lines();
		// software standby mode
		if (~data & 0x20)
		{
			m_standby = true;
			m_halted = true;
		}
		break;

	case 0x15: m_portx_data[0] = data; out_port(4); break; // p5_data_w

	case 0x16: // p6_ddr_w
		if (m_portx_ddr[1] != data)
		{
			m_portx_ddr[1] = data;
			out_port(5);
		}
		break;

	case 0x17: // p6_data_w
		clear_pending_isf();
		m_portx_data[1] = data;
		out_port(5);
		break;

	case 0x18: // p7_data_w
		data &= 0x1f;
		m_portx_data[2] = data;
		port_output(6, data, 0x1f);
		break;

	case 0x19: // ocr2h_w
	case 0x1a: // ocr2l_w
	{
		if (!(m_pending_tcsr2 & TCSR2_OCF2))
			m_tcsr2 &= ~TCSR2_OCF2;
		u8 &reg = offset == 0x19 ? m_output_compare[1].b.h : m_output_compare[1].b.l;
		if (reg != data)
		{
			reg = data;
			modified_counters();
		}
		break;
	}

	case 0x1b: // tcsr3_w
	{
		u8 tout3_last_enable = (m_tcsr3 & 0x0c) != 0;

		// Bit 5 does not exist and Bit 7 can only be written with 0
		m_tcsr3 = data & (0x5f | (m_tcsr3 & 0x80));

		if (m_tout3 && !BIT(data, 4))
		{
			m_tout3 = false;
			write_port2();
		}
		else if (tout3_last_enable ? (data & 0x0c) == 0 : (data & 0x0c) != 0)
		{
			m_port2_written = true;
			write_port2();
		}

		check_irq2();
		break;
	}

	case 0x1c: m_tconr = data; break;
	case 0x1d: m_t2cnt = data; m_t2cnt_written = true; break;

	case 0x20: // p5_ddr_w
		if (m_portx_ddr[0] != data)
		{
			m_portx_ddr[0] = data;
			out_port(4);
		}
		break;

	case 0x21: // p6_csr_w
		m_p6csr = (m_p6csr & 0x80) | (data & 0x7f);
		check_irq2();
		break;

	default:
		break;
	}
}

} // namespace HD6301Emu
