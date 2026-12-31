/* SPDX-License-Identifier: GPL-3.0-only */
#include "synth.h"

#if defined(PRISM_DEVICE_DSP) && !defined(PLAT_HOST)
/* Reuse fm1-base's polynomial in the checked RAM kernel without an XIP call. */
static inline __attribute__((always_inline)) float fm_sin_pi(float x);
#endif
#include "fastmath.h"
#include "optimization.h"

#if defined(PRISM_DEVICE_DSP) && !defined(PLAT_HOST)
#define PRISM_HOT __attribute__((section(".app_ram"), noinline))
static inline __attribute__((always_inline)) void *prism_far(void *p)
{
    void *volatile address = p;
    return address;
}
#define PRISM_HOT_CALL(fn) ((__typeof__(&(fn)))prism_far((void *)&(fn)))
#else
#define PRISM_HOT
#define PRISM_HOT_CALL(fn) fn
#endif

#define FADE_FRAMES ((PRISM_RATE + 250u) / 500u)

#if defined(PRISM_M8_HARD_2X) || defined(PRISM_M8_PM_2X)
static inline float halfband_pair(struct prism_halfband *s, float midpoint, float endpoint)
{
    if (!s->initialized) {
        s->endpoint[0] = s->endpoint[1] = s->endpoint[2] = endpoint;
        s->midpoint = endpoint;
        s->initialized = 1;
    }
    /* Seven half-band taps, scaled by 32: -1, 0, 9, 16, 9, 0, -1. */
    float out = (9.0f * (s->endpoint[0] + s->endpoint[1]) - (endpoint + s->endpoint[2])) * (1.0f / 32.0f)
        + 0.5f * s->midpoint;
    s->endpoint[2] = s->endpoint[1];
    s->endpoint[1] = s->endpoint[0];
    s->endpoint[0] = endpoint;
    s->midpoint = midpoint;
    return out;
}
#endif

static inline float bounded(float value, float low, float high)
{
    return value < low ? low : value > high ? high : value;
}

static inline float pitch_ratio(float octaves)
{
    if (PRISM_OPT_ENABLED(OPT_PITCH) && octaves >= -16.0f && octaves <= 16.0f)
        return dsp_pitch_ratio(octaves);
    /* Keep the platform exp2 implementation on its nonnegative exponent path. */
    return octaves < 0.0f ? 1.0f / fm_exp2f(-octaves) : fm_exp2f(octaves);
}

static inline float voice_detune(const struct prism_voice *v)
{
#if PRISM_TRIAL_DETUNE && !defined(PRISM_TRIAL)
    return v->detune != 0.0f ? v->detune : 1.0f;
#else
    return pitch_ratio(v->detune / 1200.0f);
#endif
}

static inline float voice_tuning(const struct prism_voice *v, const struct prism_render_params *p)
{
    float tuning = p->tune * voice_detune(v);
    return v->member_cents ? tuning * pitch_ratio((float)v->member_cents / 1200.0f) : tuning;
}

static inline float random_bipolar(uint32_t *state)
{
    *state = *state * 1664525u + 1013904223u;
    return (float)(*state >> 8) * (1.0f / 8388608.0f) - 1.0f;
}

static inline unsigned voice_limit(unsigned limit)
{
    return limit < 1 ? 1 : limit > PRISM_VOICES ? PRISM_VOICES : limit;
}

static struct prism_voice *allocate_voice(struct prism_synth *synth, int source, int note, unsigned velocity,
                                           unsigned limit, int retrigger, int steal)
{
    unsigned used = 0;
    struct prism_voice *same = 0, *idle = 0, *oldest = 0, *released = 0, *quiet = 0;
    if (note < 0 || note > 127 || !velocity)
        return 0;
    for (unsigned i = 0; i < PRISM_VOICES; i++) {
        /* Keep the original slot order for note priority and retriggering. */
        struct prism_voice *v = &synth->voice[i / 2 + (i % 2) * (PRISM_VOICES / 2)];
        if (v->stage == PRISM_IDLE) {
            if (!idle)
                idle = v;
            continue;
        }
        if (retrigger && v->source == source && v->note == note)
            same = v;
        used++;
        if (!quiet || v->env * v->velocity < quiet->env * quiet->velocity)
            quiet = v;
        if (!oldest || synth->age - v->age > synth->age - oldest->age)
            oldest = v;
        if (v->stage == PRISM_RELEASE && (!released || v->env * v->velocity < released->env * released->velocity))
            released = v;
    }
    struct prism_voice *victim = steal == 1 ? oldest : steal == 2 ? quiet : released ? released : oldest;
    struct prism_voice *v = same ? same : used < voice_limit(limit) ? idle : victim;
    if (!v)
        return 0;
    float tail = v->last;
    int16_t *strings[PRISM_OSCS];
    float phase[PRISM_OSCS];
    int16_t *comb1 = v->filters[0].delay, *comb2 = v->filters[1].delay;
    for (unsigned i = 0; i < PRISM_OSCS; i++) {
        strings[i] = v->osc[i].state.string;
        phase[i] = v->osc[i].phase;
    }
    uint32_t age = ++synth->age;
    *v = (struct prism_voice){.note = note, .source = source, .velocity = (float)velocity / 127.0f,
        .age = age, .stage = PRISM_ATTACK, .tail = tail, .random = age * 747796405u,
        .pitch_note = (float)note, .pan_l = 1.0f, .pan_r = 1.0f, .group_gain = 1.0f};
    v->filters[0].delay = comb1;
    v->filters[1].delay = comb2;
    v->filter_env.stage = PRISM_ATTACK;
    for (unsigned i = 0; i < PRISM_OSCS; i++) {
        v->osc[i].state.string = strings[i];
        v->osc[i].phase = phase[i];
        v->osc[i].state.random = v->random ^ (i * 24317u);
    }
    return v;
}

