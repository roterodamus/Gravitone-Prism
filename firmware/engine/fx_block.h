/* SPDX-License-Identifier: GPL-3.0-only */
#pragma once

#define FX_BLOCK_ENABLED (FX_FLAGS & FX_BLOCK)

static __attribute__((noinline)) void fx_reverb_flash(
    struct prism_fx *s, const struct prism_fx_config *p, float *left, float *right, unsigned n,
    const struct fx_position *taps)
{
    for (unsigned i = 0; i < n; i++) {
        struct prism_stereo y = reverb_step(s, p, (struct prism_stereo){left[i], right[i]}, taps, 0, FX_PREPARED);
        left[i] = y.l;
        right[i] = y.r;
    }
}

#define PHASER_BLOCK(name, placement) \
    static placement void name(struct prism_fx *s, const struct prism_fx_config *p, \
                                float *left, float *right, unsigned n, float mix) \
    { \
        for (unsigned i = 0; i < n; i++) { \
            struct prism_stereo y = phaser_step(s, p, (struct prism_stereo){left[i], right[i]}, 0, 0.0f, mix); \
            left[i] = y.l; \
            right[i] = y.r; \
        } \
    }

PHASER_BLOCK(fx_phaser_flash, __attribute__((noinline)))
#ifdef PRISM_FX_TRIAL
PHASER_BLOCK(fx_phaser_ram, PRISM_HOT)
#endif
#undef PHASER_BLOCK

#if defined(PRISM_FX2_TRIAL) || FX_FUSE_PHASER
static PRISM_HOT void fx_fused_phaser(struct prism_fx *fx, const struct prism_fx_config *p,
    int32_t *out, const float *a, const float *ar, const float *b, const float *br,
    unsigned n, struct output_ramp gain)
{
    float mix = p->phaser_mix * 0.72f;
    for (unsigned i = 0; i < n; i++) {
        struct prism_stereo y = phaser_step(fx, p, (struct prism_stereo){a[i] + b[i], ar[i] + br[i]},
                                           0, 0.0f, mix);
        gain.gain += gain.step;
        gain.left += gain.left_step;
        gain.right += gain.right_step;
        out[2u * i] = (int32_t)((limit_sample(y.l * gain.gain) * 8388607.0f) * gain.left);
        out[2u * i + 1u] = (int32_t)((limit_sample(y.r * gain.gain) * 8388607.0f) * gain.right);
    }
}
#endif

#if PRISM_ALT_REVERB
#if PRISM_PERF_REVERB
static inline __attribute__((always_inline)) void fx_reverb_frame(
    struct prism_fx *s, const struct prism_fx_config *p, const struct reverb_block_taps *taps,
    float *left, float *right, unsigned plate, unsigned phase)
{
    unsigned scale = plate ? 2u : 1u;
    struct prism_fx_resample *rate = &s->reverb.rate;
    struct prism_stereo input = {*left, *right};
    fx_antialias(rate, input, plate ? 0.68f : 0.40f);
    rate->phase = phase;
    if (!phase) {
        rate->previous = rate->wet;
        struct prism_reverb_network *network = &s->reverb.network;
        int16_t *arena = s->memory->reverb_arena;
        float feed = reverb_feed(network, arena, 0.5f * (rate->anti.l + rate->anti.r), p, scale, taps);
        rate->wet = plate ? reverb_plate(network, arena, p, feed, taps)
                          : reverb_hall(network, arena, p, feed, taps);
    }
    struct prism_stereo out = fx_wet(rate, input, p->reverb_mix, 0.25f * (float)scale);
    *left = out.l;
    *right = out.r;
}
#endif

