/* SPDX-License-Identifier: GPL-3.0-only */
#pragma once

static inline __attribute__((always_inline)) float fx_lerp(float a, float b, float t) { return a + t * (b - a); }

static inline __attribute__((always_inline)) int16_t fx_store(float x, unsigned flags)
{
    /* The final clamp handles infinities and overloads as well as finite samples. */
    (void)flags;
    if (x != x)
        return 0;
    return (int16_t)(bounded(x, -3.999f, 3.999f) * 8192.0f);
}

static inline __attribute__((always_inline)) unsigned fx_next(unsigned head, unsigned length) { return ++head == length ? 0u : head; }

struct fx_position { unsigned delay; float fraction; };

static inline __attribute__((always_inline)) struct fx_position fx_position(float samples)
{
    unsigned delay = (unsigned)samples;
    return (struct fx_position){delay, samples - (float)delay};
}

static inline __attribute__((always_inline)) float fx_read(const int16_t *ring, unsigned size, unsigned head, unsigned fill,
                            struct fx_position tap, unsigned flags)
{
    if (fill < tap.delay)
        return 0.0f;
    if (size == PRISM_CHORUS_RING && fill == PRISM_CHORUS_RING && !(flags & FX_FIXED)) {
        unsigned at = (head - tap.delay) & (PRISM_CHORUS_RING - 1u);
        return fx_lerp((float)ring[at], (float)ring[(at - 1u) & (PRISM_CHORUS_RING - 1u)],
                       tap.fraction) * (1.0f / 8192.0f);
    }
    unsigned i = head + size - tap.delay;
    if (i >= size)
        i -= size;
    int a = ring[i], b = fill == tap.delay ? 0 : ring[i ? i - 1u : size - 1u];
    if (flags & FX_FIXED) {
        int f = (int)(tap.fraction * 32768.0f);
        return (float)(a * (32768 - f) + b * f) * (1.0f / 268435456.0f);
    }
    return fx_lerp((float)a, (float)b, tap.fraction) * (1.0f / 8192.0f);
}

static inline __attribute__((always_inline)) struct prism_stereo fx_read_pair(
    const int16_t *left, const int16_t *right, unsigned size, unsigned head,
    unsigned fill, struct fx_position tap, unsigned flags)
{
    if (fill < tap.delay)
        return (struct prism_stereo){0.0f, 0.0f};
    unsigned at = head + size - tap.delay;
    if (at >= size)
        at -= size;
    unsigned previous = at ? at - 1u : size - 1u;
    int a = left[at], b = right[at];
    int prior_l = fill == tap.delay ? 0 : left[previous];
    int prior_r = fill == tap.delay ? 0 : right[previous];
    if (flags & FX_FIXED) {
        int f = (int)(tap.fraction * 32768.0f);
        return (struct prism_stereo){
            (float)(a * (32768 - f) + prior_l * f) * (1.0f / 268435456.0f),
            (float)(b * (32768 - f) + prior_r * f) * (1.0f / 268435456.0f)};
    }
    return (struct prism_stereo){
        fx_lerp((float)a, (float)prior_l, tap.fraction) * (1.0f / 8192.0f),
        fx_lerp((float)b, (float)prior_r, tap.fraction) * (1.0f / 8192.0f)};
}

#if defined(PRISM_FX_TRIAL)
static inline __attribute__((always_inline)) struct prism_stereo fx_halfband(struct prism_fx_resample *s, unsigned stage,
                                               struct prism_stereo x)
{
    struct prism_stereo *h = s->fir[stage];
    unsigned at = s->fir_at[stage]++ & 7u;
    h[at] = x;
    struct prism_stereo a = h[(at - 6u) & 7u], b = h[(at - 2u) & 7u];
    struct prism_stereo c = h[(at - 4u) & 7u], d = h[(at - 3u) & 7u];
    return (struct prism_stereo){
        (16.0f*d.l + 9.0f*(b.l + c.l) - (x.l + a.l)) * 0.03125f,
        (16.0f*d.r + 9.0f*(b.r + c.r) - (x.r + a.r)) * 0.03125f
    };
}
#endif

