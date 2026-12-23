# geonkick_kits.py
#
# Převodník presetů Geonkicku (.gkit / .gkick, JSON) na tabulky C++ pro engine
# Geonkick (src/synth/geonkick/geonkickkits.inc).
#
# Čte originální archivy presetů přímo (tarfile, bez rozbalení), převod hodnot
# odpovídá Geonkicku 3.9.3 (InstrumentState.cpp, DspProxy::setPercussionState):
#   - čísla bere jen se správným typem JSON (rapidjson IsDouble / IsInt),
#   - prázdné / chybějící obálky = výchozí obálka DSP (dva body),
#   - apply_type chybí -> lineární; objekt filter / freq_env chybí -> logaritmický,
#   - fm_k je 10, pokud klíč existuje, jinak 1 (kompatibilita starých presetů),
#   - "volume" v objektu distortion přepisuje out_limiter (jako Geonkick),
#   - délka nástroje v ms -> s, vzorky oscilátorů (base64 float32) -> s16 + měřítko.
# Kity a rozložení not (GM) jsou definované níže (KITS).
#
# Použití:
#   C:\ProgramData\anaconda3\python.exe -I tools\geonkick_kits.py <složka s archivy> <výstup .inc>
#   (archivy: archive\banks\geonkick\*.tar*, viz archive\banks\geonkick\README.md)
#
# This file is part of ACRSynth (mt32-pi fork), GPLv3+.

import base64
import json
import os
import struct
import sys
import tarfile

# Skupiny pro táhla F1-F8 (CC 110-117)
KICK, SNARE, CLAP, HIHAT, TOMS, CYMBAL, PERC, OTHER = range(8)
# Skupiny dušení (choke): 1 = hi-hat
CH_HH = 1

ARCHIVES = {
    'TimeKit': 'TimeKit.tar.xz',
    'UnfaTutorial': 'UnfaTutorial.tar.xz',
    'DigitalSamba': 'DigitalSamba.tar.xz',
    'DSoS': 'DSoS.tar.xz',
    'GeonkickBells': 'GeonkickBells.tar.xz',
    'HaraldReveryKicks': 'HaraldReveryKicks.tar.xz',
    'SPKickPresetsVol1': 'SPKickPresetsVol1.tar.xz',
    'ToniLinkTechnoKicks': 'ToniLinkTechnoKicks.tar.xz',
}

# Zdroj nástroje: (balík, soubor v archivu, index v kitu nebo None pro .gkick)
def K(pack, name, idx):
    return (pack, f'{pack}/{name}.gkit', idx)

def P(pack, name):
    return (pack, f'{pack}/{name}.gkick', None)

TK = lambda i: K('TimeKit', 'TimeKit', i)
UN = lambda i: K('UnfaTutorial', 'UnfaTutorial', i)
DS = lambda i: K('DigitalSamba', 'DigitalSamba', i)
DO = lambda i: K('DSoS', 'DSoS', i)
BE = lambda i: K('GeonkickBells', 'GeonkickBells', i)
HR = lambda i: K('HaraldReveryKicks', 'HaraldReveryKicks', i)

# Slot kitu: (zdroj, nota, skupina, transpozice v půltónech, dušení, název nebo None)
def S(src, note, group, pitch=0, choke=0, name=None):
    return (src, note, group, pitch, choke, name)

