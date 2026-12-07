/* SPDX-License-Identifier: GPL-3.0-only */
#pragma once

static struct sine_kernel overlap_kernels[PRISM_VOICES];

int prism_overlap_eligible(const struct prism_voice *voices, const struct prism_render_params *p, unsigned mask)
{
    if (!PRISM_OPT_ENABLED(OPT_SINE) || !FX_BLOCK_ENABLED)
        return 0;
    for (; mask; mask &= mask - 1u) {
        const struct prism_voice *v = &voices[__builtin_ctz(mask)];
        if (v->stage == PRISM_IDLE || v->glide_elapsed < v->glide_total ||
            (v->filters[0].model_tag == PRISM_MOOG + 1u && v->filters[0].position != p->filter[0].position))
            return 0;
        for (unsigned k = 0; k < PRISM_OSCS; k++) {
            const struct prism_osc *osc = &v->osc[k];
            if (osc->fade || (osc->wave && osc->wave != PRISM_SINE) || osc->dc != 0.0f)
                return 0;
        }
    }
    return 1;
}

void prism_overlap_voice_begin(struct prism_voice *voices, const struct prism_render_params *p, unsigned mask)
{
    for (; mask; mask &= mask - 1u) {
        unsigned slot = __builtin_ctz(mask);
        struct prism_voice *v = &voices[slot];
#if PRISM_PERF_BANDWIDTH_RATE || PRISM_PERF_QUIET_DETAIL
        v->detail_active = 0;
#endif
        struct sine_kernel *kernel = &overlap_kernels[slot];
        if (v->stage == PRISM_RELEASE && v->release_step == 0.0f)
            v->release_step = v->env * p->release;
        float tuning = p->tune * pitch_ratio(v->cents / 1200.0f);
        float note = glide_pitch(v, p, 0);
        float pitch = tuning * pitch_ratio((note - 69.0f) / 12.0f);
        filter_reset(&v->filters[0], &p->filter[0]);
        v->filters[1].model_tag = 0;
        kernel->filter_out = 0.0f;
        for (unsigned k = 0; k < PRISM_OSCS; k++) {
            struct prism_osc *osc = &v->osc[k];
            if (!osc->wave) {
                begin_model(osc, PRISM_SINE);
                osc->state = osc->incoming;
                osc->wave = PRISM_SINE;
                osc->fade = 0;
            }
            random_bipolar(&v->random);
            struct model_frame f = {0};
            voice_pitch(&f, v, p, k, pitch);
            sine_kernel_prepare_cell(kernel, v, p, &f, k);
        }
    }
}

void prism_overlap_voice_checkpoint(struct prism_voice *voices, struct overlap_voice_state *snapshots,
                                    unsigned mask, int restore)
{
    unsigned index = 0;
    for (; mask; mask &= mask - 1u) {
        unsigned slot = __builtin_ctz(mask);
        struct prism_voice *v = &voices[slot];
        struct sine_kernel *kernel = &overlap_kernels[slot];
        struct overlap_voice_state *saved = &snapshots[index++];
        if (restore) {
            __builtin_memcpy(kernel->phase, saved->phase, sizeof saved->phase);
            __builtin_memcpy(kernel->last, saved->feedback, sizeof saved->feedback);
            __builtin_memcpy(v->filters[0].z, saved->z, sizeof saved->z);
            kernel->filter_out = saved->filter_out;
            v->env = saved->env;
            v->last = saved->last;
            v->tail = saved->tail;
            v->previous[PRISM_SRC_F1] = saved->f1;
            v->stage = saved->stage;
        } else {
            __builtin_memcpy(saved->phase, kernel->phase, sizeof saved->phase);
            __builtin_memcpy(saved->feedback, kernel->last, sizeof saved->feedback);
            __builtin_memcpy(saved->z, v->filters[0].z, sizeof saved->z);
            saved->filter_out = kernel->filter_out;
            saved->env = v->env;
            saved->last = v->last;
            saved->tail = v->tail;
            saved->f1 = v->previous[PRISM_SRC_F1];
            saved->stage = v->stage;
        }
    }
}

