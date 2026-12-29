/* SPDX-License-Identifier: GPL-3.0-only */
static struct prism_controls read_controls(const int32_t *values)
{
    return decode_controls(values, bend);
}

static int dense_pm_topology(const struct prism_render_params *p)
{
    if (p->enabled != 7u || p->route != PRISM_SINGLE ||
        p->filter[0].model != PRISM_MOOG || p->filter_env ||
        p->filter[0].key != 0.0f || p->filter[0].env_amt != 0.0f ||
        p->filter[0].fm_src || p->filter[0].drift != 0.0f)
        return 0;
    for (unsigned k = 0; k < PRISM_OSCS; k++) {
        if (p->waves[k] != PRISM_SINE || p->mod_osc[k] != 2u || p->xmod_osc[k])
            return 0;
        unsigned sources = (1u << p->send[k][0].source) | (1u << p->send[k][1].source);
        if (sources != (14u ^ (2u << k)))
            return 0;
    }
    return 1;
}

#ifdef PRISM_M8_TILE_DEVICE
unsigned prism_m8_tile_32;
#endif

static float patch_output_level;

/* Main-loop preparation is speculative. MIDI or a panel edit may win
   before the next audio block, in which case use the live controls. */
static struct {
    int32_t values[PARAM_COUNT];
    struct prism_controls controls;
    struct prism_render_params params;
    unsigned bend, ready;
} staged_patch;

static void prepare_patch(void)
{
#ifdef PRISM_M8_TILE_DEVICE
    prism_m8_tile_32 = values[PARAM_GLOBAL_GLOW] == 65;
#endif
#ifdef PRISM_FX2_TRIAL
    unsigned mode = (unsigned)values[PARAM_GLOBAL_GLOW];
    if (mode != prism_fx2_mode) {
        if (mode >= FX2_TRACE && mode <= FX2_BURST_BOTH)
            trace_used = 0;
        prism_fx2_mode = mode;
    }
#endif
#ifdef PRISM_FX_TRIAL
    unsigned dim = (unsigned)values[PARAM_GLOBAL_GLOW];
    unsigned flags = dim == 100u ? FX_BLOCK | FX_SHARED : dim >= 64u ? dim - 64u : 0u;
    if (dim == 98u || dim == 96u)
        flags = FX_BLOCK | FX_FRONT;
    if (dim == 99u || dim == 96u)
        flags = (dim == 96u ? flags : FX_BLOCK) | FX_F3_SPLIT;
    if (prism_fx_flags != flags)
        synth.fx.active = 0;
    prism_fx_flags = flags;
#endif
#ifdef PRISM_M89_TRIAL
    unsigned setting = values[PARAM_GLOBAL_GLOW] >= 64 ? (unsigned)values[PARAM_GLOBAL_GLOW] - 64u : 0u;
    prism_m89_flags = setting & 15u;
    prism_m89_credit = 1u + (setting >> 4);
#endif
#ifdef PRISM_M84_TRIAL
    prism_m84_flags = values[PARAM_GLOBAL_GLOW] >= 64 ? (unsigned)values[PARAM_GLOBAL_GLOW] - 64u : 0u;
#endif
#ifdef PRISM_TRIAL
    unsigned flags = values[PARAM_GLOBAL_GLOW] >= 64 ? (unsigned)values[PARAM_GLOBAL_GLOW] - 64u : 0u;
    if ((prism_trial_flags ^ flags) & 16u)
        synth.fx.active &= ~PRISM_FX_REVERB;
    prism_trial_flags = flags;
#endif
    if (!patch_dirty)
        return;
    patch_dirty = 0;
    patch_serial++;
    /* Fold trim into the existing output ramp, including dry and pipelined blocks. */
    patch_output_level = (float)values[PARAM_LEVEL];
    if (values[PARAM_PATCH_GAIN])
        patch_output_level *= fm_db2lin((float)values[PARAM_PATCH_GAIN]);
    int staged = staged_patch.ready && staged_patch.bend == bend &&
        !memcmp(staged_patch.values, values, sizeof values);
    staged_patch.ready = 0;
    struct prism_controls c = staged ? staged_patch.controls : read_controls(values);
    int changed_models = c.route != controls.route || c.dist_type != controls.dist_type || c.f3_on != controls.f3_on;
    for (unsigned i = 0; i < 3; i++)
        changed_models |= c.filter[i].model != controls.filter[i].model;
    for (unsigned i = 0; i < PRISM_OSCS; i++)
        changed_models |= c.osc[i].wave != controls.osc[i].wave;
    controls = note_controls = c;
    if (staged)
        render_params = staged_patch.params;
    else
        prism_prepare(&controls, &render_params);
    int balance = !render_params.half_rate && !render_params.economy &&
        !c.glide_ms && !c.drift && c.unison == 1;
    balance_dry_sine = balance && render_params.fast_sine && !render_params.global_cost;
    balance_dense_pm = balance &&
        !render_params.amp_adsr.extended && !render_params.global_source &&
        !render_params.ring_level && !render_params.noise_level && !(render_params.source_mask & ~14u) &&
        dense_pm_topology(&render_params);
    if (changed_models)
        load_cap = PRISM_VOICES;
}
