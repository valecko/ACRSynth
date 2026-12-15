// license:BSD-3-Clause
// copyright-holders:Aaron Giles, Christian Brunschen, Mariusz Wojcieszek, R. Belmont, Joseph Zbiciak
//
// esqemu.h
//
// ACRSynth: Ensoniq VFX / VFX-SD / SD-1 chips ported from MAME (commit 148ff819),
// without the MAME device framework:
//   es5505_device  – OTIS sample playback chip (src/devices/sound/es5506.cpp, ES5505 part)
//   es5510_device  – ESP effects DSP (src/devices/cpu/es5510/es5510.cpp)
//   duart_device   – MC68681 DUART (src/devices/machine/mc68681.cpp), byte level
//
// ACRSynth: all chips run synchronously, one output sample at a time, driven by
// CEnsoniqCore (src/synth/ensoniq/ensoniqcore.cpp). Logging, save states and the
// disassembler were removed; behaviour changes are marked "ACRSynth:".
//

#ifndef _esqemu_h
#define _esqemu_h

#include <stddef.h>
#include <stdint.h>

namespace EnsoniqEmu
{

//**************************************************************************
//  ES5505 (OTIS)
//**************************************************************************

class es5505_device
{
public:
	typedef uint16_t (*read_port_func)(void* param);
	typedef void (*irq_func)(void* param, int state);

	es5505_device();

	// ACRSynth: replaces device_start() / set_region0/1 / callbacks
	void start(uint32_t clock, const uint16_t* region0, uint32_t words0, const uint16_t* region1, uint32_t words1);
	void set_read_port(read_port_func func, void* param) { m_read_port = func; m_read_port_param = param; }
	void set_irq(irq_func func, void* param) { m_irq_cb = func; m_irq_param = param; }

	uint16_t read(unsigned offset);
	void write(unsigned offset, uint16_t data, uint16_t mem_mask = 0xffff);

	// ACRSynth: one sample of the 4 stereo output channels (20-bit, clamped)
	void generate_sample(int32_t* out8);

	uint32_t sample_rate() const { return m_master_clock / (16 * (m_active_voices + 1)); }
	unsigned active_voices() const { return m_active_voices + 1u; }
	unsigned playing_voices() const; // ACRSynth: voices not stopped, for the info screen

private:
	enum { LP3 = 1, LP4 = 2, LP_MASK = LP3 | LP4 };

	static constexpr int VOLUME_ACC_BIT = 20;
	static constexpr int ADDRESS_FRAC_BIT = 11;
	static constexpr int VOLUME_BIT_ES5505 = 8;
	static constexpr int ADDRESS_INTEGER_BIT_ES5505 = 20;
	static constexpr int ADDRESS_FRAC_BIT_ES5505 = 9;

	struct es550x_voice
	{
		uint32_t control = 0;
		uint64_t freqcount = 0;
		uint64_t start = 0;
		uint32_t lvol = 0;
		uint64_t end = 0;
		uint64_t accum = 0;
		uint32_t rvol = 0;
		uint32_t k2 = 0;
		uint32_t k1 = 0;
		int32_t o4n1 = 0;
		int32_t o3n1 = 0;
		int32_t o3n2 = 0;
		int32_t o2n1 = 0;
		int32_t o2n2 = 0;
		int32_t o1n1 = 0;
		uint8_t index = 0;
	};

	static uint32_t get_lp(uint32_t control) { return (control >> 10) & LP_MASK; }
	static uint32_t get_ca(uint32_t control) { return (control >> 8) & 3; }
	static uint32_t get_bank(uint32_t control) { return (control >> 2) & 1; }

	uint64_t get_address_acc_shifted_val(uint64_t val, int bias = 0) const
	{
		const int s = m_address_acc_shift - bias;
		return s >= 0 ? val << s : val >> -s;
	}
	uint64_t get_address_acc_res(uint64_t val, int bias = 0) const
	{
		const int s = m_address_acc_shift - bias;
		return s >= 0 ? val >> s : val << -s;
	}
	uint64_t get_integer_addr(uint64_t accum, int32_t bias = 0) const
	{
		return ((accum + (static_cast<uint64_t>(bias) << ADDRESS_FRAC_BIT)) & m_address_acc_mask) >> ADDRESS_FRAC_BIT;
	}
	int64_t get_sample(int32_t sample, uint32_t volume) const
	{
		return (static_cast<int64_t>(sample) * m_volume_lookup[volume & 0xff]) >> m_volume_acc_shift;
	}
	uint16_t read_sample(const es550x_voice* voice, uint32_t addr) const
	{
		const uint32_t bank = get_bank(voice->control);
		return addr < m_region_words[bank] ? m_region[bank][addr] : 0;
	}

