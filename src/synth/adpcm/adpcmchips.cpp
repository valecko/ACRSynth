// license:BSD-3-Clause
// copyright-holders:Mirko Buffoni,Aaron Giles,Andrew Gardner,Juergen Buchmueller,Mike Balfour,Howie Cohen,Olivier Galibert,Barry Rodewald,Ernesto Corvi,Alex W. Jackson,Hiromitsu Shioya
/***************************************************************************

    adpcmchips.cpp

    ACRSynth: ADPCM / PCM sample chips ported from MAME (commit 148ff819),
    see adpcmchips.h. The decoding code is kept as in MAME; changes are
    marked "ACRSynth:".

***************************************************************************/

#include "synth/adpcm/adpcmchips.h"

#include <cmath>

//**************************************************************************
//  ADPCM STATE HELPER (okiadpcm.cpp)
//**************************************************************************

// ADPCM state and tables
bool COkiAdpcmState::s_tables_computed = false;
const int8_t COkiAdpcmState::s_index_shift[8] = { -1, -1, -1, -1, 2, 4, 6, 8 };
int COkiAdpcmState::s_diff_lookup[49*16];

//-------------------------------------------------
//  reset - reset the ADPCM state
//-------------------------------------------------

void COkiAdpcmState::reset()
{
	// reset the signal/step
	m_signal = 0;
	m_step = 0;
}


//-------------------------------------------------
//  clock - decode single nibble and update
//  ADPCM output
//-------------------------------------------------

int16_t COkiAdpcmState::clock(uint8_t nibble)
{
	// update the signal
	m_signal += s_diff_lookup[m_step * 16 + (nibble & 15)];

	// clamp to the maximum
	if (m_signal > 2047)
		m_signal = 2047;
	else if (m_signal < -2048)
		m_signal = -2048;

	// adjust the step size and clamp
	m_step += s_index_shift[nibble & 7];
	if (m_step > 48)
		m_step = 48;
	else if (m_step < 0)
		m_step = 0;

	// return the signal
	return m_signal;
}


//-------------------------------------------------
//  compute_tables - precompute tables for faster
//  sound generation
//-------------------------------------------------

void COkiAdpcmState::compute_tables()
{
	// skip if we already did it
	if (s_tables_computed)
		return;
	s_tables_computed = true;

	// nibble to bit map
	static const int8_t nbl2bit[16][4] =
	{
		{ 1, 0, 0, 0}, { 1, 0, 0, 1}, { 1, 0, 1, 0}, { 1, 0, 1, 1},
		{ 1, 1, 0, 0}, { 1, 1, 0, 1}, { 1, 1, 1, 0}, { 1, 1, 1, 1},
		{-1, 0, 0, 0}, {-1, 0, 0, 1}, {-1, 0, 1, 0}, {-1, 0, 1, 1},
		{-1, 1, 0, 0}, {-1, 1, 0, 1}, {-1, 1, 1, 0}, {-1, 1, 1, 1}
	};

	// loop over all possible steps
	for (int step = 0; step <= 48; step++)
	{
		// compute the step value
		int stepval = floor(16.0 * pow(11.0 / 10.0, (double)step));

		// loop over all nibbles and compute the difference
		for (int nib = 0; nib < 16; nib++)
		{
			s_diff_lookup[step*16 + nib] = nbl2bit[nib][0] *
					(stepval * nbl2bit[nib][1] +
					stepval/2 * nbl2bit[nib][2] +
					stepval/4 * nbl2bit[nib][3] +
					stepval/8);
		}
	}
}


//**************************************************************************
//  OKIM 6295 (okim6295.cpp)
//**************************************************************************

