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
 * ACRSynth: GF1 voice synthesis from src/sound/snd_gus.c of 86Box commit
 * 397e850f8360f6b9fbadfc4f6ec2ebe85a61a1ab (GPL-2.0-or-later):
 *   gus_update_samp_rate()   -> gf1_samp_rate()
 *   gus_reset() (synth part) -> gf1_init()
 *   gus_write() 0x302-0x305  -> gf1_write() (voice and global registers)
 *   gus_read()  0x302-0x305  -> gf1_read()
 *   gus_poll_wave()          -> gf1_poll_wave()
 * The code is kept as it is, without the branches of the InterWave
 * (type == GUS_INTERWAVE), the IRQ flags (waveirqs, rampirqs), DMA, timers
 * and logging. Changes are marked "ACRSynth:":
 *   1. 16-bit samples are read with all 16 bits (86Box takes the high byte
 *      only, i.e. 8-bit precision).
 *   2. The volume and pan stage mixes in floating point (86Box truncates the
 *      scaled voice to int16_t, which leaves a few bits for quiet voices).
 *   3. Only the active voices (register 0x0E) are processed, as on the chip
 *      (86Box polls all 32 voices at the rate of the active voice count).
 */

#include <math.h>
#include <stdint.h>
#include <string.h>

#include "gf1.h"

static const int gusfreqs[] = {
    44100, 41160, 38587, 36317, 34300, 32494, 30870, 29400, 28063, 26843, 25725, 24696,
    23746, 22866, 22050, 21289, 20580, 19916, 19293
};

static double vol16bit[4096];

/* The GF1 mixes at a rate that drops with the number of active voices */
double
gf1_samp_rate(const gf1_t *gus)
{
    double rate = 44100.0;

    if (gus->voices >= 14)
        rate = (double) gusfreqs[gus->voices - 14];

    return rate;
}

void
gf1_init(gf1_t *gus, uint8_t *ram, uint32_t ram_size)
{
    int    c;
    double out = 1.0;

    memset(gus, 0, sizeof(*gus));
    gus->ram         = ram;
    gus->gus_end_ram = ram_size;

    memset(gus->ram, 0x00, (gus->gus_end_ram));

    for (c = 0; c < 32; c++) {
        gus->ctrl[c]  = 1;
        gus->rctrl[c] = 1;
        gus->rfreq[c] = 63 * 512;
    }

    for (c = 4095; c >= 0; c--) {
        vol16bit[c] = out;
        out /= 1.002709201; /* 0.0235 dB Steps */
    }

    gus->voices = 14;
}

