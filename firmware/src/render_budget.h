/* SPDX-License-Identifier: GPL-3.0-only */
static void worker_delay_checkpoint(unsigned frames, int restore)
{
    if (!restore) {
        worker_saved = 0;
        if ((HANDOFF_FLAGS & HANDOFF_SKIP_EMPTY) && !delays_in_use)
            return;
        for (unsigned v = 0; v < worker_count; v++) {
            const struct prism_render_params *p = voice_params[worker_slots[v]];
            if (!p)
                p = &active_params;
            const struct prism_voice *voice = &synth.voice[worker_slots[v]];
            for (unsigned k = 0; k < WORKER_DELAYS; k++) {
                struct prism_delay_window window = k < PRISM_OSCS
                    ? prism_string_window(voice, p, k)
                    : prism_comb_window(voice, p, k - PRISM_OSCS);
                if (window.ring)
                    worker_windows[worker_saved++] = window;
            }
        }
    }
    /* The delay pool gives each live path one ring, so at most DELAY_RINGS are checkpointed. */
    for (unsigned i = 0; i < worker_saved; i++) {
        const struct prism_delay_window *window = &worker_windows[i];
        unsigned head = window->head;
        unsigned first = window->length - head < frames ? window->length - head : frames;
        int16_t *saved = worker_delays[i];
        if (restore) {
            memcpy(window->ring + head, saved, first * sizeof *saved);
            if (first < frames)
                memcpy(window->ring, saved + first, (frames - first) * sizeof *saved);
        } else {
            memcpy(saved, window->ring + head, first * sizeof *saved);
            if (first < frames)
                memcpy(saved + first, window->ring, (frames - first) * sizeof *saved);
        }
    }
}


/* Use measured dry RAM paths only. The limits sit below the clean loads
   measured at stock clock, and leave the normal timing backoff in control. */
static unsigned safe_dry_limit(const struct prism_render_params *p)
{
    if (p->half_rate || p->economy || p->coupled || p->route != PRISM_SINGLE ||
        p->global_cost || p->filter[0].model != PRISM_MOOG || p->filter[0].drift ||
        p->amp_adsr.extended || (p->filter_env && p->filter_adsr.extended) ||
        controls.glide_ms || controls.unison != 1 || controls.voice_mode ||
        values[PARAM_ARP_ON] || values[PARAM_GLOBAL_CPU2_FX] ||
        values[PARAM_CHORUS_MIX] || values[PARAM_PHASER_MIX] || values[PARAM_DELAY_MIX] ||
        values[PARAM_REVERB_MIX] || values[PARAM_COMP_ON] || p->noise_level || p->ring_level)
        return 0;
    float resonance = p->filter[0].resonance;
    int dynamic = p->filter[0].key != 0.0f || p->filter[0].env_amt != 0.0f;
    unsigned cap = 0;
    if (p->enabled == 1u && !dynamic && resonance == 0.0f) {
        if (p->waves[0] == PRISM_SINE)
            cap = 20;
        else if (p->waves[0] == PRISM_TRI)
            cap = 14;
    }
    if (p->enabled == 9u && p->waves[0] == PRISM_PULSE && !p->sub_model &&
        !dynamic && resonance <= 0.09f)
        cap = 12;
    if (p->enabled == 1u && p->waves[0] == PRISM_SAW && resonance <= 0.23f)
        cap = 10;
    if (p->enabled == 3u && p->waves[0] == PRISM_SAW && p->waves[1] == PRISM_HYBRID &&
        resonance <= 0.17f)
        cap = 8;
    if (!cap || cap <= p->limit)
        return 0;
#ifndef PLAT_HOST
    if (plat_cpu_khz() < 360000u)
        return 0;
#endif
    refresh_sends();
    if (modulation_count || p->filter_env_source[0] >= 2)
        return 0;
    for (unsigned i = 0; i < PRISM_VOICES; i++) {
        const struct prism_voice *v = &synth.voice[i];
        if (v->stage == PRISM_IDLE)
            continue;
        if (v->glide_elapsed < v->glide_total)
            return 0;
        for (unsigned k = 0; k < PRISM_OSCS; k++) {
            const struct prism_osc *osc = &v->osc[k];
            if ((p->enabled & (1u << k)) && (osc->fade || (osc->wave && osc->wave != p->waves[k]) || osc->dc != 0.0f))
                return 0;
        }
    }
    return cap < (unsigned)controls.limit ? cap : (unsigned)controls.limit;
}

