#!/bin/sh
# Překlad a spuštění host testu enginu Granular v kontejneru mt32pi-build (nativní g++, bez Circle).
#   docker run --rm -v mt32pi-work:/work:ro -v "D:\Sources\CPP\ACRSynth:/src:ro" -v "D:\Sources\CPP\ACRSynth\out:/out" mt32pi-build sh /src/tests/granular/build_granular_test.sh
# Beads / Clouds (eurorack) a stmlib z /work/hammond/external (stejné commity jako submoduly),
# jádro src/synth/granular/*.cpp s -Wall -Wextra -Werror. Testovací WAV jdou do /out/win/granular.
set -e
W=/work/hammond/external
B=/tmp/granulartest
mkdir -p $B /out/win/granular
F="-O2 -std=c++14 -DTEST -include /src/include/plaitscompat/plaits_prefix.h -iquote $W/eurorack -iquote $W"

# Beads (jen bloky DSP, které engine používá) a stmlib
for f in beads/dsp/trigger_generator beads/dsp/mu_law beads/resources; do
    g++ $F -w -c $W/eurorack/$f.cc -o $B/$(echo $f | tr / _).o
done
for f in dsp/units utils/random dsp/atan; do
    g++ $F -w -c $W/stmlib/$f.cc -o $B/stmlib_$(basename $f).o
done
# Clouds jen pro srovnávací měření
for f in clouds/dsp/granular_processor clouds/dsp/correlator clouds/dsp/mu_law clouds/dsp/pvoc/frame_transformation \
         clouds/dsp/pvoc/phase_vocoder clouds/dsp/pvoc/stft clouds/resources; do
    g++ $F -w -c $W/eurorack/$f.cc -o $B/$(echo $f | tr / _).o
done
g++ $F -w -c /src/tests/granular/clouds_bench.cpp -o $B/clouds_bench.o

for f in /src/src/synth/granular/*.cpp; do
    g++ $F -I /src/include -Wall -Wextra -Werror -Wno-unused-local-typedefs -c $f -o $B/$(basename $f .cpp).o
done
g++ -O2 -std=c++14 -I /src/include -Wall -Wextra -c /src/tests/granular/granular_test.cpp -o $B/granular_test.o
g++ $B/*.o -lm -o $B/granular_test
$B/granular_test /out