void
gf1_write(gf1_t *gus, uint16_t addr, uint8_t val)
{
    switch (addr & 0xf0f) {
        case 0x302: /*Voice select*/
            gus->voice = val & 31;
            break;
        case 0x303: /*Global select*/
            gus->global = val;
            break;
        case 0x304: /*Global low*/
            switch (gus->global) {
                case 1: /*Frequency control*/
                    gus->freq[gus->voice] = (gus->freq[gus->voice] & 0xFF00) | val;
                    break;
                case 2: /*Start addr high*/
                    gus->start[gus->voice] = (gus->start[gus->voice] & 0x1F00FFFF) | (val << 16);
                    break;
                case 3: /*Start addr low*/
                    gus->start[gus->voice] = (gus->start[gus->voice] & 0x1FFFFF00) | val;
                    break;
                case 4: /*End addr high*/
                    gus->end[gus->voice] = (gus->end[gus->voice] & 0x1F00FFFF) | (val << 16);
                    break;
                case 5: /*End addr low*/
                    gus->end[gus->voice] = (gus->end[gus->voice] & 0x1FFFFF00) | val;
                    break;

                case 6: /*Ramp frequency*/
                    gus->rfreq[gus->voice] = (int) ((double) ((val & 63) * 512) / (double) (1 << (3 * (val >> 6))));
                    break;

                case 9: /*Current volume*/
                    gus->curvol[gus->voice] = gus->rcur[gus->voice] = (gus->rcur[gus->voice] & ~(0xff << 6)) | (val << 6);
                    break;

                case 0xA: /*Current addr high*/
                    gus->cur[gus->voice] = (gus->cur[gus->voice] & 0x1F00FFFF) | (val << 16);
                    break;
                case 0xB: /*Current addr low*/
                    gus->cur[gus->voice] = (gus->cur[gus->voice] & 0x1FFFFF00) | val;
                    break;

                default:
                    break;
            }
            break;
        case 0x305: /*Global high*/
            switch (gus->global) {
                case 0: /*Voice control*/
                    gus->ctrl[gus->voice] = val & 0x7f;
                    break;
                case 1: /*Frequency control*/
                    gus->freq[gus->voice] = (gus->freq[gus->voice] & 0xFF) | (val << 8);
                    break;
                case 2: /*Start addr high*/
                    gus->start[gus->voice] = (gus->start[gus->voice] & 0x00FFFFFF) | ((val & 0x1F) << 24);
                    break;
                case 3: /*Start addr low*/
                    gus->start[gus->voice] = (gus->start[gus->voice] & 0x1FFF00FF) | (val << 8);
                    break;
                case 4: /*End addr high*/
                    gus->end[gus->voice] = (gus->end[gus->voice] & 0x00FFFFFF) | ((val & 0x1F) << 24);
                    break;
                case 5: /*End addr low*/
                    gus->end[gus->voice] = (gus->end[gus->voice] & 0x1FFF00FF) | (val << 8);
                    break;

                case 6: /*Ramp frequency*/
                    gus->rfreq[gus->voice] = (int) ((double) ((val & 63) * (1 << 10)) / (double) (1 << (3 * (val >> 6))));
                    break;
                case 7: /*Ramp start*/
                    gus->rstart[gus->voice] = val << 14;
                    break;
                case 8: /*Ramp end*/
                    gus->rend[gus->voice] = val << 14;
                    break;
                case 9: /*Current volume*/
                    gus->curvol[gus->voice] = gus->rcur[gus->voice] = (gus->rcur[gus->voice] & ~(0xff << 14)) | (val << 14);
                    break;

                case 0xA: /*Current addr high*/
                    gus->cur[gus->voice] = (gus->cur[gus->voice] & 0x00FFFFFF) | ((val & 0x1F) << 24);
                    break;
                case 0xB: /*Current addr low*/
                    gus->cur[gus->voice] = (gus->cur[gus->voice] & 0x1FFF00FF) | (val << 8);
                    break;
                case 0xC: /*Pan*/
                    gus->pan_l[gus->voice] = 15 - (val & 0xf);
                    gus->pan_r[gus->voice] = (val & 0xf);
                    break;
                case 0xD: /*Ramp control*/
                    gus->rctrl[gus->voice] = val & 0x7F;
                    break;

                case 0xE:
                    gus->voices = (val & 63) + 1;
                    if (gus->voices > 32)
                        gus->voices = 32;
                    if (gus->voices < 14)
                        gus->voices = 14;
                    gus->global = val;
                    break;

                case 0x4c: /*Reset*/
                    gus->reset = val;
                    break;

                default:
                    break;
            }
            break;

        default:
            break;
    }
}

