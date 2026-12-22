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
 * The code is kept as it is (type == GUS_INTERWAVE is gus->interwave),
 * without the IRQ flags (waveirqs, rampirqs), DMA, LMC, timers and logging.
 * Changes are marked "ACRSynth:":
 *   1. 16-bit samples are read with all 16 bits (86Box takes the high byte
 *      only, i.e. 8-bit precision).
 *   2. The volume and pan stage mixes in floating point (86Box truncates the
 *      scaled voice to int16_t, which leaves a few bits for quiet voices).
 *   3. Only the active voices (register 0x0E) are processed, as on the chip
 *      (86Box polls all 32 voices at the rate of the active voice count).
 *   4. InterWave LFO: the control bits are decoded as (ctrl >> 15) & 1 etc.
 *      (86Box has ctrl & 0x8000 >> 15, i.e. ctrl & 1, for all four flags),
 *      the 14-bit magnitude times the 13-bit depth is scaled to 7 bits
 *      (86Box masks (magnitude * depth) >> 8 to 7 bits, which wraps for a
 *      depth above 2), a negative volume LFO lowers the volume (86Box ORs
 *      0x07 << 19 into it), a depth ramp step that lands exactly on the
 *      final depth ends there (86Box leaves it one step short) and the LFO
 *      block must lie in the DRAM.
 *   5. InterWave u-law voices give the 16-bit value of the u-law byte (86Box
 *      flips bit 7 of it and scales it as an 8-bit sample).
 *   6. ROM voices (synth mode bit 7) are read from the ROM in enhanced mode
 *      only, also the bounds check (86Box checks the ROM size whenever the
 *      bit is set).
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

/* The GF1 mixes at a rate that drops with the number of active voices (the
   InterWave's enhanced mode stays at 44.1 kHz) */
double
gf1_samp_rate(const gf1_t *gus)
{
    double rate = 44100.0;

    if ((gus->voices >= 14) && !(gus->interwave && gus->iw_enhanced))
        rate = (double) gusfreqs[gus->voices - 14];

    return rate;
}

