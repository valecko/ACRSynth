// license:BSD-3-Clause
// copyright-holders:Christian Brunschen
//
// esq_es5510.cpp
//
// ACRSynth: Ensoniq ES5510 (ESP), MAME src/devices/cpu/es5510/es5510.cpp (commit
// 148ff819) without the cpu_device framework. Only the path the ESQ pump uses is
// kept: host_r/host_w, ser_r/ser_w and run_once(). Logging, save states and the
// disassembler were removed.
//

#include "synth/ensoniq/esqemu.h"

#include <string.h>

#include <new>

namespace EnsoniqEmu
{

namespace {

constexpr uint8_t FLAG_N = 1 << 7;
constexpr uint8_t FLAG_C = 1 << 6;
constexpr uint8_t FLAG_V = 1 << 5;
constexpr uint8_t FLAG_LT = 1 << 4;
constexpr uint8_t FLAG_Z = 1 << 3;
constexpr uint8_t FLAG_NOT = 1 << 2;

constexpr uint8_t FLAG_MASK = FLAG_N | FLAG_C | FLAG_V | FLAG_LT | FLAG_Z;

constexpr uint8_t setFlag(uint8_t ccr, uint8_t flag)
{
	return ccr | flag;
}

constexpr uint8_t clearFlag(uint8_t ccr, uint8_t flag)
{
	return ccr & ~flag;
}

constexpr uint8_t setFlagTo(uint8_t ccr, uint8_t flag, bool set)
{
	return set ? setFlag(ccr, flag) : clearFlag(ccr, flag);
}

inline bool isFlagSet(uint8_t ccr, uint8_t flag) {
	return (ccr & flag) != 0;
}

// ACRSynth: util::sext() and BIT() of MAME
inline int32_t sext24(int32_t value) { return static_cast<int32_t>(static_cast<uint32_t>(value) << 8) >> 8; }
inline int64_t sext48(int64_t value) { return static_cast<int64_t>(static_cast<uint64_t>(value) << 16) >> 16; }
inline bool BIT(int32_t value, int bit) { return (value >> bit) & 1; }

inline int32_t add(int32_t a, int32_t b, uint8_t &flags) {
	int32_t const aSign = a & 0x00800000;
	int32_t const bSign = b & 0x00800000;
	int32_t const result = a + b;
	int32_t const resultSign = result & 0x00800000;
	bool const overflow = (aSign == bSign) && (aSign != resultSign);
	bool const carry = result & 0x01000000;
	bool const negative = resultSign != 0;
	bool const lessThan = (overflow && !negative) || (!overflow && negative);
	flags = setFlagTo(flags, FLAG_C, carry);
	flags = setFlagTo(flags, FLAG_N, negative);
	flags = setFlagTo(flags, FLAG_Z, (result & 0x00ffffff) == 0);
	flags = setFlagTo(flags, FLAG_V, overflow);
	flags = setFlagTo(flags, FLAG_LT, lessThan);
	return result & 0x00ffffff;
}

// When writing a 24-bit value to 16-bit DOL, shift away the
// low-order 8 bits, rounding towards -infinity (DOL_ROUND_TOWARDS_ZERO is 0 in MAME).
inline int16_t round_24_to_16(int32_t dol24)
{
	return int16_t(dol24 >> 8);
}

inline int32_t saturate(int32_t value, uint8_t &flags, bool negative)
{
	if (isFlagSet(flags, FLAG_V)) {
		flags = setFlagTo(flags, FLAG_N, negative);
		flags = clearFlag(flags, FLAG_Z);
		return negative ? 0x00800000 : 0x007fffff;
	} else {
		return value;
	}
}

constexpr int32_t negate(int32_t value)
{
	return ((value ^ 0x00ffffff) + 1) & 0x00ffffff;
}

inline int32_t asl(int32_t value, int shift, uint8_t &flags)
{
	const int32_t src24 = value & 0x00ffffff;
	const bool carry = BIT(src24, 24 - shift);
	const int64_t shifted = static_cast<int64_t>(sext24(src24)) * (int64_t(1) << shift);
	const bool overflow = (shifted > 0x007fffffLL) || (shifted < -0x00800000LL);
	const int32_t result = overflow
		? ((shifted < 0) ? 0x00800000 : 0x007fffff)
		: (int32_t(shifted) & 0x00ffffff);

	flags = setFlagTo(flags, FLAG_C, carry);
	flags = setFlagTo(flags, FLAG_V, overflow);
	flags = setFlagTo(flags, FLAG_N, (result & 0x00800000) != 0);
	flags = setFlagTo(flags, FLAG_Z, (result & 0x00ffffff) == 0);

	return result;
}

int8_t countLowOnes(int32_t x) {
	int8_t n = 0;
	while ((x & 1) == 1) {
		++n;
		x >>= 1;
	}
	return n;
}

// The CMP operation is not affected by being skippable
constexpr uint8_t OP_CMP = 4;

// ACRSynth: GPR / instruction arrays are 256 entries (MAME: 0xc0 / 160) so that a
// runaway program counter (u8) cannot index outside them
constexpr unsigned GPR_COUNT = 256;
constexpr unsigned INSTR_COUNT = 256;
// ACRSynth: run_once() gives up after this many instructions (a program without END)
constexpr unsigned MAX_RUN_INSTRUCTIONS = 1024;

}

// ALU_OPS[] of MAME, only the operand count is used
const int es5510_device::ALU_OPERANDS[16] = {
	2, 2, 2, 2, 2, 2, 2, 2, // ADD SUB ADDU SUBU CMP AND OR XOR
	1, 1, 1, 1, 1, 1, 1, 0  // ABS MOV ASL2 ASL8 LS15 DIFF ASR END
};

const es5510_device::op_select_t es5510_device::OPERAND_SELECT[16] = {
	{ es5510_device::SRC_DST_REG, es5510_device::SRC_DST_REG, es5510_device::SRC_DST_REG, es5510_device::SRC_DST_REG },
	{ es5510_device::SRC_DST_REG, es5510_device::SRC_DST_REG, es5510_device::SRC_DST_REG, es5510_device::SRC_DST_DELAY },
	{ es5510_device::SRC_DST_REG, es5510_device::SRC_DST_REG, es5510_device::SRC_DST_REG, es5510_device::SRC_DST_BOTH },
	{ es5510_device::SRC_DST_REG, es5510_device::SRC_DST_REG, es5510_device::SRC_DST_DELAY, es5510_device::SRC_DST_REG },
	{ es5510_device::SRC_DST_REG, es5510_device::SRC_DST_REG, es5510_device::SRC_DST_DELAY, es5510_device::SRC_DST_BOTH },
	{ es5510_device::SRC_DST_REG, es5510_device::SRC_DST_DELAY, es5510_device::SRC_DST_REG, es5510_device::SRC_DST_REG },
	{ es5510_device::SRC_DST_REG, es5510_device::SRC_DST_DELAY, es5510_device::SRC_DST_DELAY, es5510_device::SRC_DST_REG },
	{ es5510_device::SRC_DST_REG, es5510_device::SRC_DST_BOTH, es5510_device::SRC_DST_REG, es5510_device::SRC_DST_REG },
	{ es5510_device::SRC_DST_REG, es5510_device::SRC_DST_BOTH, es5510_device::SRC_DST_DELAY, es5510_device::SRC_DST_REG },
	{ es5510_device::SRC_DST_DELAY, es5510_device::SRC_DST_REG, es5510_device::SRC_DST_REG, es5510_device::SRC_DST_REG },
	{ es5510_device::SRC_DST_DELAY, es5510_device::SRC_DST_REG, es5510_device::SRC_DST_REG, es5510_device::SRC_DST_DELAY },
	{ es5510_device::SRC_DST_DELAY, es5510_device::SRC_DST_REG, es5510_device::SRC_DST_REG, es5510_device::SRC_DST_BOTH },
	{ es5510_device::SRC_DST_DELAY, es5510_device::SRC_DST_REG, es5510_device::SRC_DST_DELAY, es5510_device::SRC_DST_REG },
	{ es5510_device::SRC_DST_DELAY, es5510_device::SRC_DST_REG, es5510_device::SRC_DST_DELAY, es5510_device::SRC_DST_BOTH },
	{ es5510_device::SRC_DST_DELAY, es5510_device::SRC_DST_BOTH, es5510_device::SRC_DST_REG, es5510_device::SRC_DST_REG },
	{ es5510_device::SRC_DST_DELAY, es5510_device::SRC_DST_BOTH, es5510_device::SRC_DST_DELAY, es5510_device::SRC_DST_REG },
};

const es5510_device::ram_control_t es5510_device::RAM_CONTROL[8] = {
	{ es5510_device::RAM_CYCLE_READ,      es5510_device::RAM_CONTROL_DELAY   },
	{ es5510_device::RAM_CYCLE_WRITE,     es5510_device::RAM_CONTROL_DELAY   },
	{ es5510_device::RAM_CYCLE_READ,      es5510_device::RAM_CONTROL_TABLE_A },
	{ es5510_device::RAM_CYCLE_WRITE,     es5510_device::RAM_CONTROL_TABLE_A },
	{ es5510_device::RAM_CYCLE_READ,      es5510_device::RAM_CONTROL_TABLE_B },
	{ es5510_device::RAM_CYCLE_DUMP_FIFO, es5510_device::RAM_CONTROL_DELAY   },
	{ es5510_device::RAM_CYCLE_READ,      es5510_device::RAM_CONTROL_IO      },
	{ es5510_device::RAM_CYCLE_WRITE,     es5510_device::RAM_CONTROL_IO      },
};

// Initialize ESP to mostly zeroed, configured for 64k samples of delay line memory, running (not halted)
es5510_device::es5510_device()
	: halt_asserted(false)
	, pc(0)
	, state(STATE_HALTED)
	, gpr(nullptr)
	, ser0r(0)
	, ser0l(0)
	, ser1r(0)
	, ser1l(0)
	, ser2r(0)
	, ser2l(0)
	, ser3r(0)
	, ser3l(0)
	, machl(0)
	, mac_overflow(false)
	, dil(0)
	, memsiz(0x00ffffff)
	, memmask(0x00000000)
	, memincrement(0x01000000)
	, memshift(24)
	, dlength(0)
	, abase(0)
	, bbase(0)
	, dbase(0)
	, sigreg(0)
	, mulshift(2)
	, ccr(0)
	, cmr(0)
	, dol_count(0)
	, instr(nullptr)
	, m_dram(nullptr)
	, dol_latch(0)
	, dil_latch(0)
	, dadr_latch(0)
	, gpr_latch(0)
	, instr_latch(0)
	, ram_sel(0)
	, host_control(0)
	, host_serial(0)
	, m_last_length(0)
{
	dol[0] = dol[1] = 0;
	memset(&alu, 0, sizeof(alu));
	memset(&mulacc, 0, sizeof(mulacc));
	memset(&ram, 0, sizeof(ram));
	memset(&ram_p, 0, sizeof(ram_p));
	memset(&ram_pp, 0, sizeof(ram_pp));
}

es5510_device::~es5510_device()
{
	delete[] gpr;
	delete[] instr;
	delete[] m_dram;
}

bool es5510_device::start()
{
	if (!gpr)
		gpr = new (std::nothrow) int32_t[GPR_COUNT];
	if (!instr)
		instr = new (std::nothrow) uint64_t[INSTR_COUNT];
	if (!m_dram)
		m_dram = new (std::nothrow) int16_t[DRAM_SIZE];
	return gpr && instr && m_dram;
}

uint8_t es5510_device::host_r(unsigned offset)
{
	switch(offset)
	{
	case 0x00: return (gpr_latch >> 16) & 0xff;
	case 0x01: return (gpr_latch >>  8) & 0xff;
	case 0x02: return (gpr_latch >>  0) & 0xff;

	case 0x03: return (instr_latch >> 40) & 0xff;
	case 0x04: return (instr_latch >> 32) & 0xff;
	case 0x05: return (instr_latch >> 24) & 0xff;
	case 0x06: return (instr_latch >> 16) & 0xff;
	case 0x07: return (instr_latch >>  8) & 0xff;
	case 0x08: return (instr_latch >>  0) & 0xff;

	case 0x09: return (dil_latch >> 16) & 0xff;
	case 0x0a: return (dil_latch >>  8) & 0xff;
	case 0x0b: return 0;

	case 0x0c: return (dol_latch >> 16) & 0xff;
	case 0x0d: return (dol_latch >>  8) & 0xff;
	case 0x0e: return 0xff;

	case 0x0f: return (dadr_latch >> 16) & 0xff;
	case 0x10: return (dadr_latch >>  8) & 0xff;
	case 0x11: return (dadr_latch >>  0) & 0xff;

	case 0x12: return 0; // Host Control

	case 0x16: return 0x27; // Program Counter, for test purposes only
	}

	// default: 0.
	return 0x00;
}

void es5510_device::host_w(unsigned offset, uint8_t data)
{
	switch (offset) {
	case 0x00:
		gpr_latch = (gpr_latch&0x00ffff) | ((data&0xff)<<16);
		break;
	case 0x01:
		gpr_latch = (gpr_latch&0xff00ff) | ((data&0xff)<< 8);
		break;
	case 0x02:
		gpr_latch = (gpr_latch&0xffff00) | ((data&0xff)<< 0);
		break;

		/* 0x03 to 0x08 INSTR Register */
	case 0x03: instr_latch = ((instr_latch & 0x00ffffffffffULL) | (int64_t(data)&0xff)<<40); break;
	case 0x04: instr_latch = ((instr_latch & 0xff00ffffffffULL) | (int64_t(data)&0xff)<<32); break;
	case 0x05: instr_latch = ((instr_latch & 0xffff00ffffffULL) | (int64_t(data)&0xff)<<24); break;
	case 0x06: instr_latch = ((instr_latch & 0xffffff00ffffULL) | (int64_t(data)&0xff)<<16); break;
	case 0x07: instr_latch = ((instr_latch & 0xffffffff00ffULL) | (int64_t(data)&0xff)<< 8); break;
	case 0x08: instr_latch = ((instr_latch & 0xffffffffff00ULL) | (int64_t(data)&0xff)<< 0); break;

		/* 0x09 to 0x0b DIL Register (r/o) */

	case 0x0c:
		dol_latch = (dol_latch&0x00ffff) | ((data&0xff)<<16);
		break;
	case 0x0d:
		dol_latch = (dol_latch&0xff00ff) | ((data&0xff)<< 8);
		break;
	case 0x0e:
		dol_latch = (dol_latch&0xffff00) | ((data&0xff)<< 0);
		break; //TODO: docs says that this always returns 0xff

	case 0x0f:
		dadr_latch = (dadr_latch&0x00ffff) | ((data&0xff)<<16);
		{
			// DADR is left-justified like the GPR offsets, so map it through MEMSIZ the same way program accesses are
			const int32_t address = (int32_t(dadr_latch) & memmask) >> memshift;
			if (ram_sel)
			{
				dil_latch = dram_r(address) << 8;
			}
			else
			{
				dram_w(address, dol_latch >> 8);
			}
		}
		break;

	case 0x10: dadr_latch = (dadr_latch&0xff00ff) | ((data&0xff)<< 8); break;
	case 0x11: dadr_latch = (dadr_latch&0xffff00) | ((data&0xff)<< 0); break;

		/* 0x12 Host Control */
	case 0x12:
		host_control = (host_control & 0x4) | (data & 0x3);
		if (BIT(host_control, 1)) // RAM clear
		{
			// TODO: Timing, MEMSIZ and DLENGTH behavior
			if (state == STATE_HALTED) // only in halted
			{
				memset(m_dram, 0, DRAM_SIZE * sizeof(int16_t));
			}
			host_control &= ~0x2;
		}
		// bit 0 is RAM refresh disable flag
		break;

	case 0x14: ram_sel = data & 0x80; /* bit 6 is i/o select, everything else is undefined */break;

		/* 0x16 Program Counter (test purpose, r/o?) */
		/* 0x17 Internal Refresh counter (test purpose) */
		/* 0x18 Host Serial Control */
	case 0x18:
		host_serial = data;
		break;

		/* 0x1f Halt enable (w) / Frame Counter (r) */
	case 0x1f:
		if (halt_asserted) {
			state = STATE_HALTED;
		}
		break;

	case 0x80: /* Read select - GPR + INSTR */
		/* Check if an INSTR address is selected */
		if (data < 0xa0) {
			instr_latch = instr[data];
		}
		if (data < 0xc0) {
			gpr_latch = gpr[data] & 0xffffff;
		} else if (data >= 0xea) {
			gpr_latch = read_reg(data);
		}
		break;

	case 0xa0: /* Write select - GPR */
		write_reg(data, gpr_latch);
		break;

	case 0xc0: /* Write select - INSTR */
		if (data < 0xa0) {
			instr[data] = instr_latch & 0xffffffffffffULL;
		}
		break;

	case 0xe0: /* Write select - GPR + INSTR */
		if (data < 0xa0) {
			instr[data] = instr_latch;
		}
		write_reg(data, gpr_latch);
		break;
	}
}

int16_t es5510_device::ser_r(int offset)
{
	switch(offset)
	{
	case 0: return ser0l;
	case 1: return ser0r;
	case 2: return ser1l;
	case 3: return ser1r;
	case 4: return ser2l;
	case 5: return ser2r;
	case 6: return ser3l;
	case 7: return ser3r;
	}
	return 0;
}

void es5510_device::ser_w(int offset, int16_t data)
{
	switch(offset)
	{
	case 0: ser0l = data; break;
	case 1: ser0r = data; break;
	case 2: ser1l = data; break;
	case 3: ser1r = data; break;
	case 4: ser2l = data; break;
	case 5: ser2r = data; break;
	case 6: ser3l = data; break;
	case 7: ser3r = data; break;
	}
}

void es5510_device::reset() {
	pc = 0x00;
	memset(gpr, 0, GPR_COUNT * sizeof(int32_t));
	memset(instr, 0, INSTR_COUNT * sizeof(uint64_t));
	memset(m_dram, 0, DRAM_SIZE * sizeof(int16_t));
	state = STATE_RUNNING;
	halt_asserted = false;
	dil_latch = dol_latch = dadr_latch = gpr_latch = 0;
	instr_latch = uint64_t(0);
	ram_sel = 0;
	host_control = 0x04; // Signal Host Access not OK
	host_serial = 0;
	sigreg = 0;
	mulshift = 2;
	memset(&ram, 0, sizeof(ram_t));
	memset(&ram_p, 0, sizeof(ram_t));
	memset(&ram_pp, 0, sizeof(ram_t));
}

// ACRSynth: execute_run() with icount = 1
void es5510_device::execute_one() {
	if (state == STATE_HALTED) {
		// Currently halted, sample the HALT line
		if (halt_asserted) {
			// remain halted
			host_control &= ~0x04; // Signal Host Access OK
		} else {
			// start from the beginning at PC 0
			state = STATE_RUNNING;
			host_control |= 0x04; // Signal Host Access not OK
			pc = 0;
		}
	} else {
		// currently running, execute one instruction.
		uint8_t const instr_pc = pc;

		ram_pp = ram_p;
		ram_p = ram;

		// *** T0, clock low
		// --- Read instruction N
		uint64_t cur_instr = instr[instr_pc];

		// --- RAM cycle N-2 (if a Read cycle): data read from bus is stored in DIL
		if (ram_pp.cycle != RAM_CYCLE_WRITE) {
			if (ram_pp.io) { // read from I/O and store into DIL
				dil = 0; // read_io(ram_pp.address);
			} else { // read from DRAM and store into DIL
				dil = dram_r(ram_pp.address);
			}
		}

		// --- start of RAM cycle N
		ram_control_t ramControl = RAM_CONTROL[((cur_instr >> 3) & 0x07)];
		ram.cycle = ramControl.cycle;
		ram.io = ramControl.access == RAM_CONTROL_IO;

		// --- RAM cycle N: read offset N
		int32_t offset = gpr[instr_pc];
		switch(ramControl.access) {
		case RAM_CONTROL_DELAY:
			ram.address = (((dbase + offset) % (dlength + memincrement)) & memmask) >> memshift;
			break;
		case RAM_CONTROL_TABLE_A:
			ram.address = ((abase + offset) & memmask) >> memshift;
			break;
		case RAM_CONTROL_TABLE_B:
			ram.address = ((bbase + offset) & memmask) >> memshift;
			break;
		case RAM_CONTROL_IO:
			ram.address = offset & 0x00fffff0; // mask off the low 4 bits
			break;
		}

		// *** T1, clock high
		// --- Decode instruction N;
		uint8_t operandSelect = (uint8_t)((cur_instr >> 8) & 0x0f);
		const op_select_t &opSelect = OPERAND_SELECT[operandSelect];
		bool skip;
		bool skippable = (cur_instr & (0x01 << 7)) != 0; // aka the 'SKIP' bit in the instruction word
		if (skippable) {
			bool skipConditionSatisfied = (ccr & cmr & FLAG_MASK) != 0;
			if (isFlagSet(cmr, FLAG_NOT)) {
				skipConditionSatisfied = !skipConditionSatisfied;
			}
			skip = skipConditionSatisfied;
		} else {
			skip = false;
		}

		// --- Write Multiplier result N-1
		if (mulacc.write_result) {
			mulacc.product = (static_cast<int64_t>(sext24(mulacc.cValue)) * sext24(mulacc.dValue)) * (int64_t(1) << mulshift);
			if (mulacc.accumulate) {
				mulacc.result = mulacc.product + machl;
			} else {
				mulacc.result = mulacc.product;
			}

			if (mulacc.result < -(int64_t(1) << 47) || mulacc.result >= (int64_t(1) << 47)) {
				mac_overflow = true;
			} else {
				mac_overflow = false;
			}
			machl = mulacc.result;
			int32_t tmp = mac_overflow ? (machl < 0 ? 0x00800000 : 0x007fffff) : (mulacc.result & 0x0000ffffff000000ULL) >> 24;
			if (mulacc.dst & SRC_DST_REG) {
				write_reg(mulacc.cReg, tmp);
			}
			if (mulacc.dst & SRC_DST_DELAY) {
				write_to_dol(tmp);
			}
		}

		// *** T1, clock low
		// --- Start of multiplier cycle N
		mulacc.cReg = (uint8_t)((cur_instr >> 32) & 0xff);
		mulacc.dReg = (uint8_t)((cur_instr >> 40) & 0xff);
		mulacc.src = opSelect.mac_src;
		mulacc.dst = opSelect.mac_dst;
		mulacc.accumulate = ((cur_instr >> 6) & 0x01) != 0;
		mulacc.write_result = !skip;

		// --- Read Multiplier Operands N
		if (mulacc.src == SRC_DST_REG) {
			mulacc.cValue = read_reg(mulacc.cReg);
		} else { // must be SRC_DST_DELAY
			uint32_t dil24 = static_cast<uint32_t>(dil) << 8;
			mulacc.cValue = dil24;
		}
		mulacc.dValue = read_reg(mulacc.dReg);

		// *** T2, clock high
		// --- Write ALU Result N-1
		if (alu.write_result) {
			uint8_t flags = ccr;
			alu.result = alu_operation(alu.op, alu.aValue, alu.bValue, flags);
			if (alu.op != OP_CMP) {
				if (alu.dst & SRC_DST_REG) {
					write_reg(alu.aReg, alu.result);
				}
				if (alu.dst & SRC_DST_DELAY) {
					write_to_dol(alu.result);
				}
			}
			if (alu.update_ccr) {
				ccr = flags;
			}
		}

		// *** T2, clock low
		// --- Start of ALU cycle N
		alu.aReg = (cur_instr >> 16) & 0xff;
		alu.bReg = (cur_instr >> 24) & 0xff;
		alu.op = (cur_instr >> 12) & 0x0f;
		alu.src = opSelect.alu_src;
		alu.dst = opSelect.alu_dst;
		alu.write_result = !skip || (alu.op == OP_CMP);
		alu.update_ccr = !skippable || (alu.op == OP_CMP);

		if (alu.op == 0xf) {
			alu_operation_end();
		} else {
			// --- Read ALU Operands N
			if (ALU_OPERANDS[alu.op] == 1) {
				if (alu.src == SRC_DST_REG) {
					alu.bValue = read_reg(alu.bReg);
				} else { // must be SRC_DST_DELAY
					alu.bValue = static_cast<uint32_t>(dil) << 8;
				}
			} else {
				if (alu.src == SRC_DST_REG) {
					alu.aValue = read_reg(alu.aReg);
				} else { // must be SRC_DST_DELAY
					alu.aValue = static_cast<uint32_t>(dil) << 8;
				}
				alu.bValue = read_reg(alu.bReg);
			}
		}

		// --- RAM cycle N-1
		if (ram_p.cycle != RAM_CYCLE_READ) {
			if (ram_p.cycle == RAM_CYCLE_WRITE) {
				// If this is a write cycle, write the frontmost DOL value to RAM or I/O
				if (!ram_p.io) {
					dram_w(ram_p.address, dol[0]);
				}
			}
			// If this is a Write or Dump cycle, eject the frontmost DOL value.
			dol[0] = dol[1];
			if (dol_count > 0) {
				--dol_count;
			}
		}

		++pc;
	}
}

int32_t es5510_device::read_reg(uint8_t reg)
{
	if (reg < 0xc0) {
		return gpr[reg];
	} else {
		switch(reg)
		{
		case 234: return ser0r * 256;
		case 235: return ser0l * 256;
		case 236: return ser1r * 256;
		case 237: return ser1l * 256;
		case 238: return ser2r * 256;
		case 239: return ser2l * 256;
		case 240: return ser3r * 256;
		case 241: return ser3l * 256;
		case 242: return mac_overflow ? (machl < 0 ? 0x00000000 : 0x00ffffff) : (machl >>  0) & 0x00ffffff;
		case 243: return mac_overflow ? (machl < 0 ? 0x00800000 : 0x007fffff) : (machl >> 24) & 0x00ffffff;
		case 244: return dil * 256; // DIL when reading
		case 245: return dlength;
		case 246: return abase;
		case 247: return bbase;
		case 248: return dbase;
		case 249: return sigreg;
		case 250: return ccr << 16;
		case 251: return cmr << 16;
		case 252: return 0x00ffffff;
		case 253: return 0x00800000;
		case 254: return 0x007fffff;
		case 255: return 0;
		default:
			// unknown SPR
			return 0;
		}
	}
}

void es5510_device::run_once()
{
	// turn HALT off
	halt_asserted = false;

	// run for one instruction
	execute_one();

	// turn HALT on again
	halt_asserted = true;

	// run ESP to the end of its program, a few instructions at a time
	// ACRSynth: with a limit, so that a program without END cannot hang the host
	unsigned n = 1;
	while (state != STATE_HALTED && n < MAX_RUN_INSTRUCTIONS) {
		execute_one();
		++n;
	}
	if (state != STATE_HALTED) {
		state = STATE_HALTED;
		host_control &= ~0x04;
	}
	m_last_length = n;
}

#define WRITE_REG16(r, x) do { r = (((x) >> 8) & 0xffff); } while(0)

void es5510_device::write_reg(uint8_t reg, int32_t value)
{
	value &= 0x00ffffff;
	if (reg < 0xc0) {
		gpr[reg] = value;
	} else {
		switch(reg)
		{
		case 234: WRITE_REG16(ser0r, value);
			break;
		case 235: WRITE_REG16(ser0l, value);
			break;
		case 236: WRITE_REG16(ser1r, value);
			break;
		case 237: WRITE_REG16(ser1l, value);
			break;
		case 238: WRITE_REG16(ser2r, value);
			break;
		case 239: WRITE_REG16(ser2l, value);
			break;
		case 240: WRITE_REG16(ser3r, value);
			break;
		case 241: WRITE_REG16(ser3l, value);
			break;
		case 242: /* macl */ {
			int64_t masked = machl & (int64_t(0x00ffffffU) << 24);
			int64_t shifted = (int64_t)(value & 0x00ffffff) << 0;
			machl = sext48(masked | shifted);
			break;
		}
		case 243: /* mach */ {
			int64_t masked = machl & (int64_t(0x00ffffffU) << 0);
			int64_t shifted = (int64_t)(value & 0x00ffffff) << 24;
			machl = sext48(masked | shifted);
			mac_overflow = false;
			break;
		}
		case 244: /* MEMSIZ when writing */
			memshift = countLowOnes(value);
			memsiz = 0x00ffffff >> (24 - memshift);
			memmask = 0x00ffffff & ~memsiz;
			memincrement = 1 << memshift;
			dbase &= memmask;
			break;
		case 245: dlength = value;
			break;
		case 246: abase = value;
			break;
		case 247: bbase = value;
			break;
		case 248: dbase = value;
			break;
		case 249:
			sigreg = value;
			mulshift = BIT(sigreg, 22) ? 1 : 2;
			break;
		case 250: ccr = (value >> 16) & FLAG_MASK;
			break;
		case 251: cmr = (value >> 16) & (FLAG_MASK | FLAG_NOT);
			break;
		case 252: // no-op (minus one)
		case 253: // no-op (min)
		case 254: // no-op (max)
		case 255: // no-op (zero)
		default:  // unknown register
			break;
		}
	}
}

void es5510_device::write_to_dol(int32_t value) {
	int16_t dol16 = round_24_to_16(value);

	if (dol_count >= 2) {
		dol[0] = dol[1];
		dol[1] = dol16;
	} else {
		dol[dol_count++] = dol16;
	}
}

void es5510_device::alu_operation_end() {
	// Handle the END instruction separately
	// sample the HALT line
	if (halt_asserted) {
		// halt
		state = STATE_HALTED;
		host_control &= ~0x04; // Signal Host Access OK
	}
	// update the delay line base pointer
	dbase -= memincrement;
	if (dbase < 0) {
		dbase = dlength;
	}
	// Possibly reset the PC
	if (state == STATE_RUNNING) {
		pc = 0;
	}
}

int32_t es5510_device::alu_operation(uint8_t op, int32_t a, int32_t b, uint8_t &flags) {
	int32_t tmp;
	switch(op) {
	case 0x0: // ADD
		tmp = add(a, b, flags);
		return saturate(tmp, flags, (a & 0x00800000) != 0);

	case 0x1: // SUB
		tmp = add(a, negate(b), flags);
		return saturate(tmp, flags, (a & 0x00800000) != 0);

	case 0x2: // ADDU
		return add(a, b, flags);

	case 0x3: // SUBU
		return add(a, negate(b), flags);

	case 0x4: // CMP
		// perform the subtraction, only for its effect on the flags
		add(a, negate(b), flags);
		return a;

	case 0x5: // AND
		a &= b;
		flags = setFlagTo(flags, FLAG_N, (a & 0x00800000) != 0);
		flags = setFlagTo(flags, FLAG_Z, a == 0);
		return a;

	case 0x6: // OR
		a |= b;
		flags = setFlagTo(flags, FLAG_N, (a & 0x00800000) != 0);
		flags = setFlagTo(flags, FLAG_Z, a == 0);
		return a;

	case 0x7: // XOR
		a ^= b;
		flags = setFlagTo(flags, FLAG_N, (a & 0x00800000) != 0);
		flags = setFlagTo(flags, FLAG_Z, a == 0);
		return a;

	case 0x8: // ABS
	{
		flags = clearFlag(flags, FLAG_N);
		bool isNegative = (b & 0x00800000) != 0;
		flags = setFlagTo(flags, FLAG_C, isNegative);
		// Note: the absolute value is calculated by one's complement!
		int32_t result = isNegative ? (0x00ffffff ^ b) : b;
		flags = setFlagTo(flags, FLAG_Z, (result & 0x00ffffff) == 0);
		return result;
	}

	case 0x9: // MOV
		return b;

	case 0xa: // ASL2
		return asl(b, 2, flags);

	case 0xb: // ASL8
		return asl(b, 8, flags);

	case 0xc: // LS15
		flags = clearFlag(flags, FLAG_N);
		flags = setFlagTo(flags, FLAG_C, (b & 0x00800000) != 0);
		return (b * (1 << 15)) & 0x007fffff;

	case 0xd: // DIFF
		return add(0x007fffff, negate(b), flags);

	case 0xe: // ASR
		flags = setFlagTo(flags, FLAG_N, (b & 0x00800000) != 0);
		flags = setFlagTo(flags, FLAG_C, (b & 1) != 0);
		return (b >> 1) | (b & 0x00800000);

	case 0xf: // END - handled separately in alu_operation_end()
	default:
		return 0;
	}
}

} // namespace EnsoniqEmu
