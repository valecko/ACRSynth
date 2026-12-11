// license:BSD-3-Clause
// copyright-holders:Devin Acker

/***************************************************************************
    NEC/Casio uPD933 "Phase Distortion" synthesis chip

    ACRSynth: standalone port of MAME src/devices/sound/upd933.cpp (mamedev/mame
    commit 148ff819fe7d, see include/synth/cz101/upd933.h). The synthesis code
    (update(), env_t::update(), update_pitch_step(), the register decoding in
    write() and the tables) is unchanged; removed: device/stream/timer/save
    state glue, the IRQ line and IRQ timer (see env_done()), logerror().
***************************************************************************/

#include "synth/cz101/upd933.h"

#include <algorithm>
#include <climits>
#include <cmath>

namespace
{
	// ACRSynth: MAME's BIT() helpers
	inline unsigned BIT(unsigned x, unsigned n) { return (x >> n) & 1; }
	inline unsigned BIT(unsigned x, unsigned n, unsigned w) { return (x >> n) & ((1U << w) - 1); }

	// ACRSynth: std::numbers::pi is C++20
	constexpr double PI = 3.14159265358979323846;
}

upd933_device::upd933_device()
	: m_sample_count(0), m_last_sample(0), m_rand(0x12345678)
{
	for (int i = 0; i < 0x800; i++)
		m_cosine[i] = 0xfff * (1 - cos(2.0 * PI * i / 0x7ff)) / 2;

	for (int i = 0; i < 0x80; i++)
	{
		// A4 is note 62, 442 Hz
		const double freq = 442.0 * pow(2, (i - 62) / 12.0);
		m_pitch[i] = (1 << PITCH_SHIFT) * (freq * 0x800 / 40000);
	}

	for (int i = 0; i < 0x200; i++)
		m_pitch_fine[i] = (1 << PITCH_FINE_SHIFT) * (pow(2, (double)i / (12.0 * 0x200)) - 1);

	// logarithmic volume curve, also scales 12-bit waveform to 13-bit range
	// (also allows pitch modulation to cover the same spectrum with no extra scaling)
	for (int i = 1; i < 0x200; i++)
		m_volume[i] = pow(2 << VOLUME_SHIFT, (double)i / 0x1ff);
	m_volume[0] = 0;

	reset();
}

/**************************************************************************/
void upd933_device::reset()
{
	std::fill(m_sound_regs, m_sound_regs + 256, 0);

	std::fill(m_voice, m_voice + 8, voice_t());
	std::fill(m_dca, m_dca + 8, env_t());
	std::fill(m_dco, m_dco + 8, env_t());
	std::fill(m_dcw, m_dcw + 8, env_t());

	m_sample_count = 0;
	m_last_sample = 0;
}

/**************************************************************************/
bool upd933_device::env_done(int env, int vnum)
{
	env_t &e = env == ENV_DCA ? m_dca[vnum] : env == ENV_DCW ? m_dcw[vnum] : m_dco[vnum];
	if (!e.m_irq)
		return false;
	e.m_irq = false;
	return true;
}

/**************************************************************************/
upd933_device::u32 upd933_device::env_current(int env, int vnum) const
{
	const env_t &e = env == ENV_DCA ? m_dca[vnum] : env == ENV_DCW ? m_dcw[vnum] : m_dco[vnum];
	return e.m_current;
}

/**************************************************************************/
upd933_device::u32 upd933_device::rand()
{
	// ACRSynth: simple LCG instead of machine().rand()
	m_rand = m_rand * 1103515245U + 12345U;
	return m_rand >> 8;
}