static inline __attribute__((always_inline)) void fx_antialias(
    struct prism_fx_resample *s, struct prism_stereo x, float a)
{
    s->input.l = fm_flush(fx_lerp(s->input.l, x.l, a));
    s->input.r = fm_flush(fx_lerp(s->input.r, x.r, a));
    s->anti.l = fm_flush(fx_lerp(s->anti.l, s->input.l, a));
    s->anti.r = fm_flush(fx_lerp(s->anti.r, s->input.r, a));
}

static inline __attribute__((always_inline)) int fx_decimate(struct prism_fx_resample *s, struct prism_stereo x, unsigned div)
{
    /* Two anti-alias poles precede the reduced-rate delay lines. */
    fx_antialias(s, x, div == 2u ? 0.68f : 0.40f);
    s->phase = (s->phase + 1u) & (div - 1u);
    if (!s->phase)
        s->previous = s->wet;
    return !s->phase;
}

static inline __attribute__((always_inline)) struct prism_stereo fx_wet(struct prism_fx_resample *s, struct prism_stereo dry, float wet_mix,
                                         float inv_div)
{
    float t = (float)(s->phase + 1u) * inv_div;
    dry.l = fx_lerp(dry.l, fx_lerp(s->previous.l, s->wet.l, t), wet_mix);
    dry.r = fx_lerp(dry.r, fx_lerp(s->previous.r, s->wet.r, t), wet_mix);
    return dry;
}

static struct prism_stereo chorus_step(struct prism_fx *s, const struct prism_fx_config *p,
                                       struct prism_stereo x, const struct fx_position *held, unsigned flags)
{
    if (fx_decimate(&s->chorus.rate, x, 2u)) {
        unsigned head = s->chorus.head, fill = s->chorus.fill;
        float phase = s->chorus.phase;
        struct fx_position taps[3];
        for (unsigned k = 0; k < 3; k++) {
            if (held) {
                taps[k] = held[k];
            } else {
                float t = phase + (float)k * (1.0f / 3.0f);
                if (t >= 1.0f)
                    t -= 1.0f;
                taps[k] = fx_position(p->chorus_time + p->chorus_depth * (1.0f - 4.0f * fm_fabsf(t - 0.5f)));
            }
        }
        const int16_t *l = s->memory->chorus[0], *r = s->memory->chorus[1];
        struct prism_stereo tap0 = fx_read_pair(l, r, PRISM_CHORUS_RING, head, fill, taps[0], flags);
        float l0 = tap0.l, r0 = tap0.r;
        float l1 = fx_read(l, PRISM_CHORUS_RING, head, fill, taps[1], flags);
        float r2 = fx_read(r, PRISM_CHORUS_RING, head, fill, taps[2], flags);
        s->chorus.rate.wet.l = .43f * l0 + .36f * l1 + .21f * r2;
        s->chorus.rate.wet.r = .43f * r0 + .36f * r2 + .21f * l1;
        s->memory->chorus[0][head] = fx_store(s->chorus.rate.anti.l, flags);
        s->memory->chorus[1][head] = fx_store(s->chorus.rate.anti.r, flags);
        s->chorus.head = fx_next(head, PRISM_CHORUS_RING);
        if (fill < PRISM_CHORUS_RING)
            s->chorus.fill++;
        phase += p->chorus_rate;
        s->chorus.phase = phase >= 1.0f ? phase - 1.0f : phase;
    }
    return fx_wet(&s->chorus.rate, x, p->chorus_mix, 0.5f);
}

