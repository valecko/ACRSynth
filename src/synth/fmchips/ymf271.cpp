// license:BSD-3-Clause
// copyright-holders:superctr
/*
    Yamaha YMF271-F "OPX" emulator

    Written from the datasheet and the application manual.  Where the
    documents leave the behaviour open, the model follows recordings of real
    hardware (no chip was available for direct probing).

    Architecture (from the datasheet / application manual):
      - 48 slots in 12 groups of 4; slot n = 12*bank + group, where bank is the
        register bank (S1..S4) and the slot number is also the order in which the
        chip evaluates operators inside one 44.1 kHz sample period.
      - Every slot runs the same operator pipeline (PG -> oscillator -> EG -> OP).
        The oscillator reads one of 7 internal waveforms (log-sin derived) or, for
        the 12 slots of groups 0/4/8 only (n % 4 == 0), external PCM data.
      - The per-group sync register selects how the 4 slots are connected
        (4op / 2x2op / 3op+PCM / 4xPCM), which slots receive broadcast writes,
        and which slot(s) act as key-on slot.

    Model:
      - Register model with sync broadcast, F-number latch, status / End flags,
        timers, external memory window.
      - OPM/OPZ-style log-sin/exp operator
      - Per-slot LFO: clock-divider rate table 2-6-2, saw / square / triangle,
        PMS depth fnum*k/1024 (table 2-6-3), AMS 63/126/252 units, phase reset
        at key-on; AM starts at full attenuation for every waveform (OPM convention).
      - AccOn = the slot output is accumulated in a saturating 14-bit sum, so
        any sustained tone rails into a full-level square that flips at the
        operator's zero crossings ("distorted" basses and drums).
      - External PCM: FM PG with the implicit fnum bit 11, Fs divider, 8-bit and
        packed 12-bit words, linear interpolation, looping, End flags, external
        key code (manual 2-9), envelope multiply, same pan as FM.

    Open points (need to be verified on real HW):
      - Waveforms 1-6 unverified on HW recordings and based on guesswork.
      - Key code: octave = Block for blocks 0..7, assumed to clamp at 0 for negative
        blocks (the manual's formula wraps to the top rows instead).
      - wave 7 on slots other than 0,4,..,44 assumed to be silent.

    Not implemented (decoded, unused by the available VGMs):
      - PFM (utility 0x0n bit 7)
      - PCM alternate loop (A/L), probably bidirectional loop but no games use it.
      - Timer A register split (0x10 high 8 / 0x11 low 2 bits) and the
        external-memory write address increment follow the previous core.

    ACRSynth port (MAME commit 148ff819fe7d13dde7a208f65566f4e747b5f3c5):
      - FM part only, no MAME device framework (device_t, sound_stream,
        device_rom_interface, timers, save states, logerror).
      - ACRSynth: the external PCM waveform (wave 7), the PCM attribute bank,
        the timers / IRQ / status registers and the external memory window are
        removed: there is no wave ROM, wave 7 outputs silence on every slot.
      - ACRSynth: C++14 (no std::numbers, no inline static members).
*/

#include "synth/fmchips/ymf271.h"

#include <math.h>
#include <string.h>


// ------------------------------------------------------------------------
// constants and tables
// ------------------------------------------------------------------------