void
gf1_init(gf1_t *gus, uint8_t *ram, uint32_t ram_size, uint8_t *rom, uint32_t rom_size, int interwave)
{
    int    c;
    double out = 1.0;

    memset(gus, 0, sizeof(*gus));
    gus->ram         = ram;
    gus->gus_end_ram = ram_size;
    /* ACRSynth: the sample ROM of the InterWave (86Box: IWROM.BIN, 1 MB) */
    gus->rom         = rom;
    gus->gus_end_rom = rom ? rom_size : 0;
    gus->interwave   = interwave;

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
            if (gus->interwave)
                gus->voice_autoinc = val & 0x80;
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
                    if (gus->interwave && gus->iw_enhanced)
                        gus->start[gus->voice] = (gus->start[gus->voice] & 0x1FF00FFFF) | (val << 16);
                    else
                        gus->start[gus->voice] = (gus->start[gus->voice] & 0x1F00FFFF) | (val << 16);
                    break;
                case 3: /*Start addr low*/
                    if (gus->interwave && gus->iw_enhanced)
                        gus->start[gus->voice] = (gus->start[gus->voice] & 0x1FFFFFF00) | val;
                    else
                        gus->start[gus->voice] = (gus->start[gus->voice] & 0x1FFFFF00) | val;
                    break;
                case 4: /*End addr high*/
                    if (gus->interwave && gus->iw_enhanced)
                        gus->end[gus->voice] = (gus->end[gus->voice] & 0x1FF00FFFF) | (val << 16);
                    else
                        gus->end[gus->voice] = (gus->end[gus->voice] & 0x1F00FFFF) | (val << 16);
                    break;
                case 5: /*End addr low*/
                    if (gus->interwave && gus->iw_enhanced)
                        gus->end[gus->voice] = (gus->end[gus->voice] & 0x1FFFFFF00) | val;
                    else
                        gus->end[gus->voice] = (gus->end[gus->voice] & 0x1FFFFF00) | val;
                    break;

                case 6: /*Ramp frequency*/
                    gus->rfreq[gus->voice] = (int) ((double) ((val & 63) * 512) / (double) (1 << (3 * (val >> 6))));
                    break;

                case 9: /*Current volume*/
                    gus->curvol[gus->voice] = gus->rcur[gus->voice] = (gus->rcur[gus->voice] & ~(0xff << 6)) | (val << 6);
                    break;

                case 0xA: /*Current addr high*/
                    if (gus->interwave && gus->iw_enhanced)
                        gus->cur[gus->voice] = (gus->cur[gus->voice] & 0x1FF00FFFF) | (val << 16);
                    else
                        gus->cur[gus->voice] = (gus->cur[gus->voice] & 0x1F00FFFF) | (val << 16);
                    break;
                case 0xB: /*Current addr low*/
                    if (gus->interwave && gus->iw_enhanced)
                        gus->cur[gus->voice] = (gus->cur[gus->voice] & 0x1FFFFFF00) | val;
                    else
                        gus->cur[gus->voice] = (gus->cur[gus->voice] & 0x1FFFFF00) | val;
                    break;

                case 0xC: /* Right Offset (InterWave) */
                    if (gus->interwave && (gus->synth_mode[gus->voice] & 0x20)) {
                        gus->r_offset[gus->voice] = val | (gus->r_offset[gus->voice] & 0xFF00);
                        gus->pan_r[gus->voice]    = 0xFFF - (gus->r_offset[gus->voice] >> 4);
                    }
                    break;

                case 0x11: /* Synthesizer Effects Address High */
                    if (gus->interwave)
                        gus->effects_addr[gus->voice] = (gus->effects_addr[gus->voice] & 0x1FF00FFFF) | (val << 16);
                    break;
                case 0x12: /* Synthesizer Effects Address Low */
                    if (gus->interwave)
                        gus->effects_addr[gus->voice] = (gus->effects_addr[gus->voice] & 0x1FFFFFF00) | val;
                    break;
                case 0x13: /* Synthesizer Left Offset */
                    if (gus->interwave)
                        gus->l_offset[gus->voice] = (gus->l_offset[gus->voice] & 0xFF00) | val;
                    if (gus->interwave && (gus->synth_mode[gus->voice] & 0x20))
                        gus->pan_l[gus->voice] = 0xFFF - (gus->l_offset[gus->voice] >> 4);
                    break;
                case 0x16: /* Synthesizer Effects Volume */
                    if (gus->interwave)
                        gus->effects_vol[gus->voice] = (gus->effects_vol[gus->voice] & 0xFF00) | val;
                    break;
                case 0x1a: /* Synthesizer LFO Base Address */
                    if (gus->interwave)
                        gus->lfo_base = (gus->lfo_base & 0xFF00) | val;
                    break;
                case 0x1b: /* Synthesizer Right Offset Final Value */
                    if (gus->interwave)
                        gus->r_offset_final[gus->voice] = (gus->r_offset_final[gus->voice] & 0xFF00) | val;
                    break;
                case 0x1c: /* Synthesizer Left Offset Final Value */
                    if (gus->interwave)
                        gus->l_offset_final[gus->voice] = (gus->l_offset_final[gus->voice] & 0xFF00) | val;
                    break;
                case 0x1d: /* Synthesizer Effects Volume Final Value */
                    if (gus->interwave)
                        gus->effects_vol_final[gus->voice] = (gus->effects_vol_final[gus->voice] & 0xFF00) | val;
                    break;

                default:
                    break;
            }
            if (gus->interwave && gus->voice_autoinc) {
                gus->voice++;
                gus->voice &= 0x1f;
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
                    if (gus->interwave && gus->iw_enhanced)
                        gus->start[gus->voice] = (gus->start[gus->voice] & 0x180FFFFFF) | ((val & 0x7F) << 24);
                    else
                        gus->start[gus->voice] = (gus->start[gus->voice] & 0x00FFFFFF) | ((val & 0x1F) << 24);
                    break;
                case 3: /*Start addr low*/
                    if (gus->interwave && gus->iw_enhanced)
                        gus->start[gus->voice] = (gus->start[gus->voice] & 0x1FFFF00FF) | (val << 8);
                    else
                        gus->start[gus->voice] = (gus->start[gus->voice] & 0x1FFF00FF) | (val << 8);
                    break;
                case 4: /*End addr high*/
                    if (gus->interwave && gus->iw_enhanced)
                        gus->end[gus->voice] = (gus->end[gus->voice] & 0x180FFFFFF) | ((val & 0x7F) << 24);
                    else
                        gus->end[gus->voice] = (gus->end[gus->voice] & 0x00FFFFFF) | ((val & 0x1F) << 24);
                    break;
                case 5: /*End addr low*/
                    if (gus->interwave && gus->iw_enhanced)
                        gus->end[gus->voice] = (gus->end[gus->voice] & 0x1FFFF00FF) | (val << 8);
                    else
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
                    if (gus->interwave && gus->iw_enhanced)
                        gus->cur[gus->voice] = (gus->cur[gus->voice] & 0x180FFFFFF) | ((val & 0x7F) << 24);
                    else
                        gus->cur[gus->voice] = (gus->cur[gus->voice] & 0x00FFFFFF) | ((val & 0x1F) << 24);
                    break;
                case 0xB: /*Current addr low*/
                    if (gus->interwave && gus->iw_enhanced)
                        gus->cur[gus->voice] = (gus->cur[gus->voice] & 0x1FFFF00FF) | (val << 8);
                    else
                        gus->cur[gus->voice] = (gus->cur[gus->voice] & 0x1FFF00FF) | (val << 8);
                    break;
                case 0xC: /*Pan*/
                    if (gus->interwave && (gus->synth_mode[gus->voice] & 0x20)) {
                        gus->r_offset[gus->voice] = (val << 8) | (gus->r_offset[gus->voice] & 0xFF);
                        gus->pan_r[gus->voice]    = 0xFFF - (gus->r_offset[gus->voice] >> 4);
                    } else {
                        gus->pan_l[gus->voice] = 15 - (val & 0xf);
                        gus->pan_r[gus->voice] = (val & 0xf);
                    }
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
                    if (!gus->interwave)
                        gus->global = val;
                    break;

                case 0x10: /* Synthesizer Upper Address */
                    if (gus->interwave) {
                        gus->synth_upper[gus->voice]  = val;
                        gus->start[gus->voice]        = (gus->start[gus->voice] & 0x7FFFFFFF) | ((uint64_t) (val & 0x03) << 31);
                        gus->end[gus->voice]          = (gus->end[gus->voice] & 0x7FFFFFFF) | ((uint64_t) (val & 0x03) << 31);
                        gus->cur[gus->voice]          = (gus->cur[gus->voice] & 0x7FFFFFFF) | ((uint64_t) (val & 0x03) << 31);
                        gus->effects_addr[gus->voice] = (gus->effects_addr[gus->voice] & 0x7FFFFFFF) | ((uint64_t) (val & 0x03) << 31);
                    }
                    break;
                case 0x11: /* Synthesizer Effects Address High */
                    if (gus->interwave)
                        gus->effects_addr[gus->voice] = (gus->effects_addr[gus->voice] & 0x180FFFFFF) | ((val & 0x7F) << 24);
                    break;
                case 0x12: /* Synthesizer Effects Address Low */
                    if (gus->interwave)
                        gus->effects_addr[gus->voice] = (gus->effects_addr[gus->voice] & 0x1FFFF00FF) | (val << 8);
                    break;
                case 0x13: /* Synthesizer Left Offset */
                    if (gus->interwave)
                        gus->l_offset[gus->voice] = (gus->l_offset[gus->voice] & 0xFF) | (val << 8);
                    if (gus->interwave && (gus->synth_mode[gus->voice] & 0x20))
                        gus->pan_l[gus->voice] = 0xFFF - (gus->l_offset[gus->voice] >> 4);
                    break;
                case 0x14: /* Synthesizer Effects Output Accumulator Select */
                    if (gus->interwave && gus->iw_enhanced)
                        gus->effects_accum[gus->voice] = val;
                    else
                        gus->effects_accum[gus->voice] = 0;
                    break;
                case 0x15: /* Synthesizer Mode */
                    if (gus->interwave)
                        gus->synth_mode[gus->voice] = val;
                    break;
                case 0x16: /* Synthesizer Effects Volume */
                    if (gus->interwave)
                        gus->effects_vol[gus->voice] = (gus->effects_vol[gus->voice] & 0xFF) | (val << 8);
                    break;
                case 0x17: /* Synthesizer Frequency LFO */
                    if (gus->interwave)
                        gus->lfo_freq[gus->voice] = val;
                    break;
                case 0x18: /* Synthesizer Volume LFO */
                    if (gus->interwave)
                        gus->lfo_vol[gus->voice] = val;
                    break;
                case 0x19: /* Synthesizer Global Mode */
                    if (gus->interwave) {
                        gus->synth_global = val;
                        gus->iw_enhanced  = val & 0x01;
                        if (val & 0x02) {
                            gus->lfo_cur_voice = 0;
                            gus->lfo_cur_mode  = 0;
                        }
                    }
                    break;
                case 0x1a: /* Synthesizer LFO Base Address */
                    if (gus->interwave)
                        gus->lfo_base = (gus->lfo_base & 0xFF) | (val << 8);
                    break;
                case 0x1b: /* Synthesizer Right Offset Final Value */
                    if (gus->interwave)
                        gus->r_offset_final[gus->voice] = (gus->r_offset_final[gus->voice] & 0xFF) | (val << 8);
                    break;
                case 0x1c: /* Synthesizer Left Offset Final Value */
                    if (gus->interwave)
                        gus->l_offset_final[gus->voice] = (gus->l_offset_final[gus->voice] & 0xFF) | (val << 8);
                    break;
                case 0x1d: /* Synthesizer Effects Volume Final Value */
                    if (gus->interwave)
                        gus->effects_vol_final[gus->voice] = (gus->effects_vol_final[gus->voice] & 0xFF) | (val << 8);
                    break;

                case 0x4c: /*Reset*/
                    /* ACRSynth: of the InterWave reset only the synthesizer part */
                    if (gus->interwave && !(gus->reset & 0x01) && (val & 0x01)) {
                        gus->synth_global = 0;
                        gus->iw_enhanced  = 0;
                    }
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

                case 0x91: /* Synthesizer Effects Address High */
                    if (gus->interwave)
                        return gus->effects_addr[gus->voice] >> 16;
                    break;
                case 0x92: /* Synthesizer Effects Address Low */
                    if (gus->interwave)
                        return gus->effects_addr[gus->voice] & 0xFF;
                    break;
                case 0x93: /* Synthesizer Left Offset */
                    if (gus->interwave)
                        return (gus->l_offset[gus->voice] & 0xFF);
                    break;
                case 0x96: /* Synthesizer Effects Volume */
                    if (gus->interwave)
                        return (gus->effects_vol[gus->voice] & 0xFF);
                    break;
                case 0x9a: /* Synthesizer LFO Base Address */
                    if (gus->interwave)
                        return (gus->lfo_base & 0xFF);
                    break;
                case 0x9b: /* Synthesizer Right Offset Final Value */
                    if (gus->interwave)
                        return (gus->r_offset_final[gus->voice] & 0xFF);
                    break;
                case 0x9c: /* Synthesizer Left Offset Final Value */
                    if (gus->interwave)
                        return (gus->l_offset_final[gus->voice] & 0xFF);
                    break;
                case 0x9d: /* Synthesizer Effects Volume Final Value */
                    if (gus->interwave)
                        return (gus->effects_vol_final[gus->voice] & 0xFF);
                    break;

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

                case 0x90: /* Synthesizer Upper Address */
                    if (gus->interwave)
                        return gus->synth_upper[gus->voice];
                    break;
                case 0x91: /* Synthesizer Effects Address High */
                    if (gus->interwave)
                        return gus->effects_addr[gus->voice] >> 24;
                    break;
                case 0x92: /* Synthesizer Effects Address Low */
                    if (gus->interwave)
                        return gus->effects_addr[gus->voice] >> 8;
                    break;
                case 0x93: /* Synthesizer Left Offset */
                    if (gus->interwave)
                        return (gus->l_offset[gus->voice] & 0xFF00) >> 8;
                    break;
                case 0x94: /* Synthesizer Effects Output Accumulator Select */
                    if (gus->interwave)
                        return gus->effects_accum[gus->voice];
                    break;
                case 0x95: /* Synthesizer Mode */
                    if (gus->interwave)
                        return gus->synth_mode[gus->voice];
                    break;
                case 0x96: /* Synthesizer Effects Volume */
                    if (gus->interwave)
                        return (gus->effects_vol[gus->voice] & 0xFF00) >> 8;
                    break;
                case 0x97: /* Synthesizer Frequency LFO */
                    if (gus->interwave)
                        return gus->lfo_freq[gus->voice];
                    break;
                case 0x98: /* Synthesizer Volume LFO */
                    if (gus->interwave)
                        return gus->lfo_vol[gus->voice];
                    break;
                case 0x99: /* Synthesizer Global Mode */
                    if (gus->interwave)
                        return gus->synth_global;
                    break;
                case 0x9a: /* Synthesizer LFO Base Address */
                    if (gus->interwave)
                        return (gus->lfo_base & 0xFF00) >> 8;
                    break;
                case 0x9b: /* Synthesizer Right Offset Final Value */
                    if (gus->interwave)
                        return (gus->r_offset_final[gus->voice] & 0xFF00) >> 8;
                    break;
                case 0x9c: /* Synthesizer Left Offset Final Value */
                    if (gus->interwave)
                        return (gus->l_offset_final[gus->voice] & 0xFF00) >> 8;
                    break;
                case 0x9d: /* Synthesizer Effects Volume Final Value */
                    if (gus->interwave)
                        return (gus->effects_vol_final[gus->voice] & 0xFF00) >> 8;
                    break;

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

/* ACRSynth: one sample of the DRAM (or the InterWave ROM) as signed 16-bit
   (8-bit data << 8) */
static inline int32_t
gf1_mem8(const uint8_t *mem, uint32_t addr)
{
    return (int32_t) (int8_t) ((mem[addr] ^ 0x80) - 0x80) * 256;
}

static inline int32_t
gf1_mem16(const uint8_t *mem, uint32_t addr)
{
    return (int32_t) (int16_t) (mem[addr] | (mem[addr + 1] << 8));
}

static int16_t
iw_process_mulaw(uint8_t byte)
{
    byte        = ~byte;
    int temp    = (((byte & 0x0f) << 3) + 0x84);
    temp <<= ((byte & 0x70) >> 4);
    temp = (byte & 0x80) ? (0x84 - temp) : (temp - 0x84);
    if (temp > 32767)
        return 32767;
    else if (temp < -32768)
        return -32768;
    return (int16_t) temp;
}

/* ACRSynth: an 8-bit voice sample (u-law: the 16-bit value of the byte) */
static inline int32_t
gf1_byte(const uint8_t *mem, uint32_t addr, uint8_t mulaw)
{
    return mulaw ? iw_process_mulaw(mem[addr]) : gf1_mem8(mem, addr);
}

static inline uint16_t
gf1_ram_word(const gf1_t *gus, uint32_t addr)
{
    return gus->ram[addr + 1] << 8 | gus->ram[addr];
}

static inline void
gf1_ram_set_word(gf1_t *gus, uint32_t addr, uint16_t val)
{
    gus->ram[addr + 1] = (val & 0xFF00) >> 8;
    gus->ram[addr]     = val & 0xFF;
}

/* InterWave LFOs (86Box: the start of gus_poll_wave()): one of the 64 LFOs
   (32 voices x volume / frequency) per sample, and every 8 samples one LFO
   depth ramp */
static void
gf1_poll_lfo(gf1_t *gus)
{
    /* Process LFOs */
    uint32_t cur_lfo_base = (gus->lfo_base << 10);

    /* ACRSynth: the 1 KB LFO block must lie in the DRAM (86Box: no check) */
    if (cur_lfo_base + 0x400 > gus->gus_end_ram)
        return;

    cur_lfo_base = cur_lfo_base | gus->lfo_cur_voice << 5 | gus->lfo_cur_mode << 4; /* Select current LFO for processing */
    uint16_t cur_lfo_ctrl   = gf1_ram_word(gus, cur_lfo_base);
    uint16_t cur_lfo_twave0 = gf1_ram_word(gus, cur_lfo_base + 8);
    uint16_t cur_lfo_depth0 = gf1_ram_word(gus, cur_lfo_base + 10);
    uint16_t cur_lfo_twave1 = gf1_ram_word(gus, cur_lfo_base + 12);
    uint16_t cur_lfo_depth1 = gf1_ram_word(gus, cur_lfo_base + 14);

    /* ACRSynth: (ctrl >> 15) & 1 (86Box: ctrl & 0x8000 >> 15 = ctrl & 1) */
    uint8_t  cur_lfo_enable  = (cur_lfo_ctrl >> 15) & 1;
    uint8_t  cur_lfo_wselect = (cur_lfo_ctrl >> 14) & 1; /* Select twave0/depth0 or twave1/depth1 */
    uint8_t  cur_lfo_shift   = (cur_lfo_ctrl >> 13) & 1;
    uint8_t  cur_lfo_invert  = (cur_lfo_ctrl >> 12) & 1;
    uint16_t cur_lfo_winc    = cur_lfo_ctrl & 0x07FF;

    if (!(gus->lfo_cur_voice & 3) && !gus->lfo_cur_mode) {
        /* Ramp update */
        uint32_t cur_ramp_base = (gus->lfo_base << 10);
        cur_ramp_base = cur_ramp_base | gus->lfo_cur_ramp_voice << 5 | gus->lfo_cur_ramp_mode << 4;
        uint16_t cur_ramp_ctrl   = gf1_ram_word(gus, cur_ramp_base);
        uint8_t  cur_ramp_dfinal = gus->ram[cur_ramp_base + 2];
        uint8_t  cur_ramp_dinc   = gus->ram[cur_ramp_base + 3];
        uint16_t cur_ramp_depth0 = gf1_ram_word(gus, cur_ramp_base + 10);
        uint16_t cur_ramp_depth1 = gf1_ram_word(gus, cur_ramp_base + 14);

        uint8_t  cur_ramp_wselect = (cur_ramp_ctrl >> 14) & 1; /* ACRSynth: as above */
        uint16_t cur_ramp_depth   = cur_ramp_wselect ? cur_ramp_depth1 : cur_ramp_depth0;
        int      changed          = 0;

        /* ACRSynth: one write for the four branches of 86Box, and a step that
           lands exactly on the final depth ends there (86Box: neither < nor >,
           the depth stays one step short for ever) */
        if (cur_ramp_depth < (cur_ramp_dfinal * 32)) {
            if ((cur_ramp_depth + cur_ramp_dinc) < (cur_ramp_dfinal * 32))
                cur_ramp_depth += cur_ramp_dinc;
            else
                cur_ramp_depth = cur_ramp_dfinal * 32;
            changed = 1;
        } else if (cur_ramp_depth > (cur_ramp_dfinal * 32)) {
            if ((cur_ramp_depth - cur_ramp_dinc) > (cur_ramp_dfinal * 32))
                cur_ramp_depth -= cur_ramp_dinc;
            else
                cur_ramp_depth = cur_ramp_dfinal * 32;
            changed = 1;
        }
        if (changed)
            gf1_ram_set_word(gus, cur_ramp_base + (cur_ramp_wselect ? 14 : 10), cur_ramp_depth & 0x1FFF);
        gus->lfo_cur_ramp_mode++;
        if (gus->lfo_cur_ramp_mode == 0)
            gus->lfo_cur_ramp_voice++;
    }

    if (cur_lfo_enable) {
        uint32_t magnitude      = 0;
        uint8_t  magnitude_sign = 0;
        uint16_t cur_lfo_twave  = cur_lfo_wselect ? cur_lfo_twave1 : cur_lfo_twave0;
        uint16_t cur_lfo_depth  = (cur_lfo_wselect ? cur_lfo_depth1 : cur_lfo_depth0) & 0x1FFF;
        uint8_t  cur_lfo_final;
        cur_lfo_twave += cur_lfo_winc;
        gf1_ram_set_word(gus, cur_lfo_base + (cur_lfo_wselect ? 12 : 8), cur_lfo_twave);
        if (!cur_lfo_shift) {
            if (cur_lfo_twave & 0x4000)
                magnitude = (cur_lfo_twave ^ 0x3FFF) & 0x3fff;
            else
                magnitude = cur_lfo_twave & 0x3FFF;
            magnitude_sign = (cur_lfo_twave >> 15) ^ cur_lfo_invert;
            /* ACRSynth: 14-bit magnitude x 13-bit depth -> 7 bits (86Box:
               ((magnitude * depth) >> 8) & 0x7f) */
            cur_lfo_final = ((magnitude * cur_lfo_depth) >> 20) | (magnitude_sign << 7);
        } else {
            if (cur_lfo_twave & 0x8000)
                magnitude = (cur_lfo_twave ^ 0x7FFF) & 0x7fff;
            else
                magnitude = cur_lfo_twave & 0x7FFF;
            magnitude_sign = cur_lfo_invert;
            /* ACRSynth: 15-bit magnitude, see above */
            cur_lfo_final = ((magnitude * cur_lfo_depth) >> 21) | (magnitude_sign << 7);
        }
        if (gus->lfo_cur_mode)
            gus->lfo_freq[gus->lfo_cur_voice] = cur_lfo_final;
        else
            gus->lfo_vol[gus->lfo_cur_voice] = cur_lfo_final;
    }

    gus->lfo_cur_mode++;
    if (gus->lfo_cur_mode == 0)
        gus->lfo_cur_voice++;
}

void
gf1_poll_wave(gf1_t *gus)
{
    uint32_t addr;
    int32_t  v;  /* ACRSynth: voice sample in 16-bit units */
    double   vd; /* ACRSynth: after the volume */
    int32_t  vl;
    uint8_t  enhanced      = gus->interwave && gus->iw_enhanced;
    uint32_t gus_addr_mask = enhanced ? 0xffffff : 0xfffff;

    gus->out_l = gus->out_r = 0;

    if (enhanced && (gus->synth_global & 0x02))
        gf1_poll_lfo(gus);

    if ((gus->reset & 3) != 3)
        return;
    /* ACRSynth: only the active voices (was d < 32) */
    for (uint8_t d = 0; d < gus->voices; d++) {
        uint8_t mulaw = (enhanced && (gus->synth_mode[d] & 0x40)) ? 1 : 0;
        /* ACRSynth: ROM voices in enhanced mode only, see the header */
        uint8_t        from_rom = (enhanced && (gus->synth_mode[d] & 0x80)) ? 1 : 0;
        const uint8_t *mem      = from_rom ? gus->rom : gus->ram;
        uint32_t       mem_end  = from_rom ? gus->gus_end_rom : gus->gus_end_ram;
        if (from_rom)
            mulaw = 0;
        if (!(gus->ctrl[d] & 3) && (!enhanced || !(gus->synth_mode[d] & 0x02))) {
            int16_t tempfreq = gus->freq[d];
            if (enhanced && (gus->synth_global & 0x02)) {
                if (gus->lfo_freq[d] & 0x80) {
                    if ((tempfreq - (gus->lfo_freq[d] & 0x7f)) < 1)
                        tempfreq = 1;
                    else
                        tempfreq -= (gus->lfo_freq[d] & 0x7f);
                } else
                    tempfreq += (gus->lfo_freq[d] & 0x7f);
            }
            if (gus->ctrl[d] & 4) {
                addr = gus->cur[d] >> 9;
                if (enhanced)
                    addr = (addr & 0x7fffff) << 1;
                else
                    addr = (addr & 0xC0000) | ((addr << 1) & 0x3FFFE);
                /* ACRSynth: the whole 16-bit sample (86Box reads addr + 1 and
                   addr + 3, the high bytes only) */
                if (!(tempfreq >> 10)) {
                    /* Interpolate */
                    if (((addr + 1) & gus_addr_mask) < mem_end)
                        vl = gf1_mem16(mem, addr & gus_addr_mask) * (511 - (gus->cur[d] & 511));
                    else
                        vl = 0;

                    if (((addr + 3) & gus_addr_mask) < mem_end)
                        vl += gf1_mem16(mem, (addr + 2) & gus_addr_mask) * (gus->cur[d] & 511);

                    v = vl >> 9;
                } else if (((addr + 1) & gus_addr_mask) < mem_end)
                    v = gf1_mem16(mem, addr & gus_addr_mask);
                else
                    v = 0x0000;
            } else {
                if (!(tempfreq >> 10)) {
                    /* Interpolate */
                    if (((gus->cur[d] >> 9) & gus_addr_mask) < mem_end)
                        vl = gf1_byte(mem, (gus->cur[d] >> 9) & gus_addr_mask, mulaw) * (511 - (gus->cur[d] & 511));
                    else
                        vl = 0;

                    if ((((gus->cur[d] >> 9) + 1) & gus_addr_mask) < mem_end)
                        vl += gf1_byte(mem, ((gus->cur[d] >> 9) + 1) & gus_addr_mask, mulaw) * (gus->cur[d] & 511);

                    v = vl >> 9;
                } else if (((gus->cur[d] >> 9) & gus_addr_mask) < mem_end)
                    v = gf1_byte(mem, (gus->cur[d] >> 9) & gus_addr_mask, mulaw);
                else
                    v = 0x0000;
            }

            int temp_rcur = gus->rcur[d];
            if (enhanced && (gus->synth_global & 0x02)) {
                /* ACRSynth: a negative LFO lowers the volume (86Box ORs 0x07 << 19) */
                if (gus->lfo_vol[d] & 0x80) {
                    temp_rcur -= ((gus->lfo_vol[d] & 0x7f) << 12);
                    if (temp_rcur < 0)
                        temp_rcur = 0;
                } else
                    temp_rcur += ((gus->lfo_vol[d] & 0x7f) << 12);
            }

            /* ACRSynth: in floating point and 16-bit units (was
               v = (int16_t) (float) (v) *24.0 * vol16bit[...] with 8-bit v) */
            if ((temp_rcur >> 14) > 4095)
                vd = v * (24.0 / 256.0) * vol16bit[4095];
            else
                vd = v * (24.0 / 256.0) * vol16bit[(temp_rcur >> 10) & 4095];

            if (gus->interwave && (gus->synth_mode[d] & 0x20)) {
                gus->out_l += (vd * vol16bit[gus->pan_l[d]]);
                gus->out_r += (vd * vol16bit[gus->pan_r[d]]);

                /* Auto-increment/decrement if the offset and final offset registers do not match */
                if (gus->l_offset[d] > gus->l_offset_final[d]) {
                    gus->l_offset[d] -= 16;
                    gus->pan_l[d] = 0xFFF - (gus->l_offset[d] >> 4);
                } else if (gus->l_offset[d] < gus->l_offset_final[d]) {
                    gus->l_offset[d] += 16;
                    gus->pan_l[d] = 0xFFF - (gus->l_offset[d] >> 4);
                }
                if (gus->r_offset[d] > gus->r_offset_final[d]) {
                    gus->r_offset[d] -= 16;
                    gus->pan_r[d] = 0xFFF - (gus->r_offset[d] >> 4);
                } else if (gus->r_offset[d] < gus->r_offset_final[d]) {
                    gus->r_offset[d] += 16;
                    gus->pan_r[d] = 0xFFF - (gus->r_offset[d] >> 4);
                }
            } else {
                gus->out_l += (vd * gus->pan_l[d]) / 7;
                gus->out_r += (vd * gus->pan_r[d]) / 7;
            }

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
        if (!(gus->rctrl[d] & 3) && (!enhanced || !(gus->synth_mode[d] & 0x02))) {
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
