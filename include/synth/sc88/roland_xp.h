// license:BSD-3-Clause
// copyright-holders:superctr, giulioz
/***************************************************************************
    Roland XP (MBCS30109) 64-voice PCM chip with its effect DSP, engine SC-88

    ACRSynth: standalone port of MAME (mamedev/mame commit 148ff819fe7d)
      src/devices/sound/roland_xp.cpp, roland_xp.h  (superctr, giulioz)
    made by tests/sc88/port_xp.py. Removed: the device / scheduler / sound
    stream / save state / debugger framework and the disassembler. The wave
    ROM address space is a table of 1 MB regions, the callbacks are plain
    function pointers, the host runs the chip with run_cycles() and takes
    one output frame per frame callback. Written for C++14.
***************************************************************************/

#ifndef ACRSYNTH_ROLAND_XP_H
#define ACRSYNTH_ROLAND_XP_H

#include "synth/h8500/h8500core.h"

namespace SC88Emu {

using namespace H8500Emu;

class roland_xp_device
{
public:
	static constexpr int MAX_VOICES = 64;
	static constexpr int BUS_COUNT = 64;
	static constexpr int DSP_SLOTS = 288;
	static constexpr int DSP_BUDGET = 256;
	static constexpr int IRAM_CELLS = 192;
	static constexpr int ERAM_SIZE = 0x10000;
	static constexpr int OUTPUT_PORTS = 3;
	static constexpr int OUTPUTS = OUTPUT_PORTS * 2;

	enum output_port { PORT_B = 0, PORT_C = 1, PORT_D = 2 };

	enum page_index
	{
		CONTROL = 0x00, ADDRESS = 0x01, LOOP = 0x02, END = 0x03, EXPONENTS = 0x04,
		PREDICTOR = 0x0c, INCREMENT = 0x0d, PHASE = 0x0e, SERVICE = 0x10,
		RESO_TARGET = 0x11, PITCH_TARGET = 0x12, TVF_TARGET = 0x13, TVA2_TARGET = 0x14, TVA1_TARGET = 0x15,
		RESO_CONTROL = 0x16, PITCH_CONTROL = 0x17, TVF_CONTROL = 0x18, TVA2_CONTROL = 0x19, TVA1_CONTROL = 0x1a,
		PITCH_SEED = 0x1b, TVF_SEED = 0x1c, TVA2_SEED = 0x1d, TVA1_SEED = 0x1e,
		FILTER = 0x20, RESO_SEED = 0x21, CUTOFF = 0x22, AMPLITUDE = 0x23,
		PITCH_STEP = 0x24, TVF_STEP = 0x25, TVA1_STEP = 0x26, SMOOTH = 0x27,
		FILTER_BAND = 0x28, FILTER_LOW = 0x29, OUTPUT = 0x2a
	};

	enum register_address
	{
		CRAM_BASE = 0x2c00, IRAM_BASE = 0x3000, IRAM3_BASE = 0x3200, IRAM3_TARGET_BASE = 0x3300, PRAM_BASE = 0x3400,
		RUN_MASK = 0x3900, ROM_SELECT = 0x3908, READBACK_LOW = 0x3910, READBACK_HIGH = 0x3912, HIGHEST_VOICE = 0x3914,
		DSP_MODE = 0x3916, IRQ_STATUS = 0x3918, IRQ_ACK = 0x391a, STATUS = 0x391c, ROM_PAGE = 0x3920, ROM_BANK = 0x3922,
		SERIAL_CONFIG = 0x3924, DSP_CONFIG = 0x3926, IRAM3_RATE = 0x3928, DIAG_SELECT = 0x3930, SERIAL_FORMAT = 0x3932,
		VOICE_SELECT = 0x3934, VOICE_WINDOW = 0x3940, VOICE_WINDOW_END = 0x39f0, SEND_WINDOW = 0x39f8,
		SEND_BASE = 0x3a00, ROM_WINDOW = 0x3c00
	};

	enum irq_reason
	{
		IRQ_RESO_DONE = 0, IRQ_TVF_DONE = 1, IRQ_PITCH_DONE = 2, IRQ_TVA2_DONE = 3, IRQ_VOICE_DONE = 4,
		IRQ_LOOP_REACHED = 5, IRQ_LOOP_ALTERNATE = 6, IRQ_FETCH_OVERLOAD = 7, IRQ_MUTE_CHANGED = 8,
		IRQ_REASONS = 16
	};

	roland_xp_device();

	// ACRSynth: device_start() + device_reset()
	void reset();