/**************************************************************************/
void upd933_device::write(u8 reg, u16 value)
{
	m_sound_regs[reg] = value;

	// the low 3 bits of the register number determine which voice is controlled by per-voice registers...
	const int vnum = reg & 7;
	voice_t &voice = m_voice[vnum];
	// ...except for registers 68-6f, which control waveform for voice 'n', but modulation for voice 'n-2'
	// (even though those two voices don't actually modulate each other...)
	voice_t &mod_voice = m_voice[(vnum + 6) & 7];

	switch (reg >> 3)
	{
	case 0x0: // 00-07: DCA step (volume envelope)
		/*
		msb      lsb
		n-------          - direction (0 = up, 1 = down)
		-nnnnnnn          - rate
		         n------- - sustain flag
		         -nnnnnnn - level
		*/
	{
		env_t &dca = m_dca[vnum];
		dca.m_direction = BIT(value, 15);
		dca.m_rate      = env_rate(BIT(value, 8, 7));
		dca.m_sustain   = BIT(value, 7);
		dca.m_target    = BIT(value, 0, 7) << (ENV_DCA_SHIFT + 2);
		dca.m_irq = false;
	}
		break;

	case 0x2: // 10-17: DCO step (pitch envelope)
		/*
		msb      lsb
		n-------          - direction (0 = up, 1 = down)
		-nnnnnnn          - rate
		         n------- - sustain flag
		         -n------ - level units (1 = 2-semitone intervals, 0 = 6.25-cent intervals)
		         --nnnnnn - level
		*/
	{
		env_t &dco = m_dco[vnum];
		dco.m_direction = BIT(value, 15);
		dco.m_rate      = env_rate(BIT(value, 8, 7));
		dco.m_sustain   = BIT(value, 7);
		dco.m_target    = BIT(value, 0, 6) << (ENV_DCO_SHIFT + 5);
		if (BIT(value, 6))
			dco.m_target <<= 5;
		dco.m_irq = false;
	}
		break;

	case 0x4: // 20-27: DCW step (waveform envelope)
		// same bits as DCA step
	{
		env_t &dcw = m_dcw[vnum];
		dcw.m_direction = BIT(value, 15);
		dcw.m_rate      = env_rate(BIT(value, 8, 7));
		dcw.m_sustain   = BIT(value, 7);
		dcw.m_target    = BIT(value, 0, 7) << (ENV_DCW_SHIFT + 3);
		dcw.m_irq = false;
	}
		break;

	case 0xc: // 60-67: pitch (in semitones, as 7.9 fixed point)
		voice.m_pitch = value;
		update_pitch_step(vnum);
		break;

	case 0xd: // 68-6f: waveform
		/*
		msb      lsb
		nnn-----          - first waveform
		---nnn--          - second waveform
		------n-          - enable second
		-------n nn------ - window function
		         --n----- - ring modulation enable
		         ---n---- - pitch modulation enable
		         ----n--- - pitch modulation source (0 = other voice, 1 = noise)
		         -----n-- - output (0 = normal, 1 = mute previous voice)
		*/
		voice.m_wave[0]         = BIT(value, 13, 3);
		if (BIT(value, 9))
			voice.m_wave[1]     = BIT(value, 10, 3);
		else
			voice.m_wave[1]     = voice.m_wave[0];
		voice.m_window          = BIT(value, 6, 3);
		if (!BIT(vnum, 0))
		{
			// see earlier comment - these bits actually control a different voice
			mod_voice.m_ring_mod    = BIT(value, 5);
			mod_voice.m_pitch_mod   = BIT(value, 3, 2);
			mod_voice.m_mute_other  = BIT(value, 2);
		}
		break;

	case 0x13: // 98-9f: phase counter
		/*
		cz101 sets these to zero when starting a note to reset the oscillator.
		cz1 writes 0x0000, 0x0080, 0x0100, or 0x0180 for up to four voices of a tone instead
		*/
		voice.m_position = value << (PITCH_SHIFT - 4);
		break;

	case 0x17: // b8-bb: pitch modulator (probably - cz1 sets to zero when disabling noise)
		if (vnum < 4)
			m_voice[vnum << 1].m_pm_level = (s16)value;
		break;

	default:
		break;
	}
}

/**************************************************************************/
upd933_device::u32 upd933_device::env_rate(u8 data) const
{
	return (8 | (data & 7)) << (data >> 3);
}

/**************************************************************************/
upd933_device::s32 upd933_device::generate()
{
	s32 sample = 0;

	/*
	Voices need to be processed in a certain order for modulation to work correctly,
	i.e. to match each odd-numbered voice ("line 1") with the corresponding even-numbered one ("line 2").
	*/
	static const int voice_map[] = {5, 0, 7, 2, 1, 4, 3, 6};
	for (int j : voice_map)
		sample += update(j);

	m_sample_count++;
	return sample;
}

