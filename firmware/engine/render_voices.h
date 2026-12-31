/* SPDX-License-Identifier: GPL-3.0-only */
/* The default voice needs no sample-rate route dispatch or modulation scratch. */
#if PRISM_PERF_MOOG_REGS
static PRISM_HOT unsigned render_sine_ladder(struct prism_voice *restrict v,
                                            const struct prism_render_params *restrict p,
#else
static PRISM_HOT unsigned render_sine_ladder(struct prism_voice *v, const struct prism_render_params *p,
#endif
                                            float step, float *mix, float *right, unsigned frames)
{
    float phase = v->osc[0].phase;
    float gain_l = v->pan_l, gain_r = v->pan_r;
    float velocity_gain = v->velocity * v->group_gain;
    int steady = v->stage == PRISM_SUSTAIN && v->env == p->sustain;
#if PRISM_PERF_MOOG_REGS
    float state[4];
    for (unsigned k = 0; k < 4; k++)
        state[k] = v->filters[0].z[k];
#endif
    unsigned frame = 0;
    for (; frame < frames && v->stage != PRISM_IDLE; frame++) {
        float sine = PRISM_OPT_ENABLED(OPT_SINE) ? dsp_lookup(prism_sine_table, phase * 512.0f)
            : fm_sin_pi((phase < 0.5f ? phase : phase - 1.0f) * FM_TWO_PI);
        phase += step;
        if (phase >= 1.0f)
            phase -= 1.0f;
#if PRISM_PERF_MOOG_REGS
        float signal = ladder_step(p->levels[0] * sine, state, &p->filter[0]);
#else
        float signal = ladder_step(p->levels[0] * sine, v->filters[0].z, &p->filter[0]);
#endif
        if (!steady)
            basic_amp_step(v, p);
        v->last = signal * (v->env * velocity_gain);
        mix[frame] += right ? v->last * gain_l : v->last;
        if (right)
            right[frame] += v->last * gain_r;
    }
    v->osc[0].phase = phase;
#if PRISM_PERF_MOOG_REGS
    for (unsigned k = 0; k < 4; k++)
        v->filters[0].z[k] = state[k];
#endif
    return frame;
}

#include "ram_sines.h"
#include "ram_voice_block.h"
#include "ram_sparse_pm.h"

static int share_voice(const struct prism_voice *v, const struct prism_render_params *p)
{
    return v->stage != PRISM_IDLE && v->group_gain < 1.0f && !v->tail && !v->osc[0].fade &&
        v->osc[0].wave == PRISM_SINE && v->osc[0].dc == 0.0f && v->pan_l == 1.0f && v->pan_r == 1.0f &&
        !v->velocity_frames && v->glide_elapsed >= v->glide_total && v->filters[0].model_tag == PRISM_MOOG + 1u &&
        v->filters[0].position == p->filter[0].position;
}

unsigned prism_shared_mask(const struct prism_voice *voices, unsigned count,
                           const struct prism_render_params *p, unsigned allowed, unsigned first)
{
    const struct prism_voice *lead = &voices[first];
    unsigned group = 1u << first;
    if (!p->share_ladder || !share_voice(lead, p))
        return group;
    for (unsigned i = 0; i < count; i++) {
        const struct prism_voice *v = &voices[i];
        if ((allowed & (1u << i)) && i != first && v->note == lead->note && v->source == lead->source &&
            v->stage == lead->stage && v->env == lead->env && v->velocity == lead->velocity &&
            v->group_gain == lead->group_gain && v->release_step == lead->release_step && share_voice(v, p))
            group |= 1u << i;
    }
    return group;
}

/* Centered copies of a note share an envelope and a nonlinear ladder.
 * Average before driving the ladder so coherent copies retain their original drive. */
static unsigned render_shared_ladder(struct prism_voice *voices, unsigned mask, unsigned first,
                                      const struct prism_render_params *p, float *mix, float *right, unsigned frames)
{
    struct prism_voice *lead = &voices[first];
    float phase[PRISM_VOICES], step[PRISM_VOICES];
    unsigned used = 0;
    for (unsigned members = mask; members; members &= members - 1u) {
        struct prism_voice *v = &voices[__builtin_ctz(members)];
        struct model_frame settings = {0};
        float pitch = voice_tuning(v, p) * pitch_ratio((v->pitch_note - 69.0f) / 12.0f);
        voice_pitch(&settings, v, p, 0, pitch);
        phase[used] = v->osc[0].phase;
        step[used++] = settings.dt;
    }
    float level = p->levels[0] / (float)used;
    float gain = lead->velocity * lead->group_gain * (float)used;
    if (lead->stage == PRISM_RELEASE && lead->release_step == 0.0f)
        lead->release_step = lead->env * p->release;
    unsigned i = 0;
    int steady = lead->stage == PRISM_SUSTAIN && lead->env == p->sustain;
    for (; i < frames && lead->stage != PRISM_IDLE; i++) {
        float sum = 0.0f;
        for (unsigned k = 0; k < used; k++) {
            float s = PRISM_OPT_ENABLED(OPT_SINE) ? dsp_lookup(prism_sine_table, phase[k] * 512.0f)
                : fm_sin_pi((phase[k] < 0.5f ? phase[k] : phase[k] - 1.0f) * FM_TWO_PI);
            sum += s;
            phase[k] += step[k];
            if (phase[k] >= 1.0f)
                phase[k] -= 1.0f;
        }
        if (!steady)
            basic_amp_step(lead, p);
        lead->last = ladder_step(sum * level, lead->filters[0].z, &p->filter[0]) * (lead->env * gain);
        mix[i] += lead->last;
        if (right)
            right[i] += lead->last;
    }
    lead->last /= (float)used;
    used = 0;
    for (unsigned members = mask; members; members &= members - 1u) {
        struct prism_voice *v = &voices[__builtin_ctz(members)];
        v->osc[0].phase = phase[used++];
        for (unsigned k = 0; k < 4; k++)
            v->filters[0].z[k] = lead->filters[0].z[k];
        v->stage = lead->stage;
        v->env = lead->env;
        v->release_step = lead->release_step;
        v->last = lead->last;
    }
    return i * used;
}

#ifdef PRISM_M84_TRIAL
static float phase_only_oscillator(struct prism_voice *v, unsigned k, const struct prism_render_params *p,
                                   struct model_frame *frame, int paired)
{
    const struct prism_mod_send *sends = p->send[k];
    unsigned count = p->mod_osc[k], i = 0;
    float phase = 0.0f;
    if (paired)
        for (; i + 1u < count; i += 2) {
            phase += v->previous[sends[i].source] * sends[i].phase;
            phase += v->previous[sends[i + 1u].source] * sends[i + 1u].phase;
        }
    for (; i < count; i++)
        phase += v->previous[sends[i].source] * sends[i].phase;
    phase = bounded(phase, -0.5f, 0.5f) * bounded((0.23f - frame->dt) * 5.0f, 0.0f, 1.0f);
    return model_oscillator(&v->osc[k], frame, phase);
}
#endif

#include "delay_voice.h"
#if PRISM_PERF_FADE_RESUME == 2
int prism_fade_resume_safe;
#endif

#include "general_voice.h"

void prism_render_lane_continue(struct prism_voice *voices, unsigned count, const struct prism_render_params *base_params,
                           const struct prism_render_params *const *per_voice,
                           float *mix, float *right, float *mod, unsigned frames,
                                struct prism_profile *profile, unsigned mask, int accumulate)
{
    uint32_t (*clock)(void) = profile ? profile->clock : 0;
    for (unsigned i = 0; !accumulate && i < frames; i++) {
        mix[i] = 0.0f;
        if (right)
            right[i] = 0.0f;
        if (mod)
            mod[i] = 0.0f;
    }
    /* Visit only assigned slots, in the same ascending summation order. */
    for (mask &= prism_voice_mask(count); mask; mask &= mask - 1u) {
        unsigned j = (unsigned)__builtin_ctz(mask);
        struct prism_voice *v = &voices[j];
        const struct prism_render_params *p = per_voice && per_voice[j] ? per_voice[j] : base_params;
        if (v->stage == PRISM_IDLE && v->tail == 0.0f)
            continue;
        int measure_block = clock && !p->coupled;
        uint32_t block_start = measure_block ? clock() : 0;
        if (p->share_ladder && !mod && p == base_params) {
            unsigned candidates = mask & (~0u << j);
            if (per_voice)
                for (unsigned k = j + 1; k < count; k++)
                    if (per_voice[k])
                        candidates &= ~(1u << k);
            unsigned group = prism_shared_mask(voices, count, p, candidates, j);
            if (group & (group - 1u)) {
                uint32_t mark = clock ? clock() : 0;
                unsigned rendered = render_shared_ladder(voices, group, j, p, mix, right, frames);
                if (profile)
                    profile->kernel_blocks += (unsigned)__builtin_popcount(group);
                if (clock) {
                    profile->fast_samples += rendered;
                    profile->fast_ticks += clock() - mark;
                }
                if (measure_block) {
                    profile->uncoupled.ticks += clock() - block_start;
                    profile->uncoupled.count += (unsigned)__builtin_popcount(group);
                }
                mask &= ~(group & ~(1u << j));
                continue;
            }
        }
        if (v->stage == PRISM_RELEASE && v->release_step == 0.0f)
            v->release_step = v->env * p->release;
        float tuning = voice_tuning(v, p);
        int gliding = v->glide_elapsed < v->glide_total;
        float note = glide_pitch(v, p, gliding ? 16u : 0u);
        float pitch = tuning * pitch_ratio((note - 69.0f) / 12.0f);
        struct model_frame f[PRISM_OSCS] = {{0}};
#ifdef PRISM_M84_TRIAL
        unsigned phase_only = 0;
        int pair_sends = M84_OPT_ENABLED(OPT_PHASE_UNROLL);
        if (M84_OPT_ENABLED(OPT_PHASE_SEND))
            for (unsigned k = 0; k < PRISM_OSCS; k++)
                if (p->mod_osc[k] && !p->xmod_osc[k])
                    phase_only |= 1u << k;
#endif
        for (unsigned k = 0; k < PRISM_OSCS; k++) {
            struct prism_osc *osc = &v->osc[k];
            if (!(p->enabled & (1u << k))) {
                osc->wave = 0;
                osc->fade = 0;
                continue;
            }
            f[k].economy = p->economy;
            f[k].p1 = p->shape[k][0];
            f[k].p2 = p->shape[k][1];
            f[k].p3 = p->shape[k][2];
            if (!osc->wave) {
                begin_model(osc, p->waves[k]);
                osc->state = osc->incoming;
                osc->wave = p->waves[k];
                osc->fade = 0;
            } else if (!osc->fade && osc->wave != p->waves[k]) {
                begin_model(osc, p->waves[k]);
            }
            float random = random_bipolar(&v->random);
            if (p->drift > 0.0f)
                v->drift[k] += (random - v->drift[k]) * p->drift_rate;
            if (osc->wave >= PRISM_WALKER || p->waves[k] >= PRISM_WALKER) {
                osc->state.walk += (random - osc->state.walk) * (0.01f + f[k].p3 * 0.10f);
                osc->incoming.walk = osc->state.walk;
                if (osc->wave == PRISM_WALKER || p->waves[k] == PRISM_WALKER) {
                    osc->state.walk2 += (random_bipolar(&v->random) - osc->state.walk2) * (0.01f + f[k].p3 * 0.08f);
                    osc->incoming.walk2 = osc->state.walk2;
                }
            }
            voice_pitch(&f[k], v, p, k, pitch);
            if (!gliding && !v->velocity_frames && p->mod_osc[k] && !p->xmod_osc[k] &&
                osc->wave == PRISM_SINE && !osc->fade && osc->dc == 0.0f) {
                f[k].pm_phase = phase_word(osc->phase);
                f[k].pm_step = phase_word(f[k].dt);
                if (p->pm_options & PRISM_PM_INTEGER) {
                    f[k].pm_limit = (int)(f[k].pm_scale * 268427264.0f);
                    for (unsigned i = 0; i < p->mod_osc[k]; i++)
                        f[k].pm_depth[i] = (int)(p->send[k][i].phase * f[k].pm_scale * 16384.0f);
                }
            }
        }
        struct prism_filter filter[2] = {p->filter[0], {0}};
        unsigned filter_count = p->route == PRISM_SINGLE ? 1u : 2u;
        if (filter_count == 1u)
            v->filters[1].model_tag = 0;
        unsigned dynamic = 0, sliding = 0;
        struct filter_ramp ramp[2];
        for (unsigned k = 0; k < filter_count; k++) {
            filter[k] = p->filter[k];
            filter_reset(&v->filters[k], &filter[k]);
            if (filter[k].key != 0.0f || filter[k].env_amt != 0.0f || filter[k].fm_src || filter[k].drift != 0.0f)
                dynamic |= 1u << k;
            else if (filter_ramp_start(&filter[k], &v->filters[k], &ramp[k], frames))
                sliding |= 1u << k;
        }
        if (p->fast_sine && !sliding && !gliding && !v->velocity_frames && !mod && v->tail == 0.0f &&
            !v->osc[0].fade && v->osc[0].dc == 0.0f && v->osc[0].wave == PRISM_SINE) {
            uint32_t mark = clock ? clock() : 0;
            unsigned rendered = PRISM_HOT_CALL(render_sine_ladder)(v, p, f[0].dt, mix, right, frames);
            if (profile)
                profile->kernel_blocks++;
            if (clock) {
                profile->fast_ticks += clock() - mark;
                profile->fast_samples += rendered;
            }
            if (measure_block) {
                profile->uncoupled.ticks += clock() - block_start;
                profile->uncoupled.count++;
            }
            continue;
        }
        int oversampled_pm = 0;
#ifdef PRISM_M8_PM_2X
        for (unsigned k = 0; k < PRISM_OSCS; k++) {
            int eligible = m8_pm_target(p, k) && f[k].pm_step;
            oversampled_pm |= eligible;
            if (!eligible)
                v->osc[k].oversample.initialized = 0;
        }
#endif
        if (!oversampled_pm && !mod && !sliding && !gliding && !v->velocity_frames &&
            !p->amp_adsr.extended && !p->filter_env &&
            v->stage != PRISM_IDLE && render_ram_sines(v, p, f, filter, dynamic, mix, right, frames, profile))
            continue;
        if (!mod && !gliding && !v->velocity_frames && v->stage != PRISM_IDLE) {
            if (!p->coupled && (p->route == PRISM_SINGLE || p->route == PRISM_STEREO)) {
                float sub = pitch * p->sub_step;
                struct block_voice block = {filter, ramp, f, dynamic, sliding, sub,
                    (p->enabled & 8u) ? 1.0f / sub : 0.0f, bounded(p->sub_width, sub, 1.0f - sub)};
                if (p->filter_env)
                    prism_contour_gate(&v->filter_env, 0, v->stage != PRISM_RELEASE);
                if (
#ifdef PRISM_M8_FILTER_RAMP
                    !(p->route == PRISM_SINGLE && p->filter[0].env_amt != 0.0f &&
                      !p->filter[0].drift && (p->filter[0].model == PRISM_MOOG || p->filter[0].model == PRISM_BIQUAD)) &&
#endif
                    try_voice_block(v, p, &block, mix, right, frames, profile)) {
                    if (measure_block) {
                        profile->uncoupled.ticks += clock() - block_start;
                        profile->uncoupled.count++;
                    }
                    continue;
                }
            }
            else if (!oversampled_pm && !sliding && !v->tail && try_sparse_pm(v, p, f, filter, mix, right, frames, pitch, profile)) {
                continue;
            }
        }
        unsigned delay_paths = !mod && !gliding && !v->velocity_frames
            ? delay_voice_paths(v, p, dynamic, sliding, frames) : 0;
#ifdef PRISM_M89_TRIAL
        enum prism_block_path path = PRISM_M89_ENABLED(M89_VOICES) && !mod
            ? prism_block_path(p, v) : PRISM_BLOCK_GENERAL;
#else
        enum prism_block_path path = !mod ? prism_block_path(p, v) : PRISM_BLOCK_GENERAL;
#endif
        if (oversampled_pm)
            path = PRISM_BLOCK_GENERAL;
        if (delay_paths)
            path = PRISM_BLOCK_DELAY;
        int tail_only = FX_PM_LOCAL && v->stage == PRISM_IDLE && !p->filter_env;
        if (profile && !path && !tail_only)
            profile->general_blocks++;
        uint32_t mark = clock && (path || tail_only) ? clock() : 0;
        unsigned rendered = 0;
#if defined(PRISM_FX2_TRIAL) || FX_PM_LOCAL
        if (tail_only)
            rendered = PRISM_HOT_CALL(render_idle_tail)(v, mix, right, frames);
        else
#endif
        if (path == PRISM_BLOCK_DELAY)
            rendered = render_delay_single(v, p, f, filter, ramp, dynamic, sliding, pitch, mix, right, frames,
                                           profile, delay_paths);
#if PRISM_TRIAL_TRIPLE_FM
        else if (path == PRISM_BLOCK_TRIPLE_FM)
            rendered = render_triple_fm(v, p, f, filter, ramp, dynamic, sliding, pitch, mix, right, frames, profile);
#endif
        else if (path == PRISM_BLOCK_SERIAL_PM)
            rendered = render_serial_pm(v, p, f, filter, ramp, dynamic, sliding, pitch, mix, right, frames, profile);
        else if (path == PRISM_BLOCK_PAIR)
            rendered = render_filter_pair(v, p, f, filter, ramp, dynamic, sliding, pitch, mix, right, frames, profile);
        else if (path == PRISM_BLOCK_PARALLEL_PM)
            rendered = render_parallel_pm(v, p, f, filter, ramp, dynamic, sliding, pitch, mix, right, frames, profile);
#if PRISM_PERF_MIXED
        else if (path == PRISM_BLOCK_MIXED)
            rendered = render_mixed(v, p, f, filter, ramp, dynamic, sliding, pitch, mix, right, frames, profile);
#endif
        else {
            unsigned prefix = frames;
#if PRISM_PERF_FADE_RESUME
            /* The suffix uses the settled float renderer. Keep the general
               loop whenever it must carry coupling, glide or filter ramps. */
            if (
#if PRISM_PERF_FADE_RESUME == 2
                prism_fade_resume_safe &&
#endif
                p->enabled == 1u && !p->economy && !p->coupled && !p->noise_level &&
                !p->ring_level && !p->amp_adsr.extended && !p->filter_env &&
                p->route == PRISM_SINGLE && filter[0].model == PRISM_MOOG &&
                !dynamic && !sliding && !gliding && !v->velocity_frames && !mod && v->tail == 0.0f &&
                v->osc[0].fade && v->osc[0].fade < frames &&
                (v->osc[0].next == PRISM_SUPERSAW || v->osc[0].next == PRISM_FORMANT))
                prefix = v->osc[0].fade;
#endif
            render_general(v, p, f, filter, ramp, dynamic, sliding, pitch, tuning, note, gliding,
                           mix, right, mod, prefix, profile, PRISM_BLOCK_GENERAL, 0
#ifdef PRISM_M84_TRIAL
                           , phase_only, pair_sends
#endif
            );
#if PRISM_PERF_FADE_RESUME
            if (prefix < frames && v->stage != PRISM_IDLE) {
                struct block_voice block = {filter, ramp, f, 0, 0, 0.0f, 0.0f, 0.0f};
                unsigned suffix = PRISM_HOT_CALL(block_complex_stack)(v, p, &block,
                    mix + prefix, right ? right + prefix : 0, frames - prefix, 0);
                if (profile) {
                    profile->kernel_blocks++;
                    profile->fast_samples += suffix;
                }
            }
#endif
        }
        if (profile && (path || tail_only))
            profile->kernel_blocks++;
        if (clock && (path || tail_only)) {
            profile->fast_samples += rendered;
            profile->fast_ticks += clock() - mark;
        }
        if (measure_block) {
            profile->uncoupled.ticks += clock() - block_start;
            profile->uncoupled.count++;
        }
        for (unsigned k = 0; k < PRISM_OSCS; k++)
            if (f[k].pm_step)
                v->osc[k].phase = (float)(f[k].pm_phase >> 8) * (1.0f / 16777216.0f);
        if (v->stage == PRISM_IDLE && v->tail == 0.0f)
            v->last = 0.0f;
    }
}

void prism_render_lane_measured(struct prism_voice *voices, unsigned count, const struct prism_render_params *base_params,
                           const struct prism_render_params *const *per_voice,
                           float *mix, float *right, float *mod, unsigned frames,
                                struct prism_profile *profile, unsigned mask)
{
    prism_render_lane_continue(voices, count, base_params, per_voice, mix, right, mod, frames, profile, mask, 0);
}

void prism_render_lane_mod(struct prism_voice *voices, unsigned count, const struct prism_render_params *base,
                           const struct prism_render_params *const *per_voice,
                           float *mix, float *right, float *mod, unsigned frames)
{
    prism_render_lane_measured(voices, count, base, per_voice, mix, right, mod, frames, 0, prism_voice_mask(count));
}

void prism_render_lane(struct prism_voice *voices, unsigned count, const struct prism_render_params *p,
                       float *mix, float *right, float *mod, unsigned frames)
{
    prism_render_lane_mod(voices, count, p, 0, mix, right, mod, frames);
}

void prism_render_bus(struct prism_voice *voices, unsigned count, const struct prism_render_params *p,
                      float *mix, float *right, unsigned frames)
{
    prism_render_lane(voices, count, p, mix, right, 0, frames);
}

void prism_render_voices(struct prism_voice *voices, unsigned count, const struct prism_render_params *p,
                         float *mix, unsigned frames)
{
    prism_render_bus(voices, count, p, mix, 0, frames);
}
