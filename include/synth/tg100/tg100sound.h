// license:BSD-3-Clause
// copyright-holders:Miguel Angel Horna, superctr

/***************************************************************************
    Yamaha YMW258-F (GEW8, MultiPCM) and YM3413 (LDSP) of the TG100,
    engine TG100

    ACRSynth: standalone port of MAME (mamedev/mame commit 148ff819fe7d)
      src/devices/sound/gew.cpp, multipcm.cpp   (Miguel Angel Horna)
      src/devices/sound/ym3413.cpp              (superctr)
    Removed: the MAME device / sound stream / ROM interface / save state
    framework, the sample dump. generate() produces n frames at the chip
    rate (clock / 224) with the integer values that MAME passes to
    put_int_clamp() (16-bit range): GEW8 left, right and the mono effect
    send. The LDSP runs at the same rate (64 * fs), one frame per GEW8
    frame. Written for C++14.
***************************************************************************/

#ifndef ACRSYNTH_TG100SOUND_H
#define ACRSYNTH_TG100SOUND_H

#include <stdint.h>

namespace TG100Emu {

/* GEW8 sample player with the MultiPCM register interface (multipcm_device) */
class gew8_device {
public:
	static constexpr unsigned VOICES = 28;

	// ACRSynth: rom = sample ROM (big endian bytes), mask = size - 1
	gew8_device();
	void set_rom(const uint8_t *rom, uint32_t mask) { m_rom = rom; m_rom_mask = mask; }
	// ACRSynth: device_start() for the given clock
	void start(uint32_t clock);
	void reset();

	// ACRSynth: dsp_cd = YM3413 control port, called for offset 0xd
	void write(uint32_t offset, uint8_t data);
	uint8_t read() const { return 0; }
	void set_dsp_cd(void (*cb)(void *, uint8_t), void *ctx) { m_dsp_cd_cb = cb; m_dsp_cd_ctx = ctx; }

	// ACRSynth: out = 3 values per frame (left, right, effect send)
	void generate(int32_t *out, unsigned n);

	// ACRSynth: diagnostics
	unsigned playing_voices() const;

private:
	struct sample_t
	{
		uint32_t m_start = 0;
		uint32_t m_loop = 0;
		uint32_t m_end = 0;
		uint8_t m_attack_reg = 0;
		uint8_t m_decay1_reg = 0;
		uint8_t m_decay2_reg = 0;
		uint8_t m_decay_level = 0;
		uint8_t m_release_reg = 0;
		uint8_t m_key_rate_scale = 0;
		uint8_t m_lfo_vibrato_reg = 0;
		uint8_t m_lfo_amplitude_reg = 0;
		uint8_t m_format = 0;
	};

	enum class state_t : uint8_t
	{
		ATTACK,
		DECAY1,
		DECAY2,
		RELEASE
	};

	struct envelope_gen_t
	{
		int32_t m_volume = 0;
		state_t m_state = state_t::ATTACK;
		uint8_t m_reverb = 0;
		int32_t step = 0;
		//step vals
		int32_t m_attack_rate = 0;  // Attack
		int32_t m_decay1_rate = 0;  // Decay1
		int32_t m_decay2_rate = 0;  // Decay2
		int32_t m_release_rate = 0; // Release
		int32_t m_decay_level = 0;  // Decay level
	};

	struct lfo_t
	{
		uint16_t m_phase = 0;
		uint32_t m_phase_step = 0;
		int32_t *m_table = nullptr;
		int32_t *m_scale = nullptr;
	};

	struct slot_t
	{
		uint8_t m_regs[11] = { };
		bool m_playing = false;
		sample_t m_sample;
		uint32_t m_offset = 0;
		uint8_t m_octave = 0;
		uint16_t m_pitch = 0;
		uint32_t m_step = 0;
		bool m_reverse = false;
		uint32_t m_pan = 0;
		uint8_t m_dsp_send = 0;
		uint32_t m_total_level = 0;
		uint32_t m_dest_total_level = 0;
		int32_t m_total_level_step = 0;
		int32_t m_prev_sample = 0;
		envelope_gen_t m_envelope_gen;
		uint8_t m_lfo_frequency = 0;
		lfo_t m_pitch_lfo; // Pitch lfo
		uint8_t m_vibrato = 0;
		lfo_t m_amplitude_lfo; // AM lfo
		uint8_t m_tremolo = 0;
	};

	uint32_t value_to_fixed(const uint32_t bits, const float value);

	void retrigger_sample(slot_t &slot);
	void update_step(slot_t &slot);

	static constexpr uint32_t TL_SHIFT = 12;
	static constexpr uint32_t EG_SHIFT = 16;
	static constexpr uint32_t LFO_SHIFT = 8;

