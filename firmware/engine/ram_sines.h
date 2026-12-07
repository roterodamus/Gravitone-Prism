/* SPDX-License-Identifier: GPL-3.0-only */
#pragma once

static inline __attribute__((always_inline)) float ram_bound(float x, float lo, float hi)
{
    return x < lo ? lo : x > hi ? hi : x;
}

struct sine_kernel {
    uint32_t phase[3], step[3];
    float last[3], filter_out;
    int depth[3][3], limit[3];
};

static inline void sine_kernel_prepare_cell(struct sine_kernel *kernel, const struct prism_voice *v,
                                            const struct prism_render_params *p, const struct model_frame *f,
                                            unsigned k)
{
    kernel->phase[k] = (uint32_t)(v->osc[k].phase * 4294967296.0f);
    kernel->step[k] = phase_word(f->dt);
    kernel->last[k] = v->previous[k + 1u];
    kernel->limit[k] = (int)(f->pm_scale * 268427264.0f);
    for (unsigned i = 0; i < p->mod_osc[k]; i++)
        kernel->depth[k][p->send[k][i].source - 1u] = (int)(p->send[k][i].phase * f->pm_scale * 16384.0f);
}

static inline void sine_kernel_commit(struct prism_voice *v, const struct sine_kernel *kernel, unsigned phases)
{
    for (unsigned k = 0; k < phases; k++)
        v->osc[k].phase = (float)(kernel->phase[k] >> 8) * (1.0f / 16777216.0f);
    for (unsigned k = 0; k < PRISM_OSCS; k++)
        v->previous[k + 1u] = kernel->last[k];
}

static inline __attribute__((always_inline)) void ram_mix(struct prism_voice *v,
    const struct prism_render_params *p, float sample, float *left, float *right, unsigned i, int steady)
{
    if (!steady)
        basic_amp_step(v, p);
    v->last = sample * (v->env * v->velocity * v->group_gain);
    float mixed = v->last;
    if (v->tail != 0.0f) {
        mixed += v->tail;
        v->last = mixed;
        v->tail *= 0.99f;
        if (fm_fabsf(v->tail) < 1.0e-5f)
            v->tail = 0.0f;
    }
    left[i] += right ? mixed * v->pan_l : mixed;
    if (right)
        right[i] += mixed * v->pan_r;
}

static inline __attribute__((always_inline)) int ram_q15(float x)
{
    float value = ram_bound(x, -1.0f, 1.0f) * 32767.0f;
    return (int)(value + (value < 0.0f ? -0.5f : 0.5f));
}

static inline __attribute__((always_inline)) int ram_pm_offset(int phase, int limit)
{
    return phase < -limit ? -limit : phase > limit ? limit : phase;
}

