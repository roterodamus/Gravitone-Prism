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
    for (unsigned i = 0; i < copies; i++) {
        struct prism_voice *v = allocate_voice(s, source, note, velocity, limit, 0, c->steal);
        float position = copies == 1 ? 0.0f : 2.0f * (float)i / (float)(copies - 1u) - 1.0f;
        float pan = position * (float)c->spread * 0.01f;
        v->cents = position * (float)c->detune * 0.45f;
        v->pan_l = pan > 0.0f ? 1.0f - pan : 1.0f;
        v->pan_r = pan < 0.0f ? 1.0f + pan : 1.0f;
        v->group_gain = 1.0f / fm_sqrtf((float)copies);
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

static void prepare_filters(const struct prism_controls *c, struct prism_render_params *p)
{
    static const unsigned cost[] = {0, 1, 1, 1, 2, 9, 5};
    p->route = c->route;
    p->mix = (float)c->filter_mix * 0.01f;
    p->filter_env = 0;
    p->global_cost = 0;
    p->global_source = 0;
    for (unsigned k = 0; k < 3; k++) {
        struct prism_filter_control f = c->filter[k];
        if (k == 0) {
            f.cutoff = c->cutoff;
            f.resonance = c->resonance;
            f.drive = c->drive;
            f.mode = c->filter_mode;
        } else if (k == 1 && c->route != PRISM_SINGLE) {
            f.cutoff = (int)bounded((float)(f.cutoff + c->filter_link), 0.0f, 100.0f);
        }
        if (k == 1 && c->route == PRISM_SINGLE)
            continue;
        if (k == 2 && !c->f3_on) {
            p->filter[k].model = -1;
            continue;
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
    p->filter_adsr = prism_contour_rates(c->filter_adsr, &c->envelope[1]);
    if (p->filter_env)
        p->complexity += p->filter_adsr.extended ? 4 : 1;
    p->env5_adsr = prism_contour_rates(c->env5_adsr, &c->envelope[2]);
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

unsigned prism_budget_limit(const struct prism_render_params *p, unsigned points)
{
    unsigned fixed = (unsigned)p->global_cost;
    unsigned variable = points > fixed ? points - fixed : 0;
    unsigned cost = p->fast_sine ? 6u : (unsigned)p->complexity;
    return voice_limit((variable << p->half_rate) / cost);
}

void prism_prepare(const struct prism_controls *c, struct prism_render_params *p)
{
    static const uint8_t cost[] = {0, 1, 2, 1, 3, 2, 2, 5, 3, 5, 5, 1, 3, 2, 2, 5, 3, 3, 4, 5, 4, 5};
    static const unsigned pairs[][2] = {{0, 1}, {1, 2}, {0, 2}, {3, 0}};
    float total = 0.0f;
    p->half_rate = c->half_rate;
    p->economy = c->economy;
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
        p->steps[i] = pitch_ratio(((float)c->osc[i].coarse + 0.01f * (float)c->osc[i].fine) / 12.0f);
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
    prepare_filters(c, p);
    prepare_matrix(c, p);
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
    p->tune = (440.0f / (float)PRISM_RATE) * pitch_ratio((float)c->tune / 1200.0f);
    p->attack = env_rate(c->attack, 4.0f, 2000.0f);
    p->decay = env_rate(c->decay, 4.0f, 2000.0f);
    p->sustain = (float)c->sustain * 0.01f;
    p->release = env_rate(c->release, 12.0f, 4000.0f);
    const int amp[] = {c->attack, c->decay, c->sustain, c->release};
    p->amp_adsr = prism_contour_rates(amp, &c->envelope[0]);
    if (p->amp_adsr.extended)
        p->complexity += 3;
    p->fast_sine = p->enabled == 1u && !p->coupled && !p->filter_env && !p->amp_adsr.extended &&
        p->waves[0] == PRISM_SINE && p->route == PRISM_SINGLE && c->noise_level == 0 && c->ring_level == 0 &&
        p->filter[0].model == PRISM_MOOG && p->filter[0].env_amt == 0.0f && p->filter[0].key == 0.0f &&
        !p->filter[0].fm_src && p->filter[0].drift == 0.0f;
    p->share_ladder = PRISM_OPT_ENABLED(OPT_UNISON) && p->fast_sine && c->unison > 1 &&
        !c->spread && !c->drift && !c->glide_ms && !p->global_source;
    if (p->fast_sine)
        p->complexity -= p->filter[0].feedback == 0.0f ? 2 : 1;
    if (c->half_rate) {
        p->tune *= 2.0f;
        p->attack *= 2.0f;
        p->decay *= 2.0f;
        p->release *= 2.0f;
        struct prism_adsr *rates[] = {&p->amp_adsr, &p->filter_adsr};
        for (unsigned k = 0; k < 2; k++) {
            rates[k]->attack *= 2.0f;
            rates[k]->decay *= 2.0f;
            rates[k]->release *= 2.0f;
            rates[k]->delay *= 0.5f;
            rates[k]->hold *= 0.5f;
        }
    }
    unsigned limit = prism_budget_limit(p, 104u);
    unsigned requested = c->limit > 0 ? (unsigned)c->limit : PRISM_VOICES;
    p->limit = voice_limit(limit < requested ? limit : requested);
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

static inline float model_oscillator(struct prism_osc *osc, struct model_frame *f, float offset)
{
    f->offset = offset;
    f->phase = offset == 0.0f ? osc->phase : wrap_turn(osc->phase + offset);
    float sample = model_sample(&osc->state, osc->wave, f);
    if (osc->fade) {
        float cross = (float)(FADE_FRAMES - osc->fade + 1u) / (float)FADE_FRAMES;
        sample += cross * (model_sample(&osc->incoming, osc->next, f) - sample);
        if (!--osc->fade) {
            osc->wave = osc->next;
            osc->state = osc->incoming;
        }
    }
    float phase = osc->phase + f->dt;
    osc->phase = phase >= 1.0f ? phase - 1.0f : phase;
    if (osc->wave >= PRISM_FM || (osc->fade && osc->next >= PRISM_FM))
        osc->dc = fm_flush(osc->dc + (sample - osc->dc) * 0.0015f);
    else if (osc->dc != 0.0f)
        osc->dc = fm_fabsf(osc->dc) > 1.0e-5f ? osc->dc * 0.9985f : 0.0f;
    sample -= osc->dc;
    return sample;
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
        float harmonics[] = {(270.0f + 680.0f * f->p1) * f->inv / (PRISM_RATE >> p->half_rate),
                             (850.0f + 2050.0f * f->p2) * f->inv / (PRISM_RATE >> p->half_rate)};
        for (unsigned i = 0; i < 2; i++) {
            float h = bounded(harmonics[i], 1.0f, 128.0f);
            float k0 = fm_floorf(h);
            float gain = (h + 1.0f) * dt < 0.46f ? 0.32f : 0.0f;
            f->formant_h[i] = k0;
            f->formant_weight[i] = gain * (1.0f - (h - k0));
            f->formant_neighbor[i] = gain * (h - k0);
        }
    }

}

static void begin_model(struct prism_osc *osc, enum prism_wave wave)
{
    osc->next = wave;
    osc->fade = FADE_FRAMES;
    osc->incoming = (struct prism_model_state){.random = osc->state.random ^ 0x5069B31Du,
        .walk = osc->state.walk, .string = osc->state.string};
    for (unsigned i = 0; i < 6; i++)
        osc->incoming.saw_phase[i] = wrap_turn(osc->phase + (float)i * (1.0f / 6.0f));
    osc->incoming.table_phase[0] = phase_word(wrap_turn(osc->phase + 0.25f));
    osc->incoming.table_phase[1] = phase_word(wrap_turn(osc->phase + 0.75f));
}

static float coupled_oscillator(struct prism_voice *v, const struct prism_render_params *p,
                                unsigned k, struct model_frame *frame, unsigned sample,
                                struct prism_profile *profile)
{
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
    phase = bounded(phase, -0.5f, 0.5f) * frame->pm_scale;
    if (frame->pm_step) {
        uint32_t offset = phase < 0.0f ? 0u - phase_word(-phase) : phase_word(phase);
        uint32_t word = frame->pm_phase + offset;
        frame->pm_phase += frame->pm_step;
        return pm_sine(word);
    }
    if (!p->xmod_osc[k])
        return model_oscillator(&v->osc[k], frame, phase);

    /* Approximate 2^x for |x| <= 1. Third order keeps the per-sample path bounded. */
    pitch = bounded(pitch, -1.0f, 1.0f);
    float factor = 1.0f + pitch * (0.693147f + pitch * (0.240227f + pitch * 0.055504f));
    struct prism_osc *osc = &v->osc[k];
    if (osc->wave == PRISM_SINE && !osc->fade && osc->dc == 0.0f) {
        /* Sine does not read the generic model's width, inverse period or sync state. */
        float out = sine_turn(osc->phase + phase);
        float next = osc->phase + bounded(frame->dt * factor, 0.000001f, 0.45f);
        osc->phase = next >= 1.0f ? next - 1.0f : next;
        return out;
    }
    float dt = frame->dt, inv = frame->inv, width = frame->width;
    float fm_step = frame->fm_step, sync_step = frame->sync_step, sync_inv = frame->sync_inv;
    frame->dt = bounded(dt * factor, 0.000001f, 0.45f);
    if (v->osc[k].fade || v->osc[k].wave != PRISM_SINE)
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
    float result = model_oscillator(&v->osc[k], frame, phase);
    frame->dt = dt;
    frame->inv = inv;
    frame->width = width;
    frame->fm_step = fm_step;
    frame->sync_step = sync_step;
    frame->sync_inv = sync_inv;
    frame->speed = 0.0f;
    return result;
}

/* The default voice needs no sample-rate route dispatch or modulation scratch. */
static PRISM_HOT unsigned render_sine_ladder(struct prism_voice *v, const struct prism_render_params *p,
                                            float step, float *mix, float *right, unsigned frames)
{
    float phase = v->osc[0].phase;
    float gain_l = v->pan_l, gain_r = v->pan_r;
    float velocity_gain = v->velocity * v->group_gain;
    int steady = v->stage == PRISM_SUSTAIN && v->env == p->sustain;
    unsigned frame = 0;
    for (; frame < frames && v->stage != PRISM_IDLE; frame++) {
        float sine = PRISM_OPT_ENABLED(OPT_SINE) ? dsp_lookup(prism_sine_table, phase * 512.0f)
            : fm_sin_pi((phase < 0.5f ? phase : phase - 1.0f) * FM_TWO_PI);
        phase += step;
        if (phase >= 1.0f)
            phase -= 1.0f;
        float signal = ladder_step(p->levels[0] * sine, v->filters[0].z, &p->filter[0]);
        if (!steady)
            basic_amp_step(v, p);
        v->last = signal * (v->env * velocity_gain);
        mix[frame] += right ? v->last * gain_l : v->last;
        if (right)
            right[frame] += v->last * gain_r;
    }
    v->osc[0].phase = phase;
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
        float pitch = p->tune * pitch_ratio(v->cents / 1200.0f) * pitch_ratio((v->pitch_note - 69.0f) / 12.0f);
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

void prism_render_lane_measured(struct prism_voice *voices, unsigned count, const struct prism_render_params *base_params,
                           const struct prism_render_params *const *per_voice,
                           float *mix, float *right, float *mod, unsigned frames,
                                struct prism_profile *profile, unsigned mask)
{
    uint32_t (*clock)(void) = profile ? profile->clock : 0;
    static const unsigned pairs[][2] = {{0, 1}, {1, 2}, {0, 2}, {3, 0}};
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
                if (clock) {
                    profile->kernel_blocks += (unsigned)__builtin_popcount(group);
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
        float tuning = p->tune * pitch_ratio(v->cents / 1200.0f);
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
            if (clock) {
                profile->kernel_blocks++;
                profile->fast_ticks += clock() - mark;
                profile->fast_samples += rendered;
            }
            if (measure_block) {
                profile->uncoupled.ticks += clock() - block_start;
                profile->uncoupled.count++;
            }
            continue;
        }
        if (!mod && !sliding && !gliding &&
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
                if (try_voice_block(v, p, &block, mix, right, frames, profile)) {
                    if (measure_block) {
                        profile->uncoupled.ticks += clock() - block_start;
                        profile->uncoupled.count++;
                    }
                    continue;
                }
            } else if (!sliding && !v->tail && try_sparse_pm(v, p, f, filter, mix, right, frames, pitch, profile)) {
                continue;
            }
        }
        if (clock)
            profile->general_blocks++;
        int steady = !p->amp_adsr.extended && v->stage == PRISM_SUSTAIN && v->env == p->sustain;
        float amplitude = v->env * v->velocity * v->group_gain;
        int noise_on = p->noise_level > 0.0f || (p->source_mask & (1u << PRISM_SRC_NOISE));
        int ring_on = p->ring_level > 0.0f || (p->source_mask & (1u << PRISM_SRC_RING));
        if (p->filter_env)
            prism_contour_gate(&v->filter_env, 0, v->stage != PRISM_RELEASE && v->stage != PRISM_IDLE);
        /* Enabled sources overwrite their entries every sample. Disabled entries stay zero. */
        float source[PRISM_SOURCES] = {0};
        float tail = v->tail;
        for (unsigned i = 0; i < frames; i++) {
            if (v->stage == PRISM_IDLE && tail == 0.0f)
                break;
            float signal = 0.0f, signal_r = 0.0f;
            if (v->stage != PRISM_IDLE) {
                int sample_profile = clock && (i & 31u) == 15u;
                uint32_t mark = sample_profile ? clock() : 0;
                if (gliding && i && !(i & 15u)) {
                    note = glide_pitch(v, p, 16u);
                    pitch = tuning * pitch_ratio((note - 69.0f) / 12.0f);
                    for (unsigned k = 0; k < PRISM_OSCS; k++)
                        if (p->enabled & (1u << k))
                            voice_pitch(&f[k], v, p, k, pitch);
                }
                for (unsigned k = 0; k < PRISM_OSCS; k++) {
                    if (p->enabled & (1u << k)) {
                        float y =
#ifdef PRISM_M84_TRIAL
                            (phase_only & (1u << k)) ? phase_only_oscillator(v, k, p, &f[k], pair_sends) :
#endif
                            p->mod_osc[k] ? coupled_oscillator(v, p, k, &f[k], i, sample_profile ? profile : 0)
                            : model_oscillator(&v->osc[k], &f[k], 0.0f);
                        source[PRISM_SRC_OSC1 + k] = y;
                        signal += p->levels[k] * y;
                    }
                }
                if (p->enabled & 8u) {
                    float dt = pitch * p->sub_step;
                    source[PRISM_SRC_SUB] = wave_sample(p->sub_model ? PRISM_PULSE : PRISM_SINE, v->sub_phase, dt,
                        1.0f / dt, bounded(p->sub_width, dt, 1.0f - dt));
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
                    const unsigned *pair = pairs[p->ring_pair];
                    float scale = p->ring_src
                        ? 1.0f + p->ring_mod * bounded(v->previous[p->ring_src], -1.0f, 1.0f) : 1.0f;
                    source[PRISM_SRC_RING] = source[1u + pair[0]] * source[1u + pair[1]] * scale;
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
                            filter_update(&filter[k], &v->filters[k], base, v->pitch_note,
                                p->filter_env_source[k] >= 2 ? v->extra_env[p->filter_env_source[k] - 2]
                                : p->filter_env_source[k] ? v->env
                                : p->filter_adsr.extended ? v->filter_env.output : v->filter_env.value,
                                v->previous[base->fm_src], p->drift * v->drift[k]);
                            if (measure_fm) {
                                profile->filter_fm[k].ticks += clock() - fm_start;
                                profile->filter_fm[k].count++;
                            }
                        }
                    }
                }
                if (sliding)
                    for (unsigned k = 0; k < filter_count; k++)
                        if (sliding & (1u << k))
                            filter_ramp_step(&filter[k], &ramp[k]);
                if (p->route == PRISM_SINGLE) {
                    signal = signal_r = filter_sample(&v->filters[0], &filter[0], signal);
                    source[PRISM_SRC_F1] = signal;
                } else {
                    float first = signal, second = signal;
                    if (p->route == PRISM_SPLIT) {
                        first = dry * (p->levels[0] * source[PRISM_SRC_OSC1] + p->sub_level * source[PRISM_SRC_SUB]);
                        second = signal - first;
                    }
                    first = filter_sample(&v->filters[0], &filter[0], first);
                    if (p->route >= PRISM_SERIAL4 && p->route <= PRISM_SERIAL)
                        second = first;
                    second = filter_sample(&v->filters[1], &filter[1], second);
                    source[PRISM_SRC_F1] = first;
                    source[PRISM_SRC_F2] = second;
                    if (p->route == PRISM_STEREO) {
                        signal = first;
                        signal_r = second;
                    } else {
                        signal = signal_r = p->route <= PRISM_SERIAL ? second
                            : first + (second - first) * (p->route == PRISM_BLEND ? p->mix : 0.5f);
                    }
                }
                /* Commit feedback after all destinations read the previous frame. */
                if (p->coupled)
                    for (unsigned k = 1; k < PRISM_SOURCES; k++)
                        v->previous[k] = source[k];
                if (sample_profile) {
                    uint32_t now = clock();
                    profile->ticks[PRISM_FILTER_TICKS] += now - mark;
                    mark = now;
                }
                if (!steady) {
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
            mix[i] += right ? (signal + tail) * v->pan_l : v->last;
            if (right)
                right[i] += (signal_r + tail) * v->pan_r;
            if (tail != 0.0f) {
                tail *= 0.99f;
                if (fm_fabsf(tail) < 1.0e-5f)
                    tail = 0.0f;
            }
        }
        if (measure_block) {
            profile->uncoupled.ticks += clock() - block_start;
            profile->uncoupled.count++;
        }
        for (unsigned k = 0; k < PRISM_OSCS; k++)
            if (f[k].pm_step)
                v->osc[k].phase = (float)(f[k].pm_phase >> 8) * (1.0f / 16777216.0f);
        v->tail = tail;
        if (v->stage == PRISM_IDLE && tail == 0.0f)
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

#include "fx_impl.h"
#include "output_split.h"

void prism_output_chain(struct prism_synth *synth, const struct prism_render_params *p,
                        const struct prism_fx_config *fx, int32_t *stereo,
                     const float *a, const float *ar, const float *b, const float *br,
                     const float *mod_a, const float *mod_b, unsigned frames, unsigned master, int level, int pan)
{
    float gain = (float)master * (0.84f / 4096.0f) * (float)level * 0.01f;
    float left = pan > 0 ? (float)(100 - pan) * 0.01f : 1.0f;
    float right = pan < 0 ? (float)(100 + pan) * 0.01f : 1.0f;
    int filter_on = p && p->filter[2].model >= 0;
    unsigned fx_model = p ? (unsigned)p->dist_type : 0u;
    unsigned effects = fx && synth->fx.memory ? fx->mask : 0;
    if (fx && (effects || synth->fx.active))
        fx_begin(&synth->fx, fx);
    float step = frames ? 1.0f / (float)frames : 0.0f;
    float start_l = synth->output_gain != 0.0f ? synth->output_pan_l : left;
    float start_r = synth->output_gain != 0.0f ? synth->output_pan_r : right;
    struct output_ramp ramp = {synth->output_gain, start_l, start_r,
        (gain - synth->output_gain) * step, (left - start_l) * step, (right - start_r) * step};
    synth->output_gain = gain;
    synth->output_pan_l = left;
    synth->output_pan_r = right;
    struct prism_filter filter = {0};
    struct filter_ramp cutoff_ramp;
    int dynamic = 0, sliding = 0, note = synth->env5_note;
    if (synth->dist_tag != fx_model) {
        synth->distortion[0] = synth->distortion[1] = (struct prism_dist_state){0};
        synth->dist_tag = fx_model;
    }
    if (filter_on) {
        filter = p->filter[2];
        dynamic = filter.key != 0.0f || filter.env_amt != 0.0f || filter.fm_src || filter.drift != 0.0f;
        if (filter.drift != 0.0f)
            synth->filter_drift += p->drift_rate * (random_bipolar(&synth->filter_random) - synth->filter_drift);
        if (filter.key != 0.0f && synth->held_count) {
            unsigned key = 0;
            for (unsigned i = 1; i < synth->held_count; i++) {
                if (p->env5_key ? synth->held[i].note > synth->held[key].note
                    : synth->press_age - synth->held[i].age < synth->press_age - synth->held[key].age)
                    key = i;
            }
            note = synth->env5_note = synth->held[key].note;
        }
        for (unsigned k = 0; k < 2; k++)
            filter_reset(&synth->global_filter[k], &filter);
        if (!dynamic)
            sliding = filter_ramp_start(&filter, &synth->global_filter[0], &cutoff_ramp, frames);
        synth->global_tag = 1;
    } else if (synth->global_tag) {
        for (unsigned k = 0; k < 2; k++) {
            synth->global_filter[k].model_tag = 0;
            synth->global_dc[k] = 0.0f;
        }
        synth->global_tag = 0;
    }

    if (!filter_on && !fx_model && !effects) {
        PRISM_HOT_CALL(output_dry)(stereo, a, ar, b, br, frames, ramp);
        return;
    }
    if (output_worker_run && filter_on && filter.model == PRISM_MOOG && !sliding && frames == 256u) {
        output_split(synth, p, fx, stereo, a, ar, b, br, mod_a, mod_b, ramp,
                     filter, dynamic, note, fx_model, effects, frames);
        return;
    }
    for (unsigned i = 0; i < frames; i++) {
        ramp.gain += ramp.step;
        ramp.left += ramp.left_step;
        ramp.right += ramp.right_step;
        float l = a[i] + b[i], r = ar[i] + br[i];
        if (fx_model) {
            l = distortion_sample(&synth->distortion[0], p, l);
            r = distortion_sample(&synth->distortion[1], p, r);
        }
        if (filter_on) {
            float env = p->env5_adsr.extended
                ? prism_contour_advance(&synth->env5, &p->env5_adsr, 1, note, synth->env5_velocity)
                : contour_step(&synth->env5, &p->env5_adsr);
            if (dynamic && !(i & 15u)) {
                float mod = mod_a && mod_b ? mod_a[i] + mod_b[i] : 0.0f;
                filter_update(&filter, &synth->global_filter[0], &p->filter[2], (float)note, env, mod, p->drift * synth->filter_drift);
            }
            if (sliding)
                filter_ramp_step(&filter, &cutoff_ramp);
            l = filter_sample(&synth->global_filter[0], &filter, l);
            r = filter_sample(&synth->global_filter[1], &filter, r);
            synth->global_dc[0] = fm_flush(synth->global_dc[0] + 0.001f * (l - synth->global_dc[0]));
            synth->global_dc[1] = fm_flush(synth->global_dc[1] + 0.001f * (r - synth->global_dc[1]));
            l -= synth->global_dc[0];
            r -= synth->global_dc[1];
        }
        if (effects) {
            struct prism_stereo wet = fx_chain(&synth->fx, fx, (struct prism_stereo){l, r});
            l = wet.l;
            r = wet.r;
        }
        float sample = limit_sample(l * ramp.gain) * 8388607.0f;
        stereo[2 * i] = (int32_t)(sample * ramp.left);
        float sample_r = limit_sample(r * ramp.gain) * 8388607.0f;
        stereo[2 * i + 1] = (int32_t)(sample_r * ramp.right);
    }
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
#include "../src/bench/kernels.h"
#endif