namespace {

// ACRSynth: MAME's BIT() helper
inline unsigned BIT(unsigned x, unsigned n) { return (x >> n) & 1; }

// register address low nibble -> group (FM banks, utility).
// Nibbles 3/7/B/F are invalid.
const int8_t fm_tab[16]  = { 0, 1, 2, -1, 3, 4, 5, -1, 6, 7, 8, -1, 9, 10, 11, -1 };

// sync modes (utility reg 0x0n bits 1:0)
enum
{
	SYNC_4OP = 0,       // S1-S2-S3-S4, key-on slot S1
	SYNC_2X2OP = 1,     // S1-S3 and S2-S4, key-on slots S1, S2
	SYNC_3OP_PCM = 2,   // S1-S2-S3 FM + S4 PCM, key-on slots S1,S4
	SYNC_PCM = 3        // 4 independent slots
};

enum
{
	EG_ATTACK = 0,
	EG_DECAY1,
	EG_DECAY2,
	EG_RELEASE,
	EG_OFF
};

// EG increment patterns (ymfm/OPM): nibble k of entry r = increment for
// EG sub-step k at rate r.
const uint32_t eg_inc[64] =
{
	0x00000000, 0x00000000, 0x10101010, 0x10101010,
	0x10101010, 0x10111010, 0x11101110, 0x11111110,
	0x10101010, 0x10111010, 0x11101110, 0x11111110,
	0x10101010, 0x10111010, 0x11101110, 0x11111110,
	0x10101010, 0x10111010, 0x11101110, 0x11111110,
	0x10101010, 0x10111010, 0x11101110, 0x11111110,
	0x10101010, 0x10111010, 0x11101110, 0x11111110,
	0x10101010, 0x10111010, 0x11101110, 0x11111110,
	0x10101010, 0x10111010, 0x11101110, 0x11111110,
	0x10101010, 0x10111010, 0x11101110, 0x11111110,
	0x10101010, 0x10111010, 0x11101110, 0x11111110,
	0x10101010, 0x10111010, 0x11101110, 0x11111110,
	0x11111111, 0x21112111, 0x21212121, 0x22212221,
	0x22222222, 0x42224222, 0x42424242, 0x44424442,
	0x44444444, 0x84448444, 0x84848484, 0x88848884,
	0x88888888, 0x88888888, 0x88888888, 0x88888888
};

// Rate key scaling (manual table 2-6-7), [keycode][KS]
const uint8_t rks_tab[32][8] =
{
	{  0,  0,  0,  0,  0,  2,  4,  8 }, {  0,  0,  0,  0,  1,  3,  5,  9 },
	{  0,  0,  0,  1,  2,  4,  6, 10 }, {  0,  0,  0,  1,  3,  5,  7, 11 },
	{  0,  0,  1,  2,  4,  6,  8, 12 }, {  0,  0,  1,  2,  5,  7,  9, 13 },
	{  0,  0,  1,  3,  6,  8, 10, 14 }, {  0,  0,  1,  3,  7,  9, 11, 15 },
	{  0,  1,  2,  4,  8, 10, 12, 16 }, {  0,  1,  2,  4,  9, 11, 13, 17 },
	{  0,  1,  2,  5, 10, 12, 14, 18 }, {  0,  1,  2,  5, 11, 13, 15, 19 },
	{  0,  1,  3,  6, 12, 14, 16, 20 }, {  0,  1,  3,  6, 13, 15, 17, 21 },
	{  0,  1,  3,  7, 14, 16, 18, 22 }, {  0,  1,  3,  7, 15, 17, 19, 23 },
	{  0,  2,  4,  8, 16, 18, 20, 24 }, {  0,  2,  4,  8, 17, 19, 21, 25 },
	{  0,  2,  4,  9, 18, 20, 22, 26 }, {  0,  2,  4,  9, 19, 21, 23, 27 },
	{  0,  2,  5, 10, 20, 22, 24, 28 }, {  0,  2,  5, 10, 21, 23, 25, 29 },
	{  0,  2,  5, 11, 22, 24, 26, 30 }, {  0,  2,  5, 11, 23, 25, 27, 31 },
	{  0,  3,  6, 12, 24, 26, 28, 31 }, {  0,  3,  6, 12, 25, 27, 29, 31 },
	{  0,  3,  6, 13, 26, 28, 30, 31 }, {  0,  3,  6, 13, 27, 29, 31, 31 },
	{  0,  3,  7, 14, 28, 30, 31, 31 }, {  0,  3,  7, 14, 29, 31, 31, 31 },
	{  0,  3,  7, 15, 30, 31, 31, 31 }, {  0,  3,  7, 15, 31, 31, 31, 31 }
};

// Detune, [keycode][DT&3], in units of fs/2^20 Hz (= 1 LSB of a 20-bit phase
// increment).  This is the OPM DT1 table; the manual's table 2-6-5 (cents
// column) is exactly this table at fs = 44.1 kHz.
const uint8_t detune_tab[32][4] =
{
	{ 0, 0, 1, 2 }, { 0, 0, 1, 2 }, { 0, 0, 1, 2 }, { 0, 0, 1, 2 },
	{ 0, 1, 2, 2 }, { 0, 1, 2, 3 }, { 0, 1, 2, 3 }, { 0, 1, 2, 3 },
	{ 0, 1, 2, 4 }, { 0, 1, 3, 4 }, { 0, 1, 3, 4 }, { 0, 1, 3, 5 },
	{ 0, 2, 4, 5 }, { 0, 2, 4, 6 }, { 0, 2, 4, 6 }, { 0, 2, 5, 7 },
	{ 0, 2, 5, 8 }, { 0, 3, 6, 8 }, { 0, 3, 6, 9 }, { 0, 3, 7, 10 },
	{ 0, 4, 8, 11 }, { 0, 4, 8, 12 }, { 0, 4, 9, 13 }, { 0, 5, 10, 14 },
	{ 0, 5, 11, 16 }, { 0, 6, 12, 17 }, { 0, 6, 13, 19 }, { 0, 7, 14, 20 },
	{ 0, 8, 16, 22 }, { 0, 8, 16, 22 }, { 0, 8, 16, 22 }, { 0, 8, 16, 22 }
};

// Modulation level (FB register of a modulated slot), manual values:
// 0 = 16 pi, 1 = 8 pi, 2 = 4 pi, 3 = 2 pi, 4 = pi, 5 = 32 pi, 6 = 64 pi, 7 = 128 pi.
// Applied as (14-bit modulator sum * table) >> 8 on the 10-bit phase: level 0
// = 8192 * 128 / 256 = 4096 phase units = 4 cycles = +/-8 pi peak, i.e. half
// the manual's figure (read as the peak-to-peak swing) and exactly OPM's
// fixed depth.
const uint16_t modlevel[8] = { 128, 64, 32, 16, 8, 256, 512, 1024 };

// LFO PM depth (manual table 2-6-3): max deviation = fnum * k / 1024,
// k = 0, 2, 3, 4, 6, 12, 24, 48 (3.4 .. 79.3 cents).
const uint8_t pms_k[8] = { 0, 2, 3, 4, 6, 12, 24, 48 };

// ACRSynth: the algorithm tables were static inline members of
// ymf271_device::alg_tables (C++17); here they are plain constants.
// Algorithm connection tables.  For each operator position of the voice:
// mods = bitmask of positions whose output modulates it; car = bitmask of
// carrier positions; fbsrc = position whose output is fed back into position
// 0 (0 = self, 2 = the S3 loop of algorithms 1/5/7/11).  Positions: 4op
// S1,S2,S3,S4 = 0..3; 2op head,tail = 0,1; 3op S1,S2,S3 = 0..2.
const CYmf271::opx_alg alg4[16] =
{
	{ { 0, 0x4, 0x1, 0x2 }, 0x8, 0 },   // 0: S1>S3>S2>S4
	{ { 0, 0x4, 0x1, 0x2 }, 0x8, 2 },   // 1: same, fb loop S1>S3
	{ { 0, 0x5, 0x0, 0x2 }, 0x8, 0 },   // 2: (S1+S3)>S2>S4
	{ { 0, 0x4, 0x0, 0x3 }, 0x8, 0 },   // 3: (S1 + S3>S2)>S4
	{ { 0, 0x0, 0x1, 0x6 }, 0x8, 0 },   // 4: (S1>S3 + S2)>S4
	{ { 0, 0x0, 0x1, 0x6 }, 0x8, 2 },   // 5: same, fb loop S1>S3
	{ { 0, 0x0, 0x1, 0x2 }, 0xc, 0 },   // 6: S1>S3, S2>S4
	{ { 0, 0x0, 0x1, 0x2 }, 0xc, 2 },   // 7: same, fb loop S1>S3
	{ { 0, 0x4, 0x0, 0x2 }, 0x9, 0 },   // 8: S1, S3>S2>S4
	{ { 0, 0x0, 0x0, 0x6 }, 0x9, 0 },   // 9: S1, (S3+S2)>S4
	{ { 0, 0x0, 0x1, 0x0 }, 0xe, 0 },   // 10: S1>S3, S2, S4
	{ { 0, 0x0, 0x1, 0x0 }, 0xe, 2 },   // 11: same, fb loop S1>S3
	{ { 0, 0x1, 0x1, 0x1 }, 0xe, 0 },   // 12: S1>(S2,S3,S4)
	{ { 0, 0x4, 0x0, 0x0 }, 0xb, 0 },   // 13: S1, S3>S2, S4
	{ { 0, 0x0, 0x1, 0x2 }, 0xd, 0 },   // 14: S1, S1>S3, S2>S4
	{ { 0, 0x0, 0x0, 0x0 }, 0xf, 0 }    // 15: all carriers
};

const CYmf271::opx_alg alg2[4] =
{
	{ { 0, 0x1, 0, 0 }, 0x2, 0 },   // 0: A>B
	{ { 0, 0x1, 0, 0 }, 0x2, 1 },   // 1: A>B, fb loop
	{ { 0, 0x0, 0, 0 }, 0x3, 0 },   // 2: A, B
	{ { 0, 0x1, 0, 0 }, 0x3, 0 }    // 3: A, A>B
};

const CYmf271::opx_alg alg3[8] =
{
	{ { 0, 0x4, 0x1, 0 }, 0x2, 0 }, // 0: S1>S3>S2
	{ { 0, 0x4, 0x1, 0 }, 0x2, 2 }, // 1: same, fb loop
	{ { 0, 0x5, 0x0, 0 }, 0x2, 0 }, // 2: (S1+S3)>S2
	{ { 0, 0x4, 0x0, 0 }, 0x3, 0 }, // 3: S1, S3>S2
	{ { 0, 0x0, 0x1, 0 }, 0x6, 0 }, // 4: S1>S3, S2
	{ { 0, 0x0, 0x1, 0 }, 0x6, 2 }, // 5: same, fb loop
	{ { 0, 0x0, 0x0, 0 }, 0x7, 0 }, // 6: S1, S2, S3
	{ { 0, 0x0, 0x1, 0 }, 0x7, 0 }  // 7: S1, S1>S3, S2
};

const CYmf271::opx_alg alg_single = { { 0, 0, 0, 0 }, 0x1, 0 };

} // anonymous namespace