	// ACRSynth: the wave ROM space, 128 regions of 1 MB (region number =
	// address bits 26-20); nullptr = unmapped (reads 0)
	void set_wave_region(int region, const u8 *data) { m_wave_region[region & 0x7f] = data; }

	// ACRSynth: callbacks (MAME devcb), ctx is passed back
	typedef void (*line_cb)(void *ctx, int state);
	typedef void (*port_out_cb)(void *ctx, int port, u32 data);
	typedef u32 (*port_in_cb)(void *ctx, int strobe);
	void set_int_callback(line_cb cb, void *ctx) { m_int_cb = cb; m_int_ctx = ctx; }
	void set_port_out_callback(port_out_cb cb, void *ctx) { m_port_out_cb = cb; m_port_out_ctx = ctx; }
	void set_port_a_in_callback(port_in_cb cb, void *ctx) { m_port_a_in_cb = cb; m_port_a_in_ctx = ctx; }
	// called at every frame end, after the frame's output words are set
	void set_frame_callback(line_cb cb, void *ctx) { m_frame_cb = cb; m_frame_ctx = ctx; }

	// ACRSynth: execute_run(), n chip cycles (24.576 MHz / 3)
	void run_cycles(u64 n);

	// ACRSynth: the frame's output word of a port half (sound_stream_update),
	// 24-bit range
	s32 port_word(int port, int half) const { return m_port_word[port][half]; }
	u32 port_a_out_r(int strobe);

	// ACRSynth: diagnostics
	int voice_count() const { return (m_regs[HIGHEST_VOICE >> 1] & 0x3f) + 1; }
	unsigned running_voices() const;
	u32 frame_counter() const { return m_frame_counter; }

	u16 read(offs_t offset);
	void write(offs_t offset, u16 data);

protected:
	enum ramp_index { RAMP_PITCH, RAMP_TVF, RAMP_RESO, RAMP_TVA2, RAMP_TVA1 };
	enum ramp_law { LAW_LINEAR, LAW_EXPONENTIAL, LAW_S_CURVE };
	enum launch_phase { IDLE, PRELOAD, INITIALIZE, STARTING, RUNNING };

	struct ramp_pages
	{
		u8 current;
		u8 control;
		u8 target;
		u8 step;
		u8 reason;
	};

	struct voice
	{
		u8 phase = IDLE;
		u8 format = 0;
		u8 fade_entry = 0;
	};

	struct address_step
	{
		u32 address;
		bool backward;
	};

	struct wave_cell
	{
		s32 mantissa;
		int exponent;
	};

	enum dsp_input { INPUT_PREVIOUS = 0, INPUT_ACC = 1, INPUT_R = 2, INPUT_LATCH = 3 };
	enum dsp_special { SPECIAL_NOP = 0, SPECIAL_BRANCH = 1, SPECIAL_INDEXED_READ = 2, SPECIAL_PARALLEL = 3 };

	struct dsp_slot
	{
		u8 st;
		u8 word;
		u8 input;
		u8 function;
		u8 ext;
		u8 eram_op;
		u8 eram_second;
		u16 eram_offset;
		u16 cram;
		s32 coefficient;
		s32 raw;

		bool special(dsp_special which) const { return function == 0 && input == which; }
	};

	struct dsp_state
	{
		s32 acc = 0;
		s32 product = 0;
		s32 product_prev = 0;
		s32 r = 0;
		s32 input = 0;
		s32 input_prev = 0;
		s32 now = 0;
		s32 latch = 0;
		s32 gain = 0;
		u8 now_valid = 0;
		u16 cursor = 0;
	};

	s32 exp_decode(s32 value) const;

	int slot_count() const { return voice_count() * 4; }
	int ramp_base() const { return 256 - ((m_regs[DSP_CONFIG >> 1] >> 8) & 0x1f); }

	static int page_word(int voice, int index) { return ((index & 0xff) << 7) | ((voice & 63) << 1); }
	u32 page(int voice, int index) const;
	void set_page(int voice, int index, u32 value);
	u16 send(int voice, int bank) const { return m_regs[(SEND_BASE >> 1) + (bank & 3) * 64 + (voice & 63)]; }
	bool running(int voice) const { return (m_run_mask >> (voice & 63)) & 1; }

	void write_run_mask(int word, u16 data);
	void commit_run_mask();
	void load_latch(offs_t address);
	void update_int();
	bool offer_irq(int voice, int reason);
	void marker_reached(int voice);
	void update_mute(int voice);