void prism_note_on(struct prism_synth *synth, int source, int note, unsigned velocity, unsigned limit)
{
    allocate_voice(synth, source, note, velocity, limit, 1, 0);
}

void prism_attach_strings(struct prism_synth *synth, int16_t storage[PRISM_VOICES][PRISM_OSCS][PRISM_STRING])
{
    for (unsigned i = 0; i < PRISM_VOICES; i++)
        for (unsigned k = 0; k < PRISM_OSCS; k++)
            synth->voice[i].osc[k].state.string = storage[i][k];
}

void prism_attach_combs(struct prism_synth *synth, int16_t storage[2 * PRISM_VOICES + 2][PRISM_COMB])
{
    for (unsigned i = 0; i < PRISM_VOICES; i++)
        for (unsigned k = 0; k < 2; k++)
            synth->voice[i].filters[k].delay = storage[2u * i + k];
    for (unsigned k = 0; k < 2; k++)
        synth->global_filter[k].delay = storage[2u * PRISM_VOICES + k];
}

void prism_contour_gate(struct prism_contour *env, int trigger, int held)
{
    if (!held && env->stage != PRISM_IDLE && env->stage != PRISM_RELEASE) {
        env->stage = PRISM_RELEASE;
        env->release = env->elapsed = 0.0f;
        env->from = env->value;
    } else if (trigger) {
        *env = (struct prism_contour){.stage = PRISM_ATTACK};
    }
}

static inline __attribute__((always_inline)) float contour_step(struct prism_contour *env, const struct prism_adsr *rates)
{
    switch (env->stage) {
    case PRISM_ATTACK:
        env->value += rates->attack;
        if (env->value >= 1.0f) {
            env->value = 1.0f;
            env->stage = PRISM_DECAY;
        }
        break;
    case PRISM_DECAY:
        env->value -= rates->decay * (1.0f - rates->sustain);
        if (env->value <= rates->sustain) {
            env->value = rates->sustain;
            env->stage = PRISM_SUSTAIN;
        }
        break;
    case PRISM_SUSTAIN:
        env->value = fm_flush(env->value + 0.004f * (rates->sustain - env->value));
        break;
    case PRISM_RELEASE:
        if (env->release == 0.0f)
            env->release = env->value * rates->release;
        env->value -= env->release;
        if (env->value <= 0.00001f) {
            env->value = 0.0f;
            env->stage = PRISM_IDLE;
        }
        break;
    }
    return env->value;
}

void prism_note_off(struct prism_synth *synth, int source, int note)
{
    for (unsigned i = 0; i < PRISM_VOICES; i++) {
        struct prism_voice *v = &synth->voice[i];
        if (v->stage != PRISM_IDLE && v->stage != PRISM_RELEASE && v->source == source && v->note == note) {
            v->stage = PRISM_RELEASE;
            v->release_step = 0.0f;
        }
    }
}

void prism_all_notes_off(struct prism_synth *synth, int source, int immediate)
{
    for (unsigned i = 0; i < PRISM_VOICES; i++) {
        struct prism_voice *v = &synth->voice[i];
        if (v->source != source)
            continue;
        if (immediate) {
            v->stage = PRISM_IDLE;
            v->last = 0.0f;
            v->tail = 0.0f;
        } else if (v->stage != PRISM_IDLE && v->stage != PRISM_RELEASE) {
            v->stage = PRISM_RELEASE;
            v->release_step = 0.0f;
        }
    }
}

void prism_trim(struct prism_synth *synth, unsigned limit, int steal)
{
    for (;;) {
        unsigned used = 0;
        struct prism_voice *oldest = 0;
        for (unsigned i = 0; i < PRISM_VOICES; i++) {
            struct prism_voice *v = &synth->voice[i];
            if (v->stage == PRISM_IDLE)
                continue;
            used++;
            if (!oldest) {
                oldest = v;
                continue;
            }
            int older = synth->age - v->age > synth->age - oldest->age;
            int releasing = v->stage == PRISM_RELEASE, victim_releasing = oldest->stage == PRISM_RELEASE;
            int quieter = v->env * v->velocity < oldest->env * oldest->velocity;
            if (steal == 1 ? older : steal == 2 ? quieter
                : releasing != victim_releasing ? releasing : releasing ? quieter : older)
                oldest = v;
        }
        if (used <= limit)
            return;
        oldest->tail = oldest->last;
        oldest->stage = PRISM_IDLE;
    }
}

void prism_set_voice_limit(struct prism_synth *synth, unsigned limit)
{
    prism_trim(synth, voice_limit(limit), 0);
}

