/* SPDX-License-Identifier: GPL-3.0-only */
/* Delay ownership is changed only on the primary core before worker dispatch. */
_Static_assert(PRISM_COMB == PRISM_STRING && DELAY_RINGS < 32, "shared ring geometry");
static int16_t delay_pool[DELAY_RINGS][PRISM_STRING] PLAT_POOL;
#if PRISM_PERF_SHARED_RINGS
#define global_combs (delay_pool + (DELAY_RINGS - 2u))
#else
static int16_t global_combs[2][PRISM_COMB] PLAT_POOL;
#endif
static unsigned last_rate, attack_peak, steady_peak, previous_xruns, delays_in_use;
static uint32_t previous_age;
static const char *limit_reason;
static float history[3][4];
static int32_t last_output[2];

static void retime_voices(unsigned half)
{
    float scale = half ? 0.5f : 2.0f;
    for (unsigned k = 0; k < PRISM_VOICES; k++) {
        struct prism_voice *v = &synth.voice[k];
        v->glide_elapsed = (unsigned)((float)v->glide_elapsed * scale);
        v->glide_total = (unsigned)((float)v->glide_total * scale);
        v->amp_env.elapsed *= scale;
        v->filter_env.elapsed *= scale;
        v->filter_env.release /= scale;
        v->release_step /= scale;
    }
}

static unsigned delay_paths(unsigned slot)
{
    const struct prism_voice *v = &synth.voice[slot];
    const struct prism_render_params *p = voice_params[slot] ? voice_params[slot] : &active_params;
    if (v->stage == PRISM_IDLE)
        return 0;
    unsigned mask = 0;
    for (unsigned k = 0; k < PRISM_OSCS; k++) {
        const struct prism_osc *osc = &v->osc[k];
        if ((p->enabled & (1u << k)) && (p->waves[k] == PRISM_KS || osc->wave == PRISM_KS ||
                (osc->fade && osc->next == PRISM_KS)))
            mask |= 1u << k;
    }
    for (unsigned k = 0; k < 2; k++)
        if ((!k || p->route != PRISM_SINGLE) && p->filter[k].model == PRISM_COMB_FILTER)
            mask |= 1u << (PRISM_OSCS + k);
    return mask;
}

static unsigned bind_delays(unsigned limit)
{
    unsigned paths[PRISM_VOICES], occupied = 0, widest = 0, active = 0;
    for (unsigned v = 0; v < PRISM_VOICES; v++) {
        active += synth.voice[v].stage != PRISM_IDLE;
        paths[v] = delay_paths(v);
        unsigned width = (unsigned)__builtin_popcount(paths[v]);
        if (width > widest)
            widest = width;
    }
    if (!widest && !delays_in_use)
        return limit;
    delays_in_use = widest;
#if PRISM_PERF_SHARED_RINGS
    unsigned available = active_params.filter[2].model == PRISM_COMB_FILTER
        ? DELAY_RINGS - 2u : DELAY_RINGS;
#else
    const unsigned available = DELAY_RINGS;
#endif
    if (widest && limit > available / widest) {
        limit = available / widest;
        limit_reason = "DELAY MEMORY";
    }
    if (active > limit)
        prism_trim(&synth, limit, controls.steal);
    for (unsigned pass = 0; pass < 2; pass++) {
        for (unsigned v = 0; v < PRISM_VOICES; v++) {
            struct prism_voice *voice = &synth.voice[v];
            for (unsigned k = 0; k < WORKER_DELAYS; k++) {
                struct prism_model_state *state = k < PRISM_OSCS ? &voice->osc[k].state : 0;
                int16_t **ring = state ? &state->string : &voice->filters[k - PRISM_OSCS].delay;
                if (voice->stage == PRISM_IDLE || !(paths[v] & (1u << k))) {
                    *ring = 0;
#if !PRISM_PERF_SHARED_RINGS
                } else if (!pass && *ring) {
                    unsigned id = (unsigned)((uintptr_t)*ring - (uintptr_t)delay_pool) / sizeof delay_pool[0];
                    occupied |= 1u << id;
                } else if (pass && !*ring) {
                    unsigned id = (unsigned)__builtin_ctz(~occupied);
                    occupied |= 1u << id;
                    *ring = delay_pool[id];
#else
                } else {
                    unsigned id = *ring ? (unsigned)((uintptr_t)*ring - (uintptr_t)delay_pool) /
                        sizeof delay_pool[0] : DELAY_RINGS;
                    if (!pass && id < available)
                        occupied |= 1u << id;
                    if (pass && id >= available) {
                        id = (unsigned)__builtin_ctz(~occupied);
                        occupied |= 1u << id;
                        /* A live voice can keep its history when F3 takes its slot. */
                        if (*ring)
                            memcpy(delay_pool[id], *ring, sizeof delay_pool[0]);
                        *ring = delay_pool[id];
                    }
#endif
                }
                if (state)
                    voice->osc[k].incoming.string = *ring;
            }
        }
    }
    return limit;
}

/* Seven-tap half-band interpolator. The two polyphase branches have unity DC gain. */
static void upsample_sum(float *primary, float *worker, unsigned n, float h[4])
{
    for (unsigned i = 0; i < n / 2; i++)
        worker[i] += primary[i];
    for (unsigned i = 0; i < n / 2; i++) {
        h[3] = h[2]; h[2] = h[1]; h[1] = h[0]; h[0] = worker[i];
        primary[2*i] = h[2];
        primary[2*i+1] = (9.0f * (h[1] + h[2]) - (h[0] + h[3])) * 0.0625f;
    }
    memset(worker, 0, n * sizeof *worker);
}
