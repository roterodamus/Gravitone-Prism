/* SPDX-License-Identifier: GPL-3.0-only */
/* Same translation unit as the DSP, so the probes exercise the inlined paths. */
#include "../firmware/engine/synth.c"
#include <math.h>
#include <time.h>
#if defined(__i386__) || defined(__x86_64__)
#include <x86intrin.h>
#endif

static uint32_t rng = 71;

static int random_value(int count)
{
    rng ^= rng << 13;
    rng ^= rng >> 17;
    rng ^= rng << 5;
    return (int)(rng % (unsigned)count);
}

static const enum prism_wave waves[] = {PRISM_SINE, PRISM_TRI, PRISM_SAW, PRISM_SQUARE, PRISM_PULSE};

void probe_wave(unsigned model, unsigned n, unsigned bin, float duty, float *out)
{
    float dt = (float)bin / (float)n;
    float width = bounded(duty, dt, 1.0f - dt);
    for (unsigned i = 0; i < n; i++) {
        float phase = (float)((i * bin) % n) / (float)n;
        out[i] = wave_sample(waves[model], phase, dt, 1.0f / dt, width);
    }
}

int probe_churn(void)
{
    enum { BLOCK = 256, FRAMES = PRISM_RATE * 10u };
    struct prism_controls c = {0};
    struct prism_synth synth = {0};
    static int16_t strings[PRISM_VOICES][PRISM_OSCS][PRISM_STRING];
    prism_init_models();
    prism_attach_strings(&synth, strings);
    struct prism_render_params p;
    float mix[BLOCK], none[BLOCK] = {0};
    int32_t output[BLOCK * 2u];
    for (unsigned i = 0; i < FRAMES; i += BLOCK) {
        c.cutoff = random_value(101);
        c.resonance = random_value(101);
        c.drive = random_value(101);
        c.filter_mode = random_value(4);
        c.tune = random_value(201) - 100;
        c.attack = random_value(101);
        c.decay = random_value(101);
        c.sustain = random_value(101);
        c.release = random_value(101);
        c.sub_level = random_value(101);
        c.sub_model = random_value(2);
        c.sub_octave = random_value(2);
        c.sub_width = random_value(91) + 5;
        c.noise_level = random_value(101);
        c.noise_color = random_value(201) - 100;
        c.ring_pair = random_value(4);
        c.ring_level = random_value(101);
        c.ring_mix = random_value(101);
        c.drift = random_value(101);
        c.age = random_value(101);
        for (unsigned j = 0; j < PRISM_OSCS; j++) {
            c.osc[j].wave = (enum prism_wave)(1 + random_value(20));
            c.osc[j].p1 = random_value(101);
            c.osc[j].p2 = random_value(101);
            c.osc[j].p3 = random_value(101);
            c.osc[j].drift = random_value(101);
            c.osc[j].level = random_value(101);
            c.osc[j].width = random_value(91) + 5;
            c.osc[j].coarse = random_value(49) - 24;
            c.osc[j].fine = random_value(201) - 100;
        }
        if (i % (4 * BLOCK) == 0)
            prism_note_on(&synth, 0, random_value(128), (unsigned)random_value(127) + 1, PRISM_VOICES);
        if (i % (15 * BLOCK) == 0)
            prism_all_notes_off(&synth, 0, 0);
        unsigned count = FRAMES - i < BLOCK ? FRAMES - i : BLOCK;
        prism_prepare(&c, &p);
        prism_render_voices(synth.voice, PRISM_VOICES, &p, mix, count);
        prism_output(&synth, output, mix, none, count, (unsigned)random_value(4097),
                     random_value(101), random_value(201) - 100);
        for (unsigned j = 0; j < count; j++)
            if (!isfinite(mix[j]) || fabsf(mix[j]) > 64.0f || output[j * 2] < -8388607
                || output[j * 2] > 8388607 || output[j * 2 + 1] < -8388607 || output[j * 2 + 1] > 8388607)
                return 1;
        for (unsigned j = 0; j < PRISM_VOICES; j++) {
            const struct prism_voice *v = &synth.voice[j];
            if (!isfinite(v->env) || v->env < 0.0f || v->env > 1.0f)
                return 2;
            for (unsigned k = 0; k < 4; k++)
                if (!isfinite(v->filter[k]) || fabsf(v->filter[k]) > 8.0f)
                    return 3;
        }
    }
    return 0;
}

