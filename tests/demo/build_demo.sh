#!/bin/sh
# Build and run the ACRSynth sound demos inside the mt32pi-build container (native gcc/g++).
#   /src = D:\Sources\CPP\ACRSynth (read-only), /out = D:\Sources\CPP\ACRSynth\out
# Engine sources come from the clones in /work/hammond (docker/build_hammond.sh).
# Output: /out/demo/<engine>.wav + <engine>.txt (start time and name of every sound).
set -e
W=/work/hammond/external
D=/src/tests/demo
B=/tmp/demo
O=/out/demo
mkdir -p $B $O
CXX="g++ -O2 -std=c++14 -w -I /src/include -I $D"

echo "== build hammond"
SB=$W/setBfree
for f in src/tonegen.c src/vibrato.c src/midi.c src/program.c src/pgmParser.c src/cfgParser.c src/state.c \
         b_overdrive/overdrive.c b_reverb/reverb.c b_whirl/whirl.c b_whirl/eqcomp.c; do
    gcc -O2 -std=gnu99 -w -DNDEBUG -DSHAREDIR=\".\" -I $SB/src -I $SB/b_overdrive -I $SB/b_reverb -I $SB/b_whirl \
        -c $SB/$f -o $B/sb_$(basename $f .c).o
done
$CXX -I $SB/src -I $SB/b_overdrive -I $SB/b_reverb -I $SB/b_whirl $D/demo_hammond.cpp $B/sb_*.o -lm -o $B/demo_hammond

echo "== build dexed"
DX=$W/Synth_Dexed
$CXX -D__circle__ -I /src/tests/dexed/compat -I /src/include/dexedcompat -I $DX/src -I $DX/examples/Banks \
    $DX/src/PluginFx.cpp $DX/src/dexed.cpp $DX/src/dx7note.cpp $DX/src/env.cpp $DX/src/exp2.cpp $DX/src/fm_core.cpp \
    $DX/src/fm_op_kernel.cpp $DX/src/freqlut.cpp $DX/src/lfo.cpp $DX/src/pitchenv.cpp $DX/src/porta.cpp $DX/src/sin.cpp \
    $DX/src/EngineMkI.cpp $DX/src/EngineMsfa.cpp $DX/src/EngineOpl.cpp $D/demo_dexed.cpp -o $B/demo_dexed

echo "== build opl3"
YM=$W/ymfm/src
$CXX -isystem $YM $YM/ymfm_opl.cpp $YM/ymfm_adpcm.cpp $YM/ymfm_pcm.cpp /src/src/synth/opl3/oplmidi.cpp $D/demo_opl3.cpp -o $B/demo_opl3

echo "== build minisynth"
MS=$W/minisynth
$CXX -DRASPPI=3 -include /src/tests/minisynth/compat/minisynth_prefix.h -I /src/tests/minisynth/compat -iquote $MS/src \
    $MS/src/amplifier.cpp $MS/src/envelopegenerator.cpp $MS/src/filter.cpp $MS/src/mixer.cpp $MS/src/oscillator.cpp \
    $MS/src/parameter.cpp $MS/src/patch.cpp $MS/src/reverbmodule.cpp $MS/src/voice.cpp \
    /src/src/synth/minisynth/minisynthcore.cpp $D/demo_minisynth.cpp -o $B/demo_minisynth

echo "== build open303"
O3=$W/open303/Source/DSPCode
gcc -O2 -w -c $O3/fft4g.c -o $B/fft4g.o
$CXX -fno-strict-aliasing -include /src/include/open303compat/open303_prefix.h -iquote $O3 \
    $O3/rosic_*.cpp $O3/GlobalFunctions.cpp $B/fft4g.o /src/src/synth/open303/open303core.cpp $D/demo_open303.cpp -o $B/demo_open303

echo "== build plaits"
PLAITS_SRCS="$(find $W/eurorack/plaits/dsp -name '*.cc') $W/eurorack/plaits/resources.cc $W/stmlib/dsp/units.cc $W/stmlib/utils/random.cc"
$CXX -DTEST -include /src/include/plaitscompat/plaits_prefix.h -iquote $W/eurorack -iquote $W \
    $PLAITS_SRCS /src/src/synth/plaits/plaitscore.cpp $D/demo_plaits.cpp -o $B/demo_plaits

echo "== build amy"
A=$W/amy/src
AMY_DEFS="-DAMY_NO_MINIAUDIO -DAMY_HOST_MIDI -DAMY_WAVETABLE"
AMY_OBJS=""
for f in algorithms amy envelope examples parse filters oscillators pcm interp_partials custom delay \
         log2_exp2 patches transfer sequencer instrument amy_midi api midi_mappings cv_trigger note_output; do
    gcc -O2 -std=gnu11 -w $AMY_DEFS -I $A -c $A/$f.c -o $B/amy_$f.o
    AMY_OBJS="$AMY_OBJS $B/amy_$f.o"
done
gcc -O2 -std=gnu11 -w $AMY_DEFS -I $A -I /src/include -c /src/src/synth/amy/amyglue.c -o $B/amyglue.o
$CXX /src/src/synth/amy/amycore.cpp $D/demo_amy.cpp $B/amyglue.o $AMY_OBJS -lm -lpthread -o $B/demo_amy

echo "== render"
$B/demo_hammond $O/hammond /src/sdcard/hammond/default.cfg /src/sdcard/hammond/default.pgm
$B/demo_dexed $O/dexed
$B/demo_opl3 $O/opl3
$B/demo_minisynth $O/minisynth $MS/config
$B/demo_open303 $O/open303
$B/demo_plaits $O/plaits
$B/demo_amy $O/amy
