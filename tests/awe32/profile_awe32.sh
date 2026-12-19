# Profil zátěže host testu AWE32 (gprof): které funkce čipu EMU8000 berou čas.
# Použito 2026-12-18 k nálezu drahého výpočtu koeficientů filtru (update_chunk).
# Spuštění (PowerShell): docker run --rm -v "D:\Sources\CPP\ACRSynth:/src:ro" -v "D:\Sources\CPP\ACRSynth\out\win\soundfonts\Cards:/banks:ro" mt32pi-build sh /src/tests/awe32/profile_awe32.sh
set -e
B=/tmp/p; mkdir -p $B; S=/src/src/synth/awe32
gcc -O2 -pg -std=gnu11 -w -c $S/emu8k/snd_emu8k.c -o $B/snd_emu8k.o
for f in sf2bank awe32core; do g++ -O2 -pg -std=c++14 -I /src/include -c $S/$f.cpp -o $B/$f.o; done
g++ -O2 -pg -std=c++14 -I /src/include -c /src/tests/awe32/awe32_wav_test.cpp -o $B/t.o
g++ -pg $B/*.o -lm -o $B/t
cd $B && ./t /none /banks $B > /dev/null || true
gprof -b -p ./t gmon.out | head -25
