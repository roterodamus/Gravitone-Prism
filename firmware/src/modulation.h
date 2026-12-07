/* SPDX-License-Identifier: GPL-3.0-only */
#include "../engine/modulation.h"

enum { MOD_SOURCES = 25, MOD_CLOCK_SOURCES = 6, MOD_MATRIX = 10, MOD_ASSIGNMENTS = 32 };
static struct prism_render_params active_params, local_params[PRISM_VOICES];
static const struct prism_render_params *voice_params[PRISM_VOICES];
static struct prism_lfo global_lfo[6], voice_lfo[PRISM_VOICES][6];
static struct prism_contour extra_contour[PRISM_VOICES][3];
static int voice_note[PRISM_VOICES];
static uint32_t voice_age[PRISM_VOICES], modulation_press, internal_ticks;
static float internal_phase;
static int32_t mod_values[PARAM_COUNT];
static int32_t lfo_feedback[3];
static unsigned modulation_count, voice_modulation;
static uint16_t modulation_targets[MOD_MATRIX + MOD_ASSIGNMENTS];
static unsigned modulation_target_count;
static int16_t prepared_targets[PRISM_VOICES][MOD_MATRIX + MOD_ASSIGNMENTS];
static uint32_t modulation_prepared;
static const uint16_t lfo_controls[6][12] = {
    {PARAM_RATE, PARAM_DEPTH, PARAM_SHAPE, PARAM_PHASE, PARAM_LFO1_SYM, PARAM_LFO1_DELAY, PARAM_LFO1_FADE, PARAM_LFO1_KEY, PARAM_LFO1_POLY, PARAM_LFO1_RESET, PARAM_LFO1_CLOCK, PARAM_LFO1_DIV},
    {PARAM_LFO2_RATE, PARAM_LFO2_DEPTH, PARAM_LFO2_SHAPE, PARAM_LFO2_PHASE, PARAM_LFO2_SYM, PARAM_LFO2_DELAY, PARAM_LFO2_FADE, PARAM_LFO2_KEY, PARAM_LFO2_POLY, PARAM_LFO2_RESET, PARAM_LFO2_CLOCK, PARAM_LFO2_DIV},
    {PARAM_LFO3_RATE, PARAM_LFO3_DEPTH, PARAM_LFO3_SHAPE, PARAM_LFO3_PHASE, PARAM_LFO3_SYM, PARAM_LFO3_DELAY, PARAM_LFO3_FADE, PARAM_LFO3_KEY, PARAM_LFO3_POLY, PARAM_LFO3_RESET, PARAM_LFO3_CLOCK, PARAM_LFO3_DIV},
    {PARAM_LFO4_RATE, PARAM_LFO4_DEPTH, PARAM_LFO4_SHAPE, PARAM_LFO4_PHASE, PARAM_LFO4_SYM, PARAM_LFO4_DELAY, PARAM_LFO4_FADE, PARAM_LFO4_KEY, PARAM_LFO4_POLY, PARAM_LFO4_RESET, PARAM_LFO4_CLOCK, PARAM_LFO4_DIV},
    {PARAM_LFO5_RATE, PARAM_LFO5_DEPTH, PARAM_LFO5_SHAPE, PARAM_LFO5_PHASE, PARAM_LFO5_SYM, PARAM_LFO5_DELAY, PARAM_LFO5_FADE, PARAM_LFO5_KEY, PARAM_LFO5_POLY, PARAM_LFO5_RESET, PARAM_LFO5_CLOCK, PARAM_LFO5_DIV},
    {PARAM_LFO6_RATE, PARAM_LFO6_DEPTH, PARAM_LFO6_SHAPE, PARAM_LFO6_PHASE, PARAM_LFO6_SYM, PARAM_LFO6_DELAY, PARAM_LFO6_FADE, PARAM_LFO6_KEY, PARAM_LFO6_POLY, PARAM_LFO6_RESET, PARAM_LFO6_CLOCK, PARAM_LFO6_DIV},
};
static const uint16_t lfo_env[3][3] = {
    {PARAM_LFO1_ATTACK, PARAM_LFO1_DECAY, PARAM_LFO1_ENV_AMT},
    {PARAM_LFO2_ATTACK, PARAM_LFO2_DECAY, PARAM_LFO2_ENV_AMT},
    {PARAM_LFO3_ATTACK, PARAM_LFO3_DECAY, PARAM_LFO3_ENV_AMT},
};
static const uint16_t matrix[10][5] = {
    {PARAM_MOD1_SRC, PARAM_MOD1_DEST, PARAM_MOD1_AMT, PARAM_MOD1_VIA, PARAM_MOD1_CURVE},
    {PARAM_MOD2_SRC, PARAM_MOD2_DEST, PARAM_MOD2_AMT, PARAM_MOD2_VIA, PARAM_MOD2_CURVE},
    {PARAM_MOD3_SRC, PARAM_MOD3_DEST, PARAM_MOD3_AMT, PARAM_MOD3_VIA, PARAM_MOD3_CURVE},
    {PARAM_MOD4_SRC, PARAM_MOD4_DEST, PARAM_MOD4_AMT, PARAM_MOD4_VIA, PARAM_MOD4_CURVE},
    {PARAM_MOD5_SRC, PARAM_MOD5_DEST, PARAM_MOD5_AMT, PARAM_MOD5_VIA, PARAM_MOD5_CURVE},
    {PARAM_MOD6_SRC, PARAM_MOD6_DEST, PARAM_MOD6_AMT, PARAM_MOD6_VIA, PARAM_MOD6_CURVE},
    {PARAM_MOD7_SRC, PARAM_MOD7_DEST, PARAM_MOD7_AMT, PARAM_MOD7_VIA, PARAM_MOD7_CURVE},
    {PARAM_MOD8_SRC, PARAM_MOD8_DEST, PARAM_MOD8_AMT, PARAM_MOD8_VIA, PARAM_MOD8_CURVE},
    {PARAM_MOD9_SRC, PARAM_MOD9_DEST, PARAM_MOD9_AMT, PARAM_MOD9_VIA, PARAM_MOD9_CURVE},
    {PARAM_MOD10_SRC, PARAM_MOD10_DEST, PARAM_MOD10_AMT, PARAM_MOD10_VIA, PARAM_MOD10_CURVE},
};
static const uint16_t macro_targets[32][3] = {
    {PARAM_MAC1_1_DEST, PARAM_MAC1_1_AMT, PARAM_MAC1_1_POL},
    {PARAM_MAC1_2_DEST, PARAM_MAC1_2_AMT, PARAM_MAC1_2_POL},
    {PARAM_MAC1_3_DEST, PARAM_MAC1_3_AMT, PARAM_MAC1_3_POL},
    {PARAM_MAC1_4_DEST, PARAM_MAC1_4_AMT, PARAM_MAC1_4_POL},
    {PARAM_MAC1_5_DEST, PARAM_MAC1_5_AMT, PARAM_MAC1_5_POL},
    {PARAM_MAC1_6_DEST, PARAM_MAC1_6_AMT, PARAM_MAC1_6_POL},
    {PARAM_MAC1_7_DEST, PARAM_MAC1_7_AMT, PARAM_MAC1_7_POL},
    {PARAM_MAC1_8_DEST, PARAM_MAC1_8_AMT, PARAM_MAC1_8_POL},
    {PARAM_MAC2_1_DEST, PARAM_MAC2_1_AMT, PARAM_MAC2_1_POL},
    {PARAM_MAC2_2_DEST, PARAM_MAC2_2_AMT, PARAM_MAC2_2_POL},
    {PARAM_MAC2_3_DEST, PARAM_MAC2_3_AMT, PARAM_MAC2_3_POL},
    {PARAM_MAC2_4_DEST, PARAM_MAC2_4_AMT, PARAM_MAC2_4_POL},
    {PARAM_MAC2_5_DEST, PARAM_MAC2_5_AMT, PARAM_MAC2_5_POL},
    {PARAM_MAC2_6_DEST, PARAM_MAC2_6_AMT, PARAM_MAC2_6_POL},
    {PARAM_MAC2_7_DEST, PARAM_MAC2_7_AMT, PARAM_MAC2_7_POL},
    {PARAM_MAC2_8_DEST, PARAM_MAC2_8_AMT, PARAM_MAC2_8_POL},
    {PARAM_MAC3_1_DEST, PARAM_MAC3_1_AMT, PARAM_MAC3_1_POL},
    {PARAM_MAC3_2_DEST, PARAM_MAC3_2_AMT, PARAM_MAC3_2_POL},
    {PARAM_MAC3_3_DEST, PARAM_MAC3_3_AMT, PARAM_MAC3_3_POL},
    {PARAM_MAC3_4_DEST, PARAM_MAC3_4_AMT, PARAM_MAC3_4_POL},
    {PARAM_MAC3_5_DEST, PARAM_MAC3_5_AMT, PARAM_MAC3_5_POL},
    {PARAM_MAC3_6_DEST, PARAM_MAC3_6_AMT, PARAM_MAC3_6_POL},
    {PARAM_MAC3_7_DEST, PARAM_MAC3_7_AMT, PARAM_MAC3_7_POL},
    {PARAM_MAC3_8_DEST, PARAM_MAC3_8_AMT, PARAM_MAC3_8_POL},
    {PARAM_MAC4_1_DEST, PARAM_MAC4_1_AMT, PARAM_MAC4_1_POL},
    {PARAM_MAC4_2_DEST, PARAM_MAC4_2_AMT, PARAM_MAC4_2_POL},
    {PARAM_MAC4_3_DEST, PARAM_MAC4_3_AMT, PARAM_MAC4_3_POL},
    {PARAM_MAC4_4_DEST, PARAM_MAC4_4_AMT, PARAM_MAC4_4_POL},
    {PARAM_MAC4_5_DEST, PARAM_MAC4_5_AMT, PARAM_MAC4_5_POL},
    {PARAM_MAC4_6_DEST, PARAM_MAC4_6_AMT, PARAM_MAC4_6_POL},
    {PARAM_MAC4_7_DEST, PARAM_MAC4_7_AMT, PARAM_MAC4_7_POL},
    {PARAM_MAC4_8_DEST, PARAM_MAC4_8_AMT, PARAM_MAC4_8_POL},
};
static const uint16_t aux_envelope[3][13] = {
    {PARAM_FENV_ATTACK, PARAM_FENV_DECAY, PARAM_FENV_SUSTAIN, PARAM_FENV_RELEASE, PARAM_FENV_DELAY, PARAM_FENV_HOLD, PARAM_FENV_VEL, PARAM_FENV_KEY, PARAM_FENV_SLOPE_A, PARAM_FENV_SLOPE_D, PARAM_FENV_SLOPE_R, PARAM_FENV_LOOP, PARAM_FENV_RETRIG},
    {PARAM_ENV3_ATTACK, PARAM_ENV3_DECAY, PARAM_ENV3_SUSTAIN, PARAM_ENV3_RELEASE, PARAM_ENV3_DELAY, PARAM_ENV3_HOLD, PARAM_ENV3_VEL, PARAM_ENV3_KEY, PARAM_ENV3_SLOPE_A, PARAM_ENV3_SLOPE_D, PARAM_ENV3_SLOPE_R, PARAM_ENV3_LOOP, PARAM_ENV3_RETRIG},
    {PARAM_ENV4_ATTACK, PARAM_ENV4_DECAY, PARAM_ENV4_SUSTAIN, PARAM_ENV4_RELEASE, PARAM_ENV4_DELAY, PARAM_ENV4_HOLD, PARAM_ENV4_VEL, PARAM_ENV4_KEY, PARAM_ENV4_SLOPE_A, PARAM_ENV4_SLOPE_D, PARAM_ENV4_SLOPE_R, PARAM_ENV4_LOOP, PARAM_ENV4_RETRIG},
};