// volume lookup table. The manual lists only 9 steps, ~3dB per step. Given the dB values,
// that seems to map to a 5-bit volume control. Any volume parameter beyond the 9th index
// results in silent playback.
const float COkim6295::s_volume_table[16] =
{
	float(0x20) / float(0x20),   //   0 dB
	float(0x16) / float(0x20),   //  -3.2 dB
	float(0x10) / float(0x20),   //  -6.0 dB
	float(0x0b) / float(0x20),   //  -9.2 dB
	float(0x08) / float(0x20),   // -12.0 dB
	float(0x06) / float(0x20),   // -14.5 dB
	float(0x04) / float(0x20),   // -18.0 dB
	float(0x03) / float(0x20),   // -20.5 dB
	float(0x02) / float(0x20),   // -24.0 dB
	float(0x00) / float(0x20),
	float(0x00) / float(0x20),
	float(0x00) / float(0x20),
	float(0x00) / float(0x20),
	float(0x00) / float(0x20),
	float(0x00) / float(0x20),
	float(0x00) / float(0x20),
};

COkim6295::okim_voice::okim_voice() :
	m_playing(false),
	m_base_offset(0),
	m_sample(0),
	m_count(0),
	m_volume(0)
{
}

COkim6295::COkim6295() :
	m_command(-1),
	m_rom(nullptr),
	m_rom_size(0),
	m_bank_offset(0)
{
}

// ACRSynth: ROM window instead of device_rom_interface
void COkim6295::set_rom(const uint8_t *rom, size_t size, size_t bank_offset)
{
	m_rom = rom;
	m_rom_size = size;
	m_bank_offset = bank_offset;
}

uint8_t COkim6295::read_byte(uint32_t offset) const
{
	const size_t address = m_bank_offset + (offset & (ADDRESS_SPACE - 1));
	return m_rom && address < m_rom_size ? m_rom[address] : 0;
}

void COkim6295::reset()
{
	for (auto & elem : m_voice)
		elem.m_playing = false;
	m_command = -1;
}

//-------------------------------------------------
//  read - read the status register
//-------------------------------------------------

uint8_t COkim6295::read() const
{
	uint8_t result = 0xf0;    // naname expects bits 4-7 to be 1

	// set the bit to 1 if something is playing on a given channel
	for (int voicenum = 0; voicenum < OKIM6295_VOICES; voicenum++)
		if (m_voice[voicenum].m_playing)
			result |= 1 << voicenum;

	return result;
}

// ACRSynth: phrase table lookup as in write(), for the engine's phrase list
bool COkim6295::phrase(int number, uint32_t &start, uint32_t &stop) const
{
	const uint32_t base = (number & 0x7f) * 8;

	start = read_byte(base + 0) << 16;
	start |= read_byte(base + 1) << 8;
	start |= read_byte(base + 2) << 0;
	start &= 0x3ffff;

	stop = read_byte(base + 3) << 16;
	stop |= read_byte(base + 4) << 8;
	stop |= read_byte(base + 5) << 0;
	stop &= 0x3ffff;

	return start < stop;
}

//-------------------------------------------------
//  write - write to the command register
//-------------------------------------------------

void COkim6295::write(uint8_t command)
{
	// if a command is pending, process the second half
	if (m_command != -1)
	{
		// the manual explicitly says that it's not possible to start multiple voices at the same time
		int voicemask = command >> 4;

		// determine which voice(s) (voice is set by a 1 bit in the upper 4 bits of the second byte)
		for (int voicenum = 0; voicenum < OKIM6295_VOICES; voicenum++, voicemask >>= 1)
			if (voicemask & 1)
			{
				okim_voice &voice = m_voice[voicenum];

				if (!voice.m_playing) // fixes Got-cha and Steel Force
				{
					// determine the start/stop positions
					uint32_t start, stop;
					if (phrase(m_command, start, stop))
					{
						// set up the voice to play this sample
						voice.m_playing = true;
						voice.m_base_offset = start;
						voice.m_sample = 0;
						voice.m_count = 2 * (stop - start + 1);

						// also reset the ADPCM parameters
						voice.m_adpcm.reset();
						voice.m_volume = s_volume_table[command & 0x0f];
					}
				}
			}

		// reset the command
		m_command = -1;
	}

	// if this is the start of a command, remember the sample number for next time
	else if (command & 0x80)
		m_command = command & 0x7f;

	// otherwise, see if this is a silence command
	else
	{
		// determine which voice(s) (voice is set by a 1 bit in bits 3-6 of the command
		int voicemask = command >> 3;
		for (int voicenum = 0; voicenum < OKIM6295_VOICES; voicenum++, voicemask >>= 1)
			if (voicemask & 1)
				m_voice[voicenum].m_playing = false;
	}
}

