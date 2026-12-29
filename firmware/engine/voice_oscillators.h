/* SPDX-License-Identifier: GPL-3.0-only */
static inline float model_remove_dc(struct prism_osc *osc, float sample, int track)
{
    if (track)
        osc->dc = fm_flush(osc->dc + (sample - osc->dc) * 0.0015f);
    else if (osc->dc != 0.0f)
        osc->dc = fm_fabsf(osc->dc) > 1.0e-5f ? osc->dc * 0.9985f : 0.0f;
    return sample - osc->dc;
}

static inline int model_tracks_dc(enum prism_wave wave)
{
    return wave >= PRISM_FM &&
        (wave < PRISM_RECT_SINE || wave == PRISM_CZ_BEND || wave == PRISM_GRAIN_SWARM);
}

static inline __attribute__((always_inline)) float render_model_sample(
    struct prism_osc *osc, struct model_frame *f, float offset, int transitions)
{
    f->offset = offset;
    f->phase = offset == 0.0f ? osc->phase : wrap_turn(osc->phase + offset);
    float sample = model_sample(&osc->state, osc->wave, f);
    if (transitions && osc->fade) {
        float cross = (float)(FADE_FRAMES - osc->fade + 1u) / (float)FADE_FRAMES;
        sample += cross * (model_sample(&osc->incoming, osc->next, f) - sample);
        if (!--osc->fade) {
            osc->wave = osc->next;
            osc->state = osc->incoming;
        }
    }
    float phase = osc->phase + f->dt;
    osc->phase = phase >= 1.0f ? phase - 1.0f : phase;
    return model_remove_dc(osc, sample, model_tracks_dc(osc->wave) ||
                           (transitions && osc->fade && model_tracks_dc(osc->next)));
}

static inline float model_oscillator(struct prism_osc *osc, struct model_frame *f, float offset)
{
    return render_model_sample(osc, f, offset, 1);
}

struct prism_delay_window prism_string_window(const struct prism_voice *voice,
                                                const struct prism_render_params *p, unsigned k)
{
    if (voice->stage == PRISM_IDLE || !(p->enabled & (1u << k)))
        return (struct prism_delay_window){0};
    const struct prism_osc *osc = &voice->osc[k];
    if (osc->wave == PRISM_KS)
        return (struct prism_delay_window){osc->state.string, osc->state.string_head, PRISM_STRING};
    if (osc->fade && osc->next == PRISM_KS)
        return (struct prism_delay_window){osc->incoming.string, osc->incoming.string_head, PRISM_STRING};
    if (!osc->fade && p->waves[k] == PRISM_KS)
        return (struct prism_delay_window){osc->state.string, 0, PRISM_STRING};
    return (struct prism_delay_window){0};
}

struct prism_delay_window prism_comb_window(const struct prism_voice *voice,
                                             const struct prism_render_params *p, unsigned k)
{
    if (voice->stage == PRISM_IDLE || (k == 1 && p->route == PRISM_SINGLE) ||
        p->filter[k].model != PRISM_COMB_FILTER)
        return (struct prism_delay_window){0};
    const struct prism_filter_state *s = &voice->filters[k];
    return (struct prism_delay_window){s->delay, s->model_tag == PRISM_COMB_FILTER + 1u ? s->head : 0u, PRISM_COMB};
}

static int uses_model(const struct prism_voice *voice, const struct prism_render_params *p,
                      unsigned k, enum prism_wave wave)
{
    const struct prism_osc *osc = &voice->osc[k];
    return p->waves[k] == wave || osc->wave == wave || (osc->fade && osc->next == wave);
}