// ------------------------------------------------------------------------
// helpers
// ------------------------------------------------------------------------

// Is slot (bank, group) a key-on slot under the group's sync mode?
bool CYmf271::is_keyon_slot(int bank, int group) const
{
	switch (m_groups[group].sync)
	{
	case SYNC_4OP:      return bank == 0;
	case SYNC_2X2OP:    return bank == 0 || bank == 1;
	case SYNC_3OP_PCM:  return bank == 0 || bank == 3;
	default:            return true;
	}
}

// Fill 'slots' with the slot numbers that form the voice keyed by (bank, group).
// Returns the count (0 if not a key-on slot).
int CYmf271::voice_slots(int bank, int group, int *slots) const
{
	switch (m_groups[group].sync)
	{
	case SYNC_4OP:
		if (bank != 0) return 0;
		slots[0] = group; slots[1] = group + 12; slots[2] = group + 24; slots[3] = group + 36;
		return 4;
	case SYNC_2X2OP:
		if (bank == 0) { slots[0] = group; slots[1] = group + 24; return 2; }
		if (bank == 1) { slots[0] = group + 12; slots[1] = group + 36; return 2; }
		return 0;
	case SYNC_3OP_PCM:
		if (bank == 0) { slots[0] = group; slots[1] = group + 12; slots[2] = group + 24; return 3; }
		if (bank == 3) { slots[0] = group + 36; return 1; }
		return 0;
	default:
		slots[0] = 12 * bank + group;
		return 1;
	}
}


