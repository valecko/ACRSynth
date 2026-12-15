# Prevod MAME roland_xp.cpp na samostatnou verzi pro ACRSynth (engine SC-88).
# Pouziti: python -I port_xp.py <mame roland_xp.cpp> <vystup src/synth/sc88/roland_xp.cpp>
# Zdroj: mamedev/mame commit 148ff819fe7d, src/devices/sound/roland_xp.cpp
# Mechanicke upravy (logika cipu zustava beze zmeny):
#  - include a namespace SC88Emu, bez DEFINE_DEVICE_TYPE, device_start (konstruktor),
#    pameti AS_*, disassembleru, sound streamu, save state a debuggeru
#  - device_reset() -> reset(), execute_run()/sound_stream_update() -> run_cycles()
#  - m_wave_cache.read_byte() -> wave_byte() (tabulka 1MB oblasti)
#  - devcb -> ukazatele na funkce s kontextem, LOGMASKED pryc
#  - std::clamp (C++17), bitswap, BIT() nad u64 -> nahrady pro C++14
import sys

src, dst = sys.argv[1], sys.argv[2]
L = open(src, encoding='utf-8').read().split('\n')


def lines(a, b):
    # 1-based, inclusive
    return L[a - 1:b]


def check(n, text):
    if text not in L[n - 1]:
        raise SystemExit('line %d: expected %r, found %r' % (n, text, L[n - 1]))


# kotvy (ochrana proti jine verzi zdroje)
check(94, '#include "emu.h"')
check(116, 'namespace {')
check(176, '} // anonymous namespace')
check(178, 'const roland_xp_device::ramp_pages roland_xp_device::RAMPS[5]')
check(344, 'void roland_xp_device::device_reset()')
check(382, '}')
check(394, 'void roland_xp_device::update_int()')
check(1619, '}')
check(1621, 'void roland_xp_device::execute_run()')

out = []
out += lines(1, 93)
out += [
    '',
    '// ACRSynth: standalone port, see include/synth/sc88/roland_xp.h',
    '#include "synth/sc88/roland_xp.h"',
    '',
    '#include <algorithm>',
    '#include <cmath>',
    '#include <cstdlib>',
    '#include <iterator>',
    '#include <string.h>',
    '',
    'namespace SC88Emu {',
    '',
]
out += lines(116, 184)
out += [
    '',
    '// ACRSynth: device constructor + device_start()',
    'roland_xp_device::roland_xp_device()',
    '\t: m_int_cb(nullptr), m_int_ctx(nullptr)',
    '\t, m_port_out_cb(nullptr), m_port_out_ctx(nullptr)',
    '\t, m_port_a_in_cb(nullptr), m_port_a_in_ctx(nullptr)',
    '\t, m_frame_cb(nullptr), m_frame_ctx(nullptr)',
    '{',
    '\tfor (auto &r : m_wave_region)',
    '\t\tr = nullptr;',
    '\tfor (int i = 0; i <= 256; i++)',
    '\t\tm_exp_table[i] = s32(std::floor(std::pow(2.0, 14.0 + i / 256.0) + 0.5)); // ACRSynth: pow, newlib has no std::exp2',
    '\tm_int_state = false;',
    '\treset();',
    '}',
    '',
]
out += lines(344, 382)
out += ['']
out += lines(394, 1619)
out += [
    '',
    '// ACRSynth: execute_run() + the frame callback, the stream takes the port',
    '// words of every frame (sound_stream_update)',
    'void roland_xp_device::run_cycles(u64 n)',
    '{',
    '\twhile (n--)',
    '\t{',
    '\t\tcycle();',
    '\t\tif (!m_cycle && m_frame_cb)',
    '\t\t\tm_frame_cb(m_frame_ctx, 1);',
    '\t}',
    '}',
    '',
    'unsigned roland_xp_device::running_voices() const',
    '{',
    '\tunsigned count = 0;',
    '\tfor (u64 m = m_run_mask; m; m &= m - 1)',
    '\t\tcount++;',
    '\treturn count;',
    '}',
    '',
    '} // namespace SC88Emu',
    '',
]

