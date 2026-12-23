/*
 * gkick_acrsynth.c
 *
 * ACRSynth: funkce, které převzaté DSP Geonkicku (src/synth/geonkick/dsp)
 * potřebuje z geonkick.c (ten se nepřebírá – instance, vlákna, JACK).
 *
 * This file is part of ACRSynth (mt32-pi fork), GPLv3+.
 */

#include "dsp/geonkick_internal.h"

/* Generátor šumu oscilátorů: algoritmus rand_r() z glibc (Geonkick na Linuxu
 * volá rand_r), aby šum zněl stejně na Pi (newlib) i ve Windows (MinGW). */
int geonkick_rand(unsigned int *seed)
{
        unsigned int next = *seed;
        int result;

        next *= 1103515245u;
        next += 12345u;
        result = (int)((next / 65536u) % 2048u);

        next *= 1103515245u;
        next += 12345u;
        result <<= 10;
        result ^= (int)((next / 65536u) % 1024u);

        next *= 1103515245u;
        next += 12345u;
        result <<= 10;
        result ^= (int)((next / 65536u) % 1024u);

        *seed = next;
        return result;
}

/* Hlášky DSP jsou vypnuté (úrovně GKICK_LIB_LOG_* nejsou definované). */
void gkick_log_msg(const char *message, ...)
{
        (void)message;
}