static void set_glide(struct prism_voice *v, const struct prism_controls *c, float from, int legato, int previous)
{
    if (c->glide_ms && previous && (c->glide_mode == 0 || legato) && from != (float)v->note) {
        v->pitch_note = v->glide_start = from;
        v->glide_elapsed = 0;
        v->glide_total = (unsigned)c->glide_ms * (PRISM_RATE >> c->half_rate) / 1000u;
        if (c->glide_type == 1)
            v->glide_total = (unsigned)((float)v->glide_total * fm_fabsf((float)v->note - from) / 12.0f);
    } else {
        v->pitch_note = (float)v->note;
        v->glide_total = 0;
    }
}

static void start_group(struct prism_synth *s, const struct prism_controls *c, unsigned limit,
                        int source, int note, unsigned velocity, int legato)
{
    limit = voice_limit(limit);
    unsigned copies = c->unison > 0 ? (unsigned)c->unison : 1u;
    if (copies > limit)
        copies = limit;
    for (unsigned i = 0; i < PRISM_VOICES; i++) {
        struct prism_voice *v = &s->voice[i];
        if (v->stage != PRISM_IDLE && v->source == source && v->note == note) {
            v->tail = v->last;
            v->stage = PRISM_IDLE;
        }
    }
    /* Reserve room so a very quiet new unison member cannot steal another member. */
    if (copies > 1)
        prism_trim(s, limit - copies, c->steal);
#if PRISM_TRIAL_DETUNE
    float group_gain = 1.0f / fm_sqrtf((float)copies);
#endif
    for (unsigned i = 0; i < copies; i++) {
        struct prism_voice *v = allocate_voice(s, source, note, velocity, limit, 0, c->steal);
        float position = copies == 1 ? 0.0f : 2.0f * (float)i / (float)(copies - 1u) - 1.0f;
        float pan = position * (float)c->spread * 0.01f;
        v->detune = position * (float)c->detune * 0.45f;
        v->pan_l = pan > 0.0f ? 1.0f - pan : 1.0f;
        v->pan_r = pan < 0.0f ? 1.0f + pan : 1.0f;
#if PRISM_TRIAL_DETUNE
#if !defined(PRISM_TRIAL)
        v->detune = pitch_ratio(v->detune / 1200.0f);
#endif
        v->group_gain = group_gain;
#else
        v->group_gain = 1.0f / fm_sqrtf((float)copies);
#endif
        for (unsigned j = 0; j < PRISM_OSCS; j++) {
            if (c->osc[j].reset != 2) {
                float phase = (float)c->osc[j].phase * (1.0f / 360.0f);
                if (c->osc[j].reset == 1 || (copies > 1 && c->uni_phase))
                    phase += random_bipolar(&v->random) * (c->osc[j].reset == 1 ? 0.5f : (float)c->uni_phase * 0.005f);
                v->osc[j].phase = phase - fm_floorf(phase);
            }
        }
        set_glide(v, c, (float)s->last_note, legato, s->have_last);
    }
    s->last_note = note;
    s->have_last = 1;
}

static void mono_key(struct prism_synth *s, const struct prism_controls *c, unsigned limit, int legato)
{
    if (!s->held_count) {
        for (unsigned i = 0; i < PRISM_VOICES; i++)
            if (s->voice[i].stage != PRISM_IDLE)
                prism_note_off(s, s->voice[i].source, s->voice[i].note);
        return;
    }
    unsigned pick = 0;
    for (unsigned i = 1; i < s->held_count; i++) {
        int candidate = s->held[i].note, current = s->held[pick].note;
        int recent = s->press_age - s->held[i].age < s->press_age - s->held[pick].age;
        if (c->voice_mode == 2 ? candidate < current || (candidate == current && recent)
            : c->voice_mode == 3 ? candidate > current || (candidate == current && recent) : recent)
            pick = i;
    }
    int note = s->held[pick].note, source = s->held[pick].source;
    unsigned velocity = s->held[pick].velocity;
    for (unsigned i = 0; i < PRISM_VOICES; i++) {
        struct prism_voice *v = &s->voice[i];
        if (v->stage != PRISM_IDLE && v->stage != PRISM_RELEASE && v->note == note && v->source == source)
            return;
    }
    if (c->voice_mode == 4 && legato) {
        int retargeted = 0;
        for (unsigned i = 0; i < PRISM_VOICES; i++) {
            struct prism_voice *v = &s->voice[i];
            if (v->stage != PRISM_IDLE && v->stage != PRISM_RELEASE) {
                v->note = note;
                v->source = source;
                float target = (float)velocity / 127.0f;
                /* Releasing a non-priority key must not restart an in-flight ramp. */
                if (target != (v->velocity_frames ? v->velocity_target : v->velocity)) {
                    unsigned frames = ((PRISM_RATE >> c->half_rate) + 100u) / 200u;
                    v->velocity_frames = target == v->velocity ? 0u : frames;
                    v->velocity_target = target;
                    v->velocity_step = (target - v->velocity) / (float)frames;
                }
                if (c->envelope[0].retrig == 1)
                    prism_contour_gate(&v->amp_env, 1, 1);
                if (c->envelope[1].retrig == 1)
                    prism_contour_gate(&v->filter_env, 1, 1);
                set_glide(v, c, v->pitch_note, 1, 1);
                retargeted = 1;
            }
        }
        if (retargeted) {
            s->last_note = note;
            return;
        }
    }
    for (unsigned i = 0; i < PRISM_VOICES; i++) {
        s->voice[i].tail = s->voice[i].last;
        s->voice[i].stage = PRISM_IDLE;
    }
    start_group(s, c, limit, source, note, velocity, legato);
}