# TimeKit: 0 Clap, 1 HH Closed, 2 HH Open, 3 Hit-Hat, 4 Kick, 5 Shaker, 6 Snare, 7 SnareT
# Unfa: 0 808, 1 Acustic Kick, 2 HardStyleKick, 3 Crash, 4 DnBKick, 5 PsyKick, 6 Clap Snare,
#       7 MetalicSnare, 8 NeuroSnare, 9 SimpleSnare, 10 HH 1, 11 HH 2, 12 HH 3
# DigitalSamba: 0 Kick1, 1 Kick1Double, 2 Kick2, 3 MetalicSnare, 4 GunshotSnare, 5 ThumpSnareL,
#       6 ThumpSnareR, 7 SoftSnareLow, 8 SoftSnareHi, 9 Anvil-HH, 10 HHopen, 11 HiSurdo,
#       12 LowSurdo, 13 LowSurdoD, 14 Cowbell, 15 Ride
# DSoS: 0 Chiptune, 1 Hit-Hat, 2 Kick, 3 Snare, 4 Squilchy
KITS = [
    ('GM Kit', 'composed GM kit (TimeKit, Unfa, DigitalSamba)', [
        S(UN(0), 35, KICK, name='808 Kick'),
        S(UN(1), 36, KICK, name='Acoustic Kick'),
        S(DS(7), 37, CLAP, name='Side Stick'),
        S(UN(9), 38, SNARE, name='Snare'),
        S(TK(0), 39, CLAP, name='Clap'),
        S(TK(6), 40, SNARE, name='Snare 2'),
        S(DS(11), 41, TOMS, -9, name='Low Floor Tom'),
        S(TK(1), 42, HIHAT, 0, CH_HH, name='Closed Hi-Hat'),
        S(DS(11), 43, TOMS, -6, name='High Floor Tom'),
        S(TK(3), 44, HIHAT, 0, CH_HH, name='Pedal Hi-Hat'),
        S(DS(11), 45, TOMS, -3, name='Low Tom'),
        S(TK(2), 46, HIHAT, 0, CH_HH, name='Open Hi-Hat'),
        S(DS(11), 47, TOMS, -1, name='Low-Mid Tom'),
        S(DS(11), 48, TOMS, 2, name='Hi-Mid Tom'),
        S(UN(3), 49, CYMBAL, name='Crash Cymbal'),
        S(DS(11), 50, TOMS, 5, name='High Tom'),
        S(DS(15), 51, CYMBAL, name='Ride Cymbal'),
        S(UN(3), 52, CYMBAL, -3, name='China Cymbal'),
        S(DS(15), 53, CYMBAL, 4, name='Ride Bell'),
        S(DS(9), 54, PERC, 5, name='Tambourine'),
        S(UN(3), 55, CYMBAL, 3, name='Splash Cymbal'),
        S(DS(14), 56, PERC, name='Cowbell'),
        S(UN(3), 57, CYMBAL, 1, name='Crash Cymbal 2'),
        S(DS(15), 59, CYMBAL, -1, name='Ride Cymbal 2'),
        S(TK(5), 69, PERC, name='Cabasa'),
        S(TK(5), 70, PERC, 2, name='Maracas'),
    ]),
    ('Time Kit', 'TimeKit by Iurie Nistor, CC-BY 4.0', [
        S(TK(4), 36, KICK), S(TK(6), 38, SNARE), S(TK(0), 39, CLAP), S(TK(7), 40, SNARE),
        S(TK(1), 42, HIHAT, 0, CH_HH), S(TK(3), 44, HIHAT, 0, CH_HH), S(TK(2), 46, HIHAT, 0, CH_HH),
        S(TK(5), 70, PERC),
    ]),
    ('Unfa Tutorial', 'Unfa tutorial presets, CC-BY 4.0', [
        S(UN(5), 32, KICK), S(UN(2), 33, KICK), S(UN(4), 34, KICK), S(UN(0), 35, KICK),
        S(UN(1), 36, KICK, name='Acoustic Kick'), S(UN(8), 37, SNARE), S(UN(9), 38, SNARE),
        S(UN(6), 39, CLAP), S(UN(7), 40, SNARE), S(UN(10), 42, HIHAT, 0, CH_HH),
        S(UN(11), 44, HIHAT, 0, CH_HH), S(UN(12), 46, HIHAT, 0, CH_HH), S(UN(3), 49, CYMBAL),
    ]),
    ('Digital Samba', 'DigitalSamba by Bart Brouns, CC-BY-SA 4.0', [
        S(DS(6), 32, SNARE), S(DS(5), 33, SNARE), S(DS(2), 34, KICK), S(DS(1), 35, KICK),
        S(DS(0), 36, KICK), S(DS(7), 37, CLAP), S(DS(4), 38, SNARE), S(DS(8), 39, SNARE),
        S(DS(3), 40, SNARE), S(DS(12), 41, TOMS), S(DS(9), 42, HIHAT, 0, CH_HH),
        S(DS(13), 43, TOMS), S(DS(10), 46, HIHAT, 0, CH_HH), S(DS(11), 48, TOMS),
        S(DS(15), 51, CYMBAL), S(DS(14), 56, PERC),
    ]),
    ('DSoS', 'Dark Side of Synth presets, CC-BY 4.0', [
        S(DO(2), 36, KICK), S(DO(0), 37, PERC), S(DO(3), 38, SNARE), S(DO(4), 39, PERC),
        S(DO(1), 42, HIHAT),
    ]),
    ('Geonkick Bells', 'Geonkick bells, CC0 1.0', [
        S(BE(i), 36 + i, OTHER) for i in range(16)
    ]),
    ('Harald Kicks', 'Harald Revery kicks, CC0 1.0', [
        S(HR(i), 36 + i, KICK) for i in range(7)
    ]),
    ('SP Kicks', 'SP Kick Presets vol. 1 by Oleh Bardiuk, CC0 1.0', [
        S(P('SPKickPresetsVol1', 'kick-%02d' % (i + 1)), 36 + i, KICK, name='SP Kick %02d' % (i + 1))
        for i in range(17)
    ]),
    ('Techno Kicks', 'Techno Kicks vol. 1 by Toni Link, CC-BY 4.0', [
        S(P('ToniLinkTechnoKicks', '%02d' % (i + 1)), 36 + i, KICK) for i in range(20)
    ]),
]