	static bool linear_law(int index, u32 control);
	static s32 linear_step(s32 target, s32 current, int rate);
	static bool s_curve_law(int index, u32 control);
	void service_ramp(int voice, int index, bool launching);
	void update_amplitude(int voice);

	// ACRSynth: memory_access<27, 0, 0, ENDIANNESS_LITTLE>::cache m_wave_cache
	u8 wave_byte(u32 address) const
	{
		const u8 *r = m_wave_region[(address >> 20) & 0x7f];
		return r ? r[address & 0xfffff] : 0;
	}
	u8 rom_byte(int region, u32 offset) const { return wave_byte((u32(region & 0x7f) << 20) | (offset & 0xfffff)); }
	wave_cell cell_at(int voice, u32 control, u32 address);
	static s32 delta_of(wave_cell c);
	static s32 tap(s32 weight, wave_cell c);
	void launch(int voice);
	address_step advance(int voice, u32 control, address_step s) const;
	bool at_marker(int voice, u32 control, address_step s) const;
	void deposit(int voice, int bank);
	void run_voice(int voice);

	static s64 clamp64(s64 v, s64 lo, s64 hi) { return v < lo ? lo : v > hi ? hi : v; }
	static s32 clamp24(s64 value) { return s32(clamp64(value, -0x800000, 0x7fffff)); }
	static s32 clamp29(s64 value) { return s32(clamp64(value, -0x10000000, 0x0fffffff)); }
	static s32 sext(s64 value, int bits) { return s32(s64(u64(value) << (64 - bits)) >> (64 - bits)); }
	static s32 wrap29(s64 value) { return sext(value, 29); }
	static s32 wrap24(s32 value) { return sext(value, 24); }
	static s32 wrap20(s32 value) { return sext(value, 20); }
	static s32 wrap18(s32 value) { return sext(value, 18); }
	static s32 fold24(s32 value);
	static s32 multiply(s32 operand, s32 coefficient) { return clamp29((s64(operand) * coefficient) / 8192); }
	static s32 multiply_q15(s32 operand, s32 factor, int shift) { return clamp29(((s64(operand) * factor) << shift) / 32768); }
	static s32 gain_current(s32 cell) { return s16(cell >> 10); }
	static s32 gain_goal(s32 cell);
	int cell(int word, int parity) const;
	int cell(int word) const { return cell(word, m_parity); }
	static int host_cell(offs_t address) { return (address - IRAM_BASE) >> 2; }
	s32 wire_word(s32 word) const;
	void write_iram(int cell, u32 value);
	void write_iram_target(int word, u16 value);
	void decode_program();
	void update_iram_ramps();
	s32 operand(const dsp_slot &s) const;
	s32 factor(int select, bool complement) const;
	bool alu(int function, int mode, s32 immediate);
	void parallel_op(const dsp_slot &s);
	void execute(const dsp_slot &s);
	void strobe(const dsp_slot &s);
	void dsp_frame_start();
	void dsp_step();
	void frame_end();
	void cycle();

	static const ramp_pages RAMPS[5];

	const u8 *m_wave_region[128];

	line_cb m_int_cb;
	void *m_int_ctx;
	port_out_cb m_port_out_cb;
	void *m_port_out_ctx;
	port_in_cb m_port_a_in_cb;
	void *m_port_a_in_ctx;
	line_cb m_frame_cb;
	void *m_frame_ctx;

	u16 m_regs[0x2000];
	struct voice m_voices[MAX_VOICES];
	u64 m_bus_written;

	u64 m_run_mask;
	u64 m_run_pending;
	u32 m_read_latch;
	u16 m_write_latch;
	u32 m_frame_counter;

	u16 m_irq_event;
	bool m_irq_active;
	bool m_irq_frame_used;
	bool m_int_state;

	s32 m_eram[ERAM_SIZE];
	s32 m_exp_table[257];
	s32 m_iram[IRAM_CELLS];
	u8 m_iram_ramping[64];
	dsp_slot m_program[DSP_SLOTS];
	dsp_state m_dsp;
	s32 m_landing[2];
	u8 m_landing_valid;
	bool m_program_dirty;
	bool m_dsp_enabled;
	u8 m_parity;

	s32 m_pc;
	u16 m_cycle;

	u8 m_position;
	u8 m_strobe_a;
	u8 m_strobe_bcd;
	s32 m_port_a_out[DSP_SLOTS];
	s32 m_port_word[OUTPUT_PORTS][2];
	s32 m_port_a_in;
	s32 m_port_b_in;
	bool m_port_in_enabled;
};

} // namespace SC88Emu

#endif // ACRSYNTH_ROLAND_XP_H
