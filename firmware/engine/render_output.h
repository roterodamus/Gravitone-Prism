/* SPDX-License-Identifier: GPL-3.0-only */
static inline __attribute__((always_inline)) float limit_sample(float x)
{
    if (!(x >= -16.0f && x <= 16.0f))
        return x < -16.0f ? -1.0f : x > 16.0f ? 1.0f : 0.0f;
    float magnitude = fm_fabsf(x);
    if (magnitude <= 0.75f)
        return x;
    float excess = magnitude - 0.75f;
    float y = 0.75f + excess / (1.0f + 4.0f * excess);
    return x < 0.0f ? -y : y;
}

static PRISM_HOT void output_dry(int32_t *stereo, const float *a, const float *ar,
                                 const float *b, const float *br, unsigned frames,
                                 struct output_ramp ramp)
{
    int mono = a == ar && b == br;
    for (unsigned i = 0; i < frames; i++) {
        ramp.gain += ramp.step;
        ramp.left += ramp.left_step;
        ramp.right += ramp.right_step;
        float l = limit_sample((a[i] + b[i]) * ramp.gain);
        float r = mono ? l : limit_sample((ar[i] + br[i]) * ramp.gain);
        stereo[2 * i] = (int32_t)((l * 8388607.0f) * ramp.left);
        stereo[2 * i + 1] = (int32_t)((r * 8388607.0f) * ramp.right);
    }
}

#include "bench_float.h"
#include "fx_impl.h"
#include "fx_block.h"
#include "output_split.h"

static inline struct prism_stereo output_f3(
    struct prism_synth *synth, const struct prism_render_params *p, struct prism_filter *filter,
    const struct filter_ramp *ramp, int dynamic, int sliding, int note,
    const float *mod_a, const float *mod_b, unsigned i, struct prism_stereo x)
{
    float env = p->env5_adsr.extended
        ? prism_contour_advance(&synth->env5, &p->env5_adsr, 1, note, synth->env5_velocity)
        : contour_step(&synth->env5, &p->env5_adsr);
    if (dynamic && !(i & 15u)) {
        float mod = mod_a && mod_b ? mod_a[i] + mod_b[i] : 0.0f;
        filter_update(filter, &synth->global_filter[0], &p->filter[2], (float)note, env, mod,
                      p->drift * synth->filter_drift);
    }
    if (sliding)
        filter_ramp_step(filter, ramp);
    x.l = filter_sample(&synth->global_filter[0], filter, x.l);
    x.r = filter_sample(&synth->global_filter[1], filter, x.r);
    synth->global_dc[0] = fm_flush(synth->global_dc[0] + 0.001f * (x.l - synth->global_dc[0]));
    synth->global_dc[1] = fm_flush(synth->global_dc[1] + 0.001f * (x.r - synth->global_dc[1]));
    return (struct prism_stereo){x.l - synth->global_dc[0], x.r - synth->global_dc[1]};
}

static inline struct output_ramp output_gain_ramp(struct prism_synth *synth, unsigned frames,
                                                  unsigned master, float level, int pan)
{
    float gain = (float)master * (0.84f / 4096.0f) * level * 0.01f;
    float left = pan > 0 ? (float)(100 - pan) * 0.01f : 1.0f;
    float right = pan < 0 ? (float)(100 + pan) * 0.01f : 1.0f;
    float step = frames ? 1.0f / (float)frames : 0.0f;
    float start_l = synth->output_gain != 0.0f ? synth->output_pan_l : left;
    float start_r = synth->output_gain != 0.0f ? synth->output_pan_r : right;
    struct output_ramp ramp = {synth->output_gain, start_l, start_r,
        (gain - synth->output_gain) * step, (left - start_l) * step, (right - start_r) * step};
    synth->output_gain = gain;
    synth->output_pan_l = left;
    synth->output_pan_r = right;
    return ramp;
}

