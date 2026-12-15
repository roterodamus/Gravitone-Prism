/* SPDX-License-Identifier: GPL-3.0-only */
#pragma once

#define RAM_INLINE static inline __attribute__((always_inline))

RAM_INLINE float block_osc(struct prism_osc *osc, const struct model_frame *f, unsigned wave, int extended)
{
    float phase = osc->phase, dt = f->dt;
    float out;
    if (wave == PRISM_HYBRID) {
        float tri = wave_sample(PRISM_TRI, phase, dt, f->inv, f->width);
        float saw = wave_sample(PRISM_SAW, phase, dt, f->inv, f->width);
        out = tri + f->p1 * (saw - tri);
    } else if (extended && wave == PRISM_FOLD) {
        float high = ram_bound((0.20f - dt) * 9.0f, 0.0f, 1.0f);
        float source = f->p3 > 0.5f ? wave_sample(PRISM_TRI, phase, dt, f->inv, f->width)
            : dsp_lookup(prism_sine_table, phase * 512.0f);
        float x = source * (1.0f + f->p1 * high * 4.0f) + (f->p2 - 0.5f) * high * f->p1;
        float turns = 0.25f * (x + 1.0f);
        int whole = (int)turns;
        whole -= turns < (float)whole;
        float fold = turns - (float)whole - 0.5f;
        out = 1.0f - 4.0f * (fold < 0.0f ? -fold : fold);
        float dc = osc->dc + (out - osc->dc) * 0.0015f;
        osc->dc = dc > -1e-20f && dc < 1e-20f ? 0.0f : dc;
        out -= osc->dc;
    } else if (extended && wave == PRISM_SUPERSAW) {
        out = full_supersaw(&osc->state, f, phase, 0);
    } else if (extended && wave == PRISM_FORMANT) {
        out = full_formant(f, phase, 0);
    } else {
        out = wave_sample(wave, phase, dt, f->inv, f->width);
    }
    if (extended && (wave == PRISM_SUPERSAW || wave == PRISM_FORMANT)) {
        float dc = osc->dc + (out - osc->dc) * 0.0015f;
        osc->dc = dc > -1e-20f && dc < 1e-20f ? 0.0f : dc;
        out -= osc->dc;
    }
    phase += dt;
    osc->phase = phase >= 1.0f ? phase - 1.0f : phase;
    return out;
}

RAM_INLINE float block_filter(struct prism_filter_state *s, const struct prism_filter *p, float x)
{
    if (p->model <= PRISM_POLYVOX)
        return ladder_step(x, s->z, p);
    if (p->model == PRISM_SALLEN_KEY) {
        float value = p->drive * x;
        float feedback = 0.32f * p->resonance * s->z[0];
        value += feedback / (1.0f + 2.0f * fm_fabsf(feedback));
        x = value / (1.0f + 0.45f * fm_fabsf(value));
    }
    float low;
    float band = svf_step(x, s->z, p->g[0], p->q, p->pole, &low);
    float high = x - low - band;
    switch (p->mode) {
    case 1: return band;
    case 2: return high;
    case 5: return low + high;
    case 6: return x + band;
    case 7: return x + low;
    case 8: return x + high;
    default: return low;
    }
}

RAM_INLINE void block_tune(struct prism_filter *f, struct prism_filter_state *s,
                           const struct prism_filter *base, float bias, float env)
{
    float target = ram_bound(bias + base->env_amt * env, 0.0f, 1.0f);
    s->position += 0.55f * (target - s->position);
    f->position = ram_bound(s->position, 0.0f, 1.0f);
    float g = dsp_lookup(f->half_rate ? prism_cutoff_1 : prism_cutoff_0, f->position * 256.0f);
    if (f->model >= PRISM_BIQUAD) {
        f->g[0] = g;
        f->pole = 1.0f / (1.0f + g * (g + f->q));
    } else {
        f->g[0] = g / (1.0f + g);
        f->pole = 1.0f - f->g[0];
        float g2 = f->g[0] * f->g[0];
        f->feedback_gain = f->feedback * g2 * g2;
    }
}

struct block_voice {
    struct prism_filter *filter;
    struct filter_ramp *ramp;
    struct model_frame *osc;
    unsigned dynamic, sliding;
    float sub_step, sub_inv, sub_width;
};

