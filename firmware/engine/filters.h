/* SPDX-License-Identifier: GPL-3.0-only */
#pragma once

static void filter_tune(struct prism_filter *f, float position)
{
    f->position = bounded(position, 0.0f, 1.0f);
    if (f->model == PRISM_COMB_FILTER) {
        float hz = (f->half_rate ? 40.0f : 20.0f) * fm_exp2f(f->position * 9.813781f);
        f->delay = bounded((float)PRISM_RATE / hz, 2.0f, PRISM_COMB - 2.0f);
        return;
    }
    if (f->model == PRISM_VOWEL) {
        /* Three original band centers, morphed between five vowel regions. */
        static const float centers[5][3] = {
            {750.0f, 1180.0f, 2510.0f}, {470.0f, 1890.0f, 2600.0f}, {280.0f, 2250.0f, 2950.0f},
            {500.0f, 830.0f, 2420.0f}, {300.0f, 680.0f, 2180.0f},
        };
        float vowel = f->shape * 3.9999f;
        unsigned at = (unsigned)vowel;
        float scale = pitch_ratio(3.0f * (f->position - 0.5f) + 2.0f * f->shift);
        for (unsigned i = 0; i < 3; i++) {
            float center = centers[at][i] + (vowel - (float)at) * (centers[at + 1u][i] - centers[at][i]);
            float g = fm_tanf((FM_PI / (float)PRISM_RATE) * bounded(center * scale * (f->half_rate ? 2.0f : 1.0f), 35.0f, 14000.0f));
            f->g[i] = g;
            f->inv[i] = 1.0f / (1.0f + g * (g + f->q));
        }
        return;
    }
    float g;
    if (PRISM_OPT_ENABLED(OPT_CUTOFF))
        g = dsp_lookup(f->half_rate ? prism_cutoff_1 : prism_cutoff_0, f->position * 256.0f);
    else {
        float hz = (f->half_rate ? 40.0f : 20.0f) * fm_exp2f(f->position * 9.813781f);
        g = fm_tanf((FM_PI / (float)PRISM_RATE) * bounded(hz, 20.0f, 18000.0f));
    }
    if (f->model == PRISM_BIQUAD || f->model == PRISM_SALLEN_KEY) {
        f->g[0] = g;
        f->pole = 1.0f / (1.0f + g * (g + f->q));
        return;
    }
    f->g[0] = g / (1.0f + g);
    f->pole = 1.0f - f->g[0];
    if (f->model == PRISM_DIODE) {
        /* The later sections are intentionally slower than the input pole. */
        for (unsigned i = 1; i < 4; i++) {
            float scaled = g * (0.77f - (float)i * 0.055f);
            f->g[i] = scaled / (1.0f + scaled);
        }
        f->feedback_gain = f->feedback * f->g[0] * f->g[1] * f->g[2] * f->g[3];
    } else {
        float g2 = f->g[0] * f->g[0];
        f->feedback_gain = f->feedback * g2 * g2;
    }
}

int prism_filter_mode(int model, int mode)
{
    static const unsigned supported[] = {0x0f, 0x1f, 0x0d, 0x1e7, 0x07, 0x01, 0x05};
    return supported[model] & (1u << mode) ? mode : 0;
}

static void filter_prepare(struct prism_filter *f, const struct prism_filter_control *c, unsigned half_rate)
{
    *f = (struct prism_filter){
        .half_rate = half_rate, .model = c->model, .mode = prism_filter_mode(c->model, c->mode), .fm_src = c->fm_amt ? c->fm_src : 0,
        .resonance = (float)c->resonance * 0.01f, .drive = 1.0f + (float)c->drive * 0.03f,
        .env_amt = (float)c->env_amt * 0.006f, .key = (float)c->key / 11800.0f,
        .drift = (float)c->drift * 0.00001f,
        .fm_amt = (float)c->fm_amt * 0.003f, .shape = (float)c->shape * 0.01f, .shift = (float)c->shift * 0.01f,
    };
    f->feedback = f->resonance * (f->model == PRISM_DIODE ? 3.35f : f->model == PRISM_POLYVOX ? 3.80f : 3.70f);
    f->q = f->model == PRISM_VOWEL ? 0.62f - 0.54f * f->resonance : 1.42f - 1.29f * f->resonance;
    filter_tune(f, (float)c->cutoff * 0.01f);
}