static inline __attribute__((always_inline)) float phaser_coefficient(
    struct prism_fx *s, const struct prism_fx_config *p)
{
    if (!(s->phaser.tick++ & 15u)) {
        float phase = s->phaser.phase + p->phaser_rate;
        s->phaser.phase = phase >= 1.0f ? phase - 1.0f : phase;
        s->phaser.coef = 0.60f + p->phaser_depth * (0.5f - fm_fabsf(s->phaser.phase - 0.5f));
    }
    return s->phaser.coef;
}

static inline __attribute__((always_inline)) float phaser_channel(
    float x, float a, float mix, const struct prism_fx_config *p, float *stage, float *feedback)
{
    float v = x + p->phaser_feedback * *feedback;
    for (unsigned j = 0; j < p->stages; j++) {
        float state = stage[j];
        float output = state - a * v;
        stage[j] = fm_flush(v + a * output);
        v = output;
    }
    *feedback = fm_flush(bounded(v, -6.0f, 6.0f));
    return fx_lerp(x, v, mix);
}

static inline __attribute__((always_inline)) struct prism_stereo phaser_step(
    struct prism_fx *s, const struct prism_fx_config *p, struct prism_stereo x,
    int held, float coefficient, float mix)
{
    float current = phaser_coefficient(s, p);
    float a = held ? coefficient : current;
    /* Interleave independent all-pass chains to hide the feedback dependency. */
    float b = a - 0.055f;
    float l = x.l + p->phaser_feedback * s->phaser.feedback[0];
    float r = x.r + p->phaser_feedback * s->phaser.feedback[1];
    for (unsigned j = 0; j < p->stages; j++) {
        float yl = s->phaser.stage[0][j] - a * l;
        float yr = s->phaser.stage[1][j] - b * r;
        s->phaser.stage[0][j] = fm_flush(l + a * yl);
        s->phaser.stage[1][j] = fm_flush(r + b * yr);
        l = yl;
        r = yr;
    }
    s->phaser.feedback[0] = fm_flush(bounded(l, -6.0f, 6.0f));
    s->phaser.feedback[1] = fm_flush(bounded(r, -6.0f, 6.0f));
    return (struct prism_stereo){fx_lerp(x.l, l, mix), fx_lerp(x.r, r, mix)};
}

static inline __attribute__((always_inline)) int fx_update_rate(struct prism_fx_resample *s, struct prism_stereo x,
                                 unsigned div, unsigned flags)
{
#if defined(PRISM_FX_TRIAL)
    if ((flags & FX_FIR) && div == 4u) {
        struct prism_stereo half = fx_halfband(s, 0, x);
        s->phase = (s->phase + 1u) & 3u;
        if (!(s->phase & 1u)) {
            s->anti = fx_halfband(s, 1, half);
            if (!s->phase)
                s->previous = s->wet;
        }
        return !s->phase;
    }
#else
    (void)flags;
#endif
    return fx_decimate(s, x, div);
}

static struct prism_stereo delay_step(struct prism_fx *s, const struct prism_fx_config *p,
                                      struct prism_stereo x, unsigned flags)
{
    if (fx_update_rate(&s->delay.rate, x, 4u, flags)) {
        unsigned head = s->delay.head, fill = s->delay.fill;
        if (!fill)
            s->delay.length = p->delay_time;
        else
            s->delay.length += bounded((p->delay_time - s->delay.length) * 0.01f, -0.28f, 0.28f);
        struct fx_position tap = fx_position(s->delay.length);
        struct prism_stereo pair = fx_read_pair(s->memory->delay[0], s->memory->delay[1],
                                                PRISM_DELAY_RING, head, fill, tap, flags);
        float l = pair.l, r = pair.r;
        s->delay.rate.wet = (struct prism_stereo){l, r};
        s->delay.feedback.l = fm_flush(fx_lerp(s->delay.feedback.l, l, p->delay_tone));
        s->delay.feedback.r = fm_flush(fx_lerp(s->delay.feedback.r, r, p->delay_tone));
        /* A centered signal starts on the left in full ping-pong mode. Stereo side information is retained. */
        float a = s->delay.rate.anti.l, b = s->delay.rate.anti.r;
        float ping = s->delay.feedback.r, pong = s->delay.feedback.l;
        s->memory->delay[0][head] = fx_store(fx_lerp(a, .72f * (a + b), p->delay_spread) +
                                             p->delay_feedback * fx_lerp(pong, ping, p->delay_spread), flags);
        s->memory->delay[1][head] = fx_store(fx_lerp(b, .5f * (b - a), p->delay_spread) +
                                             p->delay_feedback * fx_lerp(ping, pong, p->delay_spread), flags);
        s->delay.head = fx_next(head, PRISM_DELAY_RING);
        if (fill < PRISM_DELAY_RING)
            s->delay.fill++;
    }
    return fx_wet(&s->delay.rate, x, p->delay_mix, 0.25f);
}