RAM_INLINE unsigned block_render(struct prism_voice *v, const struct prism_render_params *p,
    struct block_voice *block, float *left, float *right, unsigned frames,
    unsigned carrier, unsigned count, unsigned stereo, unsigned extras, unsigned extended, unsigned tiled)
{
    float position[2] = {0.0f, 0.0f};
    for (unsigned k = 0; k <= stereo; k++)
        position[k] = p->filter[k].position + p->filter[k].key * (v->pitch_note - 60.0f);
#if PRISM_PERF_OSC
    float saw_phase[6];
    int local_saw = extended && p->enabled == 1u && p->waves[0] == PRISM_SUPERSAW &&
        block->osc[0].p2 != 0.0f;
    if (local_saw) {
        for (unsigned k = 0; k < 6u; k++)
            saw_phase[k] = v->osc[0].state.saw_phase[k];
        block->osc[0].block_saw_phase = saw_phase;
    }
#endif
    float tail = v->tail;
    float velocity = v->velocity, group = v->group_gain;
    int steady = v->stage == PRISM_SUSTAIN && v->env == p->sustain;
    float tile[tiled == 32u ? 32 : 16];
    unsigned i = 0;
    for (; i < frames && v->stage != PRISM_IDLE; i++) {
        float source[4] = {0};
        float input = 0.0f;
        if (PRISM_PERF_OSC_TILES && tiled) {
            unsigned tile_frames = tiled;
            unsigned offset = i & (tile_frames - 1u);
            if (!offset) {
                unsigned length = frames - i < tile_frames ? frames - i : tile_frames;
                for (unsigned j = 0; j < length; j++)
                    tile[j] = 0.0f;
                for (unsigned k = 0; k < count; k++) {
                    if (!(p->enabled & (1u << k)))
                        continue;
                    unsigned wave = p->waves[k];
                    for (unsigned j = 0; j < length; j++)
                        tile[j] += p->levels[k] * block_osc(&v->osc[k], &block->osc[k], wave, extended);
                }
            }
            input = tile[offset];
        } else {
            for (unsigned k = 0; k < count; k++) {
                if (carrier || (p->enabled & (1u << k))) {
                    float y = block_osc(&v->osc[k], &block->osc[k], carrier ? carrier : p->waves[k], extended);
                    source[k] = y;
                    input += p->levels[k] * y;
                }
            }
        }
        if (extras && (p->enabled & 8u)) {
            source[3] = wave_sample(p->sub_model ? PRISM_PULSE : PRISM_SINE, v->sub_phase,
                block->sub_step, block->sub_inv, block->sub_width);
            v->sub_phase += block->sub_step;
            if (v->sub_phase >= 1.0f)
                v->sub_phase -= 1.0f;
            input += p->sub_level * source[3];
        }
        if (extras && p->ring_level > 0.0f) {
            unsigned a = p->ring_pair == 1 ? 1 : p->ring_pair == 3 ? 3 : 0;
            unsigned b = p->ring_pair == 0 ? 1 : p->ring_pair == 3 ? 0 : 2;
            input = input * (1.0f - p->ring_mix) + p->ring_level * p->ring_mix * (source[a] * source[b]);
        }
        if (p->filter_env)
            contour_step(&v->filter_env, &p->filter_adsr);
        if (block->dynamic && !(i & 15u)) {
            for (unsigned k = 0; k <= stereo; k++) {
                if (block->dynamic & (1u << k)) {
                    unsigned src = p->filter_env_source[k];
                    float env = src >= 2 ? v->extra_env[src - 2] : src ? v->env : v->filter_env.value;
                    block_tune(&block->filter[k], &v->filters[k], &p->filter[k], position[k], env);
                }
            }
        }
        if (block->sliding)
            for (unsigned k = 0; k <= stereo; k++)
                if (block->sliding & (1u << k))
                    filter_ramp_step(&block->filter[k], &block->ramp[k]);
        float l = extended ? block_filter(&v->filters[0], &block->filter[0], input)
            : ladder_step(input, v->filters[0].z, &block->filter[0]);
        float r = stereo ? block_filter(&v->filters[1], &block->filter[1], input) : l;
        if (!steady)
            basic_amp_step(v, p);
        float amplitude = v->env * velocity * group;
        l *= amplitude;
        r *= amplitude;
        v->last = 0.5f * (l + r) + tail;
        left[i] += right ? (l + tail) * v->pan_l : v->last;
        if (right)
            right[i] += (r + tail) * v->pan_r;
        if (tail != 0.0f) {
            tail *= 0.99f;
            if (fm_fabsf(tail) < 1.0e-5f)
                tail = 0.0f;
        }
    }
#if PRISM_PERF_OSC
    if (local_saw) {
        for (unsigned k = 0; k < 6u; k++)
            v->osc[0].state.saw_phase[k] = saw_phase[k];
        block->osc[0].block_saw_phase = 0;
    }
#endif
    v->tail = tail;
    return i;
}

#define BLOCK_KERNEL(name, wave, count, extras) \
    static PRISM_HOT unsigned name(struct prism_voice *v, const struct prism_render_params *p, \
                 struct block_voice *block, float *left, float *right, unsigned frames) \
    { return block_render(v, p, block, left, right, frames, wave, count, 0, extras, 0, 0); }
BLOCK_KERNEL(block_sine, PRISM_SINE, 1, 0)
BLOCK_KERNEL(block_tri, PRISM_TRI, 1, 0)
BLOCK_KERNEL(block_pulse, PRISM_PULSE, 1, 1)
BLOCK_KERNEL(block_saw, PRISM_SAW, 1, 0)
BLOCK_KERNEL(block_moog_stack, 0, 3, 1)
#undef BLOCK_KERNEL