uint8_t
gf1_read(gf1_t *gus, uint16_t addr)
{
    switch (addr & 0xf0f) {
        case 0x302:
            return gus->voice;

        case 0x303:
            return gus->global;

        case 0x304: /*Global low*/
            switch (gus->global) {
                case 0x82: /*Start addr high*/
                    return gus->start[gus->voice] >> 16;
                case 0x83: /*Start addr low*/
                    return gus->start[gus->voice] & 0xFF;

                case 0x89: /*Current volume*/
                    return gus->rcur[gus->voice] >> 6;
                case 0x8A: /*Current addr high*/
                    return gus->cur[gus->voice] >> 16;
                case 0x8B: /*Current addr low*/
                    return gus->cur[gus->voice] & 0xFF;

                default:
                    break;
            }
            break;
        case 0x305: /*Global high*/
            switch (gus->global) {
                case 0x80: /*Voice control*/
                    return gus->ctrl[gus->voice];

                case 0x82: /*Start addr high*/
                    return gus->start[gus->voice] >> 24;
                case 0x83: /*Start addr low*/
                    return gus->start[gus->voice] >> 8;

                case 0x89: /*Current volume*/
                    return gus->rcur[gus->voice] >> 14;

                case 0x8A: /*Current addr high*/
                    return gus->cur[gus->voice] >> 24;
                case 0x8B: /*Current addr low*/
                    return gus->cur[gus->voice] >> 8;

                case 0x8C: /*Pan*/
                    return gus->pan_r[gus->voice];

                case 0x8D:
                    return gus->rctrl[gus->voice];

                case 0x4c: /*Reset*/
                    return gus->reset;

                default:
                    break;
            }
            break;

        default:
            break;
    }
    return 0xff;
}

/* ACRSynth: one sample of the DRAM as signed 16-bit (8-bit data << 8) */
static inline int32_t
gf1_ram8(const gf1_t *gus, uint32_t addr)
{
    return (int32_t) (int8_t) ((gus->ram[addr] ^ 0x80) - 0x80) * 256;
}

static inline int32_t
gf1_ram16(const gf1_t *gus, uint32_t addr)
{
    return (int32_t) (int16_t) (gus->ram[addr] | (gus->ram[addr + 1] << 8));
}