static int target_index(int id)
{
    unsigned low = 0, high = sizeof mod_targets / sizeof *mod_targets;
    while (low < high) {
        unsigned mid = (low + high) / 2u;
        unsigned index = mod_targets[mid];
        if (param_defs[index].id == id)
            return (int)index;
        if (param_defs[index].id < id)
            low = mid + 1u;
        else
            high = mid;
    }
    return -1;
}

static int is_destination(unsigned index)
{
    for (unsigned i = 0; i < MOD_MATRIX; i++)
        if (index == matrix[i][1])
            return 1;
    for (unsigned i = 0; i < MOD_ASSIGNMENTS; i++)
        if (index == macro_targets[i][0])
            return 1;
    return 0;
}

static void reset_modulation(void)
{
    memset(global_lfo, 0, sizeof global_lfo);
    memset(voice_lfo, 0, sizeof voice_lfo);
    memset(extra_contour, 0, sizeof extra_contour);
    memset(voice_age, 0, sizeof voice_age);
    for (unsigned i = 0; i < 6; i++)
        global_lfo[i].random = 12347u + 80129u * i;
    modulation_press = internal_ticks = 0;
    internal_phase = 0.0f;
    lfo_feedback[0] = 35;
    lfo_feedback[1] = lfo_feedback[2] = 0;
}