static inline __attribute__((always_inline)) void fx_reverb_network_prepared(
    struct prism_fx *s, const struct prism_fx_config *p, float *left, float *right, unsigned n, unsigned plate,
    const struct reverb_block_taps *taps)
{
#if PRISM_PERF_REVERB
    unsigned div = plate ? 2u : 4u, i = 0;
    for (; i < n && s->reverb.rate.phase; i++) {
        unsigned phase = (s->reverb.rate.phase + 1u) & (div - 1u);
        fx_reverb_frame(s, p, taps, left + i, right + i, plate, phase);
    }
    for (; i + div <= n; i += div) {
        fx_reverb_frame(s, p, taps, left + i, right + i, plate, 1);
        if (!plate) {
            fx_reverb_frame(s, p, taps, left + i + 1, right + i + 1, plate, 2);
            fx_reverb_frame(s, p, taps, left + i + 2, right + i + 2, plate, 3);
        }
        fx_reverb_frame(s, p, taps, left + i + div - 1, right + i + div - 1, plate, 0);
    }
    for (; i < n; i++) {
        unsigned phase = (s->reverb.rate.phase + 1u) & (div - 1u);
        fx_reverb_frame(s, p, taps, left + i, right + i, plate, phase);
    }
#else
    unsigned scale = plate ? 2u : 1u;
    struct prism_reverb_network *network = &s->reverb.network;
    struct prism_fx_resample *rate = &s->reverb.rate;
    int16_t *arena = s->memory->reverb_arena;
    for (unsigned i = 0; i < n; i++) {
        struct prism_stereo input = {left[i], right[i]};
        if (fx_decimate(rate, input, 4u / scale)) {
            float feed = reverb_feed(network, arena, 0.5f * (rate->anti.l + rate->anti.r), p, scale, taps);
            rate->wet = plate ? reverb_plate(network, arena, p, feed, taps)
                              : reverb_hall(network, arena, p, feed, taps);
        }
        struct prism_stereo out = fx_wet(rate, input, p->reverb_mix, 0.25f * (float)scale);
        left[i] = out.l;
        right[i] = out.r;
    }
#endif
}

static inline __attribute__((always_inline)) void fx_reverb_network_block(
    struct prism_fx *s, const struct prism_fx_config *p, float *left, float *right, unsigned n, unsigned plate)
{
    struct reverb_block_taps taps;
    reverb_block_taps(&taps, &s->reverb.network, p, plate);
    fx_reverb_network_prepared(s, p, left, right, n, plate, &taps);
}

#endif