#include "space.h"

static inline __attribute__((always_inline)) struct prism_stereo reverb_step(
    struct prism_fx *s, const struct prism_fx_config *p, struct prism_stereo x,
    const struct fx_position *taps, const struct prism_stereo *shared, unsigned flags)
{
    if (!PRISM_ALT_REVERB && p->reverb_model && p->reverb_model <= PRISM_REVERB_SPACE)
        return space_step(s, p, x);
    unsigned scale = 1u;
    float damp = p->damp;
#ifdef PRISM_TRIAL
    if (prism_trial_flags & 16u) {
        scale = 2u;
        damp = p->reverb_half_damp;
    }
#endif
    unsigned reverb_size = PRISM_REVERB_RING * scale, pre_size = PRISM_PRE_RING * scale;
    int update;
    if (shared) {
        s->reverb.rate.phase = (s->reverb.rate.phase + 1u) & 3u;
        update = !s->reverb.rate.phase;
        if (update) {
            s->reverb.rate.previous = s->reverb.rate.wet;
            s->reverb.rate.anti = *shared;
        }
    } else {
        update = fx_update_rate(&s->reverb.rate, x, 4u / scale, flags);
    }
    if (update) {
        static const float lines[] = {149.0f, 211.0f, 293.0f, 419.0f};
        unsigned h = s->reverb.head, pre = s->reverb.pre_head;
        float a = s->reverb.rate.anti.l, b = s->reverb.rate.anti.r;
        float mono = .5f * (a + b);
        float feed =
            p->pre < 1.0f ? mono : fx_read(s->memory->pre, pre_size, pre, s->reverb.pre_fill,
                flags & FX_PREPARED ? taps[4] : fx_position(p->pre * (float)scale), flags);
        s->memory->pre[pre] = fx_store(mono, flags);
        s->reverb.pre_head = fx_next(pre, pre_size);
        if (s->reverb.pre_fill < pre_size)
            s->reverb.pre_fill++;
        float f[4] = {0.0f}, sum = 0.0f;
        unsigned lines_used = p->options & PRISM_FX_LITE ? 2u : 4u;
        for (unsigned i = 0; i < lines_used; i++) {
            struct fx_position tap = flags & FX_PREPARED ? taps[i] : fx_position(lines[i] * (.45f + .75f * p->room) * (float)scale);
            float t = fx_read(s->memory->reverb[i], reverb_size, h, s->reverb.fill, tap, flags);
            f[i] = s->reverb.low[i] = fm_flush(fx_lerp(s->reverb.low[i], t, damp));
            sum += f[i];
        }
        float decay = .48f + .46f * p->room;
        if (p->classic_decay_offset != 0.0f)
            decay = bounded(decay + p->classic_decay_offset, 0.12f, 0.985f);
        float reflect = lines_used == 2u ? sum : .5f * sum;
        for (unsigned i = 0; i < lines_used; i++)
            s->memory->reverb[i][h] = fx_store((i & 1u ? -.42f : .42f) * feed + decay * (f[i] - reflect), flags);
        s->reverb.rate.wet = (struct prism_stereo){.58f * (f[0] - f[1] + f[2]), .58f * (f[0] + f[1] - f[3])};
        s->reverb.head = fx_next(h, reverb_size);
        if (s->reverb.fill < reverb_size)
            s->reverb.fill++;
    }
    return fx_wet(&s->reverb.rate, x, p->reverb_mix, 0.25f * (float)scale);
}