float probe_filter(unsigned mode, int cutoff, int resonance, int drive, float frequency)
{
    struct prism_controls c = {.cutoff = cutoff, .resonance = resonance, .drive = drive, .filter_mode = (int)mode};
    struct prism_render_params p;
    prism_prepare(&c, &p);
    float state[4] = {0}, sum = 0.0f;
    for (unsigned i = 0; i < 8192; i++) {
        float x = frequency ? 0.1f * fm_sinf((float)i * frequency * FM_TWO_PI / (float)PRISM_RATE) : 0.1f;
        float y = ladder_step(x, state, &p);
        if (i >= 4096)
            sum += y * y;
    }
    return fm_sqrtf(sum / 4096.0f);
}

int probe_voice_allocation(void)
{
    struct prism_synth synth = {0};
    prism_note_on(&synth, 16, 60, 100, 2);
    prism_note_on(&synth, 32, 60, 100, 2);
    prism_note_off(&synth, 16, 60);
    unsigned second = PRISM_VOICES / 2;
    if (synth.voice[0].stage != PRISM_RELEASE || synth.voice[second].stage == PRISM_RELEASE)
        return 1;
    prism_note_on(&synth, 16, 64, 100, 2);
    if (synth.voice[0].note != 64)
        return 2;
    prism_note_on(&synth, 16, 67, 100, 2);
    if (synth.voice[second].note != 67)
        return 3;
    prism_note_off(&synth, 32, 60);
    if (synth.voice[second].stage == PRISM_RELEASE)
        return 4;
    prism_all_notes_off(&synth, 16, 1);
    if (synth.voice[0].stage != PRISM_IDLE || synth.voice[second].stage != PRISM_IDLE)
        return 5;
    prism_note_on(&synth, 16, 60, 100, 2);
    prism_note_on(&synth, 16, 64, 100, 2);
    prism_set_voice_limit(&synth, 1);
    if (synth.voice[0].stage != PRISM_IDLE || synth.voice[second].stage == PRISM_IDLE)
        return 6;
    return 0;
}

void probe_model(unsigned model, unsigned n, unsigned bin, float *out)
{
    float dt = (float)bin / (float)n;
    struct prism_controls c = {.osc = {{.wave = (enum prism_wave)model, .level = 100, .width = 32}}};
    struct prism_render_params p;
    struct prism_voice voice = {0};
    struct prism_osc *osc = &voice.osc[0];
    int16_t string[PRISM_STRING];
    osc->state.string = string;
    osc->state.random = 1271;
    osc->wave = (enum prism_wave)model;
    struct model_frame f = {.p1 = 0.57f, .p2 = 0.62f, .p3 = 0.31f};
    if (model == PRISM_FM)
        f.p1 = 0.20f; /* ratio 2 for a harmonic-bin test */
    if (model == PRISM_SUPERSAW)
        f.p1 = 0.0f; /* detuned saws are intentionally inharmonic */
    prism_init_models();
    prism_prepare(&c, &p);
    voice_pitch(&f, &voice, &p, 0, dt);
    for (unsigned i = 0; i < 4u * n; i++) {
        osc->phase = (float)((i * bin) % n) / (float)n;
        float value = model_oscillator(osc, &f);
        if (i >= 3u * n)
            out[i - 3u * n] = value;
    }
}

int probe_performance(void)
{
    struct prism_synth s = {0};
    struct prism_controls c = {.unison = 3, .spread = 100, .detune = 35, .sustain = 100, .cutoff = 85,
        .osc = {{.wave = PRISM_SINE, .level = 100, .width = 50}}};
    struct prism_render_params p;
    float left[256], right[256];
    prism_play(&s, &c, 8, 1, 60, 127);
    unsigned n = 0;
    for (unsigned i = 0; i < PRISM_VOICES; i++)
        n += s.voice[i].stage == PRISM_ATTACK;
    if (n != 3)
        return 1;
    prism_prepare(&c, &p);
    prism_render_bus(s.voice, PRISM_VOICES, &p, left, right, 256);
    if (fabsf(left[100] - right[100]) < 0.001f)
        return 2;
    prism_play(&s, &c, 8, 1, 60, 0);
    for (unsigned i = 0; i < PRISM_VOICES; i++)
        if (s.voice[i].stage == PRISM_ATTACK)
            return 3;
    s = (struct prism_synth){0};
    c.unison = 1;
    c.voice_mode = 4;
    c.glide_ms = 100;
    c.glide_mode = 1;
    prism_play(&s, &c, 8, 1, 60, 100);
    prism_prepare(&c, &p);
    prism_render_bus(s.voice, PRISM_VOICES, &p, left, right, 256);
    float envelope = s.voice[0].env;
    prism_play(&s, &c, 8, 1, 72, 100);
    if (s.voice[0].pitch_note != 60.0f || s.voice[0].note != 72 || s.voice[0].env != envelope)
        return 4;
    prism_render_bus(s.voice, PRISM_VOICES, &p, left, right, 256);
    if (s.voice[0].pitch_note <= 60.0f || s.voice[0].pitch_note >= 72.0f)
        return 5;
    prism_play(&s, &c, 8, 1, 72, 0);
    if (s.voice[0].note != 60 || s.voice[0].stage == PRISM_RELEASE)
        return 6;
    prism_play(&s, &c, 8, 1, 60, 0);
    if (s.voice[0].stage != PRISM_RELEASE)
        return 7;
    c.limit = 8;
    c.glide_ms = 0;
    for (unsigned i = 0; i < PRISM_OSCS; i++) {
        c.osc[i].wave = PRISM_SUPERSAW;
        c.osc[i].level = 100;
    }
    prism_prepare(&c, &p);
    if (p.limit != 5)
        return 8;
    for (unsigned i = 0; i < PRISM_OSCS; i++)
        c.osc[i].wave = PRISM_KS;
    prism_prepare(&c, &p);
    if (p.limit != 4)
        return 9;
    return 0;
}