void prism_play(struct prism_synth *s, const struct prism_controls *c, unsigned limit,
                int source, int note, unsigned velocity)
{
    if (note < 0 || note > 127)
        return;
    if (s->voice_mode != c->voice_mode) {
        s->voice_mode = c->voice_mode;
        s->held_count = 0;
        for (unsigned i = 0; i < PRISM_VOICES; i++)
            prism_note_off(s, s->voice[i].source, s->voice[i].note);
    }
    /* Keep MIDI zero as note-off and preserve the original values at full sensitivity. */
    if (velocity && c->velocity_flatten)
        velocity += ((127u - velocity) * (unsigned)c->velocity_flatten + 50u) / 100u;
    int legato = s->held_count != 0;
    unsigned index = 0;
    while (index < s->held_count && (s->held[index].note != note || s->held[index].source != source))
        index++;
    if (velocity) {
        if (index == PRISM_HELD) {
            index = 0;
            for (unsigned j = 1; j < PRISM_HELD; j++)
                if (s->press_age - s->held[j].age > s->press_age - s->held[index].age)
                    index = j;
        } else if (index == s->held_count) {
            s->held_count++;
        }
        s->held[index].note = note;
        s->held[index].source = source;
        s->held[index].velocity = velocity;
        s->held[index].age = ++s->press_age;
    } else if (index < s->held_count) {
        s->held[index] = s->held[--s->held_count];
    }
    if (velocity) {
        s->env5_note = note;
        s->env5_velocity = (float)velocity / 127.0f;
    }
    {
        int trigger = velocity && (c->env5_trigger == 0 || (c->env5_trigger == 1 && !legato)
            || (c->env5_trigger == 2 && legato));
        if (c->envelope[2].retrig == 2 && legato && s->env5.stage != PRISM_IDLE)
            trigger = 0;
        prism_contour_gate(&s->env5, trigger, s->held_count > 0);
    }
    if (c->voice_mode > 0) {
        mono_key(s, c, limit, legato);
    } else if (velocity) {
        start_group(s, c, limit, source, note, velocity, legato);
    } else {
        prism_note_off(s, source, note);
    }
}

void prism_stop_source(struct prism_synth *s, const struct prism_controls *c, unsigned limit,
                       int source, int immediate)
{
    for (unsigned index = 0; index < s->held_count;) {
        if (s->held[index].source == source)
            s->held[index] = s->held[--s->held_count];
        else
            index++;
    }
    prism_all_notes_off(s, source, immediate);
    if (!s->held_count)
        prism_contour_gate(&s->env5, 0, 0);
    if (c->voice_mode)
        mono_key(s, c, limit, s->held_count > 0);
}

static inline __attribute__((always_inline)) float blep(float phase, float dt, float inverse_dt)
{
    if (phase < dt) {
        float x = 1.0f - phase * inverse_dt;
        return -x * x;
    }
    if (phase > 1.0f - dt) {
        float x = 1.0f + (phase - 1.0f) * inverse_dt;
        return x * x;
    }
    return 0.0f;
}

static inline __attribute__((always_inline)) float blamp(float phase, float dt, float inverse_dt)
{
    float distance = phase < 0.5f ? phase : 1.0f - phase;
    if (distance >= dt)
        return 0.0f;
    float x = 1.0f - distance * inverse_dt;
    return (dt * (1.0f / 3.0f)) * x * x * x;
}

static inline __attribute__((always_inline)) float shifted(float phase, float offset)
{
    float result = phase - offset;
    return result < 0.0f ? result + 1.0f : result;
}

static inline __attribute__((always_inline)) float wave_sample(enum prism_wave wave, float phase, float dt, float inv, float width)
{
    switch (wave) {
    case PRISM_TRI:
        return 1.0f - 4.0f * fm_fabsf(phase - 0.5f)
            + 4.0f * (blamp(phase, dt, inv) - blamp(shifted(phase, 0.5f), dt, inv));
    case PRISM_SAW:
        return 2.0f * phase - 1.0f - blep(phase, dt, inv);
    case PRISM_SQUARE:
        width = 0.5f;
        /* fall through */
    case PRISM_PULSE:
        /* Remove the duty-cycle DC, preserving the full bipolar range at 50%. */
        return (phase < width ? 2.0f : 0.0f) - 2.0f * width
            + blep(phase, dt, inv) - blep(shifted(phase, width), dt, inv);
    default:
        if (PRISM_OPT_ENABLED(OPT_SINE))
            return dsp_lookup(prism_sine_table, phase * 512.0f);
        return fm_sin_pi((phase < 0.5f ? phase : phase - 1.0f) * FM_TWO_PI);
    }
}

