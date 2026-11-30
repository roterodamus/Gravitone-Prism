/* SPDX-License-Identifier: GPL-3.0-only */
#pragma once

enum { OPT_UNISON = 1, OPT_CUTOFF = 2, OPT_PITCH = 4, OPT_SINE = 8 };
#ifdef PRISM_TRIAL
extern unsigned prism_trial_flags;
#define PRISM_OPT_ENABLED(bit) (prism_trial_flags & (bit))
#elif defined(PRISM_BENCH)
#define PRISM_OPT_ENABLED(bit) 0
#else
#define PRISM_OPT_ENABLED(bit) ((OPT_UNISON | OPT_CUTOFF | OPT_PITCH | OPT_SINE) & (bit))
#endif

#include "dsp_tables.h"

static inline __attribute__((always_inline)) float dsp_lookup(const float *table, float position)
{
    unsigned index = (unsigned)position;
    float fraction = position - (float)index;
    float a = table[index];
    return a + (table[index + 1u] - a) * fraction;
}

static inline float dsp_pitch_ratio(float x)
{
    int power = (int)fm_floorf(x);
    fm_bits_t scale = {.u = (uint32_t)(127 + power) << 23};
    return scale.f * dsp_lookup(prism_exp_table, (x - (float)power) * 64.0f);
}