int probe_string_checkpoint(void)
{
    struct prism_controls c = {.sustain = 100, .cutoff = 80,
        .osc = {{.wave = PRISM_KS, .level = 100, .p1 = 90, .p2 = 60}}};
    struct prism_render_params p;
    struct prism_synth synth = {0};
    static int16_t strings[PRISM_VOICES][PRISM_OSCS][PRISM_STRING];
    prism_attach_strings(&synth, strings);
    prism_note_on(&synth, 0, 48, 120, 8);
    prism_prepare(&c, &p);
    struct prism_voice *v = &synth.voice[0];
    enum { COUNT = 256 };
    float audio[COUNT], replay[COUNT];
    int16_t saved[COUNT], before[PRISM_STRING];
    struct prism_string_window window = prism_string_window(v, &p, 0);
    if (window.ring != strings[0][0] || window.head != 0)
        return 1;
    for (unsigned i = 0; i < 7; i++)
        prism_render_voices(v, 1, &p, audio, COUNT);
    prism_render_voices(v, 1, &p, audio, 231);
    window = prism_string_window(v, &p, 0);
    if (window.head != 2023)
        return 2;
    for (unsigned i = 0; i < PRISM_STRING; i++)
        before[i] = window.ring[i];
    for (unsigned i = 0; i < COUNT; i++)
        saved[i] = window.ring[(window.head + i) & (PRISM_STRING - 1u)];
    struct prism_voice trial = *v;
    prism_render_voices(&trial, 1, &p, audio, COUNT);
    for (unsigned i = 0; i < COUNT; i++)
        window.ring[(window.head + i) & (PRISM_STRING - 1u)] = saved[i];
    for (unsigned i = 0; i < PRISM_STRING; i++)
        if (before[i] != window.ring[i])
            return 3;
    prism_render_voices(v, 1, &p, replay, COUNT);
    for (unsigned i = 0; i < COUNT; i++)
        if (audio[i] != replay[i])
            return 4;
    return 0;
}

static uint64_t reference_ticks(void)
{
#if defined(__i386__) || defined(__x86_64__)
    _mm_lfence();
    return __rdtsc();
#else
    return 0;
#endif
}

static uint64_t nanos(void)
{
    struct timespec value;
    clock_gettime(CLOCK_MONOTONIC, &value);
    return (uint64_t)value.tv_sec * 1000000000u + (uint64_t)value.tv_nsec;
}