static inline float oscillator(struct prism_osc *osc, float dt, float inv, float width)
{
    float phase = osc->phase;
    float sample = wave_sample(osc->wave, phase, dt, inv, width);
    if (osc->fade) {
        float cross = (float)(FADE_FRAMES - osc->fade + 1u) / (float)FADE_FRAMES;
        sample += cross * (wave_sample(osc->next, phase, dt, inv, width) - sample);
        if (!--osc->fade)
            osc->wave = osc->next;
    }
    phase += dt;
    osc->phase = phase >= 1.0f ? phase - 1.0f : phase;
    return sample;
}

#include "models.h"

static float env_rate(int percent, float base_ms, float range_ms)
{
    float position = (float)percent * 0.01f;
    return (1000.0f / (float)PRISM_RATE) / (base_ms + position * position * range_ms);
}

#include "filters.h"
#include "distortion.h"

struct prism_adsr prism_contour_rates(const int settings[4], const struct prism_envelope_control *e)
{
    struct prism_adsr p = {.attack = env_rate(settings[0], 4.0f, 2000.0f),
        .decay = env_rate(settings[1], 4.0f, 2000.0f), .sustain = (float)settings[2] * 0.01f,
        .release = env_rate(settings[3], 12.0f, 4000.0f)};
    p.delay = 4.41f * (float)(e->delay * e->delay);
    p.hold = 4.41f * (float)(e->hold * e->hold);
    p.velocity = 0.01f * (float)e->velocity;
    p.key = (float)e->key / 2400.0f;
    for (unsigned i = 0; i < 3; i++)
        p.slope[i] = (float)e->slope[i] * 0.01f;
    p.loop = e->loop;
    p.retrig = e->retrig;
    p.extended = e->delay || e->hold || e->velocity || e->key || e->loop || e->retrig || e->slope[0] || e->slope[1] || e->slope[2];
    return p;
}

static float contour_shape(float x, float slope)
{
    float y = slope >= 0.0f ? x * x : x * (2.0f - x);
    return x + fm_fabsf(slope) * (y - x);
}

float prism_contour_advance(struct prism_contour *e, const struct prism_adsr *p, unsigned frames,
                           int note, float velocity)
{
    /* The block-rate consumer can cross several stages without iterating per sample. */
    float remaining = (float)frames;
    if (p->key != 0.0f)
        remaining *= pitch_ratio(bounded((float)(note - 60) * p->key, -3.0f, 3.0f));
    for (unsigned transitions = 0; transitions < 8 && remaining > 0.0f; transitions++) {
        float duration, target, slope = 0.0f;
        unsigned next;
        switch (e->stage) {
        case PRISM_ATTACK:
            if (e->elapsed == 0.0f && p->delay > 0.0f && !e->release) {
                e->stage = PRISM_DELAY;
                e->release = 1.0f;
                continue;
            }
            duration = 1.0f / p->attack; target = 1.0f; slope = p->slope[0]; next = PRISM_HOLD; break;
        case PRISM_DELAY: duration = p->delay; target = 0.0f; next = PRISM_ATTACK; break;
        case PRISM_HOLD: duration = p->hold; target = 1.0f; next = PRISM_DECAY; break;
        case PRISM_DECAY: duration = 1.0f / p->decay; target = p->sustain; slope = p->slope[1];
            next = p->loop ? PRISM_ATTACK : PRISM_SUSTAIN; break;
        case PRISM_RELEASE: duration = 1.0f / p->release; target = 0.0f; slope = p->slope[2]; next = PRISM_IDLE; break;
        case PRISM_SUSTAIN: e->value = p->sustain; remaining = 0.0f; continue;
        default: e->value = 0.0f; remaining = 0.0f; continue;
        }
        float take = bounded(duration - e->elapsed, 0.0f, remaining);
        e->elapsed += take;
        remaining -= take;
        if (e->elapsed >= duration) {
            e->stage = next;
            e->elapsed = 0.0f;
            e->from = e->value = target;
            if (next == PRISM_ATTACK && p->loop && target == 1.0f)
                e->from = e->value = 0.0f;
        } else {
            float t = contour_shape(e->elapsed / duration, slope);
            e->value = e->from + t * (target - e->from);
        }
    }
    return e->output = e->value * (1.0f + p->velocity * (velocity - 1.0f));
}

#include "prepare_filters.h"

static void prepare_matrix(const struct prism_controls *c, struct prism_render_params *p)
{
    p->coupled = 0;
    p->source_mask = 0;
    p->ring_mod = (float)c->ring_mod * 0.01f;
    for (unsigned k = 0; k < PRISM_OSCS; k++) {
        p->mod_osc[k] = p->xmod_osc[k] = 0;
        for (unsigned src = 1; src < PRISM_SOURCES; src++) {
            int amount = src <= PRISM_SRC_OSC3 ? c->fm_amount[k][src - 1u]
                : (int)src == c->aux_source[k] ? c->aux_amount[k] : 0;
            if (!amount)
                continue;
            int type = src <= PRISM_SRC_OSC3 ? c->fm_type[k][src - 1u] : c->aux_type[k];
            p->source_mask |= 1u << src;
            p->send[k][p->mod_osc[k]++] = (struct prism_mod_send){src,
                type ? 0.0f : (float)amount * 0.005f, type ? (float)amount * 0.01f : 0.0f};
            p->xmod_osc[k] |= type != 0;
        }
        if (p->mod_osc[k]) {
            p->enabled |= 1u << k;
            p->complexity += p->xmod_osc[k] ? 9 : 4;
        }
    }
    p->source_mask |= (p->filter[0].fm_src ? 1u << p->filter[0].fm_src : 0)
        | (p->route != PRISM_SINGLE && p->filter[1].fm_src ? 1u << p->filter[1].fm_src : 0)
        | (p->global_source ? 1u << p->global_source : 0);
    p->ring_src = c->ring_mod && (p->ring_level > 0.0f || (p->source_mask & (1u << PRISM_SRC_RING)))
        ? c->ring_src : 0;
    if (p->ring_src)
        p->source_mask |= 1u << p->ring_src;
    if (p->source_mask & (1u << PRISM_SRC_RING)) {
        static const unsigned ring_sources[] = {6u, 12u, 10u, 18u};
        p->source_mask |= ring_sources[p->ring_pair];
    }
    p->enabled |= (p->source_mask >> 1) & 15u;
    p->coupled = p->source_mask != 0;
    if (p->coupled)
        p->complexity += 5;
}

