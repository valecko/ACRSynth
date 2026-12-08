# Generátor tabulky programů enginu OB-Xd (src/synth/obxd/obxdprograms.cpp).
#
# Zdroj: tovární patche OB-Xf (Surge Synth Team, licence patchů CC0) v
# archive/src/obxd/OB-Xf/assets/installer/Surge Synth Team/OB-Xf/Patches.
# OB-Xf je pokračování OB-Xd s jinými parametry; převod je inverze
# OB-Xf src/state/ObxdImporter.cpp (OB-Xd -> OB-Xf). Funkce, které OB-Xd nemá
# (unison po N hlasech, tvar náběhu obálek, barva šumu, PW LFO, invertované cíle),
# se zahazují; patche, které na nich stojí (LFO2, ring modulace, filtr Xpander,
# LFO na hlasitost, synchronizace LFO s tempem, invertovaná obálka na výšku/PW),
# do výběru nepatří – kontrola níže výběr odmítne.
#
# Použití: python tests/obxd/gen_programs.py [adresář_Patches] > src/synth/obxd/obxdprograms.cpp

import math
import os
import re
import sys

DEFAULT_ROOT = os.path.join(os.path.dirname(__file__), '..', '..', 'archive', 'src', 'obxd', 'OB-Xf', 'assets',
                            'installer', 'Surge Synth Team', 'OB-Xf', 'Patches')

# Výběr 64 programů (složka, název patche v OB-Xf)
SELECTION = [
    ('Brass', 'Obright Original'), ('Brass', 'Obright Stereo'), ('Brass', 'ProphOBe'), ('Brass', 'Prophet'),
    ('Brass', 'J60 Brass'), ('Brass', 'J106 Brass'), ('Brass', 'Triumpher'), ('Brass', 'French Horn'),
    ('Pads', 'Warmth'), ('Pads', 'Rich'), ('Pads', 'Sun Ray'), ('General MIDI', 'Pad 1 (New Age)'),
    ('Pads', 'Dark Future'), ('Pads', 'Sadness Radio'), ('Pads', 'Tremolo'),
    ('General MIDI', 'Pad 2 (Warm)'), ('General MIDI', 'Pad 3 (Polysynth)'), ('General MIDI', 'Pad 7 (Halo)'),
    ('General MIDI', 'Pad 8 (Sweep)'),
    ('Strings', 'String Machine'), ('Strings', 'Soft Strings'), ('Strings', 'Fast Strings'),
    ('Strings', 'Low Strings'), ('Strings', 'Swept Tremolo Strings'),
    ('Keys', "It's an OB-X!"), ('Keys', 'OB Piano'), ('Keys', 'CP Seventy'), ('Keys', 'E. Piano 2'),
    ('Keys', 'JX E. Piano 2'), ('Keys', 'OBX Clavinet'), ('Keys', 'Harpsichord'), ('Keys', 'J60 Neon Main'),
    ('Keys', 'MelloWow'), ('Keys', 'Celesta'),
    ('Leads', 'Mean Lead'), ('Leads', 'Heverly Bills'), ('Leads', 'Shadow Sync'), ('Leads', 'Super-Saw'),
    ('Leads', 'Street Hawk'), ('Leads', 'Skreecher'), ('Leads', 'Recorders'), ('Leads', 'Halogenic'),
    ('Basses', 'OBX Bass 1'), ('Basses', 'OBX Bass 2'), ('Basses', "'32 Rez Bass"), ('Basses', 'Back To The Future'),
    ('Basses', 'Rolling Bass'), ('Basses', 'Diver'), ('Basses', 'Xmod Stack'), ('Basses', 'Slim Jim'),
    ('Plucks', 'Pizzi'), ('Plucks', 'Simple Saw Pluck'), ('Plucks', 'J60 PWM Pluck'), ('Plucks', 'Bright Side'),
    ('Plucks', 'Pacer'),
    ('Organs', 'Rotary Organ'), ('Organs', 'Continental'), ('Organs', 'Church Organ'),
    ('Mallets', 'Tubular Bells'), ('Mallets', 'Glockenspiel'),
    ('FX', 'OBX Jet'), ('FX', 'Psy Pow 1'), ('FX', 'Electrons'), ('FX', 'Bubbler'),
]

