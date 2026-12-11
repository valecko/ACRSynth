# Vytvoří src/synth/tg100/tg100sound.cpp z MAME gew.cpp, multipcm.cpp a ym3413.cpp
# (commit 148ff819). Převzaté funkce se kopírují beze změny kromě mechanických náhrad
# (název třídy, std::clamp -> clamp_val kvůli C++14, pevná pole místo unique_ptr,
# bez m_stream->update() a logování); vlastní části (start, generate, frame) jsou
# zde jako text. Spuštění:
#   C:\ProgramData\anaconda3\python.exe -I tests\tg100\port_sound.py
import os
import re

ROOT = os.path.normpath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..'))
MAME = os.path.join(ROOT, 'archive', 'src', 'mame', 'mame-148ff819fe7d13dde7a208f65566f4e747b5f3c5',
                    'src', 'devices', 'sound')
OUT = os.path.join(ROOT, 'src', 'synth', 'tg100', 'tg100sound.cpp')


def lines(name):
    with open(os.path.join(MAME, name), encoding='utf-8') as f:
        return f.read().split('\n')


def func(src, start_pat):
    """Vrátí funkci (nebo tabulku) začínající řádkem s start_pat až po uzavírací '}' na začátku řádku."""
    for i, l in enumerate(src):
        if l.startswith(start_pat):
            out = []
            for j in range(i, len(src)):
                out.append(src[j])
                if src[j].startswith('}'):
                    return out
    raise SystemExit('not found: ' + start_pat)


def fix(text):
    text = text.replace('gew_pcm_device::', 'gew8_device::')
    text = text.replace('multipcm_device::', 'gew8_device::')
    text = text.replace('std::clamp', 'clamp_val')
    text = re.sub(r'\n\tm_stream->update\(\);', '', text)
    text = re.sub(r'\n#if MULTIPCM_LOG_SAMPLES\n\tdump_sample\(slot\);\n#endif', '', text)
    # LOG nahradit prázdným blokem, ne smazat: pod if/else by jinak spadl další příkaz
    # (cd_w by pak spouštěl command() jen u neznámé hlavičky a DSP by mlčel)
    text = re.sub(r'(\n\s*)LOG(MASKED)?\(.*\);', r'\1{ } // ACRSynth: MAME only logs here', text)
    text = re.sub(r'\n\t+m_[a-z_]+(\[table\])? = make_unique_clear<int32_t\[\]>\(256\);', '', text)
    text = text.replace('.get()', '')
    text = text.replace('offs_t offset', 'uint32_t offset')
    return text


gew = lines('gew.cpp')
mpcm = lines('multipcm.cpp')
ym = lines('ym3413.cpp')

parts = []
for p in ['const double gew_pcm_device::BASE_TIMES', 'void gew_pcm_device::retrigger_sample',
          'void  gew_pcm_device::update_step', 'void gew_pcm_device::envelope_generator_init',
          'int32_t gew_pcm_device::envelope_generator_update', 'uint32_t gew_pcm_device::get_rate',
          'void gew_pcm_device::envelope_generator_calc', 'const float gew_pcm_device::LFO_FREQ',
          'const float gew_pcm_device::PHASE_SCALE_LIMIT', 'const float gew_pcm_device::AMPLITUDE_SCALE_LIMIT',
          'const uint8_t gew_pcm_device::DSP_SEND_LEVEL', 'void gew_pcm_device::lfo_init',
          'uint32_t gew_pcm_device::value_to_fixed', 'int32_t gew_pcm_device::pitch_lfo_step',
          'int32_t gew_pcm_device::amplitude_lfo_step', 'void gew_pcm_device::lfo_compute_step']:
    parts.append('\n'.join(func(gew, p)))
gew_body = fix('\n\n'.join(parts))

# device_start(): tabulky bez alokace streamu a save state
start = func(gew, 'void gew_pcm_device::device_start')
start_txt = '\n'.join(start)
start_txt = start_txt[start_txt.index('\t// Volume + pan table'):start_txt.index('\t// Slots')]
start_txt = re.sub(r'\n?\tm_[a-z_]+ = make_unique_clear<u?int32_t\[\]>\(0x[0-9a-f]+\);\n', '\n', start_txt)
start_txt = re.sub(r'\n\tm_total_level_steps = make_unique_clear<int32_t\[\]>\(2\);', '', start_txt)
start_txt = fix(start_txt)

# zpracování vzorku z sound_stream_update() (tělo smyčky přes hlasy)
upd = '\n'.join(func(gew, 'void gew_pcm_device::sound_stream_update'))
a = upd.index('\t\tfor (int32_t sl = 0; sl < m_voices; ++sl)')
b = upd.index('\t\tstream.put_int_clamp(0, i, smpl, 32768);')
voice_loop = fix(upd[a:b].replace('m_voices', 'int32_t(VOICES)'))

mp_parts = []
for p in ['const int32_t multipcm_device::VALUE_TO_CHANNEL', 'void multipcm_device::init_sample',
          'void multipcm_device::write_slot', 'void multipcm_device::write(']:
    mp_parts.append('\n'.join(func(mpcm, p)))
