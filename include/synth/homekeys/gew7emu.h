// license:BSD-3-Clause
// copyright-holders:Olivier Galibert, Devin Acker, Miguel Angel Horna
/***************************************************************************

    gew7emu.h

    ACRSynth: Yamaha YMW270-F (GEW7) without the MAME framework, ported from
    MAME commit 148ff819fe7d:
      - src/devices/cpu/m6502/m6502.cpp, w65c02.cpp (W65C02 core; opcodes
        generated from the .lst files by tests/homekeys/gen_w65c02.py into
        w65c02ops.hxx, "full" variants only)
      - src/devices/cpu/m6502/gew7.cpp, m6502mcu.ipp (timers, banks, ports)
      - src/devices/sound/gew.cpp, gew7.cpp (12-voice PCM)
    The CPU, the memory map and the peripherals are one class so that memory
    accesses are not virtual calls. A subclass supplies the port wiring.

***************************************************************************/

#ifndef _gew7emu_h
#define _gew7emu_h

#include <stddef.h>
#include <stdint.h>

namespace GEW7Emu
{

typedef uint8_t u8;
typedef uint16_t u16;
typedef uint32_t u32;
typedef uint64_t u64;
typedef int16_t s16;
typedef int32_t s32;

// Yamaha GEW7 PCM (gew_pcm_device + gew7_pcm_device), 12 voices, clock / 72
class gew7_pcm
{
public:
	static constexpr unsigned VOICES = 12;
	static constexpr unsigned CLOCK_DIVIDER = 72;

	void start(u32 clock, const u8 *rom, u32 rom_mask);
	void reset();

	void write(u32 offset, u8 data);
	u8 read(u32 offset);
	void write_hi(u32 offset, u8 data);
	u8 read_hi(u32 offset);

	// one output sample (left, right), clamped like put_int_clamp(..., 32768)
	void generate(s32 &left, s32 &right);
	unsigned active_voices() const;

private:
	struct sample_t
	{
		u32 m_start = 0;
		u32 m_loop = 0;
		u32 m_end = 0;
		u8 m_attack_reg = 0;
		u8 m_decay1_reg = 0;
		u8 m_decay2_reg = 0;
		u8 m_decay_level = 0;
		u8 m_release_reg = 0;
		u8 m_key_rate_scale = 0;
		u8 m_lfo_vibrato_reg = 0;
		u8 m_lfo_amplitude_reg = 0;
		u8 m_format = 0;
	};

	enum class state_t : u8 { ATTACK, DECAY1, DECAY2, RELEASE };

	struct envelope_gen_t
	{
		s32 m_volume = 0;
		state_t m_state = state_t::ATTACK;
		u8 m_reverb = 0;
		s32 m_attack_rate = 0;
		s32 m_decay1_rate = 0;
		s32 m_decay2_rate = 0;
		s32 m_release_rate = 0;
		s32 m_decay_level = 0;
	};

	struct lfo_t
	{
		u16 m_phase = 0;
		u32 m_phase_step = 0;
		s32 *m_table = nullptr;
		s32 *m_scale = nullptr;
	};

	struct slot_t
	{
		u8 m_regs[11] = {};
		bool m_playing = false;
		sample_t m_sample;
		u32 m_offset = 0;
		u8 m_octave = 0;
		u16 m_pitch = 0;
		u32 m_step = 0;
		bool m_reverse = false;
		u32 m_pan = 0;
		u32 m_total_level = 0;
		u32 m_dest_total_level = 0;
		s32 m_total_level_step = 0;
		s32 m_prev_sample = 0;
		envelope_gen_t m_envelope_gen;
		u8 m_lfo_frequency = 0;
		lfo_t m_pitch_lfo;
		u8 m_vibrato = 0;
		lfo_t m_amplitude_lfo;
		u8 m_tremolo = 0;
	};

	static constexpr u32 TL_SHIFT = 12;
	static constexpr u32 EG_SHIFT = 16;
	static constexpr u32 LFO_SHIFT = 8;

	static const double BASE_TIMES[64];
	static const float LFO_FREQ[8];
	static const float PHASE_SCALE_LIMIT[8];
	static const float AMPLITUDE_SCALE_LIMIT[8];

	u8 read_byte(u32 address) const { return m_rom[address & m_rom_mask]; }
	static u32 value_to_fixed(u32 bits, float value);

	void init_sample(sample_t &sample, u32 index);
	void retrigger_sample(slot_t &slot);
	void update_step(slot_t &slot);
	void lfo_init();
	void lfo_compute_step(lfo_t &lfo, u32 lfo_frequency, u32 lfo_scale, s32 amplitude_lfo);
	s32 pitch_lfo_step(lfo_t &lfo);
	s32 amplitude_lfo_step(lfo_t &lfo);
	void envelope_generator_init(const double (&rates)[64], double attack_decay_ratio);
	s32 envelope_generator_update(slot_t &slot);
	void envelope_generator_calc(slot_t &slot);
	u32 get_rate(const u32 *steps, s32 rate, u32 val);

	const u8 *m_rom = nullptr;
	u32 m_rom_mask = 0;
	float m_rate = 0;
	slot_t m_slots[VOICES];