	// Internal LFO functions
	void lfo_init();
	void lfo_compute_step(lfo_t &lfo, uint32_t lfo_frequency, uint32_t LFOS, int32_t amplitude_lfo);
	int32_t pitch_lfo_step(lfo_t &lfo);
	int32_t amplitude_lfo_step(lfo_t &lfo);

	// Internal envelope functions
	void envelope_generator_init(const double (&rates)[64], double attack_decay_ratio);
	int32_t envelope_generator_update(slot_t &slot);
	void envelope_generator_calc(slot_t &slot);
	uint32_t get_rate(uint32_t *steps, int32_t rate, uint32_t val);

	void init_sample(sample_t &sample, uint32_t index);
	void write_slot(slot_t &slot, int32_t reg, uint8_t data);
	uint8_t read_byte(uint32_t adr) const { return m_rom[adr & m_rom_mask]; }

	static const double BASE_TIMES[64];

	static const float LFO_FREQ[8];
	static const float PHASE_SCALE_LIMIT[8];
	static const float AMPLITUDE_SCALE_LIMIT[8];
	static const uint8_t DSP_SEND_LEVEL[16];
	static const int32_t VALUE_TO_CHANNEL[32];

	// internal state
	const uint8_t *m_rom;
	uint32_t m_rom_mask;
	void (*m_dsp_cd_cb)(void *, uint8_t);
	void *m_dsp_cd_ctx;

	slot_t m_slots[VOICES];
	float m_rate;
	uint32_t m_cur_slot;
	uint32_t m_address;

	uint32_t m_attack_step[0x40];
	uint32_t m_decay_release_step[0x40];   // Envelope step tables
	uint32_t m_freq_step_table[0x400];     // Frequency step table

	int32_t m_left_pan_table[0x800];
	int32_t m_right_pan_table[0x800];
	int32_t m_linear_to_exp_volume[0x400];
	int32_t m_total_level_steps[2];

	int32_t m_pitch_table[256];
	int32_t m_pitch_scale_tables[8][256];
	int32_t m_amplitude_table[256];
	int32_t m_amplitude_scale_tables[8][256];
};

/* YM3413 LDSP reverb / delay DSP (ym3413_device) */
class ym3413_device {
public:
	static constexpr uint32_t RAM_WORDS = 0x8000;   // TG100: set_ram_words(0x8000)

	ym3413_device() {}
	void reset();

	// control data port (CDI), one byte at a time
	void cd_w(uint8_t data);

	// ACRSynth: one frame, inputs and outputs in the 16-bit range
	void frame(int32_t in_l, int32_t in_r, int32_t &out_l, int32_t &out_r);

	uint8_t level() const { return m_level; }
	// ACRSynth: diagnostics (control words received, non-zero program bytes)
	unsigned commands() const { return m_commands; }
	unsigned program_bytes() const
	{
		unsigned n = 0;
		for (const auto &bank : m_micro)
			for (uint8_t b : bank)
				n += b != 0;
		return n;
	}

private:
	static constexpr unsigned STEPS = 64;

	// one step at which the serial input pair is handed to the program and the
	// delay address counter decrements (see the notes in the source file)
	static constexpr unsigned FRAME_STEP = 60;

	static constexpr unsigned COEF_FRAC = 7;
	static constexpr unsigned ACC_BITS = 26;

	void command(uint8_t cmd, uint8_t data);
	void run_frame(int16_t in_l, int16_t in_r);

	static int16_t export_acc(int32_t acc, uint32_t shift);

	static constexpr uint32_t m_ram_mask = RAM_WORDS - 1;
	int16_t m_ram[RAM_WORDS];

	// control data port
	uint8_t m_cd_buf[4];
	uint8_t m_cd_count;
	unsigned m_commands = 0;

	// registers visible from the control data port
	uint8_t m_control;       // command 00
	uint8_t m_mode;          // command 01
	uint8_t m_pointer;       // command 02
	uint8_t m_bank;          // command 03
	uint8_t m_level;         // command 06
	uint8_t m_micro[4][STEPS];
	int8_t m_coef[STEPS];
	uint16_t m_addr[STEPS / 2];

	// datapath
	int16_t m_r[8];         // register file loaded from delay memory / serial input
	int16_t m_t[16];        // register file loaded from the accumulator
	int32_t m_acc;
	int16_t m_mdr;          // memory read data
	int16_t m_mdr_next;
	uint8_t m_mdr_step;
	int16_t m_out_bus;
	int16_t m_out[2];
	int16_t m_in[2];
	uint16_t m_counter;
};

} // namespace TG100Emu

#endif // ACRSYNTH_TG100SOUND_H