mp_body = fix('\n\n'.join(mp_parts)).replace(
    '\t\t\tif (m_address < 11)\n\t\t\t\twrite_slot(m_slots[m_cur_slot], m_address, data);\n\t\t\telse\n',
    '\t\t\t// ACRSynth: slot numbers 7, 15, 23 and 31 do not exist (VALUE_TO_CHANNEL -1),\n'
    '\t\t\t// MAME would write before m_slots\n'
    '\t\t\tif (m_address < 11 && m_cur_slot < VOICES)\n\t\t\t\twrite_slot(m_slots[m_cur_slot], m_address, data);\n').replace(
    '\t\t\t\twrite_slot(m_slots[m_cur_slot], m_address, data);\n\t\t\t\t{ } // ACRSynth: MAME only logs here\n',
    '\t\t\t\twrite_slot(m_slots[m_cur_slot], m_address, data);\n').replace('\t\t\tm_dsp_cd_cb(data);', '\t\t\tif (m_dsp_cd_cb)\n\t\t\t\tm_dsp_cd_cb(m_dsp_cd_ctx, data);')

ym_parts = []
for p in ['void ym3413_device::device_reset', 'void ym3413_device::cd_w', 'void ym3413_device::command',
          's16 ym3413_device::export_acc', 'void ym3413_device::run_frame']:
    ym_parts.append('\n'.join(func(ym, p)))
ym_body = fix('\n\n'.join(ym_parts)).replace('ym3413_device::device_reset()', 'ym3413_device::reset()')
ym_body = ym_body.replace('\tm_cd_count = 0;\n', '\tm_cd_count = 0;\n\tstd::fill(std::begin(m_ram), std::end(m_ram), 0);\n', 1)
ym_body = ym_body.replace('\t\tcommand(m_cd_buf[2], m_cd_buf[3]);\n', '\t\tcommand(m_cd_buf[2], m_cd_buf[3]);\n\t\tm_commands++; // ACRSynth: diagnostics\n', 1)

out = '''// license:BSD-3-Clause
// copyright-holders:Miguel Angel Horna, superctr
/***************************************************************************
    Yamaha YMW258-F (GEW8, MultiPCM) and YM3413 (LDSP), engine TG100

    ACRSynth: generated by tests/tg100/port_sound.py from MAME commit
    148ff819fe7d src/devices/sound/gew.cpp, multipcm.cpp and ym3413.cpp.
    The MAME functions are unchanged except for mechanical replacements
    (class name, std::clamp -> clamp_val for C++14, fixed arrays instead
    of unique_ptr, no stream update or logging); start(), generate() and
    frame() replace the MAME device / stream glue. Do not edit by hand.
***************************************************************************/

#include "synth/tg100/tg100sound.h"
#include "synth/tg100/h8500core.h"

#include <math.h>
#include <algorithm>
#include <iterator>

namespace TG100Emu {

template <typename T> static inline T clamp_val(T v, T lo, T hi) { return v < lo ? lo : (hi < v ? hi : v); }

/*******************************
        ENVELOPE SECTION
*******************************/

// Times are based on a 44100Hz timebase. It's adjusted to the actual sampling rate on startup

''' + gew_body + '''

/* GEW8 device (gew_pcm_device + multipcm_device) */

gew8_device::gew8_device() :
	m_rom(nullptr),
	m_rom_mask(0),
	m_dsp_cd_cb(nullptr),
	m_dsp_cd_ctx(nullptr),
	m_rate(0),
	m_cur_slot(0),
	m_address(0)
{
}

// ACRSynth: device_start() without the stream, multipcm clock divider 224
void gew8_device::start(uint32_t clock)
{
	m_rate = (float)clock / 224;

''' + start_txt + '''	lfo_init();
}

void gew8_device::reset()
{
	for (auto &slot : m_slots)
		slot = slot_t();
	m_cur_slot = 0;
	m_address = 0;
}

unsigned gew8_device::playing_voices() const
{
	unsigned n = 0;
	for (const auto &slot : m_slots)
		if (slot.m_playing)
			n++;
	return n;
}

// ACRSynth: sound_stream_update() with put_int_clamp(x, 32768) as integer clamp
void gew8_device::generate(int32_t *out, unsigned n)
{
	for (unsigned i = 0; i < n; ++i)
	{
		int32_t smpl = 0;
		int32_t smpr = 0;
		int32_t send = 0;
''' + voice_loop + '''		out[3 * i + 0] = clamp_val<int32_t>(smpl, -32768, 32768);
		out[3 * i + 1] = clamp_val<int32_t>(smpr, -32768, 32768);
		out[3 * i + 2] = clamp_val<int32_t>(send, -32768, 32768);
	}
}

''' + mp_body + '''

/* YM3413 */

''' + ym_body + '''

// ACRSynth: sound_stream_update() for one frame; the inputs come from the
// GEW8 stream (put_int_clamp(x, 32768) / 32768 * 32768, lround is exact)
void ym3413_device::frame(int32_t in_l, int32_t in_r, int32_t &out_l, int32_t &out_r)
{
	run_frame(int16_t(clamp_val<int32_t>(in_l, -0x8000, 0x7fff)), int16_t(clamp_val<int32_t>(in_r, -0x8000, 0x7fff)));

	const int32_t gain = (((m_level >> 2) & 7) | 8) << (m_level >> 5);
	out_l = clamp_val<int32_t>((m_out[0] * gain) >> 11, -32768, 32768);
	out_r = clamp_val<int32_t>((m_out[1] * gain) >> 11, -32768, 32768);
}

} // namespace TG100Emu
'''

with open(OUT, 'w', encoding='utf-8', newline='\n') as f:
    f.write(out)
print('written', OUT, out.count('\n'), 'lines')
