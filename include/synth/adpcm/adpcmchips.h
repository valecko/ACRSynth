// license:BSD-3-Clause
// copyright-holders:Mirko Buffoni,Aaron Giles,Andrew Gardner,Juergen Buchmueller,Mike Balfour,Howie Cohen,Olivier Galibert,Barry Rodewald,Ernesto Corvi,Alex W. Jackson,Hiromitsu Shioya
/***************************************************************************

    adpcmchips.h

    ACRSynth: ADPCM / PCM sample chips ported from MAME (commit 148ff819)
    without the MAME device framework (device_t, sound_stream,
    device_rom_interface):

      - oki_adpcm_state  (sound/okiadpcm.cpp)  -> COkiAdpcmState
      - okim6295_device  (sound/okim6295.cpp)  -> COkim6295
      - upd775x_device   (sound/upd7759.cpp)   -> CUpd7759 (stand-alone mode)
      - msm5205_device, okim6258_device, ymz280b_device, k053260_device,
        segapcm_device -> CAdpcmStream (the per-sample decoders only; the
        sample addresses come from a list instead of the host CPU)

    ACRSynth: every chip produces one sample per call at its own rate; the
    engine (adpcmcore.cpp) resamples to the output rate. ROM reads are
    bounds-checked against the loaded ROM instead of a memory map.

***************************************************************************/

#ifndef _adpcmchips_h
#define _adpcmchips_h

#include <cstddef>
#include <cstdint>

// ======================> COkiAdpcmState

// OKI ADPCM decoder (MSM5205 / MSM6295 / MSM6258), sound/okiadpcm.h
class COkiAdpcmState
{
public:
	COkiAdpcmState() { compute_tables(); reset(); }

	void reset();
	int16_t clock(uint8_t nibble);
	int16_t output() const { return m_signal; }

	int32_t   m_signal;
	int32_t   m_step;

	// ACRSynth: shared by the MSM5205 / MSM6258 stream decoders
	static int diff(int step, int nibble) { return s_diff_lookup[step * 16 + (nibble & 15)]; }
	static const int8_t s_index_shift[8];
	static void compute_tables();

private:
	static int s_diff_lookup[49*16];
	static bool s_tables_computed;
};


// ======================> COkim6295

// OKI MSM6295: four ADPCM voices, phrase table (8 bytes per phrase) at the
// start of the ROM, 18-bit addresses (256 KB window)
class COkim6295
{
public:
	static constexpr int OKIM6295_VOICES = 4;
	static constexpr uint32_t ADDRESS_SPACE = 0x40000;

	COkim6295();

	// ACRSynth: ROM window instead of device_rom_interface (bank = window offset)
	void set_rom(const uint8_t *rom, size_t size, size_t bank_offset);
	void reset();

	// command / status registers as seen by the host CPU
	void write(uint8_t command);
	uint8_t read() const;

	// ACRSynth: one output sample of a single voice at the chip rate,
	// normalized to +-1 (signal * volume / 2048); 0 when the voice is idle
	float clock_voice(int voicenum);
	bool playing(int voicenum) const { return m_voice[voicenum].m_playing; }

	// phrase table entry (start/stop byte addresses); false if invalid
	bool phrase(int number, uint32_t &start, uint32_t &stop) const;

	// chip rate from the master clock and pin 7 (high = /132, low = /165)
	static double sample_rate(uint32_t clock, bool pin7_high) { return double(clock) / (pin7_high ? 132 : 165); }

	// volume table (9 steps of ~3 dB, the rest silent)
	static const float s_volume_table[16];

private:
	struct okim_voice
	{
		okim_voice();

		COkiAdpcmState m_adpcm;   // current ADPCM state
		bool        m_playing;
		uint32_t    m_base_offset; // pointer to the base memory location
		uint32_t    m_sample;     // current sample number
		uint32_t    m_count;      // total samples to play
		float       m_volume;     // output volume
	};

	uint8_t read_byte(uint32_t offset) const;

	okim_voice m_voice[OKIM6295_VOICES];
	int32_t m_command;
	const uint8_t *m_rom;
	size_t m_rom_size;
	size_t m_bank_offset;
};


// ======================> CUpd7759

// NEC uPD7759 ADPCM speech processor in stand-alone (master) mode: sample
// table in the ROM header ("nn 5a a5 69 55" + 16-bit offsets), 17-bit
// addresses (128 KB window), sample rate set by the block headers
class CUpd7759
{
public:
	static constexpr uint32_t ADDRESS_SPACE = 0x20000;

	CUpd7759();

	// ACRSynth: ROM window instead of device_rom_interface
	void set_rom(const uint8_t *rom, size_t size, size_t bank_offset);

	void device_reset();

