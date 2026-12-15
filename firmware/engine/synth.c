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
                v->velocity = (float)velocity / 127.0f;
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

static struct prism_filter_control filter_controls(const struct prism_controls *c, unsigned k)
{
    struct prism_filter_control f = c->filter[k];
    if (k == 0) {
        f.cutoff = c->cutoff;
        f.resonance = c->resonance;
        f.drive = c->drive;
        f.mode = c->filter_mode;
    } else if (k == 1) {
        f.cutoff = (int)bounded((float)(f.cutoff + c->filter_link), 0.0f, 100.0f);
    }
    if (k < 2 && (c->route == PRISM_SERIAL4 || c->route == PRISM_SERIAL6)) {
        if (f.model <= PRISM_DIODE)
            f.mode = c->route == PRISM_SERIAL6 && k == 0 ? 0 : 3;
        else if (f.model == PRISM_BIQUAD || f.model == PRISM_SALLEN_KEY)
            f.mode = 0;
    }
    if (k < 2 && c->route == PRISM_LP_HP)
        f.mode = k == 0 ? 0 : 2;
    if (!c->drift)
        f.drift = 0;
    return f;
}

static int same_filter(const struct prism_controls *c, const struct prism_controls *base, unsigned k)
{
    if (k < 2 && (c->route != base->route || c->half_rate != base->half_rate))
        return 0;
    if (k == 0 && (c->cutoff != base->cutoff || c->resonance != base->resonance ||
                   c->drive != base->drive || c->filter_mode != base->filter_mode))
        return 0;
    if ((k == 1 && c->filter_link != base->filter_link) || (k == 2 && !base->f3_on))
        return 0;
    return (!c->filter[k].drift || (c->drift == 0) == (base->drift == 0)) &&
           !__builtin_memcmp(&c->filter[k], &base->filter[k], sizeof c->filter[k]);
}

static void prepare_filters(const struct prism_controls *c, struct prism_render_params *p,
                            const struct prism_controls *base, const struct prism_render_params *prepared)
{
    static const unsigned cost[] = {0, 1, 1, 1, 2, 9, 5};
    p->route = c->route;
    p->mix = (float)c->filter_mix * 0.01f;
    p->filter_env = 0;
    p->global_cost = 0;
    p->global_source = 0;
    for (unsigned k = 0; k < 3; k++) {
        if (k == 1 && c->route == PRISM_SINGLE)
            continue;
        if (k == 2 && !c->f3_on) {
            p->filter[k].model = -1;
            continue;
        }
        struct prism_filter_control f = filter_controls(c, k);
        if (base && same_filter(c, base, k))
            p->filter[k] = prepared->filter[k];
        else
            filter_prepare(&p->filter[k], &f, k < 2 && c->half_rate);
        unsigned weight = (c->route != PRISM_SINGLE && k == 1 ? 8u : 0u) + cost[f.model];
        if (f.fm_amt || f.key || f.env_amt || (f.drift && c->drift))
            weight += 3;
        if (k < 2) {
            p->filter_env_source[k] = f.env_source;
            p->filter_env |= f.env_amt && !f.env_source;
            p->complexity += (int)weight;
        } else {
            p->global_source = f.fm_amt ? f.fm_src : PRISM_OFF;
            p->global_cost += 5 + (int)weight;
        }
    }
    if (base && c->half_rate == base->half_rate &&
        !__builtin_memcmp(c->filter_adsr, base->filter_adsr, sizeof c->filter_adsr) &&
        !__builtin_memcmp(&c->envelope[1], &base->envelope[1], sizeof c->envelope[1])) {
        p->filter_adsr = prepared->filter_adsr;
    } else {
        p->filter_adsr = prism_contour_rates(c->filter_adsr, &c->envelope[1]);
        if (c->half_rate) {
            p->filter_adsr.attack *= 2.0f;
            p->filter_adsr.decay *= 2.0f;
            p->filter_adsr.release *= 2.0f;
            p->filter_adsr.delay *= 0.5f;
            p->filter_adsr.hold *= 0.5f;
        }
    }
    if (p->filter_env)
        p->complexity += p->filter_adsr.extended ? 4 : 1;
    p->env5_adsr = base && !__builtin_memcmp(c->env5_adsr, base->env5_adsr, sizeof c->env5_adsr) &&
        !__builtin_memcmp(&c->envelope[2], &base->envelope[2], sizeof c->envelope[2])
        ? prepared->env5_adsr : prism_contour_rates(c->env5_adsr, &c->envelope[2]);
    if (c->f3_on) {
        p->env5_key = c->env5_key;
    }
}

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
        v->glide_elapsed >= v->glide_total && v->filters[0].model_tag == PRISM_MOOG + 1u &&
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