/**************************************************************************/
upd933_device::s16 upd933_device::update(int vnum)
{
	voice_t &voice = m_voice[vnum];
	s16 sample = 0;

	const u16 pos = BIT(voice.m_position, PITCH_SHIFT, 11);
	const u8 wave = BIT(voice.m_position, PITCH_SHIFT + 11);

	const u16 dcw = std::min(u16(m_dcw[vnum].m_current >> ENV_DCW_SHIFT), voice.m_dcw_limit);
	const u16 pivot = 0x400 - dcw;
	u16 phase = 0;
	u16 window = 0;

	//
	// apply transfer function
	//
	switch (voice.m_wave[wave] & 7)
	{
	case 0: // sawtooth - rises from [0, pivot) and falls from [pivot, 800)
		if (pos < pivot)
			phase = pos * 0x400 / pivot;
		else
			phase = 0x400 + (pos - pivot) * 0x400 / (0x800 - pivot);
		break;

	case 1: // square - rises from [0, pivot), stays high from [pivot, 400), then inverts
		if ((pos & 0x3ff) < pivot)
			phase = (pos & 0x3ff) * 0x400 / pivot;
		else
			phase = 0x3ff;

		phase |= (pos & 0x400);
		break;

	case 2: // pulse - rises & falls from [0, pivot*2), then stays low
		if (pos < pivot * 2)
			phase = pos * 0x800 / (pivot * 2);
		else
			phase = 0x7ff;
		break;

	case 3: // silent (undocumented)
		break;

	case 4: // double sine - rises & falls from [0, pivot), then again from [pivot, 800)
		if (pos < pivot)
			phase = pos * 0x800 / pivot;
		else
			phase = (pos - pivot) * 0x800 / (0x800 - pivot);
		break;

	case 5: // saw pulse - rises from [0, 400), falls from [400, 400+pivot), then stays low
		if (pos < 0x400)
			phase = pos;
		else if (pos < (pivot + 0x400))
			phase = 0x400 + (pos & 0x3ff) * 0x400 / pivot;
		else
			phase = 0x7ff;
		break;

	case 6: // resonance
		// this is a special case that just multiplies the frequency by the DCW level...
		phase = pos + ((pos * dcw) >> 6);
		// ...and hardsyncs to the fundamental frequency
		phase &= 0x7ff;
		break;

	case 7: // double pulse (undocumented) - same as regular pulse but double frequency
		if ((pos & 0x3ff) < pivot)
			phase = (pos & 0x3ff) * 0x400 / pivot;
		else
			phase = 0x7ff;
		break;
	}

	//
	// apply window function
	//
	switch (voice.m_window & 7)
	{
	case 0: // none
		break;

	case 1: // sawtooth - falls from [0, 800)
		window = pos;
		break;

	case 2: // triangle - rises from [0, 400), falls from [400, 800)
		window = (pos & 0x3ff) * 2;
		if (pos < 0x400)
			window ^= 0x7fe;
		break;

	case 3: // trapezoid - falls from [400, 800)
		if (pos >= 0x400)
			window = (pos & 0x3ff) * 2;
		break;

	case 4: // pulse (undocumented) - falls from [0, 400)
		if (pos < 0x400)
			window = pos * 2;
		else
			window = 0x7ff;
		break;

	default: // double saw (undocumented) - rises from [0, 400) and [400, 800)
		window = (0x3ff ^ (pos & 0x3ff)) * 2;
		break;
	}

	sample = m_cosine[phase];
	if (window)
		sample = ((s32)sample * (0x800 - window)) / 0x800;

	// center sample around zero, apply volume and ring mod
	const u16 volume = m_dca[vnum].m_current >> ENV_DCA_SHIFT;
	sample = ((s32)sample * m_volume[volume]) >> VOLUME_SHIFT;
	sample -= m_volume[volume] / 2;

	if (voice.m_ring_mod)
		sample = ((s32)sample * m_last_sample) / 0x1000;

	// 'mute' actually negates the other voice in a modulating pair
	if (voice.m_mute_other)
		sample -= m_last_sample;

	//
	// update envelopes and pitch modulation, recalculate DCO pitch step if needed
	//
	const u32 old_dco = m_dco[vnum].m_current;
	const s16 old_pm = voice.m_pm_level;

	m_dca[vnum].update();
	m_dcw[vnum].update();
	m_dco[vnum].update();

	// pitch/noise modulation latches a new pitch multiplier every 8 samples
	if (!(m_sample_count & 7))
	{
		switch (voice.m_pitch_mod & 3)
		{
		default:
			voice.m_pm_level = 0;
			break;

		case 2:
			// pitch modulated by other voice (normally unused, up to about +/- 7.5 semitones)
			voice.m_pm_level = m_last_sample;
			break;

		case 3:
			// pitch modulated by noise (0 or 32 semitones above base pitch)
			voice.m_pm_level = rand() & (32 << NOTE_SHIFT);
			break;
		}
	}

	if ((old_dco ^ m_dco[vnum].m_current) >> ENV_DCO_SHIFT
		|| old_pm != voice.m_pm_level)
		update_pitch_step(vnum);

	voice.m_position += voice.m_pitch_step;

	m_last_sample = sample;
	return sample;
}

/**************************************************************************/
void upd933_device::env_t::update()
{
	if (m_current != m_target)
	{
		if (!m_direction) // increasing
		{
			if (m_current > m_target
				|| m_target - m_current <= m_rate)
				m_current = m_target;
			else
				m_current += m_rate;
		}
		else // decreasing
		{
			if (m_current < m_target
				|| m_current - m_target <= m_rate)
				m_current = m_target;
			else
				m_current -= m_rate;
		}
	}

	if (!m_sustain && (m_current == m_target))
		m_irq = m_sustain = true; // set sustain too to make sure this only causes an interrupt once
}

/**************************************************************************/
void upd933_device::update_pitch_step(int vnum)
{
	voice_t &voice = m_voice[vnum];
	const s32 pitch = s32(voice.m_pitch + (m_dco[vnum].m_current >> ENV_DCO_SHIFT)) + voice.m_pm_level;
	u32 step = 0;

	if (pitch > 0 && pitch < (1 << 16))
	{
		const u8 note = pitch >> NOTE_SHIFT;
		const u16 fine = pitch & ((1 << NOTE_SHIFT) - 1);
		step = m_pitch[note];
		if (fine)
			step += (step >> PITCH_FINE_SHIFT) * m_pitch_fine[fine];
	}

	voice.m_pitch_step = step;

	/*
	The effective DCW envelope value is limited for higher pitch values.
	This allows e.g. narrow pulse waves to remain correctly audible
	and also prevents aliasing noise for extremely high pitch values.
	*/
	voice.m_dcw_limit = 0x400 - std::min(0x400U, (step >> (PITCH_SHIFT - 2)));
}