struct active_send {
    unsigned target, source, via, curve;
    float scale;
};

static unsigned collect_sends(struct active_send *sends, unsigned *mask)
{
    unsigned count = 0;
    *mask = 0;
    for (unsigned i = 0; i < MOD_MATRIX; i++) {
        const uint16_t *row = matrix[i];
        unsigned src = (unsigned)values[row[0]], via = (unsigned)values[row[3]];
        if (!src || !values[row[2]])
            continue;
        int dest = target_index(values[row[1]]);
        if (dest < 0)
            continue;
        *mask |= (1u << src) | (1u << via);
        sends[count++] = (struct active_send){(unsigned)dest, src, via, (unsigned)values[row[4]],
            (float)values[row[2]] * 0.01f};
    }
    for (unsigned i = 0; i < MOD_ASSIGNMENTS; i++) {
        const uint16_t *row = macro_targets[i];
        if (!values[row[1]])
            continue;
        int dest = target_index(values[row[0]]);
        if (dest >= 0)
            sends[count++] = (struct active_send){(unsigned)dest, 18u + i / 8u, 0u,
                3u + (unsigned)values[row[2]], (float)values[row[1]] * 0.01f};
    }
    return count;
}

static inline int send_delta(const struct active_send *s, const float *sources)
{
    float x = sources[s->source];
    if (s->curve >= 3u)
        x = s->curve == 5u ? 2.0f * x - 1.0f : s->curve == 4u ? -x : x;
    else
        x = mod_curve(x, (int)s->curve);
    float via = s->via ? sources[s->via] : 1.0f;
    const plat_param_t *p = &param_defs[s->target];
    float change = x * via * s->scale * (float)(p->max - p->min);
    return (int)(change + (change < 0.0f ? -0.5f : 0.5f));
}

