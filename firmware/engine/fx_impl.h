/* SPDX-License-Identifier: GPL-3.0-only */
#pragma once

static inline float fx_lerp(float a, float b, float t) { return a + t * (b - a); }

static inline int16_t fx_store(float x) { if (!(x >= -16.0f && x <= 16.0f))
        x = x > 16.0f ? 3.999f : x < -16.0f ? -3.999f : 0.0f;
    return (int16_t)(bounded(x, -3.999f, 3.999f) * 8192.0f); }

static inline unsigned fx_next(unsigned head, unsigned length) { return ++head == length ? 0u : head; }

static inline float fx_tap(const int16_t *ring, unsigned size, unsigned head, unsigned fill, float samples)
{
    unsigned delay = (unsigned)samples;
    if (fill < delay)
        return 0.0f;
    unsigned i = head + size - delay;
    if (i >= size)
        i -= size;
    float a = (float)ring[i], b = fill == delay ? 0.0f : (float)ring[i ? i - 1u : size - 1u];
    return fx_lerp(a, b, samples - (float)delay) * (1.0f / 8192.0f);
}

static inline int fx_decimate(struct prism_fx_resample *s, struct prism_stereo x, unsigned div)
{
    /* Two anti-alias poles precede the reduced-rate delay lines. */
    float a = div == 2u ? 0.68f : 0.40f;
    s->input.l = fm_flush(fx_lerp(s->input.l, x.l, a));
    s->input.r = fm_flush(fx_lerp(s->input.r, x.r, a));
    s->anti.l = fm_flush(fx_lerp(s->anti.l, s->input.l, a));
    s->anti.r = fm_flush(fx_lerp(s->anti.r, s->input.r, a));
    s->phase = (s->phase + 1u) & (div - 1u);
    if (!s->phase)
        s->previous = s->wet;
    return !s->phase;
}

static inline struct prism_stereo fx_wet(struct prism_fx_resample *s, struct prism_stereo dry, float wet_mix,
                                         float inv_div)
{
    float t = (float)(s->phase + 1u) * inv_div;
    dry.l = fx_lerp(dry.l, fx_lerp(s->previous.l, s->wet.l, t), wet_mix);
    dry.r = fx_lerp(dry.r, fx_lerp(s->previous.r, s->wet.r, t), wet_mix);
    return dry;
}

static struct prism_stereo chorus_step(struct prism_fx *s, const struct prism_fx_config *p,
                                       struct prism_stereo x)
{
    if (fx_decimate(&s->chorus.rate, x, 2u)) {
        unsigned head = s->chorus.head, fill = s->chorus.fill;
        float phase = s->chorus.phase;
        float taps[3];
        for (unsigned k = 0; k < 3; k++) {
            float t = phase + (float)k * (1.0f / 3.0f);
            if (t >= 1.0f)
                t -= 1.0f;
            taps[k] = p->chorus_time + p->chorus_depth * (1.0f - 4.0f * fm_fabsf(t - 0.5f));
        }
        const int16_t *l = s->memory->chorus[0], *r = s->memory->chorus[1];
        s->chorus.rate.wet.l = .43f * fx_tap(l, PRISM_CHORUS_RING, head, fill, taps[0]) +
                               .36f * fx_tap(l, PRISM_CHORUS_RING, head, fill, taps[1]) +
                               .21f * fx_tap(r, PRISM_CHORUS_RING, head, fill, taps[2]);
        s->chorus.rate.wet.r = .43f * fx_tap(r, PRISM_CHORUS_RING, head, fill, taps[0]) +
                               .36f * fx_tap(r, PRISM_CHORUS_RING, head, fill, taps[2]) +
                               .21f * fx_tap(l, PRISM_CHORUS_RING, head, fill, taps[1]);
        s->memory->chorus[0][head] = fx_store(s->chorus.rate.anti.l);
        s->memory->chorus[1][head] = fx_store(s->chorus.rate.anti.r);
        s->chorus.head = fx_next(head, PRISM_CHORUS_RING);
        if (fill < PRISM_CHORUS_RING)
            s->chorus.fill++;
        phase += p->chorus_rate;
        s->chorus.phase = phase >= 1.0f ? phase - 1.0f : phase;
    }
    return fx_wet(&s->chorus.rate, x, p->chorus_mix, 0.5f);
}

static struct prism_stereo phaser_step(struct prism_fx *s, const struct prism_fx_config *p,
                                       struct prism_stereo x)
{
    if (!(s->phaser.tick++ & 15u)) {
        float phase = s->phaser.phase + p->phaser_rate;
        s->phaser.phase = phase >= 1.0f ? phase - 1.0f : phase;
        s->phaser.coef = 0.60f + p->phaser_depth * (0.5f - fm_fabsf(s->phaser.phase - 0.5f));
    }
    float z[2] = {x.l, x.r};
    for (unsigned ch = 0; ch < 2; ch++) {
        float v = z[ch] + p->phaser_feedback * s->phaser.feedback[ch];
        float a = s->phaser.coef - (float)ch * 0.055f;
        for (unsigned j = 0; j < p->stages; j++) {
            float state = s->phaser.stage[ch][j];
            float output = state - a * v;
            s->phaser.stage[ch][j] = fm_flush(v + a * output);
            v = output;
        }
        s->phaser.feedback[ch] = fm_flush(bounded(v, -6.0f, 6.0f));
        z[ch] = fx_lerp(z[ch], v, p->phaser_mix * 0.72f);
    }
    return (struct prism_stereo){z[0], z[1]};
}