static void voice_pitch(struct model_frame *f, const struct prism_voice *v, const struct prism_render_params *p,
                        unsigned k, float pitch)
{
    float drift = p->drift * p->osc_drift[k] * v->drift[k]
        + p->age * ((float)(v->age % 17u) * (1.0f / 8.0f) - 1.0f);
    float offset = drift / 1200.0f - p->key_loss[k] * (v->pitch_note - 69.0f) / 12.0f;
    float dt = bounded(pitch * p->steps[k] * pitch_ratio(offset), 0.000001f, 0.45f);
    f->dt = dt;
    if (p->mod_osc[k])
        f->pm_scale = bounded((0.23f - dt) * 5.0f, 0.0f, 1.0f);
    f->inv = 1.0f / dt;
    f->width = bounded(p->widths[k], dt, 1.0f - dt);
    /* XMOD's bounded cubic can nearly double the instantaneous phase step. */
    float upper_dt = dt * (p->xmod_osc[k] ? 2.0f : 1.0f);
    if (uses_model(v, p, k, PRISM_RECT_SINE))
        f->rect_mix = bounded((0.31f - upper_dt) * 9.0f, 0.0f, 1.0f);
    if (uses_model(v, p, k, PRISM_OCTAVE_COLOR)) {
        float even = f->p1 * (1.0f - f->p2) * bounded((0.46f - 2.0f * upper_dt) * 12.5f, 0.0f, 1.0f);
        float odd = f->p1 * f->p2 * bounded((0.46f - 3.0f * upper_dt) * 12.5f, 0.0f, 1.0f);
        f->octave[0] = 1.0f - even - odd + 3.0f * odd;
        f->octave[1] = even;
        f->octave[2] = -4.0f * odd;
    }
    if (uses_model(v, p, k, PRISM_CHIP_STEPS)) {
        unsigned band = 0;
        while (band < 4u && upper_dt * (float)(2u << band) <= 0.44f)
            ++band;
        unsigned wave = f->p1 < 0.34f ? 0u : f->p1 < 0.67f ? 1u : 2u;
        f->chip = chip_tables[wave][band];
    }
    if (uses_model(v, p, k, PRISM_SKEW_TRI)) {
        float knee = 0.5f + (f->p1 - 0.5f) * 0.8f * bounded((0.20f - upper_dt) * 8.0f, 0.0f, 1.0f);
        f->skew[0] = knee;
        f->skew[1] = 2.0f / knee;
        f->skew[2] = 2.0f / (1.0f - knee);
    }
    if (uses_model(v, p, k, PRISM_PULSE_DIV)) {
        f->divider = f->p1 < 0.34f ? 0u : f->p1 < 0.67f ? 1u : 2u;
        float divided = upper_dt / (float)(f->divider + 2u);
        unsigned band = 0;
        while (band < 4u && divided * (float)(2u << band) <= 0.44f)
            ++band;
        f->divider_table = divider_tables[f->divider][band];
    }
    if (uses_model(v, p, k, PRISM_GRAIN_SWARM)) {
        float cycles = 2.0f + 10.0f * f->p1;
        f->grain_rate = cycles / (float)(PRISM_RATE >> p->half_rate);
        f->grain_width = 0.04f * cycles;
        f->grain_inv_width = 1.0f / f->grain_width;
    }
    if (uses_model(v, p, k, PRISM_CZ_BEND)) {
        float knee = 0.5f + (f->p2 - 0.5f) * 0.8f * f->p1 *
            bounded((0.17f - upper_dt) * 8.0f, 0.0f, 1.0f);
        f->cz[0] = knee;
        f->cz[1] = 0.5f / knee;
        f->cz[2] = 0.5f / (1.0f - knee);
    }
    if (uses_model(v, p, k, PRISM_KS))
        tune_string(f);
    if (uses_model(v, p, k, PRISM_FM)) {
        f->fm_step = bounded(dt * (0.5f + 7.5f * f->p1), 0.000001f, 0.44f);
        /* Budget upper FM sidebands under Nyquist, with room for feedback harmonics. */
        float margin = ((0.43f - dt) / f->fm_step - 1.0f) * (0.68f / FM_TWO_PI);
        f->fm_amount = f->p2 * bounded(margin, 0.0f, 0.64f);
    }
    if (uses_model(v, p, k, PRISM_SYNC)) {
        float high = bounded((0.20f - dt) * 9.0f, 0.0f, 1.0f);
        f->sync_ratio = bounded(1.0f + f->p1 * 6.0f * high, 1.0f, 0.44f * f->inv);
        f->sync_step = f->sync_ratio * dt;
        f->sync_inv = 1.0f / f->sync_step;
        f->sync_part = wrap_turn(f->sync_ratio);
        f->sync_sine = sine_turn(f->sync_part);
        f->sync_dc = (1.0f - fm_cosf(f->sync_part * FM_TWO_PI)) / (FM_TWO_PI * f->sync_ratio);
    }
    if (f->economy && uses_model(v, p, k, PRISM_SUPERSAW)) {
        unsigned band = 0;
        while (band < 7u && dt * 1.09f * (float)(2u << band) < 0.46f)
            band++;
        f->band = band;
#ifdef PRISM_M84_TRIAL
        f->animate = M84_OPT_ENABLED(OPT_ANIMATION) && !p->mod_osc[k];
        f->animation_step = phase_word(dt * (0.001f + 0.018f * f->p1));
        f->animation_depth = (uint32_t)(f->p1 * 6500000.0f);
#endif
        f->table_step[0] = phase_word(dt * (1.0f - 0.052f * f->p1));
        f->table_step[1] = phase_word(dt * (1.0f + 0.052f * f->p1));
    } else if (uses_model(v, p, k, PRISM_SUPERSAW)) {
#if PRISM_PERF_OSC
        f->saw_center_gain = 1.0f - 0.80f * f->p2;
#endif
        static const float spread[] = {-0.083f, -0.049f, -0.021f, 0.025f, 0.052f, 0.089f};
        for (unsigned i = 0; i < 6; i++) {
            f->saw_dt[i] = bounded(dt * (1.0f + f->p1 * spread[i]), 0.000001f, 0.45f);
            f->saw_inv[i] = 1.0f / f->saw_dt[i];
        }
    }
    if (f->economy && uses_model(v, p, k, PRISM_FORMANT)) {
        float hz = dt * (PRISM_RATE >> p->half_rate);
        unsigned octave = 0;
        while (octave < 8 && hz > (float)(32u << octave))
            octave++;
        float vowel = (0.65f * f->p1 + 0.35f * f->p2) * 6.999f;
        f->vowel = 8u * octave + (unsigned)vowel;
        f->vowel_blend = vowel - (float)(unsigned)vowel;
    } else if (uses_model(v, p, k, PRISM_FORMANT)) {
#if PRISM_PERF_FORMANT
        f->formant_active = 0;
#endif
        float harmonics[] = {(270.0f + 680.0f * f->p1) * f->inv / (PRISM_RATE >> p->half_rate),
                             (850.0f + 2050.0f * f->p2) * f->inv / (PRISM_RATE >> p->half_rate)};
        for (unsigned i = 0; i < 2; i++) {
            float h = bounded(harmonics[i], 1.0f, 128.0f);
            float k0 = fm_floorf(h);
            float gain = (h + 1.0f) * dt < 0.46f ? 0.32f : 0.0f;
            f->formant_h[i] = k0;
            f->formant_weight[i] = gain * (1.0f - (h - k0));
            f->formant_neighbor[i] = gain * (h - k0);
#if PRISM_PERF_FORMANT
            if (gain > 0.0f)
                f->formant_active |= 1u << i;
#endif
        }
    }

}

