#!/bin/sh
# Build and run the Solina host test inside the mt32pi-build container (native g++, no Circle).
#   /src = the repository (read-only), /out = its out folder (WAVs to /out/solina)
#   docker run --rm -v "<repo>:/src:ro" -v "<repo>\out:/out" mt32pi-build sh /src/tests/solina/build_solina_test.sh
set -e
B=/tmp/solinatest
mkdir -p $B /out/solina
P=/src/src/synth/solina/picofacesm
D="-DSOLINA_HOST_BUILD -DSAMPLES_PER_BUFFER=64"
# PicoFaceSM DSP (third-party code, C++14 like the kernel)
for f in solina solina_ensemble solina_keyboard solina_phaser solina_registers; do
    g++ -O2 -std=gnu++14 $D -Wall -Wextra -I $P -c $P/solina/$f.cpp -o $B/$f.o
done
# Our code with all warnings as errors
g++ -O2 -std=gnu++14 $D -I /src/include -I $P -Wall -Wextra -Werror -c /src/src/synth/solina/solinacore.cpp -o $B/solinacore.o
g++ -O2 -std=gnu++14 -I /src/include -Wall -Wextra -c /src/tests/solina/solina_wav_test.cpp -o $B/solina_wav_test.o
g++ $B/*.o -lm -o $B/solina_wav_test
$B/solina_wav_test /out/solina