#if PRISM_PERF_PM_REGS
static inline __attribute__((always_inline)) unsigned render_pm_sines(struct prism_voice *restrict v,
    const struct prism_render_params *restrict p, struct sine_kernel *restrict s, float *left, float *right,
#else
static inline __attribute__((always_inline)) unsigned render_pm_sines(struct prism_voice *v,
    const struct prism_render_params *p, struct sine_kernel *s, float *left, float *right,
#endif
    unsigned frames, int dense, int local)
{
    int x = ram_q15(s->last[0]), y = ram_q15(s->last[1]), z = ram_q15(s->last[2]);
    int steady = v->stage == PRISM_SUSTAIN && v->env == p->sustain;
    float tail = local ? v->tail : 0.0f;
    float last = local ? v->last : 0.0f;
    const float velocity = local ? v->velocity : 0.0f, gain = local ? v->group_gain : 0.0f;
    const float pan_l = local ? v->pan_l : 0.0f, pan_r = local ? v->pan_r : 0.0f;
    float amplitude = local && steady ? v->env * velocity * gain : 0.0f;
#if PRISM_PERF_PM_REGS
    /* Phase words and the final F1 tap are only observed at the block boundary.
       Keep the two-oscillator kernel on its original storage layout. */
    const int local_phase = dense;
    uint32_t phases[3];
    uint32_t *phase = s->phase;
    if (local_phase) {
        for (unsigned k = 0; k < 3; k++)
            phases[k] = phase[k];
        phase = phases;
    }
    float filter_out = s->filter_out;
#define PM_PHASE phase
#else
#define PM_PHASE s->phase
#endif
    unsigned i = 0;
    for (; i < frames && v->stage != PRISM_IDLE; i++) {
        int pm0 = ram_pm_offset(y * s->depth[0][1] + (dense ? z * s->depth[0][2] : 0), s->limit[0]);
        int pm1 = dense ? ram_pm_offset(x * s->depth[1][0] + z * s->depth[1][2], s->limit[1]) : 0;
        int pm2 = dense ? ram_pm_offset(x * s->depth[2][0] + y * s->depth[2][1], s->limit[2]) : 0;
        x = sine_q15(PM_PHASE[0] + ((uint32_t)pm0 << 3));
        y = sine_q15(PM_PHASE[1] + ((uint32_t)pm1 << 3));
        z = dense ? sine_q15(PM_PHASE[2] + ((uint32_t)pm2 << 3)) : 0;
        PM_PHASE[0] += s->step[0];
        PM_PHASE[1] += s->step[1];
        if (dense)
            PM_PHASE[2] += s->step[2];
        float sample = ((float)x * p->levels[0] + (float)y * p->levels[1] + (float)z * p->levels[2])
            * (1.0f / 32767.0f);
        sample = ladder_step(sample, v->filters[0].z, &p->filter[0]);
#if PRISM_PERF_PM_REGS
        if (local_phase)
            filter_out = sample;
        else
#endif
            s->filter_out = sample;
        if (local) {
            if (!steady) {
                basic_amp_step(v, p);
                amplitude = v->env * velocity * gain;
            }
            last = sample * amplitude;
            if (tail != 0.0f) {
                last += tail;
                tail *= 0.99f;
                if (fm_fabsf(tail) < 1.0e-5f)
                    tail = 0.0f;
            }
            left[i] += right ? last * pan_l : last;
            if (right)
                right[i] += last * pan_r;
        } else {
            ram_mix(v, p, sample, left, right, i, steady);
        }
    }
#undef PM_PHASE
#if PRISM_PERF_PM_REGS
    if (local_phase) {
        for (unsigned k = 0; k < 3; k++)
            s->phase[k] = phases[k];
        s->filter_out = filter_out;
    }
#endif
    if (local) {
        v->tail = tail;
        v->last = last;
    }
    s->last[0] = (float)x * (1.0f / 32767.0f);
    s->last[1] = (float)y * (1.0f / 32767.0f);
    s->last[2] = (float)z * (1.0f / 32767.0f);
    v->previous[PRISM_SRC_F1] = s->filter_out;
    return i;
}

#if PRISM_PERF_DENSE_XIP
#define PM_DENSE_PLACEMENT __attribute__((noinline))
#else
#define PM_DENSE_PLACEMENT PRISM_HOT
#endif
#define PM_KERNEL(name, dense, local, placement) \
    static placement unsigned name(struct prism_voice *v, const struct prism_render_params *p, \
        struct sine_kernel *s, float *left, float *right, unsigned frames) \
    { return render_pm_sines(v, p, s, left, right, frames, dense, local); }
#if !defined(PRISM_FX2_TRIAL) && FX_PM_LOCAL
PM_KERNEL(render_pm_dense, 1, 1, PM_DENSE_PLACEMENT)
#else
PM_KERNEL(render_pm_dense, 1, 0, PM_DENSE_PLACEMENT)
#endif
PM_KERNEL(render_pm_single, 0, 0, PRISM_HOT)
#ifdef PRISM_FX2_TRIAL
PM_KERNEL(render_pm_local, 1, 1, PRISM_HOT)
#endif
#undef PM_DENSE_PLACEMENT
#undef PM_KERNEL

#if defined(PRISM_FX2_TRIAL) || FX_PM_LOCAL
static PRISM_HOT unsigned render_idle_tail(struct prism_voice *v, float *left, float *right, unsigned frames)
{
    float tail = v->tail;
    unsigned i = 0;
    for (; i < frames && tail != 0.0f; i++) {
        v->last = tail;
        left[i] += right ? tail * v->pan_l : tail;
        if (right)
            right[i] += tail * v->pan_r;
        tail *= 0.99f;
        if (tail > -1.0e-5f && tail < 1.0e-5f)
            tail = 0.0f;
    }
    v->tail = tail;
    return i;
}
#endif

static inline __attribute__((always_inline)) float ram_float_sine(float phase)
{
    phase = phase < 0.0f ? phase + 1.0f : phase;
    phase = phase >= 1.0f ? phase - 1.0f : phase;
    return dsp_lookup(prism_sine_table, phase * 512.0f);
}

static inline __attribute__((always_inline)) void ram_filter_fm(struct prism_filter *f,
    struct prism_filter_state *s, const struct prism_filter *base, float source)
{
    float target = ram_bound(base->position + base->fm_amt * ram_bound(source, -1.0f, 1.0f), 0.0f, 1.0f);
    s->position += 0.55f * (target - s->position);
    f->position = ram_bound(s->position, 0.0f, 1.0f);
    float g = dsp_lookup(f->half_rate ? prism_cutoff_1 : prism_cutoff_0, f->position * 256.0f);
    f->g[0] = g / (1.0f + g);
    f->pole = 1.0f - f->g[0];
    float g2 = f->g[0] * f->g[0];
    f->feedback_gain = f->feedback * g2 * g2;
}

static PRISM_HOT unsigned render_moog_fm(struct prism_voice *v, const struct prism_render_params *p,
    struct model_frame *f, struct prism_filter *filter, float *left, float *right, unsigned frames)
{
    float phase = v->osc[0].phase, prior = v->previous[PRISM_SRC_OSC1];
    float first = v->previous[PRISM_SRC_F1], second = v->previous[PRISM_SRC_F2];
    int steady = v->stage == PRISM_SUSTAIN && v->env == p->sustain;
    unsigned i = 0;
    for (; i < frames && v->stage != PRISM_IDLE; i++) {
        float y = ram_float_sine(phase);
        phase += f[0].dt;
        if (phase >= 1.0f)
            phase -= 1.0f;
        if (!(i & 15u)) {
            ram_filter_fm(&filter[0], &v->filters[0], &p->filter[0], prior);
            ram_filter_fm(&filter[1], &v->filters[1], &p->filter[1], prior);
        }
        prior = y;
        first = ladder_step(y * p->levels[0], v->filters[0].z, &filter[0]);
        second = ladder_step(first, v->filters[1].z, &filter[1]);
        ram_mix(v, p, second, left, right, i, steady);
    }
    v->osc[0].phase = phase;
    v->previous[PRISM_SRC_OSC1] = prior;
    v->previous[PRISM_SRC_F1] = first;
    v->previous[PRISM_SRC_F2] = second;
    return i;
}

static PRISM_HOT unsigned render_xmod_words(struct prism_voice *v, const struct prism_render_params *p,
    struct model_frame *f, float *left, float *right, unsigned frames)
{
    /* Each target has one PM and one XMOD source. Resolve their identities once. */
    int prior[3] = {ram_q15(v->previous[1]), ram_q15(v->previous[2]), ram_q15(v->previous[3])};
    uint32_t phase[3];
    float step[3];
    int depth[3];
    float pitch_depth[3];
    unsigned phase_source[3], pitch_source[3];
    for (unsigned k = 0; k < 3; k++) {
        unsigned xmod = p->send[k][0].pitch != 0.0f ? 0 : 1;
        phase[k] = (uint32_t)(v->osc[k].phase * 4294967296.0f);
        step[k] = f[k].dt;
        depth[k] = (int)(p->send[k][1u - xmod].phase * f[k].pm_scale * 16384.0f);
        pitch_depth[k] = p->send[k][xmod].pitch * (1.0f / 32767.0f);
        phase_source[k] = p->send[k][1u - xmod].source - 1u;
        pitch_source[k] = p->send[k][xmod].source - 1u;
    }
    float sample = v->previous[PRISM_SRC_F1];
    int steady = v->stage == PRISM_SUSTAIN && v->env == p->sustain;
    unsigned i = 0;
    for (; i < frames && v->stage != PRISM_IDLE; i++) {
        int next[3];
        for (unsigned k = 0; k < 3; k++) {
            int offset = prior[phase_source[k]] * depth[k];
            float pitch = ram_bound(prior[pitch_source[k]] * pitch_depth[k], -1.0f, 1.0f);
            float factor = 1.0f + pitch * (0.693147f + pitch * (0.240227f + pitch * 0.055504f));
            next[k] = sine_q15(phase[k] + ((uint32_t)offset << 3));
            phase[k] += (uint32_t)(ram_bound(step[k] * factor, 0.000001f, 0.45f) * 4294967296.0f);
        }
        for (unsigned k = 0; k < 3; k++)
            prior[k] = next[k];
        sample = ladder_step(((float)next[0] * p->levels[0] + (float)next[1] * p->levels[1]
                              + (float)next[2] * p->levels[2]) * (1.0f / 32767.0f),
                            v->filters[0].z, &p->filter[0]);
        ram_mix(v, p, sample, left, right, i, steady);
    }
    for (unsigned k = 0; k < 3; k++) {
        v->osc[k].phase = (float)(phase[k] >> 8) * (1.0f / 16777216.0f);
        v->previous[k + 1u] = (float)prior[k] * (1.0f / 32767.0f);
    }
    v->previous[PRISM_SRC_F1] = sample;
    return i;
}


static int render_ram_sines(struct prism_voice *v, const struct prism_render_params *p,
    struct model_frame *f, struct prism_filter *filter, unsigned dynamic,
    float *left, float *right, unsigned frames, struct prism_profile *profile)
{
    if (!p->coupled || (p->enabled & ~7u) || p->ring_level || p->noise_level ||
        (p->source_mask & ~14u) || !PRISM_OPT_ENABLED(OPT_SINE))
        return 0;
    for (unsigned k = 0; k < 3; k++)
        if ((p->enabled & (1u << k)) && (v->osc[k].wave != PRISM_SINE || v->osc[k].fade || v->osc[k].dc != 0.0f))
            return 0;
    if (p->filter[0].model != PRISM_MOOG)
        return 0;

    unsigned rendered;
    uint32_t mark = profile && profile->clock ? profile->clock() : 0;
    if (p->route == PRISM_SERIAL && dynamic == 3 && p->enabled == 1u &&
        p->filter[1].model == PRISM_MOOG &&
        p->mod_osc[0] == 0 && p->filter[0].fm_src == 1 && p->filter[1].fm_src == 1 &&
        !p->filter[0].key && !p->filter[1].key && !p->filter[0].env_amt && !p->filter[1].env_amt &&
        !p->filter[0].drift && !p->filter[1].drift) {
        rendered = PRISM_HOT_CALL(render_moog_fm)(v, p, f, filter, left, right, frames);
        v->previous[2] = v->previous[3] = 0.0f;
    } else if (p->route == PRISM_SINGLE && !dynamic) {
        int dense = p->enabled == 7u, mixed = dense;
        for (unsigned k = 0; k < 3 && (dense || mixed); k++) {
            unsigned sources = 0, xmod = 0;
            for (unsigned i = 0; i < p->mod_osc[k]; i++) {
                const struct prism_mod_send *send = &p->send[k][i];
                sources |= 1u << send->source;
                if (send->pitch != 0.0f)
                    xmod |= 1u << send->source;
            }
            unsigned cross = 14u ^ (2u << k);
            dense &= sources == cross && !xmod;
            mixed &= sources == cross && xmod && !(xmod & (xmod - 1u));
        }
        if (mixed) {
            rendered = PRISM_HOT_CALL(render_xmod_words)(v, p, f, left, right, frames);
        } else if (dense ||
            (p->enabled == 3u && p->mod_osc[0] == 1u && p->send[0][0].source == 2u &&
             !p->xmod_osc[0] && !p->mod_osc[1] && !p->mod_osc[2])) {
            struct sine_kernel kernel = {.phase = {0}};
            for (unsigned k = 0; k < (dense ? 3u : 2u); k++)
                sine_kernel_prepare_cell(&kernel, v, p, &f[k], k);
#ifdef PRISM_FX2_TRIAL
            if (dense && (FX2_MODE == FX2_PM_LOCAL || FX2_MODE == FX2_BURST_BOTH))
                rendered = PRISM_HOT_CALL(render_pm_local)(v, p, &kernel, left, right, frames);
            else
#endif
            rendered = dense ? PRISM_HOT_CALL(render_pm_dense)(v, p, &kernel, left, right, frames)
                : PRISM_HOT_CALL(render_pm_single)(v, p, &kernel, left, right, frames);
            sine_kernel_commit(v, &kernel, dense ? 3u : 2u);
        } else {
            return 0;
        }
        v->previous[PRISM_SRC_F2] = 0.0f;
    } else {
        return 0;
    }
    v->previous[PRISM_SRC_SUB] = v->previous[PRISM_SRC_NOISE] = v->previous[PRISM_SRC_RING] = 0.0f;
    for (unsigned i = rendered; i < frames && v->tail != 0.0f; i++) {
        left[i] += right ? v->tail * v->pan_l : v->tail;
        if (right)
            right[i] += v->tail * v->pan_r;
        v->last = v->tail;
        v->tail *= 0.99f;
        if (fm_fabsf(v->tail) < 1.0e-5f)
            v->tail = 0.0f;
    }
    if (v->stage == PRISM_IDLE && v->tail == 0.0f)
        v->last = 0.0f;
    if (profile) {
        profile->kernel_blocks++;
        if (profile->clock) {
            profile->fast_ticks += profile->clock() - mark;
            profile->fast_samples += rendered;
        }
    }
    return 1;
}