void
gf1_poll_wave(gf1_t *gus)
{
    uint32_t addr;
    int32_t  v;  /* ACRSynth: voice sample in 16-bit units */
    double   vd; /* ACRSynth: after the volume */
    int32_t  vl;
    uint32_t gus_addr_mask = 0xfffff;

    gus->out_l = gus->out_r = 0;

    if ((gus->reset & 3) != 3)
        return;
    /* ACRSynth: only the active voices (was d < 32) */
    for (uint8_t d = 0; d < gus->voices; d++) {
        if (!(gus->ctrl[d] & 3)) {
            int16_t tempfreq = gus->freq[d];
            if (gus->ctrl[d] & 4) {
                addr = gus->cur[d] >> 9;
                addr = (addr & 0xC0000) | ((addr << 1) & 0x3FFFE);
                /* ACRSynth: the whole 16-bit sample (86Box reads addr + 1 and
                   addr + 3, the high bytes only) */
                if (!(tempfreq >> 10)) {
                    /* Interpolate */
                    if (((addr + 1) & gus_addr_mask) < gus->gus_end_ram)
                        vl = gf1_ram16(gus, addr & gus_addr_mask) * (511 - (gus->cur[d] & 511));
                    else
                        vl = 0;

                    if (((addr + 3) & gus_addr_mask) < gus->gus_end_ram)
                        vl += gf1_ram16(gus, (addr + 2) & gus_addr_mask) * (gus->cur[d] & 511);

                    v = vl >> 9;
                } else if (((addr + 1) & gus_addr_mask) < gus->gus_end_ram)
                    v = gf1_ram16(gus, addr & gus_addr_mask);
                else
                    v = 0x0000;
            } else {
                if (!(tempfreq >> 10)) {
                    /* Interpolate */
                    if (((gus->cur[d] >> 9) & gus_addr_mask) < gus->gus_end_ram)
                        vl = gf1_ram8(gus, (gus->cur[d] >> 9) & gus_addr_mask) * (511 - (gus->cur[d] & 511));
                    else
                        vl = 0;

                    if ((((gus->cur[d] >> 9) + 1) & gus_addr_mask) < gus->gus_end_ram)
                        vl += gf1_ram8(gus, ((gus->cur[d] >> 9) + 1) & gus_addr_mask) * (gus->cur[d] & 511);

                    v = vl >> 9;
                } else if (((gus->cur[d] >> 9) & gus_addr_mask) < gus->gus_end_ram)
                    v = gf1_ram8(gus, (gus->cur[d] >> 9) & gus_addr_mask);
                else
                    v = 0x0000;
            }

            int temp_rcur = gus->rcur[d];

            /* ACRSynth: in floating point and 16-bit units (was
               v = (int16_t) (float) (v) *24.0 * vol16bit[...] with 8-bit v) */
            if ((temp_rcur >> 14) > 4095)
                vd = v * (24.0 / 256.0) * vol16bit[4095];
            else
                vd = v * (24.0 / 256.0) * vol16bit[(temp_rcur >> 10) & 4095];

            gus->out_l += (vd * gus->pan_l[d]) / 7;
            gus->out_r += (vd * gus->pan_r[d]) / 7;

            if (gus->ctrl[d] & 0x40) {
                gus->cur[d] -= (tempfreq >> 1);
                if (gus->cur[d] <= gus->start[d]) {
                    int diff = gus->start[d] - gus->cur[d];

                    if (gus->ctrl[d] & 8) {
                        if (gus->ctrl[d] & 0x10)
                            gus->ctrl[d] ^= 0x40;
                        gus->cur[d] = (gus->ctrl[d] & 0x40) ? (gus->end[d] - diff) : (gus->start[d] + diff);
                    } else if (!(gus->rctrl[d] & 4)) {
                        gus->ctrl[d] |= 1;
                        gus->cur[d] = (gus->ctrl[d] & 0x40) ? gus->end[d] : gus->start[d];
                    }
                }
            } else {
                gus->cur[d] += (tempfreq >> 1);

                if (gus->cur[d] >= gus->end[d]) {
                    int diff = gus->cur[d] - gus->end[d];

                    if (gus->ctrl[d] & 8) {
                        if (gus->ctrl[d] & 0x10)
                            gus->ctrl[d] ^= 0x40;
                        gus->cur[d] = (gus->ctrl[d] & 0x40) ? (gus->end[d] - diff) : (gus->start[d] + diff);
                    } else if (!(gus->rctrl[d] & 4)) {
                        gus->ctrl[d] |= 1;
                        gus->cur[d] = (gus->ctrl[d] & 0x40) ? gus->end[d] : gus->start[d];
                    }
                }
            }
        }
        if (!(gus->rctrl[d] & 3)) {
            if (gus->rctrl[d] & 0x40) {
                gus->rcur[d] -= gus->rfreq[d];
                if (gus->rcur[d] <= gus->rstart[d]) {
                    int diff = gus->rstart[d] - gus->rcur[d];
                    if (!(gus->rctrl[d] & 8)) {
                        gus->rctrl[d] |= 1;
                        gus->rcur[d] = (gus->rctrl[d] & 0x40) ? gus->rstart[d] : gus->rend[d];
                    } else {
                        if (gus->rctrl[d] & 0x10)
                            gus->rctrl[d] ^= 0x40;
                        gus->rcur[d] = (gus->rctrl[d] & 0x40) ? (gus->rend[d] - diff) : (gus->rstart[d] + diff);
                    }
                }
            } else {
                gus->rcur[d] += gus->rfreq[d];
                if (gus->rcur[d] >= gus->rend[d]) {
                    int diff = gus->rcur[d] - gus->rend[d];
                    if (!(gus->rctrl[d] & 8)) {
                        gus->rctrl[d] |= 1;
                        gus->rcur[d] = (gus->rctrl[d] & 0x40) ? gus->rstart[d] : gus->rend[d];
                    } else {
                        if (gus->rctrl[d] & 0x10)
                            gus->rctrl[d] ^= 0x40;
                        gus->rcur[d] = (gus->rctrl[d] & 0x40) ? (gus->rend[d] - diff) : (gus->rstart[d] + diff);
                    }
                }
            }
        }
    }
}
