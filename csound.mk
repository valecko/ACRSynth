#
# csound.mk
#
# ACRSynth: zdroje knihovny Csound 7.0.0 (LGPL-2.1-or-later) pro engine 43 Csound,
# statická knihovna bez pluginů a bez souborového a síťového I/O (BARE_METAL).
# Vygenerováno nástrojem tests/csound/gen_csound_mk.py z CMake konfigurace
# (docker/csound/Custom.cmake), neupravovat ručně.
# CSOUND_SRCS a CSOUND_CXXSRCS jsou relativní ke složce csound, CSOUND_GENSRCS
# ke složce csound-cfg (parser z flex/bison, docker/fetch_csound.sh).
# Používají Kernel.mk, win/Makefile a skripty tests/csound.
#

CSOUND_DEFS	= -DBARE_METAL -DNO_CSOUND_SERVER -DNO_SERIAL_OPCODES \
    -D__BUILDING_LIBCSOUND -DCS_INTERNAL -DNDEBUG -DUSE_LRINT \
    -DHAVE_STDINT_H -DHAVE_INTTYPES_H -DHAVE_SYS_TYPES_H -DHAVE_UNISTD_H \
    -DHAVE_ATOMIC_BUILTIN -DGIT_HASH_VALUE=none \
    -DYYJSON_DISABLE_INCR_READER=1 -DYYJSON_DISABLE_UTILS=1 '-Dyyjson_api='

# Cesty k hlavičkám: <csound>/X a <csound-cfg>/X
CSOUND_INCDIRS	= . util include H Engine
CSOUND_GENINCDIRS	= . include

CSOUND_GENSRCS	= \
    csound_orclex.c \
    csound_orcparse.c \
    csound_prelex.c \
    csound_prslex.c

