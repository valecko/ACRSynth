//
// pthread.h
//
// ACRSynth: newlib v Circle má jen typy vláken (_POSIX_THREADS není definované),
// funkce ne. Pure Data se překládá s PDTHREADS=0 (zámek drží CPdSynth), vlákna
// používají jen readsf~ / writesf~ (čtení a zápis souboru na pozadí). Náhrady v
// src/synth/pd/pdcompat.c: mutexy a podmínky nic nedělají, pthread_create vrací
// EAGAIN – readsf~ / writesf~ pak jen mlčí (kernel a kontrola aarch64).
//

#ifndef _pd_pthread_h
#define _pd_pthread_h

#include_next <pthread.h>

#if !defined(_POSIX_THREADS)

#include <sys/types.h>
#include <time.h>

#ifdef __cplusplus
extern "C" {
#endif

#ifndef PTHREAD_MUTEX_INITIALIZER
#define PTHREAD_MUTEX_INITIALIZER 0
#endif

int pthread_create(pthread_t* thread, const pthread_attr_t* attr, void* (*start)(void*), void* arg);
int pthread_join(pthread_t thread, void** ret);
pthread_t pthread_self(void);
int pthread_equal(pthread_t a, pthread_t b);
int pthread_mutex_init(pthread_mutex_t* mutex, const pthread_mutexattr_t* attr);
int pthread_mutex_destroy(pthread_mutex_t* mutex);
int pthread_mutex_lock(pthread_mutex_t* mutex);
int pthread_mutex_trylock(pthread_mutex_t* mutex);
int pthread_mutex_unlock(pthread_mutex_t* mutex);
int pthread_cond_init(pthread_cond_t* cond, const pthread_condattr_t* attr);
int pthread_cond_destroy(pthread_cond_t* cond);
int pthread_cond_wait(pthread_cond_t* cond, pthread_mutex_t* mutex);
int pthread_cond_timedwait(pthread_cond_t* cond, pthread_mutex_t* mutex, const struct timespec* abstime);
int pthread_cond_signal(pthread_cond_t* cond);

#ifdef __cplusplus
}
#endif

#endif

#endif
