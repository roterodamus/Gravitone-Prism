/* SPDX-License-Identifier: GPL-3.0-only */
#pragma once

static int (*output_worker_run)(void (*job)(uint32_t), uint32_t);
static int (*output_worker_wait)(void);

void prism_output_worker_set(int (*run)(void (*job)(uint32_t), uint32_t), int (*wait)(void))
{
    output_worker_run = wait ? run : 0;
    output_worker_wait = wait;
}

struct output_point { float g, pole, feedback_gain; };

static struct {
    struct prism_filter base;
    struct output_point coefficients[16];
    struct prism_filter_state right_start, right_end;
    struct prism_dist_state dist_start, dist_end;
    const struct prism_render_params *params;
    const float *a, *b;
    float dc_start, dc_end, right[256];
    unsigned distortion;
#if PRISM_PERF_PHASER_SPLIT
    const struct prism_fx_config *phaser;
    float phaser_coef[17], phaser_start[8], phaser_end[8];
    float phaser_feedback_start, phaser_feedback_end;
    unsigned phaser_offset;
#endif
} output_work;

static inline void output_coefficients(struct prism_filter *f, unsigned frame)
{
    const struct output_point *p = &output_work.coefficients[frame >> 4];
    f->g[0] = p->g;
    f->pole = p->pole;
    f->feedback_gain = p->feedback_gain;
}

static inline float output_filter_sample(struct prism_filter_state *state,
                                         const struct prism_filter *filter, float x)
{
    if ((PRISM_M89_ENABLED(M89_OUTPUT) | (FX_FLAGS & FX_F3_SPLIT)) && filter->model != PRISM_MOOG)
        return block_filter(state, filter, x);
    return ladder_step(x, state->z, filter);
}

#if PRISM_PERF_PHASER_SPLIT
static void output_phaser_channel(float *samples, unsigned n, unsigned channel,
                                  float stage[8], float *feedback)
{
    const struct prism_fx_config *p = output_work.phaser;
    float mix = p->phaser_mix * 0.72f;
    float stereo_offset = (float)channel * 0.055f;
    for (unsigned i = 0; i < n; i++) {
        float coeff = output_work.phaser_coef[(i + output_work.phaser_offset) >> 4];
        samples[i] = phaser_channel(samples[i], coeff - stereo_offset, mix, p, stage, feedback);
    }
}
#endif

static void output_right(uint32_t frames)
{
    struct prism_filter_state state = output_work.right_start;
    struct prism_dist_state dist = output_work.dist_start;
    float dc = output_work.dc_start;
    struct prism_filter filter = output_work.base;
    int pre_distort = (FX_FLAGS & FX_FRONT) && output_work.distortion;
    if (pre_distort)
        for (unsigned i = 0; i < frames; i++)
            output_work.right[i] = distortion_sample(&dist, output_work.params, output_work.a[i] + output_work.b[i]);
    for (unsigned i = 0; i < frames; i++) {
        float x = pre_distort ? output_work.right[i] : output_work.a[i] + output_work.b[i];
        if (output_work.distortion && !pre_distort)
            x = distortion_sample(&dist, output_work.params, x);
        if (!(i & 15u))
            output_coefficients(&filter, i);
        x = output_filter_sample(&state, &filter, x);
        dc = fm_flush(dc + 0.001f * (x - dc));
        output_work.right[i] = x - dc;
    }
#if PRISM_PERF_PHASER_SPLIT
    if (output_work.phaser) {
        float feedback = output_work.phaser_feedback_start;
        __builtin_memcpy(output_work.phaser_end, output_work.phaser_start, sizeof output_work.phaser_end);
        output_phaser_channel(output_work.right, frames, 1, output_work.phaser_end, &feedback);
        output_work.phaser_feedback_end = feedback;
    }
#endif
    output_work.right_end = state;
    output_work.dist_end = dist;
    output_work.dc_end = dc;
}