static inline void output_reset_distortion(struct prism_synth *s, unsigned model)
{
    if (s->dist_tag != model) {
        s->distortion[0] = s->distortion[1] = (struct prism_dist_state){0};
        s->dist_tag = model;
    }
}

static inline void output_disable_f3(struct prism_synth *s)
{
    if (s->global_tag) {
        for (unsigned k = 0; k < 2; k++) {
            s->global_filter[k].model_tag = 0;
            s->global_dc[k] = 0.0f;
        }
        s->global_tag = 0;
    }
}

static void output_filter_begin(struct prism_synth *synth, const struct prism_render_params *p,
                                unsigned frames, int filter_on, struct prism_filter *filter,
                                struct filter_ramp *cutoff_ramp, int *dynamic, int *sliding, int *note)
{
    *dynamic = *sliding = 0;
    *note = synth->env5_note;
    if (filter_on) {
        *filter = p->filter[2];
        *dynamic = filter->key != 0.0f || filter->env_amt != 0.0f || filter->fm_src || filter->drift != 0.0f;
        if (filter->drift != 0.0f)
            synth->filter_drift += p->drift_rate * (random_bipolar(&synth->filter_random) - synth->filter_drift);
        if (filter->key != 0.0f && synth->held_count) {
            unsigned key = 0;
            for (unsigned i = 1; i < synth->held_count; i++) {
                if (p->env5_key ? synth->held[i].note > synth->held[key].note
                    : synth->press_age - synth->held[i].age < synth->press_age - synth->held[key].age)
                    key = i;
            }
            *note = synth->env5_note = synth->held[key].note;
        }
        for (unsigned k = 0; k < 2; k++)
            filter_reset(&synth->global_filter[k], filter);
        if (!*dynamic)
            *sliding = filter_ramp_start(filter, &synth->global_filter[0], cutoff_ramp, frames);
        synth->global_tag = 1;
    } else {
        output_disable_f3(synth);
    }
}

#if PRISM_ALT_REVERB
#include "fx_overlap.h"
#endif

