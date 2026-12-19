/*
 * emu8k_port.h
 *
 * ACRSynth: stand-ins for the 86Box headers that snd_emu8k.c includes
 * (86box.h, device.h, io.h, mem.h, rom.h, sound.h, snd_worker.h, timer.h,
 * plat_unused.h). ACRSynth drives the chip directly through emu8k_outw() /
 * emu8k_inw() and renders it in one thread, so the port handlers, the ROM file,
 * the timers and the sound worker are never used; the stand-ins only let the
 * unchanged chip code compile. The ROM is copied into emu8k_t.rom by the caller
 * after emu8k_init().
 */
#ifndef EMU8K_PORT_H
#define EMU8K_PORT_H

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

/* sound.h: the wavetable runs at 44.1 kHz, buffer of 1/45 s */
#define FREQ_44100 44100
#define WT_FREQ    FREQ_44100
#define WTBUFLEN   (WT_FREQ / 45)
/* Only used by the PCI voice path (emu8k_pci_voice_tick), not by ACRSynth */
#define SOUND_FREQ 48000

/* The chip always gets its own clock (emu8k_t.clock), the shared one is unused. */
#define wavetable_pos_global 0

/* plat_unused.h */
#ifndef UNUSED
#    define UNUSED(arg) __attribute__((unused)) arg
#endif

/* 86box.h, rom.h: no ROM file (the caller fills emu8k_t.rom), no fatal exit */
#define fatal(...)            ((void) 0)
#define pclog(...)            ((void) 0)
#define rom_fopen(path, mode) ((FILE *) NULL)

/* No state dump (EMU8K_STATE_DUMP): no environment on the Pi */
#define getenv(name) ((char *) NULL)

/* io.h: the chip is not mapped to ports (emu_addr = 0) */
#define io_sethandler(...)    ((void) 0)
#define io_removehandler(...) ((void) 0)

/* timer.h, snd_worker.h: emu8k_use_worker() is never called, emu8k_t.wk stays NULL */
typedef struct pc_timer_t {
    int unused;
} pc_timer_t;
typedef struct snd_worker_t snd_worker_t;
#define timer_add(...)         ((void) 0)
#define timer_on_auto(...)     ((void) 0)
#define snd_worker_create(...) ((snd_worker_t *) NULL)
#define snd_worker_write(...)  ((void) 0)
#define snd_worker_sync(...)   ((void) 0)
#define snd_worker_advance(...) ((void) 0)
#define snd_worker_reset(...)  ((void) 0)
#define snd_worker_close(...)  ((void) 0)

#endif /* EMU8K_PORT_H */
