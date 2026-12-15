# ACRSynth: vygeneruje csound.mk (seznam zdrojů knihovny Csound 7) z
# compile_commands.json, který vytvoří docker/fetch_csound.sh (CMake s
# docker/csound/Custom.cmake). Spouští se v kontejneru mt32pi-win jen při změně
# verze Csoundu:
#   python3 /src/tests/csound/gen_csound_mk.py /work/hammond/external > csound.mk
import json
import sys

ext = sys.argv[1].rstrip('/')
src = ext + '/csound/'
gen = ext + '/csound-cfg/'
cc = json.load(open(gen + 'compile_commands.json'))

c_srcs, cxx_srcs, gen_srcs = [], [], []
for e in cc:
    # Jen statická knihovna (cíl csound), ne pluginy (joystick)
    if 'CMakeFiles/csound.dir/' not in e['command']:
        continue
    f = e['file']
    if f.startswith(gen):
        gen_srcs.append(f[len(gen):])
    elif f.endswith('.cpp'):
        cxx_srcs.append(f[len(src):])
    else:
        c_srcs.append(f[len(src):])


def block(name, items):
    out = name + '\t= \\\n'
    out += ' \\\n'.join('    ' + i for i in items)
    return out + '\n\n'


sys.stdout.write(
    '#\n'
    '# csound.mk\n'
    '#\n'
    '# ACRSynth: zdroje knihovny Csound 7.0.0 (LGPL-2.1-or-later) pro engine 43 Csound,\n'
    '# statická knihovna bez pluginů a bez souborového a síťového I/O (BARE_METAL).\n'
    '# Vygenerováno nástrojem tests/csound/gen_csound_mk.py z CMake konfigurace\n'
    '# (docker/csound/Custom.cmake), neupravovat ručně.\n'
    '# CSOUND_SRCS a CSOUND_CXXSRCS jsou relativní ke složce csound, CSOUND_GENSRCS\n'
    '# ke složce csound-cfg (parser z flex/bison, docker/fetch_csound.sh).\n'
    '# Používají Kernel.mk, win/Makefile a skripty tests/csound.\n'
    '#\n\n'
    'CSOUND_DEFS\t= -DBARE_METAL -DNO_CSOUND_SERVER -DNO_SERIAL_OPCODES \\\n'
    '    -D__BUILDING_LIBCSOUND -DCS_INTERNAL -DNDEBUG -DUSE_LRINT \\\n'
    '    -DHAVE_STDINT_H -DHAVE_INTTYPES_H -DHAVE_SYS_TYPES_H -DHAVE_UNISTD_H \\\n'
    '    -DHAVE_ATOMIC_BUILTIN -DGIT_HASH_VALUE=none \\\n'
    '    -DYYJSON_DISABLE_INCR_READER=1 -DYYJSON_DISABLE_UTILS=1 \'-Dyyjson_api=\'\n\n'
    '# Cesty k hlavičkám: <csound>/X a <csound-cfg>/X\n'
    'CSOUND_INCDIRS\t= . util include H Engine\n'
    'CSOUND_GENINCDIRS\t= . include\n\n'
    + block('CSOUND_GENSRCS', gen_srcs)
    + block('CSOUND_SRCS', c_srcs)
    + block('CSOUND_CXXSRCS', cxx_srcs))
