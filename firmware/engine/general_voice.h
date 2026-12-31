/* SPDX-License-Identifier: GPL-3.0-only */
#pragma once

enum prism_block_path prism_block_path(const struct prism_render_params *p, const struct prism_voice *v)
{
    if (v && v->velocity_frames)
        return PRISM_BLOCK_GENERAL;
#if PRISM_PERF_MIXED
    /* The three active oscillator sources can stay in the feedback loop.
       Restore the complete last frame so a later routing edit starts correctly. */
    if (v && (p->enabled & 7u) == 7u && !(p->source_mask & ~14u) &&
        (p->xmod_osc[0] || p->xmod_osc[1] || p->xmod_osc[2]) &&
        v->stage != PRISM_IDLE &&
        v->glide_elapsed >= v->glide_total &&
        !v->osc[0].fade && !v->osc[1].fade && !v->osc[2].fade &&
        v->osc[0].wave == p->waves[0] && v->osc[1].wave == p->waves[1] &&
        v->osc[2].wave == p->waves[2])
        return PRISM_BLOCK_MIXED;
#endif
    if ((p->amp_adsr.extended &&
         (!v || !p->coupled || (p->route != PRISM_PARALLEL && p->route != PRISM_BLEND) ||
          !velocity_amp_only(&p->amp_adsr))) ||
        (p->filter_env && p->filter_adsr.extended))
        return PRISM_BLOCK_GENERAL;
    if (v) {
        if (v->stage == PRISM_IDLE || v->glide_elapsed < v->glide_total)
            return PRISM_BLOCK_GENERAL;
        for (unsigned k = 0; k < PRISM_OSCS; k++)
            if ((p->enabled & (1u << k)) && (v->osc[k].fade ||
                (v->osc[k].wave && v->osc[k].wave != p->waves[k])))
                return PRISM_BLOCK_GENERAL;
    }
#if PRISM_TRIAL_TRIPLE_FM
    if (v && !p->coupled && p->route == PRISM_SINGLE && p->enabled == 7u &&
        !p->noise_level && !p->ring_level &&
        v->osc[0].wave == PRISM_FM && v->osc[1].wave == PRISM_FM && v->osc[2].wave == PRISM_FM)
        return PRISM_BLOCK_TRIPLE_FM;
#endif
    if (!p->coupled && p->route == PRISM_STEREO) {
        /* Basic stereo voices already have a dedicated RAM kernel. */
        if (p->noise_level || p->filter[0].model >= PRISM_VOWEL || p->filter[1].model >= PRISM_VOWEL ||
            p->filter[0].model == PRISM_DIODE || p->filter[1].model == PRISM_DIODE)
            return PRISM_BLOCK_PAIR;
        for (unsigned k = 0; k < PRISM_OSCS; k++)
            if ((p->enabled & (1u << k)) && !block_wave_supported(p->waves[k], 1))
                return PRISM_BLOCK_PAIR;
    }
    if (!p->coupled && (p->route == PRISM_PARALLEL || p->route == PRISM_BLEND ||
                       p->route == PRISM_LP_HP))
        return PRISM_BLOCK_PAIR;
    if (p->coupled && !p->xmod_osc[0] && !p->xmod_osc[1] && !p->xmod_osc[2] &&
        !p->filter[0].fm_src && !p->filter[1].fm_src) {
        if (p->route >= PRISM_SERIAL4 && p->route <= PRISM_SERIAL)
            return PRISM_BLOCK_SERIAL_PM;
        if (p->route == PRISM_PARALLEL || p->route == PRISM_BLEND)
            return PRISM_BLOCK_PARALLEL_PM;
    }
    return PRISM_BLOCK_GENERAL;
}

static inline __attribute__((always_inline)) float phase_oscillator(
    struct prism_voice *v, const struct prism_render_params *p, unsigned k, struct model_frame *frame, int parallel)
{
    if ((p->pm_options & PRISM_PM_INTEGER) && frame->pm_step)
        return integer_pm(frame, v, p->send[k], k, p->mod_osc[k], p->pm_options & PRISM_PM_UNROLL, 0);
    const struct prism_mod_send *send = p->send[k];
    unsigned count = p->mod_osc[k];
    float phase = 0.0f;
    if (parallel) {
        /* Each destination has at most four sends. Preserve their order. */
        phase += v->previous[send[0].source] * send[0].phase;
        if (count > 1)
            phase += v->previous[send[1].source] * send[1].phase;
        if (count > 2)
            phase += v->previous[send[2].source] * send[2].phase;
        if (count > 3)
            phase += v->previous[send[3].source] * send[3].phase;
    } else if (p->pm_options & PRISM_PM_UNROLL) {
        phase = unrolled_pm_sum(v, send, count);
    } else {
        for (unsigned i = 0; i < count; i++)
            phase += v->previous[send[i].source] * send[i].phase;
    }
    return phase_carrier(&v->osc[k], frame, phase, 0);
}