// ------------------------------------------------------------------------
// key on / off
// ------------------------------------------------------------------------

// Key code (manual 2-9): 5 bits, octave = the *bottom 3 bits* of Block (so the
// negative blocks wrap to the top octaves) + N4N3 from the F-number.
// internal waveform: KC = 4 Block + N4N3, fnum thresholds 0x780/0x900/0xA80.
// ACRSynth: the external waveform branch (key code from SrcB / SrcNote) is
// removed together with the PCM part.
void CYmf271::update_keycode(opx_slot &s)
{
	int n43, kc;

	if (s.fnum < 0x780)      n43 = 0;
	else if (s.fnum < 0x900) n43 = 1;
	else if (s.fnum < 0xa80) n43 = 2;
	else                     n43 = 3;
	// negative blocks: the manual's 4*Block would wrap to octave 7, but
	// a recorded bass at block -1 (DT 7 / DT 2 on a 1:3 operator pair)
	// stays phase-locked within ~0.5 %, i.e. the detune of the lowest
	// key codes -- so the octave clamps at 0.
	kc = ((s.block_s < 0) ? 0 : (s.block & 7) * 4) + n43;
	s.keycode = uint8_t(kc & 31);
}

int CYmf271::eg_rate(int rate2, int rks)
{
	// rate2 = 2*AR/D1R/D2R or 4*RR; rate 0 stays 0 (infinite)
	if (rate2 == 0)
		return 0;
	rate2 += rks;
	return (rate2 > 63) ? 63 : rate2;
}

void CYmf271::slot_keyon(int slotnum)
{
	opx_slot &s = m_slots[slotnum];

	s.eg_state = EG_ATTACK;
	s.phase = 0;
	// The attenuation continues from its current value (OPM); a maximum
	// attack rate jumps straight to 0 dB (table 2-6-8: rate 63 = 0.07 ms).
	if (eg_rate(s.ar * 2, rks_tab[s.keycode][s.ks]) >= 63)
		s.eg_att = 0;
	s.lfo_cnt = 0;
	s.lfo_pos = 0;
	s.acc = 0;
}

void CYmf271::slot_keyoff(int slotnum)
{
	opx_slot &s = m_slots[slotnum];

	if (s.eg_state != EG_OFF)
		s.eg_state = EG_RELEASE;
}


// ------------------------------------------------------------------------
// register writes
// ------------------------------------------------------------------------

// write one decoded function register to one slot
void CYmf271::write_slot_reg(int slotnum, int reg, uint8_t data)
{
	opx_slot &s = m_slots[slotnum];

	switch (reg)
	{
	case 0x0:
		s.ext_en = (data >> 7) & 1;
		s.ext_out = (data >> 3) & 0xf;
		s.kon = data & 1;
		// Every KON=1 write (re)triggers the slot: P-47 Aces writes KON=1 onto
		// already keyed slots for note repeats, so edge-triggering would drop notes.
		if (data & 1)
			slot_keyon(slotnum);
		else
			slot_keyoff(slotnum);
		break;
	case 0x1:
		s.lfo_freq = data;
		break;
	case 0x2:
		s.lfo_wave = data & 3;
		s.pms = (data >> 3) & 7;
		s.ams = (data >> 6) & 3;
		break;
	case 0x3:
		s.mul = data & 0xf;
		s.dt = (data >> 4) & 7;
		s.c_inc_dirty = 1; // ACRSynth: phase increment cache
		break;
	case 0x4:
		s.tl = data & 0x7f;
		break;
	case 0x5:
		s.ar = data & 0x1f;
		s.ks = (data >> 5) & 7;
		break;
	case 0x6:
		s.d1r = data & 0x1f;
		break;
	case 0x7:
		s.d2r = data & 0x1f;
		break;
	case 0x8:
		s.rr = data & 0xf;
		s.d1l = (data >> 4) & 0xf;
		break;
	case 0x9:
		// F-number low: commits the latched Block / F-number high nibble
		// (manual: Block and F-Number2 must be written before F-Number1)
		s.fnum = ((s.fnum_latch & 0x0f) << 8) | data;
		s.block = s.fnum_latch >> 4;
		s.block_s = int8_t((s.block ^ 8) - 8);
		update_keycode(s);
		s.c_inc_dirty = 1; // ACRSynth: phase increment cache
		break;
	case 0xa:
		s.fnum_latch = data;
		break;
	case 0xb:
		s.wave = data & 7;
		s.fb = (data >> 4) & 7;
		s.accon = (data >> 7) & 1;
		update_keycode(s);
		break;
	case 0xc:
		s.alg = data & 0xf;
		m_groups[slotnum % 12].dirty = 1;
		break;
	case 0xd:
		s.ch_level[0] = data >> 4;
		s.ch_level[1] = data & 0xf;
		break;
	case 0xe:
		s.ch_level[2] = data >> 4;
		s.ch_level[3] = data & 0xf;
		break;
	default:
		break;
	}
}

