// license:BSD-3-Clause
// copyright-holders:R. Belmont, AJR, Olivier Galibert, Aaron Giles

/***************************************************************************
    Yamaha TG100 AWM tone generator (Hitachi H8/520 + Yamaha YMW258-F GEW8
    + YM3413 LDSP), engine TG100

    ACRSynth: standalone port of MAME (mamedev/mame commit 148ff819fe7d)
      src/devices/cpu/h8500/h8520.cpp          (R. Belmont, AJR)
      src/devices/cpu/h8500/h8500_intc.cpp     (H8/520 part)
      src/devices/cpu/h8500/h8500_frt.cpp      (R. Belmont) on top of
      src/devices/cpu/h8/h8_timer16.cpp        (channel, Olivier Galibert)
      src/devices/cpu/h8/h8_timer8.cpp, h8_sci.cpp (registers, byte
                                                receiver), h8_adc.cpp (3337),
                                                h8_port.cpp
      src/devices/machine/eepromser.cpp, eeprom.cpp (93C46, Aaron Giles)
      src/mame/yamaha/tg100.cpp                (machine, R. Belmont,
                                                superctr)
    with the H8/500 core and peripherals from include/synth/h8500/ and the
    sound chips from include/synth/tg100/tg100sound.h.

    Removed: the MAME device / scheduler / address space / save state /
    debugger framework, the bit level serial receiver and transmitter (MIDI
    bytes are delivered to the SCI with the MIDI byte time, transmitted
    bytes are dropped), the watchdog (its registers are not mapped in MAME
    either), the HD44780 LCD (replaced by a stub that is never busy and
    keeps the text) and the buttons (never pressed). The EEPROM starts
    blank at every reset. Everything runs in one thread: the host calls
    run_until() with a target CPU cycle, the sound chips are brought up to
    date lazily before every register access and at the end of a run.
    Written for C++14.
***************************************************************************/

#ifndef ACRSYNTH_TG100EMU_H
#define ACRSYNTH_TG100EMU_H

#include "synth/h8500/h8500periph.h"
#include "synth/tg100/tg100sound.h"

namespace TG100Emu {

using namespace H8500Emu;

// ACRSynth: the peripherals are shared with the SC-88 (include/synth/h8500/h8500periph.h)
typedef h8500_intc tg_intc;
typedef h8500_adc tg_adc;
typedef h8500_frt tg_frt;
typedef h8500_timer8 tg_timer8;
typedef h8500_sci tg_sci;

class tg100_device;

/* serial EEPROM 93C46, 64 x 16 bits (eeprom_serial_93cxx_device) */
class tg_eeprom {
public:
	explicit tg_eeprom(tg100_device *cpu) : m_cpu(cpu) {}
	void reset();   // ACRSynth: device_start() + device_reset(), blank contents

	void cs_write(int state);
	void clk_write(int state);
	void di_write(int state) { m_di_state = state & 1; }
	int do_read() const;

	const u16 *data() const { return m_data; }
	unsigned writes() const { return m_writes; }

private:
	enum state_t {
		STATE_IN_RESET,
		STATE_WAIT_FOR_START_BIT,
		STATE_WAIT_FOR_COMMAND,
		STATE_READING_DATA,
		STATE_WAIT_FOR_DATA,
		STATE_WAIT_FOR_COMPLETION
	};
	enum command_t {
		COMMAND_INVALID,
		COMMAND_READ,
		COMMAND_WRITE,
		COMMAND_ERASE,
		COMMAND_LOCK,
		COMMAND_UNLOCK,
		COMMAND_WRITEALL,
		COMMAND_ERASEALL
	};
	enum event_t {
		EVENT_CS_RISING_EDGE = 1 << 0,
		EVENT_CS_FALLING_EDGE = 1 << 1,
		EVENT_CLK_RISING_EDGE = 1 << 2,
		EVENT_CLK_FALLING_EDGE = 1 << 3
	};
	static constexpr int m_address_bits = 6;
	static constexpr int m_data_bits = 16;

	tg100_device *m_cpu;
	u16 m_data[1 << m_address_bits];
	u64 m_completion_time;
	state_t m_state;
	int m_cs_state, m_clk_state, m_di_state;
	u64 m_last_cs_rising_edge_time;
	bool m_locked;
	u32 m_bits_accum, m_command_address_accum;
	command_t m_command;
	u32 m_address, m_shift_register;
	unsigned m_writes;

	bool ready() const;
	void handle_event(event_t event);
	void execute_command();
	void execute_write_command();
	void parse_command_and_address();
	void write(u32 address, u16 data, u64 time);
};

/* HD6435208 (H8/520) with the TG100 memory map */
class tg100_device : public h8500_mcu {
public:
	static constexpr u32 FW_SIZE = 0x20000;
	static constexpr u32 WAVE_SIZE = 0x200000;
	static constexpr u32 CLOCK = 10000000;   // 20 MHz XTAL, cycles = clock / 2