	void compute_tables(uint32_t total_volume_bit, uint32_t exponent_bit, uint32_t mantissa_bit);
	void get_accum_mask(uint32_t address_integer, uint32_t address_frac);
	int32_t interpolate(int32_t sample1, int32_t sample2, uint64_t accum) const;
	void apply_filters(es550x_voice* voice, int32_t& sample);
	void check_for_end_forward(es550x_voice* voice, uint64_t& accum);
	void check_for_end_reverse(es550x_voice* voice, uint64_t& accum);
	void generate_pcm(es550x_voice* voice, int32_t* dest);
	void generate_irq(es550x_voice* voice, int v);
	void update_internal_irq_state();
	void set_active_voices(uint16_t data);

	void reg_write_low(es550x_voice* voice, unsigned offset, uint16_t data, uint16_t mem_mask);
	void reg_write_high(es550x_voice* voice, unsigned offset, uint16_t data, uint16_t mem_mask);
	void reg_write_test(es550x_voice* voice, unsigned offset, uint16_t data, uint16_t mem_mask);
	uint16_t reg_read_low(es550x_voice* voice, unsigned offset);
	uint16_t reg_read_high(es550x_voice* voice, unsigned offset);
	uint16_t reg_read_test(es550x_voice* voice, unsigned offset);

	uint32_t m_master_clock;
	int m_address_acc_shift;
	uint64_t m_address_acc_mask;
	int m_volume_acc_shift;
	uint8_t m_current_page;
	uint8_t m_active_voices;
	uint16_t m_mode;
	uint8_t m_irqv;
	es550x_voice m_voice[32];
	uint32_t m_volume_lookup[256];

	const uint16_t* m_region[2];
	uint32_t m_region_words[2];

	read_port_func m_read_port;
	void* m_read_port_param;
	irq_func m_irq_cb;
	void* m_irq_param;
};

//**************************************************************************
//  ES5510 (ESP)
//**************************************************************************

class es5510_device
{
public:
	static constexpr uint32_t DRAM_SIZE = (1 << 20);
	static constexpr uint32_t DRAM_MASK = (DRAM_SIZE - 1);

	es5510_device();
	~es5510_device();

	bool start();  // ACRSynth: allocates the GPR / instruction / DRAM arrays
	void reset();

	uint8_t host_r(unsigned offset);
	void host_w(unsigned offset, uint8_t data);

	int16_t ser_r(int offset);
	void ser_w(int offset, int16_t data);

	void run_once();

	// ACRSynth: number of microinstructions of the last run_once() (load statistics)
	unsigned last_program_length() const { return m_last_length; }

private:
	enum state_t { STATE_RUNNING = 0, STATE_HALTED = 1 };
	enum op_src_dst_t { SRC_DST_REG = 1 << 0, SRC_DST_DELAY = 1 << 1, SRC_DST_BOTH = (1 << 0) | (1 << 1) };
	struct op_select_t { op_src_dst_t alu_src, alu_dst, mac_src, mac_dst; };
	enum ram_control_access_t { RAM_CONTROL_DELAY = 0, RAM_CONTROL_TABLE_A, RAM_CONTROL_TABLE_B, RAM_CONTROL_IO };
	enum ram_cycle_t { RAM_CYCLE_READ = 0, RAM_CYCLE_WRITE = 1, RAM_CYCLE_DUMP_FIFO = 2 };
	struct ram_control_t { ram_cycle_t cycle; ram_control_access_t access; };

	static const int ALU_OPERANDS[16];
	static const op_select_t OPERAND_SELECT[16];
	static const ram_control_t RAM_CONTROL[8];

	struct alu_t
	{
		uint8_t aReg, bReg;
		op_src_dst_t src, dst;
		uint8_t op;
		int32_t aValue, bValue, result;
		bool update_ccr, write_result;
	};
	struct mulacc_t
	{
		uint8_t cReg, dReg;
		op_src_dst_t src, dst;
		bool accumulate;
		int32_t cValue, dValue;
		int64_t product, result;
		bool write_result;
	};
	struct ram_t
	{
		int32_t address;
		bool io;
		ram_cycle_t cycle;
	};

	void execute_one();
	int32_t read_reg(uint8_t reg);
	void write_reg(uint8_t reg, int32_t value);
	void write_to_dol(int32_t value);
	int32_t alu_operation(uint8_t op, int32_t a, int32_t b, uint8_t& flags);
	void alu_operation_end();
	int16_t dram_r(int addr) { return m_dram[addr & DRAM_MASK]; }
	void dram_w(int addr, int16_t data) { m_dram[addr & DRAM_MASK] = data; }

