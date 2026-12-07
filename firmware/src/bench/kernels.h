/* SPDX-License-Identifier: GPL-3.0-only */
#include "cases.h"
#include "../../build/prism_bench_tables.h"
#include "../../engine/modulation.h"

static volatile float bench_sink;
static float bench_in[BENCH_FRAMES];

static inline float bench_lookup(const float *table, float position)
{
    unsigned index = (unsigned)position;
    return table[index] + (table[index + 1u] - table[index]) * (position - (float)index);
}

static inline float bench_exp(float x)
{
    int power = (int)fm_floorf(x);
    fm_bits_t scale = {.u = (uint32_t)(127 + power) << 23};
    return scale.f * bench_lookup(bench_exp_table, (x - (float)power) * 64.0f);
}

static inline float bench_cubic(float x)
{
    float s = bounded(x * 0.5f, -1.0f, 1.0f);
    return s * (1.5f - 0.5f * s * s);
}

/* Dispatch outside the timed sample loop so the result describes the primitive. */
#define BENCH_LOOP(label, expression) case label: \
    for (unsigned i = 0; i < BENCH_FRAMES; i++) { \
        float v = bench_in[i]; \
        sum += (expression); \
    } \
    break

uint32_t prism_bench_sample(unsigned row, uint32_t (*clock)(void), struct prism_fx_storage *memory,
                           int16_t *delay)
{
    struct prism_controls controls = {.cutoff = 66, .resonance = 70};
    struct prism_render_params p;
    struct prism_filter filter;
    struct prism_filter_control filter_control = {.cutoff = 66, .resonance = 70};
    struct prism_filter_state fs = {.delay = delay, .fill = PRISM_COMB};
    struct prism_dist_state ds = {0};
    struct prism_fx fx = {.memory = memory};
    const struct prism_fx_config fx_config = {
        .mask = row >= BENCH_FX0 && row < BENCH_FX0 + 5 ? 1u << (row - BENCH_FX0) : 31u,
        .chorus_mix = .5f, .chorus_depth = 22.0f, .chorus_time = 125.0f, .chorus_rate = .001f,
        .phaser_mix = .5f, .stages = 6, .phaser_rate = .001f, .phaser_depth = .4f,
        .delay_mix = .5f, .delay_time = 400.5f, .delay_tone = .4f, .delay_feedback = .4f,
        .reverb_mix = .5f, .room = .55f, .damp = .55f, .pre = 149.5f,
        .threshold = .28f, .ratio = .65f, .attack = .04f, .release = .01f, .makeup = 1.0f, .knee = .05f
    };
    const struct prism_adsr adsr = {.attack = .001f, .decay = .001f, .sustain = .55f, .release = .001f};
    const struct prism_lfo_config lfo_config = {.speed = 1.35f, .depth = .65f, .symmetry = .5f};
    struct prism_lfo lfo = {0};
    struct prism_contour contour = {.stage = PRISM_ATTACK};
    struct prism_voice voice = {.stage = PRISM_SUSTAIN, .env = .95f};
    struct model_frame frame = {.p1 = .65f, .p2 = .7f, .p3 = .15f};
    float ladder[3][4] = {{0}};
    float x = .11f, sum = 0.0f;
    enum prism_wave wave = row >= BENCH_OSC0 && row < BENCH_FILTER0
        ? (enum prism_wave)(row - BENCH_OSC0 + 1u) : PRISM_SINE;
    struct prism_osc osc = {.state = {.string = delay, .string_fill = PRISM_STRING, .random = 101u}, .wave = wave};
    if (wave == PRISM_KS)
        for (unsigned i = 0; i < PRISM_STRING; i++)
            delay[i] = (int16_t)(i % 21u * 114u);
    controls.osc[0].wave = wave;
    controls.osc[0].level = 100;
    if (row == BENCH_PREPARE) {
        controls.osc[1].wave = PRISM_SAW;
        controls.osc[1].level = 100;
        controls.route = PRISM_SERIAL;
        controls.filter[1].model = PRISM_BIQUAD;
    }
    prism_prepare(&controls, &p);
    voice_pitch(&frame, &voice, &p, 0, 440.0f / (float)PRISM_RATE);
    p.dist_type = (int)row - BENCH_DIST0 + 1;
    p.dist_drive = 4.25f;
    p.dist_mix = .67f;
    p.dist_amount = .55f;
    p.dist_shape = .65f;
    if (row >= BENCH_FILTER0 && row < BENCH_DIST0)
        filter_control.model = (int)(row - BENCH_FILTER0);
    filter_prepare(&filter, &filter_control, 0);
    fx_begin(&fx, &fx_config);
    fx.chorus.fill = PRISM_CHORUS_RING;
    fx.delay.fill = PRISM_DELAY_RING;
    fx.delay.length = fx_config.delay_time;
    fx.reverb.fill = PRISM_REVERB_RING;
    fx.reverb.pre_fill = PRISM_PRE_RING;
    unsigned random = 1787u;
    for (unsigned i = 0; i < BENCH_FRAMES; i++) {
        random = random * 1664525u + 1013904223u;
        bench_in[i] = (float)(random >> 16) * (1.0f / 65536.0f);
    }

    uint32_t start = clock();
    switch (row) {
    BENCH_LOOP(BENCH_BASE, v);
    BENCH_LOOP(BENCH_MAC, x = x * .85f + v);
    BENCH_LOOP(BENCH_DIV, x = (v + .4f) / (1.0f + x));
    BENCH_LOOP(BENCH_CONVERT, (float)(int)(v * 65536.0f));
    BENCH_LOOP(BENCH_SQRT, fm_sqrtf(v + .1f));
    BENCH_LOOP(BENCH_SINE, sine_turn(v));
    BENCH_LOOP(BENCH_SINE_TABLE, bench_lookup(bench_sine_table, v * 512.0f));
    BENCH_LOOP(BENCH_EXP, pitch_ratio(v * 8.0f - 4.0f));
    BENCH_LOOP(BENCH_EXP_TABLE, bench_exp(v * 8.0f - 4.0f));
    BENCH_LOOP(BENCH_SAT, (v * 4.0f - 2.0f) / (1.0f + fm_fabsf(v * 4.0f - 2.0f)));
    BENCH_LOOP(BENCH_SAT_CUBIC, bench_cubic(v * 4.0f - 2.0f));
    BENCH_LOOP(BENCH_COEFF, fm_tanf((FM_PI * (20.0f / PRISM_RATE)) * fm_exp2f(v * 9.813781f)));
    BENCH_LOOP(BENCH_COEFF_TABLE, bench_lookup(bench_filter_table, v * 256.0f));
    BENCH_LOOP(BENCH_CLIP_ADAA, aa_clip_mode(&ds, v * 4.0f - 2.0f, 0));
    case BENCH_CLIP_2X:
        for (unsigned i = 0; i < BENCH_FRAMES; i++) {
            float v = bench_in[i] * 4.0f - 2.0f;
            sum += .5f * (bounded(.5f * (x + v), -1.0f, 1.0f) + bounded(v, -1.0f, 1.0f));
            x = v;
        }
        break;
    BENCH_LOOP(BENCH_FILTERS_3, ladder_step(v, ladder[0], &filter) +
               ladder_step(v * .75f, ladder[1], &filter) + ladder_step(v * .5f, ladder[2], &filter));
    BENCH_LOOP(BENCH_FILTER_SHARED, ladder_step(v * 2.25f, ladder[0], &filter));
    BENCH_LOOP(BENCH_LIMIT, limit_sample(v * 4.0f - 2.0f));
    case BENCH_AMP:
        for (unsigned i = 0; i < BENCH_FRAMES; i++) {
            p.sustain = bench_in[i];
            basic_amp_step(&voice, &p);
            sum += voice.env;
        }
        break;
    case BENCH_ENV:
        for (unsigned i = 0; i < BENCH_FRAMES; i++)
            sum += prism_contour_advance(&contour, &adsr, 1, 60, .85f);
        break;
    case BENCH_LFO:
        for (unsigned i = 0; i < BENCH_FRAMES; i++)
            sum += lfo_step(&lfo, &lfo_config, 256.0f / PRISM_RATE, 60, i == 0, 0);
        break;
    case BENCH_PREPARE:
        for (unsigned i = 0; i < BENCH_FRAMES; i++) {
            controls.cutoff = (int)(bench_in[i] * 100.0f);
            prism_prepare(&controls, &p);
            sum += p.filter[0].g[0];
        }
        break;
    default:
        if (row < BENCH_FILTER0) {
            for (unsigned i = 0; i < BENCH_FRAMES; i++)
                sum += model_oscillator(&osc, &frame, 0.0f);
        } else if (row < BENCH_DIST0) {
            for (unsigned i = 0; i < BENCH_FRAMES; i++)
                sum += filter_sample(&fs, &filter, bench_in[i] - .5f);
        } else if (row < BENCH_FX0) {
            for (unsigned i = 0; i < BENCH_FRAMES; i++)
                sum += distortion_sample(&ds, &p, bench_in[i] - .5f);
        } else {
            for (unsigned i = 0; i < BENCH_FRAMES; i++) {
                float y = bench_in[i] - .5f;
                struct prism_stereo out = fx_chain(&fx, &fx_config, (struct prism_stereo){y, -.83f * y});
                sum += out.l + out.r;
            }
        }
        break;
    }
    uint32_t elapsed = clock() - start;
    bench_sink = sum;
    return elapsed;
}
#undef BENCH_LOOP
