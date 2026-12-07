/* SPDX-License-Identifier: GPL-3.0-only */
#pragma once

static int safe_dynamic_filter(const struct prism_filter *f)
{
    return f->key != 0.0f || f->env_amt != 0.0f;
}

static unsigned safe_complex_topology(const struct prism_render_params *p)
{
    if (values[PARAM_REVERB_MIX])
        return 0;
    const struct prism_filter *f = &p->filter[0];
    if (p->enabled == 1u && p->route == PRISM_SINGLE && !p->coupled && !safe_dynamic_filter(f)) {
        if (p->waves[0] == PRISM_SUPERSAW)
            return 9u;
        if (p->waves[0] == PRISM_FORMANT)
            return 10u;
        return 0;
    }
    if (p->enabled != 3u || !p->coupled || (p->route != PRISM_PARALLEL && p->route != PRISM_BLEND) ||
        p->filter[1].model != PRISM_MOOG || p->filter[1].mode || p->filter[1].drift || p->filter[1].fm_src ||
        values[PARAM_F2_DRIVE] || p->filter[1].resonance > 0.30f ||
        p->filter_env_source[1] >= 2 ||
        (safe_dynamic_filter(f) && safe_dynamic_filter(&p->filter[1])))
        return 0;
    for (unsigned k = 0; k < 2; k++) {
        if ((p->waves[k] != PRISM_SINE && p->waves[k] != PRISM_TRI) ||
            p->mod_osc[k] != 1u || p->xmod_osc[k] || p->send[k][0].source != 2u - k)
            return 0;
    }
    return 4u;
}

static unsigned safe_complex_limit(const struct prism_render_params *p, int single_core)
{
    const struct prism_filter *f = &p->filter[0];
    if (single_core || values[PARAM_GLOBAL_GUARD] || p->half_rate || p->economy ||
        p->global_cost || p->global_source || p->drift || p->amp_adsr.extended ||
        (p->filter_env && p->filter_adsr.extended) || p->filter_env_source[0] >= 2 ||
        f->model != PRISM_MOOG || f->mode || f->drift || f->fm_src || f->resonance > 0.30f ||
        controls.glide_ms || controls.unison != 1 || controls.voice_mode ||
        values[PARAM_ARP_ON] || values[PARAM_GLOBAL_CPU2_FX] || values[PARAM_DRIVE] ||
        values[PARAM_CHORUS_MIX] || values[PARAM_PHASER_MIX] || values[PARAM_DELAY_MIX] ||
        values[PARAM_COMP_ON] || p->noise_level || p->ring_level)
        return 0;
    unsigned cap = safe_complex_topology(p);
    if (!cap)
        return 0;
#ifndef PLAT_HOST
    if (plat_cpu_khz() < 360000u)
        return 0;
#endif
    refresh_sends();
    if (modulation_count || (p == &active_params && voice_modulation))
        return 0;
    unsigned filters = p->route == PRISM_SINGLE ? 1u : 2u;
    for (unsigned i = 0; i < PRISM_VOICES; i++) {
        const struct prism_voice *v = &synth.voice[i];
        if (v->stage == PRISM_IDLE)
            continue;
        if (v->glide_elapsed < v->glide_total)
            return 0;
        for (unsigned k = 0; k < PRISM_OSCS; k++) {
            const struct prism_osc *osc = &v->osc[k];
            if ((p->enabled & (1u << k)) &&
                (osc->fade || (osc->wave && osc->wave != p->waves[k]) ||
                 (osc->wave <= PRISM_PULSE && osc->dc != 0.0f)))
                return 0;
        }
        /* A cutoff ramp can leave the dense PM kernel or make a normal voice
           block more expensive. Revoke the calibrated cap before rendering it. */
        for (unsigned k = 0; k < filters; k++)
            if (!safe_dynamic_filter(&p->filter[k]) &&
                v->filters[k].model_tag == (unsigned)p->filter[k].model + 1u &&
                v->filters[k].position != p->filter[k].position)
                return 0;
    }
    return cap < (unsigned)controls.limit ? cap : (unsigned)controls.limit;
}