void prism_render_lane_measured(struct prism_voice *voices, unsigned count, const struct prism_render_params *base_params,
                           const struct prism_render_params *const *per_voice,
                           float *mix, float *right, float *mod, unsigned frames,
                                struct prism_profile *profile, unsigned mask)
{
    uint32_t (*clock)(void) = profile ? profile->clock : 0;
    for (unsigned i = 0; i < frames; i++) {
        mix[i] = 0.0f;
        if (right)
            right[i] = 0.0f;
        if (mod)
            mod[i] = 0.0f;
    }
    for (unsigned j = 0; j < count; j++) {
        if (!(mask & (1u << j)))
            continue;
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
                mask &= ~group;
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
            if (!gliding && p->mod_osc[k] && !p->xmod_osc[k] &&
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
        if (p->fast_sine && !sliding && !gliding && !mod && v->tail == 0.0f &&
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
        if (!oversampled_pm && !mod && !sliding && !gliding &&
            !p->amp_adsr.extended && !p->filter_env &&
            v->stage != PRISM_IDLE && render_ram_sines(v, p, f, filter, dynamic, mix, right, frames, profile))
            continue;
        if (!mod && !gliding && v->stage != PRISM_IDLE) {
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
        unsigned delay_paths = !mod && !gliding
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
        int tail_only = FX_PM_LOCAL && v->stage == PRISM_IDLE && p->coupled && !p->filter_env;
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
                !dynamic && !sliding && !gliding && !mod && v->tail == 0.0f &&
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

static inline __attribute__((always_inline)) float limit_sample(float x)
{
    if (!(x >= -16.0f && x <= 16.0f))
        return x < -16.0f ? -1.0f : x > 16.0f ? 1.0f : 0.0f;
    float magnitude = fm_fabsf(x);
    if (magnitude <= 0.75f)
        return x;
    float excess = magnitude - 0.75f;
    float y = 0.75f + excess / (1.0f + 4.0f * excess);
    return x < 0.0f ? -y : y;
}

struct output_ramp {
    float gain, left, right, step, left_step, right_step;
};

static PRISM_HOT void output_dry(int32_t *stereo, const float *a, const float *ar,
                                 const float *b, const float *br, unsigned frames,
                                 struct output_ramp ramp)
{
    int mono = a == ar && b == br;
    for (unsigned i = 0; i < frames; i++) {
        ramp.gain += ramp.step;
        ramp.left += ramp.left_step;
        ramp.right += ramp.right_step;
        float l = limit_sample((a[i] + b[i]) * ramp.gain);
        float r = mono ? l : limit_sample((ar[i] + br[i]) * ramp.gain);
        stereo[2 * i] = (int32_t)((l * 8388607.0f) * ramp.left);
        stereo[2 * i + 1] = (int32_t)((r * 8388607.0f) * ramp.right);
    }
}

#include "bench_float.h"
#include "fx_impl.h"
#include "fx_block.h"
#include "output_split.h"

static inline struct prism_stereo output_f3(
    struct prism_synth *synth, const struct prism_render_params *p, struct prism_filter *filter,
    const struct filter_ramp *ramp, int dynamic, int sliding, int note,
    const float *mod_a, const float *mod_b, unsigned i, struct prism_stereo x)
{
    float env = p->env5_adsr.extended
        ? prism_contour_advance(&synth->env5, &p->env5_adsr, 1, note, synth->env5_velocity)
        : contour_step(&synth->env5, &p->env5_adsr);
    if (dynamic && !(i & 15u)) {
        float mod = mod_a && mod_b ? mod_a[i] + mod_b[i] : 0.0f;
        filter_update(filter, &synth->global_filter[0], &p->filter[2], (float)note, env, mod,
                      p->drift * synth->filter_drift);
    }
    if (sliding)
        filter_ramp_step(filter, ramp);
    x.l = filter_sample(&synth->global_filter[0], filter, x.l);
    x.r = filter_sample(&synth->global_filter[1], filter, x.r);
    synth->global_dc[0] = fm_flush(synth->global_dc[0] + 0.001f * (x.l - synth->global_dc[0]));
    synth->global_dc[1] = fm_flush(synth->global_dc[1] + 0.001f * (x.r - synth->global_dc[1]));
    return (struct prism_stereo){x.l - synth->global_dc[0], x.r - synth->global_dc[1]};
}

static inline struct output_ramp output_gain_ramp(struct prism_synth *synth, unsigned frames,
                                                  unsigned master, int level, int pan)
{
    float gain = (float)master * (0.84f / 4096.0f) * (float)level * 0.01f;
    float left = pan > 0 ? (float)(100 - pan) * 0.01f : 1.0f;
    float right = pan < 0 ? (float)(100 + pan) * 0.01f : 1.0f;
    float step = frames ? 1.0f / (float)frames : 0.0f;
    float start_l = synth->output_gain != 0.0f ? synth->output_pan_l : left;
    float start_r = synth->output_gain != 0.0f ? synth->output_pan_r : right;
    struct output_ramp ramp = {synth->output_gain, start_l, start_r,
        (gain - synth->output_gain) * step, (left - start_l) * step, (right - start_r) * step};
    synth->output_gain = gain;
    synth->output_pan_l = left;
    synth->output_pan_r = right;
    return ramp;
}

static inline void output_reset_distortion(struct prism_synth *s, unsigned model)
{
    if (s->dist_tag != model) {
        s->distortion[0] = s->distortion[1] = (struct prism_dist_state){0};
        s->dist_tag = model;
    }
}

static inline void output_disable_f3(struct prism_synth *s)
{
    if (s->global_tag) {
        for (unsigned k = 0; k < 2; k++) {
            s->global_filter[k].model_tag = 0;
            s->global_dc[k] = 0.0f;
        }
        s->global_tag = 0;
    }
}

static void output_filter_begin(struct prism_synth *synth, const struct prism_render_params *p,
                                unsigned frames, int filter_on, struct prism_filter *filter,
                                struct filter_ramp *cutoff_ramp, int *dynamic, int *sliding, int *note)
{
    *dynamic = *sliding = 0;
    *note = synth->env5_note;
    if (filter_on) {
        *filter = p->filter[2];
        *dynamic = filter->key != 0.0f || filter->env_amt != 0.0f || filter->fm_src || filter->drift != 0.0f;
        if (filter->drift != 0.0f)
            synth->filter_drift += p->drift_rate * (random_bipolar(&synth->filter_random) - synth->filter_drift);
        if (filter->key != 0.0f && synth->held_count) {
            unsigned key = 0;
            for (unsigned i = 1; i < synth->held_count; i++) {
                if (p->env5_key ? synth->held[i].note > synth->held[key].note
                    : synth->press_age - synth->held[i].age < synth->press_age - synth->held[key].age)
                    key = i;
            }
            *note = synth->env5_note = synth->held[key].note;
        }
        for (unsigned k = 0; k < 2; k++)
            filter_reset(&synth->global_filter[k], filter);
        if (!*dynamic)
            *sliding = filter_ramp_start(filter, &synth->global_filter[0], cutoff_ramp, frames);
        synth->global_tag = 1;
    } else {
        output_disable_f3(synth);
    }
}

#if PRISM_ALT_REVERB
#include "fx_overlap.h"
#endif

static void output_chain(struct prism_synth *synth, const struct prism_render_params *p,
                        const struct prism_fx_config *fx, int32_t *stereo,
                     const float *a, const float *ar, const float *b, const float *br,
                     const float *mod_a, const float *mod_b, unsigned frames, unsigned master, int level, int pan, int allow_worker)
{
    int filter_on = p && p->filter[2].model >= 0;
    unsigned fx_model = p ? (unsigned)p->dist_type : 0u;
    unsigned effects = fx && synth->fx.memory ? fx->mask : 0;
    struct prism_fx_config changed_fx;
    if (fx) {
        unsigned options = fx->options;
#ifdef PRISM_FX2_TRIAL
        if (FX2_MODE == FX2_LITE || FX2_MODE == FX2_BOTH)
            options |= PRISM_FX_LITE;
        if (FX2_MODE == FX2_MERGE || FX2_MODE == FX2_BOTH)
            options |= PRISM_FX_MERGE_COMP;
#endif
        if (options != fx->options || ((options & PRISM_FX_LITE) && fx->stages > 4u)) {
            changed_fx = *fx;
            changed_fx.options = options;
            if ((options & PRISM_FX_LITE) && changed_fx.stages > 4u)
                changed_fx.stages = 4u;
            fx = &changed_fx;
        }
    }
    if (fx && (effects || synth->fx.active))
        fx_begin(&synth->fx, fx);
    struct output_ramp ramp = output_gain_ramp(synth, frames, master, level, pan);
    struct prism_filter filter = {0};
    struct filter_ramp cutoff_ramp;
    int dynamic, sliding, note;
    output_reset_distortion(synth, fx_model);
    output_filter_begin(synth, p, frames, filter_on, &filter, &cutoff_ramp, &dynamic, &sliding, &note);

#if defined(PRISM_FX2_TRIAL) || FX_FUSE_PHASER
    if (FX_FUSE_PHASER && !filter_on && !fx_model && effects == PRISM_FX_PHASER &&
        !(fx->options & PRISM_FX_BLOCK_LFO)) {
        PRISM_HOT_CALL(fx_fused_phaser)(&synth->fx, fx, stereo, a, ar, b, br, frames, ramp);
        return;
    }
#endif
#ifdef PRISM_FX2_TRIAL
    if (!filter_on && !fx_model && !effects && frames <= FX_BLOCK_FRAMES &&
        FX2_MODE >= FX2_ID_SERIAL && FX2_MODE <= FX2_ID_REPLAY) {
        if (FX2_MODE != FX2_ID_SERIAL) {
            float *l = synth->effect_bus[0], *r = synth->effect_bus[1];
            for (unsigned i = 0; i < frames; i++) {
                l[i] = a[i] + b[i];
                r[i] = ar[i] + br[i];
            }
            if (FX2_MODE == FX2_ID_REPLAY) {
                /* Measure a full plain stereo identity traversal between gather and emit. */
                for (unsigned i = 0; i < frames; i++) {
                    volatile float *left = &l[i], *right = &r[i];
                    *left = *left;
                    *right = *right;
                }
            }
            fx_emit_block(&synth->fx, FX2_MODE >= FX2_ID_DISPATCH ? fx : 0, stereo, l, r, frames, ramp);
            return;
        }
        /* Deliberately use the serial path for an identity effect. */
    } else
#endif
    if (!filter_on && !fx_model && !effects) {
        PRISM_HOT_CALL(output_dry)(stereo, a, ar, b, br, frames, ramp);
        return;
    }
    int split_resonant = PRISM_M89_ENABLED(M89_OUTPUT) || ((FX_FLAGS & FX_F3_SPLIT) && fx_model && effects);
    int split_model = filter.model == PRISM_MOOG ||
        (split_resonant && (filter.model == PRISM_BIQUAD || filter.model == PRISM_SALLEN_KEY));
    if (allow_worker && output_worker_run && filter_on && split_model && !sliding && frames == 256u) {
        output_split(synth, p, fx, stereo, a, ar, b, br, mod_a, mod_b, ramp,
                     filter, dynamic, note, fx_model, effects, frames);
        return;
    }
    if ((FX_FLAGS & FX_FRONT) && frames <= FX_BLOCK_FRAMES && (fx_model || filter_on)) {
        float *l = synth->effect_bus[0], *r = synth->effect_bus[1];
        for (unsigned i = 0; i < frames; i++) {
            l[i] = a[i] + b[i];
            r[i] = ar[i] + br[i];
        }
        if (fx_model)
            for (unsigned i = 0; i < frames; i++) {
                l[i] = distortion_sample(&synth->distortion[0], p, l[i]);
                r[i] = distortion_sample(&synth->distortion[1], p, r[i]);
            }
        if (filter_on)
            for (unsigned i = 0; i < frames; i++) {
                struct prism_stereo y = output_f3(synth, p, &filter, &cutoff_ramp, dynamic, sliding,
                                                  note, mod_a, mod_b, i, (struct prism_stereo){l[i], r[i]});
                l[i] = y.l;
                r[i] = y.r;
            }
        fx_emit_block(&synth->fx, effects ? fx : 0, stereo, l, r, frames, ramp);
        return;
    }
    int block_effects = FX_BLOCK_ENABLED && effects && frames <= FX_BLOCK_FRAMES;
    for (unsigned i = 0; i < frames; i++) {
        float l = a[i] + b[i], r = ar[i] + br[i];
        if (fx_model) {
            l = distortion_sample(&synth->distortion[0], p, l);
            r = distortion_sample(&synth->distortion[1], p, r);
        }
        if (filter_on) {
            struct prism_stereo y = output_f3(synth, p, &filter, &cutoff_ramp, dynamic, sliding,
                                              note, mod_a, mod_b, i, (struct prism_stereo){l, r});
            l = y.l;
            r = y.r;
        }
        if (block_effects) {
            synth->effect_bus[0][i] = l;
            synth->effect_bus[1][i] = r;
            continue;
        }
        if (effects) {
            struct prism_stereo wet = fx_chain(&synth->fx, fx, (struct prism_stereo){l, r});
            l = wet.l;
            r = wet.r;
        }
        ramp.gain += ramp.step;
        ramp.left += ramp.left_step;
        ramp.right += ramp.right_step;
        float sample = limit_sample(l * ramp.gain) * 8388607.0f;
        stereo[2 * i] = (int32_t)(sample * ramp.left);
        float sample_r = limit_sample(r * ramp.gain) * 8388607.0f;
        stereo[2 * i + 1] = (int32_t)(sample_r * ramp.right);
    }
    if (block_effects)
        fx_emit_block(&synth->fx, fx, stereo, synth->effect_bus[0], synth->effect_bus[1], frames, ramp);
}

void prism_output_chain(struct prism_synth *synth, const struct prism_render_params *p,
                        const struct prism_fx_config *fx, int32_t *stereo,
                        const float *a, const float *ar, const float *b, const float *br,
                        const float *mod_a, const float *mod_b, unsigned frames, unsigned master, int level, int pan)
{
    output_chain(synth, p, fx, stereo, a, ar, b, br, mod_a, mod_b, frames, master, level, pan, 1);
}

void prism_output_chain_serial(struct prism_synth *synth, const struct prism_render_params *p,
                               const struct prism_fx_config *fx, int32_t *stereo,
                               const float *a, const float *ar, const float *b, const float *br,
                               const float *mod_a, const float *mod_b, unsigned frames, unsigned master, int level, int pan)
{
    output_chain(synth, p, fx, stereo, a, ar, b, br, mod_a, mod_b, frames, master, level, pan, 0);
}

void prism_output_fx(struct prism_synth *synth, const struct prism_render_params *p, int32_t *stereo,
                     const float *a, const float *ar, const float *b, const float *br,
                     const float *mod_a, const float *mod_b, unsigned frames, unsigned master, int level, int pan)
{
    prism_output_chain(synth, p, 0, stereo, a, ar, b, br, mod_a, mod_b, frames, master, level, pan);
}

void prism_output_bus(struct prism_synth *synth, int32_t *stereo, const float *a, const float *ar,
                      const float *b, const float *br, unsigned frames, unsigned master, int level, int pan)
{
    prism_output_fx(synth, 0, stereo, a, ar, b, br, 0, 0, frames, master, level, pan);
}

void prism_output(struct prism_synth *synth, int32_t *stereo, const float *a, const float *b,
                  unsigned frames, unsigned master, int level, int pan)
{
    prism_output_bus(synth, stereo, a, a, b, b, frames, master, level, pan);
}

#ifdef PRISM_BENCH
#ifdef PRISM_PRIMITIVES_ONLY
#include "../src/bench/primitives.h"
#else
#include "../src/bench/kernels.h"
#endif
#endif