void probe_cost(unsigned kind, unsigned option, float *ns, float *ticks)
{
    enum { BLOCK = 256, FRAMES = 1u << 17 };
    struct prism_controls c = {.cutoff = 83, .resonance = 75, .drive = 25, .sustain = 100,
        .osc = {{PRISM_SAW, 0, 0, 50, 50}, {PRISM_SQUARE, -12, 0, 25, 50}, {PRISM_PULSE, 7, 0, 25, 32}}};
    if (kind == 1)
        c.resonance = (int)option;
    if (kind == 4 || kind == 5) {
        for (unsigned i = 0; i < PRISM_OSCS; i++) {
            c.osc[i].wave = (enum prism_wave)option;
            c.osc[i].level = (kind == 5 || !i) ? 100 : 0;
            c.osc[i].p1 = 58;
            c.osc[i].p2 = 72;
            c.osc[i].p3 = 31;
        }
    }
    if (kind == 6) {
        if (option == 1) {
            c.sub_model = 1;
            c.sub_width = 40;
            c.sub_level = 60;
        } else if (option == 2) {
            c.noise_level = 60;
            c.noise_color = -65;
        } else if (option == 3) {
            c.ring_mix = 100;
            c.ring_level = 85;
        } else if (option == 4) {
            c.glide_ms = 2000;
        } else if (option == 5) {
            c.drift = c.age = c.drift_rate = 75;
            for (unsigned k = 0; k < PRISM_OSCS; k++)
                c.osc[k].drift = 70;
        } else if (option == 6) {
            c.unison = 3;
            c.spread = c.uni_phase = 100;
        }
    }
    struct prism_render_params p;
    prism_prepare(&c, &p);
    struct prism_synth synth = {0};
    struct prism_osc osc = {.wave = kind == 0 ? waves[option] : PRISM_SINE};
    struct prism_voice v = {.stage = PRISM_SUSTAIN, .env = 0.9f};
    static int16_t strings[PRISM_VOICES][PRISM_OSCS][PRISM_STRING];
    prism_attach_strings(&synth, strings);
    unsigned voices = kind == 3 ? option : kind == 4 || kind == 6 ? 1u : kind == 5 ? p.limit : 0u;
    if (kind == 6 && option == 6) {
        prism_play(&synth, &c, PRISM_VOICES, 0, 60, 127);
        voices = 0;
    }
    for (unsigned j = 0; j < voices; j++)
        prism_note_on(&synth, 0, 48 + (int)j * 3, 127, PRISM_VOICES);
    if (kind == 6 && option == 4) {
        synth.voice[0].glide_start = 36.0f;
        synth.voice[0].glide_total = FRAMES;
    }
    float result = 0.0f, state[4] = {0}, mix[BLOCK], right[BLOCK], zero[BLOCK] = {0};
    int32_t output[BLOCK * 2u];
    uint64_t t = nanos(), cycles = reference_ticks();
    switch (kind) {
    case 0:
        for (unsigned i = 0; i < FRAMES; i++)
            result += oscillator(&osc, 0.01f, 100.0f, 0.32f);
        break;
    case 1:
        for (unsigned i = 0; i < FRAMES; i++)
            result += ladder_step(((float)(i % 97u) - 48.0f) * 0.01f, state, &p);
        break;
    case 2:
        for (unsigned i = 0; i < FRAMES; i++) {
            amp_step(&v, &p);
            result += v.env;
        }
        break;
    default:
        for (unsigned i = 0; i < FRAMES; i += BLOCK) {
            if (kind == 6) {
                prism_render_bus(synth.voice, PRISM_VOICES, &p, mix, right, BLOCK);
                prism_output_bus(&synth, output, mix, right, zero, zero, BLOCK, 4096, 25, 0);
            } else {
                prism_render_voices(synth.voice, PRISM_VOICES, &p, mix, BLOCK);
                prism_output(&synth, output, mix, zero, BLOCK, 4096, 25, 0);
            }
            result += (float)output[i % (BLOCK * 2u)];
        }
        break;
    }
    uint64_t elapsed = reference_ticks() - cycles;
    uint64_t duration = nanos() - t;
    static volatile float observable;
    observable = result;
    (void)observable;
    *ns = (float)duration / FRAMES;
    *ticks = (float)elapsed / FRAMES;
}

float probe_string(int note)
{
    struct prism_model_state model = {.random = 34};
    int16_t memory[PRISM_STRING];
    model.string = memory;
    float frequency = 440.0f * pitch_ratio((float)(note - 69) / 12.0f);
    struct model_frame frame = {.dt = frequency / (float)PRISM_RATE, .inv = (float)PRISM_RATE / frequency,
        .p1 = 1.0f, .p2 = 1.0f};
    tune_string(&frame);
    enum { CAP = 4096 };
    float samples[CAP];
    unsigned nominal = (unsigned)frame.inv;
    unsigned count = nominal * 40u < CAP ? nominal * 40u : CAP;
    unsigned warm = nominal * 3u;
    for (unsigned i = 0; i < warm + count; i++) {
        float x = string_sample(&model, &frame);
        if (i >= warm)
            samples[i - warm] = x;
    }
    float score[3] = {0};
    unsigned lag = nominal + (frame.inv - (float)nominal > 0.5f);
    for (unsigned j = 0; j < 3; j++) {
        unsigned step = lag + j - 1u;
        float rr = 0.0f, aa = 0.0f, bb = 0.0f;
        for (unsigned i = 0; i + step < count; i++) {
            float a = samples[i], b = samples[i + step];
            rr += a * b;
            aa += a * a;
            bb += b * b;
        }
        score[j] = aa > 0.0f && bb > 0.0f ? rr / fm_sqrtf(aa * bb) : 0.0f;
    }
    float curvature = score[0] - 2.0f * score[1] + score[2];
    float offset = curvature < -1.0e-6f ? bounded(0.5f * (score[0] - score[2]) / curvature, -1.0f, 1.0f) : 0.0f;
    return (float)PRISM_RATE / ((float)lag + offset);
}