//-------------------------------------------------
//  generate_adpcm - generate ADPCM samples
//  ACRSynth: one sample of one voice per call
//-------------------------------------------------

float COkim6295::clock_voice(int voicenum)
{
	okim_voice &voice = m_voice[voicenum];

	// skip if not active
	if (!voice.m_playing)
		return 0.0f;

	// fetch the next sample byte
	int nibble = read_byte(voice.m_base_offset + voice.m_sample / 2) >> (((voice.m_sample & 1) << 2) ^ 4);

	// output to the buffer, scaling by the volume
	// signal in range -2048..2047
	const float out = voice.m_adpcm.clock(nibble) * voice.m_volume * (1.0f / 2048.0f);

	// next!
	if (++voice.m_sample >= voice.m_count)
		voice.m_playing = false;

	return out;
}


//**************************************************************************
//  NEC uPD7759 (upd7759.cpp), stand-alone mode
//**************************************************************************

static const int upd775x_step[16][16] =
{
	{ 0,  0,  1,  2,  3,   5,   7,  10,  0,   0,  -1,  -2,  -3,   -5,   -7,  -10 },
	{ 0,  1,  2,  3,  4,   6,   8,  13,  0,  -1,  -2,  -3,  -4,   -6,   -8,  -13 },
	{ 0,  1,  2,  4,  5,   7,  10,  15,  0,  -1,  -2,  -4,  -5,   -7,  -10,  -15 },
	{ 0,  1,  3,  4,  6,   9,  13,  19,  0,  -1,  -3,  -4,  -6,   -9,  -13,  -19 },
	{ 0,  2,  3,  5,  8,  11,  15,  23,  0,  -2,  -3,  -5,  -8,  -11,  -15,  -23 },
	{ 0,  2,  4,  7, 10,  14,  19,  29,  0,  -2,  -4,  -7, -10,  -14,  -19,  -29 },
	{ 0,  3,  5,  8, 12,  16,  22,  33,  0,  -3,  -5,  -8, -12,  -16,  -22,  -33 },
	{ 1,  4,  7, 10, 15,  20,  29,  43, -1,  -4,  -7, -10, -15,  -20,  -29,  -43 },
	{ 1,  4,  8, 13, 18,  25,  35,  53, -1,  -4,  -8, -13, -18,  -25,  -35,  -53 },
	{ 1,  6, 10, 16, 22,  31,  43,  64, -1,  -6, -10, -16, -22,  -31,  -43,  -64 },
	{ 2,  7, 12, 19, 27,  37,  51,  76, -2,  -7, -12, -19, -27,  -37,  -51,  -76 },
	{ 2,  9, 16, 24, 34,  46,  64,  96, -2,  -9, -16, -24, -34,  -46,  -64,  -96 },
	{ 3, 11, 19, 29, 41,  57,  79, 117, -3, -11, -19, -29, -41,  -57,  -79, -117 },
	{ 4, 13, 24, 36, 50,  69,  96, 143, -4, -13, -24, -36, -50,  -69,  -96, -143 },
	{ 4, 16, 29, 44, 62,  85, 118, 175, -4, -16, -29, -44, -62,  -85, -118, -175 },
	{ 6, 20, 36, 54, 76, 104, 144, 214, -6, -20, -36, -54, -76, -104, -144, -214 },
};

static const int upd775x_state_table[16] = { -1, -1, 0, 0, 1, 2, 2, 3, -1, -1, 0, 0, 1, 2, 2, 3 };

