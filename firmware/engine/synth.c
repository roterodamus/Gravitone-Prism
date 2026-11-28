/* SPDX-License-Identifier: GPL-3.0-only */
#include "synth.h"
#include "fastmath.h"

#define FADE_FRAMES ((PRISM_RATE + 250u) / 500u)

static inline float bounded(float value, float low, float high)
{
    return value < low ? low : value > high ? high : value;
}

static inline float pitch_ratio(float octaves)
{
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
        /* Visit the two render lanes alternately so small chords split evenly. */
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
    for (unsigned i = 0; i < PRISM_OSCS; i++) {
        strings[i] = v->osc[i].state.string;
        phase[i] = v->osc[i].phase;
    }
    uint32_t age = ++synth->age;
    *v = (struct prism_voice){.note = note, .source = source, .velocity = (float)velocity / 127.0f,
        .age = age, .stage = PRISM_ATTACK, .tail = tail, .random = age * 747796405u,
        .pitch_note = (float)note, .pan_l = 1.0f, .pan_r = 1.0f, .group_gain = 1.0f};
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

static void trim_voices(struct prism_synth *synth, unsigned limit, int steal)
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
    trim_voices(synth, voice_limit(limit), 0);
}

static void set_glide(struct prism_voice *v, const struct prism_controls *c, float from, int legato, int previous)
{
    if (c->glide_ms && previous && (c->glide_mode == 0 || legato) && from != (float)v->note) {
        v->pitch_note = v->glide_start = from;
        v->glide_elapsed = 0;
        v->glide_total = (unsigned)c->glide_ms * PRISM_RATE / 1000u;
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
        trim_voices(s, limit - copies, c->steal);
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
    if (c->voice_mode)
        mono_key(s, c, limit, s->held_count > 0);
}

static inline float blep(float phase, float dt, float inverse_dt)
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

static inline float blamp(float phase, float dt, float inverse_dt)
{
    float distance = phase < 0.5f ? phase : 1.0f - phase;
    if (distance >= dt)
        return 0.0f;
    float x = 1.0f - distance * inverse_dt;
    return (dt * (1.0f / 3.0f)) * x * x * x;
}

static inline float shifted(float phase, float offset)
{
    float result = phase - offset;
    return result < 0.0f ? result + 1.0f : result;
}

static inline float wave_sample(enum prism_wave wave, float phase, float dt, float inv, float width)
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

void prism_prepare(const struct prism_controls *c, struct prism_render_params *p)
{
    static const uint8_t cost[] = {0, 1, 2, 1, 3, 2, 2, 5, 3, 5, 5, 1, 3, 2, 2, 5, 3, 3, 4, 5, 4};
    static const unsigned pairs[][2] = {{0, 1}, {1, 2}, {0, 2}, {3, 0}};
    float total = 0.0f;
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
        if (p->enabled & (1u << i)) {
            unsigned wav = (unsigned)p->waves[i];
            p->complexity += wav < sizeof cost ? cost[wav] : 1;
        }
    }
    unsigned limit = 104u / (unsigned)p->complexity;
    unsigned requested = c->limit > 0 ? (unsigned)c->limit : PRISM_VOICES;
    p->limit = voice_limit(limit < requested ? limit : requested);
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

    float hz = 20.0f * fm_exp2f((float)c->cutoff * (9.813781f / 100.0f));
    float g = fm_tanf((FM_PI / (float)PRISM_RATE) * hz);
    p->ladder_g = g / (1.0f + g);
    p->ladder_pole = 1.0f - p->ladder_g;
    p->feedback = (float)c->resonance * 0.037f;
    float g2 = p->ladder_g * p->ladder_g;
    p->feedback_gain = p->feedback * g2 * g2;
    p->input_gain = 1.0f + (float)c->drive * 0.03f;
    p->filter_mode = c->filter_mode;
}