CSOUND_SRCS	= \
    OOps/json_ops.c \
    third_party/yyjson/yyjson.c \
    Top/csound.c \
    Top/csound_perf.c \
    Top/csound_events.c \
    Top/csound_rtio.c \
    Top/csound_messages.c \
    Top/csound_time.c \
    Top/argdecode.c \
    Top/csound_debug.c \
    Top/csmodule.c \
    Top/getstring.c \
    Top/main.c \
    Top/new_opts.c \
    Top/one_file.c \
    Top/opcode.c \
    Top/threads.c \
    Top/utility.c \
    Top/threadsafe.c \
    Top/server.c \
    Engine/auxfd.c \
    Engine/cfgvar.c \
    Engine/corfiles.c \
    Engine/entry.c \
    Engine/opcode_deprecation.c \
    Engine/extract.c \
    Engine/environ.c \
    Engine/fgens.c \
    Engine/filesys.c \
    Engine/insert.c \
    Engine/srconvert.c \
    Engine/udo.c \
    Engine/linevent.c \
    Engine/memalloc.c \
    Engine/memfiles.c \
    Engine/musmon.c \
    Engine/namedins.c \
    Engine/rdscor.c \
    Engine/scsort.c \
    Engine/scxtract.c \
    Engine/sort.c \
    Engine/sread.c \
    Engine/swritestr.c \
    Engine/twarp.c \
    Engine/csound_type_system.c \
    Engine/csound_standard_types.c \
    Engine/csound_data_structures.c \
    Engine/ugen.c \
    InOut/soundfile.c \
    InOut/libsnd.c \
    InOut/libsnd_u.c \
    InOut/midifile.c \
    InOut/midirecv.c \
    InOut/midisend.c \
    InOut/winascii.c \
    InOut/windin.c \
    InOut/window.c \
    InOut/winEPS.c \
    InOut/circularbuffer.c \
    OOps/array_ops.c \
    OOps/aops.c \
    OOps/assert_ops.c \
    OOps/bus.c \
    OOps/cmath.c \
    OOps/complex_ops.c \
    OOps/diskin2.c \
    OOps/disprep.c \
    OOps/dumpf.c \
    OOps/fftlib.c \
    OOps/inst_ops.c \
    OOps/lpred.c \
    OOps/pffft.c \
    OOps/goto_ops.c \
    OOps/midiinterop.c \
    OOps/midiops.c \
    OOps/midiops2.c \
    OOps/midiops3.c \
    OOps/midiout.c \
    OOps/mxfft.c \
    OOps/oscils.c \
    OOps/pitch0.c \
    OOps/pstream.c \
    OOps/pvfileio.c \
    OOps/pvsanal.c \
    OOps/random.c \
    OOps/readline.c \
    OOps/remote.c \
    OOps/schedule.c \
    OOps/sndinfUG.c \
    OOps/str_ops.c \
    OOps/structs.c \
    OOps/ugens1.c \
    OOps/ugens2.c \
    OOps/ugens3.c \
    OOps/ugens4.c \
    OOps/ugens5.c \
    OOps/ugens6.c \
    OOps/ugtabs.c \
    OOps/ugrw1.c \
    OOps/vdelay.c \
    OOps/compile_ops.c \
    Opcodes/scansyn.c \
    Opcodes/scansynx.c \
    Opcodes/physutil.c \
    Opcodes/modal4.c \
    Opcodes/physmod.c \
    Opcodes/mandolin.c \
    Opcodes/singwave.c \
    Opcodes/fm4op.c \
    Opcodes/moog1.c \
    Opcodes/shaker.c \
    Opcodes/bowedbar.c \
    Opcodes/mp3in.c \
    InOut/libmpadec/layer1.c \
    InOut/libmpadec/layer2.c \
    InOut/libmpadec/layer3.c \
    InOut/libmpadec/synth.c \
    InOut/libmpadec/tables.c \
    InOut/libmpadec/mpadec.c \
    InOut/libmpadec/mp3dec.c \
    Opcodes/hrtfopcodes.c \
    Opcodes/hrtfearly.c \
    Opcodes/hrtfreverb.c \
    Opcodes/hrtferX.c \
    Opcodes/socksend.c \
    Opcodes/sockrecv.c \
    Opcodes/babo.c \
    Opcodes/bilbar.c \
    Opcodes/compress.c \
    Opcodes/eqfil.c \
    Opcodes/Vosim.c \
    Opcodes/squinewave.c \
    Opcodes/pinker.c \
    Opcodes/cpumeter.c \
    Opcodes/sc_noise.c \
    Opcodes/afilters.c \
    Opcodes/wpfilters.c \
    Opcodes/lufs.c \
    Opcodes/date.c \
    Opcodes/system_call.c \
    Opcodes/serial.c \
    Opcodes/counter.c \
    Opcodes/liveconv.c \
    Opcodes/sterrain.c \
    Opcodes/gammatone.c \
    Opcodes/sfont.c \
    Opcodes/gendy.c \
    Opcodes/phisem.c \
    Opcodes/framebuffer.c \
    Opcodes/cellular.c \
    Opcodes/exciter.c \
    Opcodes/buchla.c \
    Opcodes/select.c \
    Opcodes/platerev.c \
    Opcodes/sequencer.c \
    Opcodes/grain4.c \
    Opcodes/loscilx.c \
    Opcodes/minmax.c \
    Opcodes/pan2.c \
    Opcodes/vaops.c \
    Opcodes/ugakbari.c \
    Opcodes/harmon.c \
    Opcodes/pitchtrack.c \
    Opcodes/partikkel.c \
    Opcodes/shape.c \
    Opcodes/tabaudio.c \
    Opcodes/tabsum.c \
    Opcodes/crossfm.c \
    Opcodes/pvlock.c \
    Opcodes/fareyseq.c \
    Opcodes/modmatrix.c \
    Opcodes/scoreline.c \
    Opcodes/ambicode1.c \
    Opcodes/arrays.c \
    Opcodes/emugens/emugens.c \
    Opcodes/emugens/scugens.c \
    Opcodes/zak.c \
    Opcodes/paulstretch.c \
    Opcodes/ftest.c \
    Opcodes/fareygen.c \
    Opcodes/quadbezier.c \
    Opcodes/ifd.c \
    Opcodes/partials.c \
    Opcodes/psynth.c \
    Opcodes/pvsbasic.c \
    Opcodes/pvscent.c \
    Opcodes/pvsdemix.c \
    Opcodes/pvs_ops.c \
    Opcodes/pvsband.c \
    Opcodes/pvsbuffer.c \
    Opcodes/pvsgendy.c \
    Opcodes/gab/tabmorph.c \
    Opcodes/gab/hvs.c \
    Opcodes/gab/newgabopc.c \
    Opcodes/dsputil.c \
    Opcodes/pvadd.c \
    Opcodes/pvinterp.c \
    Opcodes/pvocext.c \
    Opcodes/pvread.c \
    Opcodes/ugens8.c \
    Opcodes/vpvoc.c \
    Opcodes/pvoc.c \
    Opcodes/pitch.c \
    Opcodes/spectra.c \
    Opcodes/vbap.c \
    Opcodes/ambicode.c \
    Opcodes/bbcut.c \
    Opcodes/biquad.c \
    Opcodes/butter.c \
    Opcodes/clfilt.c \
    Opcodes/cross2.c \
    Opcodes/dam.c \
    Opcodes/dcblockr.c \
    Opcodes/filter.c \
    Opcodes/flanger.c \
    Opcodes/follow.c \
    Opcodes/fout.c \
    Opcodes/freeverb.c \
    Opcodes/ftconv.c \
    Opcodes/ftgen.c \
    Opcodes/gab/gab.c \
    Opcodes/gab/vectorial.c \
    Opcodes/grain.c \
    Opcodes/locsig.c \
    Opcodes/lowpassr.c \
    Opcodes/metro.c \
    Opcodes/newfils.c \
    Opcodes/nlfilt.c \
    Opcodes/oscbnk.c \
    Opcodes/pluck.c \
    Opcodes/repluck.c \
    Opcodes/reverbsc.c \
    Opcodes/seqtime.c \
    Opcodes/sndloop.c \
    Opcodes/sndwarp.c \
    Opcodes/space.c \
    Opcodes/spat3d.c \
    Opcodes/syncgrain.c \
    Opcodes/ugens7.c \
    Opcodes/ugens9.c \
    Opcodes/ugensa.c \
    Opcodes/uggab.c \
    Opcodes/ugmoss.c \
    Opcodes/ugnorman.c \
    Opcodes/ugsc.c \
    Opcodes/wave-terrain.c \
    Opcodes/wterrain2.c \
    Opcodes/stdopcod.c \
    Opcodes/dbap.c \
    Opcodes/savgol.c \
    Opcodes/remap.c \
    Opcodes/stm.c \
    Opcodes/control.c \
    Opcodes/urandom.c \
    Engine/csound_orc_semantics.c \
    Engine/csound_orc_expressions.c \
    Engine/csound_orc_optimize.c \
    Engine/csound_orc_compile.c \
    Engine/csound_orc_structs.c \
    Engine/new_orc_parser.c \
    Engine/symbtab.c

CSOUND_CXXSRCS	= \
    Opcodes/ampmidid.cpp \
    Opcodes/mixer.cpp \
    Opcodes/bformdec2.cpp \
    Opcodes/doppler.cpp \
    Opcodes/ftsamplebank.cpp \
    Opcodes/padsynth_gen.cpp \
    Opcodes/signalflowgraph.cpp \
    Opcodes/arrayops.cpp \
    Opcodes/lfsr.cpp \
    Opcodes/pvsops.cpp \
    Opcodes/trigEnvSegs.cpp \
    Opcodes/tl/fractalnoise.cpp

