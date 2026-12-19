# -*- coding: utf-8 -*-
"""
Vyjme emulaci čipu EMU8000 (Sound Blaster AWE32/AWE64) z archivu 86Boxu
(commit 397e850f) do src/synth/awe32/emu8k (převzatý kód enginu AWE32).

Kód čipu zůstává až na jeden patch beze změny. Nahradí se blok hlaviček 86Boxu
(device, io, rom, timer, snd_worker ...) jednou hlavičkou emu8k_port.h z ACRSynth, která
dodá konstanty a prázdné náhrady funkcí ovladače. Ty se v ACRSynth nevolají:
čip se nepřipojuje na porty (emu_addr = 0), ROM nahrává CAwe32Core a výstup se
počítá v jednom vlákně (emu8k_use_worker se nevolá). snd_emu8k.h se kopíruje
beze změny, snd_emu8k_trace.c ani awe32_trace.h se nepoužívají.

Patch (komentář „ACRSynth:“): filtr Chamberlin počítá v každém vzorku a hlasu
pow, sin a log2 (na Pi 3 neúnosné pro 32 hlasů). Koeficienty F a 1/Q se proto
berou z tabulky po 1/256 oktávy (lineární interpolace), spočítané stejnými
vzorci při emu8k_init. Odchylka mezní frekvence < 0,1 centu.

Použití (z kořene projektu):
  C:\\ProgramData\\anaconda3\\python.exe -I tests\\awe32\\extract_86box_emu8k.py
"""
import os
import sys
import zipfile

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), '..', '..'))
SHA = '397e850f8360f6b9fbadfc4f6ec2ebe85a61a1ab'
ZIP = os.path.join(ROOT, 'archive', 'src', '86box', '86Box-%s.zip' % SHA)
PREFIX = '86Box-%s/' % SHA
DEST = 'src/synth/awe32/emu8k/'


def read(z, name):
    return z.read(PREFIX + name).decode('utf-8')


def write(path, text):
    path = os.path.join(ROOT, path)
    os.makedirs(os.path.dirname(path), exist_ok=True)
    with open(path, 'w', newline='\n', encoding='utf-8') as f:
        f.write(text)
    print('wrote', os.path.relpath(path, ROOT), len(text))


def replace_once(text, old, new):
    if text.count(old) != 1:
        sys.exit('pattern not found exactly once: %r' % old[:60])
    return text.replace(old, new)


