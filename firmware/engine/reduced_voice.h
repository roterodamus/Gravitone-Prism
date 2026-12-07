/* SPDX-License-Identifier: GPL-3.0-only */
#pragma once

/* Render an oscillator/filter frame at 22.05 kHz and interpolate. Keep the
   envelope, voice allocation, mix bus and global FX at their original rate. */
static int render_reduced_voice(struct prism_voice *v, const struct prism_render_params *p,
    struct model_frame f[PRISM_OSCS], float *left, float *right, unsigned frames)
{
    if (p->half_rate || p->coupled || p->route != PRISM_SINGLE || !p->enabled ||
        (p->enabled & ~7u) || p->noise_level || p->ring_level || p->amp_adsr.extended ||
        p->filter_env || v->tail != 0.0f || p->filter[0].model != PRISM_MOOG ||
        p->filter[0].mode || p->global_source || (frames & 1u))
        return 0;
    int narrow = PRISM_PERF_BANDWIDTH_RATE && p->filter[0].resonance == 0.0f &&
        p->filter[0].drive == 1.0f && p->filter[0].position < 0.82f && v->stage == PRISM_SUSTAIN;
    int quiet = PRISM_PERF_QUIET_DETAIL && v->stage == PRISM_RELEASE &&
        v->env * v->velocity * v->group_gain <= 0.002f;
    if (!narrow && !quiet)
        return 0;
    for (unsigned k = 0; k < PRISM_OSCS; k++) {
        const struct prism_osc *osc = &v->osc[k];
        unsigned wave = p->waves[k];
        if (!(p->enabled & (1u << k)))
            continue;
        if (osc->fade || osc->dc != 0.0f || wave > PRISM_PULSE || wave == PRISM_HYBRID ||
            f[k].dt >= 0.15f)
            return 0;
        narrow &= wave == PRISM_SINE && f[k].dt < 0.095f;
    }
    if (!narrow && !quiet)
        return 0;
    struct prism_filter filter = p->filter[0];
    filter.half_rate = 1u;
    filter_tune(&filter, filter.position);
    for (unsigned k = 0; k < PRISM_OSCS; k++) {
        if (p->enabled & (1u << k)) {
            f[k].dt *= 2.0f;
            f[k].inv = 1.0f / f[k].dt;
            f[k].width = bounded(p->widths[k], f[k].dt, 1.0f - f[k].dt);
        }
    }
    float gain = v->velocity * v->group_gain;
    float amplitude = v->env * gain;
    float previous = v->detail_active ? v->detail_previous :
        amplitude > QUIET_RELEASE ? v->last / amplitude : 0.0f;
    int steady = v->stage == PRISM_SUSTAIN && v->env == p->sustain;
    for (unsigned i = 0; i < frames && v->stage != PRISM_IDLE; i += 2) {
        float input = 0.0f;
        for (unsigned k = 0; k < PRISM_OSCS; k++) {
            if (!(p->enabled & (1u << k)))
                continue;
            struct prism_osc *osc = &v->osc[k];
            input += p->levels[k] * wave_sample(p->waves[k], osc->phase, f[k].dt, f[k].inv, f[k].width);
            osc->phase = wrap_turn(osc->phase + f[k].dt);
        }
        float value = ladder_step(input, v->filters[0].z, &filter);
        for (unsigned j = 0; j < 2 && v->stage != PRISM_IDLE; j++) {
            if (!steady) {
                basic_amp_step(v, p);
                amplitude = v->env * gain;
            }
            float x = j ? value : 0.5f * (previous + value);
            v->last = x * amplitude;
            left[i + j] += right ? v->last * v->pan_l : v->last;
            if (right)
                right[i + j] += v->last * v->pan_r;
        }
        previous = value;
    }
    v->detail_previous = previous;
    v->detail_active = 1;
    return 1;
}
