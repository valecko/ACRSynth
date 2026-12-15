// license:BSD-3-Clause
// copyright-holders:Aaron Giles
//
// esq_es5505.cpp
//
// ACRSynth: Ensoniq ES5505 (OTIS), the ES5505 part of MAME src/devices/sound/es5506.cpp
// (commit 148ff819), without the device framework. Sound stream, save states,
// logging and the ES5506 were removed; the chip is clocked one sample at a time
// by generate_sample(). Sample ROMs are plain word arrays (bank 0/1).
//

#include "synth/ensoniq/esqemu.h"

#include <string.h>

namespace EnsoniqEmu
{

static constexpr uint32_t FINE_FILTER_BIT = 16;
static constexpr uint32_t FILTER_BIT      = 12;
static constexpr uint32_t FILTER_SHIFT    = FINE_FILTER_BIT - FILTER_BIT;

namespace {

enum : uint16_t {
	CONTROL_IRQ         = 0x0080,
	CONTROL_DIR         = 0x0040,
	CONTROL_IRQE        = 0x0020,
	CONTROL_BLE         = 0x0010,
	CONTROL_LPE         = 0x0008,
	CONTROL_STOP1       = 0x0002,
	CONTROL_STOP0       = 0x0001,

	CONTROL_LOOPMASK    = (CONTROL_BLE | CONTROL_LPE),
	CONTROL_STOPMASK    = (CONTROL_STOP1 | CONTROL_STOP0)
};

inline bool ACCESSING_BITS_0_7(uint16_t mem_mask) { return (mem_mask & 0x00ff) != 0; }
inline bool ACCESSING_BITS_8_15(uint16_t mem_mask) { return (mem_mask & 0xff00) != 0; }

}

es5505_device::es5505_device()
	: m_master_clock(0)
	, m_address_acc_shift(0)
	, m_address_acc_mask(0)
	, m_volume_acc_shift(0)
	, m_current_page(0)
	, m_active_voices(0x1f)
	, m_mode(0)
	, m_irqv(0x80)
	, m_read_port(nullptr)
	, m_read_port_param(nullptr)
	, m_irq_cb(nullptr)
	, m_irq_param(nullptr)
{
	memset(m_volume_lookup, 0, sizeof(m_volume_lookup));
	m_region[0] = m_region[1] = nullptr;
	m_region_words[0] = m_region_words[1] = 0;
}

void es5505_device::start(uint32_t clock, const uint16_t* region0, uint32_t words0, const uint16_t* region1, uint32_t words1)
{
	m_master_clock = clock;
	m_irqv = 0x80;
	m_current_page = 0;
	m_active_voices = 0x1f;
	m_mode = 0;

	// ACRSynth: 20 bit word address space per bank, like install_rom() in device_start()
	const uint32_t maxwords = 1u << ADDRESS_INTEGER_BIT_ES5505;
	m_region[0] = region0;
	m_region_words[0] = region0 ? (words0 < maxwords ? words0 : maxwords) : 0;
	m_region[1] = region1;
	m_region_words[1] = region1 ? (words1 < maxwords ? words1 : maxwords) : 0;

	for (int j = 0; j < 32; j++)
		m_voice[j] = es550x_voice();

	// compute the tables
	compute_tables(VOLUME_BIT_ES5505, 4, 4); // 4 bit exponent, 4 bit mantissa

	// 20 bit integer and 9 bit fraction
	get_accum_mask(ADDRESS_INTEGER_BIT_ES5505, ADDRESS_FRAC_BIT_ES5505);
}

void es5505_device::update_internal_irq_state()
{
	m_irqv = 0x80;
	if (m_irq_cb)
		m_irq_cb(m_irq_param, 0); // IRQB set low
}

void es5505_device::compute_tables(uint32_t total_volume_bit, uint32_t exponent_bit, uint32_t mantissa_bit)
{
	// ACRSynth: no u-law table, the ES5505 has no compressed samples
	const uint32_t volume_bit = (exponent_bit + mantissa_bit);
	const uint32_t volume_len = 1 << volume_bit;

	const uint32_t exponent_shift = 1 << exponent_bit;
	const uint32_t exponent_mask = exponent_shift - 1;

	const uint32_t mantissa_len = (1 << mantissa_bit);
	const uint32_t mantissa_mask = (mantissa_len - 1);
	const uint32_t mantissa_shift = exponent_shift - mantissa_bit - 1;

	for (uint32_t i = 0; i < volume_len && i < 256; i++)
	{
		const uint32_t exponent = (i >> mantissa_bit) & exponent_mask;
		const uint32_t mantissa = (i & mantissa_mask) | mantissa_len;

		m_volume_lookup[i] = (mantissa << mantissa_shift) >> (exponent_shift - exponent);
	}
	m_volume_acc_shift = (16 + exponent_mask) - VOLUME_ACC_BIT;

	// init the voices
	for (int j = 0; j < 32; j++)
	{
		m_voice[j].index = j;
		m_voice[j].control = CONTROL_STOPMASK;
		m_voice[j].lvol = (1 << (total_volume_bit - 1));
		m_voice[j].rvol = (1 << (total_volume_bit - 1));
	}
}

void es5505_device::get_accum_mask(uint32_t address_integer, uint32_t address_frac)
{
	m_address_acc_shift = ADDRESS_FRAC_BIT - address_frac;
	const uint64_t val = ((((1ull << address_integer) - 1) << address_frac) | ((1ull << address_frac) - 1));
	m_address_acc_mask = m_address_acc_shift >= 0 ? val << m_address_acc_shift : val >> -m_address_acc_shift;
	if (m_address_acc_shift > 0)
		m_address_acc_mask |= ((1ull << m_address_acc_shift) - 1);
}

inline int32_t es5505_device::interpolate(int32_t sample1, int32_t sample2, uint64_t accum) const
{
	const uint32_t shifted = 1 << ADDRESS_FRAC_BIT;
	const uint32_t mask = shifted - 1;
	accum &= mask & m_address_acc_mask;
	return (sample1 * (int32_t)(shifted - accum) +
			sample2 * (int32_t)(accum)) >> ADDRESS_FRAC_BIT;
}

// apply lowpass/highpass result
static inline int32_t apply_lowpass(int32_t out, int32_t cutoff, int32_t in)
{
	return ((int32_t)(cutoff >> FILTER_SHIFT) * (out - in) / (1 << FILTER_BIT)) + in;
}

static inline int32_t apply_highpass(int32_t out, int32_t cutoff, int32_t in, int32_t prev)
{
	return out - prev + ((int32_t)(cutoff >> FILTER_SHIFT) * in) / (1 << (FILTER_BIT + 1)) + in / 2;
}

// update poles from outputs
static inline void update_pole(int32_t &pole, int32_t sample)
{
	pole = sample;
}

static inline void update_2_pole(int32_t &prev, int32_t &pole, int32_t sample)
{
	prev = pole;
	pole = sample;
}

inline void es5505_device::apply_filters(es550x_voice *voice, int32_t &sample)
{
	// pole 1 is always low-pass using K1
	sample = apply_lowpass(sample, voice->k1, voice->o1n1);
	update_pole(voice->o1n1, sample);

	// pole 2 is always low-pass using K1
	sample = apply_lowpass(sample, voice->k1, voice->o2n1);
	update_2_pole(voice->o2n2, voice->o2n1, sample);

	// remaining poles depend on the current filter setting
	switch (get_lp(voice->control))
	{
		case 0:
			// pole 3 is high-pass using K2
			sample = apply_highpass(sample, voice->k2, voice->o3n1, voice->o2n2);
			update_2_pole(voice->o3n2, voice->o3n1, sample);

			// pole 4 is high-pass using K2
			sample = apply_highpass(sample, voice->k2, voice->o4n1, voice->o3n2);
			update_pole(voice->o4n1, sample);
			break;

		case LP3:
			// pole 3 is low-pass using K1
			sample = apply_lowpass(sample, voice->k1, voice->o3n1);
			update_2_pole(voice->o3n2, voice->o3n1, sample);

			// pole 4 is high-pass using K2
			sample = apply_highpass(sample, voice->k2, voice->o4n1, voice->o3n2);
			update_pole(voice->o4n1, sample);
			break;

		case LP4:
			// pole 3 is low-pass using K2
			sample = apply_lowpass(sample, voice->k2, voice->o3n1);
			update_2_pole(voice->o3n2, voice->o3n1, sample);

			// pole 4 is low-pass using K2
			sample = apply_lowpass(sample, voice->k2, voice->o4n1);
			update_pole(voice->o4n1, sample);
			break;

		case LP3 | LP4:
			// pole 3 is low-pass using K1
			sample = apply_lowpass(sample, voice->k1, voice->o3n1);
			update_2_pole(voice->o3n2, voice->o3n1, sample);

			// pole 4 is low-pass using K2
			sample = apply_lowpass(sample, voice->k2, voice->o4n1);
			update_pole(voice->o4n1, sample);
			break;
	}
}

inline void es5505_device::check_for_end_forward(es550x_voice *voice, uint64_t &accum)
{
	// are we past the end?
	if (accum > voice->end)
	{
		// generate interrupt if required
		if (voice->control & CONTROL_IRQE)
			voice->control |= CONTROL_IRQ;

		// handle the different types of looping
		switch (voice->control & CONTROL_LOOPMASK)
		{
			// non-looping
			case 0:
			case CONTROL_BLE:
				voice->control |= CONTROL_STOP0;
				break;

			// uni-directional looping
			case CONTROL_LPE:
				accum = (voice->start + (accum - voice->end)) & m_address_acc_mask;
				break;

			// bi-directional looping
			case CONTROL_LPE | CONTROL_BLE:
				accum = (voice->end - (accum - voice->end)) & m_address_acc_mask;
				voice->control ^= CONTROL_DIR;
				break;
		}
	}
}

inline void es5505_device::check_for_end_reverse(es550x_voice *voice, uint64_t &accum)
{
	// are we past the end?
	if (accum < voice->start)
	{
		// generate interrupt if required
		if (voice->control & CONTROL_IRQE)
			voice->control |= CONTROL_IRQ;

		// handle the different types of looping
		switch (voice->control & CONTROL_LOOPMASK)
		{
			// non-looping
			case 0:
			case CONTROL_BLE:
				voice->control |= CONTROL_STOP0;
				break;

			// uni-directional looping
			case CONTROL_LPE:
				accum = (voice->end - (voice->start - accum)) & m_address_acc_mask;
				break;

			// bi-directional looping
			case CONTROL_LPE | CONTROL_BLE:
				accum = (voice->start + (voice->start - accum)) & m_address_acc_mask;
				voice->control ^= CONTROL_DIR;
				break;
		}
	}
}

// ACRSynth: ES5505 has no envelopes (update_envelopes() only cleared ecount) and
// filter_shift() is 0, so both are left out here.
void es5505_device::generate_pcm(es550x_voice *voice, int32_t *dest)
{
	const uint32_t freqcount = voice->freqcount;
	uint64_t accum = voice->accum & m_address_acc_mask;

	// outer loop, in case we switch directions
	if (!(voice->control & CONTROL_STOPMASK))
	{
		// two cases: first case is forward direction
		if (!(voice->control & CONTROL_DIR))
		{
			// fetch two samples
			int32_t val1 = (int16_t)read_sample(voice, get_integer_addr(accum));
			int32_t val2 = (int16_t)read_sample(voice, get_integer_addr(accum, 1));

			// interpolate
			val1 = interpolate(val1, val2, accum);
			accum = (accum + freqcount) & m_address_acc_mask;

			// apply filters
			apply_filters(voice, val1);

			// apply volumes and add
			dest[0] += get_sample(val1, voice->lvol);
			dest[1] += get_sample(val1, voice->rvol);

			// check for loop end
			check_for_end_forward(voice, accum);
		}

		// two cases: second case is backward direction
		else
		{
			// fetch two samples
			int32_t val1 = (int16_t)read_sample(voice, get_integer_addr(accum));
			int32_t val2 = (int16_t)read_sample(voice, get_integer_addr(accum, 1));

			// interpolate
			val1 = interpolate(val1, val2, accum);
			accum = (accum - freqcount) & m_address_acc_mask;

			// apply filters
			apply_filters(voice, val1);

			// apply volumes and add
			dest[0] += get_sample(val1, voice->lvol);
			dest[1] += get_sample(val1, voice->rvol);

			// check for loop end
			check_for_end_reverse(voice, accum);
		}
	}

	voice->accum = accum;
}

inline void es5505_device::generate_irq(es550x_voice *voice, int v)
{
	// does this voice have it's IRQ bit raised?
	if (voice->control & CONTROL_IRQ)
	{
		// only update voice vector if existing IRQ is acked by host
		if (m_irqv & 0x80)
		{
			// latch voice number into vector, and set high bit low
			m_irqv = v & 0x1f;

			// take down IRQ bit on voice
			voice->control &= ~CONTROL_IRQ;

			// inform host of irq
			if (m_irq_cb)
				m_irq_cb(m_irq_param, 1); // IRQB set high
		}
	}
}

void es5505_device::generate_sample(int32_t *out8)
{
	int32_t cursample[8] = { 0 };
	for (int v = 0; v <= m_active_voices; v++)
	{
		es550x_voice *voice = &m_voice[v];

		// ACRSynth: MAME keeps the "end == start stops the voice" special case
		// disabled for the ES5505 (transwaves of the VFX / SD-1 rely on it), so do we.

		const int channel = get_ca(voice->control); // 4 channels, CA is 0..3
		const int l = channel << 1;

		// generate from the appropriate source
		generate_pcm(voice, &cursample[l]);

		// does this voice have it's IRQ bit raised?
		generate_irq(voice, v);
	}

	// generated samples are 20-bit signed, range is [-2^19 .. 2^19-1]
	for (int c = 0; c < 8; c++)
	{
		int32_t s = cursample[c];
		if (s < -(1 << 19))
			s = -(1 << 19);
		else if (s > (1 << 19) - 1)
			s = (1 << 19) - 1;
		out8[c] = s;
	}
}

unsigned es5505_device::playing_voices() const
{
	unsigned n = 0;
	for (int v = 0; v <= m_active_voices; v++)
		if (!(m_voice[v].control & CONTROL_STOPMASK) && (m_voice[v].lvol | m_voice[v].rvol))
			n++;
	return n;
}

void es5505_device::set_active_voices(uint16_t data)
{
	// ACRSynth: the sample rate follows from sample_rate(); the machine reads it
	m_active_voices = data & 0x1f;
}

void es5505_device::reg_write_low(es550x_voice *voice, unsigned offset, uint16_t data, uint16_t mem_mask)
{
	switch (offset)
	{
		case 0x00:  // CR
			voice->control |= 0xf000; // bit 15-12 always 1
			if (ACCESSING_BITS_0_7(mem_mask))
			{
				voice->control &= ~0x00ff;
				voice->control |= (data & 0x00ff);
			}
			if (ACCESSING_BITS_8_15(mem_mask))
				voice->control = (voice->control & ~0x0f00) | (data & 0x0f00);
			break;

		case 0x01:  // FC
			if (ACCESSING_BITS_0_7(mem_mask))
				voice->freqcount = (voice->freqcount & ~get_address_acc_shifted_val(0x00fe, 1)) | (get_address_acc_shifted_val((data & 0x00fe), 1));
			if (ACCESSING_BITS_8_15(mem_mask))
				voice->freqcount = (voice->freqcount & ~get_address_acc_shifted_val(0xff00, 1)) | (get_address_acc_shifted_val((data & 0xff00), 1));
			break;

		case 0x02:  // STRT (hi)
			if (ACCESSING_BITS_0_7(mem_mask))
				voice->start = (voice->start & ~get_address_acc_shifted_val(0x00ff0000)) | (get_address_acc_shifted_val((data & 0x00ff) << 16));
			if (ACCESSING_BITS_8_15(mem_mask))
				voice->start = (voice->start & ~get_address_acc_shifted_val(0x1f000000)) | (get_address_acc_shifted_val((data & 0x1f00) << 16));
			break;

		case 0x03:  // STRT (lo)
			if (ACCESSING_BITS_0_7(mem_mask))
				voice->start = (voice->start & ~get_address_acc_shifted_val(0x000000e0)) | (get_address_acc_shifted_val(data & 0x00e0));
			if (ACCESSING_BITS_8_15(mem_mask))
				voice->start = (voice->start & ~get_address_acc_shifted_val(0x0000ff00)) | (get_address_acc_shifted_val(data & 0xff00));
			break;

		case 0x04:  // END (hi)
			if (ACCESSING_BITS_0_7(mem_mask))
				voice->end = (voice->end & ~get_address_acc_shifted_val(0x00ff0000)) | (get_address_acc_shifted_val((data & 0x00ff) << 16));
			if (ACCESSING_BITS_8_15(mem_mask))
				voice->end = (voice->end & ~get_address_acc_shifted_val(0x1f000000)) | (get_address_acc_shifted_val((data & 0x1f00) << 16));
			break;

		case 0x05:  // END (lo)
			if (ACCESSING_BITS_0_7(mem_mask))
				voice->end = (voice->end & ~get_address_acc_shifted_val(0x000000e0)) | (get_address_acc_shifted_val(data & 0x00e0));
			if (ACCESSING_BITS_8_15(mem_mask))
				voice->end = (voice->end & ~get_address_acc_shifted_val(0x0000ff00)) | (get_address_acc_shifted_val(data & 0xff00));
			break;

		case 0x06:  // K2
			if (ACCESSING_BITS_0_7(mem_mask))
				voice->k2 = (voice->k2 & ~0x00f0) | (data & 0x00f0);
			if (ACCESSING_BITS_8_15(mem_mask))
				voice->k2 = (voice->k2 & ~0xff00) | (data & 0xff00);
			break;

		case 0x07:  // K1
			if (ACCESSING_BITS_0_7(mem_mask))
				voice->k1 = (voice->k1 & ~0x00f0) | (data & 0x00f0);
			if (ACCESSING_BITS_8_15(mem_mask))
				voice->k1 = (voice->k1 & ~0xff00) | (data & 0xff00);
			break;

		case 0x08:  // LVOL
			if (ACCESSING_BITS_8_15(mem_mask))
				voice->lvol = (voice->lvol & ~0xff) | ((data & 0xff00) >> 8);
			break;

		case 0x09:  // RVOL
			if (ACCESSING_BITS_8_15(mem_mask))
				voice->rvol = (voice->rvol & ~0xff) | ((data & 0xff00) >> 8);
			break;

		case 0x0a:  // ACC (hi)
			if (ACCESSING_BITS_0_7(mem_mask))
				voice->accum = (voice->accum & ~get_address_acc_shifted_val(0x00ff0000)) | (get_address_acc_shifted_val((data & 0x00ff) << 16));
			if (ACCESSING_BITS_8_15(mem_mask))
				voice->accum = (voice->accum & ~get_address_acc_shifted_val(0x1f000000)) | (get_address_acc_shifted_val((data & 0x1f00) << 16));
			break;

		case 0x0b:  // ACC (lo)
			if (ACCESSING_BITS_0_7(mem_mask))
				voice->accum = (voice->accum & ~get_address_acc_shifted_val(0x000000ff)) | (get_address_acc_shifted_val(data & 0x00ff));
			if (ACCESSING_BITS_8_15(mem_mask))
				voice->accum = (voice->accum & ~get_address_acc_shifted_val(0x0000ff00)) | (get_address_acc_shifted_val(data & 0xff00));
			break;

		case 0x0c:  // unused
			break;

		case 0x0d:  // ACT
			if (ACCESSING_BITS_0_7(mem_mask))
				set_active_voices(data);
			break;

		case 0x0e:  // IRQV - read only
			break;

		case 0x0f:  // PAGE
			if (ACCESSING_BITS_0_7(mem_mask))
				m_current_page = data & 0x7f;
			break;
	}
}

void es5505_device::reg_write_high(es550x_voice *voice, unsigned offset, uint16_t data, uint16_t mem_mask)
{
	switch (offset)
	{
		case 0x00:  // CR
			voice->control |= 0xf000; // bit 15-12 always 1
			if (ACCESSING_BITS_0_7(mem_mask))
				voice->control = (voice->control & ~0x00ff) | (data & 0x00ff);
			if (ACCESSING_BITS_8_15(mem_mask))
				voice->control = (voice->control & ~0x0f00) | (data & 0x0f00);
			break;

		case 0x01:  // O4(n-1)
			if (ACCESSING_BITS_0_7(mem_mask))
				voice->o4n1 = (voice->o4n1 & ~0x00ff) | (data & 0x00ff);
			if (ACCESSING_BITS_8_15(mem_mask))
				voice->o4n1 = (int16_t)((voice->o4n1 & ~0xff00) | (data & 0xff00));
			break;

		case 0x02:  // O3(n-1)
			if (ACCESSING_BITS_0_7(mem_mask))
				voice->o3n1 = (voice->o3n1 & ~0x00ff) | (data & 0x00ff);
			if (ACCESSING_BITS_8_15(mem_mask))
				voice->o3n1 = (int16_t)((voice->o3n1 & ~0xff00) | (data & 0xff00));
			break;

		case 0x03:  // O3(n-2)
			if (ACCESSING_BITS_0_7(mem_mask))
				voice->o3n2 = (voice->o3n2 & ~0x00ff) | (data & 0x00ff);
			if (ACCESSING_BITS_8_15(mem_mask))
				voice->o3n2 = (int16_t)((voice->o3n2 & ~0xff00) | (data & 0xff00));
			break;

		case 0x04:  // O2(n-1)
			if (ACCESSING_BITS_0_7(mem_mask))
				voice->o2n1 = (voice->o2n1 & ~0x00ff) | (data & 0x00ff);
			if (ACCESSING_BITS_8_15(mem_mask))
				voice->o2n1 = (int16_t)((voice->o2n1 & ~0xff00) | (data & 0xff00));
			break;

		case 0x05:  // O2(n-2)
			if (ACCESSING_BITS_0_7(mem_mask))
				voice->o2n2 = (voice->o2n2 & ~0x00ff) | (data & 0x00ff);
			if (ACCESSING_BITS_8_15(mem_mask))
				voice->o2n2 = (int16_t)((voice->o2n2 & ~0xff00) | (data & 0xff00));
			break;

		case 0x06:  // O1(n-1)
			if (ACCESSING_BITS_0_7(mem_mask))
				voice->o1n1 = (voice->o1n1 & ~0x00ff) | (data & 0x00ff);
			if (ACCESSING_BITS_8_15(mem_mask))
				voice->o1n1 = (int16_t)((voice->o1n1 & ~0xff00) | (data & 0xff00));
			break;

		case 0x07:
		case 0x08:
		case 0x09:
		case 0x0a:
		case 0x0b:
		case 0x0c:  // unused
			break;

		case 0x0d:  // ACT
			if (ACCESSING_BITS_0_7(mem_mask))
				set_active_voices(data);
			break;

		case 0x0e:  // IRQV - read only
			break;

		case 0x0f:  // PAGE
			if (ACCESSING_BITS_0_7(mem_mask))
				m_current_page = data & 0x7f;
			break;
	}
}

void es5505_device::reg_write_test(es550x_voice *voice, unsigned offset, uint16_t data, uint16_t mem_mask)
{
	(void)voice;
	switch (offset)
	{
		case 0x00:  // CH0L
		case 0x01:  // CH0R
		case 0x02:  // CH1L
		case 0x03:  // CH1R
		case 0x04:  // CH2L
		case 0x05:  // CH2R
		case 0x06:  // CH3L
		case 0x07:  // CH3R
			break;

		case 0x08:  // SERMODE
			m_mode |= 0x7f8; // bit 10-3 always 1
			if (ACCESSING_BITS_8_15(mem_mask))
				m_mode = (m_mode & ~0xf800) | (data & 0xf800); // MSB[4:0] (unknown purpose)
			if (ACCESSING_BITS_0_7(mem_mask))
				m_mode = (m_mode & ~0x0007) | (data & 0x0007); // SONY/BB, TEST, A/D
			break;

		case 0x09:  // PAR
			break;

		case 0x0d:  // ACT
			if (ACCESSING_BITS_0_7(mem_mask))
				set_active_voices(data);
			break;

		case 0x0e:  // IRQV - read only
			break;

		case 0x0f:  // PAGE
			if (ACCESSING_BITS_0_7(mem_mask))
				m_current_page = data & 0x7f;
			break;
	}
}

void es5505_device::write(unsigned offset, uint16_t data, uint16_t mem_mask)
{
	es550x_voice *voice = &m_voice[m_current_page & 0x1f];
	offset &= 0x0f;

	// switch off the page and register
	if (m_current_page < 0x20)
		reg_write_low(voice, offset, data, mem_mask);
	else if (m_current_page < 0x40)
		reg_write_high(voice, offset, data, mem_mask);
	else
		reg_write_test(voice, offset, data, mem_mask);
}

uint16_t es5505_device::reg_read_low(es550x_voice *voice, unsigned offset)
{
	uint16_t result = 0;

	switch (offset)
	{
		case 0x00:  // CR
			result = voice->control | 0xf000;
			break;

		case 0x01:  // FC
			result = get_address_acc_res(voice->freqcount, 1);
			break;

		case 0x02:  // STRT (hi)
			result = get_address_acc_res(voice->start) >> 16;
			break;

		case 0x03:  // STRT (lo)
			result = get_address_acc_res(voice->start);
			break;

		case 0x04:  // END (hi)
			result = get_address_acc_res(voice->end) >> 16;
			break;

		case 0x05:  // END (lo)
			result = get_address_acc_res(voice->end);
			break;

		case 0x06:  // K2
			result = voice->k2;
			break;

		case 0x07:  // K1
			result = voice->k1;
			break;

		case 0x08:  // LVOL
			result = voice->lvol << 8;
			break;

		case 0x09:  // RVOL
			result = voice->rvol << 8;
			break;

		case 0x0a:  // ACC (hi)
			result = get_address_acc_res(voice->accum) >> 16;
			break;

		case 0x0b:  // ACC (lo)
			result = get_address_acc_res(voice->accum);
			break;

		case 0x0c:  // unused
			break;

		case 0x0d:  // ACT
			result = m_active_voices;
			break;

		case 0x0e:  // IRQV
			result = m_irqv;
			update_internal_irq_state();
			break;

		case 0x0f:  // PAGE
			result = m_current_page;
			break;
	}
	return result;
}

uint16_t es5505_device::reg_read_high(es550x_voice *voice, unsigned offset)
{
	uint16_t result = 0;

	switch (offset)
	{
		case 0x00:  // CR
			result = voice->control | 0xf000;
			break;

		case 0x01:  // O4(n-1)
			result = voice->o4n1 & 0xffff;
			break;

		case 0x02:  // O3(n-1)
			result = voice->o3n1 & 0xffff;
			break;

		case 0x03:  // O3(n-2)
			result = voice->o3n2 & 0xffff;
			break;

		case 0x04:  // O2(n-1)
			result = voice->o2n1 & 0xffff;
			break;

		case 0x05:  // O2(n-2)
			result = voice->o2n2 & 0xffff;
			break;

		case 0x06:  // O1(n-1)
			// special case for the Taito F3 games (see MAME): raw sample data on a stopped voice
			if ((voice->control & CONTROL_STOPMASK))
				voice->o1n1 = read_sample(voice, get_integer_addr(voice->accum));
			result = voice->o1n1 & 0xffff;
			break;

		case 0x07:
		case 0x08:
		case 0x09:
		case 0x0a:
		case 0x0b:
		case 0x0c:  // unused
			break;

		case 0x0d:  // ACT
			result = m_active_voices;
			break;

		case 0x0e:  // IRQV
			result = m_irqv;
			update_internal_irq_state();
			break;

		case 0x0f:  // PAGE
			result = m_current_page;
			break;
	}
	return result;
}

uint16_t es5505_device::reg_read_test(es550x_voice *voice, unsigned offset)
{
	(void)voice;
	uint16_t result = 0;

	switch (offset)
	{
		case 0x00:  // CH0L
		case 0x01:  // CH0R
		case 0x02:  // CH1L
		case 0x03:  // CH1R
		case 0x04:  // CH2L
		case 0x05:  // CH2R
		case 0x06:  // CH3L
		case 0x07:  // CH3R
			break;

		case 0x08:  // SERMODE
			result = m_mode | 0x7f8;
			break;

		case 0x09:  // PAR
			if (m_read_port)
				result = m_read_port(m_read_port_param) & 0xffc0; // 10 bit, 15:6
			break;

		// The following are global, and thus accessible form all pages
		case 0x0d:  // ACT
			result = m_active_voices;
			break;

		case 0x0e:  // IRQV
			result = m_irqv;
			update_internal_irq_state();
			break;

		case 0x0f:  // PAGE
			result = m_current_page;
			break;
	}
	return result;
}

uint16_t es5505_device::read(unsigned offset)
{
	es550x_voice *voice = &m_voice[m_current_page & 0x1f];
	offset &= 0x0f;

	// switch off the page and register
	if (m_current_page < 0x20)
		return reg_read_low(voice, offset);
	else if (m_current_page < 0x40)
		return reg_read_high(voice, offset);
	else
		return reg_read_test(voice, offset);
}

} // namespace EnsoniqEmu
