// license:BSD-3-Clause
// copyright-holders:Olivier Galibert, Devin Acker, Miguel Angel Horna
/***************************************************************************

    gew7emu.cpp

    ACRSynth: Yamaha GEW7 (W65C02 + PCM) ported from MAME commit
    148ff819fe7d, see include/synth/homekeys/gew7emu.h. Changes against
    MAME are marked "ACRSynth:".

***************************************************************************/

#include "synth/homekeys/gew7emu.h"

#include <math.h>
#include <string.h>

namespace GEW7Emu
{

#undef BIT
template <typename T> static inline int BIT(T x, int n) { return (x >> n) & 1; }

/***************************************************************************
    W65C02 core (m6502.cpp, w65c02.cpp)
***************************************************************************/

gew7_device::gew7_device(const u8 *rom, u32 rom_size, u32 clock)
	: m_rom(rom), m_rom_size(rom_size)
{
	// ACRSynth: gew7_device::device_start() - banks of 16 KB pages
	// (map_non_power_of_two simplified to a power-of-two ROM)
	m_bank_mask = static_cast<u8>((rom_size >> 14) - 1);
	m_bank[0] = m_bank[1] = rom;
	memset(m_ram, 0, sizeof(m_ram));
	memset(m_ram2, 0, sizeof(m_ram2));
	memset(m_port_data, 0, sizeof(m_port_data));
	memset(m_port_ddr, 0, sizeof(m_port_ddr));
	m_pcm.start(clock, rom, rom_size - 1);
}

void gew7_device::reset()
{
	// m6502_device::device_reset()
	m_inst_state = STATE_RESET;
	m_inst_state_base = 0;
	m_nmi_pending = false;
	m_irq_taken = false;
	m_inhibit_interrupts = false;

	// gew7_device::device_reset()
	internal_update(total_cycles());
	m_timer_stat = m_timer_en = 0;
	m_timer_count[0] = m_timer_count[1] = 0;
	internal_update(total_cycles());

	m_pcm.reset();
}

// ACRSynth: m6502_mcu_device_base::execute_run() with "full" instructions only:
// an instruction always completes, m_icount may end negative (the debt is
// taken from the next run). Execution stops at the next timer event so that
// the IRQ is raised at the right instruction.
void gew7_device::run(int cycles)
{
	const u64 target = m_base + cycles;
	while (total_cycles() < target)
	{
		const u64 now = total_cycles();
		u64 stop = target;
		if (m_next_event && m_next_event > now && m_next_event < stop)
			stop = m_next_event;
		m_icount = static_cast<int>(stop - now);
		m_base = stop;
		while (m_icount > 0)
		{
			if (m_inst_state < 0xff00)
			{
				m_PPC = m_NPC;
				m_inst_state = m_IR | m_inst_state_base;
			}
			do_exec_full();
		}
		internal_update(total_cycles());
	}
}

void gew7_device::prefetch_end()
{
	// w65c02_device::prefetch_end()
	if ((m_nmi_pending || (m_irq_state && !(m_P & F_I))) && !m_inhibit_interrupts)
	{
		m_irq_taken = true;
		m_IR = 0x00;
	}
	else
		m_PC++;
}

void gew7_device::set_nz(u8 v)
{
	m_P &= ~(F_Z | F_N);
	if (v & 0x80)
		m_P |= F_N;
	if (!v)
		m_P |= F_Z;
}

void gew7_device::do_adc_d(u8 val)
{
	u8 c = m_P & F_C ? 1 : 0;
	m_P &= ~(F_N | F_V | F_Z | F_C);
	u8 al = (m_A & 15) + (val & 15) + c;
	if (al > 9)
		al += 6;
	u8 ah = (m_A >> 4) + (val >> 4) + (al > 15);
	if (!u8(m_A + val + c))
		m_P |= F_Z;
	else if (ah & 8)
		m_P |= F_N;
	if (~(m_A ^ val) & (m_A ^ (ah << 4)) & 0x80)
		m_P |= F_V;
	if (ah > 9)
		ah += 6;
	if (ah > 15)
		m_P |= F_C;
	m_A = (ah << 4) | (al & 15);
}

void gew7_device::do_adc_nd(u8 val)
{
	u16 sum;
	sum = m_A + val + (m_P & F_C ? 1 : 0);
	m_P &= ~(F_N | F_V | F_Z | F_C);
	if (!u8(sum))
		m_P |= F_Z;
	else if (int8_t(sum) < 0)
		m_P |= F_N;
	if (~(m_A ^ val) & (m_A ^ sum) & 0x80)
		m_P |= F_V;
	if (sum & 0xff00)
		m_P |= F_C;
	m_A = sum;
}

void gew7_device::do_adc(u8 val)
{
	if (m_P & F_D)
		do_adc_d(val);
	else
		do_adc_nd(val);
}

void gew7_device::do_cmp(u8 val1, u8 val2)
{
	m_P &= ~(F_N | F_Z | F_C);
	u16 r = val1 - val2;
	if (!r)
		m_P |= F_Z;
	else if (int8_t(r) < 0)
		m_P |= F_N;
	if (!(r & 0xff00))
		m_P |= F_C;
}

void gew7_device::do_sbc_nd(u8 val)
{
	u16 diff = m_A - val - (m_P & F_C ? 0 : 1);
	m_P &= ~(F_N | F_V | F_Z | F_C);
	if (!u8(diff))
		m_P |= F_Z;
	else if (int8_t(diff) < 0)
		m_P |= F_N;
	if ((m_A ^ val) & (m_A ^ diff) & 0x80)
		m_P |= F_V;
	if (!(diff & 0xff00))
		m_P |= F_C;
	m_A = diff;
}

void gew7_device::do_sbc_cd(u8 val)
{
	// SBC allows interdigit carry from decimal adjustment on 65C02
	u8 c = m_P & F_C ? 0 : 1;
	m_P &= ~(F_N | F_V | F_Z | F_C);
	u16 diff = m_A - val - c;
	u8 al = (m_A & 15) - (val & 15) - c;
	u8 ah = (m_A >> 4) - (val >> 4) - (int8_t(al) < 0);
	// N and Z flags will be set in the next cycle
	if ((m_A ^ val) & (m_A ^ diff) & 0x80)
		m_P |= F_V;
	if (!(diff & 0xff00))
		m_P |= F_C;
	m_A = (ah << 4) | (al & 15);
	if (int8_t(al) < 0)
		m_A -= 6;
	if (int8_t(ah) < 0)
		m_A -= 0x60;
}

void gew7_device::do_sbc_c(u8 val)
{
	if (m_P & F_D)
		do_sbc_cd(val);
	else
		do_sbc_nd(val);
}

void gew7_device::do_bit(u8 val)
{
	m_P &= ~(F_N | F_Z | F_V);
	u8 r = m_A & val;
	if (!r)
		m_P |= F_Z;
	if (val & 0x80)
		m_P |= F_N;
	if (val & 0x40)
		m_P |= F_V;
}

u8 gew7_device::do_asl(u8 v)
{
	m_P &= ~(F_N | F_Z | F_C);
	u8 r = v << 1;
	if (!r)
		m_P |= F_Z;
	else if (int8_t(r) < 0)
		m_P |= F_N;
	if (v & 0x80)
		m_P |= F_C;
	return r;
}

u8 gew7_device::do_lsr(u8 v)
{
	m_P &= ~(F_N | F_Z | F_C);
	if (v & 1)
		m_P |= F_C;
	v >>= 1;
	if (!v)
		m_P |= F_Z;
	return v;
}

u8 gew7_device::do_ror(u8 v)
{
	bool c = m_P & F_C;
	m_P &= ~(F_N | F_Z | F_C);
	if (v & 1)
		m_P |= F_C;
	v >>= 1;
	if (c)
		v |= 0x80;
	if (!v)
		m_P |= F_Z;
	else if (int8_t(v) < 0)
		m_P |= F_N;
	return v;
}

u8 gew7_device::do_rol(u8 v)
{
	bool c = m_P & F_C;
	m_P &= ~(F_N | F_Z | F_C);
	if (v & 0x80)
		m_P |= F_C;
	v <<= 1;
	if (c)
		v |= 0x01;
	if (!v)
		m_P |= F_Z;
	else if (int8_t(v) < 0)
		m_P |= F_N;
	return v;
}

#include "synth/homekeys/w65c02ops.hxx"

/***************************************************************************
    GEW7 peripherals (gew7.cpp)
***************************************************************************/

u8 gew7_device::read_internal(u16 adr)
{
	if (adr < 0x0060)
		return m_pcm.read(adr);
	if (adr < 0x0100 || (adr >= 0x0160 && adr < 0x0200))
		return m_ram[adr & 0xff];
	if (adr >= 0x0200 && adr < 0x0230)
		return m_pcm.read_hi(adr - 0x0200);
	if (adr >= 0x0230 && adr < 0x0240)
		return m_ram2[adr & 0x0f];

	switch (adr)
	{
	case 0x0400: // timer_stat_r
		internal_update(total_cycles());
		return m_timer_stat;
	case 0x0402: case 0x0403: case 0x0404: case 0x0405: // timer_count_r
	{
		const unsigned offset = adr - 0x0402;
		const unsigned timer = offset >> 1;
		internal_update(total_cycles());
		if (!BIT(offset, 0))
			return m_timer_count[timer];
		else
			return m_timer_count[timer] >> 8;
	}
	case 0x040a: case 0x040b: case 0x040c: case 0x040d: case 0x040e: case 0x040f: // port_r
	{
		const unsigned offset = adr - 0x040a;
		const u8 out_data = m_port_data[offset] & m_port_ddr[offset];
		const u8 in_data = port_input(offset) & ~m_port_ddr[offset];
		return ((out_data | in_data) & ~m_port_force_mask[offset]) | m_port_force_bits[offset];
	}
	case 0x0410: case 0x0411: case 0x0412: case 0x0413: case 0x0414: case 0x0415: // port_ddr_r
		return m_port_ddr[adr - 0x0410];
	default:
		return 0; // unmapped
	}
}

void gew7_device::write(u16 adr, u8 val)
{
	if (adr < 0x0060)
	{
		m_pcm.write(adr, val);
		return;
	}
	if (adr < 0x0100 || (adr >= 0x0160 && adr < 0x0200))
	{
		m_ram[adr & 0xff] = val;
		return;
	}
	if (adr >= 0x0200 && adr < 0x0230)
	{
		m_pcm.write_hi(adr - 0x0200, val);
		return;
	}
	if (adr >= 0x0230 && adr < 0x0240)
	{
		m_ram2[adr & 0x0f] = val;
		return;
	}

	switch (adr)
	{
	case 0x0400: // timer_stat_w
		internal_update(total_cycles());
		m_timer_stat &= ~val;
		if (!(m_timer_stat & 3))
			set_irq(false);
		internal_update(total_cycles());
		break;
	case 0x0401: // timer_en_w
		internal_update(total_cycles());
		m_timer_en = val;
		internal_update(total_cycles());
		break;
	case 0x0402: case 0x0403: case 0x0404: case 0x0405: // timer_count_w
	{
		const unsigned offset = adr - 0x0402;
		const unsigned timer = offset >> 1;
		internal_update(total_cycles());
		if (!BIT(offset, 0))
			m_timer_count[timer] = (m_timer_count[timer] & 0xff00) | val;
		else
			m_timer_count[timer] = (m_timer_count[timer] & 0x00ff) | (val << 8);
		internal_update(total_cycles());
		break;
	}
	case 0x0408: case 0x0409: // bank_w
		m_bank[adr - 0x0408] = m_rom + (static_cast<u32>(val & m_bank_mask) << 14);
		break;
	case 0x040a: case 0x040b: case 0x040c: case 0x040d: case 0x040e: case 0x040f: // port_w
	{
		const unsigned offset = adr - 0x040a;
		m_port_data[offset] = val;
		port_output(offset, m_port_data[offset], m_port_ddr[offset]);
		break;
	}
	case 0x0410: case 0x0411: case 0x0412: case 0x0413: case 0x0414: case 0x0415: // port_ddr_w
	{
		const unsigned offset = adr - 0x0410;
		m_port_ddr[offset] = val;
		port_output(offset, m_port_data[offset], m_port_ddr[offset]);
		break;
	}
	default:
		break;
	}
}

void gew7_device::internal_update(u64 current_time)
{
	// add_event() + recompute_bcount(): ACRSynth: the next event shortens the
	// current run slice instead of m_bcount
	u64 event_time = 0;
	for (int num = 0; num < 2; num++)
	{
		const u64 new_event = timer_update(num, current_time);
		if (new_event && (!event_time || event_time > new_event))
			event_time = new_event;
	}
	m_next_event = event_time;
	if (event_time && event_time > current_time && event_time < m_base)
	{
		const u64 cut = m_base - event_time;
		m_icount -= static_cast<int>(cut);
		m_base = event_time;
	}
}

u64 gew7_device::timer_update(int num, u64 current_time)
{
	static constexpr unsigned tick_rate = 48;

	const u64 ticks = current_time / tick_rate;
	const u64 elapsed = ticks - m_timer_base[num];
	m_timer_base[num] = ticks;

	if (!BIT(m_timer_en, num))
		return 0; // timer disabled

	if (elapsed > m_timer_count[num])
	{
		m_timer_stat |= (1 << num);
		set_irq(true);
	}

	m_timer_count[num] -= elapsed;

	return (m_timer_base[num] + m_timer_count[num] + 1) * tick_rate;
}

/***************************************************************************
    GEW PCM (gew.cpp) with the GEW7 specifics (gew7.cpp)
***************************************************************************/

// Times are based on a 44100Hz timebase. It's adjusted to the actual sampling rate on startup
const double gew7_pcm::BASE_TIMES[64] = {
	0,          0,          0,          0,
	6222.95,    4978.37,    4148.66,    3556.01,
	3111.47,    2489.21,    2074.33,    1778.00,
	1555.74,    1244.63,    1037.19,    889.02,
	777.87,     622.31,     518.59,     444.54,
	388.93,     311.16,     259.32,     222.27,
	194.47,     155.60,     129.66,     111.16,
	97.23,      77.82,      64.85,      55.60,
	48.62,      38.91,      32.43,      27.80,
	24.31,      19.46,      16.24,      13.92,
	12.15,      9.75,       8.12,       6.98,
	6.08,       4.90,       4.08,       3.49,
	3.04,       2.49,       2.13,       1.90,
	1.72,       1.41,       1.18,       1.04,
	0.91,       0.73,       0.59,       0.50,
	0.45,       0.45,       0.45,       0.45
};

const float gew7_pcm::LFO_FREQ[8] = { 0.168f, 2.019f, 3.196f, 4.206f, 5.215f, 5.888f, 6.224f, 7.066f };
const float gew7_pcm::PHASE_SCALE_LIMIT[8] = { 0.0f, 3.378f, 5.065f, 6.750f, 10.114f, 20.170f, 40.180f, 79.307f };
const float gew7_pcm::AMPLITUDE_SCALE_LIMIT[8] = { 0.0f, 0.4f, 0.8f, 1.5f, 3.0f, 6.0f, 12.0f, 24.0f };

u32 gew7_pcm::value_to_fixed(u32 bits, float value)
{
	const float float_shift = float(1 << bits);
	return u32(float_shift * value);
}

void gew7_pcm::start(u32 clock, const u8 *rom, u32 rom_mask)
{
	m_rom = rom;
	m_rom_mask = rom_mask;
	m_rate = (float)clock / CLOCK_DIVIDER;

	// Volume + pan table
	for (s32 level = 0; level < 0x80; ++level)
	{
		const float vol_db = (float)level * (-24.0f) / 64.0f;
		const float total_level = powf(10.0f, vol_db / 20.0f) / 4.0f;

		for (s32 pan = 0; pan < 0x10; ++pan)
		{
			float pan_left, pan_right;
			if (pan == 0x8)
			{
				pan_left = 0.0;
				pan_right = 0.0;
			}
			else if (pan == 0x0)
			{
				pan_left = 1.0;
				pan_right = 1.0;
			}
			else if (pan & 0x8)
			{
				pan_left = 1.0;

				const s32 inverted_pan = 0x10 - pan;
				const float pan_vol_db = (float)inverted_pan * (-12.0f) / 4.0f;

				pan_right = powf(10.0f, pan_vol_db / 20.0f);

				if ((inverted_pan & 0x7) == 7)
					pan_right = 0.0;
			}
			else
			{
				pan_right = 1.0;

				const float pan_vol_db = (float)pan * (-12.0f) / 4.0f;

				pan_left = powf(10.0f, pan_vol_db / 20.0f);

				if ((pan & 0x7) == 7)
					pan_left = 0.0;
			}

			// gew7_pcm_device: stereo channels are reversed compared to GEW8
			m_right_pan_table[(pan << 7) | level] = value_to_fixed(TL_SHIFT, pan_left * total_level);
			m_left_pan_table[(pan << 7) | level] = value_to_fixed(TL_SHIFT, pan_right * total_level);
		}
	}

	// Pitch steps
	for (s32 i = 0; i < 0x400; ++i)
	{
		const float fcent = m_rate * (1024.0f + (float)i) / 1024.0f;
		m_freq_step_table[i] = value_to_fixed(TL_SHIFT, fcent);
	}

	// Envelope steps
	memset(m_attack_step, 0, sizeof(m_attack_step));
	memset(m_decay_release_step, 0, sizeof(m_decay_release_step));
	envelope_generator_init(BASE_TIMES, 14.32833);

	// Total level interpolation steps
	m_total_level_steps[0] = -(float)(0x80 << TL_SHIFT) / (78.2f * 44100.0f / 1000.0f); // lower
	m_total_level_steps[1] = (float)(0x80 << TL_SHIFT) / (78.2f * 2 * 44100.0f / 1000.0f); // raise

	// build the linear->exponential ramps
	for (s32 i = 0; i < 0x400; ++i)
	{
		const float db = -(96.0f - (96.0f * (float)i / (float)0x400));
		const float exp_volume = powf(10.0f, db / 20.0f);
		m_linear_to_exp_volume[i] = value_to_fixed(TL_SHIFT, exp_volume);
	}

	lfo_init();

	// gew7_pcm_device::device_start(): fudge the default envelope step values
	// to make them more like how they sound on this chip
	static const unsigned steps[] = { 0x99, 0xaa, 0xcc, 0x100 };
	for (s32 i = 4; i < 0x40; ++i)
	{
		m_attack_step[i] = steps[i % 4] << (i / 4);
		m_decay_release_step[i] = m_attack_step[i] >> 5;
	}
	m_attack_step[0x3f] = 0x400 << EG_SHIFT;

	for (slot_t &slot : m_slots)
		slot = slot_t();
}

void gew7_pcm::reset()
{
	for (slot_t &slot : m_slots)
		slot.m_playing = false;
}

unsigned gew7_pcm::active_voices() const
{
	unsigned count = 0;
	for (const slot_t &slot : m_slots)
		count += slot.m_playing ? 1 : 0;
	return count;
}

void gew7_pcm::retrigger_sample(slot_t &slot)
{
	slot.m_offset = 0;
	slot.m_prev_sample = 0;
	slot.m_total_level = slot.m_dest_total_level << TL_SHIFT;

	envelope_generator_calc(slot);
	slot.m_envelope_gen.m_state = state_t::ATTACK;
	slot.m_envelope_gen.m_volume = (0x3ff - 0x2a0) << EG_SHIFT;
}

void gew7_pcm::update_step(slot_t &slot)
{
	const u8 oct = (slot.m_octave - 1) & 0xf;
	u32 pitch = m_freq_step_table[slot.m_pitch];
	if (oct & 0x8)
		pitch >>= (16 - oct);
	else
		pitch <<= oct;
	slot.m_step = pitch / m_rate;
}

void gew7_pcm::envelope_generator_init(const double (&rates)[64], double attack_decay_ratio)
{
	for (s32 i = 4; i < 0x40; ++i)
	{
		// Times are based on 44100Hz clock, adjust to real chip clock
		m_attack_step[i] = (float)(0x400 << EG_SHIFT) / (float)(rates[i] * 44100.0 / 1000.0);
		m_decay_release_step[i] = (float)(0x400 << EG_SHIFT) / (float)(rates[i] * attack_decay_ratio * 44100.0 / 1000.0);
	}
	m_attack_step[0] = m_attack_step[1] = m_attack_step[2] = m_attack_step[3] = 0;
	m_attack_step[0x3f] = 0x400 << EG_SHIFT;
	m_decay_release_step[0] = m_decay_release_step[1] = m_decay_release_step[2] = m_decay_release_step[3] = 0;
}

s32 gew7_pcm::envelope_generator_update(slot_t &slot)
{
	switch (slot.m_envelope_gen.m_state)
	{
	case state_t::ATTACK:
		slot.m_envelope_gen.m_volume += (int64_t((0x817 << (EG_SHIFT - 1)) - slot.m_envelope_gen.m_volume) * slot.m_envelope_gen.m_attack_rate) >> 24;
		if (slot.m_envelope_gen.m_volume >= (0x3ff << EG_SHIFT))
		{
			slot.m_envelope_gen.m_state = state_t::DECAY1;
			if (slot.m_envelope_gen.m_decay1_rate >= (0x400 << EG_SHIFT)) //Skip DECAY1, go directly to DECAY2
				slot.m_envelope_gen.m_state = state_t::DECAY2;
			slot.m_envelope_gen.m_volume = 0x3ff << EG_SHIFT;
		}
		break;
	case state_t::DECAY1:
		slot.m_envelope_gen.m_volume -= slot.m_envelope_gen.m_decay1_rate;
		if (slot.m_envelope_gen.m_volume <= 0)
			slot.m_envelope_gen.m_volume = 0;
		if (slot.m_envelope_gen.m_volume >> (EG_SHIFT + 6) <= slot.m_envelope_gen.m_decay_level)
			slot.m_envelope_gen.m_state = state_t::DECAY2;
		break;
	case state_t::DECAY2:
		slot.m_envelope_gen.m_volume -= slot.m_envelope_gen.m_decay2_rate;
		if (slot.m_envelope_gen.m_volume <= 0)
			slot.m_envelope_gen.m_volume = 0;
		break;
	case state_t::RELEASE:
		slot.m_envelope_gen.m_volume -= slot.m_envelope_gen.m_release_rate;
		if (slot.m_envelope_gen.m_volume <= 0)
		{
			slot.m_envelope_gen.m_volume = 0;
			slot.m_playing = false;
		}
		break;
	default:
		return 1 << TL_SHIFT;
	}

	// TODO: this is currently only implemented for GEW7, it's probably not accurate
	if (slot.m_envelope_gen.m_reverb && slot.m_envelope_gen.m_state != state_t::ATTACK
		&& (slot.m_envelope_gen.m_volume >> EG_SHIFT) <= 0x300)
	{
		slot.m_envelope_gen.m_decay1_rate  = m_decay_release_step[17];
		slot.m_envelope_gen.m_decay2_rate  = m_decay_release_step[17];
		slot.m_envelope_gen.m_release_rate = m_decay_release_step[17];
	}

	return m_linear_to_exp_volume[slot.m_envelope_gen.m_volume >> EG_SHIFT];
}

u32 gew7_pcm::get_rate(const u32 *steps, s32 rate, u32 val)
{
	if (val == 0)
		return steps[0];
	if (val == 0xf)
		return steps[0x3f];

	// ACRSynth: std::clamp is C++17
	s32 r = 4 * (s32)val + rate;
	r = r < 0 ? 0 : r > 0x3f ? 0x3f : r;
	return steps[r];
}

void gew7_pcm::envelope_generator_calc(slot_t &slot)
{
	s32 octave = slot.m_octave;
	if (octave & 8)
		octave = octave - 16;

	s32 rate;
	if (slot.m_sample.m_key_rate_scale != 0xf)
		rate = (octave + slot.m_sample.m_key_rate_scale) * 2 + BIT(slot.m_pitch, 9);
	else
		rate = 0;

	slot.m_envelope_gen.m_attack_rate = get_rate(m_attack_step, rate, slot.m_sample.m_attack_reg);
	slot.m_envelope_gen.m_decay1_rate = get_rate(m_decay_release_step, rate, slot.m_sample.m_decay1_reg);
	slot.m_envelope_gen.m_decay2_rate = get_rate(m_decay_release_step, rate, slot.m_sample.m_decay2_reg);
	slot.m_envelope_gen.m_release_rate = get_rate(m_decay_release_step, rate, slot.m_sample.m_release_reg);
	slot.m_envelope_gen.m_decay_level = 0xf - slot.m_sample.m_decay_level;
	slot.m_envelope_gen.m_reverb = false;
}

void gew7_pcm::lfo_init()
{
	for (s32 i = 0; i < 256; ++i)
	{
		if (i < 64)
			m_pitch_table[i] = i * 2 + 128;
		else if (i < 128)
			m_pitch_table[i] = 383 - i * 2;
		else if (i < 192)
			m_pitch_table[i] = 384 - i * 2;
		else
			m_pitch_table[i] = i * 2 - 383;

		if (i < 128)
			m_amplitude_table[i] = 255 - (i * 2);
		else
			m_amplitude_table[i] = (i * 2) - 256;
	}

	for (s32 table = 0; table < 8; ++table)
	{
		float limit = PHASE_SCALE_LIMIT[table];
		for (s32 i = -128; i < 128; ++i)
		{
			const float value = (limit * (float)i) / 128.0f;
			const float converted = powf(2.0f, value / 1200.0f);
			m_pitch_scale_tables[table][i + 128] = value_to_fixed(LFO_SHIFT, converted);
		}

		limit = -AMPLITUDE_SCALE_LIMIT[table];
		for (s32 i = 0; i < 256; ++i)
		{
			const float value = (limit * (float)i) / 256.0f;
			const float converted = powf(10.0f, value / 20.0f);
			m_amplitude_scale_tables[table][i] = value_to_fixed(LFO_SHIFT, converted);
		}
	}
}

s32 gew7_pcm::pitch_lfo_step(lfo_t &lfo)
{
	lfo.m_phase += lfo.m_phase_step;
	s32 p = lfo.m_table[(lfo.m_phase >> LFO_SHIFT) & 0xff];
	p = lfo.m_scale[p];
	return p << (TL_SHIFT - LFO_SHIFT);
}

s32 gew7_pcm::amplitude_lfo_step(lfo_t &lfo)
{
	lfo.m_phase += lfo.m_phase_step;
	s32 p = lfo.m_table[(lfo.m_phase >> LFO_SHIFT) & 0xff];
	p = lfo.m_scale[p];
	return p << (TL_SHIFT - LFO_SHIFT);
}

void gew7_pcm::lfo_compute_step(lfo_t &lfo, u32 lfo_frequency, u32 lfo_scale, s32 amplitude_lfo)
{
	float step = (float)LFO_FREQ[lfo_frequency] * 256.0f / (float)m_rate;
	lfo.m_phase_step = u32(float(1 << LFO_SHIFT) * step);
	if (amplitude_lfo)
	{
		lfo.m_table = m_amplitude_table;
		lfo.m_scale = m_amplitude_scale_tables[lfo_scale];
	}
	else
	{
		lfo.m_table = m_pitch_table;
		lfo.m_scale = m_pitch_scale_tables[lfo_scale];
	}
}

void gew7_pcm::init_sample(sample_t &sample, u32 index)
{
	u32 address = 0x4000 | index * 12;

	// format & address parts are mostly the same as GEW8
	sample.m_start = (read_byte(address) << 16) | (read_byte(address + 1) << 8) | read_byte(address + 2);
	sample.m_format = (sample.m_start >> 20) & 0xfe;
	sample.m_start &= 0x1fffff;
	sample.m_loop = (read_byte(address + 3) << 8) | read_byte(address + 4);
	sample.m_end = 0x4000 - ((read_byte(address + 5) << 8) | read_byte(address + 6));

	// TODO: bytes 7 & 8 control LFO, reverse playback, etc (verify the details)
	// the LFO bits are laid out a little differently than they are for GEW8
	sample.m_lfo_vibrato_reg = read_byte(address + 7);
	sample.m_lfo_amplitude_reg = read_byte(address + 8);

	// ADSR bits are arranged differently compared to GEW8
	sample.m_attack_reg = read_byte(address + 9) >> 4;
	sample.m_decay1_reg = read_byte(address + 9) & 0xf;
	sample.m_decay2_reg = read_byte(address + 10) >> 4;
	sample.m_release_reg = read_byte(address + 10) & 0xf;
	sample.m_key_rate_scale = read_byte(address + 11) >> 4;
	sample.m_decay_level = read_byte(address + 11) & 0xf;
}

// ACRSynth: no m_stream->update(): the machine generates one sample after
// every CLOCK_DIVIDER CPU cycles, so register accesses are already in order
u8 gew7_pcm::read(u32 offset)
{
	if (offset >= 0x60) return 0;

	slot_t &slot = m_slots[offset >> 3];
	const u8 reg = offset & 7;

	switch (reg)
	{
	case 3:
		// at least some GEW7-based keyboards seem to expect the key-on flag to go off by itself
		// for certain "one-shot" sounds (i.e. the beeps when changing volume/tempo)
		if (!slot.m_playing)
			return slot.m_regs[reg] & 0x7f;
		break;

	case 6:
		// uppermost bits of current envelope level (inverted)
		if (!slot.m_playing)
			return 0xff;

		return ~slot.m_envelope_gen.m_volume >> (EG_SHIFT + 2);

	case 7:
		// next 2 lower bits of envelope level (inverted) + 2 bits of envelope state
		if (!slot.m_playing)
			return 0xf0;

		return ((~slot.m_envelope_gen.m_volume >> EG_SHIFT) << 6)
			| ((u8)slot.m_envelope_gen.m_state << 4);
	}

	return slot.m_regs[reg];
}

void gew7_pcm::write(u32 offset, u8 data)
{
	if (offset >= 0x60) return;

	const u8 voice = offset >> 3;
	const u8 reg = offset & 7;
	slot_t &slot = m_slots[voice];
	slot.m_regs[reg] = data;

	switch (reg)
	{
	case 0: // sample
		init_sample(slot.m_sample, slot.m_regs[0] | ((slot.m_regs[1] & 1) << 8));

		slot.m_lfo_frequency = slot.m_sample.m_lfo_amplitude_reg & 7;
		write_hi((voice << 2) | 3, slot.m_sample.m_lfo_vibrato_reg);

		// retrigger if key is on
		if (slot.m_playing)
			retrigger_sample(slot);
		break;

	case 1: // pitch
	case 2:
		slot.m_octave = slot.m_regs[2] >> 4;
		slot.m_pitch = ((slot.m_regs[2] & 0xf) << 6) | (slot.m_regs[1] >> 2);
		update_step(slot);
		// adjust pitch step for oversampling
		slot.m_step >>= 1;
		break;

	case 3: // key on + reverb + panpot
		if (data & 0x80)
		{
			slot.m_playing = true;
			retrigger_sample(slot);
		}
		else if (slot.m_playing)
		{
			slot.m_envelope_gen.m_state = state_t::RELEASE;
		}

		slot.m_envelope_gen.m_reverb = BIT(data, 4);
		slot.m_pan = data & 0xf;
		break;

	case 4: // TL
		slot.m_dest_total_level = data & 0x7f;
		slot.m_total_level = slot.m_dest_total_level << TL_SHIFT;
		break;
	}
}

u8 gew7_pcm::read_hi(u32 offset)
{
	if (offset >= 0x30) return 0;

	slot_t &slot = m_slots[offset >> 2];
	switch (offset & 3)
	{
	case 0: // TODO: unverified, just a guess based on reg 1
		return (slot.m_sample.m_attack_reg << 4) | slot.m_sample.m_decay1_reg;

	case 1: // TODO: unverified, but gets ORed with 0x0f when killing a voice before waiting for envelope to end
		return (slot.m_sample.m_decay2_reg << 4) | slot.m_sample.m_release_reg;

	case 3:
		return (slot.m_tremolo << 3) | slot.m_vibrato;
	}

	return 0;
}

void gew7_pcm::write_hi(u32 offset, u8 data)
{
	if (offset >= 0x30) return;

	slot_t &slot = m_slots[offset >> 2];
	switch (offset & 3)
	{
	case 0:
		slot.m_sample.m_attack_reg = data >> 4;
		slot.m_sample.m_decay1_reg = data & 0xf;
		envelope_generator_calc(slot);
		break;

	case 1:
		slot.m_sample.m_decay2_reg = data >> 4;
		slot.m_sample.m_release_reg = data & 0xf;
		envelope_generator_calc(slot);
		break;

	case 2: // TODO: ??? (probably related to unknown bits of sample table)
		break;

	case 3:
		slot.m_vibrato = data & 7;
		slot.m_tremolo = (data >> 3) & 7;
		slot.m_reverse = data >> 7;
		lfo_compute_step(slot.m_pitch_lfo, slot.m_lfo_frequency, slot.m_vibrato, 0);
		lfo_compute_step(slot.m_amplitude_lfo, slot.m_lfo_frequency, slot.m_tremolo, 1);
		break;
	}
}

// gew_pcm_device::sound_stream_update() for one sample (no effect send on GEW7)
void gew7_pcm::generate(s32 &left, s32 &right)
{
	s32 smpl = 0;
	s32 smpr = 0;
	for (slot_t &slot : m_slots)
	{
		if (!slot.m_playing)
			continue;

		u32 vol = (slot.m_total_level >> TL_SHIFT) | (slot.m_pan << 7);
		u32 spos = slot.m_offset >> TL_SHIFT;
		u32 step = slot.m_step;
		s32 csample = 0;
		s32 fpart = slot.m_offset & ((1 << TL_SHIFT) - 1);

		if (slot.m_reverse)
			spos = slot.m_sample.m_end - spos - 1;

		if (slot.m_sample.m_format & 4)  // 12-bit linear
		{
			u32 adr = slot.m_sample.m_start + (spos >> 1) * 3;
			if (!(spos & 1))
			{ // ab.c ..
				s16 w0 = read_byte(adr) << 8 | ((read_byte(adr + 1) & 0xf) << 4);
				csample = w0;
			}
			else
			{ // ..C. AB
				s16 w0 = (read_byte(adr + 2) << 8) | (read_byte(adr + 1) & 0xf0);
				csample = w0;
			}
		}
		else
		{
			csample = (int16_t)(read_byte(slot.m_sample.m_start + spos) << 8);
		}

		s32 sample = (csample * fpart + slot.m_prev_sample * ((1 << TL_SHIFT) - fpart)) >> TL_SHIFT;

		if (slot.m_vibrato) // Vibrato enabled
		{
			step = step * pitch_lfo_step(slot.m_pitch_lfo);
			step >>= TL_SHIFT;
		}

		slot.m_offset += step;

		if (spos ^ (slot.m_offset >> TL_SHIFT))
			slot.m_prev_sample = csample;

		if (slot.m_offset >= (slot.m_sample.m_end << TL_SHIFT))
		{
			slot.m_offset -= (slot.m_sample.m_end - slot.m_sample.m_loop) << TL_SHIFT;
			// DD-9 expects the looped silence at the end of some samples to be the same whether reversed or not
			slot.m_reverse = false;
		}

		if ((slot.m_total_level >> TL_SHIFT) != slot.m_dest_total_level)
			slot.m_total_level += slot.m_total_level_step;

		if (slot.m_tremolo) // Tremolo enabled
		{
			sample = sample * amplitude_lfo_step(slot.m_amplitude_lfo);
			sample >>= TL_SHIFT;
		}

		sample = (sample * envelope_generator_update(slot)) >> 10;

		smpl += (m_left_pan_table[vol] * sample) >> TL_SHIFT;
		smpr += (m_right_pan_table[vol] * sample) >> TL_SHIFT;
	}

	left = smpl < -32768 ? -32768 : smpl > 32767 ? 32767 : smpl;
	right = smpr < -32768 ? -32768 : smpr > 32767 ? 32767 : smpr;
}

}