	// pins
	void reset_w(int state);
	void start_w(int state);
	void port_w(uint8_t data);
	int busy_r() const { return m_state == STATE_IDLE; }

	// ACRSynth: advance by 'step' input clocks (FRAC_BITS fixed point) and
	// return the DAC output normalized to about +-1 (sample * 128 / 32768),
	// sound_stream_update() for a single output sample
	float render(uint32_t step);

	// number of the last sample in the ROM header, -1 if no valid header
	int last_sample() const;

	static constexpr int FRAC_BITS = 20;
	static constexpr uint32_t FRAC_ONE = 1 << FRAC_BITS;

private:
	// chip states
	enum
	{
		STATE_IDLE,
		STATE_DROP_DRQ,
		STATE_START,
		STATE_FIRST_REQ,
		STATE_LAST_SAMPLE,
		STATE_DUMMY1,
		STATE_ADDR_MSB,
		STATE_ADDR_LSB,
		STATE_DUMMY2,
		STATE_BLOCK_HEADER,
		STATE_NIBBLE_COUNT,
		STATE_NIBBLE_MSN,
		STATE_NIBBLE_LSN
	};

	void update_adpcm(int data);
	void advance_state();
	uint8_t read_byte(uint32_t offset) const;

	// internal clock to output sample rate mapping
	uint32_t    m_pos;                 // current output sample position

	// I/O lines
	uint8_t     m_fifo_in;             // last data written to the sound chip
	uint8_t     m_reset;               // current state of the RESET line
	uint8_t     m_start;               // current state of the START line
	uint8_t     m_drq;                 // current state of the DRQ line

	// internal state machine
	int8_t      m_state;               // current overall chip state
	int32_t     m_clocks_left;         // number of clocks left in this state
	uint16_t    m_nibbles_left;        // number of ADPCM nibbles left to process
	uint8_t     m_repeat_count;        // number of repeats remaining in current repeat block
	int8_t      m_post_drq_state;      // state we will be in after the DRQ line is dropped
	int32_t     m_post_drq_clocks;     // clocks that will be left after the DRQ line is dropped
	uint8_t     m_req_sample;          // requested sample number
	uint8_t     m_last_sample;         // last sample number available
	uint8_t     m_block_header;        // header byte
	uint8_t     m_sample_rate;         // number of UPD clocks per ADPCM nibble
	uint8_t     m_first_valid_header;  // did we get our first valid header yet?
	uint32_t    m_offset;              // current ROM offset
	uint32_t    m_repeat_offset;       // current ROM repeat offset
	uint32_t    m_start_delay;

	// ADPCM processing
	int8_t      m_adpcm_state;         // ADPCM state index
	uint8_t     m_adpcm_data;          // current byte of ADPCM data
	int16_t     m_sample;              // current sample value

	int         m_sample_offset_shift;

	const uint8_t *m_rom;
	size_t m_rom_size;
	size_t m_bank_offset;
};


// ======================> CAdpcmStream

// Decoders of chips without a sample table (the host CPU sets start and end):
// one sample from ROM [start, end) per clock() call
class CAdpcmStream
{
public:
	enum TFormat
	{
		MSM5205,      // OKI ADPCM, 12-bit decode, 10-bit DAC (msm5205.cpp)
		MSM6258,      // OKI ADPCM, 10/12-bit clamp (okim6258.cpp)
		YMZ280B,      // Yamaha ADPCM (ymz280b.cpp, generate_adpcm)
		K053260,      // Konami KADPCM (k053260.cpp, KDSC_Voice::play)
		K053260_PCM,  // Konami 8-bit signed PCM
		SEGAPCM,      // Sega 8-bit unsigned PCM (segapcm.cpp)
		NumFormats
	};

	CAdpcmStream();

	// start/end are byte addresses; bits = DAC / clamp width for MSM5205 / MSM6258,
	// low_nibble_first for the OKI formats (MSM6258 and K053260 read the low
	// nibble first, MSM6295 / YMZ280B the high one; MSM5205 depends on the board)
	void start(const uint8_t *rom, size_t rom_size, uint32_t start, uint32_t end, TFormat format, int bits, bool low_nibble_first);
	void stop() { m_playing = false; }
	bool playing() const { return m_playing; }

	// one sample at the chip rate, normalized to +-1
	float clock();

private:
	const uint8_t *m_rom;
	size_t m_rom_size;
	uint32_t m_position;   // nibble or byte position
	uint32_t m_end;        // end in the same units
	TFormat m_format;
	int m_bits;
	bool m_low_first;
	bool m_playing;

	int32_t m_signal;
	int32_t m_step;
	int8_t m_output;       // K053260 accumulator (s8, wraps like the chip)
};

#endif
