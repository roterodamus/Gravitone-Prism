/* SPDX-License-Identifier: GPL-3.0-only */
#pragma once

static PRISM_HOT unsigned render_sparse_pm(struct prism_voice *v,
    const struct prism_render_params *p, struct model_frame *f, struct prism_filter *filter,
    float *mix, float *right, unsigned frames, float sub_dt)
{
    const float sub_inv = 1.0f / sub_dt;
    const float sub_width = ram_bound(p->sub_width, sub_dt, 1.0f - sub_dt);
    float bias = p->filter[0].position + p->filter[0].key * (v->pitch_note - 60.0f);
    float source[PRISM_SOURCES] = {0};
    int steady = v->stage == PRISM_SUSTAIN && v->env == p->sustain;
    const unsigned ring_a = p->ring_pair == 1 ? 2u : p->ring_pair == 3 ? 4u : 1u;
    const unsigned ring_b = p->ring_pair == 0 ? 2u : p->ring_pair == 3 ? 1u : 3u;
    unsigned i = 0;
    for (; i < frames && v->stage != PRISM_IDLE; i++) {
        float sum = 0.0f;
        for (unsigned k = 0; k < 3; k++) {
            if (!(p->enabled & (1u << k)))
                continue;
            float y;
            if (f[k].pm_step) {
                float offset = 0.0f;
                for (unsigned j = 0; j < p->mod_osc[k]; j++) {
                    const struct prism_mod_send *send = &p->send[k][j];
                    offset += v->previous[send->source] * send->phase;
                }
                offset = ram_bound(offset, -0.5f, 0.5f) * f[k].pm_scale;
                uint32_t word = (uint32_t)((offset < 0.0f ? -offset : offset) * 4294967296.0f);
                y = pm_sine(f[k].pm_phase + (offset < 0.0f ? 0u - word : word));
                f[k].pm_phase += f[k].pm_step;
            } else {
                float phase = v->osc[k].phase;
                y = dsp_lookup(prism_sine_table, phase * 512.0f);
                phase += f[k].dt;
                v->osc[k].phase = phase >= 1.0f ? phase - 1.0f : phase;
            }
            source[k+1u] = y;
            sum += p->levels[k] * y;
        }
        if (p->enabled & 8u) {
            source[PRISM_SRC_SUB] = wave_sample(p->sub_model ? PRISM_PULSE : PRISM_SINE,
                v->sub_phase, sub_dt, sub_inv, sub_width);
            v->sub_phase += sub_dt;
            if (v->sub_phase >= 1.0f)
                v->sub_phase -= 1.0f;
            sum += p->sub_level * source[PRISM_SRC_SUB];
        }
        if (p->noise_level > 0.0f || (p->source_mask & (1u << PRISM_SRC_NOISE))) {
            v->random = v->random * 1664525u + 1013904223u;
            float w = (float)(v->random >> 8) * (1.0f / 8388608.0f) - 1.0f;
            float noise = v->noise_state * 0.98f + 0.10f * w;
            v->noise_state = noise > -1e-20f && noise < 1e-20f ? 0.0f : noise;
            float color = p->noise_color < 0.0f ? v->noise_state : 0.5f * (w - v->noise_previous);
            source[PRISM_SRC_NOISE] = w + (p->noise_color < 0.0f ? -p->noise_color : p->noise_color) * (color - w);
            sum += p->noise_level * source[PRISM_SRC_NOISE];
            v->noise_previous = w;
        }
        if (p->ring_level > 0.0f || (p->source_mask & (1u << PRISM_SRC_RING))) {
            float scale = p->ring_src
                ? 1.0f + p->ring_mod * ram_bound(v->previous[p->ring_src], -1.0f, 1.0f) : 1.0f;
            source[PRISM_SRC_RING] = source[ring_a] * source[ring_b] * scale;
            if (p->ring_level > 0.0f)
                sum = sum * (1.0f - p->ring_mix) + p->ring_level * p->ring_mix * source[PRISM_SRC_RING];
        }
        if (p->filter_env)
            contour_step(&v->filter_env, &p->filter_adsr);
        if (!(i & 15u)) {
            const struct prism_filter *base = &p->filter[0];
            unsigned src = p->filter_env_source[0];
            float env = src >= 2 ? v->extra_env[src-2] : src ? v->env : v->filter_env.value;
            float target = ram_bound(bias + base->env_amt * env, 0.0f, 1.0f);
            v->filters[0].position += 0.55f * (target - v->filters[0].position);
            filter->position = v->filters[0].position;
            float g = dsp_lookup(filter->half_rate ? prism_cutoff_1 : prism_cutoff_0, filter->position * 256.0f);
            filter->g[0] = g / (1.0f + g);
            filter->pole = 1.0f - filter->g[0];
            float g2 = filter->g[0] * filter->g[0];
            filter->feedback_gain = filter->feedback * g2 * g2;
        }
        float y = ladder_step(sum, v->filters[0].z, filter);
        source[PRISM_SRC_F1] = y;
        for (unsigned k = 1; k < PRISM_SOURCES; k++)
            v->previous[k] = source[k];
        ram_mix(v, p, y, mix, right, i, steady);
    }
    return i;
}

int prism_sparse_pm_supported(const struct prism_render_params *p, const struct prism_voice *v)
{
    if (!p->coupled || p->route != PRISM_SINGLE || p->filter[0].model != PRISM_MOOG ||
        p->filter[0].fm_src || p->filter[0].drift || (!p->filter[0].key && !p->filter[0].env_amt) ||
        (p->filter_env && p->filter_adsr.extended) || p->amp_adsr.extended ||
        !PRISM_OPT_ENABLED(OPT_SINE) || !PRISM_OPT_ENABLED(OPT_CUTOFF))
        return 0;
    if (v && (v->stage == PRISM_IDLE || v->tail != 0.0f || v->glide_elapsed < v->glide_total))
        return 0;
    for (unsigned k = 0; k < PRISM_OSCS; k++)
        if ((p->enabled & (1u << k)) && (p->waves[k] != PRISM_SINE || p->xmod_osc[k] ||
            (v && ((v->osc[k].wave && v->osc[k].wave != PRISM_SINE) ||
                   v->osc[k].fade || v->osc[k].dc != 0.0f))))
            return 0;
    return 1;
}

static int try_sparse_pm(struct prism_voice *v, const struct prism_render_params *p,
    struct model_frame *f, struct prism_filter *filter, float *mix, float *right,
    unsigned frames, float pitch, struct prism_profile *profile)
{
    if (!prism_sparse_pm_supported(p, v))
        return 0;
    if (p->filter_env)
        prism_contour_gate(&v->filter_env, 0, v->stage != PRISM_RELEASE);
    uint32_t mark = profile && profile->clock ? profile->clock() : 0;
    unsigned rendered = PRISM_HOT_CALL(render_sparse_pm)(v, p, f, filter, mix, right, frames, pitch * p->sub_step);
    for (unsigned k = 0; k < 3; k++)
        if (f[k].pm_step)
            v->osc[k].phase = (float)(f[k].pm_phase >> 8) * (1.0f / 16777216.0f);
    if (profile) {
        profile->kernel_blocks++;
        if (profile->clock) {
            profile->fast_samples += rendered;
            profile->fast_ticks += profile->clock() - mark;
        }
    }
    return 1;
}