LINEAR, LOG = 0, 1


def is_double(v):
    return isinstance(v, float)


def is_int(v):
    return isinstance(v, int) and not isinstance(v, bool)


def is_bool(v):
    return isinstance(v, bool)


def points(arr):
    """Body obálky; prázdné / chybějící -> None (výchozí obálka DSP)."""
    if not isinstance(arr, list):
        return None
    pts = []
    for el in arr:
        if isinstance(el, list) and len(el) >= 2:
            ctrl = bool(el[2]) if len(el) > 2 else False
            pts.append((float(el[0]), float(el[1]), ctrl))
    return pts or None


def apply_type(v):
    return v if is_int(v) else LINEAR


def distortion(obj):
    d = {'enabled': False, 'type': 1, 'in': 1.0, 'out': 1.0, 'drive': 1.0, 'drive_env': None, 'volume_env': None}
    if not isinstance(obj, dict):
        return d
    for k, v in obj.items():
        if k == 'enabled' and is_bool(v): d['enabled'] = v
        if k == 'type' and is_int(v): d['type'] = v
        if k == 'in_limiter' and is_double(v): d['in'] = v
        if k == 'out_limiter' and is_double(v): d['out'] = v
        if k == 'volume' and is_double(v): d['out'] = v
        if k == 'drive' and is_double(v): d['drive'] = v
        if k == 'drive_env': d['drive_env'] = points(v)
        if k == 'volume_env': d['volume_env'] = points(v)
    return d


def decode_sample(s):
    raw = base64.b64decode(s + '=' * (-len(s) % 4))
    n = len(raw) // 4
    return list(struct.unpack('<%df' % n, raw[:n * 4]))