CUpd7759::CUpd7759()
	: m_pos(0)
	, m_fifo_in(0)
	, m_reset(1)
	, m_start(1)
	, m_drq(0)
	, m_state(STATE_IDLE)
	, m_clocks_left(0)
	, m_nibbles_left(0)
	, m_repeat_count(0)
	, m_post_drq_state(0)
	, m_post_drq_clocks(0)
	, m_req_sample(0)
	, m_last_sample(0)
	, m_block_header(0)
	, m_sample_rate(0)
	, m_first_valid_header(0)
	, m_offset(0)
	, m_repeat_offset(0)
	, m_start_delay(0)
	, m_adpcm_state(0)
	, m_adpcm_data(0)
	, m_sample(0)
	, m_sample_offset_shift(1) // ACRSynth: upd7759_device::device_start()
	, m_rom(nullptr)
	, m_rom_size(0)
	, m_bank_offset(0)
{
}

// ACRSynth: ROM window instead of device_rom_interface
void CUpd7759::set_rom(const uint8_t *rom, size_t size, size_t bank_offset)
{
	m_rom = rom;
	m_rom_size = size;
	m_bank_offset = bank_offset;
}

uint8_t CUpd7759::read_byte(uint32_t offset) const
{
	const size_t address = m_bank_offset + (offset & (ADDRESS_SPACE - 1));
	return m_rom && address < m_rom_size ? m_rom[address] : 0;
}

// ACRSynth: header check ("nn 5a a5 69 55"), returns nn
int CUpd7759::last_sample() const
{
	if (read_byte(1) != 0x5a || read_byte(2) != 0xa5 || read_byte(3) != 0x69 || read_byte(4) != 0x55)
		return -1;
	return read_byte(0);
}

void CUpd7759::device_reset()
{
	m_pos                = 0;
	m_state              = STATE_IDLE;
	m_clocks_left        = 0;
	m_nibbles_left       = 0;
	m_repeat_count       = 0;
	m_post_drq_state     = STATE_IDLE;
	m_post_drq_clocks    = 0;
	m_req_sample         = 0;
	m_last_sample        = 0;
	m_block_header       = 0;
	m_sample_rate        = 0;
	m_first_valid_header = 0;
	m_offset             = 0;
	m_repeat_offset      = 0;
	m_adpcm_state        = 0;
	m_adpcm_data         = 0;
	m_sample             = 0;
	m_drq                = 0;
}

/************************************************************

    ADPCM sample updater

*************************************************************/

void CUpd7759::update_adpcm(int data)
{
	m_sample += upd775x_step[m_adpcm_state][data];
	m_adpcm_state += upd775x_state_table[data];

	if (m_adpcm_state < 0)
		m_adpcm_state = 0;
	else if (m_adpcm_state > 15)
		m_adpcm_state = 15;
}

/************************************************************

    Master chip state machine
    ACRSynth: stand-alone mode only (m_mode == MODE_STAND_ALONE)

*************************************************************/