static inline float ladder_step(float input, float state[4], const struct prism_render_params *p)
{
    float g = p->ladder_g;
    float rest = p->ladder_pole * (state[3] + g * (state[2] + g * (state[1] + g * state[0])));
    /* Solve u = sat(drive*x - k*(G^4*u + rest)) with sat(x) = x/(1 + |x|/4).
       The smaller quadratic root, expressed as a quotient, stays precise near zero. */
    float x = p->input_gain * input - p->feedback * rest;
    float q = 0.25f * fm_fabsf(x);
    float a = p->feedback_gain;
    float diff = 1.0f + q - a;
    float u = a == 0.0f ? x / (1.0f + q)
        : x * 2.0f / (1.0f + q + a + fm_sqrtf(diff * diff + 4.0f * a));
    float tap[4];
    float y = u;
    for (unsigned i = 0; i < 4; i++) {
        float correction = g * (y - state[i]);
        y = state[i] + correction;
        state[i] = fm_flush(y + correction);
        tap[i] = y;
    }
    switch (p->filter_mode) {
    case 1: return 4.0f * (tap[1] - 2.0f * tap[2] + tap[3]);
    case 2: return u - 4.0f * tap[0] + 6.0f * tap[1] - 4.0f * tap[2] + tap[3];
    case 3: return tap[1];
    default: return tap[3];
    }
}

static inline void amp_step(struct prism_voice *v, const struct prism_render_params *p)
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
        if (v->env <= 1.0e-9f) {
            v->env = 0.0f;
            v->stage = PRISM_IDLE;
        }
        break;
    default: break;
    }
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