	// ACRSynth: fw = 128 KB program ROM, wave = 2 MB sample ROM; both must
	// stay valid while the device is used
	tg100_device(const u8 *fw, const u8 *wave);

	void reset();

	// ACRSynth: run the CPU up to the given total cycle and bring the
	// sound output up to date
	void run_until(u64 target_cycle);

	// ACRSynth: sound output since the last take_samples(), interleaved
	// stereo at sample_rate() (about 41964 Hz), GEW8 + LDSP mix, 16-bit
	// range per chip (the sum may exceed it); the buffer holds MAX_SAMPLES
	// frames, run_until() must not be asked for more than that
	static constexpr unsigned MAX_SAMPLES = 4096;
	static double sample_rate() { return 9400000.0 / 224.0; }
	const s32 *samples() const { return m_snd_buf; }
	unsigned sample_count() const { return m_snd_count; }
	void take_samples() { m_snd_count = 0; }
	// ACRSynth: run until n more samples are available
	void run_samples(unsigned n)
	{
		run_until(((m_snd_samples + n) * SND_DEN + SND_NUM - 1) / SND_NUM);
	}

	tg_sci &midi_sci() { return m_sci1; }
	const gew8_device &gew() const { return m_gew; }
	const ym3413_device &ldsp() const { return m_ldsp; }
	const tg_eeprom &eeprom() const { return m_eeprom; }

	// ACRSynth: LCD text (1 x 16 characters wired as 2 x 8, HD44780 DDRAM)
	const char *lcd_text() const { return m_lcd_text; }

	// ACRSynth: diagnostics (unhandled accesses, peak of the GEW8 effect send
	// and of the LDSP output since reset)
	unsigned unmapped_accesses() const { return m_unmapped; }
	s32 send_peak() const { return m_send_peak; }
	s32 dsp_peak() const { return m_dsp_peak; }
	u32 last_unmapped() const { return m_unmapped_adr; }

protected:
	u8 program_read8(u32 adr) override;
	void program_write8(u32 adr, u8 data) override;
	u16 program_read16(u32 adr) override;
	void program_write16(u32 adr, u16 data) override;

	void update_irq_filter() override;
	void interrupt_taken() override;
	void internal_update(u64 current_time) override;
	void notify_standby(int state) override;
	void irq_setup() override;

private:
	// sound samples per CPU cycle = SND_NUM / SND_DEN (9.4 MHz / 224 / 10 MHz)
	static constexpr u64 SND_NUM = 47;
	static constexpr u64 SND_DEN = 11200;

	const u8 *m_fw;
	u8 m_ram[0x8000];       // HM65256 PSRAM at 0xc0000
	u8 m_iram[0x200];       // on-chip RAM 0xfd80-0xff7f

	/* I/O ports 1-7 (h8_port_device), index = port number - 1 */
	enum { PORT_COUNT = 7 };
	u8 m_port_ddr[PORT_COUNT], m_port_dr[PORT_COUNT], m_port_mask[PORT_COUNT];
	u16 m_port_last[PORT_COUNT];

	/* LCD stub (hd44780_device) */
	u8 m_lcd_ddram[0x80];
	u8 m_lcd_ac;
	bool m_lcd_cg;          // address counter points to CGRAM
	char m_lcd_text[17];

	unsigned m_unmapped;
	u32 m_unmapped_adr;
	s32 m_send_peak, m_dsp_peak;

	tg_intc m_intc;
	tg_adc m_adc;
	tg_frt m_frt1, m_frt2;
	tg_timer8 m_tmr;
	tg_sci m_sci0, m_sci1;
	tg_eeprom m_eeprom;
	gew8_device m_gew;
	ym3413_device m_ldsp;

	s32 m_snd_buf[MAX_SAMPLES * 2];
	unsigned m_snd_count;
	u64 m_snd_samples;      // samples generated since reset

	void sound_update();
	void sound_generate(s32 *out, unsigned n);

	u8 io_read8(u32 adr);
	void io_write8(u32 adr, u8 data);

	u8 port_r(int port);
	void port_dr_w(int port, u8 data);
	void port_ddr_w(int port, u8 data);
	void port_output(int port);
	u8 machine_port_r(int port);
	void machine_port_w(int port, u8 data);
	u16 machine_adc_r(int channel) override;

	void lcd_write(bool rs, u8 data);
	u8 lcd_read(bool rs);
};

} // namespace TG100Emu

#endif // ACRSYNTH_TG100EMU_H