	u32 m_attack_step[0x40];
	u32 m_decay_release_step[0x40];
	u32 m_freq_step_table[0x400];
	s32 m_left_pan_table[0x800];
	s32 m_right_pan_table[0x800];
	s32 m_linear_to_exp_volume[0x400];
	s32 m_total_level_steps[2];
	s32 m_pitch_table[256];
	s32 m_pitch_scale_tables[8][256];
	s32 m_amplitude_table[256];
	s32 m_amplitude_scale_tables[8][256];
};

// GEW7: W65C02 core, internal RAM, timers, ROM banks, ports A-F, PCM
class gew7_device
{
public:
	// rom: whole mask ROM (power-of-two size, at least 32 KB), kept by the caller
	gew7_device(const u8 *rom, u32 rom_size, u32 clock);
	virtual ~gew7_device() {}

	void reset();
	void run(int cycles);
	u64 total_cycles() const { return m_base - m_icount; }

	gew7_pcm &pcm() { return m_pcm; }
	const gew7_pcm &pcm() const { return m_pcm; }
	u16 pc() const { return m_PC; }
	// pins tied to +5V / ground, read even when configured as output
	void port_force_bits(int num, u8 bits, u8 mask) { m_port_force_bits[num] = bits; m_port_force_mask[num] = mask; }

protected:
	// port n (0 = A ... 5 = F): input pins / output (data, ddr) like devcb
	virtual u8 port_input(int port) { (void)port; return 0xff; }
	virtual void port_output(int port, u8 data, u8 ddr) { (void)port; (void)data; (void)ddr; }

private:
	enum { STATE_RESET = 0xff00 };
	enum { IRQ_LINE = 0, NMI_LINE = 1 };
	enum {
		F_N = 0x80, F_V = 0x40, F_E = 0x20, F_B = 0x10,
		F_D = 0x08, F_I = 0x04, F_Z = 0x02, F_C = 0x01
	};

	// memory map (gew7_device::internal_map)
	u8 read(u16 adr)
	{
		if (adr >= 0x4000)
			return adr >= 0xc000 ? m_rom[adr - 0xc000] : m_bank[(adr >> 14) - 1][adr & 0x3fff];
		return read_internal(adr);
	}
	u8 read_sync(u16 adr) { return read(adr); }
	u8 read_arg(u16 adr) { return read(adr); }
	void write(u16 adr, u8 val);
	u8 read_internal(u16 adr);

	u8 read_pc() { return read_arg(m_PC); }
	u8 read_pc_noirq() { return read_arg(m_PC); }
	u8 read_arg_noirq(u16 adr) { return read_arg(adr); }

	void prefetch_start() { m_NPC = m_PC; }
	void prefetch_end();
	void prefetch_end_noirq() { m_PC++; }
	void set_nz(u8 v);
	void standard_irq_callback(int, u16) {}

	static bool page_changing(u16 base, int delta) { return ((base + delta) ^ base) & 0xff00; }
	static u16 set_l(u16 base, u8 val) { return (base & 0xff00) | val; }
	static u16 set_h(u16 base, u8 val) { return (base & 0x00ff) | (val << 8); }
	void dec_SP() { m_SP = set_l(m_SP, m_SP - 1); }
	void inc_SP() { m_SP = set_l(m_SP, m_SP + 1); }

	void do_adc_d(u8 val);
	void do_adc_nd(u8 val);
	void do_adc(u8 val);
	void do_sbc_nd(u8 val);
	void do_sbc_cd(u8 val);
	void do_sbc_c(u8 val);
	void do_cmp(u8 val1, u8 val2);
	void do_bit(u8 val);
	u8 do_asl(u8 v);
	u8 do_lsr(u8 v);
	u8 do_ror(u8 v);
	u8 do_rol(u8 v);

	void do_exec_full();
#define W65C02_DECLARE
#include "synth/homekeys/w65c02ops.hxx"
#undef W65C02_DECLARE

	// peripherals
	void internal_update(u64 current_time);
	u64 timer_update(int num, u64 current_time);
	void set_irq(bool state) { m_irq_state = state; }

	// W65C02 registers
	u16 m_PPC = 0, m_NPC = 0, m_PC = 0, m_SP = 0x0100, m_TMP = 0;
	u8 m_TMP2 = 0, m_A = 0, m_X = 0x80, m_Y = 0, m_P = 0x36, m_IR = 0;
	int m_inst_state_base = 0;
	int m_inst_state = STATE_RESET;
	int m_icount = 0;
	u64 m_base = 0;       // total_cycles() = m_base - m_icount
	u64 m_next_event = 0; // next timer event (0 = none)
	bool m_irq_state = false, m_nmi_pending = false, m_irq_taken = false, m_inhibit_interrupts = false;

	const u8 *m_rom;
	u32 m_rom_size;
	const u8 *m_bank[2];
	u8 m_bank_mask;
	u8 m_ram[0x100];  // 0x0060-0x00ff (mirror 0x0160-0x01ff)
	u8 m_ram2[0x10];  // 0x0230-0x023f
	u8 m_timer_stat = 0, m_timer_en = 0;
	u16 m_timer_count[2] = {0, 0};
	u64 m_timer_base[2] = {0, 0};
	u8 m_port_data[6];
	u8 m_port_ddr[6];
	u8 m_port_force_bits[6] = {0, 0, 0, 0, 0, 0};
	u8 m_port_force_mask[6] = {0, 0, 0, 0, 0, 0};
	gew7_pcm m_pcm;
};

}

#endif