void CUpd7759::advance_state()
{
	switch (m_state)
	{
		// Idle state: we stick around here while there's nothing to do
		case STATE_IDLE:
			m_clocks_left = 4;
			break;

		// drop DRQ state: update to the intended state
		case STATE_DROP_DRQ:
			m_drq = 0;

			m_clocks_left = m_post_drq_clocks;
			m_state = m_post_drq_state;
			break;

		// Start state: we begin here as soon as a sample is triggered
		case STATE_START:
			m_req_sample = m_fifo_in;
			m_clocks_left = 70 + m_start_delay;
			m_state = STATE_FIRST_REQ;
			break;

		/* First request state: issue a request for the first byte */
		/* The expected response will be the index of the last sample */
		case STATE_FIRST_REQ:
			m_drq = 1;

			m_clocks_left = 44;
			m_state = STATE_LAST_SAMPLE;
			break;

		/* Last sample state: latch the last sample value and issue a request for the second byte */
		/* The second byte read will be just a dummy */
		case STATE_LAST_SAMPLE:
			m_last_sample = read_byte(0);
			m_drq = 1;

			m_clocks_left = 28;
			m_state = (m_req_sample > m_last_sample) ? STATE_IDLE : STATE_DUMMY1;
			break;

		/* First dummy state: ignore any data here and issue a request for the third byte */
		/* The expected response will be the MSB of the sample address */
		case STATE_DUMMY1:
			m_drq = 1;

			m_clocks_left = 32;
			m_state = STATE_ADDR_MSB;
			break;

		/* Address MSB state: latch the MSB of the sample address and issue a request for the fourth byte */
		/* The expected response will be the LSB of the sample address */
		case STATE_ADDR_MSB:
			m_offset = read_byte(m_req_sample * 2 + 5) << (8 + m_sample_offset_shift);
			m_drq = 1;

			m_clocks_left = 44;
			m_state = STATE_ADDR_LSB;
			break;

		/* Address LSB state: latch the LSB of the sample address and issue a request for the fifth byte */
		/* The expected response will be just a dummy */
		case STATE_ADDR_LSB:
			m_offset |= read_byte(m_req_sample * 2 + 6) << m_sample_offset_shift;
			m_drq = 1;

			m_clocks_left = 36;
			m_state = STATE_DUMMY2;
			break;

		/* Second dummy state: ignore any data here and issue a request for the sixth byte */
		/* The expected response will be the first block header */
		case STATE_DUMMY2:
			m_offset++;
			m_first_valid_header = 0;
			m_drq = 1;

			m_clocks_left = 36;
			m_state = STATE_BLOCK_HEADER;
			break;

		// Block header state: latch the header and issue a request for the first byte afterwards
		case STATE_BLOCK_HEADER:

			if (m_repeat_count)
			{
				m_repeat_count--;
				m_offset = m_repeat_offset;
			}
			m_block_header = read_byte(m_offset++);
			m_drq = 1;

			switch (m_block_header & 0xc0)
			{
				case 0x00:  // silence
					m_clocks_left = 1024 * ((m_block_header & 0x3f) + 1);
					m_state = (m_block_header == 0 && m_first_valid_header) ? STATE_IDLE : STATE_BLOCK_HEADER;
					m_sample = 0;
					m_adpcm_state = 0;
					break;

				case 0x40:  // 256 nibbles
					m_sample_rate = (m_block_header & 0x3f) + 1;
					m_nibbles_left = 256;
					m_clocks_left = 36; // just a guess
					m_state = STATE_NIBBLE_MSN;
					break;

				case 0x80:  // n nibbles
					m_sample_rate = (m_block_header & 0x3f) + 1;
					m_clocks_left = 36; // just a guess
					m_state = STATE_NIBBLE_COUNT;
					break;

				case 0xc0:  // repeat loop
					m_repeat_count = (m_block_header & 7) + 1;
					m_repeat_offset = m_offset;
					m_clocks_left = 36; // just a guess
					m_state = STATE_BLOCK_HEADER;
					break;
			}

			if (m_block_header != 0)
				m_first_valid_header = 1;
			break;

		/* Nibble count state: latch the number of nibbles to play and request another byte */
		/* The expected response will be the first data byte */
		case STATE_NIBBLE_COUNT:
			m_nibbles_left = read_byte(m_offset++) + 1;
			m_drq = 1;

			m_clocks_left = 36; // just a guess
			m_state = STATE_NIBBLE_MSN;
			break;

		/* MSN state: latch the data for this pair of samples and request another byte */
		/* The expected response will be the next sample data or another header */
		case STATE_NIBBLE_MSN:
			m_adpcm_data = read_byte(m_offset++);
			update_adpcm(m_adpcm_data >> 4);
			m_drq = 1;

			m_clocks_left = m_sample_rate * 4;
			if (--m_nibbles_left == 0)
				m_state = STATE_BLOCK_HEADER;
			else
				m_state = STATE_NIBBLE_LSN;
			break;

		// LSN state: process the lower nibble
		case STATE_NIBBLE_LSN:
			update_adpcm(m_adpcm_data & 15);

			m_clocks_left = m_sample_rate * 4;
			if (--m_nibbles_left == 0)
				m_state = STATE_BLOCK_HEADER;
			else
				m_state = STATE_NIBBLE_MSN;
			break;
	}

	if (m_drq)
	{
		m_post_drq_state = m_state;
		m_post_drq_clocks = m_clocks_left - 21;
		m_state = STATE_DROP_DRQ;
		m_clocks_left = 21;
	}
}