// FM function register write: bank 0..3 (S1..S4), address = reg<<4 | group nibble
void CYmf271::write_fm(int bank, uint8_t address, uint8_t data)
{
	int group = fm_tab[address & 0xf];
	int reg = address >> 4;
	bool broadcast;

	if (group < 0)
		return; // ACRSynth: logerror removed

	// Registers managed by the key-on sync mode: EN/EXT out/KON, F-Number,
	// Block, Algorithm, CH0-CH3 level.  Written to the key-on slot they are
	// copied to all slots of the voice.
	switch (reg)
	{
	case 0x0: case 0x9: case 0xa: case 0xc: case 0xd: case 0xe:
		broadcast = true;
		break;
	default:
		broadcast = false;
		break;
	}

	if (broadcast && is_keyon_slot(bank, group) && m_groups[group].sync != SYNC_PCM)
	{
		int slots[4];
		int n = voice_slots(bank, group, slots);
		for (int i = 0; i < n; i++)
			write_slot_reg(slots[i], reg, data);
	}
	else
	{
		write_slot_reg(12 * bank + group, reg, data);
	}
}

// utility register write (bank 6): sync.
// ACRSynth: timers (0x10-0x13), external memory (0x14-0x17) and test registers removed.
void CYmf271::write_util(uint8_t address, uint8_t data)
{
	if ((address & 0xf0) == 0x00)
	{
		int group = fm_tab[address & 0xf];
		if (group < 0)
			return; // ACRSynth: logerror removed
		m_groups[group].sync = data & 3;
		m_groups[group].pfm = data >> 7;
		m_groups[group].dirty = 1;
	}
}

void CYmf271::Write(unsigned nOffset, uint8_t data)
{
	// ACRSynth: no stream update (the caller interleaves writes and Generate)
	const unsigned offset = nOffset & 0xf;
	m_regs_main[offset] = data;

	switch (offset)
	{
	case 0x1: write_fm(0, m_regs_main[0x0], data); break;
	case 0x3: write_fm(1, m_regs_main[0x2], data); break;
	case 0x5: write_fm(2, m_regs_main[0x4], data); break;
	case 0x7: write_fm(3, m_regs_main[0x6], data); break;
	case 0xd: write_util(m_regs_main[0xc], data); break;
	default:
		// even offsets: address latches; 0x9: PCM bank (ACRSynth: removed); 0xB/0xF: unused banks
		break;
	}
}


// ------------------------------------------------------------------------
// synthesis
// ------------------------------------------------------------------------

void CYmf271::init_tables()
{
	// ACRSynth: std::numbers::pi (C++20) replaced by a constant
	const double pi = 3.14159265358979323846;
	for (int i = 0; i < 256; i++)
	{
		m_logsin[i] = uint16_t(floor(-log(sin((i + 0.5) * pi / 512.0)) / log(2.0) * 256.0 + 0.5));
		m_exp[i] = uint16_t(floor(pow(2.0, -(i + 1) / 256.0) * 2048.0 + 0.5));
	}
}

// apply one algorithm table to a list of slots
void CYmf271::connect(const opx_alg &alg, const int *slots, int n)
{
	for (int p = 0; p < n; p++)
	{
		opx_slot &s = m_slots[slots[p]];
		s.c_nmod = 0;
		for (int q = 0; q < n; q++)
		{
			if (BIT(alg.mods[p], q))
				s.c_mod[s.c_nmod++] = uint8_t(slots[q]);
		}
		s.c_carrier = BIT(alg.car, p);
		// the head slot takes the feedback input; its history is written by
		// position fbsrc (itself, or S3 for the loop algorithms)
		s.c_fbhead = (p == 0);
		s.c_fbtarget = (p == alg.fbsrc) ? int8_t(slots[0]) : -1;
	}
}