static void apply_sends(const struct active_send *sends, unsigned count, const float *sources)
{
    /* Restore only the destinations written for the previous voice. Keep the
       original send order and clamp after all contributions to a destination. */
    for (unsigned i = 0; i < modulation_target_count; i++) {
        unsigned target = modulation_targets[i];
        mod_values[target] = values[target];
    }
    for (unsigned i = 0; i < count; i++) {
        const struct active_send *s = &sends[i];
        mod_values[s->target] += send_delta(s, sources);
    }
    for (unsigned i = 0; i < modulation_target_count; i++) {
        unsigned k = modulation_targets[i];
        mod_values[k] = clamp(mod_values[k], param_defs[k].min, param_defs[k].max);
    }
}

#if PRISM_PERF_SHARED_SENDS
struct prepared_sends {
    int base[MOD_MATRIX + MOD_ASSIGNMENTS];
    uint8_t local[MOD_MATRIX + MOD_ASSIGNMENTS];
    unsigned count;
};

static void prepare_shared_sends(struct prepared_sends *plan, const struct active_send *sends,
                                 unsigned count, unsigned local_sources, const float *common)
{
    plan->count = 0;
    for (unsigned i = 0; i < modulation_target_count; i++)
        mod_values[modulation_targets[i]] = values[modulation_targets[i]];
    for (unsigned i = 0; i < count; i++) {
        const struct active_send *s = &sends[i];
        if (((1u << s->source) | (1u << s->via)) & local_sources)
            plan->local[plan->count++] = (uint8_t)i;
        else
            mod_values[s->target] += send_delta(s, common);
    }
    for (unsigned i = 0; i < modulation_target_count; i++)
        plan->base[i] = mod_values[modulation_targets[i]];
}

static void apply_local_sends(const struct prepared_sends *plan, const struct active_send *sends,
                              const float *sources)
{
    for (unsigned i = 0; i < modulation_target_count; i++)
        mod_values[modulation_targets[i]] = plan->base[i];
    for (unsigned i = 0; i < plan->count; i++) {
        const struct active_send *s = &sends[plan->local[i]];
        mod_values[s->target] += send_delta(s, sources);
    }
    for (unsigned i = 0; i < modulation_target_count; i++) {
        unsigned k = modulation_targets[i];
        mod_values[k] = clamp(mod_values[k], param_defs[k].min, param_defs[k].max);
    }
}
#endif

