# Prevod MAME roland_lsp.cpp na samostatnou verzi pro ACRSynth (engine SC-88, model SC-88Pro).
# Pouziti: python -I port_lsp.py <mame roland_lsp.cpp> <vystup src/synth/sc88/roland_lsp.cpp>
# Zdroj: mamedev/mame commit 148ff819fe7d, src/devices/sound/roland_lsp.cpp
# Mechanicke upravy (logika cipu beze zmeny): include a namespace SC88Emu, bez device
# frameworku, adresniho prostoru, disassembleru, save state a debuggeru;
# device_reset() -> reset(), run_once() bez execute_run(), LOGMASKED pryc.
import sys

src, dst = sys.argv[1], sys.argv[2]
L = open(src, encoding='utf-8').read().split('\n')

def check(n, text):
    if text not in L[n - 1]:
        raise SystemExit('line %d: expected %r, found %r' % (n, text, L[n - 1]))

check(43, '#include "emu.h"')
check(58, 'namespace {')
check(65, '} // anonymous namespace')
check(134, 'void roland_lsp_device::device_reset()')
check(169, '}')
check(171, 'roland_lsp_device::instruction roland_lsp_device::decode')
check(462, '}')

out = L[0:42] + [
    '',
    '// ACRSynth: standalone port, see include/synth/sc88/roland_lsp.h',
    '#include "synth/sc88/roland_lsp.h"',
    '',
    '#include <algorithm>',
    '#include <cstdlib>',
    '#include <iterator>',
    '',
    'namespace SC88Emu {',
    '',
] + L[57:65] + [''] + L[133:169] + [''] + L[170:462] + [
    '',
    '// ACRSynth: run_once() without the scheduler (execute_run() steps while running)',
    'void roland_lsp_device::run_once()',
    '{',
    '\tfor (int n = 0; m_running && n < PROGRAM_SIZE; n++)',
    '\t{',
    '\t\tstep();',
    '\t\tif (!m_slot)',
    '\t\t\tbreak;',
    '\t}',
    '}',
    '',
    '} // namespace SC88Emu',
    '',
]
s = '\n'.join(x for x in out if 'LOGMASKED(' not in x)

def rep(old, new, count=1):
    global s
    n = s.count(old)
    if n != count:
        raise SystemExit('expected %d x %r, found %d' % (count, old, n))
    s = s.replace(old, new)

rep('void roland_lsp_device::device_reset()', 'void roland_lsp_device::reset()')
rep('std::fill_n(m_eram.get(), ERAM_SIZE, 0);', 'std::fill_n(m_eram, ERAM_SIZE, 0);')
for bad in ('machine()', 'debugger_', 'util::', 'make_unique', 'LOG'):
    if bad in s:
        raise SystemExit('leftover %r' % bad)
open(dst, 'w', encoding='utf-8', newline='\n').write(s)
print('ok', dst, s.count('\n'), 'lines')