static void fx_process_block(struct prism_fx *s, const struct prism_fx_config *p,
                             float *left, float *right, unsigned n)
{
    const unsigned flags = FX_FLAGS | (p->options & PRISM_FX_BLOCK_LFO ? FX_LFO : 0u);
    if (p->mask & PRISM_FX_CHORUS) {
        struct fx_position held[3];
        if (flags & FX_LFO)
            for (unsigned j = 0; j < 3; j++) {
                float phase = s->chorus.phase + (float)j * (1.0f / 3.0f);
                if (phase >= 1.0f)
                    phase -= 1.0f;
                held[j] = fx_position(p->chorus_time + p->chorus_depth *
                                      (1.0f - 4.0f * fm_fabsf(phase - 0.5f)));
            }
        for (unsigned i = 0; i < n; i++) {
            struct prism_stereo y = chorus_step(s, p, (struct prism_stereo){left[i], right[i]},
                                               flags & FX_LFO ? held : 0, flags);
            left[i] = y.l;
            right[i] = y.r;
        }
    }
    if (p->mask & PRISM_FX_PHASER) {
        float mix = p->phaser_mix * 0.72f;
#ifdef PRISM_FX_TRIAL
        if ((flags & (FX_RAM | FX_LFO)) == FX_RAM) {
            PRISM_HOT_CALL(fx_phaser_ram)(s, p, left, right, n, mix);
        } else
#endif
        if (!(flags & FX_LFO)) {
            fx_phaser_flash(s, p, left, right, n, mix);
        } else {
            float phase = s->phaser.phase + p->phaser_rate;
            if (phase >= 1.0f)
                phase -= 1.0f;
            float coefficient = 0.60f + p->phaser_depth * (0.5f - fm_fabsf(phase - 0.5f));
            for (unsigned i = 0; i < n; i++) {
                struct prism_stereo y = phaser_step(s, p, (struct prism_stereo){left[i], right[i]}, 1, coefficient, mix);
                left[i] = y.l;
                right[i] = y.r;
            }
        }
    }
    int shared = (flags & FX_SHARED) &&
        (p->mask & (PRISM_FX_DELAY | PRISM_FX_REVERB)) == (PRISM_FX_DELAY | PRISM_FX_REVERB) &&
        !s->delay.rate.phase && !s->reverb.rate.phase && (n & 3u) == 0u;
    struct prism_stereo decimated[FX_BLOCK_FRAMES / 4u];
    if (p->mask & PRISM_FX_DELAY) {
        for (unsigned i = 0; i < n; i++) {
            struct prism_stereo y = delay_step(s, p, (struct prism_stereo){left[i], right[i]}, flags);
            if (shared && (i & 3u) == 3u)
                decimated[i >> 2] = s->delay.rate.anti;
            left[i] = y.l;
            right[i] = y.r;
        }
    }
#if PRISM_ALT_REVERB
    if ((p->mask & PRISM_FX_REVERB) && p->reverb_model == PRISM_REVERB_PLATE) {
        fx_reverb_network_block(s, p, left, right, n, 1);
    } else if ((p->mask & PRISM_FX_REVERB) && p->reverb_model == PRISM_REVERB_HALL) {
        fx_reverb_network_block(s, p, left, right, n, 0);
    } else if ((p->mask & PRISM_FX_REVERB) && p->reverb_model) {
        for (unsigned i = 0; i < n; i++) {
            struct prism_stereo y = reverb_alternate(s, p, (struct prism_stereo){left[i], right[i]});
            left[i] = y.l;
            right[i] = y.r;
        }
    } else
#endif
    if (!PRISM_ALT_REVERB && (p->mask & PRISM_FX_REVERB) &&
        p->reverb_model && p->reverb_model <= PRISM_REVERB_SPACE) {
        for (unsigned i = 0; i < n; i++) {
            struct prism_stereo y = space_step(s, p, (struct prism_stereo){left[i], right[i]});
            left[i] = y.l;
            right[i] = y.r;
        }
    } else if (p->mask & PRISM_FX_REVERB) {
        struct fx_position taps[5];
        const float size = .45f + .75f * p->room;
        taps[0] = fx_position(149.0f * size);
        taps[1] = fx_position(211.0f * size);
        taps[2] = fx_position(293.0f * size);
        taps[3] = fx_position(419.0f * size);
        taps[4] = fx_position(p->pre);
        if (!(flags & (FX_STORE | FX_FIXED | FX_FIR | FX_SHARED))) {
            fx_reverb_flash(s, p, left, right, n, taps);
        } else {
            for (unsigned i = 0; i < n; i++) {
                struct prism_stereo y = reverb_step(s, p, (struct prism_stereo){left[i], right[i]},
                    taps, shared ? &decimated[i >> 2] : 0, flags | FX_PREPARED);
                left[i] = y.l;
                right[i] = y.r;
            }
        }
    }
    if ((p->mask & PRISM_FX_COMP) && !(p->options & PRISM_FX_MERGE_COMP)) {
        for (unsigned i = 0; i < n; i++) {
            struct prism_stereo y = compressor_step(s, p, (struct prism_stereo){left[i], right[i]});
            left[i] = y.l;
            right[i] = y.r;
        }
    }
}

static inline struct output_ramp fx_emit_samples(struct prism_fx *s, const struct prism_fx_config *fx,
                                                  int32_t *out, const float *left, const float *right,
                                                  unsigned n, struct output_ramp gain)
{
    int merge = fx && (fx->options & PRISM_FX_MERGE_COMP) && (fx->mask & PRISM_FX_COMP);
    for (unsigned i = 0; i < n; i++) {
        gain.gain += gain.step;
        gain.left += gain.left_step;
        gain.right += gain.right_step;
        struct prism_stereo y = {left[i], right[i]};
        if (merge)
            y = compressor_step(s, fx, y);
        out[2u * i] = (int32_t)((limit_sample(y.l * gain.gain) * 8388607.0f) * gain.left);
        out[2u * i + 1u] = (int32_t)((limit_sample(y.r * gain.gain) * 8388607.0f) * gain.right);
    }
    return gain;
}

static void fx_emit_block(struct prism_fx *s, const struct prism_fx_config *fx, int32_t *out,
                          float *left, float *right, unsigned n, struct output_ramp gain)
{
    if (fx)
        fx_process_block(s, fx, left, right, n);
    fx_emit_samples(s, fx, out, left, right, n, gain);
}