static struct prism_lfo_config lfo_config(unsigned i, float bpm, float midi_hz, uint32_t *pulse)
{
    static const float division[] = {0.25f, 0.5f, 1.0f, 2.0f, 4.0f, 8.0f, 3.0f};
    static const uint16_t pulses[] = {96, 48, 24, 12, 6, 3, 8};
    const uint16_t *f = lfo_controls[i];
    int rate = i ? values[f[0]] : lfo_feedback[0];
    int depth = i ? values[f[1]] : lfo_feedback[1];
    int phase = i ? values[f[3]] : lfo_feedback[2];
    int clock = values[f[10]], div = values[f[11]];
    float hz = clock == 0 ? 0.04f * fm_exp2f((float)rate * 0.09f)
        : (clock == 2 ? midi_hz : bpm / 60.0f) * division[div];
    *pulse = (clock == 2 ? clock_pulses : internal_ticks) / pulses[div];
    float attack = 0.001f, decay = 0.001f, env = 0.0f;
    if (i < 3) {
        const uint16_t *a = lfo_env[i];
        attack += (float)values[a[0]] * 0.02f;
        decay += (float)values[a[1]] * 0.03f;
        env = (float)values[a[2]] * 0.01f;
    }
    return (struct prism_lfo_config){.speed=hz, .phase=(float)phase * 0.009999f, .depth=(float)depth * 0.01f,
        .symmetry=0.05f + (float)values[f[4]] * 0.009f, .delay=(float)values[f[5]] * 0.02f,
        .fade=0.001f + (float)values[f[6]] * 0.02f, .key=(float)values[f[7]] / 6000.0f,
        .attack=attack, .decay=decay, .env=env, .shape=values[f[2]], .reset=values[f[9]]};
}

static struct active_send sends[MOD_MATRIX + MOD_ASSIGNMENTS];
static unsigned modulation_mask;

static void refresh_sends(void)
{
    static unsigned prepared_serial;
    if (prepared_serial != patch_serial) {
        modulation_count = collect_sends(sends, &modulation_mask);
        modulation_target_count = 0;
        modulation_prepared = 0;
        for (unsigned i = 0; i < modulation_count; i++) {
            unsigned k = 0;
            while (k < modulation_target_count && modulation_targets[k] != sends[i].target)
                k++;
            if (k == modulation_target_count)
                modulation_targets[modulation_target_count++] = (uint16_t)sends[i].target;
        }
        prepared_serial = patch_serial;
    }
}