def main():
    z = zipfile.ZipFile(ZIP)

    c = read(z, 'src/sound/snd_emu8k.c')
    c = replace_once(c,
        '#include <86box/86box.h>\n'
        '#include <86box/device.h>\n'
        '#include <86box/io.h>\n'
        '#include <86box/mem.h>\n'
        '#include <86box/rom.h>\n'
        '#include <86box/sound.h>\n'
        '#include <86box/snd_emu8k.h>\n'
        '#include <86box/snd_worker.h>\n'
        '#include <86box/timer.h>\n'
        '#include <86box/plat_unused.h>\n',
        '/* ACRSynth: chip only - the 86Box headers are replaced by stand-ins\n'
        '   (ports, ROM file, timers and the sound worker are not used). */\n'
        '#include "emu8k_port.h"\n'
        '#include "snd_emu8k.h"\n')
    # ACRSynth: Chamberlin coefficients from a table (see the docstring)
    c = replace_once(c,
        '#define EMU8K_CHAM_TOP_LO_HZ 2653.0\n'
        '#define EMU8K_CHAM_TOP_HI_HZ 6870.0\n',
        '#define EMU8K_CHAM_TOP_LO_HZ 2653.0\n'
        '#define EMU8K_CHAM_TOP_HI_HZ 6870.0\n'
        '\n'
        '/* ACRSynth: F and 1/Q of the Chamberlin filter at 44.1 kHz from a table\n'
        ' * (1/256 octave steps from 101.81 Hz up to the fs/6 clamp, interpolated),\n'
        ' * filled by emu8k_init() with the formulas below. Computing pow(), sin()\n'
        ' * and log2() for every voice and sample is too slow for a Raspberry Pi 3. */\n'
        '#define EMU8K_CHAM_LUT_RATE  44100.0\n'
        '#define EMU8K_CHAM_LUT_STEPS 256\n'
        '#define EMU8K_CHAM_LUT_SIZE  1584 /* log2(7350 / 101.81) * 256 = 1580.6 */\n'
        'static float emu8k_cham_lut_f[EMU8K_CHAM_LUT_SIZE + 2];\n'
        'static float emu8k_cham_lut_qd[16][EMU8K_CHAM_LUT_SIZE + 2];\n')
    c = replace_once(c,
        '        double fc = EMU8K_CHAM_BASE_HZ\n'
        '            * pow(2.0, emu_voice->ifatn_init_filter * EMU8K_CHAM_CENTS / 1200.0 + emu_voice->filt_oct_curr);\n'
        '        if (fc < EMU8K_CHAM_BASE_HZ)\n'
        '            fc = EMU8K_CHAM_BASE_HZ;\n'
        '        if (fc > sample_rate / 6.0)\n'
        '            fc = sample_rate / 6.0;\n'
        '        const double F  = 2.0 * sin(M_PI * fc / sample_rate);\n'
        '        const double qd = 1.0 / (EMU8K_CHAM_Q0 * pow(10.0, emu8k_cham_q_db(emu_voice->filterq_idx, fc) / 20.0));\n',
        '        double F, qd;\n'
        '        if (sample_rate == EMU8K_CHAM_LUT_RATE) {\n'
        '            /* ACRSynth: from the table (clamped like fc below) */\n'
        '            double pos = (emu_voice->ifatn_init_filter * EMU8K_CHAM_CENTS / 1200.0 + emu_voice->filt_oct_curr)\n'
        '                * EMU8K_CHAM_LUT_STEPS;\n'
        '            if (pos < 0.0)\n'
        '                pos = 0.0;\n'
        '            if (pos > EMU8K_CHAM_LUT_SIZE)\n'
        '                pos = EMU8K_CHAM_LUT_SIZE;\n'
        '            const int    i  = (int) pos;\n'
        '            const double fr = pos - i;\n'
        '            const float *qt = emu8k_cham_lut_qd[emu_voice->filterq_idx];\n'
        '            F               = emu8k_cham_lut_f[i] + (emu8k_cham_lut_f[i + 1] - emu8k_cham_lut_f[i]) * fr;\n'
        '            qd              = qt[i] + (qt[i + 1] - qt[i]) * fr;\n'
        '        } else {\n'
        '        double fc = EMU8K_CHAM_BASE_HZ\n'
        '            * pow(2.0, emu_voice->ifatn_init_filter * EMU8K_CHAM_CENTS / 1200.0 + emu_voice->filt_oct_curr);\n'
        '        if (fc < EMU8K_CHAM_BASE_HZ)\n'
        '            fc = EMU8K_CHAM_BASE_HZ;\n'
        '        if (fc > sample_rate / 6.0)\n'
        '            fc = sample_rate / 6.0;\n'
        '        F  = 2.0 * sin(M_PI * fc / sample_rate);\n'
        '        qd = 1.0 / (EMU8K_CHAM_Q0 * pow(10.0, emu8k_cham_q_db(emu_voice->filterq_idx, fc) / 20.0));\n'
        '        }\n')
    c = replace_once(c,
        '    for (c = 0; c < 0x10000; c++) {\n'
        '        freqtable[c] = (uint64_t) (exp2((double) (c - 0xe000) / 4096.0) * 65536.0 * 65536.0);\n'
        '    }\n',
        '    for (c = 0; c < 0x10000; c++) {\n'
        '        freqtable[c] = (uint64_t) (exp2((double) (c - 0xe000) / 4096.0) * 65536.0 * 65536.0);\n'
        '    }\n'
        '    /* ACRSynth: Chamberlin filter table, same formulas as emu8k_voice_filter */\n'
        '    for (c = 0; c < EMU8K_CHAM_LUT_SIZE + 2; c++) {\n'
        '        double fc = EMU8K_CHAM_BASE_HZ * pow(2.0, (double) c / EMU8K_CHAM_LUT_STEPS);\n'
        '        if (fc > EMU8K_CHAM_LUT_RATE / 6.0)\n'
        '            fc = EMU8K_CHAM_LUT_RATE / 6.0;\n'
        '        emu8k_cham_lut_f[c] = (float) (2.0 * sin(M_PI * fc / EMU8K_CHAM_LUT_RATE));\n'
        '        for (int q = 0; q < 16; q++)\n'
        '            emu8k_cham_lut_qd[q][c] = (float) (1.0 / (EMU8K_CHAM_Q0 * pow(10.0, emu8k_cham_q_db(q, fc) / 20.0)));\n'
        '    }\n')
    write(DEST + 'snd_emu8k.c', c)

    write(DEST + 'snd_emu8k.h', read(z, 'src/include/86box/snd_emu8k.h'))


if __name__ == '__main__':
    main()