s = '\n'.join(out)


def rep(old, new, count=1):
    global s
    n = s.count(old)
    if n != count:
        raise SystemExit('expected %d x %r, found %d' % (count, old, n))
    s = s.replace(old, new)


rep('return bitswap<4>(v, 0, 1, 2, 3);',
    'return ((v & 1) << 3) | ((v & 2) << 1) | ((v & 4) >> 1) | ((v & 8) >> 3);   // ACRSynth: 4-bit reverse')
rep('void roland_xp_device::device_reset()', 'void roland_xp_device::reset()')
rep('std::fill_n(m_regs.get(), 0x2000, 0);', 'std::fill_n(m_regs, 0x2000, 0);')
rep('std::fill_n(m_eram.get(), ERAM_SIZE, 0);', 'std::fill_n(m_eram, ERAM_SIZE, 0);')
rep('\t\tm_int_callback(m_int_state ? ASSERT_LINE : CLEAR_LINE);',
    '\t\tif (m_int_cb)\n\t\t\tm_int_cb(m_int_ctx, m_int_state ? 1 : 0);')
rep('m_wave_cache.read_byte(', 'wave_byte(', 2)
rep('u16 roland_xp_device::read(offs_t offset, u16 mem_mask)', 'u16 roland_xp_device::read(offs_t offset)')
rep('void roland_xp_device::write(offs_t offset, u16 data, u16 mem_mask)', 'void roland_xp_device::write(offs_t offset, u16 data)')
rep('\n\tif (!machine().side_effects_disabled())\n\t\tLOGMASKED(LOG_READ, "%s: read %04x = %04x\\n", machine().describe_context(), address, data);', '')
rep('\telse\n\t\tLOGMASKED(LOG_CTRL, "%s: window write %04x = %04x\\n", machine().describe_context(), address, data);\n', '')
rep('!machine().side_effects_disabled()', 'true', 3)
rep('\t\t\t\tm_stream->set_sample_rate(frame_rate());\n', '')

# zbyle radky LOGMASKED (samostatne prikazy)
s = '\n'.join(x for x in s.split('\n') if 'LOGMASKED(' not in x)

rep('std::clamp<s64>(', 'clamp64(')
rep('std::clamp<s32>(', '(s32)clamp64(')
rep('BIT(cleared, n)', '((cleared >> n) & 1)')
rep('BIT(launched, n)', '((launched >> n) & 1)')
rep('BIT(m_bus_written, word)', '((m_bus_written >> word) & 1)')
rep('(m_port_in_enabled && !m_port_a_in_cb.isunset()) ? wrap24(s32(m_port_a_in_cb(m_strobe_a))) : 0',
    '(m_port_in_enabled && m_port_a_in_cb) ? wrap24(s32(m_port_a_in_cb(m_port_a_in_ctx, m_strobe_a))) : 0')
rep('&& !m_port_out_cb.isunset())\n\t\tm_port_out_cb(port * 2 + half, u32(out));',
    '&& m_port_out_cb)\n\t\tm_port_out_cb(m_port_out_ctx, port * 2 + half, u32(out));')
rep('(m_port_in_enabled && !m_port_b_in_cb.isunset()) ? wrap24(s32(m_port_b_in_cb(half))) : 0',
    '0;   // ACRSynth: SDIB is not connected on the SC-88 (port_b_in_cb unset)')
rep('bool roland_xp_device::at_marker(int n, u32 control, address_step s) const',
    'bool roland_xp_device::at_marker(int n, u32 /*control*/, address_step s) const')
rep('\tif (m_pc >= 0 && m_pc < DSP_SLOTS)\n\t\tdebugger_instruction_hook(m_pc);\n', '')

for bad in ('machine()', 'isunset', 'm_stream', 'debugger', 'util::', 'bitswap', 'std::clamp', 'm_pumped', 'LOG'):
    if bad in s.replace('LOG_', ''):
        raise SystemExit('leftover %r' % bad)

open(dst, 'w', encoding='utf-8', newline='\n').write(s)
print('ok', dst, s.count('\n'), 'lines')
