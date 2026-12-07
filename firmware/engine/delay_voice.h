/* SPDX-License-Identifier: GPL-3.0-only */
#pragma once

enum { DELAY_COMB = 1u << PRISM_OSCS };

struct string_run {
    int16_t *ring;
    unsigned head, delay, warmup;
    uint32_t random;
    int first;
    float last, ap, feedback, phase, dc;
    float allpass, damping, decay, excitation, step;
};

static inline struct string_run string_run_begin(const struct prism_osc *osc, const struct model_frame *f)
{
    const struct prism_model_state *s = &osc->state;
    return (struct string_run){
        .ring = s->string, .head = s->string_head, .delay = f->string_delay,
        .warmup = s->string_fill <= f->string_delay ? f->string_delay - s->string_fill + 1u : 0u,
        .random = s->random, .first = !s->string_fill, .last = s->string_last, .ap = s->string_ap,
        .feedback = s->feedback, .phase = osc->phase, .dc = osc->dc,
        .allpass = f->string_ap, .damping = f->string_damp, .decay = 0.92f + f->p1 * 0.078f,
        .excitation = 0.75f + f->p2 * 0.25f, .step = f->dt,
    };
}

static inline __attribute__((always_inline)) float string_run_step(struct string_run *s)
{
    float current;
    if (s->warmup) {
        current = random_bipolar(&s->random);
        if (!s->first)
            current *= s->excitation;
        s->first = 0;
        s->warmup--;
    } else {
        float sample = string_read(s->ring, s->head, s->delay);
        current = string_fractional(sample, s->last, s->ap, s->allpass);
        s->ap = fm_flush(current);
        s->last = sample;
    }
    string_write(s->ring, s->head, current, s->feedback, s->damping, s->decay);
    s->feedback = fm_flush(current);
    s->head = (s->head + 1u) & (PRISM_STRING - 1u);
    float phase = s->phase + s->step;
    s->phase = phase >= 1.0f ? phase - 1.0f : phase;
    float output = bounded(current, -1.1f, 1.1f);
    s->dc = fm_flush(s->dc + (output - s->dc) * 0.0015f);
    return output - s->dc;
}

static inline unsigned delay_fill(unsigned fill, unsigned before, unsigned after, unsigned ring)
{
    /* The block is shorter than either ring, so the distance is the write count. */
    unsigned total = fill + ((after - before) & (ring - 1u));
    return total < ring ? total : ring;
}

static inline void string_run_end(struct prism_osc *osc, const struct string_run *run)
{
    struct prism_model_state *s = &osc->state;
    s->string_fill = delay_fill(s->string_fill, s->string_head, run->head, PRISM_STRING);
    s->string_head = run->head;
    s->random = run->random;
    s->string_last = run->last;
    s->string_ap = run->ap;
    s->feedback = run->feedback;
    osc->phase = run->phase;
    osc->dc = run->dc;
}

struct comb_run {
    int16_t *ring;
    unsigned head, delay, warmup;
    float fraction, damping, polarity, resonance, low;
};

static inline struct comb_run comb_run_begin(const struct prism_filter_state *s, const struct prism_filter *p)
{
    unsigned delay = (unsigned)p->delay;
    return (struct comb_run){
        .ring = s->delay, .head = s->head, .delay = delay,
        .warmup = s->fill <= delay ? delay - s->fill + 1u : 0u,
        .fraction = p->delay - (float)delay, .damping = 0.65f - 0.60f * p->shape,
        .polarity = p->mode == 2 ? -1.0f : 1.0f, .resonance = p->resonance * 0.95f, .low = s->z[0],
    };
}

static inline __attribute__((always_inline)) float comb_run_step(struct comb_run *s, float input)
{
    float delayed = 0.0f;
    if (s->warmup) {
        s->warmup--;
    } else {
        delayed = comb_read(s->ring, s->head, s->delay, s->fraction);
    }
    float output = comb_write(s->ring, s->head, &s->low, input, delayed, s->damping, s->polarity, s->resonance);
    s->head = (s->head + 1u) & (PRISM_COMB - 1u);
    return output;
}

static inline void comb_run_end(struct prism_filter_state *s, const struct comb_run *run)
{
    s->fill = delay_fill(s->fill, s->head, run->head, PRISM_COMB);
    s->head = run->head;
    s->z[0] = run->low;
}

static inline unsigned delay_voice_paths(const struct prism_voice *v, const struct prism_render_params *p,
                                         unsigned dynamic, unsigned sliding, unsigned frames)
{
    if (p->coupled || p->route != PRISM_SINGLE || v->stage == PRISM_IDLE ||
        frames >= PRISM_STRING || frames >= PRISM_COMB)
        return 0;
    int string_patch = p->waves[0] == PRISM_KS || p->waves[1] == PRISM_KS || p->waves[2] == PRISM_KS;
    int comb_patch = !dynamic && !sliding && p->filter[0].model == PRISM_COMB_FILTER && v->filters[0].delay;
    if (!string_patch && !comb_patch)
        return 0;
    unsigned paths = comb_patch ? DELAY_COMB : 0;
    for (unsigned k = 0; k < PRISM_OSCS; k++) {
        if (!(p->enabled & (1u << k)))
            continue;
        if (v->osc[k].fade)
            return 0;
        if (v->osc[k].wave == PRISM_KS && v->osc[k].state.string)
            paths |= 1u << k;
    }
    return paths;
}