void CYmf271::rebuild_group(int g)
{
	int slots[4];

	m_groups[g].dirty = 0;
	switch (m_groups[g].sync)
	{
	case SYNC_4OP:
		slots[0] = g; slots[1] = g + 12; slots[2] = g + 24; slots[3] = g + 36;
		connect(alg4[m_slots[g].alg & 15], slots, 4);
		break;
	case SYNC_2X2OP:
		slots[0] = g; slots[1] = g + 24;
		connect(alg2[m_slots[g].alg & 3], slots, 2);
		slots[0] = g + 12; slots[1] = g + 36;
		connect(alg2[m_slots[g + 12].alg & 3], slots, 2);
		break;
	case SYNC_3OP_PCM:
		slots[0] = g; slots[1] = g + 12; slots[2] = g + 24;
		connect(alg3[m_slots[g].alg & 7], slots, 3);
		slots[0] = g + 36;
		connect(alg_single, slots, 1);
		break;
	default:
		slots[0] = g;      connect(alg_single, slots, 1);
		slots[0] = g + 12; connect(alg_single, slots, 1);
		slots[0] = g + 24; connect(alg_single, slots, 1);
		slots[0] = g + 36; connect(alg_single, slots, 1);
		break;
	}
}

// one EG clock (fs/2) for one slot
void CYmf271::eg_tick(opx_slot &s)
{
	int rks, rate, shift, idx, inc;

	if (s.eg_state == EG_OFF)
		return;

	// state transitions checked first (OPM)
	if (s.eg_state == EG_ATTACK && s.eg_att <= 0)
	{
		s.eg_att = 0;
		s.eg_state = EG_DECAY1;
	}
	if (s.eg_state == EG_DECAY1)
	{
		int d1l = (s.d1l == 15) ? (31 << 5) : (s.d1l << 5);
		if (s.eg_att >= d1l)
			s.eg_state = EG_DECAY2;
	}

	rks = rks_tab[s.keycode][s.ks];
	switch (s.eg_state)
	{
	case EG_ATTACK:  rate = eg_rate(s.ar * 2, rks); break;
	case EG_DECAY1:  rate = eg_rate(s.d1r * 2, rks); break;
	case EG_DECAY2:  rate = eg_rate(s.d2r * 2, rks); break;
	default:         rate = eg_rate(s.rr * 4, rks); break;
	}

	if (rate < 48)
	{
		shift = 11 - (rate >> 2);
		if (m_eg_cnt & ((1 << shift) - 1))
			return;
		idx = (m_eg_cnt >> shift) & 7;
	}
	else
	{
		idx = m_eg_cnt & 7;
	}
	inc = (eg_inc[rate] >> (idx * 4)) & 15;
	if (inc == 0)
		return;

	if (s.eg_state == EG_ATTACK)
	{
		s.eg_att += ((~s.eg_att) * inc) >> 4;
		if (s.eg_att <= 0)
		{
			s.eg_att = 0;
			s.eg_state = EG_DECAY1;
		}
	}
	else
	{
		s.eg_att += inc;
		if (s.eg_att >= 0x3ff)
		{
			s.eg_att = 0x3ff;
			if (s.eg_state == EG_RELEASE)
				s.eg_state = EG_OFF;
		}
	}
}

// LFO clock divider (manual table 2-6-2): the LFO advances one of 128 steps
// every K samples, K = (32 - (n & 15)) << (14 - (n >> 4)) for n < 240 and
// K = 16 - (n & 15) for n >= 240  ->  f = fs / 128 / K (0.00066 .. 344.5 Hz).
uint32_t CYmf271::lfo_period(uint8_t n)
{
	if (n >= 240)
		return 16 - (n & 15);
	return (32 - (n & 15)) << (14 - (n >> 4));
}

// advance the LFO of one slot by one sample
void CYmf271::lfo_tick(opx_slot &s)
{
	if (s.lfo_wave == 0)
		return;
	if (++s.lfo_cnt >= lfo_period(s.lfo_freq))
	{
		s.lfo_cnt = 0;
		s.lfo_pos = (s.lfo_pos + 1) & 127;
	}
}

// bipolar LFO value for PM, -128..127 (wave 1 saw, 2 square, 3 triangle),
// all starting at 0 at key-on and rising first
int32_t CYmf271::lfo_pm(const opx_slot &s)
{
	int32_t p = s.lfo_pos;
	switch (s.lfo_wave)
	{
	case 1: return ((p + 64) & 127) * 2 - 128;          // saw: 0 -> +126, -128 -> -2
	case 2: return (p < 64) ? 127 : -128;               // square
	case 3: // triangle: 0 -> +124 -> 0 -> -128 -> -4
		if (p < 32) return p * 4;
		if (p < 96) return 128 - (p - 32) * 4;
		return (p - 96) * 4 - 128;
	default: return 0;
	}
}

