// license:BSD-3-Clause
// copyright-holders:superctr
//
// ACRSynth: Yamaha YMF271 (OPX) FM part, ported from MAME src/devices/sound/ymf271.h
// (commit 148ff819fe7d13dde7a208f65566f4e747b5f3c5) without the MAME device framework.
// ACRSynth: removed device_t / device_sound_interface / device_rom_interface, the
// timers, IRQ, status reads, external memory window, the PCM attribute bank and the
// save-state registration; the external PCM waveform (wave 7) is silent (no wave ROM).
//

#ifndef _ymf271_h
#define _ymf271_h

#include <stdint.h>

class CYmf271
{
public:
	// ACRSynth: output rate = clock / 384 (16.9344 MHz -> 44.1 kHz)
	static constexpr uint32_t DefaultClock = 16934400;
	static constexpr unsigned Outputs = 4; // CH0..CH3 (DO1 = CH0/1, DO2 = CH2/3)

	CYmf271();

	void Reset();
	// MAME ymf271_device::write: offset 0/1 bank S1 address/data, 2/3 S2, 4/5 S3,
	// 6/7 S4, 0xC/0xD utility (sync). ACRSynth: bank 5 (PCM, 8/9) is ignored.
	void Write(unsigned nOffset, uint8_t nData);
	// ACRSynth: one output sample (native rate), CH0..CH3
	void Generate(int32_t* pOut);

private:
	static constexpr int NUM_SLOTS = 48;
	static constexpr int NUM_GROUPS = 12;

public:
	struct opx_alg
	{
		uint8_t mods[4];
		uint8_t car;
		uint8_t fbsrc;
	};

private:
	struct opx_slot
	{
		// function registers (decoded)
		uint8_t kon;
		uint8_t ext_en;
		uint8_t ext_out;
		uint8_t lfo_freq;
		uint8_t ams, pms, lfo_wave;
		uint8_t dt, mul;
		uint8_t tl;
		uint8_t ks, ar;
		uint8_t d1r;
		uint8_t d2r;
		uint8_t d1l, rr;
		uint16_t fnum;
		uint8_t block;
		uint8_t fnum_latch;
		uint8_t accon, fb, wave;
		uint8_t alg;
		uint8_t ch_level[4];

		// runtime state
		int8_t block_s;
		uint8_t keycode;
		uint8_t eg_state;
		int32_t eg_att;
		uint32_t phase;
		int32_t out;
		int32_t acc;
		int32_t fb_hist[2];
		uint32_t lfo_cnt;
		uint8_t lfo_pos;

		// ACRSynth: cached phase increment without LFO PM (rebuilt after MUL / DT /
		// F-number / Block writes)
		uint32_t c_inc;
		uint8_t c_inc_dirty;

		// connection cache (rebuilt when sync/algorithm changes)
		uint8_t c_nmod;
		uint8_t c_mod[3];
		uint8_t c_fbhead;
		int8_t c_fbtarget;
		uint8_t c_carrier;
	};

	struct opx_group
	{
		uint8_t sync;
		uint8_t pfm;
		uint8_t dirty;
	};

	void init_tables();

	bool is_keyon_slot(int bank, int group) const;
	int voice_slots(int bank, int group, int *slots) const;
	static void update_keycode(opx_slot &s);
	void slot_keyon(int slotnum);
	void slot_keyoff(int slotnum);
	void write_slot_reg(int slotnum, int reg, uint8_t data);
	void write_fm(int bank, uint8_t address, uint8_t data);
	void write_util(uint8_t address, uint8_t data);

	void connect(const opx_alg &alg, const int *slots, int n);
	void rebuild_group(int g);
	void eg_tick(opx_slot &s);
	static int eg_rate(int rate2, int rks);
	static uint32_t lfo_period(uint8_t n);
	static void lfo_tick(opx_slot &s);
	static int32_t lfo_pm(const opx_slot &s);
	static int32_t lfo_am(const opx_slot &s);
	static uint32_t phase_inc(const opx_slot &s, int32_t lfo_pm);
	int32_t env_mul(int32_t v, uint32_t env) const;
	int32_t op(uint32_t phase, int wave, uint32_t env) const;
	static int32_t pan(int32_t v, uint8_t level);

	// lookup tables (generated at start)
	uint16_t m_logsin[256];
	uint16_t m_exp[256];

	// internal state
	opx_slot m_slots[NUM_SLOTS];
	opx_group m_groups[NUM_GROUPS];

	uint8_t m_regs_main[0x10];

	uint32_t m_eg_cnt;
	uint8_t m_eg_phase;
};

#endif