def oscillator(obj):
    o = {'enabled': False, 'fm': False, 'fm_k': 1.0, 'function': 0, 'phase': 0.0, 'seed': 0,
         'amplitude': 0.8, 'frequency': 200.0, 'pitch': 0.0, 'noise': 1.0,
         'filter': False, 'ftype': 0, 'cutoff': 200.0, 'factor': 1.0,
         'freq_apply': LOG, 'cutoff_apply': LOG,
         'ampl_env': None, 'freq_env': None, 'pitch_env': None, 'noise_env': None,
         'cutoff_env': None, 'q_env': None, 'dist': distortion(None), 'sample': None}
    if not isinstance(obj, dict):
        return o
    for k, v in obj.items():
        if k == 'enabled' and is_bool(v): o['enabled'] = v
        if k == 'is_fm' and is_bool(v): o['fm'] = v
        if k == 'fm_k': o['fm_k'] = 10.0
        if k == 'sample' and isinstance(v, str): o['sample'] = decode_sample(v)
        if k == 'function' and is_int(v): o['function'] = v
        if k == 'phase' and is_double(v): o['phase'] = v
        if k == 'seed' and is_int(v): o['seed'] = v
        if k == 'ampl_env' and isinstance(v, dict):
            for a, b in v.items():
                if a == 'amplitude' and is_double(b): o['amplitude'] = b
                if a == 'points': o['ampl_env'] = points(b)
        if k == 'freq_env' and isinstance(v, dict):
            o['freq_apply'] = LINEAR
            for a, b in v.items():
                if a == 'amplitude' and is_double(b): o['frequency'] = b
                if a == 'apply_type': o['freq_apply'] = apply_type(b)
                if a == 'points': o['freq_env'] = points(b)
        if k == 'pitchshift_env' and isinstance(v, dict):
            for a, b in v.items():
                if a == 'amplitude' and is_double(b): o['pitch'] = b
                if a == 'points': o['pitch_env'] = points(b)
        if k == 'noise_density_env' and isinstance(v, dict):
            for a, b in v.items():
                if a == 'amplitude' and is_double(b): o['noise'] = b
                if a == 'points': o['noise_env'] = points(b)
        if k == 'filter' and isinstance(v, dict):
            o['cutoff_apply'] = LINEAR
            for a, b in v.items():
                if a == 'enabled' and is_bool(b): o['filter'] = b
                if a == 'cutoff' and is_double(b): o['cutoff'] = b
                if a == 'factor' and is_double(b): o['factor'] = b
                if a == 'apply_type': o['cutoff_apply'] = apply_type(b)
                if a == 'type' and is_int(b): o['ftype'] = b
                if a == 'cutoff_env': o['cutoff_env'] = points(b)
                if a == 'qfactor_env': o['q_env'] = points(b)
        if k == 'distortion':
            o['dist'] = distortion(v)
    return o


def percussion(obj, fallback_name):
    k = obj['kick']
    p = {'name': fallback_name, 'length': 0.05, 'amplitude': 0.8, 'layers': [False] * 3,
         'layers_amp': [1.0] * 3, 'limiter': 0.0, 'filter': False, 'ftype': 0, 'cutoff': 200.0,
         'factor': 1.0, 'cutoff_apply': LOG, 'ampl_env': None, 'cutoff_env': None, 'q_env': None,
         'dist': distortion(None), 'osc': []}
    for m, v in k.items():
        if m == 'name' and isinstance(v, str): p['name'] = v
        if m == 'limiter' and is_double(v): p['limiter'] = v
        if m == 'layers' and isinstance(v, list):
            p['layers'] = [False] * 3
            for el in v:
                if is_int(el) and 0 <= el < 3:
                    p['layers'][el] = True
        if m == 'layers_amplitude' and isinstance(v, list):
            p['layers_amp'] = [1.0] * 3
            for i, el in enumerate(v[:3]):
                if is_double(el):
                    p['layers_amp'][i] = el
        if m == 'ampl_env' and isinstance(v, dict):
            for a, b in v.items():
                if a == 'length' and is_double(b): p['length'] = b / 1000.0
                if a == 'amplitude' and is_double(b): p['amplitude'] = b
                if a == 'points': p['ampl_env'] = points(b)
        if m == 'filter' and isinstance(v, dict):
            p['cutoff_apply'] = LINEAR
            for a, b in v.items():
                if a == 'enabled' and is_bool(b): p['filter'] = b
                if a == 'cutoff' and is_double(b): p['cutoff'] = b
                if a == 'apply_type': p['cutoff_apply'] = apply_type(b)
                if a == 'factor' and is_double(b): p['factor'] = b
                if a == 'type' and is_int(b): p['ftype'] = b
                if a == 'cutoff_env': p['cutoff_env'] = points(b)
                if a == 'qfactor_env': p['q_env'] = points(b)
        if m == 'distortion':
            p['dist'] = distortion(v)
    p['osc'] = [oscillator(obj.get('osc%d' % i)) for i in range(9)]
    # Délka jako v DSP: nejvýš GEONKICK_MAX_LENGTH (4 s)
    p['length'] = min(max(p['length'], 0.0), 4.0)
    return p