# OB-Xd 2.10 Source/Engine/ParamsEnum.h
PARAMS = ('UNDEFINED MIDILEARN VOLUME VOICE_COUNT TUNE OCTAVE BENDRANGE BENDOSC2 LEGATOMODE BENDLFORATE '
          'VFLTENV VAMPENV ASPLAYEDALLOCATION PORTAMENTO UNISON UDET OSC2_DET LFOFREQ LFOSINWAVE LFOSQUAREWAVE '
          'LFOSHWAVE LFO1AMT LFO2AMT LFOOSC1 LFOOSC2 LFOFILTER LFOPW1 LFOPW2 OSC2HS XMOD OSC1P OSC2P OSCQuantize '
          'OSC1Saw OSC1Pul OSC2Saw OSC2Pul PW BRIGHTNESS ENVPITCH OSC1MIX OSC2MIX NOISEMIX FLT_KF CUTOFF RESONANCE '
          'MULTIMODE FILTER_WARM BANDPASS FOURPOLE ENVELOPE_AMT LATK LDEC LSUS LREL FATK FDEC FSUS FREL ENVDER '
          'FILTERDER PORTADER PAN1 PAN2 PAN3 PAN4 PAN5 PAN6 PAN7 PAN8 UNLEARN ECONOMY_MODE LFO_SYNC PW_ENV '
          'PW_ENV_BOTH ENV_PITCH_BOTH FENV_INVERT PW_OSC2_OFS LEVEL_DIF SELF_OSC_PUSH').split()
P = {name: i for i, name in enumerate(PARAMS)}
assert len(PARAMS) == 80


def clamp01(x):
    return min(1.0, max(0.0, x))


# OB-Xd AudioUtils.h logsc() a inverze (jako ObxdImporter.cpp)
def logsc(p, lo, hi, rolloff=19.0):
    return ((math.exp(p * math.log(rolloff + 1.0)) - 1.0) / rolloff) * (hi - lo) + lo


def inv_logsc(y, lo, hi, rolloff=19.0):
    t = rolloff * (y - lo) / (hi - lo) + 1.0
    if t <= 0.0:
        return 0.0
    return clamp01(math.log(t) / math.log(rolloff + 1.0))


def read_patch(path):
    data = open(path, 'rb').read()
    xml = data[data.find(b'<?xml'):].decode('utf-8', 'replace')
    attrs = dict(re.findall(r'(\w+)="([^"]*)"', xml))
    values = {}
    for key, text in attrs.items():
        try:
            values[key] = float(text)
        except ValueError:
            values[key] = text.replace('&amp;', '&').replace('&apos;', "'").replace('&#176;', 'deg')
    return values


def on(x):
    # OB-Xf tri-state {off, on, inverted} = 0 / 0.5 / 1: OB-Xd only knows on / off
    return 1.0 if x >= 0.25 else 0.0


def check(a, name):
    lfo2 = max(a['LFO2ModAmount1'] if max(a['LFO2ToOsc1Pitch'], a['LFO2ToOsc2Pitch'], a['LFO2ToFilterCutoff']) >= 0.25 else 0,
               a['LFO2ModAmount2'] if max(a['LFO2ToOsc1PW'], a['LFO2ToOsc2PW']) >= 0.25 else 0)
    lfo1_used = (max(a['LFO1ToOsc1Pitch'], a['LFO1ToOsc2Pitch'], a['LFO1ToFilterCutoff'], a['LFO1ToOsc1PW'],
                     a['LFO1ToOsc2PW']) >= 0.25)
    errors = []
    if lfo2 > 0.05 or a['LFO2ToVolume'] >= 0.25:
        errors.append('LFO2')
    if a['RingModMix'] > 0.25:
        errors.append('ring modulation')
    if a['Filter4PoleXpander'] > 0.5 and a['Filter4PoleMode'] > 0.5 and a['FilterXpanderMode'] > 0.01:
        errors.append('Xpander filter')
    if a['LFO1ToVolume'] >= 0.25:
        errors.append('LFO to volume')
    if a['EnvToPitchInvert'] > 0.5 and a['EnvToPitchAmount'] > 0.01:
        errors.append('inverted pitch envelope')
    if a['EnvToPWInvert'] > 0.5 and a['EnvToPWAmount'] > 0.01:
        errors.append('inverted PW envelope')
    if a['Transpose'] < 0.1:
        errors.append('transpose')
    if a['LFO1TempoSync'] > 0.5 and lfo1_used:
        errors.append('LFO tempo sync')
    if errors:
        sys.exit(f'{name}: not convertible ({", ".join(errors)})')