#if PRISM_PERF_MIXED
static inline float mixed_single_send(struct prism_voice *v, const struct prism_render_params *p,
                                      unsigned k, struct model_frame *f, unsigned sample)
{
    const struct prism_mod_send *send = &p->send[k][0];
    float previous = v->previous[send->source];
    float phase = 0.0f + previous * send->phase;
    if (!p->xmod_osc[k])
        return phase_carrier(&v->osc[k], f, phase, 0);
    float pitch = bounded(0.0f + previous * send->pitch, -1.0f, 1.0f);
    float factor = 1.0f + pitch * (0.693147f + pitch * (0.240227f + pitch * 0.055504f));
    return xmod_voice_sample(v, p, k, f, sample, bounded(phase, -0.5f, 0.5f) * f->pm_scale, factor);
}
#endif

/* One loop body keeps arithmetic and state updates identical across routes. */
static inline __attribute__((always_inline)) unsigned render_general(
    struct prism_voice *v, const struct prism_render_params *p, struct model_frame *f,
    struct prism_filter *filter, struct filter_ramp *ramp, unsigned dynamic, unsigned sliding,
    float pitch, float tuning, float note, int gliding, float *mix, float *right,
    float *mod, unsigned frames, struct prism_profile *profile, enum prism_block_path path, unsigned delay_paths
#ifdef PRISM_M84_TRIAL
    , unsigned phase_only, int pair_sends
#endif
)
{
    uint32_t (*clock)(void) = profile ? profile->clock : 0;
    unsigned filter_count = path == PRISM_BLOCK_DELAY || p->route == PRISM_SINGLE ? 1u : 2u;
    struct string_run strings[PRISM_OSCS];
    struct comb_run comb;
    if (path == PRISM_BLOCK_DELAY) {
        for (unsigned k = 0; k < PRISM_OSCS; k++)
            if (delay_paths & (1u << k))
                strings[k] = string_run_begin(&v->osc[k], &f[k]);
        if (delay_paths & DELAY_COMB)
            comb = comb_run_begin(&v->filters[0], &filter[0]);
    }
    static const unsigned pairs[][2] = {{0, 1}, {1, 2}, {0, 2}, {3, 0}};
    unsigned char oscillators[PRISM_OSCS];
    unsigned oscillator_count = 0;
    if (path && path != PRISM_BLOCK_MIXED)
        for (unsigned k = 0; k < PRISM_OSCS; k++)
            if (p->enabled & (1u << k))
                oscillators[oscillator_count++] = (unsigned char)k;
#if PRISM_TRIAL_TRIPLE_FM
    float fm_high[PRISM_OSCS];
    if (path == PRISM_BLOCK_TRIPLE_FM)
        for (unsigned k = 0; k < PRISM_OSCS; k++)
            fm_high[k] = bounded((0.20f - f[k].dt) * 9.0f, 0.0f, 1.0f);
#endif
    unsigned osc_end = !path || path == PRISM_BLOCK_MIXED ? PRISM_OSCS : oscillator_count;
    int general_route = !path || path == PRISM_BLOCK_MIXED;
    int route = path == PRISM_BLOCK_DELAY ? PRISM_SINGLE
        : path == PRISM_BLOCK_SERIAL_PM ? PRISM_SERIAL : p->route;
    float parallel_mix = route == PRISM_BLEND ? p->mix : 0.5f;
    const unsigned *ring_pair = pairs[p->ring_pair];
    float sub_step = pitch * p->sub_step;
    float sub_inv = path && (p->enabled & 8u) ? 1.0f / sub_step : 0.0f;
    float sub_width = path && (p->enabled & 8u)
        ? bounded(p->sub_width, sub_step, 1.0f - sub_step) : 0.0f;
    int steady = !v->velocity_frames && !p->amp_adsr.extended && v->stage == PRISM_SUSTAIN && v->env == p->sustain;
    struct velocity_amp amp;
    int velocity_only = !v->velocity_frames && prepare_velocity_amp(&amp, v, &p->amp_adsr);
    if (velocity_only && v->stage != PRISM_RELEASE && v->amp_env.stage == PRISM_SUSTAIN) {
        /* A live sustain or velocity edit still takes effect after filtering the first sample. */
        float output = p->amp_adsr.sustain * amp.gain;
        steady = v->amp_env.value == p->amp_adsr.sustain && v->amp_env.output == output && v->env == output;
    }
    float amplitude = v->env * v->velocity * v->group_gain;
#if PRISM_TRIAL_LOCAL_PAN
    const float pan_l = v->pan_l, pan_r = v->pan_r;
#endif
    int noise_on = p->noise_level > 0.0f || (p->source_mask & (1u << PRISM_SRC_NOISE));
    int ring_on = p->ring_level > 0.0f || (p->source_mask & (1u << PRISM_SRC_RING));
    if (p->filter_env)
        prism_contour_gate(&v->filter_env, 0, v->stage != PRISM_RELEASE && v->stage != PRISM_IDLE);
    /* Enabled sources overwrite their entries every sample. Disabled entries stay zero. */
    float source[PRISM_SOURCES] = {0};
    float tail = v->tail;
#if PRISM_PERF_DIODE
    int diode_pair = route == PRISM_STEREO && !sliding &&
        filter[0].model == PRISM_DIODE && filter[1].model == PRISM_BIQUAD && filter[1].mode == 0;
    struct diode_run diode;
    if (diode_pair)
        diode = diode_begin(&filter[0], v->filters[0].z);
#endif
#if PRISM_PERF_MIXED
    int single_sends = path == PRISM_BLOCK_MIXED && !p->pm_options &&
        p->mod_osc[0] == 1u && p->mod_osc[1] == 1u && p->mod_osc[2] == 1u;
#endif
#ifdef PRISM_M8_FILTER_RAMP
    struct filter_ramp env_ramp = {0};
    int smooth_env = route == PRISM_SINGLE && (dynamic & 1u) &&
        filter[0].env_amt != 0.0f && !filter[0].fm_src && !filter[0].drift &&
        (filter[0].model == PRISM_MOOG || filter[0].model == PRISM_BIQUAD);
#endif
    unsigned i = 0;
    for (; i < frames; i++) {
        if (v->velocity_frames)
            v->velocity = --v->velocity_frames ? v->velocity + v->velocity_step : v->velocity_target;
        if (v->stage == PRISM_IDLE && tail == 0.0f)
            break;
        float signal = 0.0f, signal_r = 0.0f;
        if (v->stage != PRISM_IDLE) {
            int sample_profile = clock && (i & 31u) == 15u;
            uint32_t mark = sample_profile ? clock() : 0;
            if (!path && gliding && i && !(i & 15u)) {
                note = glide_pitch(v, p, 16u);
                pitch = tuning * pitch_ratio((note - 69.0f) / 12.0f);
                for (unsigned k = 0; k < PRISM_OSCS; k++)
                    if (p->enabled & (1u << k))
                        voice_pitch(&f[k], v, p, k, pitch);
            }
#if PRISM_TRIAL_TRIPLE_FM
            if (path == PRISM_BLOCK_TRIPLE_FM) {
                for (unsigned k = 0; k < PRISM_OSCS; k++) {
                    struct prism_osc *osc = &v->osc[k];
                    float phase = osc->phase;
                    float y = fm_model_sample(&osc->state, &f[k], phase, fm_high[k], f[k].fm_step);
                    phase += f[k].dt;
                    osc->phase = phase >= 1.0f ? phase - 1.0f : phase;
                    signal += p->levels[k] * model_remove_dc(osc, y, 1);
                }
            } else
#endif
            for (unsigned osc = 0; osc < osc_end; osc++) {
                unsigned k = path && path != PRISM_BLOCK_MIXED ? oscillators[osc] : osc;
                if (path || (p->enabled & (1u << k))) {
                    float y = path == PRISM_BLOCK_DELAY && (delay_paths & (1u << k))
                        ? string_run_step(&strings[k]) :
#ifdef PRISM_M84_TRIAL
                        (phase_only & (1u << k)) ? phase_only_oscillator(v, k, p, &f[k], pair_sends) :
#endif
#if PRISM_PERF_MIXED
                        single_sends && !sample_profile ? mixed_single_send(v, p, k, &f[k], i) :
#endif
                        p->mod_osc[k] && path != PRISM_BLOCK_PAIR
                        ? ((path == PRISM_BLOCK_SERIAL_PM || path == PRISM_BLOCK_PARALLEL_PM) && !sample_profile
                            ? phase_oscillator(v, p, k, &f[k], path == PRISM_BLOCK_PARALLEL_PM)
                            : coupled_oscillator(v, p, k, &f[k], i, sample_profile ? profile : 0))
                        : render_model_sample(&v->osc[k], &f[k], 0.0f, !path);
                    source[PRISM_SRC_OSC1 + k] = y;
                    signal += p->levels[k] * y;
                }
            }
            if (p->enabled & 8u) {
                float dt = path ? sub_step : pitch * p->sub_step;
                source[PRISM_SRC_SUB] = wave_sample(p->sub_model ? PRISM_PULSE : PRISM_SINE, v->sub_phase, dt,
                    path ? sub_inv : 1.0f / dt, path ? sub_width : bounded(p->sub_width, dt, 1.0f - dt));
                v->sub_phase = wrap_turn(v->sub_phase + dt);
                signal += p->sub_level * source[PRISM_SRC_SUB];
            }
            if (noise_on) {
                float w = random_bipolar(&v->random);
                v->noise_state = fm_flush(v->noise_state * 0.98f + 0.10f * w);
                float color = p->noise_color < 0.0f ? v->noise_state : 0.5f * (w - v->noise_previous);
                source[PRISM_SRC_NOISE] = w + fm_fabsf(p->noise_color) * (color - w);
                signal += p->noise_level * source[PRISM_SRC_NOISE];
                v->noise_previous = w;
            }
            float dry = 1.0f, wet = 0.0f;
            if (ring_on) {
                float scale = p->ring_src
                    ? 1.0f + p->ring_mod * bounded(v->previous[p->ring_src], -1.0f, 1.0f) : 1.0f;
                source[PRISM_SRC_RING] = source[1u + ring_pair[0]] * source[1u + ring_pair[1]] * scale;
                if (p->ring_level > 0.0f) {
                    dry -= p->ring_mix;
                    wet = p->ring_level * p->ring_mix * source[PRISM_SRC_RING];
                    signal = signal * dry + wet;
                }
            }
            if (sample_profile) {
                uint32_t now = clock();
                profile->ticks[PRISM_OSC_TICKS] += now - mark;
                mark = now;
            }
            if (p->filter_env) {
                if (p->filter_adsr.extended)
                    prism_contour_advance(&v->filter_env, &p->filter_adsr, 1, v->note, v->velocity);
                else
                    contour_step(&v->filter_env, &p->filter_adsr);
            }
            if (dynamic && !(i & 15u)) {
                for (unsigned k = 0; k < filter_count; k++) {
                    const struct prism_filter *base = &p->filter[k];
                    if (dynamic & (1u << k)) {
                        int measure_fm = clock && base->fm_src && !(i & 31u);
                        uint32_t fm_start = measure_fm ? clock() : 0;
#ifdef PRISM_M8_FILTER_RAMP
                        struct prism_filter before;
                        if (smooth_env)
                            before = filter[k];
#endif
                        filter_update(&filter[k], &v->filters[k], base, v->pitch_note,
                            p->filter_env_source[k] >= 2 ? v->extra_env[p->filter_env_source[k] - 2]
                            : p->filter_env_source[k] ? v->env
                            : p->filter_adsr.extended ? v->filter_env.output : v->filter_env.value,
                            v->previous[base->fm_src], p->drift * v->drift[k]);
#ifdef PRISM_M8_FILTER_RAMP
                        if (smooth_env) {
                            unsigned length = frames - i < 16u ? frames - i : 16u;
                            float step = 1.0f / (float)length;
                            env_ramp.g[0] = (filter[k].g[0] - before.g[0]) * step;
                            env_ramp.pole = (filter[k].pole - before.pole) * step;
                            env_ramp.feedback_gain = (filter[k].feedback_gain - before.feedback_gain) * step;
                            filter[k].g[0] = before.g[0];
                            filter[k].pole = before.pole;
                            filter[k].feedback_gain = before.feedback_gain;
                        }
#endif
#if PRISM_PERF_DIODE
                        if (diode_pair && k == 0)
                            diode_retune(&diode, &filter[0]);
#endif
                        if (measure_fm) {
                            profile->filter_fm[k].ticks += clock() - fm_start;
                            profile->filter_fm[k].count++;
                        }
                    }
                }
            }
#ifdef PRISM_M8_FILTER_RAMP
            if (smooth_env) {
                filter[0].g[0] += env_ramp.g[0];
                filter[0].pole += env_ramp.pole;
                filter[0].feedback_gain += env_ramp.feedback_gain;
            }
#endif
            if (sliding)
                for (unsigned k = 0; k < filter_count; k++)
                    if (sliding & (1u << k))
                        filter_ramp_step(&filter[k], &ramp[k]);
            if (route == PRISM_SINGLE) {
                signal = signal_r = path == PRISM_BLOCK_DELAY && (delay_paths & DELAY_COMB)
                    ? comb_run_step(&comb, signal) : filter_sample(&v->filters[0], &filter[0], signal);
                source[PRISM_SRC_F1] = signal;
            } else {
                float first = signal, second = signal;
                if (general_route && route == PRISM_SPLIT) {
                    first = dry * (p->levels[0] * source[PRISM_SRC_OSC1] + p->sub_level * source[PRISM_SRC_SUB]);
                    second = signal - first;
                }
#if PRISM_PERF_DIODE
                if (diode_pair) {
                    first = diode_run_step(&diode, first);
                    float low;
                    svf_step(second, v->filters[1].z, filter[1].g[0], filter[1].q, filter[1].pole, &low);
                    second = low;
                } else
#endif
                {
                    first = filter_sample(&v->filters[0], &filter[0], first);
                    if (path == PRISM_BLOCK_SERIAL_PM || (general_route && route >= PRISM_SERIAL4 && route <= PRISM_SERIAL))
                        second = first;
                    second = filter_sample(&v->filters[1], &filter[1], second);
                }
                source[PRISM_SRC_F1] = first;
                source[PRISM_SRC_F2] = second;
                if (path != PRISM_BLOCK_SERIAL_PM && route == PRISM_STEREO) {
                    signal = first;
                    signal_r = second;
                } else {
                    signal = signal_r = path == PRISM_BLOCK_SERIAL_PM || (general_route && route <= PRISM_SERIAL) ? second
                        : first + (second - first) * parallel_mix;
                }
            }
            /* Commit feedback after all destinations read the previous frame. */
            if (path == PRISM_BLOCK_MIXED) {
                for (unsigned k = PRISM_SRC_OSC1; k <= PRISM_SRC_OSC3; k++)
                    v->previous[k] = source[k];
            } else if (path != PRISM_BLOCK_PAIR && p->coupled) {
                for (unsigned k = 1; k < PRISM_SOURCES; k++)
                    v->previous[k] = source[k];
            }
            if (sample_profile) {
                uint32_t now = clock();
                profile->ticks[PRISM_FILTER_TICKS] += now - mark;
                mark = now;
            }
            if (!steady) {
                if (velocity_only)
                    velocity_amp_step(v, p, &amp);
                else
                    amp_step(v, p);
                amplitude = v->env * v->velocity * v->group_gain;
            }
            signal *= amplitude;
            signal_r *= amplitude;
            if (mod)
                mod[i] += source[p->global_source] * amplitude;
            if (sample_profile) {
                profile->ticks[PRISM_AMP_TICKS] += clock() - mark;
                profile->samples++;
            }
        }
        v->last = 0.5f * (signal + signal_r) + tail;
#if PRISM_TRIAL_LOCAL_PAN
        mix[i] += right ? (signal + tail) * pan_l : v->last;
        if (right)
            right[i] += (signal_r + tail) * pan_r;
#else
        mix[i] += right ? (signal + tail) * v->pan_l : v->last;
        if (right)
            right[i] += (signal_r + tail) * v->pan_r;
#endif
        if (tail != 0.0f) {
            tail *= 0.99f;
            if (fm_fabsf(tail) < 1.0e-5f)
                tail = 0.0f;
        }
    }
    if (path == PRISM_BLOCK_DELAY) {
        for (unsigned k = 0; k < PRISM_OSCS; k++)
            if (delay_paths & (1u << k))
                string_run_end(&v->osc[k], &strings[k]);
        if (delay_paths & DELAY_COMB)
            comb_run_end(&v->filters[0], &comb);
    }
    if (path == PRISM_BLOCK_MIXED && i)
        for (unsigned k = PRISM_SRC_SUB; k < PRISM_SOURCES; k++)
            v->previous[k] = source[k];
#if PRISM_PERF_DIODE
    if (diode_pair)
        for (unsigned k = 0; k < 4; k++)
            v->filters[0].z[k] = diode.z[k];
#endif
    v->tail = tail;
    return i;
}