	bool halt_asserted;
	uint8_t pc;
	state_t state;
	int32_t* gpr;
	int16_t ser0r, ser0l, ser1r, ser1l, ser2r, ser2l, ser3r, ser3l;
	int64_t machl;
	bool mac_overflow;
	int16_t dil;
	int32_t memsiz, memmask, memincrement;
	int8_t memshift;
	int32_t dlength, abase, bbase, dbase, sigreg;
	int mulshift;
	int8_t ccr, cmr;
	int16_t dol[2];
	int dol_count;
	uint64_t* instr;
	int16_t* m_dram;

	int32_t dol_latch, dil_latch;
	uint32_t dadr_latch;
	int32_t gpr_latch;
	uint64_t instr_latch;
	uint8_t ram_sel, host_control, host_serial;

	alu_t alu;
	mulacc_t mulacc;
	ram_t ram, ram_p, ram_pp;
	unsigned m_last_length;
};

//**************************************************************************
//  MC68681 DUART (byte level)
//**************************************************************************

// ACRSynth: the serial channels move whole bytes. A transmitted byte is handed
// to tx_func after one character time; received bytes are pushed by the machine
// (MIDI paced at the MIDI byte rate, panel replies at the panel rate). Time is
// counted in CPU cycles of the host machine (double, advanced by advance()).
class duart_device
{
public:
	typedef void (*tx_func)(void* param, int channel, uint8_t data);
	typedef void (*outport_func)(void* param, uint8_t data);

	duart_device();

	void start(double cpu_clock, uint32_t duart_clock, uint32_t ip3clk, uint32_t ip5clk);
	void reset();
	void set_tx(tx_func func, void* param) { m_tx = func; m_tx_param = param; }
	void set_outport(outport_func func, void* param) { m_outport = func; m_outport_param = param; }

	uint8_t read(unsigned offset);
	void write(unsigned offset, uint8_t data);

	// Advance the time by nCycles CPU cycles and run due events
	void advance(double nCycles);
	double now() const { return m_now; }

	// Byte into the receiver of a channel; false = receiver disabled or FIFO full (byte lost)
	bool rx_byte(int channel, uint8_t data);
	bool rx_enabled(int channel) const { return m_ch[channel].rx_enabled; }
	bool rx_can_accept(int channel) const { return m_ch[channel].rx_enabled && m_ch[channel].rx_fifo_num < RX_FIFO_SIZE; }
	unsigned rx_overruns() const { return m_overruns; }

	void ip_w(int bit, int state);
	bool irq() const { return (m_isr & m_imr) != 0; }
	uint8_t irq_vector() const { return m_ivr; }

private:
	static constexpr int RX_FIFO_SIZE = 3;

	struct channel_t
	{
		uint8_t CR, CSR, MR1, MR2, MR_ptr, SR;
		bool rx_enabled;
		uint8_t rx_fifo[RX_FIFO_SIZE];
		int rx_fifo_read_ptr, rx_fifo_write_ptr, rx_fifo_num;
		bool tx_enabled;
		bool tx_shift_busy;     // a byte is being shifted out
		uint8_t tx_shift_data;
		bool tx_data_in_buffer; // a second byte waits in THR
		uint8_t tx_data;
		double tx_done_time;    // end of the character in the shifter
		double tx_ready_time;   // TxRDY after the start bit (0 = none pending)
		int tx_baud;
	};

	void write_chan_reg(int ch, int reg, uint8_t data);
	uint8_t read_chan_reg(int ch, int reg);
	void write_CR(int ch, uint8_t data);
	void write_TX(int ch, uint8_t data);
	uint8_t read_rx_fifo(int ch);
	void chan_update_interrupts(int ch);
	void set_ISR_bits(int mask);
	void clear_ISR_bits(int mask);
	int calc_baud(int ch, uint8_t data) const;
	double char_cycles(int ch) const;
	void update_outport();
	double ct_rate() const;
	void start_ct(int count);

	double m_cpu_clock;
	uint32_t m_clock, m_ip3clk, m_ip5clk;
	double m_now;

	uint8_t m_acr, m_imr, m_isr, m_opcr, m_opr, m_ipcr, m_ip_last_state, m_ivr;
	uint16_t m_ctr;
	bool m_half_period;
	bool m_ct_running;
	double m_ct_time;   // next counter/timer event
	double m_ct_start;  // start of the current period (for CUR/CLR reads)
	channel_t m_ch[2];
	unsigned m_overruns;

	tx_func m_tx;
	void* m_tx_param;
	outport_func m_outport;
	void* m_outport_param;
};

} // namespace EnsoniqEmu

#endif
