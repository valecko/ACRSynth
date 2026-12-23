/*
 * gkick_pthread.h
 *
 * ACRSynth: no-op replacement of the pthread mutex calls used by the Geonkick
 * DSP objects (oscillator, filter, distortion). In ACRSynth the objects are
 * owned by one renderer (CGeonkickCore) and used from one thread at a time
 * (rendering of a kit outside the audio callback), and there are no threads
 * on bare metal (Circle). Names are mapped to gkick_acr_* so a real
 * <pthread.h> elsewhere in the build cannot clash.
 *
 * This file is part of ACRSynth (mt32-pi fork), GPLv3+.
 */

#ifndef GKICK_PTHREAD_H
#define GKICK_PTHREAD_H

typedef int gkick_acr_mutex_t;

static inline int gkick_acr_mutex_init(gkick_acr_mutex_t *m, const void *attr)
{
        (void)attr;
        *m = 0;
        return 0;
}

static inline int gkick_acr_mutex_op(gkick_acr_mutex_t *m)
{
        (void)m;
        return 0;
}

#define pthread_mutex_t gkick_acr_mutex_t
#define pthread_mutex_init gkick_acr_mutex_init
#define pthread_mutex_destroy gkick_acr_mutex_op
#define pthread_mutex_lock gkick_acr_mutex_op
#define pthread_mutex_unlock gkick_acr_mutex_op
#define pthread_mutex_trylock gkick_acr_mutex_op

#endif /* GKICK_PTHREAD_H */