static void begin_model(struct prism_osc *osc, enum prism_wave wave)
{
    osc->next = wave;
    osc->fade = FADE_FRAMES;
    osc->incoming = (struct prism_model_state){.random = osc->state.random ^ 0x5069B31Du,
        .walk = osc->state.walk, .string = osc->state.string};
    if (wave == PRISM_SUPERSAW) {
        for (unsigned i = 0; i < 6; i++)
            osc->incoming.saw_phase[i] = wrap_turn(osc->phase + (float)i * (1.0f / 6.0f));
    } else if (wave == PRISM_KS) {
        osc->incoming.string_head = osc->incoming.string_fill = 0;
        osc->incoming.string_last = osc->incoming.string_ap = 0.0f;
    } else if (wave >= PRISM_WHITE && wave <= PRISM_BROWN) {
        osc->incoming.noise[0] = osc->incoming.noise[1] = osc->incoming.noise[2] = 0.0f;
    }
    osc->incoming.table_phase[0] = wave == PRISM_GRAIN_SWARM ? 0u : phase_word(wrap_turn(osc->phase + 0.25f));
    osc->incoming.table_phase[1] = phase_word(wrap_turn(osc->phase + 0.75f));
}

static inline float unrolled_pm_sum(const struct prism_voice *v,
                                   const struct prism_mod_send *sends, unsigned count)
{
    float phase = 0.0f;
    unsigned i = 0;
    for (; i + 1u < count; i += 2u) {
        phase += v->previous[sends[i].source] * sends[i].phase;
        phase += v->previous[sends[i + 1u].source] * sends[i + 1u].phase;
    }
    for (; i < count; i++)
        phase += v->previous[sends[i].source] * sends[i].phase;
    return phase;
}