unsigned prism_budget_limit_cost(const struct prism_render_params *p, unsigned points, unsigned cost)
{
    unsigned fixed = (unsigned)p->global_cost;
    unsigned variable = points > fixed ? points - fixed : 0;
    return voice_limit((variable << p->half_rate) / cost);
}

unsigned prism_budget_limit(const struct prism_render_params *p, unsigned points)
{
    return prism_budget_limit_cost(p, points, p->fast_sine ? 6u : (unsigned)p->complexity);
}

void prism_prepare_cached(const struct prism_controls *c, struct prism_render_params *p,
                          const struct prism_controls *base, const struct prism_render_params *prepared)
{
    static const uint8_t cost[] = {0, 1, 2, 1, 3, 2, 2, 5, 3, 5, 5, 1, 3, 2, 2, 5, 3, 3, 4, 5, 4, 5, 2, 3, 3, 3, 3, 3, 15};
    static const unsigned pairs[][2] = {{0, 1}, {1, 2}, {0, 2}, {3, 0}};
    float total = 0.0f;
    p->half_rate = c->half_rate;
    p->economy = c->economy;
    p->pm_options = (unsigned)c->pm_options;
    p->fast_clip = (unsigned)c->fast_clip;
    p->ring_pair = c->ring_pair;
    p->ring_level = (float)c->ring_level * 0.01f;
    p->ring_mix = (float)c->ring_mix * 0.01f;
    p->sub_level = (float)c->sub_level * 0.01f;
    p->sub_step = c->sub_octave ? 0.25f : 0.5f;
    p->sub_width = (float)c->sub_width * 0.01f;
    p->sub_model = c->sub_model;
    p->noise_level = (float)c->noise_level * 0.01f;
    p->noise_color = (float)c->noise_color * 0.01f;
    p->enabled = p->ring_level > 0.0f && p->ring_mix > 0.0f
        ? (1u << pairs[p->ring_pair][0]) | (1u << pairs[p->ring_pair][1]) : 0u;
    if (p->sub_level > 0.0f)
        p->enabled |= 1u << 3;
    total = p->sub_level + p->noise_level + p->ring_level * p->ring_mix;
    p->complexity = 9 + ((p->enabled & 8u) ? 2 : 0) + (c->noise_level > 0 ? 1 : 0)
        + (c->glide_ms > 0 ? 1 : 0) + (c->drift > 0 ? 1 : 0);
    for (unsigned i = 0; i < PRISM_OSCS; i++) {
        p->steps[i] = base && c->osc[i].coarse == base->osc[i].coarse && c->osc[i].fine == base->osc[i].fine
            ? prepared->steps[i] : pitch_ratio(((float)c->osc[i].coarse + 0.01f * (float)c->osc[i].fine) / 12.0f);
        p->widths[i] = (float)c->osc[i].width * 0.01f;
        p->levels[i] = (float)c->osc[i].level * 0.01f;
        p->waves[i] = c->osc[i].wave;
        p->shape[i][0] = (float)c->osc[i].p1 * 0.01f;
        p->shape[i][1] = (float)c->osc[i].p2 * 0.01f;
        p->shape[i][2] = (float)c->osc[i].p3 * 0.01f;
        p->osc_drift[i] = (float)c->osc[i].drift * 0.01f;
        p->key_loss[i] = (float)c->osc[i].key_loss * 0.01f;
        total += p->levels[i];
        if (c->osc[i].level > 0)
            p->enabled |= 1u << i;
    }
    prepare_filters(c, p, base, prepared);
    /* The matrix derives its enabled mask from sends and filter FM. The mix
       has already set the bits for this voice's own audible oscillators. */
    if (base && c->route == base->route && p->global_source == prepared->global_source &&
        p->filter[0].fm_src == prepared->filter[0].fm_src &&
        (p->route == PRISM_SINGLE || p->filter[1].fm_src == prepared->filter[1].fm_src) &&
        c->ring_pair == base->ring_pair && c->ring_src == base->ring_src && c->ring_mod == base->ring_mod &&
        (c->ring_level > 0) == (base->ring_level > 0) &&
        !__builtin_memcmp(c->fm_amount, base->fm_amount, sizeof c->fm_amount) &&
        !__builtin_memcmp(c->fm_type, base->fm_type, sizeof c->fm_type) &&
        !__builtin_memcmp(c->aux_source, base->aux_source, sizeof c->aux_source) &&
        !__builtin_memcmp(c->aux_amount, base->aux_amount, sizeof c->aux_amount) &&
        !__builtin_memcmp(c->aux_type, base->aux_type, sizeof c->aux_type)) {
        p->source_mask = prepared->source_mask;
        p->coupled = prepared->coupled;
        p->ring_mod = prepared->ring_mod;
        p->ring_src = prepared->ring_src;
        p->enabled |= (p->source_mask >> 1) & 15u;
        p->complexity += p->coupled ? 5 : 0;
        for (unsigned k = 0; k < PRISM_OSCS; k++) {
            p->mod_osc[k] = prepared->mod_osc[k];
            p->xmod_osc[k] = prepared->xmod_osc[k];
            if (p->mod_osc[k]) {
                p->enabled |= 1u << k;
                p->complexity += p->xmod_osc[k] ? 9 : 4;
                __builtin_memcpy(p->send[k], prepared->send[k], p->mod_osc[k] * sizeof p->send[k][0]);
            }
        }
    } else {
        prepare_matrix(c, p);
    }
    for (unsigned i = 0; i < PRISM_OSCS; i++) {
        unsigned wav = (unsigned)p->waves[i];
        if (p->enabled & (1u << i))
            p->complexity += p->economy && wav == PRISM_SUPERSAW ? 1 : wav < sizeof cost ? cost[wav] : 1;
    }
    p->dist_type = c->dist_mix && c->dist_amount ? c->dist_type : PRISM_DIST_OFF;
    p->dist_amount = (float)c->dist_amount * 0.01f;
    p->dist_drive = 1.0f + (float)c->dist_boost * 0.03f + p->dist_amount * 6.0f;
    p->dist_mix = (float)c->dist_mix * 0.01f;
    p->dist_shape = (float)c->dist_shape * 0.01f;
    if (p->dist_type)
        p->global_cost += 5;
    if (total > 1.0f) {
        for (unsigned i = 0; i < PRISM_OSCS; i++)
            p->levels[i] /= total;
        p->sub_level /= total;
        p->noise_level /= total;
        p->ring_level /= total;
    }
    p->drift = (float)c->drift * 0.25f;
    p->drift_rate = 0.002f + (float)c->drift_rate * 0.00040f;
    p->age = (float)c->age * 0.06f;
    p->glide_type = c->glide_type;
    p->glide_curve = (float)c->glide_curve * 0.01f;
    int reuse_tune = base && c->half_rate == base->half_rate && c->tune == base->tune;
    p->tune = reuse_tune ? prepared->tune : (440.0f / (float)PRISM_RATE) * pitch_ratio((float)c->tune / 1200.0f);
    int reuse_amp = base && c->half_rate == base->half_rate && c->attack == base->attack &&
        c->decay == base->decay && c->sustain == base->sustain && c->release == base->release &&
        !__builtin_memcmp(&c->envelope[0], &base->envelope[0], sizeof c->envelope[0]);
    if (reuse_amp) {
        p->attack = prepared->attack;
        p->decay = prepared->decay;
        p->sustain = prepared->sustain;
        p->release = prepared->release;
        p->amp_adsr = prepared->amp_adsr;
    } else {
        p->attack = env_rate(c->attack, 4.0f, 2000.0f);
        p->decay = env_rate(c->decay, 4.0f, 2000.0f);
        p->sustain = (float)c->sustain * 0.01f;
        p->release = env_rate(c->release, 12.0f, 4000.0f);
        const int amp[] = {c->attack, c->decay, c->sustain, c->release};
        p->amp_adsr = prism_contour_rates(amp, &c->envelope[0]);
    }
    if (p->amp_adsr.extended)
        p->complexity += 3;
    p->fast_sine = p->enabled == 1u && !p->coupled && !p->filter_env && !p->amp_adsr.extended &&
        p->waves[0] == PRISM_SINE && p->route == PRISM_SINGLE && c->noise_level == 0 && c->ring_level == 0 &&
        p->filter[0].model == PRISM_MOOG && p->filter[0].env_amt == 0.0f && p->filter[0].key == 0.0f &&
        !p->filter[0].fm_src && p->filter[0].drift == 0.0f;
    p->share_ladder = FX2_MODE != FX2_UNSHARE && PRISM_OPT_ENABLED(OPT_UNISON) && p->fast_sine && c->unison > 1 &&
        !c->spread && !c->drift && !c->glide_ms && !p->global_source;
    if (p->fast_sine)
        p->complexity -= p->filter[0].feedback == 0.0f ? 2 : 1;
    if (c->half_rate) {
        if (!reuse_tune)
            p->tune *= 2.0f;
        if (!reuse_amp) {
            p->attack *= 2.0f;
            p->decay *= 2.0f;
            p->release *= 2.0f;
            p->amp_adsr.attack *= 2.0f;
            p->amp_adsr.decay *= 2.0f;
            p->amp_adsr.release *= 2.0f;
            p->amp_adsr.delay *= 0.5f;
            p->amp_adsr.hold *= 0.5f;
        }
    }
    unsigned limit = prism_budget_limit(p, 104u);
    unsigned requested = c->limit > 0 ? (unsigned)c->limit : PRISM_VOICES;
    p->limit = voice_limit(limit < requested ? limit : requested);
}