class Emitter:
    def __init__(self):
        self.lines = []
        self.npoints = 0
        self.nsamples = 0
        self.envs = {}

    def env(self, pts):
        if not pts:
            return '{nullptr, 0}'
        key = tuple(pts)
        if key not in self.envs:
            name = 'Env%d' % len(self.envs)
            body = ', '.join('{%sf, %sf, %s}' % (fmt(x), fmt(y), 'true' if c else 'false') for x, y, c in pts)
            self.lines.append('const TGeonkickPoint %s[] = {%s};' % (name, body))
            self.envs[key] = name
            self.npoints += len(pts)
        return '{%s, %d}' % (self.envs[key], len(pts))

    def sample(self, data, tag):
        if not data:
            return 'nullptr, 0, 0.0f'
        data = data[:48000 * 4]
        peak = max(abs(x) for x in data) or 1.0
        q = [max(-32767, min(32767, int(round(x / peak * 32767)))) for x in data]
        name = 'Sample_%s' % tag
        rows = []
        for i in range(0, len(q), 24):
            rows.append('\t' + ', '.join(str(v) for v in q[i:i + 24]) + ',')
        self.lines.append('const int16_t %s[] = {\n%s\n};' % (name, '\n'.join(rows)))
        self.nsamples += len(q)
        return '%s, %d, %sf' % (name, len(q), fmt(peak / 32767.0))

    def dist(self, d):
        return '{%s, %d, %sf, %sf, %sf, %s, %s}' % (
            'true' if d['enabled'] else 'false', d['type'], fmt(d['in']), fmt(d['out']), fmt(d['drive']),
            self.env(d['drive_env']), self.env(d['volume_env']))


def fmt(v):
    s = repr(float(v))
    if 'e' in s or 'E' in s:
        s = '%.9g' % v
        if '.' not in s and 'e' not in s:
            s += '.0'
    return s


def cstr(s):
    return '"' + s.replace('\\', '\\\\').replace('"', '\\"') + '"'