static unsigned prepare_modulation(unsigned frames, int single_core)
{
#if PRISM_PERF_SLOW_MOD
    static int global_cached;
    int was_global = global_cached;
    global_cached = 0;
#endif
    refresh_sends();
    unsigned mask = modulation_mask;
    active_params = render_params;
    voice_modulation = 0;
    active_fx = read_fx(values, clock_interval);
    memset(voice_params, 0, sizeof voice_params);
    float seconds = (float)frames / PRISM_RATE, bpm = (float)values[PARAM_MOD_TEMPO];
    internal_phase += seconds * bpm * 0.4f;
    if (internal_phase >= 1.0f) {
        unsigned elapsed = (unsigned)internal_phase;
        internal_ticks += elapsed;
        internal_phase -= (float)elapsed;
    }
    unsigned newest = PRISM_VOICES, active = 0;
    for (unsigned i = 0; i < PRISM_VOICES; i++) {
        if (synth.voice[i].stage != PRISM_IDLE) {
            active++;
            if (newest == PRISM_VOICES || synth.age - synth.voice[i].age < synth.age - synth.voice[newest].age)
                newest = i;
        }
    }
    int aux = controls.filter[0].env_source >= 2 ||
        (controls.route && controls.filter[1].env_source >= 2);
    if (!modulation_count && !aux) {
        modulation_press = synth.press_age;
        note_controls = controls;
        lfo_feedback[0] = values[PARAM_RATE];
        lfo_feedback[1] = values[PARAM_DEPTH];
        lfo_feedback[2] = values[PARAM_PHASE];
        return PRISM_VOICES;
    }
    int note = newest == PRISM_VOICES ? 60 : synth.voice[newest].note;
    float common[MOD_SOURCES] = {0};
    for (unsigned i = 0; i < 4; i++)
        common[18u+i] = (float)values[PARAM_MACRO1+i] * 0.01f;
    if ((mask & (1u << 11)) && !controls.f3_on)
        prism_contour_advance(&synth.env5, &render_params.env5_adsr, frames, synth.env5_note, synth.env5_velocity);
    common[11] = render_params.env5_adsr.extended ? synth.env5.output : synth.env5.value;
    common[13] = synth.held_count ? (float)(pressure > panel_pressure ? pressure : panel_pressure) / 127.0f : 0.0f;
    common[14] = (float)cc_values[1] / 127.0f;
    common[15] = ((float)bend - 8192.0f) / 8192.0f;
    common[22] = (float)cc_values[values[PARAM_MOD_CC_A]] / 127.0f;
    common[23] = (float)cc_values[values[PARAM_MOD_CC_B]] / 127.0f;
    common[24] = 1.0f;
    unsigned poly = 0;
    struct prism_lfo_config cfg[6];
    uint32_t pulse[6];
#if PRISM_PERF_SLOW_MOD
    static float previous[6];
    static unsigned held_mask;
    static uint32_t source_serial;
    if (source_serial != patch_serial || modulation_press != synth.press_age)
        held_mask = 0;
    source_serial = patch_serial;
#endif
    float midi_hz = clock_interval ? 1000000.0f / (float)clock_interval : bpm / 60.0f;
    for (unsigned k = 0; k < 6; k++) {
        if (!(mask & (2u << k)))
            continue;
        cfg[k] = lfo_config(k, bpm, midi_hz, &pulse[k]);
        common[k+1u] = lfo_step(&global_lfo[k], &cfg[k], seconds, note, modulation_press != synth.press_age, pulse[k]);
#if PRISM_PERF_SLOW_MOD
        unsigned bit = 1u << k;
        const struct prism_lfo_config *c = &cfg[k];
        /* LFO1 has rate/depth/phase feedback. Preserve its original cadence. */
        int slow = k && c->speed <= 0.4f && c->shape <= 1 && !c->reset &&
            !c->key && !c->env && !values[lfo_controls[k][8]] &&
            !values[lfo_controls[k][10]] && global_lfo[k].age >= c->delay + c->fade;
        if (slow && !(held_mask & bit)) {
            previous[k] = common[k+1u];
            held_mask |= bit;
        } else {
            if (slow)
                common[k+1u] = previous[k];
            held_mask &= ~bit;
        }
#endif
        if (values[lfo_controls[k][8]] && active <= 4)
            poly |= 1u << k;
    }
    modulation_press = synth.press_age;
    unsigned local_mask = (mask & ((15u << 7) | (1u << 12) | (3u << 16))) | poly;
    unsigned env_mask = (mask >> 8) & 7u;
    if (controls.filter[0].env_source >= 2)
        env_mask |= 1u << (controls.filter[0].env_source - 1);
    if (controls.route && controls.filter[1].env_source >= 2)
        env_mask |= 1u << (controls.filter[1].env_source - 1);
    struct prism_adsr env[3];
    for (unsigned k = 0; k < 3; k++) {
        if (!(env_mask & (1u << k)))
            continue;
        const uint16_t *a = aux_envelope[k];
        int adsr[] = {values[a[0]],values[a[1]],values[a[2]],values[a[3]]};
        struct prism_envelope_control extra = {values[a[4]],values[a[5]],values[a[6]],values[a[7]],
            {values[a[8]],values[a[9]],values[a[10]]},values[a[11]],values[a[12]]};
        env[k] = prism_contour_rates(adsr, &extra);
    }
    if (modulation_count)
        memcpy(mod_values, values, sizeof mod_values);
#if PRISM_PERF_SHARED_SENDS
    struct prepared_sends plan;
    if (local_mask && modulation_count && active)
        prepare_shared_sends(&plan, sends, modulation_count,
            ((15u << 7) | (1u << 12) | (3u << 16)) | (poly << 1), common);
#endif
    unsigned limit = PRISM_VOICES;
    for (unsigned i = 0; i < PRISM_VOICES; i++) {
        struct prism_voice *v = &synth.voice[i];
        if (v->stage == PRISM_IDLE)
            continue;
        int gate = v->age != voice_age[i];
        voice_age[i] = v->age;
        float source[MOD_SOURCES];
        memcpy(source, common, sizeof source);
        for (unsigned k = 0; k < 6; k++) {
            if (!(poly & (1u << k)))
                continue;
            struct prism_lfo *l = &voice_lfo[i][k];
            if (gate && !l->initialized)
                l->random = v->age * 6037u + k;
            source[k+1u] = lfo_step(l, &cfg[k], seconds, v->note, gate, pulse[k]);
        }
        for (unsigned k = 0; k < 3; k++) {
            if (!(env_mask & (1u << k)))
                continue;
            struct prism_contour *e = &extra_contour[i][k];
            int held = v->stage != PRISM_RELEASE;
            int retrigger = env[k].retrig == 1 && v->note != voice_note[i];
            prism_contour_gate(e, (gate || retrigger || e->stage == PRISM_IDLE) && held, held);
            source[8u+k] = prism_contour_advance(e, &env[k], frames, v->note, v->velocity);
            if (k)
                v->extra_env[k-1u] = source[8u+k];
        }
        voice_note[i] = v->note;
        if (!local_mask || !modulation_count)
            continue;
        source[7] = v->env;
        source[12] = v->velocity;
        source[16] = (float)v->note / 127.0f;
        source[17] = (float)((v->age * 747796405u) >> 24) / 127.5f - 1.0f;
#if PRISM_PERF_SHARED_SENDS
        apply_local_sends(&plan, sends, source);
#else
        apply_sends(sends, modulation_count, source);
#endif
        /* A voice can reuse its full prepared coefficients if every effective
           destination is identical. A base patch edit invalidates all slots. */
        uint32_t bit = 1u << i;
        int changed = !(modulation_prepared & bit);
        for (unsigned k = 0; k < modulation_target_count; k++) {
            int value = mod_values[modulation_targets[k]];
            changed |= value != prepared_targets[i][k];
            prepared_targets[i][k] = (int16_t)value;
        }
        if (changed || i == newest) {
            struct prism_controls mod = read_controls(mod_values);
            if (changed) {
                prism_prepare_cached(&mod, &local_params[i], &controls, &render_params);
                modulation_prepared |= bit;
            }
            if (i == newest)
                note_controls = mod;
        }
        voice_params[i] = &local_params[i];
        voice_modulation = 1;
        unsigned cap = prism_budget_limit(voice_params[i], single_core ? 45u : 85u);
        if (cap < limit)
            limit = cap;
        if (i == newest) {
            active_params = local_params[i];
            active_fx = read_fx(mod_values, clock_interval);
            lfo_feedback[0] = mod_values[PARAM_RATE];
            lfo_feedback[1] = mod_values[PARAM_DEPTH];
            lfo_feedback[2] = mod_values[PARAM_PHASE];
        }
    }
    if (modulation_count && (!local_mask || newest == PRISM_VOICES)) {
        apply_sends(sends, modulation_count, common);
#if PRISM_PERF_SLOW_MOD
        static uint32_t controls_serial;
        static int16_t cached_targets[MOD_MATRIX + MOD_ASSIGNMENTS];
        int changed = !was_global || controls_serial != patch_serial;
        for (unsigned k = 0; k < modulation_target_count; k++) {
            int value = mod_values[modulation_targets[k]];
            changed |= cached_targets[k] != value;
            cached_targets[k] = (int16_t)value;
        }
        if (changed) {
            note_controls = read_controls(mod_values);
            /* With no local routes, reuse the first per-voice prepared slot. */
            prism_prepare_cached(&note_controls, &local_params[0], &controls, &render_params);
            modulation_prepared &= ~1u;
            controls_serial = patch_serial;
        }
        global_cached = 1;
        /* A clocked delay can change with no edits to the patch or sends. */
        active_params = local_params[0];
        active_fx = read_fx(mod_values, clock_interval);
#else
        struct prism_controls mod = read_controls(mod_values);
        prism_prepare_cached(&mod, &active_params, &controls, &render_params);
        active_fx = read_fx(mod_values, clock_interval);
        note_controls = mod;
#endif
        lfo_feedback[0] = mod_values[PARAM_RATE];
        lfo_feedback[1] = mod_values[PARAM_DEPTH];
        lfo_feedback[2] = mod_values[PARAM_PHASE];
        limit = prism_budget_limit(&active_params, single_core ? 50u : 94u);
    } else if (!modulation_count) {
        lfo_feedback[0] = values[PARAM_RATE];
        lfo_feedback[1] = values[PARAM_DEPTH];
        lfo_feedback[2] = values[PARAM_PHASE];
    }
    return limit;
}
