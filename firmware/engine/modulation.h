/* SPDX-License-Identifier: GPL-3.0-only */
#pragma once
#include "fastmath.h"

struct prism_lfo {
    float phase, age, previous, target;
    uint32_t random, clock;
    int initialized;
};

struct prism_lfo_config {
    float speed, phase, depth, symmetry, delay, fade, key, attack, decay, env;
    int shape, reset;
};

static float mod_bound(float x, float lo, float hi)
{
    return x < lo ? lo : x > hi ? hi : x;
}

static float lfo_random(struct prism_lfo *s)
{
    s->random = s->random * 1664525u + 1013904223u;
    return (float)(s->random >> 8) * (1.0f / 8388608.0f) - 1.0f;
}

static float lfo_step(struct prism_lfo *s, const struct prism_lfo_config *p,
                       float seconds, int note, int gate, uint32_t clock)
{
    if (!s->initialized) {
        s->initialized = 1;
        s->phase = p->phase;
        s->previous = lfo_random(s);
        s->target = lfo_random(s);
    }
    if ((p->reset == 1 && gate) || (p->reset == 2 && s->clock != clock))
        s->phase = p->phase;
    if (gate)
        s->age = 0.0f;
    s->clock = clock;
    s->age = mod_bound(s->age + seconds, 0.0f, 120.0f);
    float x = s->phase;
    float skew = x < p->symmetry ? 0.5f * x / p->symmetry
        : 0.5f + 0.5f * (x - p->symmetry) / (1.0f - p->symmetry);
    float y;
    switch (p->shape) {
    case 1: y = 1.0f - 4.0f * fm_fabsf(skew - 0.5f); break;
    case 2: y = x < p->symmetry ? 1.0f : -1.0f; break;
    case 3: y = 2.0f * skew - 1.0f; break;
    case 4: y = 1.0f - 2.0f * skew; break;
    case 5: y = s->previous; break;
    case 6: y = s->previous + x * (s->target - s->previous); break;
    case 7: y = s->previous + x * x * (3.0f - 2.0f * x) * (s->target - s->previous); break;
    default: y = fm_sin_turns(skew); break;
    }
    float ratio = 1.0f;
    if (p->key != 0.0f) {
        float octaves = (float)(note - 60) * p->key;
        ratio = octaves < 0.0f ? 1.0f / fm_exp2f(-octaves) : fm_exp2f(octaves);
    }
    float step = s->phase + mod_bound(seconds * p->speed * ratio, 0.0f, 0.49f);
    if (step >= 1.0f) {
        step -= 1.0f;
        s->previous = s->target;
        s->target = lfo_random(s);
    }
    s->phase = step;
    float fade = mod_bound((s->age - p->delay) / p->fade, 0.0f, 1.0f);
    float ad = s->age < p->attack ? s->age / p->attack
        : mod_bound(1.0f - (s->age - p->attack) / p->decay, 0.0f, 1.0f);
    return y * p->depth * fade * (1.0f + p->env * (ad - 1.0f));
}

static float mod_curve(float x, int curve)
{
    if (curve == 1)
        return x * fm_fabsf(x);
    if (curve == 2)
        return fm_floorf(x * 4.0f + 0.5f) * 0.25f;
    return x;
}