static void output_chain(struct prism_synth *synth, const struct prism_render_params *p,
                        const struct prism_fx_config *fx, int32_t *stereo,
                     const float *a, const float *ar, const float *b, const float *br,
                     const float *mod_a, const float *mod_b, unsigned frames, unsigned master, float level, int pan, int allow_worker, struct prism_post_job *post)
{
    int filter_on = p && p->filter[2].model >= 0;
    unsigned fx_model = p ? (unsigned)p->dist_type : 0u;
    unsigned effects = fx && synth->fx.memory ? fx->mask : 0;
    struct prism_fx_config changed_fx;
    if (fx) {
        unsigned options = fx->options;
#ifdef PRISM_FX2_TRIAL
        if (FX2_MODE == FX2_LITE || FX2_MODE == FX2_BOTH)
            options |= PRISM_FX_LITE;
        if (FX2_MODE == FX2_MERGE || FX2_MODE == FX2_BOTH)
            options |= PRISM_FX_MERGE_COMP;
#endif
        if (options != fx->options || ((options & PRISM_FX_LITE) && fx->stages > 4u)) {
            changed_fx = *fx;
            changed_fx.options = options;
            if ((options & PRISM_FX_LITE) && changed_fx.stages > 4u)
                changed_fx.stages = 4u;
            fx = &changed_fx;
        }
    }
    if (fx && (effects || synth->fx.active))
        fx_begin(&synth->fx, fx);
    struct output_ramp ramp = output_gain_ramp(synth, frames, master, level, pan);
    struct prism_filter filter = {0};
    struct filter_ramp cutoff_ramp;
    int dynamic, sliding, note;
    output_reset_distortion(synth, fx_model);
    output_filter_begin(synth, p, frames, filter_on, &filter, &cutoff_ramp, &dynamic, &sliding, &note);

#if defined(PRISM_FX2_TRIAL) || FX_FUSE_PHASER
    if (!post && FX_FUSE_PHASER && !filter_on && !fx_model && effects == PRISM_FX_PHASER &&
        !(fx->options & PRISM_FX_BLOCK_LFO)) {
        PRISM_HOT_CALL(fx_fused_phaser)(&synth->fx, fx, stereo, a, ar, b, br, frames, ramp);
        return;
    }
#endif
#ifdef PRISM_FX2_TRIAL
    if (!filter_on && !fx_model && !effects && frames <= FX_BLOCK_FRAMES &&
        FX2_MODE >= FX2_ID_SERIAL && FX2_MODE <= FX2_ID_REPLAY) {
        if (FX2_MODE != FX2_ID_SERIAL) {
            float *l = synth->effect_bus[0], *r = synth->effect_bus[1];
            for (unsigned i = 0; i < frames; i++) {
                l[i] = a[i] + b[i];
                r[i] = ar[i] + br[i];
            }
            if (FX2_MODE == FX2_ID_REPLAY) {
                /* Measure a full plain stereo identity traversal between gather and emit. */
                for (unsigned i = 0; i < frames; i++) {
                    volatile float *left = &l[i], *right = &r[i];
                    *left = *left;
                    *right = *right;
                }
            }
            fx_emit_block(&synth->fx, FX2_MODE >= FX2_ID_DISPATCH ? fx : 0, stereo, l, r, frames, ramp);
            return;
        }
        /* Deliberately use the serial path for an identity effect. */
    } else
#endif
    if (!filter_on && !fx_model && !effects) {
        PRISM_HOT_CALL(output_dry)(stereo, a, ar, b, br, frames, ramp);
        return;
    }
    int split_resonant = PRISM_M89_ENABLED(M89_OUTPUT) || ((FX_FLAGS & FX_F3_SPLIT) && fx_model && effects);
    int split_model = filter.model == PRISM_MOOG ||
        (split_resonant && (filter.model == PRISM_BIQUAD || filter.model == PRISM_SALLEN_KEY));
    if (allow_worker && output_worker_run && filter_on && split_model && !sliding && frames == 256u) {
        output_split(synth, p, fx, stereo, a, ar, b, br, mod_a, mod_b, ramp,
                     filter, dynamic, note, fx_model, effects, frames);
        return;
    }
    if ((FX_FLAGS & FX_FRONT) && frames <= FX_BLOCK_FRAMES && (fx_model || filter_on)) {
        float *l = synth->effect_bus[0], *r = synth->effect_bus[1];
        for (unsigned i = 0; i < frames; i++) {
            l[i] = a[i] + b[i];
            r[i] = ar[i] + br[i];
        }
        if (fx_model)
            for (unsigned i = 0; i < frames; i++) {
                l[i] = distortion_sample(&synth->distortion[0], p, l[i]);
                r[i] = distortion_sample(&synth->distortion[1], p, r[i]);
            }
        if (filter_on)
            for (unsigned i = 0; i < frames; i++) {
                struct prism_stereo y = output_f3(synth, p, &filter, &cutoff_ramp, dynamic, sliding,
                                                  note, mod_a, mod_b, i, (struct prism_stereo){l[i], r[i]});
                l[i] = y.l;
                r[i] = y.r;
            }
        fx_emit_block(&synth->fx, effects ? fx : 0, stereo, l, r, frames, ramp);
        return;
    }
    int block_effects = FX_BLOCK_ENABLED && effects && frames <= FX_BLOCK_FRAMES;
    for (unsigned i = 0; i < frames; i++) {
        float l = a[i] + b[i], r = ar[i] + br[i];
        if (fx_model) {
            l = distortion_sample(&synth->distortion[0], p, l);
            r = distortion_sample(&synth->distortion[1], p, r);
        }
        if (filter_on) {
            struct prism_stereo y = output_f3(synth, p, &filter, &cutoff_ramp, dynamic, sliding,
                                              note, mod_a, mod_b, i, (struct prism_stereo){l, r});
            l = y.l;
            r = y.r;
        }
        if (block_effects) {
            synth->effect_bus[0][i] = l;
            synth->effect_bus[1][i] = r;
            continue;
        }
        if (effects) {
            struct prism_stereo wet = fx_chain(&synth->fx, fx, (struct prism_stereo){l, r});
            l = wet.l;
            r = wet.r;
        }
        ramp.gain += ramp.step;
        ramp.left += ramp.left_step;
        ramp.right += ramp.right_step;
        float sample = limit_sample(l * ramp.gain) * 8388607.0f;
        stereo[2 * i] = (int32_t)(sample * ramp.left);
        float sample_r = limit_sample(r * ramp.gain) * 8388607.0f;
        stereo[2 * i + 1] = (int32_t)(sample_r * ramp.right);
    }
    if (post) {
        post->synth = synth;
        post->ramp = ramp;
        post->fx = *fx;
        post->out = stereo;
    } else if (block_effects)
        fx_emit_block(&synth->fx, fx, stereo, synth->effect_bus[0], synth->effect_bus[1], frames, ramp);
}

