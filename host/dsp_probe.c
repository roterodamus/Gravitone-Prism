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
        for (unsigned j = 0; j < PRISM_OSCS; j++) {
            c.osc[j].wave = waves[random_value(5)];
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
    struct prism_render_params p;
    prism_prepare(&c, &p);
    struct prism_synth synth = {0};
    struct prism_osc osc = {.wave = kind == 0 ? waves[option] : PRISM_SINE};
    struct prism_voice v = {.stage = PRISM_SUSTAIN, .env = 0.9f};
    for (unsigned j = 0; kind == 3 && j < option; j++)
        prism_note_on(&synth, 0, 48 + (int)j * 3, 127, PRISM_VOICES);
    float result = 0.0f, state[4] = {0}, mix[BLOCK], zero[BLOCK] = {0};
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
            prism_render_voices(synth.voice, PRISM_VOICES, &p, mix, BLOCK);
            prism_output(&synth, output, mix, zero, BLOCK, 4096, 25, 0);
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