/************************************************************

    I/O handlers
    ACRSynth: applied immediately (no scheduler synchronize)

*************************************************************/

void CUpd7759::reset_w(int state)
{
	uint8_t oldreset = m_reset;
	m_reset = (state != 0);

	if (oldreset && !m_reset)
		device_reset();
}

void CUpd7759::start_w(int state)
{
	uint8_t oldstart = m_start;
	m_start = (state != 0);

	if (m_state == STATE_IDLE && oldstart && !m_start && m_reset)
	{
		m_state = STATE_START;
		m_clocks_left = 0; // ACRSynth: leave the idle wait at once (the timer would fire on the next clock)
	}
}

void CUpd7759::port_w(uint8_t data)
{
	m_fifo_in = data;
}

//-------------------------------------------------
//  sound_stream_update - handle a stream update
//  ACRSynth: one output sample, 'step' input clocks (FRAC_BITS) per sample
//-------------------------------------------------

float CUpd7759::render(uint32_t step)
{
	constexpr float sample_scale = 128.0f / 32768.0f;

	if (m_state == STATE_IDLE)
		return 0.0f;

	float sample = float(m_sample) * sample_scale;
	int32_t clocks_left = m_clocks_left;
	uint32_t pos = m_pos;

	pos += step;

	while (pos >= FRAC_ONE)
	{
		int clocks_this_time = pos >> FRAC_BITS;
		if (clocks_this_time > clocks_left)
			clocks_this_time = clocks_left;

		pos -= clocks_this_time * FRAC_ONE;
		clocks_left -= clocks_this_time;

		if (clocks_left <= 0) // ACRSynth: <= (a state may set 0 clocks)
		{
			advance_state();
			if (m_state == STATE_IDLE)
				break;

			clocks_left = m_clocks_left;
			sample = float(m_sample) * sample_scale;
		}
	}

	m_clocks_left = clocks_left;
	m_pos = pos;
	return sample;
}


//**************************************************************************
//  Stream decoders (msm5205.cpp, okim6258.cpp, ymz280b.cpp, k053260.cpp,
//  segapcm.cpp)
//**************************************************************************

// ymz280b.cpp
static constexpr int ymz_index_scale[8] = { 0x0e6, 0x0e6, 0x0e6, 0x0e6, 0x133, 0x199, 0x200, 0x266 };
static int ymz_diff_lookup(int nib)
{
	int value = (nib & 0x07) * 2 + 1;
	return (nib & 0x08) ? -value : value;
}

// k053260.cpp
static const int8_t kadpcm_table[] = {0,1,2,4,8,16,32,64,-128,-64,-32,-16,-8,-4,-2,-1};

CAdpcmStream::CAdpcmStream()
	: m_rom(nullptr),
	  m_rom_size(0),
	  m_position(0),
	  m_end(0),
	  m_format(MSM5205),
	  m_bits(12),
	  m_low_first(false),
	  m_playing(false),
	  m_signal(0),
	  m_step(0),
	  m_output(0)
{
	COkiAdpcmState::compute_tables();
}