static __attribute__((noinline)) unsigned render_serial_pm(
    struct prism_voice *v, const struct prism_render_params *p, struct model_frame *f,
    struct prism_filter *filter, struct filter_ramp *ramp, unsigned dynamic, unsigned sliding,
    float pitch, float *mix, float *right, unsigned frames, struct prism_profile *profile)
{
    return render_general(v, p, f, filter, ramp, dynamic, sliding, pitch, 0.0f, 0.0f, 0,
                          mix, right, 0, frames, profile, PRISM_BLOCK_SERIAL_PM, 0
#ifdef PRISM_M84_TRIAL
                          , 0, 0
#endif
    );
}

static __attribute__((noinline)) unsigned render_filter_pair(
    struct prism_voice *v, const struct prism_render_params *p, struct model_frame *f,
    struct prism_filter *filter, struct filter_ramp *ramp, unsigned dynamic, unsigned sliding,
    float pitch, float *mix, float *right, unsigned frames, struct prism_profile *profile)
{
    return render_general(v, p, f, filter, ramp, dynamic, sliding, pitch, 0.0f, 0.0f, 0,
                          mix, right, 0, frames, profile, PRISM_BLOCK_PAIR, 0
#ifdef PRISM_M84_TRIAL
                          , 0, 0
#endif
    );
}