static inline int pm_product(const struct prism_voice *v, const struct prism_mod_send *send, int depth)
{
    int prior = (int)(bounded(v->previous[send->source], -1.0f, 1.0f) * 32767.0f);
    return prior * depth;
}

static inline float integer_pm(struct model_frame *frame, const struct prism_voice *v,
                               const struct prism_mod_send *sends, unsigned k, unsigned count,
                               int unroll, struct prism_profile *profile)
{
    int phase = 0;
    unsigned i = 0;
    /* At most four sources contribute, with absolute depth at most 8192 each. */
    if (!profile && unroll)
        for (; i + 1u < count; i += 2u) {
            phase += pm_product(v, &sends[i], frame->pm_depth[i]);
            phase += pm_product(v, &sends[i + 1u], frame->pm_depth[i + 1u]);
        }
    for (; i < count; i++) {
        uint32_t mark = profile ? profile->clock() : 0;
        phase += pm_product(v, &sends[i], frame->pm_depth[i]);
        if (profile) {
            struct prism_tick_count *cell = &profile->coupled[0][k][sends[i].source - 1u];
            cell->ticks += profile->clock() - mark;
            cell->count++;
        }
    }
    int limit = frame->pm_limit;
    phase = phase < -limit ? -limit : phase > limit ? limit : phase;
    uint32_t word = frame->pm_phase + ((uint32_t)phase << 3);
    frame->pm_phase += frame->pm_step;
    return (float)sine_q15(word) * (1.0f / 32767.0f);
}

static inline float phase_carrier(struct prism_osc *osc, struct model_frame *frame,
                                 float phase, int transitions)
{
    phase = bounded(phase, -0.5f, 0.5f) * frame->pm_scale;
    if (frame->pm_step) {
        uint32_t offset = phase < 0.0f ? 0u - phase_word(-phase) : phase_word(phase);
        uint32_t word = frame->pm_phase + offset;
        frame->pm_phase += frame->pm_step;
        return pm_sine(word);
    }
    return render_model_sample(osc, frame, phase, transitions);
}