void prism_overlap_voice_chunk(struct prism_voice *voices, const struct prism_render_params *p, unsigned mask,
                               float *left, float *right, unsigned frames)
{
    for (unsigned i = 0; i < frames; i++)
        left[i] = right[i] = 0.0f;
    for (; mask; mask &= mask - 1u) {
        unsigned slot = __builtin_ctz(mask);
        struct prism_voice *v = &voices[slot];
        unsigned i = v->stage != PRISM_IDLE
            ? PRISM_HOT_CALL(render_pm_dense)(v, p, &overlap_kernels[slot], left, right, frames) : 0;
        for (; i < frames && v->tail != 0.0f; i++) {
            left[i] += v->tail * v->pan_l;
            right[i] += v->tail * v->pan_r;
            v->last = v->tail;
            v->tail *= 0.99f;
            if (fm_fabsf(v->tail) < 1.0e-5f)
                v->tail = 0.0f;
        }
    }
}

void prism_overlap_voice_end(struct prism_voice *voices, unsigned mask)
{
    for (; mask; mask &= mask - 1u) {
        unsigned slot = __builtin_ctz(mask);
        struct prism_voice *v = &voices[slot];
        /* Commit the phase words once, after all slices. A float round trip
           between slices would discard the bottom eight phase bits. */
        sine_kernel_commit(v, &overlap_kernels[slot], PRISM_OSCS);
        v->previous[PRISM_SRC_F2] = v->previous[PRISM_SRC_SUB] =
            v->previous[PRISM_SRC_NOISE] = v->previous[PRISM_SRC_RING] = 0.0f;
        if (v->stage == PRISM_IDLE && v->tail == 0.0f)
            v->last = 0.0f;
    }
}

static struct {
    struct output_ramp gain;
    struct reverb_block_taps taps;
#if PRISM_PERF_OVERLAP
    struct prism_filter filter;
    struct filter_ramp ramp;
    unsigned offset;
    int front, dynamic, sliding, note;
#endif
} overlap_output;

void prism_overlap_output_begin(struct prism_synth *s, const struct prism_render_params *p,
                                const struct prism_fx_config *fx,
                                unsigned frames, unsigned master, int level, int pan)
{
    fx_begin(&s->fx, fx);
    overlap_output.gain = output_gain_ramp(s, frames, master, level, pan);
#if PRISM_PERF_OVERLAP
    int filter_on = p->filter[2].model >= 0;
    overlap_output.front = filter_on || p->dist_type;
    overlap_output.offset = 0;
    if (overlap_output.front) {
        output_reset_distortion(s, (unsigned)p->dist_type);
        output_filter_begin(s, p, frames, filter_on, &overlap_output.filter, &overlap_output.ramp,
                            &overlap_output.dynamic, &overlap_output.sliding, &overlap_output.note);
        return;
    }
#else
    (void)p;
#endif
    output_reset_distortion(s, 0);
    output_disable_f3(s);
    reverb_block_taps(&overlap_output.taps, &s->fx.reverb.network, fx, fx->reverb_model == PRISM_REVERB_PLATE);
}

void prism_overlap_output_chunk(struct prism_synth *s, const struct prism_render_params *p,
                                const struct prism_fx_config *fx, int32_t *out,
                                const float *a, const float *ar, const float *b, const float *br,
                                unsigned frames)
{
    float *left = s->effect_bus[0], *right = s->effect_bus[1];
    for (unsigned i = 0; i < frames; i++) {
        left[i] = a[i] + b[i];
        right[i] = ar[i] + br[i];
    }
#if PRISM_PERF_OVERLAP
    if (overlap_output.front) {
        for (unsigned i = 0; i < frames; i++) {
            struct prism_stereo sample = {left[i], right[i]};
            if (p->dist_type) {
                sample.l = distortion_sample(&s->distortion[0], p, sample.l);
                sample.r = distortion_sample(&s->distortion[1], p, sample.r);
            }
            if (p->filter[2].model >= 0)
                sample = output_f3(s, p, &overlap_output.filter, &overlap_output.ramp,
                    overlap_output.dynamic, overlap_output.sliding, overlap_output.note,
                    0, 0, overlap_output.offset + i, sample);
            left[i] = sample.l;
            right[i] = sample.r;
        }
        overlap_output.offset += frames;
        fx_process_block(&s->fx, fx, left, right, frames);
        overlap_output.gain = fx_emit_samples(&s->fx, fx, out, left, right, frames, overlap_output.gain);
        return;
    }
#else
    (void)p;
#endif
    if (fx->reverb_model == PRISM_REVERB_PLATE)
        fx_reverb_network_prepared(&s->fx, fx, left, right, frames, 1, &overlap_output.taps);
    else
        fx_reverb_network_prepared(&s->fx, fx, left, right, frames, 0, &overlap_output.taps);
    overlap_output.gain = fx_emit_samples(&s->fx, 0, out, left, right, frames, overlap_output.gain);
}