#include "safe_complex.h"

static unsigned dry_credit_active;

static unsigned safe_voice_cost(const struct prism_render_params *p)
{
    unsigned credit = voice_path_credit(p, 0);
    if (!credit)
        return 0;
    refresh_sends();
    if (modulation_count || p->global_source || p->filter_env_source[0] >= 2 ||
        p->filter_env_source[1] >= 2 || controls.glide_ms)
        return 0;
    for (unsigned i = 0; i < PRISM_VOICES; i++) {
        const struct prism_voice *v = &synth.voice[i];
        if ((v->stage != PRISM_IDLE || v->tail != 0.0f) && voice_path_credit(p, v) != credit)
            return 0;
    }
    unsigned cost = (unsigned)p->complexity;
    return cost > credit ? cost - credit : cost;
}

static unsigned safe_voice_limit(const struct prism_render_params *p, unsigned points, unsigned cost)
{
    unsigned limit = prism_budget_limit_cost(p, points, cost);
#ifndef PRISM_M89_TRIAL
    /* Only the extra slot up to three notes was verified on the device. */
    if (limit > 3u) {
        unsigned original = prism_budget_limit(p, points);
        limit = original > 3u ? original : 3u;
    }
#endif
    return limit < (unsigned)controls.limit ? limit : (unsigned)controls.limit;
}


#if defined(PRISM_FX2_TRIAL) || FX_PM_ADMISSION
/* Hold the last verified load while admitting MIDI at the measured dense PM boundary. */
static int at_dense_pm_boundary(void)
{
    if (!FX_PM_ADMISSION || modulation_count ||
        !values[PARAM_GLOBAL_GUARD] || previous_render_serial != patch_serial ||
        previous_render_voices < 22u || previous_render_ticks < LOAD_FLOOR_TICKS ||
        render_params.half_rate || controls.unison != 1 || controls.glide_ms ||
        render_params.filter[2].model != PRISM_MOOG || render_params.dist_type != PRISM_HARD ||
        active_fx.mask != PRISM_FX_REVERB || render_params.global_source ||
        !dense_pm_topology(&render_params))
        return 0;
    return effective_voices > previous_render_voices;
}
#endif

static struct {
    struct prism_render_params params;
    struct prism_fx_config fx;
    int32_t *out;
    unsigned master, pending;
    float level;
    int pan;
} output_pipeline;

static void render_queued_output(uint32_t frames)
{
    const struct prism_render_params *p = &output_pipeline.params;
    prism_output_chain_serial(&synth, p, &output_pipeline.fx, output_pipeline.out,
        mix_a[0], mix_a[1], mix_b[0], mix_b[1], p->global_source ? mod_a : 0,
        p->global_source ? mod_b : 0, frames,
        output_pipeline.master, output_pipeline.level, output_pipeline.pan);
}

/* The queued mix still plays at its original time. Only its front FX job changes cores. */
static int split_queued_f3(void)
{
    const struct prism_render_params *p = &output_pipeline.params;
    const struct prism_filter *f = &p->filter[2];
    return p->dist_type && output_pipeline.fx.mask && f->model == PRISM_MOOG &&
        !f->key && !f->env_amt && !f->fm_src && !f->drift &&
        synth.global_filter[0].position == f->position;
}

static void render_queued_split(uint32_t frames)
{
    const struct prism_render_params *p = &output_pipeline.params;
    prism_output_chain(&synth, p, &output_pipeline.fx, output_pipeline.out,
        mix_a[0], mix_a[1], mix_b[0], mix_b[1], 0, 0, frames,
        output_pipeline.master, output_pipeline.level, output_pipeline.pan);
}

static void recover_output_worker(struct prism_contour env)
{
    /* A dropped worker can leave partial ring writes. Reset fill counts before rendering inline. */
    synth.fx = (struct prism_fx){.memory = &fx_memory};
    for (unsigned ch = 0; ch < 2; ch++) {
        synth.global_filter[ch] = (struct prism_filter_state){.delay = global_combs[ch]};
        synth.distortion[ch] = (struct prism_dist_state){0};
        synth.global_dc[ch] = 0.0f;
    }
    synth.env5 = env;
    synth.output_gain = 0.0f;
}

#if PRISM_ALT_REVERB
#include "fx_overlap.h"
#endif