static inline float xmod_voice_sample(struct prism_voice *v, const struct prism_render_params *p,
                                     unsigned k, struct model_frame *frame, unsigned sample,
                                     float phase, float factor)
{
    struct prism_osc *osc = &v->osc[k];
    float step = bounded(frame->dt * factor, 0.000001f, 0.45f);
    if (osc->wave == PRISM_SINE && !osc->fade && osc->dc == 0.0f) {
        float out = sine_turn(osc->phase + phase);
        float next = osc->phase + step;
        osc->phase = next >= 1.0f ? next - 1.0f : next;
        return out;
    }

    enum prism_wave wave = osc->wave;
    if (!osc->fade && wave == PRISM_FORMANT && !frame->economy) {
        /* Only the alias check depends on the instantaneous pitch. */
        float at = phase == 0.0f ? osc->phase : wrap_turn(osc->phase + phase);
        float dt = frame->dt;
        frame->dt = step;
        frame->speed = factor;
        float out = full_formant(frame, at, 1);
        frame->dt = dt;
        frame->speed = 0.0f;
        float next = osc->phase + step;
        osc->phase = next >= 1.0f ? next - 1.0f : next;
        return model_remove_dc(osc, out, 1);
    }
    if (!osc->fade && wave == PRISM_FEEDBACK) {
        frame->offset = phase;
        frame->phase = phase == 0.0f ? osc->phase : wrap_turn(osc->phase + phase);
        struct prism_model_state *state = &osc->state;
        float high = bounded((0.20f - step) * 9.0f, 0.0f, 1.0f);
        float out = sine_turn(frame->phase + state->feedback * frame->p1 * high * 0.23f +
                              state->walk * frame->p2 * 0.12f);
        state->feedback = fm_flush(out * 0.70f + state->feedback * 0.30f);
        float next = osc->phase + step;
        osc->phase = next >= 1.0f ? next - 1.0f : next;
        return model_remove_dc(osc, out, 1);
    }
    if (!osc->fade && (wave >= PRISM_RECT_SINE && wave <= PRISM_GRAIN_SWARM)) {
        float dt = frame->dt, inv = frame->inv;
        frame->dt = step;
        if (wave == PRISM_SKEW_TRI)
            frame->inv = 1.0f / step;
        float result = render_model_sample(osc, frame, phase, 0);
        frame->dt = dt;
        frame->inv = inv;
        return result;
    }
    int basic = wave == PRISM_TRI || wave == PRISM_PULSE;
    int complex = wave == PRISM_FM || wave == PRISM_PD || wave == PRISM_FOLD;
    if (!osc->fade && (basic || complex)) {
        /* Settled models only need the fields their sample functions read. */
        float at = phase == 0.0f ? osc->phase : wrap_turn(osc->phase + phase);
        float out;
        if (basic) {
            float inv = 1.0f / step;
            out = wave == PRISM_TRI ? wave_sample(PRISM_TRI, at, step, inv, 0.0f)
                : wave_sample(PRISM_PULSE, at, step, inv, bounded(frame->width, step, 1.0f - step));
        } else {
            float high = bounded((0.20f - step) * 9.0f, 0.0f, 1.0f);
            if (wave == PRISM_FM) {
                float mod_step = bounded(frame->fm_step * factor, 0.0f, 0.45f);
                out = fm_model_sample(&osc->state, frame, at, high, mod_step);
            } else if (wave == PRISM_PD) {
                out = pd_model_sample(at, high, frame->p1, frame->p2, frame->p3);
            } else {
                float source = frame->p3 > 0.5f
                    ? wave_sample(PRISM_TRI, at, step, 1.0f / step, 0.0f) : sine_turn(at);
                out = fold_model_sample(frame, source, high);
            }
        }
        float next = osc->phase + step;
        osc->phase = next >= 1.0f ? next - 1.0f : next;
        return model_remove_dc(osc, out, complex);
    }

    /* Model fades use one fully retuned frame so both sides read their own fields. */
    float dt = frame->dt, inv = frame->inv, width = frame->width;
    float fm_step = frame->fm_step, sync_step = frame->sync_step, sync_inv = frame->sync_inv;
    frame->dt = step;
    if (osc->fade || wave != PRISM_SINE)
        frame->inv = 1.0f / frame->dt;
    frame->width = bounded(width, frame->dt, 1.0f - frame->dt);
    frame->speed = factor;
    frame->fm_step = bounded(fm_step * factor, 0.0f, 0.45f);
    frame->sync_step = bounded(sync_step * factor, 0.000001f, 0.45f);
    if (uses_model(v, p, k, PRISM_SYNC))
        frame->sync_inv = 1.0f / frame->sync_step;
    /* Retune the physical model's allpass at the slower filter FM cadence. */
    if (!(sample & 15u) && uses_model(v, p, k, PRISM_KS))
        tune_string(frame);
    float result = model_oscillator(osc, frame, phase);
    frame->dt = dt;
    frame->inv = inv;
    frame->width = width;
    frame->fm_step = fm_step;
    frame->sync_step = sync_step;
    frame->sync_inv = sync_inv;
    frame->speed = 0.0f;
    return result;
}

