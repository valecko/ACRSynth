/*
 * 86Box    A hypervisor and IBM PC system emulator that specializes in
 *          running old operating systems and software designed for IBM
 *          PC systems and compatibles from 1981 through fairly recent
 *          system designs based on the PCI bus.
 *
 *          This file is part of the 86Box distribution.
 *
 *          Gravis UltraSound emulation.
 *
 * Authors: Sarah Walker, <https://pcem-emulator.co.uk/>
 *          Miran Grca, <mgrca8@gmail.com>
 *          win2kgamer
 *          mr b0nk 500, <b0nk@b0nk.xyz>
 *
 *          Copyright 2010-2020 Sarah Walker.
 *          Copyright 2016-2025 Miran Grca.
 *          Copyright      2026 win2kgamer
 *          Copyright      2026 mr b0nk 500
 *
 * ACRSynth: the GF1 voice synthesis (32 voices from the wavetable DRAM, loops,
 * volume ramps, pan, mix rate by the active voice count) taken out of
 * src/sound/snd_gus.c of 86Box commit 397e850f8360f6b9fbadfc4f6ec2ebe85a61a1ab
 * (GPL-2.0-or-later). Only the classic GF1 (GUS / GUS MAX) is kept: no ISA
 * ports other than the voice and global registers, no DMA, IRQ, timers, MIDI
 * UART, mixer, codec or InterWave enhanced mode. The state is a subset of
 * gus_t; see gf1.c for the changes.
 */
#ifndef ACRSYNTH_GF1_H
#define ACRSYNTH_GF1_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* ACRSynth: the voice registers of gus_t */
typedef struct gf1_t {
    int reset; /* global register 0x4C: bits 0-1 = run, DAC enable */

    int      global;
    int      voice;
    uint64_t start[32];
    uint64_t end[32];
    uint64_t cur[32];
    int      rstart[32];
    int      rend[32];
    int      rcur[32];
    uint16_t freq[32];
    uint16_t rfreq[32];
    uint8_t  ctrl[32];
    uint8_t  rctrl[32];
    int      curvol[32];
    int      pan_l[32];
    int      pan_r[32];
    int      voices;

    /* ACRSynth: floating point mix (was int32_t), see gf1_poll_wave() */
    double out_l;
    double out_r;

    uint8_t *ram;
    uint32_t gus_end_ram;
} gf1_t;

/* gus_reset(): voices stopped, 14 active voices. ram: up to 1 MB (0x100000) */
void gf1_init(gf1_t *gus, uint8_t *ram, uint32_t ram_size);

/* Register ports of the card at base 0x200: 0x302 voice select,
   0x303 register select, 0x304 data low, 0x305 data high */
void    gf1_write(gf1_t *gus, uint16_t addr, uint8_t val);
uint8_t gf1_read(gf1_t *gus, uint16_t addr);

/* Mix rate of the GF1 in Hz for the active voice count (14 voices = 44.1 kHz) */
double gf1_samp_rate(const gf1_t *gus);

/* One output sample at gf1_samp_rate(): gus->out_l, gus->out_r (16-bit scale) */
void gf1_poll_wave(gf1_t *gus);

#ifdef __cplusplus
}
#endif

#endif