def convert(a):
    v = [0.0] * 80
    v[P['VOLUME']] = a['Volume']
    v[P['TUNE']] = a['Tune']

    # OB-Xd plays an octave higher at the same settings: Transpose one step lower
    xf_transpose = round(a['Transpose'] * 4)            # 0..4 = -2..+2 octaves
    v[P['OCTAVE']] = (xf_transpose - 1) / 4.0             # OB-Xd: (round(p*4)-2)*12

    v[P['BENDOSC2']] = 1.0 if a['BendOsc2Only'] > 0.5 else 0.0
    v[P['LEGATOMODE']] = a['EnvLegatoMode']
    v[P['BENDLFORATE']] = inv_logsc(2.0 + 10.0 * a['VibratoRate'], 3.0, 10.0)   # OB-Xf linsc(2, 12) Hz
    v[P['VFLTENV']] = a['VelToFilterEnv']
    v[P['VAMPENV']] = a['VelToAmpEnv']
    v[P['ASPLAYEDALLOCATION']] = 1.0 if a['NotePriority'] < 0.25 else 0.0
    v[P['PORTAMENTO']] = a['Portamento']
    # OB-Xf unison stacks UnisonVoices voices per key, OB-Xd stacks all voices on one key
    # (mono): only patches whose stack takes all voices keep unison (mono leads / basses)
    poly = min(32, 1 + int(a['Polyphony'] * 32))
    stack = min(32, 1 + int(a['UnisonVoices'] * 32))
    v[P['UNISON']] = 1.0 if a['Unison'] > 0.5 and stack >= poly else 0.0
    v[P['UDET']] = inv_logsc(logsc(a['UnisonDetune'], 0.001, 1.0), 0.001, 0.90)
    v[P['OSC2_DET']] = a['Osc2Detune']

    hz = logsc(a['LFO1Rate'], 0.0, 250.0, 3775.0)
    v[P['LFOFREQ']] = inv_logsc(hz, 0.0, 50.0, 120.0)
    v[P['LFOSINWAVE']] = 1.0 if abs(a['LFO1Wave1'] - 0.5) > 0.1 else 0.0
    v[P['LFOSQUAREWAVE']] = 1.0 if abs(a['LFO1Wave2'] - 0.5) > 0.1 else 0.0
    v[P['LFOSHWAVE']] = 1.0 if abs(a['LFO1Wave3'] - 0.5) > 0.1 else 0.0
    v[P['LFO1AMT']] = a['LFO1ModAmount1']
    v[P['LFO2AMT']] = a['LFO1ModAmount2']
    v[P['LFOOSC1']] = on(a['LFO1ToOsc1Pitch'])
    v[P['LFOOSC2']] = on(a['LFO1ToOsc2Pitch'])
    v[P['LFOFILTER']] = on(a['LFO1ToFilterCutoff'])
    v[P['LFOPW1']] = on(a['LFO1ToOsc1PW'])
    v[P['LFOPW2']] = on(a['LFO1ToOsc2PW'])

    v[P['OSC2HS']] = 1.0 if a['OscSync'] > 0.5 else 0.0
    v[P['XMOD']] = clamp01(a['OscCrossmod'] * 2.0)       # OB-Xd 24 semitones, OB-Xf 48
    v[P['OSC1P']] = a['Osc1Pitch']
    v[P['OSC2P']] = a['Osc2Pitch']
    v[P['OSC1Saw']] = 1.0 if a['Osc1SawWave'] > 0.5 else 0.0
    v[P['OSC1Pul']] = 1.0 if a['Osc1PulseWave'] > 0.5 else 0.0
    v[P['OSC2Saw']] = 1.0 if a['Osc2SawWave'] > 0.5 else 0.0
    v[P['OSC2Pul']] = 1.0 if a['Osc2PulseWave'] > 0.5 else 0.0
    v[P['PW']] = a['OscPW']
    v[P['BRIGHTNESS']] = a['OscBrightness']
    v[P['ENVPITCH']] = clamp01(a['EnvToPitchAmount'] * 40.0 / 36.0)
    v[P['OSC1MIX']] = a['Osc1Mix']
    v[P['OSC2MIX']] = a['Osc2Mix']
    v[P['NOISEMIX']] = inv_logsc(a['NoiseMix'], 0.0, 1.0, 35.0)

    v[P['FLT_KF']] = a['FilterKeyFollow']
    v[P['CUTOFF']] = a['FilterCutoff']
    v[P['RESONANCE']] = a['FilterResonance']
    # Xpander with mode 0 is the plain 24 dB low pass = OB-Xd 4-pole multimode 0
    xpander = a['Filter4PoleXpander'] > 0.5 and a['Filter4PoleMode'] > 0.5
    v[P['MULTIMODE']] = 0.0 if xpander else a['FilterMode']
    v[P['FILTER_WARM']] = 0.0  # oversampling (HQ) off: twice the CPU load
    v[P['BANDPASS']] = 1.0 if a['Filter2PoleBPBlend'] > 0.5 else 0.0
    v[P['FOURPOLE']] = 1.0 if a['Filter4PoleMode'] > 0.5 else 0.0
    v[P['ENVELOPE_AMT']] = a['FilterEnvAmount']

    # OB-Xf attack times are a third of OB-Xd's at the same value
    v[P['LATK']] = inv_logsc(logsc(a['AmpEnvAttack'], 4.0, 60000.0, 900.0) * 3.0, 4.0, 60000.0, 900.0)
    v[P['LDEC']] = a['AmpEnvDecay']
    v[P['LSUS']] = a['AmpEnvSustain']
    v[P['LREL']] = a['AmpEnvRelease']
    v[P['FATK']] = inv_logsc(logsc(a['FilterEnvAttack'], 1.0, 60000.0, 900.0) * 3.0, 1.0, 60000.0, 900.0)
    v[P['FDEC']] = a['FilterEnvDecay']
    v[P['FSUS']] = a['FilterEnvSustain']
    v[P['FREL']] = a['FilterEnvRelease']

    v[P['ENVDER']] = a['EnvelopeSlop']
    v[P['FILTERDER']] = a['FilterSlop']
    v[P['PORTADER']] = a['PortamentoSlop']
    for i in range(8):
        v[P['PAN1'] + i] = a[f'PanVoice{i + 1}']
    v[P['ECONOMY_MODE']] = 1.0
    v[P['PW_ENV']] = clamp01(a['EnvToPWAmount'] * 1.0555555 / 0.85)
    v[P['PW_ENV_BOTH']] = 1.0 if a['EnvToPWBothOscs'] > 0.5 else 0.0
    v[P['ENV_PITCH_BOTH']] = 1.0 if a['EnvToPitchBothOscs'] > 0.5 else 0.0
    v[P['FENV_INVERT']] = 1.0 if a['FilterEnvInvert'] > 0.5 else 0.0
    v[P['PW_OSC2_OFS']] = clamp01(a['Osc2PWOffset'] * 0.95 / 0.75)
    v[P['LEVEL_DIF']] = a['LevelSlop']
    v[P['SELF_OSC_PUSH']] = 1.0 if a['Filter2PolePush'] > 0.5 else 0.0

    # OB-Xf voices: 1 + (int)(p * 32), max 32
    voices = min(32, 1 + int(a['Polyphony'] * 32))
    return v, voices