static PRISM_HOT unsigned block_complex_stack(struct prism_voice *v, const struct prism_render_params *p,
    struct block_voice *block, float *left, float *right, unsigned frames, unsigned stereo)
{
    return block_render(v, p, block, left, right, frames, 0, 3, stereo, 1, 1, 0);
}

#if PRISM_PERF_OSC_TILES
static __attribute__((noinline)) unsigned block_tiled_stack(
    struct prism_voice *v, const struct prism_render_params *p, struct block_voice *block,
    float *left, float *right, unsigned frames)
{
#ifdef PRISM_M8_TILE_DEVICE
    if (prism_m8_tile_32)
        return block_render(v, p, block, left, right, frames, 0, 3, 0, 0, 1, 32);
#endif
    return block_render(v, p, block, left, right, frames, 0, 3, 0, 0, 1, PRISM_M8_TILE_32 ? 32 : 16);
}
#endif

RAM_INLINE int block_wave_supported(unsigned wave, int stereo)
{
    return wave <= PRISM_PULSE || (stereo && wave == PRISM_FOLD);
}

static int try_voice_block(struct prism_voice *v, const struct prism_render_params *p,
    struct block_voice *block, float *left, float *right, unsigned frames, struct prism_profile *profile)
{
    if (p->coupled || p->noise_level || p->amp_adsr.extended ||
        (p->filter_env && p->filter_adsr.extended) || p->filter[0].drift ||
        !PRISM_OPT_ENABLED(OPT_CUTOFF) || !PRISM_OPT_ENABLED(OPT_SINE))
        return 0;
    int stereo = p->route == PRISM_STEREO;
    int full_mono = 0;
    for (unsigned k = 0; k < PRISM_OSCS; k++) {
        if (!(p->enabled & (1u << k)))
            continue;
        unsigned wave = v->osc[k].wave;
        if (v->osc[k].fade || (wave <= PRISM_PULSE && v->osc[k].dc != 0.0f))
            return 0;
        if (block_wave_supported(wave, stereo))
            continue;
        if (p->economy || (wave != PRISM_SUPERSAW && (stereo || wave != PRISM_FORMANT)))
            return 0;
        full_mono |= !stereo;
    }
    uint32_t mark = profile && profile->clock ? profile->clock() : 0;
    unsigned rendered;
#if PRISM_PERF_OSC_TILES
    if (full_mono && p->route == PRISM_SINGLE && !(p->enabled & ~7u) &&
        __builtin_popcount(p->enabled) >= 2 && !p->ring_level && !block->dynamic &&
        !block->sliding && p->filter[0].model == PRISM_MOOG && v->stage != PRISM_RELEASE)
        rendered = block_tiled_stack(v, p, block, left, right, frames);
    else
#endif
    if (full_mono && p->route == PRISM_SINGLE &&
        p->filter[0].model <= PRISM_SALLEN_KEY && p->filter[0].model != PRISM_DIODE) {
        rendered = PRISM_HOT_CALL(block_complex_stack)(v, p, block, left, right, frames, 0);
    } else if (!full_mono && !stereo && p->route == PRISM_SINGLE && p->filter[0].model == PRISM_MOOG) {
        if (p->enabled == 1u && p->waves[0] == PRISM_SINE)
            rendered = PRISM_HOT_CALL(block_sine)(v, p, block, left, right, frames);
        else if (p->enabled == 1u && p->waves[0] == PRISM_TRI)
            rendered = PRISM_HOT_CALL(block_tri)(v, p, block, left, right, frames);
        else if ((p->enabled & ~8u) == 1u && p->waves[0] == PRISM_PULSE)
            rendered = PRISM_HOT_CALL(block_pulse)(v, p, block, left, right, frames);
        else if (p->enabled == 1u && p->waves[0] == PRISM_SAW)
            rendered = PRISM_HOT_CALL(block_saw)(v, p, block, left, right, frames);
        else
            rendered = PRISM_HOT_CALL(block_moog_stack)(v, p, block, left, right, frames);
    } else if (stereo && !p->filter[1].drift &&
        p->filter[0].model <= PRISM_SALLEN_KEY && p->filter[0].model != PRISM_DIODE &&
        p->filter[1].model <= PRISM_SALLEN_KEY && p->filter[1].model != PRISM_DIODE) {
        rendered = PRISM_HOT_CALL(block_complex_stack)(v, p, block, left, right, frames, 1);
    } else {
        return 0;
    }
    for (unsigned i = rendered; i < frames && v->tail != 0.0f; i++) {
        left[i] += right ? v->tail * v->pan_l : v->tail;
        if (right)
            right[i] += v->tail * v->pan_r;
        v->tail *= 0.99f;
        if (fm_fabsf(v->tail) < 1.0e-5f)
            v->tail = 0.0f;
    }
    if (v->stage == PRISM_IDLE)
        v->last = v->tail;
    if (profile) {
        profile->kernel_blocks++;
        if (profile->clock) {
            profile->fast_samples += rendered;
            profile->fast_ticks += profile->clock() - mark;
        }
    }
    return 1;
}
#undef RAM_INLINE