void prism_prepare(const struct prism_controls *c, struct prism_render_params *p)
{
    prism_prepare_cached(c, p, 0, 0);
}

/* A release below -120 dB of envelope gain has ended for rendering purposes. */
#define QUIET_RELEASE 0.000001f
static inline __attribute__((always_inline)) void basic_amp_step(struct prism_voice *v, const struct prism_render_params *p)
{
    switch (v->stage) {
    case PRISM_ATTACK:
        v->env += p->attack;
        if (v->env >= 1.0f) {
            v->env = 1.0f;
            v->stage = PRISM_DECAY;
        }
        break;
    case PRISM_DECAY:
        v->env -= p->decay * (1.0f - p->sustain);
        if (v->env <= p->sustain) {
            v->env = p->sustain;
            v->stage = PRISM_SUSTAIN;
        }
        break;
    case PRISM_SUSTAIN:
        v->env += (p->sustain - v->env) * 0.004f;
        v->env = fm_flush(v->env);
        break;
    case PRISM_RELEASE:
        v->env -= v->release_step;
        if (v->env <= QUIET_RELEASE) {
            v->env = 0.0f;
            v->stage = PRISM_IDLE;
        }
        break;
    default: break;
    }
}

static inline void amp_step(struct prism_voice *v, const struct prism_render_params *p)
{
    if (p->amp_adsr.extended) {
        if (v->amp_env.stage == PRISM_IDLE && v->stage != PRISM_RELEASE)
            prism_contour_gate(&v->amp_env, 1, 1);
        prism_contour_gate(&v->amp_env, 0, v->stage != PRISM_RELEASE);
        v->env = prism_contour_advance(&v->amp_env, &p->amp_adsr, 1, v->note, v->velocity);
        if (v->amp_env.stage == PRISM_IDLE || (v->stage == PRISM_RELEASE && v->env <= QUIET_RELEASE)) {
            v->env = 0.0f;
            v->stage = PRISM_IDLE;
        }
        return;
    }
    basic_amp_step(v, p);
}

