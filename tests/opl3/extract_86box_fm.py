# -*- coding: utf-8 -*-
"""
Vyjme jádra čipů Nuked CQM a ESFMu z archivu 86Boxu (commit 397e850f) do
src/synth/opl3/cqm a src/synth/opl3/esfmu (převzatý kód enginu OPL3).

ESFMu se kopíruje beze změny. Nuked CQM jen bez ovladače 86Boxu (device, porty,
časovače, snd_worker): v .c zůstane jádro do CQM_GenerateStreamResampled, v .h
jen typy a funkce jádra. Úpravy jsou označené komentářem "ACRSynth:".

Použití (z kořene projektu):
  C:\\ProgramData\\anaconda3\\python.exe -I tests\\opl3\\extract_86box_fm.py
"""
import os
import sys
import zipfile

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), '..', '..'))
SHA = '397e850f8360f6b9fbadfc4f6ec2ebe85a61a1ab'
ZIP = os.path.join(ROOT, 'archive', 'src', '86box', '86Box-%s.zip' % SHA)
PREFIX = '86Box-%s/' % SHA


def read(z, name):
    return z.read(PREFIX + name).decode('ascii')


def write(path, text):
    path = os.path.join(ROOT, path)
    os.makedirs(os.path.dirname(path), exist_ok=True)
    with open(path, 'w', newline='\n', encoding='ascii') as f:
        f.write(text)
    print('wrote', os.path.relpath(path, ROOT), len(text))


def replace_once(text, old, new):
    if text.count(old) != 1:
        sys.exit('pattern not found exactly once: %r' % old[:60])
    return text.replace(old, new)


def main():
    z = zipfile.ZipFile(ZIP)

    # --- ESFMu: beze změny ---
    for name in ('esfm.c', 'esfm.h', 'esfm_registers.c'):
        write('src/synth/opl3/esfmu/' + name, read(z, 'src/sound/esfmu/' + name))

    # --- Nuked CQM: .c jen jádro ---
    c = read(z, 'src/sound/snd_cqm_nuked.c')
    c = replace_once(c,
        '#define HAVE_STDARG_H\n'
        '#include <86box/86box.h>\n'
        '#include <86box/sound.h>\n'
        '#include "cpu.h"\n'
        '#include <86box/timer.h>\n'
        '#include <86box/device.h>\n'
        '#include <86box/video.h>\n'
        '#include <86box/snd_opl.h>\n'
        '#include <86box/snd_cqm_nuked.h>\n'
        '#include <86box/snd_worker.h>\n',
        '/* ACRSynth: chip core only, without the 86Box device/timer/worker headers. */\n'
        '#include "snd_cqm_nuked.h"\n')
    c = replace_once(c, '/* How often the emulation thread lets the worker render up to now. */\n'
                        '#define CQM_ADVANCE_US 1000.0\n\n', '')
    cut = c.index('#define CQM_CLOCK')
    c = c[:cut].rstrip('\n') + '\n\n/* ACRSynth: the 86Box driver (ports, timers, snd_worker) that followed here is not used. */\n'
    write('src/synth/opl3/cqm/snd_cqm_nuked.c', c)

    # --- Nuked CQM: .h bez struktury ovladače ---
    h = read(z, 'src/include/86box/snd_cqm_nuked.h')
    start = h.index('typedef struct {\n    cqm_t    cqm;')
    end = h.index('void CQM_Reset(')
    h = h[:start] + '/* ACRSynth: the 86Box driver structure and its flags are not used. */\n\n' + h[end:]
    write('src/synth/opl3/cqm/snd_cqm_nuked.h', h)


if __name__ == '__main__':
    main()