static inline __attribute__((always_inline)) float ladder_input(float x, float feedback_gain, float clip)
{
    float q = fm_fabsf(x) * clip;
    float a = feedback_gain;
    /* The error in x/(1+q+a) is bounded by 4*a/(27*clip).
     * Leave a margin for float rounding at the boundary. */
    if (a == 0.0f || (M84_OPT_ENABLED(OPT_LADDER_BOUND) && a <= clip * 6.0e-5f))
        return x / (1.0f + q + a);
    float diff = 1.0f + q - a;
    return x * 2.0f / (1.0f + q + a + fm_sqrtf(diff * diff + 4.0f * a));
}

static inline __attribute__((always_inline)) float ladder_step(float input, float state[4], const struct prism_filter *p)
{
    float g = p->g[0];
    float x = p->drive * input;
    if (p->feedback != 0.0f) {
        float rest = p->pole * (state[3] + g * (state[2] + g * (state[1] + g * state[0])));
        x -= p->feedback * rest;
    }
    float clip = p->model == PRISM_POLYVOX ? (x >= 0.0f ? 0.42f : 0.29f) : 0.25f;
    float u = ladder_input(x, p->feedback_gain, clip);
    float tap[4], y = u;
    for (unsigned i = 0; i < 4; i++) {
        float correction = g * (y - state[i]);
        y = state[i] + correction;
        state[i] = fm_flush(y + correction);
        tap[i] = y;
    }
    switch (p->mode) {
    case 1: return 4.0f * (tap[1] - 2.0f * tap[2] + tap[3]);
    case 2: return u - 4.0f * tap[0] + 6.0f * tap[1] - 4.0f * tap[2] + tap[3];
    case 3: return tap[1];
    case 4: return tap[0];
    default: return tap[3];
    }
}

static inline float diode_step(float input, float state[4], const struct prism_filter *p)
{
    float rest = 0.0f;
    for (unsigned i = 0; i < 4; i++)
        rest = (1.0f - p->g[i]) * state[i] + p->g[i] * rest;
    float x = p->drive * (1.0f + 0.45f * p->resonance) * input - p->feedback * rest;
    float u = ladder_input(x, p->feedback_gain, 0.16f);
    float tap[4], y = u;
    for (unsigned i = 0; i < 4; i++) {
        float correction = p->g[i] * (y - state[i]);
        y = state[i] + correction;
        state[i] = fm_flush(y + correction);
        tap[i] = y;
    }
    if (p->mode == 2)
        return u - 3.0f * tap[0] + 3.0f * tap[1] - tap[2];
    return p->mode == 3 ? tap[1] : tap[3];
}

#if PRISM_PERF_DIODE
struct diode_run {
    float z[4], g[4], complement[4];
    float drive, feedback, feedback_gain;
    int mode;
};

static inline void diode_retune(struct diode_run *run, const struct prism_filter *p)
{
    run->drive = p->drive * (1.0f + 0.45f * p->resonance);
    run->feedback = p->feedback;
    run->feedback_gain = p->feedback_gain;
    run->mode = p->mode;
    for (unsigned i = 0; i < 4; i++) {
        run->g[i] = p->g[i];
        run->complement[i] = 1.0f - p->g[i];
    }
}

static inline struct diode_run diode_begin(const struct prism_filter *p, const float z[4])
{
    struct diode_run run;
    diode_retune(&run, p);
    for (unsigned i = 0; i < 4; i++)
        run.z[i] = z[i];
    return run;
}

static inline float diode_run_step(struct diode_run *run, float input)
{
    float rest = 0.0f;
    for (unsigned i = 0; i < 4; i++)
        rest = run->complement[i] * run->z[i] + run->g[i] * rest;
    float u = ladder_input(run->drive * input - run->feedback * rest, run->feedback_gain, 0.16f);
    float tap[4], y = u;
    for (unsigned i = 0; i < 4; i++) {
        float correction = run->g[i] * (y - run->z[i]);
        y = run->z[i] + correction;
        run->z[i] = fm_flush(y + correction);
        tap[i] = y;
    }
    if (run->mode == 2)
        return u - 3.0f * tap[0] + 3.0f * tap[1] - tap[2];
    return run->mode == 3 ? tap[1] : tap[3];
}
#endif

static inline __attribute__((always_inline)) float svf_step(float input, float z[2], float g, float q, float inv, float *low)
{
    float band = (z[0] + g * (input - z[1])) * inv;
    *low = z[1] + g * band;
    z[0] = fm_flush(2.0f * band - z[0]);
    z[1] = fm_flush(2.0f * *low - z[1]);
    return q * band;
}

static void filter_reset(struct prism_filter_state *s, const struct prism_filter *p)
{
    unsigned tag = (unsigned)p->model + 1u;
    if (s->model_tag != tag)
        *s = (struct prism_filter_state){.delay = s->delay, .model_tag = tag, .position = p->position};
}