def cfloat(x):
    text = f'{x:.6g}'
    if '.' not in text and 'e' not in text:
        text += '.0'
    return text + 'f'


def read_levels():
    # Output level per program (chord peak ~0.65), written by tests/obxd/obxd_wav_test
    # as out/obxd_program_levels.txt and copied here: "<program> <level>  # name"
    levels = {}
    path = os.path.join(os.path.dirname(__file__), 'program_levels.txt')
    if os.path.exists(path):
        for line in open(path, encoding='utf-8'):
            fields = line.split('#')[0].split()
            if len(fields) == 2:
                levels[int(fields[0])] = float(fields[1])
    return levels


def main():
    root = sys.argv[1] if len(sys.argv) > 1 else DEFAULT_ROOT
    levels = read_levels()
    out = []
    for folder, name in SELECTION:
        # File names may differ from the program names (e.g. "039 Synth Bass 1.fxp")
        matches = [p for p in (read_patch(os.path.join(root, folder, f))
                               for f in sorted(os.listdir(os.path.join(root, folder))) if f.endswith('.fxp'))
                   if p['programName'] == name]
        if len(matches) != 1:
            sys.exit(f'{folder}/{name}: {len(matches)} patches found')
        a = matches[0]
        check(a, f'{folder}/{name}')
        values, voices = convert(a)
        out.append((a['programName'], a.get('author', ''), voices, values))

    print('//')
    print('// obxdprograms.cpp')
    print('//')
    print('// Generated by tests/obxd/gen_programs.py - do not edit.')
    print('//')
    print('// Programs of the ACRSynth OB-Xd engine: factory patches of OB-Xf (Surge Synth Team,')
    print('// github.com/surge-synthesizer/OB-Xf, patches licensed CC0) converted to the')
    print('// OB-Xd 2.10 parameters (inverse of OB-Xf src/state/ObxdImporter.cpp).')
    print('//')
    print()
    print('#include "synth/obxd/obxdcore.h"')
    print()
    print('const CObxdCore::TProgram CObxdCore::ProgramTable[CObxdCore::Programs] = {')
    for index, (name, author, voices, values) in enumerate(out):
        print(f'\t// {name} ({author})')
        print(f'\t{{"{name}", {voices}, {cfloat(levels.get(index + 1, 1.0))}, {{')
        for i in range(0, 80, 8):
            print('\t\t' + ', '.join(cfloat(x) for x in values[i:i + 8]) + ',')
        print('\t}},')
    print('};')
    assert len(out) == 64


if __name__ == '__main__':
    main()