static void output_split(struct prism_synth *s, const struct prism_render_params *p,
    const struct prism_fx_config *fx, int32_t *out, const float *a, const float *ar,
    const float *b, const float *br, const float *ma, const float *mb, struct output_ramp gain,
    struct prism_filter filter, int dynamic, int note, unsigned distortion, unsigned effects, unsigned n)
{
    output_work.params = p;
    output_work.base = filter;
    output_work.distortion = distortion;
    output_work.a = ar;
    output_work.b = br;
    output_work.right_start = s->global_filter[1];
    output_work.dist_start = s->distortion[1];
    output_work.dc_start = s->global_dc[1];
    for (unsigned i = 0; i < n; i++) {
        float env = p->env5_adsr.extended
            ? prism_contour_advance(&s->env5, &p->env5_adsr, 1, note, s->env5_velocity)
            : contour_step(&s->env5, &p->env5_adsr);
        if (!(i & 15u)) {
            if (dynamic) {
                float mod = ma && mb ? ma[i] + mb[i] : 0.0f;
                filter_update(&filter, &s->global_filter[0], &p->filter[2], (float)note,
                              env, mod, p->drift * s->filter_drift);
            }
            output_work.coefficients[i >> 4] =
                (struct output_point){filter.g[0], filter.pole, filter.feedback_gain};
        }
    }
#if PRISM_PERF_PHASER_SPLIT
    struct prism_fx_config downstream;
    output_work.phaser = 0;
    if (FX_BLOCK_ENABLED && effects && (fx->mask & PRISM_FX_PHASER) &&
        !(fx->mask & PRISM_FX_CHORUS) && !(fx->options & PRISM_FX_BLOCK_LFO)) {
        output_work.phaser = fx;
        output_work.phaser_coef[0] = s->fx.phaser.coef;
        unsigned tick = s->fx.phaser.tick;
        unsigned first = (0u - tick) & 15u;
        output_work.phaser_offset = 16u - first;
        for (unsigned i = first, at = 1u; i < n; i += 16u, at++) {
            s->fx.phaser.tick = tick + i;
            output_work.phaser_coef[at] = phaser_coefficient(&s->fx, fx);
        }
        s->fx.phaser.tick = tick + n;
        __builtin_memcpy(output_work.phaser_start, s->fx.phaser.stage[1], sizeof output_work.phaser_start);
        output_work.phaser_feedback_start = s->fx.phaser.feedback[1];
    }
#endif
    int launched = output_worker_run(output_right, n);
    float left[256];
    int pre_distort = (FX_FLAGS & FX_FRONT) && distortion;
    if (pre_distort)
        for (unsigned i = 0; i < n; i++)
            left[i] = distortion_sample(&s->distortion[0], p, a[i] + b[i]);
    for (unsigned i = 0; i < n; i++) {
        float x = pre_distort ? left[i] : a[i] + b[i];
        if (distortion && !pre_distort)
            x = distortion_sample(&s->distortion[0], p, x);
        if (!(i & 15u))
            output_coefficients(&filter, i);
        x = output_filter_sample(&s->global_filter[0], &filter, x);
        s->global_dc[0] = fm_flush(s->global_dc[0] + 0.001f * (x - s->global_dc[0]));
        left[i] = x - s->global_dc[0];
    }
#if PRISM_PERF_PHASER_SPLIT
    if (output_work.phaser)
        output_phaser_channel(left, n, 0, s->fx.phaser.stage[0], &s->fx.phaser.feedback[0]);
#endif
    /* The worker writes its copy of right-channel state. Retry from the original if it fails. */
    if (!launched || output_worker_wait() != 0)
        output_right(n);
    s->global_filter[1] = output_work.right_end;
    s->distortion[1] = output_work.dist_end;
    s->global_dc[1] = output_work.dc_end;
#if PRISM_PERF_PHASER_SPLIT
    if (output_work.phaser) {
        __builtin_memcpy(s->fx.phaser.stage[1], output_work.phaser_end, sizeof output_work.phaser_end);
        s->fx.phaser.feedback[1] = output_work.phaser_feedback_end;
        downstream = *fx;
        downstream.mask &= ~PRISM_FX_PHASER;
        fx = &downstream;
    }
#endif
    if (FX_BLOCK_ENABLED && effects) {
        fx_emit_block(&s->fx, fx, out, left, output_work.right, n, gain);
        return;
    }
    for (unsigned i = 0; i < n; i++) {
        gain.gain += gain.step;
        gain.left += gain.left_step;
        gain.right += gain.right_step;
        float l = left[i], r = output_work.right[i];
        if (effects) {
            struct prism_stereo wet = fx_chain(&s->fx, fx, (struct prism_stereo){l, r});
            l = wet.l;
            r = wet.r;
        }
        out[2u*i] = (int32_t)((limit_sample(l * gain.gain) * 8388607.0f) * gain.left);
        out[2u*i+1u] = (int32_t)((limit_sample(r * gain.gain) * 8388607.0f) * gain.right);
    }
}
