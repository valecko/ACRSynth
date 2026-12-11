// ACRSynth: newlib v Circle nemá sys/mman.h. Pure Data volá jen mlockall /
// munlockall (zamčení paměti při realtime prioritě); náhrady v
// src/synth/pd/pdcompat.c nic nedělají.
#ifndef _pd_sys_mman_h
#define _pd_sys_mman_h
#define MCL_CURRENT	1
#define MCL_FUTURE	2
#ifdef __cplusplus
extern "C" {
#endif
int mlockall(int flags);
int munlockall(void);
#ifdef __cplusplus
}
#endif
#endif
