// license:BSD-3-Clause
// copyright-holders: Devin Acker

/***************************************************************************
    NEC/Casio uPD933 "Phase Distortion" synthesis chip

    ACRSynth: standalone port of MAME src/devices/sound/upd933.h (mamedev/mame
    commit 148ff819fe7d) without the MAME device framework: no sound stream,
    timer or save states, the host calls generate() once per chip sample
    (clock / 112, 40 kHz on the CZ-101). The IRQ line is replaced by
    env_done(), which the host polls instead of reading the IRQ data byte.
    Register writes take the register number and the 16-bit value directly
    (the chip receives them as three bytes on its 8-bit bus). Written for
    C++14 (the Circle build), no std::numbers.
***************************************************************************/

#ifndef ACRSYNTH_UPD933_H
#define ACRSYNTH_UPD933_H

#include <stdint.h>

class upd933_device
{
public:
	typedef uint8_t u8;
	typedef uint16_t u16;
	typedef uint32_t u32;
	typedef uint64_t u64;
	typedef int16_t s16;
	typedef int32_t s32;

	// ACRSynth: envelope selectors for env_done() / env_current()
	enum { ENV_DCA = 0, ENV_DCW = 1, ENV_DCO = 2 };

	upd933_device();

	void reset();

	// ACRSynth: register write (reg = 00..ff, value = 16-bit data word)
	void write(u8 reg, u16 value);

	// ACRSynth: one output sample (sum of all 8 voices, about +/-32760)
	s32 generate();

	// ACRSynth: replaces the IRQ: true once when the envelope has reached its
	// target and the step was written without the sustain flag (clears the flag)
	bool env_done(int env, int vnum);
	// ACRSynth: current envelope value (to compute the direction bit of the next step)
	u32 env_current(int env, int vnum) const;

	static constexpr unsigned CLOCKS_PER_SAMPLE = 112;

private:
	static constexpr unsigned NOTE_SHIFT = 9;
	static constexpr unsigned PITCH_SHIFT = 20;
	static constexpr unsigned PITCH_FINE_SHIFT = 12;
	static constexpr unsigned VOLUME_SHIFT = 12;

	static constexpr unsigned ENV_DCA_SHIFT = 16;
	static constexpr unsigned ENV_DCW_SHIFT = 16;
	static constexpr unsigned ENV_DCO_SHIFT = 11;

	struct env_t
	{
		u8 m_direction = 0, m_sustain = 1, m_irq = 0;
		u32 m_rate = 0, m_target = 0, m_current = 0;

		void update();
	};

	struct voice_t
	{
		u8 m_wave[2] = {0, 0};
		u8 m_window = 0, m_ring_mod = 0, m_pitch_mod = 0, m_mute_other = 0;

		u16 m_pitch = 0;
		u32 m_position = 0, m_pitch_step = 0;
		u16 m_dcw_limit = 0;
		s16 m_pm_level = 0;
	};

	s16 update(int vnum);

	u32 env_rate(u8 data) const;
	void update_pitch_step(int vnum);

	// ACRSynth: replaces machine().rand() (noise modulation)
	u32 rand();

	u16 m_cosine[0x800];
	u32 m_pitch[0x80];
	u16 m_pitch_fine[0x200];
	u16 m_volume[0x200];

	u16 m_sound_regs[256];

	u32 m_sample_count;
	s16 m_last_sample;
	u32 m_rand;

	voice_t m_voice[8];
	env_t m_dca[8], m_dco[8], m_dcw[8];
};

#endif // ACRSYNTH_UPD933_H