static inline float model_oscillator(struct prism_osc *osc, struct model_frame *f)
{
    f->phase = osc->phase;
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

struct prism_string_window prism_string_window(const struct prism_voice *voice,
                                                const struct prism_render_params *p, unsigned k)
{
    if (voice->stage == PRISM_IDLE || !(p->enabled & (1u << k)))
        return (struct prism_string_window){0};
    const struct prism_osc *osc = &voice->osc[k];
    if (osc->wave == PRISM_KS)
        return (struct prism_string_window){osc->state.string, osc->state.string_head};
    if (osc->fade && osc->next == PRISM_KS)
        return (struct prism_string_window){osc->incoming.string, osc->incoming.string_head};
    if (!osc->fade && p->waves[k] == PRISM_KS)
        return (struct prism_string_window){osc->state.string, 0};
    return (struct prism_string_window){0};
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
    if (uses_model(v, p, k, PRISM_SUPERSAW)) {
        static const float spread[] = {-0.083f, -0.049f, -0.021f, 0.025f, 0.052f, 0.089f};
        for (unsigned i = 0; i < 6; i++) {
            f->saw_dt[i] = bounded(dt * (1.0f + f->p1 * spread[i]), 0.000001f, 0.45f);
            f->saw_inv[i] = 1.0f / f->saw_dt[i];
        }
    }
    if (uses_model(v, p, k, PRISM_FORMANT)) {
        float harmonics[] = {(270.0f + 680.0f * f->p1) * f->inv / PRISM_RATE,
                             (850.0f + 2050.0f * f->p2) * f->inv / PRISM_RATE};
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
}

void prism_render_bus(struct prism_voice *voices, unsigned count, const struct prism_render_params *p,
                      float *mix, float *right, unsigned frames)
{
    static const unsigned pairs[][2] = {{0, 1}, {1, 2}, {0, 2}, {3, 0}};
    for (unsigned i = 0; i < frames; i++) {
        mix[i] = 0.0f;
        if (right)
            right[i] = 0.0f;
    }
    for (unsigned j = 0; j < count; j++) {
        struct prism_voice *v = &voices[j];
        if (v->stage == PRISM_IDLE && v->tail == 0.0f)
            continue;
        if (v->stage == PRISM_RELEASE && v->release_step == 0.0f)
            v->release_step = v->env * p->release;
        float tuning = p->tune * pitch_ratio(v->cents / 1200.0f);
        int gliding = v->glide_elapsed < v->glide_total;
        float note = glide_pitch(v, p, gliding ? 16u : 0u);
        float pitch = tuning * pitch_ratio((note - 69.0f) / 12.0f);
        struct model_frame f[PRISM_OSCS] = {{0}};
        for (unsigned k = 0; k < PRISM_OSCS; k++) {
            struct prism_osc *osc = &v->osc[k];
            if (!(p->enabled & (1u << k))) {
                osc->wave = 0;
                osc->fade = 0;
                continue;
            }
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
        }
        for (unsigned i = 0; i < frames; i++) {
            float signal = 0.0f;
            if (v->stage != PRISM_IDLE) {
                if (gliding && i && !(i & 15u)) {
                    note = glide_pitch(v, p, 16u);
                    pitch = tuning * pitch_ratio((note - 69.0f) / 12.0f);
                    for (unsigned k = 0; k < PRISM_OSCS; k++)
                        if (p->enabled & (1u << k))
                            voice_pitch(&f[k], v, p, k, pitch);
                }
                float source[4] = {0};
                for (unsigned k = 0; k < PRISM_OSCS; k++) {
                    if (p->enabled & (1u << k)) {
                        source[k] = model_oscillator(&v->osc[k], &f[k]);
                        signal += p->levels[k] * source[k];
                    }
                }
                if (p->enabled & 8u) {
                    float dt = pitch * p->sub_step;
                    source[3] = wave_sample(p->sub_model ? PRISM_PULSE : PRISM_SINE, v->sub_phase, dt,
                        1.0f / dt, bounded(p->sub_width, dt, 1.0f - dt));
                    v->sub_phase = wrap_turn(v->sub_phase + dt);
                    signal += p->sub_level * source[3];
                }
                if (p->noise_level > 0.0f) {
                    float w = random_bipolar(&v->random);
                    v->noise_state = fm_flush(v->noise_state * 0.98f + 0.10f * w);
                    float color = p->noise_color < 0.0f ? v->noise_state : 0.5f * (w - v->noise_previous);
                    signal += p->noise_level * (w + fm_fabsf(p->noise_color) * (color - w));
                    v->noise_previous = w;
                }
                if (p->ring_level > 0.0f && p->ring_mix > 0.0f) {
                    const unsigned *pair = pairs[p->ring_pair];
                    signal = signal * (1.0f - p->ring_mix)
                        + p->ring_mix * p->ring_level * source[pair[0]] * source[pair[1]];
                }
                amp_step(v, p);
                signal = ladder_step(signal, v->filter, p) * v->env * v->velocity * v->group_gain;
            }
            v->last = signal + v->tail;
            mix[i] += right ? v->last * v->pan_l : v->last;
            if (right)
                right[i] += v->last * v->pan_r;
            v->tail *= 0.99f;
            if (fm_fabsf(v->tail) < 1.0e-5f)
                v->tail = 0.0f;
        }
        if (v->stage == PRISM_IDLE && v->tail == 0.0f)
            v->last = 0.0f;
    }
}

void prism_render_voices(struct prism_voice *voices, unsigned count, const struct prism_render_params *p,
                         float *mix, unsigned frames)
{
    prism_render_bus(voices, count, p, mix, 0, frames);
}

static inline float limit_sample(float x)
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

void prism_output_bus(struct prism_synth *synth, int32_t *stereo, const float *a, const float *ar,
                      const float *b, const float *br, unsigned frames, unsigned master, int level, int pan)
{
    float gain = (float)master * (0.84f / 4096.0f) * (float)level * 0.01f;
    float left = pan > 0 ? (float)(100 - pan) * 0.01f : 1.0f;
    float right = pan < 0 ? (float)(100 + pan) * 0.01f : 1.0f;
    for (unsigned i = 0; i < frames; i++) {
        synth->output_gain = fm_flush(synth->output_gain + (gain - synth->output_gain) * 0.004f);
        float sample = limit_sample((a[i] + b[i]) * synth->output_gain) * 8388607.0f;
        stereo[2 * i] = (int32_t)(sample * left);
        float sample_r = a == ar && b == br ? sample
            : limit_sample((ar[i] + br[i]) * synth->output_gain) * 8388607.0f;
        stereo[2 * i + 1] = (int32_t)(sample_r * right);
    }
}

void prism_output(struct prism_synth *synth, int32_t *stereo, const float *a, const float *b,
                  unsigned frames, unsigned master, int level, int pan)
{
    prism_output_bus(synth, stereo, a, a, b, b, frames, master, level, pan);
}