// unipolar LFO value for AM (attenuation), 0..127.  Every waveform starts
// at full attenuation at key-on and the saw / triangle come down from there
// (the OPM/OPZ convention, ymfm's reading of the manual figures)
int32_t CYmf271::lfo_am(const opx_slot &s)
{
	int32_t p = s.lfo_pos;
	switch (s.lfo_wave)
	{
	case 1: return 127 - p;                                         // saw: 127 -> 0
	case 2: return (p < 64) ? 127 : 0;                              // square: attenuated half first
	case 3: return (p < 64) ? (127 - p * 2) : (p - 64) * 2 + 1;     // triangle 127 -> 1 -> 127
	default: return 0;
	}
}

// phase increment per sample, 2^32 = one cycle:
// f = 2 * fnum * 2^(block-7) * MUL * fs / 2^15  ->  inc = fnum << (block + 11) * MUL,
// detune added in units of fs/2^20 (= 1 << 12 here) before the multiplier (OPM)
uint32_t CYmf271::phase_inc(const opx_slot &s, int32_t lfo_pm)
{
	int64_t inc;
	int sh = s.block_s + 11;    // 3..18
	int dt;
	int64_t fnum = int64_t(s.fnum) << 7; // fnum with 7 fraction bits for the LFO

	// LFO PM: fnum * (1 + k * lfo / (1024 * 128))
	if (lfo_pm != 0)
		fnum += (int64_t(s.fnum) * pms_k[s.pms] * lfo_pm) >> 10;
	inc = (fnum << sh) >> 7;
	dt = detune_tab[s.keycode][s.dt & 3] << 12;
	if (s.dt & 4)
		inc -= dt;
	else
		inc += dt;
	if (inc < 0)
		inc = 0;
	if (s.mul == 0)
		inc >>= 1;
	else
		inc *= s.mul;
	// the accumulator wraps like OPM's: increments above fs/2 alias (the
	// hi-hat carriers of the Seibu titles are fed by such a modulator)
	return uint32_t(inc);
}

// multiply a 14-bit sample by the envelope (10-bit attenuation, 64 = 6 dB)
int32_t CYmf271::env_mul(int32_t v, uint32_t env) const
{
	return (v * int32_t(m_exp[(env & 63) << 2])) >> (11 + (env >> 6));
}

// operator: 10-bit phase, waveform, 10-bit total attenuation -> 14-bit output
int32_t CYmf271::op(uint32_t phase, int wave, uint32_t env) const
{
	uint32_t p = phase & 1023;
	uint32_t idx, att, neg;
	int32_t out;

	idx = p & 255;
	if (p & 256)
		idx ^= 255;
	neg = 0;
	switch (wave)
	{
	case 0: // sine
		att = m_logsin[idx];
		neg = p & 512;
		break;
	case 1: // +/-sin^2 (manual plot): twice the log-sin attenuation, sign from
			// phase bit 9 -- as ymfm's OPZ wave 1
		att = m_logsin[idx] << 1;
		neg = p & 512;
		break;
	case 2: // |sin|
		att = m_logsin[idx];
		break;
	case 3: // half sine
		if (p & 512)
			return 0;
		att = m_logsin[idx];
		break;
	case 4: // sin(2wt) on the first half
	case 5: // |sin(2wt)| on the first half
		if (p & 512)
			return 0;
		idx = (p << 1) & 255;
		if (p & 128)
			idx ^= 255;
		att = m_logsin[idx];
		if (wave == 4)
			neg = p & 256;
		break;
	default:    // 6: linear waveform, 7: external PCM -- both handled in Generate
		return 0;
	}

	att += env << 2;
	if (att >= 4096)
		return 0;
	out = (m_exp[att & 255] << 2) >> (att >> 8);
	return neg ? -out : out;
}

// channel level table: x(1 or 0.75) >> (L>>1), L >= 13 mute
int32_t CYmf271::pan(int32_t v, uint8_t level)
{
	if (level >= 13)
		return 0;
	if (level & 1)
		v = (v * 3) >> 2;
	return v >> (level >> 1);
}

