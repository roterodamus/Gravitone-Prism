/* SPDX-License-Identifier: GPL-3.0-only */
#pragma once
#include <stdint.h>

enum { PRISM_FX_CHORUS = 1, PRISM_FX_PHASER = 2, PRISM_FX_DELAY = 4, PRISM_FX_REVERB = 8, PRISM_FX_COMP = 16 };
#ifdef PRISM_TRIAL
#define PRISM_TEST_REVERB_MULTIPLIER 2u
#else
#define PRISM_TEST_REVERB_MULTIPLIER 1u
#endif
enum { PRISM_CHORUS_RING = 1024, PRISM_DELAY_RING = 6144, PRISM_REVERB_RING = 512, PRISM_PRE_RING = 1024 };

struct prism_stereo {
    float l, r;
};

struct prism_fx_storage {
    int16_t chorus[2][PRISM_CHORUS_RING], delay[2][PRISM_DELAY_RING];
    int16_t reverb[4][PRISM_REVERB_RING * PRISM_TEST_REVERB_MULTIPLIER], pre[PRISM_PRE_RING * PRISM_TEST_REVERB_MULTIPLIER];
};

struct prism_fx_config {
    unsigned mask, stages;
    float chorus_mix, chorus_rate, chorus_depth, chorus_time;
    float phaser_mix, phaser_rate, phaser_depth, phaser_feedback;
    float delay_mix, delay_time, delay_feedback, delay_tone, delay_spread;
    float reverb_mix, room, damp, pre;
#ifdef PRISM_TRIAL
    float reverb_half_damp;
#endif
    float threshold, ratio, makeup, attack, release, knee;
};

struct prism_fx_resample {
    struct prism_stereo input, anti, previous, wet;
    unsigned phase;
};

struct prism_fx {
    struct prism_fx_storage *memory;
    unsigned active;
    struct {
        struct prism_fx_resample rate;
        unsigned head, fill;
        float phase;
    } chorus;
    struct {
        float phase, coef, stage[2][8], feedback[2];
        unsigned tick, count;
    } phaser;
    struct {
        struct prism_fx_resample rate;
        unsigned head, fill;
        float length;
        struct prism_stereo feedback;
    } delay;
    struct {
        struct prism_fx_resample rate;
        unsigned head, pre_head, fill, pre_fill;
        float low[4];
    } reverb;
    struct {
        float env, gain, target;
        unsigned phase;
    } compressor;
};