static struct prism_stereo delay_step(struct prism_fx *s, const struct prism_fx_config *p,
                                      struct prism_stereo x)
{
    if (fx_decimate(&s->delay.rate, x, 4u)) {
        unsigned head = s->delay.head, fill = s->delay.fill;
        if (!fill)
            s->delay.length = p->delay_time;
        else
            s->delay.length += bounded((p->delay_time - s->delay.length) * 0.01f, -0.28f, 0.28f);
        float l = fx_tap(s->memory->delay[0], PRISM_DELAY_RING, head, fill, s->delay.length);
        float r = fx_tap(s->memory->delay[1], PRISM_DELAY_RING, head, fill, s->delay.length);
        s->delay.rate.wet = (struct prism_stereo){l, r};
        s->delay.feedback.l = fm_flush(fx_lerp(s->delay.feedback.l, l, p->delay_tone));
        s->delay.feedback.r = fm_flush(fx_lerp(s->delay.feedback.r, r, p->delay_tone));
        /* A centered signal starts on the left in full ping-pong mode. Stereo side information is retained. */
        float a = s->delay.rate.anti.l, b = s->delay.rate.anti.r;
        float ping = s->delay.feedback.r, pong = s->delay.feedback.l;
        s->memory->delay[0][head] = fx_store(fx_lerp(a, .72f * (a + b), p->delay_spread) +
                                             p->delay_feedback * fx_lerp(pong, ping, p->delay_spread));
        s->memory->delay[1][head] = fx_store(fx_lerp(b, .5f * (b - a), p->delay_spread) +
                                             p->delay_feedback * fx_lerp(ping, pong, p->delay_spread));
        s->delay.head = fx_next(head, PRISM_DELAY_RING);
        if (fill < PRISM_DELAY_RING)
            s->delay.fill++;
    }
    return fx_wet(&s->delay.rate, x, p->delay_mix, 0.25f);
}

static struct prism_stereo reverb_step(struct prism_fx *s, const struct prism_fx_config *p,
                                       struct prism_stereo x)
{
    unsigned scale = 1u;
    float damp = p->damp;
#ifdef PRISM_TRIAL
    if (prism_trial_flags & 16u) {
        scale = 2u;
        damp = p->reverb_half_damp;
    }
#endif
    unsigned reverb_size = PRISM_REVERB_RING * scale, pre_size = PRISM_PRE_RING * scale;
    if (fx_decimate(&s->reverb.rate, x, 4u / scale)) {
        static const float lines[] = {149.0f, 211.0f, 293.0f, 419.0f};
        unsigned h = s->reverb.head, pre = s->reverb.pre_head;
        float a = s->reverb.rate.anti.l, b = s->reverb.rate.anti.r;
        float mono = .5f * (a + b);
        float feed =
            p->pre < 1.0f ? mono : fx_tap(s->memory->pre, pre_size, pre, s->reverb.pre_fill, p->pre * (float)scale);
        s->memory->pre[pre] = fx_store(mono);
        s->reverb.pre_head = fx_next(pre, pre_size);
        if (s->reverb.pre_fill < pre_size)
            s->reverb.pre_fill++;
        float f[4], sum = 0.0f;
        for (unsigned i = 0; i < 4; i++) {
            float t = fx_tap(s->memory->reverb[i], reverb_size, h, s->reverb.fill,
                             lines[i] * (.45f + .75f * p->room) * (float)scale);
            f[i] = s->reverb.low[i] = fm_flush(fx_lerp(s->reverb.low[i], t, damp));
            sum += f[i];
        }
        /* Householder feedback is energy-preserving before damping and decay. */
        float decay = .48f + .46f * p->room;
        for (unsigned i = 0; i < 4; i++)
            s->memory->reverb[i][h] = fx_store((i & 1u ? -.42f : .42f) * feed + decay * (f[i] - .5f * sum));
        s->reverb.rate.wet = (struct prism_stereo){.58f * (f[0] - f[1] + f[2]), .58f * (f[0] + f[1] - f[3])};
        s->reverb.head = fx_next(h, reverb_size);
        if (s->reverb.fill < reverb_size)
            s->reverb.fill++;
    }
    return fx_wet(&s->reverb.rate, x, p->reverb_mix, 0.25f * (float)scale);
}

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
    if (changed & PRISM_FX_REVERB)
        s->reverb = clear.reverb;
    if (changed & PRISM_FX_COMP) {
        s->compressor = clear.compressor;
        s->compressor.gain = s->compressor.target = 1.0f;
    }
    s->active = p->mask;
}

static inline struct prism_stereo fx_chain(struct prism_fx *s, const struct prism_fx_config *p,
                                           struct prism_stereo x)
{
    if (p->mask & PRISM_FX_CHORUS)
        x = chorus_step(s, p, x);
    if (p->mask & PRISM_FX_PHASER)
        x = phaser_step(s, p, x);
    if (p->mask & PRISM_FX_DELAY)
        x = delay_step(s, p, x);
    if (p->mask & PRISM_FX_REVERB)
        x = reverb_step(s, p, x);
    if (p->mask & PRISM_FX_COMP)
        x = compressor_step(s, p, x);
    return x;
}
