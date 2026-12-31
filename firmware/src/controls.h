/* SPDX-License-Identifier: GPL-3.0-only */
#pragma once

static int bend_cents(unsigned wheel, int down, int up)
{
    if (wheel < 8192u)
        return ((8192 - (int)wheel) * down * 100 - 4096) / 8192;
    return (((int)wheel - 8192) * up * 100 + 4095) / 8191;
}

static struct prism_controls decode_controls(const int32_t *values, unsigned bend)
{
    static const enum prism_wave models[] = {PRISM_SINE, PRISM_TRI, PRISM_SAW, PRISM_PULSE,
        PRISM_HYBRID, PRISM_FORMANT, PRISM_KS, PRISM_FM, PRISM_RECT_SINE,
        PRISM_OCTAVE_COLOR, PRISM_CHIP_STEPS, PRISM_SKEW_TRI, PRISM_CZ_BEND,
        PRISM_FEEDBACK, PRISM_PULSE_DIV, PRISM_GRAIN_SWARM};
    static const uint16_t osc_params[PRISM_OSCS][12] = {
        {PARAM_OSC1_MODEL, PARAM_OSC1_COARSE, PARAM_OSC1_FINE, PARAM_OSC1_LEVEL, PARAM_OSC1_WIDTH,
            PARAM_OSC1_P1, PARAM_OSC1_P2, PARAM_OSC1_P3, PARAM_OSC1_DRIFT,
            PARAM_OSC1_KEYFOLLOW, PARAM_OSC1_PHASE, PARAM_OSC1_RESET},
        {PARAM_OSC2_MODEL, PARAM_OSC2_COARSE, PARAM_OSC2_FINE, PARAM_OSC2_LEVEL, PARAM_OSC2_WIDTH,
            PARAM_OSC2_P1, PARAM_OSC2_P2, PARAM_OSC2_P3, PARAM_OSC2_DRIFT,
            PARAM_OSC2_KEYFOLLOW, PARAM_OSC2_PHASE, PARAM_OSC2_RESET},
        {PARAM_OSC3_MODEL, PARAM_OSC3_COARSE, PARAM_OSC3_FINE, PARAM_OSC3_LEVEL, PARAM_OSC3_WIDTH,
            PARAM_OSC3_P1, PARAM_OSC3_P2, PARAM_OSC3_P3, PARAM_OSC3_DRIFT,
            PARAM_OSC3_KEYFOLLOW, PARAM_OSC3_PHASE, PARAM_OSC3_RESET},
    };
    struct prism_controls c = {
        .half_rate = values[PARAM_GLOBAL_RATE], .economy = values[PARAM_GLOBAL_QUALITY],
        .pm_options = values[PARAM_GLOBAL_PM_PERF], .fast_clip = values[PARAM_GLOBAL_ADAA],
        .tune = values[PARAM_TUNE] + values[PARAM_GLOBAL_TUNE] + 1200 * values[PARAM_VOICE_OCTAVE]
            + bend_cents(bend, values[PARAM_BEND_DOWN], values[PARAM_BEND_UP]),
        .attack = values[PARAM_ATTACK], .decay = values[PARAM_DECAY],
        .sustain = values[PARAM_SUSTAIN], .release = values[PARAM_RELEASE],
        .cutoff = values[PARAM_CUTOFF], .resonance = values[PARAM_RESONANCE],
        .drive = values[PARAM_DRIVE], .filter_mode = values[PARAM_FILTER_MODE],
        .sub_model = values[PARAM_SUB_MODEL], .sub_octave = values[PARAM_SUB_OCTAVE],
        .sub_level = values[PARAM_SUB_LEVEL], .sub_width = values[PARAM_SUB_WIDTH],
        .noise_level = values[PARAM_NOISE_LEVEL], .noise_color = values[PARAM_NOISE_COLOR],
        .ring_pair = values[PARAM_RING_PAIR], .ring_level = values[PARAM_RING_LEVEL], .ring_mix = values[PARAM_RING_MIX],
        .unison = values[PARAM_UNISON], .detune = values[PARAM_DETUNE], .spread = values[PARAM_SPREAD], .uni_phase = values[PARAM_UNI_PHASE],
        .glide_ms = values[PARAM_GLIDE_MS], .glide_mode = values[PARAM_GLIDE_MODE],
        .glide_type = values[PARAM_GLIDE_TYPE], .glide_curve = values[PARAM_GLIDE_CURVE],
        .drift = values[PARAM_DRIFT], .drift_rate = values[PARAM_DRIFT_RATE], .age = values[PARAM_AGE],
        .velocity_flatten = 100 - values[PARAM_VEL_SENS],
        .voice_mode = values[PARAM_VOICE_MODE], .steal = values[PARAM_STEAL], .limit = values[PARAM_POLY],
    };
    static const uint16_t evo_variant[] = {PARAM_OSC1_EVO_TABLE, PARAM_OSC2_EVO_TABLE, PARAM_OSC3_EVO_TABLE};
    for (unsigned i = 0; i < PRISM_OSCS; i++) {
        const uint16_t *params = osc_params[i];
        c.osc[i].wave = models[values[params[0]]];
        if (c.osc[i].wave == PRISM_MORPH && values[evo_variant[i]])
            c.osc[i].wave = PRISM_SPECTRAL;
        c.osc[i].coarse = values[params[1]];
        c.osc[i].fine = values[params[2]];
        c.osc[i].level = values[params[3]];
        c.osc[i].width = values[params[4]];
        c.osc[i].p1 = values[params[5]];
        c.osc[i].p2 = values[params[6]];
        c.osc[i].p3 = values[params[7]];
        c.osc[i].drift = values[params[8]];
        c.osc[i].key_loss = 100 - values[params[9]];
        c.osc[i].phase = values[params[10]];
        c.osc[i].reset = values[params[11]];
    }
    c.filter[0] = (struct prism_filter_control){
        .model = values[PARAM_F1_MODEL], .drift = values[PARAM_F1_DRIFT],
        .key = values[PARAM_F1_KEY],
        .env_amt = values[PARAM_F1_ENV],
        .fm_src = values[PARAM_F1_FM_SRC],
        .fm_amt = values[PARAM_F1_FM_AMT],
        .shape = values[PARAM_F1_SHAPE],
        .shift = values[PARAM_F1_SHIFT],
        .env_source = values[PARAM_F1_ENV_SRC],
    };
    c.filter[1] = (struct prism_filter_control){
        .model = values[PARAM_F2_MODEL], .drift = values[PARAM_F2_DRIFT],
        .key = values[PARAM_F2_KEY],
        .env_amt = values[PARAM_F2_ENV],
        .fm_src = values[PARAM_F2_FM_SRC],
        .fm_amt = values[PARAM_F2_FM_AMT],
        .shape = values[PARAM_F2_SHAPE],
        .shift = values[PARAM_F2_SHIFT],
        .env_source = values[PARAM_F2_ENV_SRC],
        .cutoff = values[PARAM_F2_CUTOFF],
        .resonance = values[PARAM_F2_RESONANCE],
        .drive = values[PARAM_F2_DRIVE],
        .mode = values[PARAM_F2_MODE],
    };
    c.filter[2] = (struct prism_filter_control){
        .model = values[PARAM_F3_MODEL], .drift = values[PARAM_F3_DRIFT],
        .key = values[PARAM_F3_KEY],
        .env_amt = values[PARAM_F3_ENV],
        .fm_src = values[PARAM_F3_FM_SRC],
        .fm_amt = values[PARAM_F3_FM_AMT],
        .shape = values[PARAM_F3_SHAPE],
        .shift = values[PARAM_F3_SHIFT],
        .cutoff = values[PARAM_F3_CUTOFF],
        .resonance = values[PARAM_F3_RESONANCE],
        .drive = values[PARAM_F3_DRIVE],
        .mode = values[PARAM_F3_MODE],
    };
    c.route = values[PARAM_FILTER_ROUTE];
    c.filter_mix = values[PARAM_FILTER_MIX];
    c.filter_link = values[PARAM_FILTER_LINK];
    c.f3_on = values[PARAM_F3_ENABLE];
    c.env5_trigger = values[PARAM_ENV5_TRIGGER];
    c.env5_key = values[PARAM_ENV5_KEY];
    c.dist_type = values[PARAM_DIST_TYPE];
    c.dist_amount = values[PARAM_DIST_INTENSITY];
    c.dist_boost = values[PARAM_DIST_BOOST];
    c.dist_mix = values[PARAM_DIST_MIX];
    c.dist_shape = values[PARAM_DIST_SHAPE];
    c.ring_src = values[PARAM_RING_MOD_SRC];
    c.ring_mod = values[PARAM_RING_MOD_AMT];
    c.filter_adsr[0] = values[PARAM_FENV_ATTACK];
    c.filter_adsr[1] = values[PARAM_FENV_DECAY];
    c.filter_adsr[2] = values[PARAM_FENV_SUSTAIN];
    c.filter_adsr[3] = values[PARAM_FENV_RELEASE];
    c.env5_adsr[0] = values[PARAM_ENV5_ATTACK];
    c.env5_adsr[1] = values[PARAM_ENV5_DECAY];
    c.env5_adsr[2] = values[PARAM_ENV5_SUSTAIN];
    c.env5_adsr[3] = values[PARAM_ENV5_RELEASE];
    static const uint16_t fm_amount[PRISM_OSCS][PRISM_OSCS] = {
        {PARAM_FM_1_1, PARAM_FM_2_1, PARAM_FM_3_1},
        {PARAM_FM_1_2, PARAM_FM_2_2, PARAM_FM_3_2},
        {PARAM_FM_1_3, PARAM_FM_2_3, PARAM_FM_3_3},
    };
    static const uint16_t fm_type[PRISM_OSCS][PRISM_OSCS] = {
        {PARAM_FM_TYPE_1_1, PARAM_FM_TYPE_2_1, PARAM_FM_TYPE_3_1},
        {PARAM_FM_TYPE_1_2, PARAM_FM_TYPE_2_2, PARAM_FM_TYPE_3_2},
        {PARAM_FM_TYPE_1_3, PARAM_FM_TYPE_2_3, PARAM_FM_TYPE_3_3},
    };
    static const uint16_t aux[PRISM_OSCS][3] = {
        {PARAM_FM_AUX_SRC_1, PARAM_FM_AUX_AMT_1, PARAM_FM_AUX_TYPE_1},
        {PARAM_FM_AUX_SRC_2, PARAM_FM_AUX_AMT_2, PARAM_FM_AUX_TYPE_2},
        {PARAM_FM_AUX_SRC_3, PARAM_FM_AUX_AMT_3, PARAM_FM_AUX_TYPE_3},
    };
    static const int aux_sources[] = {PRISM_OFF, PRISM_SRC_SUB, PRISM_SRC_NOISE, PRISM_SRC_RING};
    for (unsigned i = 0; i < PRISM_OSCS; i++) {
        for (unsigned j = 0; j < PRISM_OSCS; j++) {
            c.fm_amount[i][j] = values[fm_amount[i][j]];
            c.fm_type[i][j] = values[fm_type[i][j]];
        }
        c.aux_source[i] = aux_sources[values[aux[i][0]]];
        c.aux_amount[i] = values[aux[i][1]];
        c.aux_type[i] = values[aux[i][2]];
    }
    static const uint16_t envelope[3][9] = {
        {PARAM_AMP_DELAY, PARAM_AMP_HOLD, PARAM_AMP_VEL, PARAM_AMP_KEY, PARAM_AMP_SLOPE_A, PARAM_AMP_SLOPE_D, PARAM_AMP_SLOPE_R, PARAM_AMP_LOOP, PARAM_AMP_RETRIG},
        {PARAM_FENV_DELAY, PARAM_FENV_HOLD, PARAM_FENV_VEL, PARAM_FENV_KEY, PARAM_FENV_SLOPE_A, PARAM_FENV_SLOPE_D, PARAM_FENV_SLOPE_R, PARAM_FENV_LOOP, PARAM_FENV_RETRIG},
        {PARAM_ENV5_DELAY, PARAM_ENV5_HOLD, PARAM_ENV5_VEL, PARAM_ENV5_TIME_KEY, PARAM_ENV5_SLOPE_A, PARAM_ENV5_SLOPE_D, PARAM_ENV5_SLOPE_R, PARAM_ENV5_LOOP, PARAM_ENV5_RETRIG},
    };
    for (unsigned i = 0; i < 3; i++) {
        const uint16_t *e = envelope[i];
        c.envelope[i] = (struct prism_envelope_control){values[e[0]],values[e[1]],values[e[2]],values[e[3]],
            {values[e[4]],values[e[5]],values[e[6]]},values[e[7]],values[e[8]]};
    }
    return c;
}