#if PRISM_ALT_REVERB
#include "reverb_models.h"
#endif

static struct prism_stereo compressor_step(struct prism_fx *s, const struct prism_fx_config *p,
                                           struct prism_stereo x)
{
    float l = fm_fabsf(x.l), r = fm_fabsf(x.r), peak = l > r ? l : r;
    s->compressor.env =
        fm_flush(fx_lerp(s->compressor.env, peak, peak > s->compressor.env ? p->attack : p->release));
    if (!(s->compressor.phase++ & 15u)) {
        float over = 6.0206f * fm_log2f(s->compressor.env + 1.0e-9f) - p->threshold;
        float half = 0.5f * p->knee;
        if (over < -half)
            over = 0.0f;
        else if (over < half) {
            float xk = over + half;
            over = xk * xk / (2.0f * p->knee);
        }
        s->compressor.target = p->makeup / fm_db2lin(over * p->ratio);
    }
    s->compressor.gain = fx_lerp(s->compressor.gain, s->compressor.target, 0.015f);
    return (struct prism_stereo){x.l * s->compressor.gain, x.r * s->compressor.gain};
}

static void fx_begin(struct prism_fx *s, const struct prism_fx_config *p)
{
    static const struct prism_fx clear = {0};
    unsigned changed = s->active ^ p->mask;
    if (changed & PRISM_FX_CHORUS)
        s->chorus = clear.chorus;
    if ((changed & PRISM_FX_PHASER) || s->phaser.count != p->stages) {
        s->phaser = clear.phaser;
        s->phaser.count = p->stages;
    }
    if (changed & PRISM_FX_DELAY)
        s->delay = clear.delay;
    if ((changed & PRISM_FX_REVERB) || s->reverb_model != p->reverb_model ||
        ((s->options ^ p->options) & PRISM_FX_LITE))
        s->reverb = clear.reverb;
    if (changed & PRISM_FX_COMP) {
        s->compressor = clear.compressor;
        s->compressor.gain = s->compressor.target = 1.0f;
    }
#if PRISM_ALT_REVERB
    if ((p->mask & PRISM_FX_REVERB) && p->reverb_model)
        reverb_prepare(&s->reverb.network, p);
#endif
    if (!PRISM_ALT_REVERB && (p->mask & PRISM_FX_REVERB) && p->reverb_model && p->reverb_model <= PRISM_REVERB_SPACE)
        space_prepare(&s->reverb.network, p);
    s->reverb_model = p->reverb_model;
    s->active = p->mask;
    s->options = p->options;
}

static inline struct prism_stereo fx_chain(struct prism_fx *s, const struct prism_fx_config *p,
                                           struct prism_stereo x)
{
    if (p->mask & PRISM_FX_CHORUS)
        x = chorus_step(s, p, x, 0, 0);
    if (p->mask & PRISM_FX_PHASER)
        x = phaser_step(s, p, x, 0, 0.0f, p->phaser_mix * 0.72f);
    if (p->mask & PRISM_FX_DELAY)
        x = delay_step(s, p, x, 0);
    if (p->mask & PRISM_FX_REVERB)
#if PRISM_ALT_REVERB
        x = p->reverb_model ? reverb_alternate(s, p, x) : reverb_step(s, p, x, 0, 0, 0);
#else
        x = reverb_step(s, p, x, 0, 0, 0);
#endif
    if (p->mask & PRISM_FX_COMP)
        x = compressor_step(s, p, x);
    return x;
}
