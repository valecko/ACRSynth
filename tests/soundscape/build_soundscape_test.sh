#!/bin/sh
# Build and run the SoundScape (86Box) host test inside the mt32pi-build container
# (native gcc/g++, no Circle).
#   /src  = D:\Sources\CPP\ACRSynth (read-only), /out = D:\Sources\CPP\ACRSynth\out
#   /roms = D:\Sources\CPP\ACRSynth\out\win\soundscape (read-only: ensoniq.2m, scope.cod,
#           sndscape.co? – only read, never copied)
#   docker run --rm -v mt32pi-work:/work -v "D:\Sources\CPP\ACRSynth:/src:ro" -v "D:\Sources\CPP\ACRSynth\out:/out" \
#     -v "D:\Sources\CPP\ACRSynth\out\win\soundscape:/roms:ro" mt32pi-build sh /src/tests/soundscape/build_soundscape_test.sh
# Without /roms only the clean failures without ROM are checked (exit code 2).
# 86Box comes from /work/hammond/external (docker/fetch_86box.sh, pinned commit).
set -e
W=/work/hammond/external
B=/tmp/sscapetest
mkdir -p $B $W
sh /src/docker/fetch_86box.sh $W

X=$W/86Box/src
FLAGS="-O2 -iquote $X/sound/musashi -iquote $X/sound -I $X/include"
# Third-party code (Musashi, es5506): -w; the ACRSynth core with all warnings as errors
for f in m68kcpu m68kops softfloat es5506; do
    gcc $FLAGS -w -c /src/src/synth/soundscape/sscapeemu_$f.c -o $B/sscapeemu_$f.o
done
g++ $FLAGS -std=c++14 -I /src/include -Wall -Wextra -Werror -c /src/src/synth/soundscape/sscapecore.cpp -o $B/sscapecore.o
g++ -O2 -std=c++14 -I /src/include -Wall -Wextra -c /src/tests/soundscape/sscape_wav_test.cpp -o $B/sscape_wav_test.o
g++ $B/*.o -lm -o $B/sscape_wav_test

R=/roms
[ -d $R ] || R=/nonexistent
set +e
$B/sscape_wav_test $R /out
RC=$?
set -e
# 2 = no ROM: only the no-ROM checks ran (they passed)
[ $RC -eq 0 ] || [ $RC -eq 2 ]
