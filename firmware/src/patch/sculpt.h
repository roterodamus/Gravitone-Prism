/* SPDX-License-Identifier: GPL-3.0-only */
#pragma once

static int settings_parameter(unsigned index)
{
    return (index >= PARAM_GLOBAL_ACCEL && index <= PARAM_CHORD_LIGHTS) || index == PARAM_CHORD_LAYOUT ||
        index == PARAM_GLOBAL_ALGORITHM || index == PARAM_CHORD_STRUM || index == PARAM_CHORD_STRUM_SPEED ||
        index == PARAM_GLOBAL_BT_AUTO || index == PARAM_GLOBAL_CHORD_CH || index == PARAM_GLOBAL_MPE || index == PARAM_GLOBAL_MPE_RANGE || index == PARAM_GLOBAL_OCT_BEND ||
        (index >= PARAM_GLOBAL_CEILING && index <= PARAM_GLOBAL_PM_PERF);
}

static int sculpt_discrete(unsigned index)
{
    unsigned id = param_defs[index].id;
    return param_defs[index].type == PLAT_PT_ENUM || index == PARAM_POLY || index == PARAM_UNISON ||
        index == PARAM_OCTAVE || index == PARAM_VOICE_OCTAVE || index == PARAM_ARP_OCT ||
        index == PARAM_MOD_CC_A || index == PARAM_MOD_CC_B ||
        (id >= 351 && id <= 396 && (id - 351) % 5 == 0) || (id >= 400 && id <= 495 && (id - 400) % 3 == 0);
}

static int32_t sculpt_lerp(int32_t a, int32_t b, unsigned depth)
{
    int32_t n = a * (int32_t)(100u - depth) + b * (int32_t)depth;
    return (n + (n < 0 ? -50 : 50)) / 100;
}

static void sculpt_morph(int32_t *out, const int32_t *a, const int32_t *b, unsigned depth)
{
    for (unsigned i = 0; i < PARAM_COUNT; i++)
        out[i] = settings_parameter(i) ? a[i] :
            sculpt_discrete(i) ? (depth < 50 ? a[i] : b[i]) : sculpt_lerp(a[i], b[i], depth);
}

static unsigned sculpt_capacity(const int32_t *patch, unsigned single_core)
{
    static const unsigned ceilings[] = {4,8,8,8,8,8,8,8,3,5,6};
    struct prism_controls c = decode_controls(patch, 8192);
    struct prism_render_params prepared;
    memset(&prepared, 0, sizeof prepared);
    prism_prepare(&c, &prepared);
    struct prism_fx_config fx = decode_fx(patch, patch, 0);
    prepared.global_cost += (int)fx_cost(&fx);
    unsigned points = single_core ? 56u : 104u;
    /* Reserve the per-voice modulation budget if a matrix or macro send is present. */
    for (unsigned i = PARAM_MOD1_SRC; i < PARAM_MOD_TEMPO; i++) {
        unsigned id = param_defs[i].id;
        if (((id >= 350 && id <= 399 && (id - 350) % 5 == 1) ||
             (id >= 400 && id <= 495 && (id - 400) % 3 == 0)) && patch[i]) {
            points -= single_core ? 11u : 19u;
            break;
        }
    }
    unsigned cap = prism_budget_limit(&prepared, points);
    unsigned ceiling = ceilings[patch[PARAM_GLOBAL_CEILING]];
    if (cap > ceiling)
        cap = ceiling;
    if (cap > (unsigned)c.limit)
        cap = (unsigned)c.limit;
    unsigned rings = 0;
    for (unsigned k = 0; k < PRISM_OSCS; k++)
        rings += (prepared.enabled & (1u << k)) && prepared.waves[k] == PRISM_KS;
    rings += prepared.filter[0].model == PRISM_COMB_FILTER;
    rings += prepared.route != PRISM_SINGLE && prepared.filter[1].model == PRISM_COMB_FILTER;
    if (rings && cap > 24u / rings)
        cap = 24u / rings;
    return cap;
}

static unsigned sculpt_next(uint32_t *seed, unsigned max)
{
    *seed = *seed * 1664525u + 1013904223u;
    return (*seed >> 8) % max;
}

static void sculpt_value(int32_t *out, const int32_t *in, unsigned index,
                         int low, int high, unsigned depth, int mutate, uint32_t *seed)
{
    int current = in[index];
    if (mutate) {
        int step = (high - low) / 10;
        int target = current + (int)sculpt_next(seed, 2u * (unsigned)step + 1u) - step;
        if (current >= low && target < low)
            target = low;
        if (current <= high && target > high)
            target = high;
        if ((current < low && target < current) || (current > high && target > current))
            target = current;
        out[index] = target;
    } else {
        out[index] = sculpt_lerp(current, low + (int)sculpt_next(seed, (unsigned)(high - low + 1)), depth);
        if (out[index] < low)
            out[index] = low;
        if (out[index] > high)
            out[index] = high;
    }
}

static int sculpt_generate(int32_t *out, const int32_t *in, unsigned depth, int mutate, uint32_t *seed)
{
    static const struct { unsigned index; int low, high; } tone[] = {
        {PARAM_CUTOFF, 35, 100}, {PARAM_RESONANCE, 0, 60}, {PARAM_DRIVE, 0, 45},
        {PARAM_ATTACK, 0, 40}, {PARAM_DECAY, 15, 75}, {PARAM_SUSTAIN, 35, 100},
        {PARAM_RELEASE, 0, 50},
    };
    static const unsigned oscs[][5] = {
        {PARAM_OSC1_MODEL, PARAM_OSC1_LEVEL, PARAM_OSC1_FINE, PARAM_OSC1_P1, PARAM_OSC1_P2},
        {PARAM_OSC2_MODEL, PARAM_OSC2_LEVEL, PARAM_OSC2_FINE, PARAM_OSC2_P1, PARAM_OSC2_P2},
        {PARAM_OSC3_MODEL, PARAM_OSC3_LEVEL, PARAM_OSC3_FINE, PARAM_OSC3_P1, PARAM_OSC3_P2},
    };
    static const unsigned models[] = {0, 1, 2, 3, 4, 5, 7};
    unsigned dual = sculpt_capacity(in, 0), single = sculpt_capacity(in, 1);
    for (unsigned retry = 0; retry < 8; retry++) {
        memcpy(out, in, sizeof(int32_t) * PARAM_COUNT);
        if (!mutate && !depth)
            return 1;
        for (unsigned k = 0; k < sizeof tone / sizeof *tone; k++)
            sculpt_value(out, in, tone[k].index, tone[k].low, tone[k].high, depth, mutate, seed);
        unsigned pick = sculpt_next(seed, PRISM_OSCS);
        for (unsigned k = 0; k < PRISM_OSCS; k++) {
            const unsigned *row = oscs[k];
            if (!in[row[1]])
                continue;
            if (!mutate && depth >= 70 && k == pick)
                out[row[0]] = (int32_t)models[sculpt_next(seed, sizeof models / sizeof *models)];
            sculpt_value(out, in, row[1], 20, 100, depth, mutate, seed);
            sculpt_value(out, in, row[2], -18, 18, depth, mutate, seed);
            sculpt_value(out, in, row[3], 12, 88, depth, mutate, seed);
            sculpt_value(out, in, row[4], 12, 88, depth, mutate, seed);
        }
        if (sculpt_capacity(out, 0) >= dual && sculpt_capacity(out, 1) >= single)
            return 1;
    }
    memcpy(out, in, sizeof(int32_t) * PARAM_COUNT);
    return 0;
}
