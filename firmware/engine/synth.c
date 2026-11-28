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

static inline unsigned voice_limit(unsigned limit)
{
    return limit < 1 ? 1 : limit > PRISM_VOICES ? PRISM_VOICES : limit;
}

void prism_note_on(struct prism_synth *synth, int source, int note, unsigned velocity, unsigned limit)
{
    unsigned used = 0;
    struct prism_voice *same = 0, *idle = 0, *oldest = 0, *released = 0;
    if (note < 0 || note > 127 || !velocity)
        return;
    for (unsigned i = 0; i < PRISM_VOICES; i++) {
        /* Visit the two render lanes alternately so small chords split evenly. */
        struct prism_voice *v = &synth->voice[i / 2 + (i % 2) * (PRISM_VOICES / 2)];
        if (v->stage == PRISM_IDLE) {
            if (!idle)
                idle = v;
            continue;
        }
        if (v->source == source && v->note == note)
            same = v;
        used++;
        if (!oldest || synth->age - v->age > synth->age - oldest->age)
            oldest = v;
        if (v->stage == PRISM_RELEASE && (!released || v->env * v->velocity < released->env * released->velocity))
            released = v;
    }
    struct prism_voice *v = same ? same : used < voice_limit(limit) ? idle : released ? released : oldest;
    if (!v)
        return;
    float tail = v->last;
    *v = (struct prism_voice){.note = note, .source = source, .velocity = (float)velocity / 127.0f,
                              .age = ++synth->age, .stage = PRISM_ATTACK, .tail = tail};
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

void prism_set_voice_limit(struct prism_synth *synth, unsigned limit)
{
    limit = voice_limit(limit);
    for (;;) {
        unsigned used = 0;
        struct prism_voice *oldest = 0;
        for (unsigned i = 0; i < PRISM_VOICES; i++) {
            struct prism_voice *v = &synth->voice[i];
            if (v->stage == PRISM_IDLE)
                continue;
            used++;
            if (!oldest || (v->stage == PRISM_RELEASE && oldest->stage != PRISM_RELEASE)
                || ((v->stage == PRISM_RELEASE) == (oldest->stage == PRISM_RELEASE)
                    && synth->age - v->age > synth->age - oldest->age))
                oldest = v;
        }
        if (used <= limit)
            return;
        oldest->tail = oldest->last;
        oldest->stage = PRISM_IDLE;
    }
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

static float env_rate(int percent, float base_ms, float range_ms)
{
    float position = (float)percent * 0.01f;
    return (1000.0f / (float)PRISM_RATE) / (base_ms + position * position * range_ms);
}

void prism_prepare(const struct prism_controls *c, struct prism_render_params *p)
{
    float total = 0.0f;
    for (unsigned i = 0; i < PRISM_OSCS; i++) {
        p->steps[i] = pitch_ratio(((float)c->osc[i].coarse + 0.01f * (float)c->osc[i].fine) / 12.0f);
        p->widths[i] = (float)c->osc[i].width * 0.01f;
        p->levels[i] = (float)c->osc[i].level * 0.01f;
        p->waves[i] = c->osc[i].wave;
        total += p->levels[i];
    }
    if (total > 1.0f)
        for (unsigned i = 0; i < PRISM_OSCS; i++)
            p->levels[i] /= total;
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

void prism_render_voices(struct prism_voice *voices, unsigned count, const struct prism_render_params *p,
                         float *mix, unsigned frames)
{
    for (unsigned i = 0; i < frames; i++)
        mix[i] = 0.0f;
    for (unsigned j = 0; j < count; j++) {
        struct prism_voice *v = &voices[j];
        if (v->stage == PRISM_IDLE && v->tail == 0.0f)
            continue;
        if (v->stage == PRISM_RELEASE && v->release_step == 0.0f)
            v->release_step = v->env * p->release;
        float pitch = p->tune * pitch_ratio((float)(v->note - 69) / 12.0f);
        float steps[PRISM_OSCS], inv[PRISM_OSCS], widths[PRISM_OSCS];
        for (unsigned k = 0; k < PRISM_OSCS; k++) {
            steps[k] = bounded(pitch * p->steps[k], 0.000001f, 0.45f);
            inv[k] = 1.0f / steps[k];
            widths[k] = bounded(p->widths[k], steps[k], 1.0f - steps[k]);
            struct prism_osc *osc = &v->osc[k];
            if (osc->wave == 0 || p->levels[k] == 0.0f) {
                osc->wave = p->waves[k];
                osc->fade = 0;
            } else if (!osc->fade && osc->wave != p->waves[k]) {
                osc->next = p->waves[k];
                osc->fade = FADE_FRAMES;
            }
        }
        for (unsigned i = 0; i < frames; i++) {
            float signal = 0.0f;
            if (v->stage != PRISM_IDLE) {
                for (unsigned k = 0; k < PRISM_OSCS; k++) {
                    if (p->levels[k] != 0.0f)
                        signal += p->levels[k] * oscillator(&v->osc[k], steps[k], inv[k], widths[k]);
                }
                amp_step(v, p);
                signal = ladder_step(signal, v->filter, p) * v->env * v->velocity;
            }
            v->last = signal + v->tail;
            mix[i] += v->last;
            v->tail *= 0.99f;
            if (fm_fabsf(v->tail) < 1.0e-5f)
                v->tail = 0.0f;
        }
        if (v->stage == PRISM_IDLE && v->tail == 0.0f)
            v->last = 0.0f;
    }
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

void prism_output(struct prism_synth *synth, int32_t *stereo, const float *a, const float *b,
                  unsigned frames, unsigned master, int level, int pan)
{
    float gain = (float)master * (0.84f / 4096.0f) * (float)level * 0.01f;
    float left = pan > 0 ? (float)(100 - pan) * 0.01f : 1.0f;
    float right = pan < 0 ? (float)(100 + pan) * 0.01f : 1.0f;
    for (unsigned i = 0; i < frames; i++) {
        synth->output_gain = fm_flush(synth->output_gain + (gain - synth->output_gain) * 0.004f);
        float sample = limit_sample((a[i] + b[i]) * synth->output_gain) * 8388607.0f;
        stereo[2 * i] = (int32_t)(sample * left);
        stereo[2 * i + 1] = (int32_t)(sample * right);
    }
}