struct velocity_amp {
    float attack, decay, release, gain;
};

static inline int velocity_amp_only(const struct prism_adsr *p)
{
    return p->extended && p->velocity && !p->delay && !p->hold && !p->key && !p->loop && !p->retrig &&
           !p->slope[0] && !p->slope[1] && !p->slope[2];
}

static int prepare_velocity_amp(struct velocity_amp *prepared, const struct prism_voice *v,
                                const struct prism_adsr *p)
{
    if (!velocity_amp_only(p))
        return 0;
    *prepared = (struct velocity_amp){1.0f / p->attack, 1.0f / p->decay, 1.0f / p->release,
        1.0f + p->velocity * (v->velocity - 1.0f)};
    return 1;
}

static inline void velocity_amp_step(struct prism_voice *v, const struct prism_render_params *p,
                                     const struct velocity_amp *prepared)
{
    struct prism_contour *e = &v->amp_env;
    float elapsed = e->elapsed + 1.0f;
    float duration, target;
    if (v->stage != PRISM_RELEASE) {
        switch (e->stage) {
        case PRISM_SUSTAIN:
            e->value = p->amp_adsr.sustain;
            v->env = e->output = e->value * prepared->gain;
            return;
        case PRISM_ATTACK: duration = prepared->attack; target = 1.0f; break;
        case PRISM_DECAY: duration = prepared->decay; target = p->amp_adsr.sustain; break;
        default: goto reference;
        }
    } else if (e->stage == PRISM_RELEASE) {
        duration = prepared->release;
        target = 0.0f;
    } else {
        goto reference;
    }

    /* A boundary can carry fractional sample time into another stage. */
    if (duration - e->elapsed > 1.0f && elapsed < duration) {
        e->elapsed = elapsed;
        e->value = e->from + (elapsed / duration) * (target - e->from);
        v->env = e->output = e->value * prepared->gain;
        if (v->stage == PRISM_RELEASE && v->env <= QUIET_RELEASE) {
            v->env = 0.0f;
            v->stage = PRISM_IDLE;
        }
        return;
    }
reference:
    amp_step(v, p);
}

static float glide_pitch(struct prism_voice *v, const struct prism_render_params *p, unsigned advance)
{
    if (v->glide_total && v->glide_elapsed < v->glide_total) {
        float t = (float)v->glide_elapsed / (float)v->glide_total;
        if (p->glide_type == 2)
            t = t * (2.0f - t);
        float curved = p->glide_curve >= 0.0f ? t * t : t * (2.0f - t);
        t += fm_fabsf(p->glide_curve) * (curved - t);
        v->pitch_note = v->glide_start + ((float)v->note - v->glide_start) * t;
        if (p->glide_type == 3)
            v->pitch_note = fm_floorf(v->pitch_note + 0.5f);
        v->glide_elapsed += advance;
    } else {
        v->pitch_note = (float)v->note;
    }
    return v->pitch_note;
}

#include "voice_oscillators.h"

#include "render_voices.h"

#include "render_output.h"