def main():
    src_dir, out_path = sys.argv[1], sys.argv[2]
    tars = {}
    cache = {}

    def load(src):
        pack, member, idx = src
        if member not in cache:
            if pack not in tars:
                tars[pack] = tarfile.open(os.path.join(src_dir, ARCHIVES[pack]))
            f = tars[pack].extractfile(member)
            cache[member] = json.loads(f.read().decode('utf-8'))
        d = cache[member]
        if idx is None:
            stem = os.path.splitext(os.path.basename(member))[0]
            return d, stem
        pers = d.get('instruments') or d.get('percussions')
        return pers[idx], None

    em = Emitter()
    perc_index = {}
    perc_defs = []
    for kit_name, _, slots in KITS:
        for slot in slots:
            src = slot[0]
            if src in perc_index:
                continue
            obj, stem = load(src)
            p = percussion(obj, stem or 'Percussion')
            if stem and src[0] == 'SPKickPresetsVol1':
                p['name'] = stem
            tag = 'P%d' % len(perc_defs)
            oscs = []
            for i, o in enumerate(p['osc']):
                smp = em.sample(o['sample'] if (o['enabled'] and o['function'] == 7) else None, '%s_%d' % (tag, i))
                oscs.append('\t\t{%s, %s, %d, %sf, %sf, %du, %sf, %sf, %sf, %sf, %s, %d, %sf, %sf, %d, %d,\n'
                            '\t\t %s, %s, %s, %s, %s, %s,\n\t\t %s,\n\t\t %s}' % (
                    'true' if o['enabled'] else 'false', 'true' if o['fm'] else 'false', o['function'],
                    fmt(o['fm_k']), fmt(o['phase']), o['seed'] & 0xFFFFFFFF, fmt(o['amplitude']),
                    fmt(o['frequency']), fmt(o['pitch']), fmt(o['noise']),
                    'true' if o['filter'] else 'false', o['ftype'], fmt(o['cutoff']), fmt(o['factor']),
                    o['freq_apply'], o['cutoff_apply'],
                    em.env(o['ampl_env']), em.env(o['freq_env']), em.env(o['pitch_env']),
                    em.env(o['noise_env']), em.env(o['cutoff_env']), em.env(o['q_env']),
                    em.dist(o['dist']), smp))
            body = ('\t{%s, %sf, %sf, {%s}, {%sf, %sf, %sf}, %sf,\n'
                    '\t %s, %d, %sf, %sf, %d, %s, %s, %s,\n\t %s,\n\t {\n%s\n\t }},' % (
                cstr(p['name'][:24]), fmt(p['length']), fmt(p['amplitude']),
                ', '.join('true' if x else 'false' for x in p['layers']),
                fmt(p['layers_amp'][0]), fmt(p['layers_amp'][1]), fmt(p['layers_amp'][2]), fmt(p['limiter']),
                'true' if p['filter'] else 'false', p['ftype'], fmt(p['cutoff']), fmt(p['factor']),
                p['cutoff_apply'], em.env(p['ampl_env']), em.env(p['cutoff_env']), em.env(p['q_env']),
                em.dist(p['dist']), ',\n'.join(oscs)))
            perc_index[src] = len(perc_defs)
            perc_defs.append((p['name'], body))

    kit_lines = []
    for k, (kit_name, desc, slots) in enumerate(KITS):
        rows = []
        for src, note, group, pitch, choke, name in slots:
            pi = perc_index[src]
            nm = name or perc_defs[pi][0]
            rows.append('\t{%d, %d, %d, %d, %d, %s},' % (pi, note, group, pitch, choke, cstr(nm[:20])))
        kit_lines.append('// %s\nconst TGeonkickSlot Kit%d[] = {\n%s\n};' % (desc, k, '\n'.join(rows)))

    out = []
    out.append('// geonkickkits.inc – GENERATED by tools/geonkick_kits.py, do not edit.')
    out.append('//')
    out.append('// Presets of Geonkick 3.9.3 (https://github.com/quamplex/geonkick), licenses:')
    out.append('// TimeKit (Iurie Nistor) CC-BY 4.0, UnfaTutorial (Unfa) CC-BY 4.0,')
    out.append('// DigitalSamba (Bart Brouns) CC-BY-SA 4.0, DSoS (Dark Side of Synth) CC-BY 4.0,')
    out.append('// GeonkickBells CC0 1.0, HaraldReveryKicks (Harald Revery) CC0 1.0,')
    out.append('// SPKickPresetsVol1 (Oleh Bardiuk) CC0 1.0, ToniLinkTechnoKicks (Toni Link) CC-BY 4.0.')
    out.append('// See docs/THIRD_PARTY.md and archive/banks/geonkick/README.md.')
    out.append('')
    out.append('namespace {')
    out.extend(em.lines)
    out.append('')
    out.append('const TGeonkickPercussion Percussions[] = {')
    for name, body in perc_defs:
        out.append('\t// %s' % name)
        out.append(body)
    out.append('};')
    out.append('')
    out.extend(kit_lines)
    out.append('')
    out.append('const TGeonkickKit Kits[] = {')
    for k, (kit_name, _, slots) in enumerate(KITS):
        out.append('\t{%s, Kit%d, %d},' % (cstr(kit_name), k, len(slots)))
    out.append('};')
    out.append('}')
    out.append('')
    with open(out_path, 'w', encoding='utf-8', newline='\n') as f:
        f.write('\n'.join(out))
    print('kits %d, percussions %d, envelope points %d, sample frames %d' % (
        len(KITS), len(perc_defs), em.npoints, em.nsamples))


if __name__ == '__main__':
    main()