void CAdpcmStream::start(const uint8_t *rom, size_t rom_size, uint32_t start, uint32_t end, TFormat format, int bits, bool low_nibble_first)
{
	m_rom = rom;
	m_rom_size = rom_size;
	m_format = format;
	m_bits = bits;
	m_low_first = low_nibble_first;
	m_output = 0;

	if (end > rom_size)
		end = static_cast<uint32_t>(rom_size);

	const bool nibbles = format != K053260_PCM && format != SEGAPCM;
	switch (format)
	{
		case MSM5205:
			// msm5205_device::device_reset()
			m_signal = 0;
			m_step = 0;
			break;
		case MSM6258:
			// okim6258_device::device_reset()
			m_signal = -2;
			m_step = 0;
			break;
		case YMZ280B:
			// ymz280b_device::write_to_register(), key on
			m_signal = 0;
			m_step = 0x7f;
			break;
		case K053260:
		case K053260_PCM:
			// KDSC_Voice::key_on(): playback starts one byte after the start
			// address (the position is pre-incremented)
			start++;
			break;
		default:
			break;
	}

	m_position = nibbles ? start * 2 : start;
	m_end = nibbles ? end * 2 : end;
	m_playing = m_position < m_end;
}

float CAdpcmStream::clock()
{
	if (!m_playing)
		return 0.0f;

	float out = 0.0f;
	const uint8_t data = m_rom[m_format == K053260_PCM || m_format == SEGAPCM ? m_position : m_position / 2];
	const int shift = ((m_position & 1) ^ (m_low_first ? 0 : 1)) << 2;
	const int nibble = (data >> shift) & 15;

	switch (m_format)
	{
		case MSM5205:
		{
			// msm5205_device::update_adpcm()
			// !! MSM5205 has internal 12bit decoding, signal width is 0 to 8191 !!
			int new_signal = m_signal + COkiAdpcmState::diff(m_step, nibble);

			if (new_signal > 2047)
				new_signal = 2047;
			else if (new_signal < -2048)
				new_signal = -2048;

			m_step += COkiAdpcmState::s_index_shift[nibble & 7];

			if (m_step > 48)
				m_step = 48;
			else if (m_step < 0)
				m_step = 0;
			m_signal = new_signal;

			// sound_stream_update(): DAC resolution
			const int dac_mask = (m_bits >= 12) ? 0 : (1 << (12 - m_bits)) - 1;
			out = float(m_signal & ~dac_mask) * (1.0f / 2048.0f);
			break;
		}

		case MSM6258:
		{
			// okim6258_device::clock_adpcm()
			int32_t max = (1 << (m_bits - 1)) - 1;
			int32_t min = -(1 << (m_bits - 1));

			m_signal += COkiAdpcmState::diff(m_step, nibble);

			/* clamp to the maximum */
			if (m_signal > max)
				m_signal = max;
			else if (m_signal < min)
				m_signal = min;

			/* adjust the step size and clamp */
			m_step += COkiAdpcmState::s_index_shift[nibble & 7];
			if (m_step > 48)
				m_step = 48;
			else if (m_step < 0)
				m_step = 0;

			out = float(m_signal) / float(1 << (m_bits - 1));
			break;
		}

		case YMZ280B:
		{
			// ymz280b_device::generate_adpcm(), non-looping
			m_signal += (m_step * ymz_diff_lookup(nibble)) / 8;

			/* clamp to the maximum */
			if (m_signal > 32767)
				m_signal = 32767;
			else if (m_signal < -32768)
				m_signal = -32768;

			/* adjust the step size and clamp */
			m_step = (m_step * ymz_index_scale[nibble & 7]) >> 8;
			if (m_step > 0x6000)
				m_step = 0x6000;
			else if (m_step < 0x7f)
				m_step = 0x7f;

			out = float(m_signal) * (1.0f / 32768.0f);
			break;
		}

		case K053260:
			// KDSC_Voice::play(): low nibble first, s8 accumulator
			m_output = int8_t(m_output + kadpcm_table[nibble]);
			out = float(m_output) * (1.0f / 128.0f);
			break;

		case K053260_PCM:
			m_output = int8_t(data);
			out = float(m_output) * (1.0f / 128.0f);
			break;

		case SEGAPCM:
			// segapcm_base_device::voice_t::tick()
			out = float(int8_t(data - 0x80)) * (1.0f / 128.0f);
			break;

		default:
			break;
	}

	if (++m_position >= m_end)
		m_playing = false;
	return out;
}
