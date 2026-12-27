/* SPDX-License-Identifier: GPL-3.0-only */
#pragma once
#include <stdint.h>

enum { FX_BLOCK_FRAMES = 256 };

enum { PRISM_FX_CHORUS = 1, PRISM_FX_PHASER = 2, PRISM_FX_DELAY = 4, PRISM_FX_REVERB = 8, PRISM_FX_COMP = 16 };
enum { FX_BLOCK = 1u, FX_STORE = 2u, FX_FIXED = 4u, FX_FIR = 8u, FX_LFO = 16u,
       FX_RAM = 32u, FX_SHARED = 64u, FX_PREPARED = 128u, FX_FRONT = 256u, FX_F3_SPLIT = 512u };
#ifdef PRISM_FX_TRIAL
extern unsigned prism_fx_flags;
#define FX_FLAGS prism_fx_flags
#elif defined(PRISM_TRIAL) || defined(PRISM_BENCH) || defined(PRISM_M84_TRIAL) || defined(PRISM_M89_TRIAL)
#define FX_FLAGS 0u
#else
#define FX_FLAGS (FX_BLOCK | FX_F3_SPLIT)
#endif

#ifdef PRISM_FX2_TRIAL
extern unsigned prism_fx2_mode;
void prism_fx2_bench(uint32_t (*clock)(void), uint32_t result[2]);
#define FX2_MODE prism_fx2_mode
#else
#define FX2_MODE 0u
#endif

enum { FX2_ID_SERIAL = 65u, FX2_ID_BUS = 66u, FX2_ID_DISPATCH = 67u, FX2_ID_REPLAY = 68u, FX2_FUSE = 69u,
       FX2_TRACE = 72u, FX2_PM_LOCAL = 73u, FX2_ADMISSION = 74u, FX2_BURST_BOTH = 75u, FX2_MERGE = 80u, FX2_LITE = 81u, FX2_BOTH = 82u, FX2_UNSHARE = 83u };

#if defined(PRISM_FX2_TRIAL)
#define FX_FUSE_PHASER (FX2_MODE == FX2_FUSE)
#define FX_PM_LOCAL (FX2_MODE == FX2_PM_LOCAL || FX2_MODE == FX2_BURST_BOTH)
#define FX_PM_ADMISSION (FX2_MODE == FX2_ADMISSION || FX2_MODE == FX2_BURST_BOTH)
#elif defined(PRISM_TRIAL) || defined(PRISM_BENCH) || defined(PRISM_M84_TRIAL) || defined(PRISM_M89_TRIAL) || defined(PRISM_FX_TRIAL)
#define FX_FUSE_PHASER 0
#define FX_PM_LOCAL 0
#define FX_PM_ADMISSION 0
#else
#define FX_FUSE_PHASER 1
#define FX_PM_LOCAL 1
#define FX_PM_ADMISSION 1
#endif

#ifdef PRISM_TRIAL
#define PRISM_TEST_REVERB_MULTIPLIER 2u
#else
#define PRISM_TEST_REVERB_MULTIPLIER 1u
#endif
enum { PRISM_CHORUS_RING = 1024, PRISM_DELAY_RING = 6144, PRISM_REVERB_RING = 512, PRISM_PRE_RING = 1024 };

struct prism_stereo {
    float l, r;
};

#ifndef PRISM_ALT_REVERB
#define PRISM_ALT_REVERB 0
#endif

enum { PRISM_REVERB_CLASSIC, PRISM_REVERB_PLATE, PRISM_REVERB_HALL, PRISM_REVERB_ROOM,
       PRISM_REVERB_SPRING, PRISM_REVERB_SPACE };
enum { PRISM_REVERB_ARENA = 4864, PRISM_REVERB_LINES = 10 };

struct prism_fx_storage {
    int16_t chorus[2][PRISM_CHORUS_RING], delay[2][PRISM_DELAY_RING];
    union {
        struct {
            int16_t reverb[4][PRISM_REVERB_RING * PRISM_TEST_REVERB_MULTIPLIER];
            int16_t pre[PRISM_PRE_RING * PRISM_TEST_REVERB_MULTIPLIER];
        };
        struct {
            float tank[4][448];
            int16_t space_pre[1024], diffuser[2][128];
        };
#if PRISM_ALT_REVERB
        int16_t reverb_arena[PRISM_REVERB_ARENA];
#endif
    };
};

enum { PRISM_FX_BLOCK_LFO = 1u, PRISM_FX_LITE = 2u, PRISM_FX_MERGE_COMP = 4u };

struct prism_fx_config {
    unsigned mask, stages, options, reverb_model;
    float chorus_mix, chorus_rate, chorus_depth, chorus_time;
    float phaser_mix, phaser_rate, phaser_depth, phaser_feedback;
    float delay_mix, delay_time, delay_feedback, delay_tone, delay_spread;
    float reverb_mix, room, damp, pre, decay, diffusion, modulation, lowcut, classic_decay_offset;
#ifdef PRISM_TRIAL
    float reverb_half_damp;
#endif
    float threshold, ratio, makeup, attack, release, knee;
};

struct prism_fx_resample {
    struct prism_stereo input, anti, previous, wet;
    unsigned phase;
#if defined(PRISM_FX_TRIAL)
    struct prism_stereo fir[2][8];
    unsigned fir_at[2];
#endif
};

struct prism_reverb_line {
    unsigned head, fill;
    float delay, low, lo_gain, hi_gain;
};

struct prism_reverb_network {
    union {
        struct prism_reverb_line line[PRISM_REVERB_LINES]; /* Legacy audition engines. */
        struct {
            unsigned delay[4], diffuser_delay[2], phase_step;
            float gain[4], dispersion[4], damping, depth, drive, scatter;
            float bloom, envelope;
            unsigned drift;
        } space;
    };
    unsigned pre_head, pre_fill, phase;
    float input_low, tank[2];
    float prepared_room, prepared_decay, prepared_damp;
    unsigned prepared_model;
};

struct prism_fx {
    struct prism_fx_storage *memory;
    unsigned active, options, reverb_model;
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
        struct prism_reverb_network network;
    } reverb;
    struct {
        float env, gain, target;
        unsigned phase;
    } compressor;
};