static __attribute__((noinline)) unsigned render_parallel_pm(
    struct prism_voice *v, const struct prism_render_params *p, struct model_frame *f,
    struct prism_filter *filter, struct filter_ramp *ramp, unsigned dynamic, unsigned sliding,
    float pitch, float *mix, float *right, unsigned frames, struct prism_profile *profile)
{
    return render_general(v, p, f, filter, ramp, dynamic, sliding, pitch, 0.0f, 0.0f, 0,
                          mix, right, 0, frames, profile, PRISM_BLOCK_PARALLEL_PM, 0
#ifdef PRISM_M84_TRIAL
                          , 0, 0
#endif
    );
}


#if PRISM_TRIAL_TRIPLE_FM
static __attribute__((noinline)) unsigned render_triple_fm(
    struct prism_voice *v, const struct prism_render_params *p, struct model_frame *f,
    struct prism_filter *filter, struct filter_ramp *ramp, unsigned dynamic, unsigned sliding,
    float pitch, float *left, float *right, unsigned frames, struct prism_profile *profile)
{
    return render_general(v, p, f, filter, ramp, dynamic, sliding, pitch, 0.0f, 0.0f, 0,
                          left, right, 0, frames, profile, PRISM_BLOCK_TRIPLE_FM, 0
#ifdef PRISM_M84_TRIAL
                          , 0, 0
#endif
    );
}
#endif