// ACRSynth: one sample of sound_stream_update; CH4-CH7 (EXT outputs) are not
// returned, the EN / EXT Out bits are decoded but have no effect.
void CYmf271::Generate(int32_t* pOut)
{
	int32_t acc[4] = { 0, 0, 0, 0 };

	for (int g = 0; g < NUM_GROUPS; g++)
		if (m_groups[g].dirty)
			rebuild_group(g);

	// EG runs at fs/2
	const bool eg_clock = m_eg_phase;
	m_eg_phase ^= 1;
	if (eg_clock)
		m_eg_cnt++;

	// slots in hardware order: modulators with a lower slot number are
	// taken from the current frame, higher-numbered ones from the previous
	for (int n = 0; n < NUM_SLOTS; n++)
	{
		opx_slot &s = m_slots[n];
		int32_t mod, out;
		uint32_t env;

		if (eg_clock)
			eg_tick(s);
		lfo_tick(s);

		if (s.eg_state == EG_OFF)
		{
			s.out = 0;
			s.acc = 0;
			continue;
		}

		// modulation input, in 10-bit phase units
		if (s.c_fbhead)
		{
			// OPM feedback law on the average of the last two outputs; the
			// S3->S1 loop of algorithms 1/5/7/11 follows the same law
			int fb = s.fb & 7;
			mod = fb ? ((s.fb_hist[0] + s.fb_hist[1]) >> (10 - fb)) : 0;
		}
		else
		{
			int32_t sum = 0;
			for (int k = 0; k < s.c_nmod; k++)
				sum += m_slots[s.c_mod[k]].out;
			mod = (sum * modlevel[s.fb]) >> 8;
		}

		env = uint32_t(s.eg_att) + (uint32_t(s.tl) << 3);
		if (s.ams && s.lfo_wave)
		{
			// AMS max 63 / 126 / 252 units of 0.09375 dB
			int32_t am = lfo_am(s);
			env += (s.ams == 1) ? (am >> 1) : (s.ams == 2) ? am : (am << 1);
		}
		if (env > 0x3ff)
			env = 0x3ff;

		const int32_t pm = (s.pms && s.lfo_wave) ? lfo_pm(s) : 0;
		// ACRSynth: the phase increment without LFO PM is cached
		uint32_t inc;
		if (pm != 0)
			inc = phase_inc(s, pm);
		else
		{
			if (s.c_inc_dirty)
			{
				s.c_inc = phase_inc(s, 0);
				s.c_inc_dirty = 0;
			}
			inc = s.c_inc;
		}

		if (s.wave == 7)
		{
			// ACRSynth: external PCM data not emulated (no wave ROM) -> silence
			out = 0;
		}
		else if (s.wave == 6)
		{
			// "linear waveform table": the output does not depend on the
			// phase.  It is a DC level of half scale (drum pitch sweeps use it
			// as a modulator) plus the modulation input passed through as a
			// ramp: the input is scaled by MUL (0 = 1/2) like a phase
			// increment, wraps at 9 bits and is stretched to 15 bits (a
			// hi-hat carrier emits its modulator directly, at up to 2.5x
			// the range of the other waveforms).  The manual only states "1"
			// (D.C.) for this waveform.
			int32_t mm = s.mul ? mod * int32_t(s.mul) : (mod >> 1);
			// ACRSynth: left shift of a negative value done in unsigned arithmetic
			int32_t lin = 8192 + int32_t((uint32_t(mm) << 6) & 32767);
			out = env_mul(lin, env);
			s.phase += inc;   // the PG keeps running
		}
		else
		{
			out = op((s.phase >> 22) + mod, s.wave, env);
			s.phase += inc;
		}
		if (s.accon)
		{
			// "Acc On": the slot output is accumulated instead of output
			// directly -- modelled as a running sum that saturates at the
			// 14-bit operator range.  Any sustained tone rails the sum, so
			// the slot turns into a full-level square-like signal that
			// flips at the operator's zero crossings ("distorted" basses
			// and drums); the sum is cleared at key-on and when the EG
			// reaches off.  Applies to modulators as well.
			s.acc += out;
			if (s.acc > 8191) s.acc = 8191;
			else if (s.acc < -8192) s.acc = -8192;
			out = s.acc;
		}
		s.out = out;

		if (s.c_fbtarget >= 0)
		{
			opx_slot &t = m_slots[s.c_fbtarget];
			t.fb_hist[1] = t.fb_hist[0];
			t.fb_hist[0] = out;
		}

		if (s.c_carrier)
		{
			acc[0] += pan(out, s.ch_level[0]);
			acc[1] += pan(out, s.ch_level[1]);
			acc[2] += pan(out, s.ch_level[2]);
			acc[3] += pan(out, s.ch_level[3]);
		}
	}

	// one carrier at full level = 14-bit +/-8192 = -12 dB FS
	for (int ch = 0; ch < 4; ch++)
		pOut[ch] = acc[ch];
}


// ------------------------------------------------------------------------
// lifecycle (ACRSynth: device_start / device_reset / constructor)
// ------------------------------------------------------------------------

CYmf271::CYmf271()
{
	init_tables();
	Reset();
}

void CYmf271::Reset()
{
	// ACRSynth: device_reset without timers / IRQ / external memory
	memset(m_slots, 0, sizeof(m_slots));
	for (int i = 0; i < NUM_SLOTS; i++)
	{
		opx_slot &s = m_slots[i];
		s.eg_state = EG_OFF;
		s.eg_att = 0x3ff;
		s.c_fbtarget = -1;
		s.c_inc_dirty = 1;
	}
	for (int i = 0; i < NUM_GROUPS; i++)
	{
		m_groups[i].sync = 0;
		m_groups[i].pfm = 0;
		m_groups[i].dirty = 1;
	}
	m_eg_cnt = 0;
	m_eg_phase = 0;
	memset(m_regs_main, 0, sizeof(m_regs_main));
}