#ifdef PRISM_M8_PM_2X
static int m8_pm_target(const struct prism_render_params *p, unsigned k)
{
    return !p->half_rate && !p->pm_options && p->mod_osc[k] == 1 && !p->xmod_osc[k] &&
        p->send[k][0].source >= PRISM_SRC_OSC1 && p->send[k][0].source <= PRISM_SRC_OSC3 &&
        p->send[k][0].source != k + PRISM_SRC_OSC1 &&
        !p->mod_osc[p->send[k][0].source - PRISM_SRC_OSC1] &&
        fm_fabsf(p->send[k][0].phase) >= 0.25f && p->waves[k] == PRISM_SINE;
}
#endif

static float coupled_oscillator(struct prism_voice *v, const struct prism_render_params *p,
                                unsigned k, struct model_frame *frame, unsigned sample,
                                struct prism_profile *profile)
{
#ifndef PRISM_M8_PM_2X
    /* Standard phase-only sends have no pitch sum. Preserve source order
       and leave the measured, integer and oversampled paths intact. */
    if (!profile && !p->pm_options && !p->xmod_osc[k]) {
        const struct prism_mod_send *send = p->send[k];
        unsigned count = p->mod_osc[k];
        float offset = 0.0f + v->previous[send[0].source] * send[0].phase;
        for (unsigned i = 1; i < count; i++)
            offset += v->previous[send[i].source] * send[i].phase;
        return phase_carrier(&v->osc[k], frame, offset, 1);
    }
#endif
    if (p->pm_options && !p->xmod_osc[k]) {
        if (frame->pm_step && (p->pm_options & PRISM_PM_INTEGER))
            return integer_pm(frame, v, p->send[k], k, p->mod_osc[k], p->pm_options & PRISM_PM_UNROLL, profile);
        if (!profile && (p->pm_options & PRISM_PM_UNROLL))
            return phase_carrier(&v->osc[k], frame, unrolled_pm_sum(v, p->send[k], p->mod_osc[k]), 1);
    }
    float phase = 0.0f, pitch = 0.0f;
    for (unsigned i = 0; i < p->mod_osc[k]; i++) {
        const struct prism_mod_send *send = &p->send[k][i];
        uint32_t mark = profile ? profile->clock() : 0;
        float x = v->previous[send->source];
        phase += x * send->phase;
        pitch += x * send->pitch;
        if (profile) {
            struct prism_tick_count *cell = &profile->coupled[send->pitch != 0.0f][k][send->source - 1u];
            cell->ticks += profile->clock() - mark;
            cell->count++;
        }
    }
#ifdef PRISM_M8_PM_2X
    struct prism_osc *osc = &v->osc[k];
    if (m8_pm_target(p, k) && frame->pm_step) {
        float offset = bounded(phase, -0.5f, 0.5f) * frame->pm_scale;
        float previous = osc->oversample.initialized ? osc->last_pm : offset;
        float mid = 0.5f * (previous + offset);
        uint32_t mid_offset = mid < 0.0f ? 0u - phase_word(-mid) : phase_word(mid);
        float midpoint = pm_sine(frame->pm_phase - (frame->pm_step >> 1) + mid_offset);
        float endpoint = phase_carrier(osc, frame, phase, 1);
        osc->last_pm = offset;
        return halfband_pair(&osc->oversample, midpoint, endpoint);
    }
    osc->oversample.initialized = 0;
#endif
    if (!p->xmod_osc[k])
        return phase_carrier(&v->osc[k], frame, phase, 1);
    phase = bounded(phase, -0.5f, 0.5f) * frame->pm_scale;

    /* Approximate 2^x for |x| <= 1. Third order keeps the per-sample path bounded. */
    pitch = bounded(pitch, -1.0f, 1.0f);
    float factor = 1.0f + pitch * (0.693147f + pitch * (0.240227f + pitch * 0.055504f));
    return xmod_voice_sample(v, p, k, frame, sample, phase, factor);
}