static __attribute__((noinline)) unsigned render_delay_single(
    struct prism_voice *v, const struct prism_render_params *p, struct model_frame *f,
    struct prism_filter *filter, struct filter_ramp *ramp, unsigned dynamic, unsigned sliding,
    float pitch, float *mix, float *right, unsigned frames, struct prism_profile *profile, unsigned paths)
{
#if PRISM_TRIAL_TRIPLE_STRING
    if (paths == 7u && p->enabled == 7u && !p->noise_level && !p->ring_level)
        return render_general(v, p, f, filter, ramp, dynamic, sliding, pitch, 0.0f, 0.0f, 0,
                              mix, right, 0, frames, profile, PRISM_BLOCK_DELAY, 7u
#ifdef PRISM_M84_TRIAL
                              , 0, 0
#endif
        );
#endif
    return render_general(v, p, f, filter, ramp, dynamic, sliding, pitch, 0.0f, 0.0f, 0,
                          mix, right, 0, frames, profile, PRISM_BLOCK_DELAY, paths
#ifdef PRISM_M84_TRIAL
                          , 0, 0
#endif
    );
}

#if PRISM_PERF_MIXED
static __attribute__((noinline)) unsigned render_mixed(
    struct prism_voice *v, const struct prism_render_params *p, struct model_frame *f,
    struct prism_filter *filter, struct filter_ramp *ramp, unsigned dynamic, unsigned sliding,
    float pitch, float *left, float *right, unsigned frames, struct prism_profile *profile)
{
    return render_general(v, p, f, filter, ramp, dynamic, sliding, pitch, 0.0f, 0.0f, 0,
                          left, right, 0, frames, profile, PRISM_BLOCK_MIXED, 0
#ifdef PRISM_M84_TRIAL
                          , 0, 0
#endif
    );
}
#endif