static inline float comb_read(const int16_t *ring, unsigned head, unsigned delay, float fraction)
{
    unsigned i = (head - delay) & (PRISM_COMB - 1u);
    float a = (float)ring[i], b = (float)ring[(i - 1u) & (PRISM_COMB - 1u)];
    return (a + fraction * (b - a)) * (2.0f / 32768.0f);
}

static inline float comb_write(int16_t *ring, unsigned head, float *low, float input,
                               float delayed, float damping, float polarity, float resonance)
{
    *low = fm_flush(*low + damping * (delayed - *low));
    float wet = *low * polarity;
    float write = bounded(input + resonance * wet, -1.999f, 1.999f);
    ring[head] = (int16_t)(write * 16384.0f);
    return 0.62f * (input + wet);
}

static inline float filter_sample(struct prism_filter_state *s, const struct prism_filter *p, float input)
{
    if (p->model <= PRISM_POLYVOX)
        return ladder_step(input, s->z, p);
    if (p->model == PRISM_DIODE)
        return diode_step(input, s->z, p);
    if (p->model == PRISM_COMB_FILTER) {
        if (!s->delay)
            return input;
        unsigned n = (unsigned)p->delay;
        float delayed = s->fill > n ? comb_read(s->delay, s->head, n, p->delay - (float)n) : 0.0f;
        float output = comb_write(s->delay, s->head, &s->z[0], input, delayed,
                                  0.65f - 0.60f * p->shape, p->mode == 2 ? -1.0f : 1.0f,
                                  p->resonance * 0.95f);
        s->head = (s->head + 1u) & (PRISM_COMB - 1u);
        if (s->fill < PRISM_COMB)
            s->fill++;
        return output;
    }
    if (p->model == PRISM_VOWEL) {
        float result = 0.0f;
        for (unsigned i = 0; i < 3; i++) {
            float low, g = p->g[i];
            result += svf_step(input, s->z + 2u * i, g, p->q, p->inv[i], &low)
                * (1.0f - 0.22f * (float)i);
        }
        return result;
    }
    if (p->model == PRISM_SALLEN_KEY) {
        float x = p->drive * input;
        float feedback = 0.32f * p->resonance * s->z[0];
        x += feedback / (1.0f + 2.0f * fm_fabsf(feedback));
        input = x / (1.0f + 0.45f * fm_fabsf(x));
    }
    float low;
    float band = svf_step(input, s->z, p->g[0], p->q, p->pole, &low);
    float high = input - low - band;
    switch (p->mode) {
    case 1: return band;
    case 2: return high;
    case 5: return low + high;
    case 6: return input + band;
    case 7: return input + low;
    case 8: return input + high;
    default: return low;
    }
}

struct filter_ramp {
    float g[4], inv[3], pole, feedback_gain, delay;
};

static int filter_ramp_start(struct prism_filter *filter, struct prism_filter_state *state,
                             struct filter_ramp *step, unsigned frames)
{
    if (!frames || state->position == filter->position)
        return 0;
    struct prism_filter target = *filter;
    filter_tune(filter, state->position);
    state->position = target.position;
    float inv = 1.0f / (float)frames;
    for (unsigned k = 0; k < 4; k++)
        step->g[k] = (target.g[k] - filter->g[k]) * inv;
    for (unsigned k = 0; k < 3; k++)
        step->inv[k] = (target.inv[k] - filter->inv[k]) * inv;
    step->pole = (target.pole - filter->pole) * inv;
    step->feedback_gain = (target.feedback_gain - filter->feedback_gain) * inv;
    step->delay = (target.delay - filter->delay) * inv;
    return 1;
}

static inline __attribute__((always_inline)) void filter_ramp_step(struct prism_filter *f, const struct filter_ramp *step)
{
    for (unsigned k = 0; k < 4; k++)
        f->g[k] += step->g[k];
    for (unsigned k = 0; k < 3; k++)
        f->inv[k] += step->inv[k];
    f->pole += step->pole;
    f->feedback_gain += step->feedback_gain;
    f->delay += step->delay;
}

static void filter_update(struct prism_filter *f, struct prism_filter_state *s,
                          const struct prism_filter *base, float note, float env, float source, float drift)
{
    float target = bounded(base->position + base->key * (note - 60.0f) + base->env_amt * env
                           + base->fm_amt * bounded(source, -1.0f, 1.0f) + base->drift * drift, 0.0f, 1.0f);
    s->position += 0.55f * (target - s->position);
    filter_tune(f, s->position);
}
