/* SPDX-License-Identifier: GPL-3.0-only */

static struct prism_fx_config decode_fx(const int32_t *v, const int32_t *values, uint32_t midi_clock)
{
    static const unsigned options[] = {0, PRISM_FX_BLOCK_LFO, PRISM_FX_LITE,
        PRISM_FX_LITE | PRISM_FX_MERGE_COMP, PRISM_FX_MERGE_COMP};
    struct prism_fx_config p = {.options = options[v[PARAM_GLOBAL_FX_PERF]]};
    if (v[PARAM_CHORUS_MIX] || values[PARAM_CHORUS_MIX]) {
        p.mask |= PRISM_FX_CHORUS;
        p.chorus_mix = (float)v[PARAM_CHORUS_MIX] * 0.01f;
        p.chorus_rate = 0.08f * fm_exp2f((float)v[PARAM_CHORUS_RATE] * 0.059f) / (PRISM_RATE / 2u);
        p.chorus_depth = (float)v[PARAM_CHORUS_DEPTH] * 1.1025f;
        p.chorus_time = (float)v[PARAM_CHORUS_DELAY] * 22.05f;
    }
    if (v[PARAM_PHASER_MIX] || values[PARAM_PHASER_MIX]) {
        p.mask |= PRISM_FX_PHASER;
        p.stages = 4u + 2u * (unsigned)v[PARAM_PHASER_STAGES];
        p.phaser_mix = (float)v[PARAM_PHASER_MIX] * 0.01f;
        p.phaser_rate = 0.06f * fm_exp2f((float)v[PARAM_PHASER_RATE] * 0.063f) * (16.0f / PRISM_RATE);
        p.phaser_depth = (float)v[PARAM_PHASER_DEPTH] * 0.007f;
        p.phaser_feedback = (float)v[PARAM_PHASER_FEEDBACK] * 0.01f;
    }
    if (v[PARAM_DELAY_MIX] || values[PARAM_DELAY_MIX]) {
        static const float beats[] = {2.0f, 1.0f, 0.75f, 0.5f, 1.0f / 3.0f, 0.25f, 0.125f};
        unsigned mode = (unsigned)v[PARAM_DELAY_CLOCK];
        float beat_ms =
            mode == 2u && midi_clock ? (float)midi_clock * 0.001f : 60000.0f / (float)v[PARAM_MOD_TEMPO];
        float ms = mode ? beat_ms * beats[v[PARAM_DELAY_DIV]] : (float)v[PARAM_DELAY_TIME];
        p.mask |= PRISM_FX_DELAY;
        p.delay_mix = (float)v[PARAM_DELAY_MIX] * 0.01f;
        int samples = (int)(ms * 11.025f + 0.5f);
        const int longest = (int)(550.0f * 11.025f);
        p.delay_time = (float)(samples < 8 ? 8 : samples > longest ? longest : samples);
        p.delay_feedback = (float)v[PARAM_DELAY_FEEDBACK] * 0.01f;
        p.delay_spread = (float)v[PARAM_DELAY_SPREAD] * 0.01f;
        p.delay_tone = 0.04f + (float)v[PARAM_DELAY_FILTER] * 0.0094f;
    }
    if (v[PARAM_REVERB_MIX] || values[PARAM_REVERB_MIX]) {
        p.mask |= PRISM_FX_REVERB;
        p.reverb_mix = (float)v[PARAM_REVERB_MIX] * 0.01f;
        p.room = (float)v[PARAM_REVERB_SIZE] * 0.01f;
        p.damp = 0.98f - (float)v[PARAM_REVERB_DAMP] * 0.0088f;
#ifdef PRISM_TRIAL
        p.reverb_half_damp = 1.0f - fm_sqrtf(1.0f - p.damp);
#endif
        p.pre = (float)v[PARAM_REVERB_PRE] * 11.025f;
        p.reverb_model = v[PARAM_REVERB_MODEL] ? (unsigned)v[PARAM_REVERB_MODEL] : PRISM_REVERB_HALL;
        p.diffusion = 0.01f * (float)v[PARAM_REVERB_DIFFUSION];
        p.modulation = 0.01f * (float)v[PARAM_REVERB_MODULATION];
        p.lowcut = 0.01f * (float)v[PARAM_REVERB_LOWCUT];
        p.classic_decay_offset = 0.003f * (float)(v[PARAM_REVERB_DECAY] - 55);
        p.decay = 0.01f * (float)v[PARAM_REVERB_DECAY];
    }
    if (v[PARAM_COMP_ON]) {
        p.mask |= PRISM_FX_COMP;
        p.threshold = (float)v[PARAM_COMP_THRESHOLD];
        p.ratio = 1.0f - 1.0f / (float)v[PARAM_COMP_RATIO];
        p.makeup = fm_db2lin((float)v[PARAM_COMP_MAKEUP]);
        p.attack = 1.0f - 1.0f / fm_expf(1000.0f / (PRISM_RATE * (float)v[PARAM_COMP_ATTACK]));
        p.release = 1.0f - 1.0f / fm_expf(1000.0f / (PRISM_RATE * (float)v[PARAM_COMP_RELEASE]));
        p.knee = (float)v[PARAM_COMP_KNEE];
    }
    return p;
}

static unsigned fx_cost(const struct prism_fx_config *p)
{
    unsigned mask = p->mask;
    unsigned cost = 0;
    if (mask & PRISM_FX_CHORUS)
        cost += 6;
    if (mask & PRISM_FX_PHASER)
        cost += 3u + p->stages;
    if (mask & PRISM_FX_DELAY)
        cost += 5;
    if (mask & PRISM_FX_REVERB)
        /* All production models run the same tank. Reserve extra diffusion work. */
        cost += PRISM_ALT_REVERB ? (p->reverb_model == PRISM_REVERB_HALL ? 16u :
            p->reverb_model == PRISM_REVERB_PLATE ? 17u : 7u) : 9u;
    if (mask & PRISM_FX_COMP)
        cost += 4;
    return cost;
}
