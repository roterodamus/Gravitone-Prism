/* SPDX-License-Identifier: GPL-3.0-only */
#pragma once

static int (*output_worker_run)(void (*job)(uint32_t), uint32_t);
static int (*output_worker_wait)(void);

void prism_output_worker_set(int (*run)(void (*job)(uint32_t), uint32_t), int (*wait)(void))
{
    output_worker_run = wait ? run : 0;
    output_worker_wait = wait;
}

struct moog_point { float g, pole, feedback_gain; };

static struct {
    struct prism_filter base;
    struct moog_point coefficients[16];
    struct prism_filter_state right_start, right_end;
    struct prism_dist_state dist_start, dist_end;
    const struct prism_render_params *params;
    const float *a, *b;
    float dc_start, dc_end, right[256];
    unsigned distortion;
} output_work;

static inline void output_coefficients(struct prism_filter *f, unsigned frame)
{
    const struct moog_point *p = &output_work.coefficients[frame >> 4];
    f->g[0] = p->g;
    f->pole = p->pole;
    f->feedback_gain = p->feedback_gain;
}

static void output_right(uint32_t frames)
{
    struct prism_filter_state state = output_work.right_start;
    struct prism_dist_state dist = output_work.dist_start;
    float dc = output_work.dc_start;
    struct prism_filter filter = output_work.base;
    for (unsigned i = 0; i < frames; i++) {
        float x = output_work.a[i] + output_work.b[i];
        if (output_work.distortion)
            x = distortion_sample(&dist, output_work.params, x);
        if (!(i & 15u))
            output_coefficients(&filter, i);
        x = ladder_step(x, state.z, &filter);
        dc = fm_flush(dc + 0.001f * (x - dc));
        output_work.right[i] = x - dc;
    }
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
                (struct moog_point){filter.g[0], filter.pole, filter.feedback_gain};
        }
    }
    int launched = output_worker_run(output_right, n);
    float left[256];
    for (unsigned i = 0; i < n; i++) {
        float x = a[i] + b[i];
        if (distortion)
            x = distortion_sample(&s->distortion[0], p, x);
        if (!(i & 15u))
            output_coefficients(&filter, i);
        x = ladder_step(x, s->global_filter[0].z, &filter);
        s->global_dc[0] = fm_flush(s->global_dc[0] + 0.001f * (x - s->global_dc[0]));
        left[i] = x - s->global_dc[0];
    }
    /* The worker writes its copy of right-channel state. Retry from the original if it fails. */
    if (!launched || output_worker_wait() != 0)
        output_right(n);
    s->global_filter[1] = output_work.right_end;
    s->distortion[1] = output_work.dist_end;
    s->global_dc[1] = output_work.dc_end;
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