/* Only the post-filter bus and effects state cross the core boundary.
   Voice buffers and ENV5 are free for MIDI and the next render immediately. */
void prism_post_prepare(struct prism_post_job *job, struct prism_synth *synth,
                        const struct prism_render_params *p, const struct prism_fx_config *fx, int32_t *out,
                        const float *a, const float *ar, const float *b, const float *br,
                        const float *ma, const float *mb, unsigned frames, unsigned master, float level, int pan)
{
    output_chain(synth, p, fx, out, a, ar, b, br, ma, mb, frames, master, level, pan, 0, job);
}

void prism_post_render(struct prism_post_job *job, unsigned frames)
{
    struct prism_synth *s = job->synth;
    fx_emit_block(&s->fx, &job->fx, job->out, s->effect_bus[0], s->effect_bus[1], frames, job->ramp);
}

void prism_output_chain(struct prism_synth *synth, const struct prism_render_params *p,
                        const struct prism_fx_config *fx, int32_t *stereo,
                        const float *a, const float *ar, const float *b, const float *br,
                        const float *mod_a, const float *mod_b, unsigned frames, unsigned master, float level, int pan)
{
    output_chain(synth, p, fx, stereo, a, ar, b, br, mod_a, mod_b, frames, master, level, pan, 1, 0);
}

void prism_output_chain_serial(struct prism_synth *synth, const struct prism_render_params *p,
                               const struct prism_fx_config *fx, int32_t *stereo,
                               const float *a, const float *ar, const float *b, const float *br,
                               const float *mod_a, const float *mod_b, unsigned frames, unsigned master, float level, int pan)
{
    output_chain(synth, p, fx, stereo, a, ar, b, br, mod_a, mod_b, frames, master, level, pan, 0, 0);
}

void prism_output_fx(struct prism_synth *synth, const struct prism_render_params *p, int32_t *stereo,
                     const float *a, const float *ar, const float *b, const float *br,
                     const float *mod_a, const float *mod_b, unsigned frames, unsigned master, float level, int pan)
{
    prism_output_chain(synth, p, 0, stereo, a, ar, b, br, mod_a, mod_b, frames, master, level, pan);
}

void prism_output_bus(struct prism_synth *synth, int32_t *stereo, const float *a, const float *ar,
                      const float *b, const float *br, unsigned frames, unsigned master, float level, int pan)
{
    prism_output_fx(synth, 0, stereo, a, ar, b, br, 0, 0, frames, master, level, pan);
}

void prism_output(struct prism_synth *synth, int32_t *stereo, const float *a, const float *b,
                  unsigned frames, unsigned master, float level, int pan)
{
    prism_output_bus(synth, stereo, a, a, b, b, frames, master, level, pan);
}

#ifdef PRISM_BENCH
#ifdef PRISM_PRIMITIVES_ONLY
#include "../src/bench/primitives.h"
#else
#include "../src/bench/kernels.h"
#endif
#endif
