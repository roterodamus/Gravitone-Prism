/* SPDX-License-Identifier: GPL-3.0-only */
/* Same translation unit as the DSP, so the probes exercise the inlined paths. */
#define PRISM_M89_TRIAL
#define PRISM_FX_TRIAL
#define PRISM_FX2_TRIAL
#include "../firmware/engine/synth.c"

unsigned prism_m89_flags, prism_fx_flags, prism_fx2_mode;
#include <math.h>
#include <string.h>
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
        c.economy = random_value(2);
        c.half_rate = random_value(2);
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
            c.osc[j].wave = (enum prism_wave)(1 + random_value(28));
            c.osc[j].p1 = random_value(101);
            c.osc[j].p2 = random_value(101);
            c.osc[j].p3 = random_value(101);
            c.osc[j].drift = random_value(101);
            c.osc[j].level = random_value(101);
            c.osc[j].width = random_value(91) + 5;
            c.osc[j].coarse = random_value(49) - 24;
            c.osc[j].fine = random_value(201) - 100;
        }
        c.route = random_value(2) ? PRISM_SINGLE : PRISM_PARALLEL;
        for (unsigned k = 0; k < 2; k++) {
            c.filter[k].fm_src = random_value(PRISM_SOURCES);
            c.filter[k].fm_amt = random_value(201) - 100;
        }
        for (unsigned k = 0; k < PRISM_OSCS; k++)
            for (unsigned src = 0; src < PRISM_OSCS; src++) {
                c.fm_amount[k][src] = random_value(3) ? 0 : random_value(201) - 100;
                c.fm_type[k][src] = random_value(2);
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
                if (!isfinite(v->filters[0].z[k]) || fabsf(v->filters[0].z[k]) > 8.0f)
                    return 3;
        }
    }
    return 0;
}

void probe_pm_sine(unsigned n, unsigned bin, float *out)
{
    /* The carrier and modulator use the same 32-bit phase clock. */
    uint32_t phase = 0, step = phase_word((float)bin / (float)n);
    for (unsigned i = 0; i < n; i++, phase += step) {
        float modulation = pm_sine(3u * phase) * 0.078125f;
        uint32_t offset = modulation < 0.0f
            ? 0u - phase_word(-modulation) : phase_word(modulation);
        out[i] = pm_sine(phase + offset);
    }
}

static uint32_t profile_test_clock(void);

void probe_ram_pm_sine(unsigned n, unsigned bin, float *out)
{
    uint32_t phase = 0, step = phase_word((float)bin / (float)n);
    for (unsigned i = 0; i < n; i++, phase += step) {
        int offset = 1280 * sine_q15(3u * phase);
        out[i] = (float)sine_q15(phase + ((uint32_t)offset << 3)) * (1.0f / 32767.0f);
    }
}

int probe_ram_render(void)
{
    enum { BLOCK = 256, RUN_BLOCKS = 1723 };
    for (unsigned fixture = 0; fixture < 4; fixture++) {
        struct prism_controls c = {.sustain = 100, .cutoff = 67, .unison = 1};
        for (unsigned k = 0; k < 3; k++) {
            c.osc[k].level = fixture < 2 ? 75 : k ? 0 : 100;
            c.osc[k].wave = PRISM_SINE;
        }
        if (fixture < 2) {
            for (unsigned k = 0; k < 3; k++)
                for (unsigned src = 0; src < 3; src++)
                    if (k != src) {
                        c.fm_amount[k][src] = 60;
                        c.fm_type[k][src] = fixture && src == (k + 1u + (k == 1)) % 3u;
                    }
        } else if (fixture == 2) {
            c.route = PRISM_SERIAL;
            c.filter[1].cutoff = 55;
            c.filter[0].fm_src = c.filter[1].fm_src = PRISM_SRC_OSC1;
            c.filter[0].fm_amt = 80;
            c.filter[1].fm_amt = -80;
        } else {
            c.fm_amount[0][1] = 67;
        }
        struct prism_render_params p;
        prism_prepare(&c, &p);
        struct prism_render_params general = p;
        /* An unconnected filter envelope makes the general renderer run the same signal path. */
        general.filter_env = 1;
        struct prism_synth synth = {0};
        prism_note_on(&synth, 0, 60, 100, 1);
        struct prism_voice reference = synth.voice[0];
        struct prism_profile profile = {.clock = profile_test_clock};
        float out[BLOCK], expected[BLOCK];
        struct prism_voice attacking = synth.voice[0];
        struct prism_profile counts = {0};
        attacking.tail = 0.12f;
        prism_render_lane_measured(&attacking, 1, &p, 0, out, 0, 0, BLOCK, &counts, 1u);
        if (counts.kernel_blocks != 1 || counts.general_blocks || counts.fast_ticks)
            return 13 + (int)fixture;
        if (fixture == 0) {
            for (unsigned idle = 0; idle < 2; idle++) {
                struct prism_voice a = synth.voice[0], b = synth.voice[0];
                a.tail = b.tail = -0.15f;
                if (idle)
                    a.stage = b.stage = PRISM_IDLE;
                prism_fx2_mode = FX2_PM_LOCAL;
                prism_render_lane(&a, 1, &p, out, 0, 0, BLOCK);
                prism_fx2_mode = 0;
                prism_render_lane(&b, 1, &p, expected, 0, 0, BLOCK);
                if (memcmp(out, expected, sizeof out) || a.tail != b.tail || a.last != b.last)
                    return 17 + (int)idle;
            }
        }
        for (unsigned i = 0; i < RUN_BLOCKS; i++) {
            if (i == 40u)
                synth.voice[0].tail = reference.tail = -0.12f;
            if (i + 16u == RUN_BLOCKS) {
                synth.voice[0].tail = reference.tail = 0.05f;
                synth.voice[0].stage = reference.stage = PRISM_RELEASE;
                synth.voice[0].release_step = reference.release_step = 0.002f;
            }
            prism_render_lane_measured(synth.voice, 1, &p, 0, out, 0, 0, BLOCK, &profile, 1u);
            prism_render_voices(&reference, 1, &general, expected, BLOCK);
            for (unsigned f = 0; f < BLOCK; f++)
                if (!isfinite(out[f]) || fabsf(out[f]) > 8.0f)
                    return 1 + (int)fixture;
            if (fixture == 2 && memcmp(out, expected, sizeof out))
                return 5 + (int)fixture;
        }
        if (synth.voice[0].stage != PRISM_IDLE || profile.fast_samples < 430000u)
            return 9 + (int)fixture;
    }
    return 0;
}

int probe_pm_feedback(void)
{
    struct prism_controls c = {.sustain = 100};
    struct prism_render_params p;
    struct prism_synth s = {0};
    float mix;
    c.osc[0].wave = c.osc[1].wave = PRISM_SINE;
    c.osc[0].level = c.osc[1].level = 70;
    c.fm_amount[0][1] = c.fm_amount[1][0] = 50;
    prism_note_on(&s, 0, 60, 100, 1);
    struct prism_voice *v = &s.voice[0];
    v->osc[0].phase = 0.25f;
    prism_prepare(&c, &p);
    prism_render_voices(v, 1, &p, &mix, 1);
    if (v->previous[PRISM_SRC_OSC1] < 0.999f || v->previous[PRISM_SRC_OSC2] != 0.0f)
        return 1;
    prism_render_voices(v, 1, &p, &mix, 1);
    return v->previous[PRISM_SRC_OSC2] < 0.99f;
}

int probe_ram_voice_blocks(void)
{
    enum { BLOCK = 256, BLOCKS = 1723 };
    const enum prism_wave waves[] = {PRISM_SINE, PRISM_TRI, PRISM_PULSE, PRISM_SAW, PRISM_FOLD, PRISM_SAW, PRISM_SINE, PRISM_SUPERSAW};
    for (unsigned fixture = 0; fixture < sizeof waves / sizeof *waves; fixture++) {
        struct prism_controls c = {.cutoff = 73, .resonance = 38, .drive = 40, .attack = 22,
            .decay = 40, .sustain = 83, .release = 12, .filter_adsr = {8, 32, 60, 14}};
        c.osc[0].wave = waves[fixture];
        c.osc[0].level = 73;
        c.osc[0].p1 = 58;
        c.osc[0].p2 = 37;
        c.osc[0].width = 45;
        c.filter[0].key = 37;
        c.filter[0].env_amt = 56;
        if (fixture == 2) {
            c.sub_level = 20;
            c.sub_width = 55;
        }
        if (fixture == 4 || fixture == 5) {
            c.osc[1].wave = PRISM_HYBRID;
            c.osc[1].level = 44;
            c.osc[1].p1 = 35;
        }
        if (fixture == 7) {
            for (unsigned k = 1; k < PRISM_OSCS; k++) {
                c.osc[k].wave = PRISM_SUPERSAW;
                c.osc[k].level = 41;
                c.osc[k].p1 = 38 + (int)k;
                c.osc[k].p2 = 61;
            }
        }
        if (fixture == 4 || fixture == 7) {
            c.route = PRISM_STEREO;
            c.filter[0].model = PRISM_SALLEN_KEY;
            c.filter[1].model = PRISM_BIQUAD;
            c.filter[1].cutoff = 64;
            c.filter[1].resonance = 47;
        }
        if (fixture == 6) {
            c.osc[1].wave = c.osc[2].wave = PRISM_SINE;
            c.fm_amount[0][1] = 3;
            c.fm_amount[1][1] = -15;
            c.fm_amount[2][1] = 99;
            c.sub_level = 18;
            c.noise_level = 8;
            c.ring_level = 39;
            c.ring_mix = 86;
        }
        struct prism_render_params p;
        prism_prepare(&c, &p);
        struct prism_synth s = {0};
        prism_note_on(&s, 0, 48, 97, 1);
        struct prism_voice ref = s.voice[0];
        struct prism_profile profile = {.clock = profile_test_clock};
        for (unsigned i = 0; i < BLOCKS; i++) {
            if (i == 1500u) {
                s.voice[0].stage = ref.stage = PRISM_RELEASE;
                s.voice[0].tail = ref.tail = -0.15f;
            }
            float a[BLOCK], ar[BLOCK], b[BLOCK], br[BLOCK], unused_mod[BLOCK];
            /* A modulation buffer selects the general renderer. Source OFF writes zero to it. */
            prism_render_lane(&ref, 1, &p, a, ar, unused_mod, BLOCK);
            prism_render_lane_measured(s.voice, 1, &p, 0, b, br, 0, BLOCK, &profile, 1);
            if (memcmp(a, b, sizeof a) || memcmp(ar, br, sizeof ar))
                return 1 + (int)fixture;
            for (unsigned k = 0; k < BLOCK; k++)
                if (!isfinite(b[k]) || fabsf(b[k]) > 8.0f)
                    return 10 + (int)fixture;
        }
        if (profile.kernel_blocks < 1500u)
            return 20 + (int)fixture;
    }
    return 0;
}

int probe_m89_voice_blocks(void)
{
    enum { BLOCK = 256, BLOCKS = 1723 };
    for (unsigned fixture = 0; fixture < 6; fixture++) {
        struct prism_controls c = {.cutoff = 73, .resonance = 38, .drive = 40, .attack = 22,
            .decay = 40, .sustain = 83, .release = 12, .filter_adsr = {8, 32, 60, 14},
            .sub_level = 5, .sub_width = 50, .noise_level = 10, .ring_level = 12, .ring_mix = 60};
        unsigned serial = fixture % 3 == 0;
        c.half_rate = fixture >= 3;
        c.route = serial ? PRISM_SERIAL4 : fixture % 3 == 1 ? PRISM_STEREO : PRISM_BLEND;
        c.filter_mix = 41;
        c.osc[0].wave = serial ? PRISM_SINE : PRISM_FORMANT;
        c.osc[1].wave = PRISM_TRI;
        c.osc[2].wave = serial ? PRISM_SINE : PRISM_HYBRID;
        for (unsigned k = 0; k < PRISM_OSCS; k++) {
            c.osc[k].level = 29;
            c.osc[k].p1 = 45;
            c.osc[k].p2 = 66;
            c.osc[k].width = 50;
        }
        if (serial) {
            c.fm_amount[0][1] = 31;
            c.fm_amount[1][2] = -37;
        }
        c.filter[0].model = serial ? PRISM_MOOG : fixture % 3 == 1 ? PRISM_VOWEL : PRISM_SALLEN_KEY;
        c.filter[0].key = 37;
        c.filter[0].env_amt = 56;
        c.filter[1].model = PRISM_BIQUAD;
        c.filter[1].cutoff = 64;
        c.filter[1].resonance = 47;
        struct prism_synth ref = {0}, candidate = {0};
        struct prism_profile profile = {.clock = profile_test_clock};
        struct prism_render_params p;
        float sum = 0.0f;
        for (unsigned i = 0; i < BLOCKS; i++) {
            if (i % 220u == 0 || i % 220u == 100) {
                prism_note_on(&ref, 0, 40 + (int)(i % 31u), 99, 1);
                prism_note_on(&candidate, 0, 40 + (int)(i % 31u), 99, 1);
            } else if (i % 220u == 140) {
                prism_all_notes_off(&ref, 0, 0);
                prism_all_notes_off(&candidate, 0, 0);
            }
            if (i % 13u == 0)
                c.filter[1].cutoff = 25 + random_value(51);
            if (i == 100u)
                c.osc[1].wave = PRISM_PULSE;
            if (i == 105u)
                c.osc[1].wave = PRISM_TRI;
            prism_prepare(&c, &p);
            float l[BLOCK], r[BLOCK], a[BLOCK], b[BLOCK];
            prism_m89_flags = 0;
            prism_render_lane(ref.voice, 1, &p, l, r, 0, BLOCK);
            prism_m89_flags = M89_VOICES;
            prism_render_lane_measured(candidate.voice, 1, &p, 0, a, b, 0, BLOCK,
                                       i & 1u ? &profile : 0, 1);
            prism_m89_flags = 0;
            if (memcmp(a, l, sizeof a) || memcmp(b, r, sizeof b))
                return 1 + (int)fixture;
            for (unsigned k = 0; k < BLOCK; k++) {
                if (!isfinite(a[k]) || !isfinite(b[k]) || fabsf(a[k]) > 16.0f || fabsf(b[k]) > 16.0f)
                    return 10 + (int)fixture;
                sum += (a[k] + b[k]) * 0.5f;
            }
        }
        if (profile.kernel_blocks < 350u || !profile.general_blocks || fabsf(sum / (BLOCKS * BLOCK)) > 0.05f)
            return 20 + (int)fixture;
    }
    return 0;
}

int probe_pm_and_clip_options(void)
{
    const unsigned sends = 3;
    struct prism_voice voice = {0};
    struct prism_render_params p = {.mod_osc = {sends}};
    struct prism_profile profile = {.clock = profile_test_clock};
    voice.osc[0].wave = PRISM_SINE;
    for (unsigned i = 0; i < sends; i++)
        p.send[0][i] = (struct prism_mod_send){.source = PRISM_SRC_OSC1 + i, .phase = 0.125f * (float)(i + 1u)};
    for (unsigned j = 0; j < PRISM_RATE * 10u; j++) {
        for (unsigned i = 0; i < sends; i++)
            voice.previous[PRISM_SRC_OSC1 + i] = random_bipolar(&rng);
        struct model_frame standard = {.pm_phase = j * 42000791u, .pm_step = 42000791u, .pm_scale = 1.0f};
        standard.pm_limit = 268427264;
        for (unsigned i = 0; i < sends; i++)
            standard.pm_depth[i] = (int)(p.send[0][i].phase * 16384.0f);
        struct model_frame unrolled = standard, integer = standard, sampled = standard;
        p.pm_options = 0;
        float ref = coupled_oscillator(&voice, &p, 0, &standard, j, 0);
        p.pm_options = PRISM_PM_UNROLL;
        float pair = coupled_oscillator(&voice, &p, 0, &unrolled, j, 0);
        p.pm_options = PRISM_PM_INTEGER | PRISM_PM_UNROLL;
        float fixed = coupled_oscillator(&voice, &p, 0, &integer, j, 0);
        float traced = coupled_oscillator(&voice, &p, 0, &sampled, j, &profile);
        if (pair != ref || traced != fixed || integer.pm_phase != standard.pm_phase ||
            !isfinite(fixed) || fabsf(fixed - ref) > 0.0007f)
            return 1;
    }
    for (unsigned i = 0; i < sends; i++)
        if (profile.coupled[0][0][i].count != PRISM_RATE * 10u)
            return 2;
    for (unsigned j = 0; j < PRISM_RATE * 10u; j++) {
        float old = 16.0f * random_bipolar(&rng);
        float x = 16.0f * random_bipolar(&rng);
        struct prism_dist_state a = {.previous = old}, b = a;
        float reference = aa_clip_mode(&a, x, 0), fast = aa_clip_mode(&b, x, 1);
        if (!isfinite(fast) || fabsf(fast - reference) > 0.0008f || b.previous != x)
            return 3;
    }
    return 0;
}

int probe_sine_xmod(void)
{
    struct prism_controls c = {0};
    struct prism_render_params p;
    struct prism_voice voice = {0};
    c.osc[0].wave = c.osc[1].wave = PRISM_SINE;
    c.fm_amount[0][1] = 100;
    c.fm_type[0][1] = 1;
    prism_prepare(&c, &p);
    voice.osc[0].wave = PRISM_SINE;
    struct prism_osc reference = voice.osc[0];
    struct model_frame frame = {.dt = 0.02f, .pm_scale = 1.0f};
    for (unsigned i = 0; i < 2048; i++) {
        float mod = random_bipolar(&rng);
        voice.previous[PRISM_SRC_OSC2] = mod;
        struct model_frame original = frame;
        float factor = 1.0f + mod * (0.693147f + mod * (0.240227f + mod * 0.055504f));
        original.dt = bounded(original.dt * factor, 0.000001f, 0.45f);
        float expected = model_oscillator(&reference, &original, 0.0f);
        float actual = coupled_oscillator(&voice, &p, 0, &frame, i, 0);
        if (fabsf(actual - expected) > 1.0e-6f || voice.osc[0].phase != reference.phase)
            return 1;
    }
    return 0;
}

static uint32_t profile_test_clock(void)
{
    static uint32_t ticks;
    return ++ticks;
}

int probe_fm_profile(void)
{
    enum { FRAMES = 64 };
    struct prism_controls c = {.sustain = 100};
    struct prism_render_params p;
    struct prism_synth s = {0};
    struct prism_profile profile = {.clock = profile_test_clock};
    float measured[FRAMES], plain[FRAMES];
    c.osc[0].wave = c.osc[1].wave = PRISM_SINE;
    c.osc[0].level = c.osc[1].level = 70;
    prism_note_on(&s, 0, 60, 100, 1);
    prism_prepare(&c, &p);
    prism_render_lane_measured(s.voice, 1, &p, 0, measured, 0, 0, FRAMES, &profile, 1);
    if (profile.uncoupled.count != 1 || !profile.uncoupled.ticks)
        return 1;

    c.route = PRISM_PARALLEL;
    c.fm_amount[0][1] = 60;
    c.fm_amount[1][0] = -60;
    c.fm_type[1][0] = 1;
    c.filter[0].fm_src = c.filter[1].fm_src = PRISM_SRC_OSC1;
    c.filter[0].fm_amt = c.filter[1].fm_amt = 70;
    prism_prepare(&c, &p);
    struct prism_voice unmeasured = s.voice[0];
    prism_render_lane_measured(s.voice, 1, &p, 0, measured, 0, 0, FRAMES, &profile, 1);
    prism_render_voices(&unmeasured, 1, &p, plain, FRAMES);
    if (profile.uncoupled.count != 1 || memcmp(measured, plain, sizeof plain))
        return 2;
    if (profile.coupled[0][0][PRISM_SRC_OSC2 - 1].count != 2 ||
        profile.coupled[1][1][PRISM_SRC_OSC1 - 1].count != 2 ||
        profile.coupled[0][1][PRISM_SRC_OSC1 - 1].count != 0)
        return 3;
    if (profile.filter_fm[0].count != 2 || profile.filter_fm[1].count != 2)
        return 4;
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
        float y = ladder_step(x, state, &p.filter[0]);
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

void probe_model_profile(unsigned model, unsigned n, unsigned bin, float *out, unsigned economy)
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
    struct model_frame f = {.economy = economy, .p1 = 0.57f, .p2 = 0.62f, .p3 = 0.31f};
    if (model == PRISM_FM)
        f.p1 = 0.20f; /* ratio 2 for a harmonic-bin test */
    if (model == PRISM_SUPERSAW)
        f.p1 = 0.0f; /* detuned saws are intentionally inharmonic */
    prism_init_models();
    prism_prepare(&c, &p);
    voice_pitch(&f, &voice, &p, 0, dt);
    for (unsigned i = 0; i < 4u * n; i++) {
        osc->phase = (float)((i * bin) % n) / (float)n;
        float value = model_oscillator(osc, &f, 0.0f);
        if (i >= 3u * n)
            out[i - 3u * n] = value;
    }
}

void probe_model(unsigned model, unsigned n, unsigned bin, float *out)
{
    probe_model_profile(model, n, bin, out, 0);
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
    for (unsigned half = 0; half < 2; half++) {
        c.half_rate = half;
        c.unison = 3;
        prism_prepare(&c, &p);
        prism_play(&s, &c, 8, 1, 48, 1);
        prism_render_bus(s.voice, PRISM_VOICES, &p, left, right, 256);
        prism_play(&s, &c, 8, 1, 60, 127);
        unsigned length = half ? 110 : 221;
        prism_render_bus(s.voice, PRISM_VOICES, &p, left, right, length / 2);
        for (unsigned i = 0; i < PRISM_VOICES; i++)
            if (s.voice[i].stage != PRISM_IDLE && fabsf(s.voice[i].velocity - 0.5f) > 0.01f)
                return 21;
        prism_play(&s, &c, 8, 1, 60, 0);
        prism_render_bus(s.voice, PRISM_VOICES, &p, left, right, length);
        if (s.voice[0].velocity != 1.0f / 127.0f || s.voice[0].velocity_frames)
            return 22;
        s = (struct prism_synth){0};
    }
    c.half_rate = 0;
    c.unison = 1;
    c.velocity_flatten = 100;
    prism_prepare(&c, &p);
    float reference[256];
    for (unsigned velocity = 1; velocity <= 127; velocity += 126) {
        prism_play(&s, &c, 8, 1, 60, velocity);
        prism_render_bus(s.voice, PRISM_VOICES, &p, left, right, 256);
        if (s.env5_velocity != 1.0f || s.voice[0].velocity != 1.0f)
            return 23;
        if (velocity == 1)
            memcpy(reference, left, sizeof left);
        else if (memcmp(reference, left, sizeof left))
            return 24;
        s = (struct prism_synth){0};
    }
    c.velocity_flatten = 0;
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
    struct prism_delay_window window = prism_string_window(v, &p, 0);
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
            result += ladder_step(((float)(i % 97u) - 48.0f) * 0.01f, state, &p.filter[0]);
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

static struct prism_controls m3_patch(void)
{
    struct prism_controls c = {
        .cutoff = 80, .resonance = 45, .drive = 10, .sustain = 100, .limit = 8,
        .osc = {{.wave = PRISM_SAW, .level = 60}, {.wave = PRISM_SINE, .coarse = -12, .level = 40},
                {.wave = PRISM_SQUARE, .coarse = 7, .level = 25}},
        .filter = {{.shape = 50}, {.cutoff = 75, .resonance = 30, .shape = 50},
                   {.cutoff = 70, .resonance = 25, .shape = 50}},
        .filter_mix = 50, .dist_mix = 70, .dist_amount = 65, .dist_shape = 50,
        .filter_adsr = {0, 25, 50, 5}, .env5_adsr = {0, 30, 30, 10},
    };
    return c;
}

int probe_m3_units(void)
{
    static int16_t combs[2 * PRISM_VOICES + 2][PRISM_COMB];
    struct prism_synth synth = {0};
    prism_attach_combs(&synth, combs);
    struct prism_filter_state state = {.delay = combs[0]};
    for (int model = PRISM_MOOG; model <= PRISM_COMB_FILTER; model++) {
        for (int mode = 0; mode < 9; mode++) {
            if (prism_filter_mode(model, mode) != mode)
                continue;
            struct prism_filter_control c = {.model = model, .mode = mode, .cutoff = 55, .resonance = 100, .shape = 50};
            struct prism_filter filter;
            filter_prepare(&filter, &c, 0);
            state.model_tag = 0;
            filter_reset(&state, &filter);
            float dc = 0.0f, power = 0.0f;
            for (unsigned i = 0; i < 8192; i++) {
                float sample = filter_sample(&state, &filter, 0.25f * sine_turn((float)i * (1.0f / 64.0f)));
                if (!isfinite(sample) || fabsf(sample) > 10.0f)
                    return 10 + model;
                if (i >= 4096) {
                    dc += sample;
                    power += sample * sample;
                }
            }
            if (fabsf(dc) > 4096.0f * 0.06f || power < 1.0e-9f)
                return 20 + model;
        }
    }
    for (int type = PRISM_LIGHT; type <= PRISM_HP_DIST; type++) {
        struct prism_controls c = m3_patch();
        c.dist_type = type;
        c.dist_mix = c.dist_amount = c.dist_boost = 100;
        struct prism_render_params p;
        prism_prepare(&c, &p);
        struct prism_dist_state dist = {0};
        float dc = 0.0f, power = 0.0f;
        for (unsigned i = 0; i < 8192; i++) {
            float sample = distortion_sample(&dist, &p, 0.4f * sine_turn((float)i * (1.0f / 59.0f)));
            if (!isfinite(sample) || fabsf(sample) > 4.0f)
                return 30 + type;
            if (i >= 4096) {
                dc += sample;
                power += sample * sample;
            }
        }
        if (fabsf(dc) > 4096.0f * 0.02f || power < 0.001f)
            return 50 + type;
    }

    /* Isolate the F1 left / F2 right routing and prove F2 bypass at SINGLE. */
    struct prism_controls c = m3_patch();
    c.route = PRISM_STEREO;
    c.cutoff = 0;
    c.filter[1] = (struct prism_filter_control){.model = PRISM_BIQUAD, .cutoff = 100};
    c.osc[0].wave = PRISM_SINE;
    c.osc[1].level = c.osc[2].level = 0;
    struct prism_render_params p;
    prism_prepare(&c, &p);
    enum { BLOCK = 256 };
    float left[BLOCK], right[BLOCK], zero[BLOCK] = {0};
    int32_t stereo[2 * BLOCK];
    prism_play(&synth, &c, 1, 0, 69, 127);
    for (unsigned i = 0; i < 10; i++)
        prism_render_bus(synth.voice, PRISM_VOICES, &p, left, right, BLOCK);
    float l = 0.0f, r = 0.0f;
    for (unsigned i = 0; i < BLOCK; i++) {
        l += fabsf(left[i]);
        r += fabsf(right[i]);
    }
    if (r < 10.0f || l > r / 50.0f)
        return 65;
    c.route = PRISM_SINGLE;
    prism_prepare(&c, &p);
    prism_render_bus(synth.voice, PRISM_VOICES, &p, left, right, BLOCK);
    for (unsigned i = 0; i < BLOCK; i++)
        if (left[i] != right[i])
            return 66;

    for (int trigger = 0; trigger <= 2; trigger++) {
        synth = (struct prism_synth){0};
        c.f3_on = 1;
        c.env5_trigger = trigger;
        c.env5_adsr[0] = 50;
        prism_prepare(&c, &p);
        prism_play(&synth, &c, 8, 0, 60, 127);
        if ((synth.env5.stage != PRISM_IDLE) != (trigger != 2))
            return 67;
        prism_output_fx(&synth, &p, stereo, zero, zero, zero, zero, 0, 0, BLOCK, 4096, 100, 0);
        float env = synth.env5.value;
        prism_play(&synth, &c, 8, 0, 64, 127);
        if (synth.env5.stage != PRISM_ATTACK || synth.env5.value != (trigger == 1 ? env : 0.0f))
            return 68;
        prism_output_fx(&synth, &p, stereo, zero, zero, zero, zero, 0, 0, BLOCK, 4096, 100, 0);
        prism_play(&synth, &c, 8, 0, 64, 0);
        if (synth.env5.stage != PRISM_ATTACK)
            return 69;
        prism_play(&synth, &c, 8, 0, 60, 0);
        if (synth.env5.stage != PRISM_RELEASE)
            return 70;
    }
    return 0;
}

int probe_m3_comb_backup(void)
{
    static int16_t storage[2 * PRISM_VOICES + 2][PRISM_COMB];
    struct prism_synth synth = {0};
    prism_attach_combs(&synth, storage);
    struct prism_controls c = m3_patch();
    c.filter[0].model = PRISM_COMB_FILTER;
    struct prism_render_params p;
    prism_prepare(&c, &p);
    prism_play(&synth, &c, 1, 0, 48, 127);
    struct prism_voice *v = &synth.voice[0];
    struct prism_delay_window window = prism_comb_window(v, &p, 0);
    if (window.ring != storage[0] || window.head || window.length != PRISM_COMB)
        return 1;
    enum { BLOCK = 256 };
    float audio[BLOCK], replay[BLOCK];
    int16_t saved[BLOCK];
    for (unsigned i = 0; i < 7; i++)
        prism_render_bus(v, 1, &p, audio, 0, BLOCK);
    prism_render_bus(v, 1, &p, audio, 0, 241);
    window = prism_comb_window(v, &p, 0);
    if (window.head != 2033)
        return 2;
    for (unsigned i = 0; i < BLOCK; i++)
        saved[i] = window.ring[(window.head + i) & (window.length - 1u)];
    struct prism_voice trial = *v;
    prism_render_bus(&trial, 1, &p, audio, 0, BLOCK);
    for (unsigned i = 0; i < BLOCK; i++)
        window.ring[(window.head + i) & (window.length - 1u)] = saved[i];
    prism_render_bus(v, 1, &p, replay, 0, BLOCK);
    for (unsigned i = 0; i < BLOCK; i++)
        if (audio[i] != replay[i])
            return 3;
    return 0;
}

static void m3_matrix(struct prism_controls *c, unsigned kind)
{
    if (kind == 0)
        return;
    c->osc[1].level = 0; /* A muted modulator must still run. */
    c->osc[2].level = 30;
    c->fm_amount[0][1] = 70;
    if (kind >= 2) {
        c->fm_type[0][1] = 1;
        c->fm_amount[0][0] = -25;
    }
    if (kind >= 3) {
        c->route = PRISM_BLEND;
        c->f3_on = 1;
        c->dist_type = PRISM_HARD;
        c->filter[1].model = PRISM_BIQUAD;
        c->filter[2].model = PRISM_SALLEN_KEY;
        c->filter[0].fm_src = PRISM_SRC_F2;
        c->filter[1].fm_src = PRISM_SRC_OSC2;
        c->filter[2].fm_src = PRISM_SRC_RING;
        c->filter[0].fm_amt = c->filter[1].fm_amt = c->filter[2].fm_amt = 40;
        c->aux_source[0] = PRISM_SRC_NOISE;
        c->aux_amount[0] = 20;
        c->ring_src = PRISM_SRC_SUB;
        c->ring_mod = 40;
    }
}

int probe_m3_stress(void)
{
    enum { BLOCK = 256 };
    float left[BLOCK], right[BLOCK], mod[BLOCK], zero[BLOCK] = {0};
    int32_t stereo[2 * BLOCK];
    static int16_t combs[2 * PRISM_VOICES + 2][PRISM_COMB];
    static int16_t strings[PRISM_VOICES][PRISM_OSCS][PRISM_STRING];
    struct prism_synth synth = {0};
    prism_attach_combs(&synth, combs);
    prism_attach_strings(&synth, strings);
    prism_init_models();
    uint32_t random = 1123;
    for (unsigned i = 0; i < PRISM_RATE * 10u / BLOCK + 1u; i++) {
        struct prism_controls c = m3_patch();
        m3_matrix(&c, 3);
        c.route = (int)(i % 9u);
        c.dist_type = (int)(i % 12u);
        c.cutoff = (int)(random_bipolar(&random) * 50.0f + 50.0f);
        c.resonance = (int)(random_bipolar(&random) * 50.0f + 50.0f);
        c.drive = (int)(random_bipolar(&random) * 50.0f + 50.0f);
        c.dist_amount = (int)(random_bipolar(&random) * 50.0f + 50.0f);
        c.dist_boost = (int)(random_bipolar(&random) * 50.0f + 50.0f);
        c.dist_mix = (int)(random_bipolar(&random) * 50.0f + 50.0f);
        c.dist_shape = (int)(random_bipolar(&random) * 50.0f + 50.0f);
        for (unsigned k = 0; k < 3; k++) {
            c.filter[k].cutoff = (int)(random_bipolar(&random) * 50.0f + 50.0f);
            c.filter[k].resonance = (int)(random_bipolar(&random) * 50.0f + 50.0f);
            c.filter[k].drive = (int)(random_bipolar(&random) * 50.0f + 50.0f);
            c.filter[k].shape = (int)(random_bipolar(&random) * 50.0f + 50.0f);
            c.filter[k].shift = (int)(100.0f * random_bipolar(&random));
            c.filter[k].model = (int)((i / 5u + k) % 7u);
            c.filter[k].fm_src = (int)((i / 7u + k) % 9u);
            c.filter[k].fm_amt = (int)(100.0f * random_bipolar(&random));
            c.filter[k].env_amt = (int)(100.0f * random_bipolar(&random));
            c.filter[k].mode = (int)((i / 11u + k) % 9u);
            c.filter[k].key = (int)(50.0f + 50.0f * random_bipolar(&random));
            c.osc[k].wave = (enum prism_wave)(1 + (i / 11u + k) % 20u);
            for (unsigned src = 0; src < PRISM_OSCS; src++) {
                c.fm_amount[k][src] = (int)(100.0f * random_bipolar(&random));
                c.fm_type[k][src] = (int)((i + k + src) & 1u);
            }
        }
        struct prism_render_params p;
        prism_prepare(&c, &p);
        prism_set_voice_limit(&synth, p.limit);
        if (i % 2u)
            prism_play(&synth, &c, p.limit, 0, 30 + (int)(i % 61u), 120);
        prism_render_lane(synth.voice, PRISM_VOICES, &p, left, right, p.global_source ? mod : 0, BLOCK);
        prism_output_fx(&synth, &p, stereo, left, right, zero, zero, p.global_source ? mod : 0, zero,
                        BLOCK, 4096, 100, 0);
        for (unsigned k = 0; k < BLOCK; k++)
            if (!isfinite(left[k]) || !isfinite(right[k]) || fabsf(left[k]) > 24.0f || fabsf(right[k]) > 24.0f
                ||
                stereo[k * 2u] > 8388607 || stereo[k * 2u] < -8388607 ||
                stereo[k * 2u + 1u] > 8388607 || stereo[k * 2u + 1u] < -8388607)
                return (int)(i + 1u);
        if (i % 9u == 0)
            prism_stop_source(&synth, &c, p.limit, 0, 0);
    }
    return 0;
}

void probe_m3_cost(unsigned kind, unsigned option, float *ns, float *ticks, unsigned *limit)
{
    enum { BLOCK = 256, FRAMES = 1u << 17 };
    struct prism_controls c = m3_patch();
    float left[BLOCK], right[BLOCK], mod[BLOCK], zero[BLOCK] = {0};
    int32_t stereo[BLOCK * 2];
    struct prism_synth synth = {0};
    static int16_t combs[2 * PRISM_VOICES + 2][PRISM_COMB];
    prism_attach_combs(&synth, combs);
    if (kind == 0)
        c.filter[0].model = (int)option;
    else if (kind == 1)
        c.dist_type = (int)option;
    else if (kind == 2) {
        c.f3_on = c.filter[2].env_amt = 1;
        c.filter[2].model = (int)option;
    } else if (kind == 3)
        c.route = (int)option;
    else
        m3_matrix(&c, option);
    struct prism_render_params p;
    prism_prepare(&c, &p);
    *limit = p.limit;
    unsigned active = kind == 4 ? p.limit : 1;
    for (unsigned i = 0; i < active; i++)
        prism_play(&synth, &c, p.limit, 0, 45 + (int)i * 3, 127);
    uint64_t start = nanos(), begin = reference_ticks();
    for (unsigned i = 0; i < FRAMES / BLOCK; i++) {
        prism_render_lane(synth.voice, PRISM_VOICES, &p, left, right, p.global_source ? mod : 0, BLOCK);
        prism_output_fx(&synth, &p, stereo, left, right, zero, zero, p.global_source ? mod : 0, zero,
                        BLOCK, 4096, 100, 0);
    }
    *ticks = (float)(reference_ticks() - begin) / FRAMES;
    *ns = (float)(nanos() - start) / FRAMES;
}

int probe_m3_coupling(void)
{
    struct prism_controls c = m3_patch();
    c.filter[0].model = PRISM_BIQUAD;
    c.osc[0].wave = PRISM_SINE;
    c.osc[1].level = c.osc[2].level = 0;
    struct prism_render_params p;
    prism_prepare(&c, &p);
    if (p.coupled || p.enabled != 1u)
        return 1;
    c.fm_amount[0][1] = 80;
    c.fm_amount[1][0] = -50;
    prism_prepare(&c, &p);
    if (!p.coupled || p.enabled != 3u)
        return 2;
    struct prism_synth s = {0};
    prism_play(&s, &c, 1, 0, 69, 127);
    float mono;
    struct prism_voice *v = &s.voice[0];
    v->osc[0].phase = 0.1f;
    v->osc[1].phase = 0.25f;
    prism_render_bus(v, 1, &p, &mono, 0, 1);
    /* Both sends see zero at the first frame even though oscillator 1 is processed first. */
    if (fabsf(v->previous[PRISM_SRC_OSC1] - sine_turn(0.1f)) > 0.00001f ||
        fabsf(v->previous[PRISM_SRC_OSC2] - 1.0f) > 0.00001f)
        return 3;
    float next = v->osc[0].phase, source = v->previous[PRISM_SRC_OSC2];
    prism_render_bus(v, 1, &p, &mono, 0, 1);
    if (fabsf(v->previous[PRISM_SRC_OSC1] - sine_turn(next + 0.40f * source)) > 0.00001f)
        return 4;
    c.fm_type[0][1] = 1;
    prism_prepare(&c, &p);
    float start = v->osc[0].phase;
    prism_render_bus(v, 1, &p, &mono, 0, 1);
    if (fabsf(v->previous[PRISM_SRC_OSC1] - sine_turn(start)) > 0.00001f ||
        v->osc[0].phase - start <= p.tune)
        return 5;
    return 0;
}

int probe_m3_xmod_models(void)
{
    const enum prism_wave models[] = {PRISM_TRI, PRISM_PULSE, PRISM_FM, PRISM_PD, PRISM_FOLD};
    for (unsigned model = 0; model < sizeof models / sizeof *models; model++) {
        struct prism_voice voice = {0};
        struct prism_render_params p = {0};
        p.waves[0] = voice.osc[0].wave = models[model];
        voice.osc[0].dc = 0.19f;
        struct prism_osc reference = voice.osc[0];
        uint32_t random = 389;
        for (unsigned i = 0; i < PRISM_RATE * 10u; i++) {
            float pitch = random_bipolar(&random);
            float factor = 1.0f + pitch * (0.693147f + pitch * (0.240227f + pitch * 0.055504f));
            float rate = 0.5f * (1.0f + random_bipolar(&random));
            float phase = (i & 7u) ? 0.5f * random_bipolar(&random) : 0.0f;
            struct model_frame frame = {
                .dt = bounded(0.45f * rate * rate * rate * rate, 0.000001f, 0.45f),
                .width = 0.5f + 0.45f * random_bipolar(&random),
                .p1 = 0.5f + 0.5f * random_bipolar(&random),
                .p2 = 0.5f + 0.5f * random_bipolar(&random),
                .p3 = 0.5f + 0.5f * random_bipolar(&random),
                .fm_step = 0.44f * rate,
                .fm_amount = 0.64f * rate,
            };
            struct model_frame generic = frame;
            generic.dt = bounded(frame.dt * factor, 0.000001f, 0.45f);
            generic.inv = 1.0f / generic.dt;
            generic.width = bounded(frame.width, generic.dt, 1.0f - generic.dt);
            generic.fm_step = bounded(frame.fm_step * factor, 0.0f, 0.45f);
            float want = model_oscillator(&reference, &generic, phase);
            float got = xmod_voice_sample(&voice, &p, 0, &frame, i, phase, factor);
            if (got != want || fm_fabsf(got) > 3.0f ||
                voice.osc[0].phase != reference.phase || voice.osc[0].dc != reference.dc ||
                voice.osc[0].state.aux != reference.state.aux ||
                voice.osc[0].state.feedback != reference.state.feedback)
                return (int)model + 1;
        }
    }
    return 0;
}

int probe_m3_delay_voices(void)
{
    int16_t string_ring[2][PRISM_STRING] = {{0}};
    int16_t comb_ring[2][PRISM_COMB] = {{0}};
    struct prism_osc strings[2] = {
        {.wave = PRISM_KS, .state = {.string = string_ring[0], .random = 332}},
        {.wave = PRISM_KS, .state = {.string = string_ring[1], .random = 332}},
    };
    struct prism_filter_state combs[2] = {{.delay = comb_ring[0]}, {.delay = comb_ring[1]}};
    uint32_t random = 3997;
    for (unsigned elapsed = 0; elapsed < PRISM_RATE * 10u; ) {
        if (!(elapsed & 8191u)) {
            strings[0].state.string_fill = strings[1].state.string_fill = 0;
            combs[0].fill = combs[1].fill = 0;
        }
        float rate = 0.5f * (1.0f + random_bipolar(&random));
        float p1 = 0.5f * (1.0f + random_bipolar(&random));
        float p2 = 0.5f * (1.0f + random_bipolar(&random));
        struct model_frame f = {.dt = bounded(0.45f * rate * rate * rate, 0.000001f, 0.45f),
            .p1 = p1, .p2 = p2};
        f.inv = 1.0f / f.dt;
        tune_string(&f);
        struct prism_filter c = {.model = PRISM_COMB_FILTER, .mode = (int)(elapsed >> 8) % 3,
            .delay = 2.0f + rate * (float)(PRISM_COMB - 4u), .shape = p2, .resonance = p1};
        struct string_run string = string_run_begin(&strings[1], &f);
        struct comb_run comb = comb_run_begin(&combs[1], &c);
        for (unsigned i = 0; i < 256u; i++) {
            float excitation = random_bipolar(&random);
            float a = model_oscillator(&strings[0], &f, 0.0f);
            float b = string_run_step(&string);
            float x = filter_sample(&combs[0], &c, excitation);
            float y = comb_run_step(&comb, excitation);
            if (a != b || x != y || fm_fabsf(b) > 2.2f || fm_fabsf(y) > 3.0f)
                return 1;
        }
        string_run_end(&strings[1], &string);
        comb_run_end(&combs[1], &comb);
        const struct prism_model_state *a = &strings[0].state, *b = &strings[1].state;
        if (strings[0].phase != strings[1].phase || strings[0].dc != strings[1].dc ||
            a->string_head != b->string_head || a->string_fill != b->string_fill || a->random != b->random ||
            a->string_ap != b->string_ap || a->string_last != b->string_last || a->feedback != b->feedback ||
            memcmp(string_ring[0], string_ring[1], sizeof string_ring[0]))
            return 2;
        if (combs[0].head != combs[1].head || combs[0].fill != combs[1].fill || combs[0].z[0] != combs[1].z[0] ||
            memcmp(comb_ring[0], comb_ring[1], sizeof comb_ring[0]))
            return 3;
        elapsed += 256u;
    }
    return 0;
}

#include "../firmware/engine/modulation.h"

int probe_m4(void)
{
    struct prism_contour env = {0};
    int settings[] = {0, 0, 50, 0};
    struct prism_envelope_control extra = {.delay=10, .hold=10, .velocity=100, .slope={50,-50,50}};
    struct prism_adsr rates = prism_contour_rates(settings, &extra);
    prism_contour_gate(&env, 1, 1);
    if (prism_contour_advance(&env, &rates, 200, 60, 0.5f) != 0.0f || env.stage != PRISM_DELAY)
        return 1;
    float attack = prism_contour_advance(&env, &rates, 320, 60, 0.5f);
    if (!(attack > 0.0f && attack < 0.5f) || env.stage != PRISM_ATTACK)
        return 2;
    if (prism_contour_advance(&env, &rates, 512, 60, 0.5f) != 0.5f || env.stage != PRISM_HOLD)
        return 3;
    if (prism_contour_advance(&env, &rates, 650, 60, 0.5f) != 0.25f || env.stage != PRISM_SUSTAIN)
        return 4;
    prism_contour_gate(&env, 0, 0);
    if (prism_contour_advance(&env, &rates, 768, 60, 0.5f) != 0.0f || env.stage != PRISM_IDLE)
        return 5;
    uint32_t rng = 3177;
    struct prism_lfo lfo = {.random=91};
    for (unsigned i = 0; i < PRISM_RATE * 10u / 64u; i++) {
        float rnd = 0.5f * (1.0f + random_bipolar(&rng));
        rates.delay = rates.hold = 4000.0f * rnd;
        rates.key = 0.04f * random_bipolar(&rng);
        rates.loop = (i & 2u) != 0;
        rates.slope[0] = random_bipolar(&rng);
        prism_contour_gate(&env, i % 75u == 0, i % 150u < 118u);
        float e = prism_contour_advance(&env, &rates, 64, (int)(i % 128u), rnd);
        struct prism_lfo_config config = {.shape=(int)(i%8u), .reset=(int)(i%3u), .speed=20.0f*rnd,
            .phase=rnd, .depth=1.0f, .symmetry=0.05f+0.9f*rnd, .fade=0.001f+rnd,
            .attack=0.001f+rnd, .decay=0.001f+rnd, .env=rnd, .key=0.01f*rnd};
        float y = lfo_step(&lfo, &config, 64.0f/PRISM_RATE, (int)(i%128u), i%75u==0, i/100u);
        if (!(e>=0.0f && e<=1.0f && y>=-1.0f && y<=1.0f))
            return 6;
    }
    return mod_curve(-0.5f, 1) == -0.25f && mod_curve(0.59f, 2) == 0.5f ? 0 : 7;
}

int probe_velocity_amp(void)
{
    for (unsigned half = 0; half < 2; half++) {
        struct prism_controls c = m3_patch();
        c.half_rate = half;
        c.envelope[0] = (struct prism_envelope_control){.velocity = 82, .delay = 9, .hold = 8};
        c.attack = 1;
        c.decay = 2;
        c.sustain = 38;
        c.release = 1;
        struct prism_synth synth = {0};
        prism_play(&synth, &c, 1, 0, 60, 42);
        struct prism_voice *v = &synth.voice[0];
        struct prism_contour ref = v->amp_env;
        struct prism_render_params p;
        prism_prepare(&c, &p);
        for (unsigned i = 0; i < 2500; i++) {
            if (i == 42 || i == 132 || i == 900) {
                if (i == 42)
                    c.envelope[0].delay = 0;
                else if (i == 132)
                    c.envelope[0].hold = 0;
                else
                    c.sustain = 51;
                prism_prepare(&c, &p);
            }
            if (i == 1200)
                v->stage = PRISM_RELEASE;
            unsigned stage = v->stage;
            float expected = v->env, output;
            if (stage != PRISM_IDLE) {
                if (ref.stage == PRISM_IDLE && stage != PRISM_RELEASE)
                    prism_contour_gate(&ref, 1, 1);
                prism_contour_gate(&ref, 0, stage != PRISM_RELEASE);
                expected = prism_contour_advance(&ref, &p.amp_adsr, 1, v->note, v->velocity);
                if (ref.stage == PRISM_IDLE || (stage == PRISM_RELEASE && expected <= 0.000001f)) {
                    expected = 0.0f;
                    stage = PRISM_IDLE;
                }
            }
            prism_render_voices(v, 1, &p, &output, 1);
            if (!isfinite(output) || v->stage != stage || v->env != expected ||
                v->amp_env.stage != ref.stage || v->amp_env.from != ref.from ||
                v->amp_env.elapsed != ref.elapsed || v->amp_env.release != ref.release ||
                v->amp_env.value != ref.value || v->amp_env.output != ref.output)
                return (int)i + 1;
        }
    }
    return 0;
}

void probe_m4_cost(unsigned kind, float *ns, float *ticks)
{
    enum { ITERATIONS = 1u << 19 };
    struct prism_lfo lfo = {.random=91};
    struct prism_contour env = {0};
    struct prism_lfo_config config = {.shape=7, .reset=1, .speed=10.0f, .depth=1.0f,
        .symmetry=0.5f, .fade=0.01f, .attack=0.1f, .decay=0.2f, .env=0.5f};
    int settings[] = {4, 8, 40, 20};
    struct prism_envelope_control extra = {.delay=5, .hold=5, .velocity=60, .key=25, .slope={20,-50,50}};
    struct prism_adsr rates = prism_contour_rates(settings, &extra);
    struct prism_controls controls = m3_patch();
    struct prism_render_params p;
    volatile float result = 0;
    uint64_t start = nanos(), begin = reference_ticks();
    for (unsigned i = 0; i < ITERATIONS; i++) {
        if (kind == 0) {
            prism_contour_gate(&env, i % 1024u == 0, i % 1024u < 900u);
            result = prism_contour_advance(&env, &rates, 1, 72, 0.8f);
        } else if (kind == 1) {
            result = lfo_step(&lfo, &config, 256.0f/PRISM_RATE, 60, i % 300u == 0, i / 100u);
        } else {
            controls.cutoff = (int)(i % 101u);
            prism_prepare(&controls, &p);
            result = p.filter[0].g[0];
        }
    }
    (void)result;
    *ticks = (float)(reference_ticks() - begin) / ITERATIONS;
    *ns = (float)(nanos() - start) / ITERATIONS;
}

static struct prism_fx_config m5_fx(void)
{
    return (struct prism_fx_config){
        .mask=31, .stages=6, .chorus_mix=.45f, .chorus_rate=.00014f, .chorus_depth=85, .chorus_time=350,
        .phaser_mix=.55f, .phaser_rate=.0003f, .phaser_depth=.42f, .phaser_feedback=.25f,
        .delay_mix=.45f, .delay_time=1102.5f, .delay_feedback=.55f, .delay_tone=.58f, .delay_spread=1.0f,
        .reverb_mix=.45f, .room=.7f, .damp=.55f, .pre=110.0f,
        .threshold=-18.0f, .ratio=.75f, .makeup=1.0f, .attack=.004f, .release=.0004f, .knee=6.0f,
    };
}

static unsigned output_attempts;

static int run_output_job(void (*job)(uint32_t), uint32_t frames)
{
    if (++output_attempts % 3u == 0)
        return 0;
    job(frames);
    return 1;
}

static int wait_output_job(void)
{
    static unsigned calls;
    /* Exercise successful commits and dropped jobs that must be rendered again. */
    return (++calls & 1u) ? 0 : -1;
}

static int probe_split_filter(enum prism_filter_model model)
{
    enum { BLOCK = 256 };
    static struct prism_fx_storage memory[2];
    memset(memory, 0, sizeof memory);
    output_attempts = 0;
    struct prism_synth baseline = {.fx.memory = &memory[0], .env5_note = 55};
    struct prism_synth candidate = {.fx.memory = &memory[1], .env5_note = 55};
    struct prism_controls c = {.f3_on = 1, .dist_type = PRISM_HARD, .dist_amount = 55, .dist_mix = 60,
        .env5_adsr = {25, 40, 35, 58}};
    c.filter[2] = (struct prism_filter_control){.model = model, .cutoff = 67, .resonance = 45,
        .drive = 20, .key = 37, .env_amt = 50};
    struct prism_render_params p;
    prism_prepare(&c, &p);
    prism_contour_gate(&baseline.env5, 1, 1);
    candidate.env5 = baseline.env5;
    struct prism_fx_config fx = m5_fx();
    fx.mask = PRISM_FX_REVERB;
    for (unsigned i = 0; i < 1723u; i++) {
        float left[BLOCK], right[BLOCK], zero[BLOCK] = {0};
        int32_t a[2 * BLOCK], b[2 * BLOCK];
        for (unsigned k = 0; k < BLOCK; k++) {
            left[k] = 1.9f * random_bipolar(&rng);
            right[k] = 1.7f * random_bipolar(&rng);
        }
        if (i == 1000u) {
            prism_contour_gate(&baseline.env5, 0, 0);
            prism_contour_gate(&candidate.env5, 0, 0);
        }
        prism_output_worker_set(0, 0);
        prism_output_chain(&baseline, &p, &fx, a, left, right, zero, zero, 0, 0, BLOCK, 4096, 78, -14);
        prism_m89_flags = M89_OUTPUT;
        prism_output_worker_set(run_output_job, wait_output_job);
        prism_output_chain(&candidate, &p, &fx, b, left, right, zero, zero, 0, 0, BLOCK, 4096, 78, -14);
        prism_output_worker_set(0, 0);
        prism_m89_flags = 0;
        if (memcmp(a, b, sizeof a))
            return 1;
    }
    return output_attempts != 1723u;
}

int probe_split_output(void)
{
    if (probe_split_filter(PRISM_MOOG))
        return 1;
    if (probe_split_filter(PRISM_BIQUAD))
        return 2;
    if (probe_split_filter(PRISM_SALLEN_KEY))
        return 3;
    return 0;
}

/* The fixtures have identical attacks, control changes, and tails on every run. */
void probe_fx_variant(unsigned flags, unsigned parallel_f3, unsigned blocks, int32_t *output, unsigned mode)
{
    enum { BLOCK = 256 };
    static struct prism_fx_storage memory;
    memset(&memory, 0, sizeof memory);
    struct prism_synth synth = {.fx.memory = &memory, .env5_note = 60};
    struct prism_controls c = {.f3_on = 1, .dist_type = PRISM_HARD, .dist_amount = 55, .dist_mix = 60,
        .env5_adsr = {25, 40, 35, 58}};
    c.filter[2] = (struct prism_filter_control){.model = parallel_f3 ? PRISM_MOOG : PRISM_SALLEN_KEY,
        .cutoff = 67, .resonance = 35, .drive = 20, .key = 37, .env_amt = 40};
    struct prism_render_params p;
    prism_prepare(&c, &p);
    struct prism_fx_config fx = m5_fx();
    prism_contour_gate(&synth.env5, 1, 1);
    prism_fx_flags = flags;
    if (mode >= 100u)
        fx.options = mode - 100u;
    prism_fx2_mode = mode < 100u ? mode : 0u;
    prism_output_worker_set(parallel_f3 ? run_output_job : 0, parallel_f3 ? wait_output_job : 0);
    uint32_t random = 17u;
    for (unsigned j = 0; j < blocks; j++) {
        float l[BLOCK], r[BLOCK], zero[BLOCK] = {0};
        for (unsigned i = 0; i < BLOCK; i++) {
            unsigned sample = j * BLOCK + i;
            unsigned beat = sample % 4096u;
            float gain = 0.00022f * (float)(4096u - beat);
            float tone = sine_turn((float)sample * (196.0f / PRISM_RATE)) +
                0.25f * sine_turn((float)sample * (392.0f / PRISM_RATE));
            l[i] = j < blocks / 2u ? gain * tone + 0.08f * random_bipolar(&random) : 0.0f;
            r[i] = j < blocks / 2u ? 0.73f * gain * tone + 0.08f * random_bipolar(&random) : 0.0f;
        }
        fx.phaser_depth = j < blocks / 3u ? 0.42f : 0.61f;
        if (j == blocks / 2u)
            prism_contour_gate(&synth.env5, 0, 0);
        prism_output_chain(&synth, &p, &fx, output + j * 2u * BLOCK,
                           l, r, zero, zero, 0, 0, BLOCK, 4096, 78, -14);
    }
    prism_output_worker_set(0, 0);
    prism_fx_flags = prism_fx2_mode = 0;
}

int probe_fx2_fusion(void)
{
    enum { BLOCK = 256 };
    static struct prism_fx_storage memory[2];
    struct prism_synth reference = {.fx.memory = &memory[0]}, candidate = {.fx.memory = &memory[1]};
    struct prism_fx_config fx = m5_fx();
    fx.mask = PRISM_FX_PHASER;
    prism_fx_flags = FX_BLOCK;
    uint32_t random = 80u;
    for (unsigned j = 0; j < PRISM_RATE * 10u / BLOCK + 1u; j++) {
        float a[BLOCK], b[BLOCK], ar[BLOCK], br[BLOCK];
        int32_t x[2 * BLOCK], y[2 * BLOCK];
        for (unsigned i = 0; i < BLOCK; i++) {
            a[i] = random_bipolar(&random);
            ar[i] = random_bipolar(&random);
            b[i] = random_bipolar(&random);
            br[i] = random_bipolar(&random);
        }
        fx.phaser_depth = 0.3f + 0.25f * random_bipolar(&random);
        prism_fx2_mode = 0;
        prism_output_chain(&reference, 0, &fx, x, a, ar, b, br, 0, 0, BLOCK, 4096, 79, -16);
        prism_fx2_mode = FX2_FUSE;
        prism_output_chain(&candidate, 0, &fx, y, a, ar, b, br, 0, 0, BLOCK, 4096, 79, -16);
        if (memcmp(x, y, sizeof x)) {
            prism_fx_flags = prism_fx2_mode = 0;
            return 1;
        }
    }
    prism_fx_flags = prism_fx2_mode = 0;
    return 0;
}

static int probe_reverb_blocks(void)
{
    static struct prism_fx_storage serial_memory, block_memory;
    struct prism_fx serial = {.memory = &serial_memory}, block = {.memory = &block_memory};
    struct prism_fx_config p = {.mask = PRISM_FX_REVERB, .reverb_mix = 0.6f};
    float left[FX_BLOCK_FRAMES], right[FX_BLOCK_FRAMES];
    uint32_t random = 17u;
    for (unsigned step = 0; step < 4u * PRISM_RATE / FX_BLOCK_FRAMES; step++) {
        unsigned n = step & 1u ? FX_BLOCK_FRAMES : FX_BLOCK_FRAMES - 3u;
        if (!(step & 7u)) {
            p.reverb_model = 1u + (step >> 4) % 5u;
            p.room = 0.5f + 0.5f * random_bipolar(&random);
            p.decay = 0.5f + 0.5f * random_bipolar(&random);
            p.damp = 0.53f + 0.45f * random_bipolar(&random);
            p.diffusion = 0.5f + 0.5f * random_bipolar(&random);
            p.lowcut = step & 8u ? 0.2f : 0.0f;
            p.modulation = step & 8u ? 0.8f : 0.0f;
            p.pre = step & 8u ? 45.0f * 11.025f : 0.0f;
        }
        fx_begin(&serial, &p);
        fx_begin(&block, &p);
        uint32_t before = random;
        for (unsigned i = 0; i < n; i++) {
            left[i] = 0.65f * random_bipolar(&random);
            right[i] = 0.65f * random_bipolar(&random);
        }
        fx_process_block(&block, &p, left, right, n);
        for (unsigned i = 0; i < n; i++) {
            struct prism_stereo in;
            in.l = 0.65f * random_bipolar(&before);
            in.r = 0.65f * random_bipolar(&before);
            struct prism_stereo expected = fx_chain(&serial, &p, in);
            if (left[i] != expected.l || right[i] != expected.r)
                return 60 + (int)p.reverb_model;
        }
    }
    return 0;
}

/* A late window catches prematurely dying tails. A second window catches
   runaway feedback, including at the maximum Space setting. */
static int probe_extended_tail(unsigned model)
{
    static const unsigned late[] = {0, 8, 10, 3, 4, 19};
    static struct prism_fx_storage memory;
    struct prism_fx fx = {.memory = &memory};
    struct prism_fx_config p = {.mask = PRISM_FX_REVERB, .reverb_model = model,
        .reverb_mix = 1.0f, .room = 1.0f, .damp = 0.496f, .decay = 1.0f,
        .diffusion = 1.0f, .modulation = 0.65f};
    fx_begin(&fx, &p);
    float first = 0.0f, tail = 0.0f, end = 0.0f;
    unsigned t = late[model];
    for (unsigned sec = 0; sec <= 2u*t+6u; sec++) {
        float energy = 0.0f;
        for (unsigned i = 0; i < PRISM_RATE; i++) {
            float x = !sec && !i ? 0.9f : 0.0f;
            struct prism_stereo y = fx_chain(&fx, &p, (struct prism_stereo){x, x});
            energy += y.l*y.l + y.r*y.r;
        }
        if (!isfinite(energy) || energy > 1.0f)
            return 0;
        if (!sec) first = energy;
        if (sec == t) tail = energy;
        end = energy;
    }
    return tail > first * 1e-5f && end < tail * 0.001f;
}

int probe_reverb_models(void)
{
    enum { BLOCK = FX_BLOCK_FRAMES };
    static struct prism_fx_storage memory;
    for (unsigned model = PRISM_REVERB_PLATE; model <= PRISM_REVERB_SPACE; model++) {
        if (!probe_extended_tail(model))
            return (int)(70u + model);
        struct prism_fx fx = {.memory = &memory};
        struct prism_fx_config p = {.mask = PRISM_FX_REVERB, .reverb_model = model,
            .reverb_mix = 1.0f, .room = 0.62f, .damp = 0.62f, .pre = 14.0f * 11.025f,
            .decay = 0.7f, .diffusion = 0.66f, .modulation = 0.32f};
        memset(&memory, 0x42, sizeof memory);
        float energy = 0.0f, stereo = 0.0f;
        for (unsigned n = 0; n < PRISM_RATE; n++) {
            if (!(n % BLOCK))
                fx_begin(&fx, &p);
            float pulse = n == 128 ? 0.9f : 0.0f;
            struct prism_stereo y = fx_chain(&fx, &p, (struct prism_stereo){pulse, pulse});
            if (n < 128 && (y.l != 0.0f || y.r != 0.0f))
                return (int)(10u + model);
            if (n > PRISM_RATE / 8u) {
                energy += y.l * y.l + y.r * y.r;
                stereo += (y.l - y.r) * (y.l - y.r);
            }
        }
        if (!(energy > 1e-8f && stereo > 1e-8f))
            return (int)(20u + model);
        float dc_l = 0.0f, dc_r = 0.0f;
        uint32_t random = 17u;
        for (unsigned n = 0; n < 10u * PRISM_RATE; n++) {
            if (!(n % BLOCK)) {
                p.room = 0.5f + 0.5f * random_bipolar(&random);
                p.damp = 0.53f + 0.45f * random_bipolar(&random);
                p.decay = 0.5f + 0.5f * random_bipolar(&random);
                p.diffusion = 0.5f + 0.5f * random_bipolar(&random);
                p.modulation = 0.5f + 0.5f * random_bipolar(&random);
                p.lowcut = 0.5f + 0.5f * random_bipolar(&random);
                p.pre = 45.0f * 11.025f * (1.0f + random_bipolar(&random));
                fx_begin(&fx, &p);
            }
            float sample = 0.65f * random_bipolar(&random);
            struct prism_stereo y = fx_chain(&fx, &p, (struct prism_stereo){sample, sample});
            if (!isfinite(y.l) || !isfinite(y.r) || fabsf(y.l) > 4.0f || fabsf(y.r) > 4.0f)
                return (int)(30u + model);
            dc_l += y.l;
            dc_r += y.r;
        }
        if (fabsf(dc_l) > 0.004f * 10u * PRISM_RATE || fabsf(dc_r) > 0.004f * 10u * PRISM_RATE)
            return (int)(40u + model);
        p.reverb_model = PRISM_REVERB_CLASSIC;
        fx_begin(&fx, &p);
        for (unsigned n = 0; n < 1024; n++) {
            struct prism_stereo y = fx_chain(&fx, &p, (struct prism_stereo){0.0f, 0.0f});
            if (y.l != 0.0f || y.r != 0.0f)
                return (int)(50u + model);
        }
    }
    return probe_reverb_blocks();
}

int probe_m5_fx(void)
{
    static struct prism_fx_storage memory;
    struct prism_fx state = {.memory=&memory};
    struct prism_fx_config p=m5_fx();
    p.mask=PRISM_FX_DELAY;
    p.delay_mix=1.0f;
    p.delay_time=1102.0f;
    fx_begin(&state,&p);
    float left=0.0f, early_right=0.0f, right=0.0f;
    for (unsigned i=0;i<10500;i++) {
        float impulse=i==0 ? 1.0f : 0.0f;
        struct prism_stereo y=fx_chain(&state,&p,(struct prism_stereo){impulse,impulse});
        if (i>4350 && i<4500) {
            left+=fm_fabsf(y.l);
            early_right+=fm_fabsf(y.r);
        }
        if (i>8750 && i<9000)
            right+=fm_fabsf(y.r);
    }
    if (!(left>0.4f && early_right<0.0001f && right>0.1f))
        return 1;
    p.mask=PRISM_FX_REVERB;
    p.reverb_mix=1.0f;
    fx_begin(&state,&p);
    float early=0.0f, late=0.0f, stereo_difference=0.0f;
    for (unsigned i=0;i<PRISM_RATE*3u;i++) {
        float impulse=i==0 ? 1.0f : 0.0f;
        struct prism_stereo y=fx_chain(&state,&p,(struct prism_stereo){impulse,impulse});
        if (i < 400 && (y.l != 0.0f || y.r != 0.0f))
            return 2;
        if (i < PRISM_RATE / 4) {
            early+=fm_fabsf(y.l);
            stereo_difference+=fm_fabsf(y.l-y.r);
        } else if (i >= 2u*PRISM_RATE)
            late+=fm_fabsf(y.l);
    }
    if (!(early>0.05f && stereo_difference>0.04f && late<early*0.1f))
        return 3;
    p.mask=PRISM_FX_COMP;
    fx_begin(&state,&p);
    struct prism_stereo comp={0};
    for (unsigned i=0;i<PRISM_RATE;i++)
        comp=fx_chain(&state,&p,(struct prism_stereo){.5f,.25f});
    if (!(comp.l>.16f && comp.l<.19f && comp.r==.5f*comp.l))
        return 4;
    p.mask=0;
    fx_begin(&state,&p);
    struct prism_stereo dry=fx_chain(&state,&p,(struct prism_stereo){.3f,-.7f});
    if (dry.l!=.3f || dry.r!=-.7f)
        return 5;

    uint32_t random=12345;
    float mean=0.0f;
    for (unsigned b=0;b<PRISM_RATE*10u/256u+1u;b++) {
        float r=.5f*(1.0f+random_bipolar(&random));
        p=m5_fx();
        p.mask=b%8u ? 31u : b%32u;
        p.stages=4+2*(b%3u);
        p.chorus_time=133.0f+638.0f*r;
        p.chorus_depth=110.0f*r;
        p.phaser_depth=.7f*r;
        p.phaser_feedback=1.7f*r-.85f;
        p.delay_time=110.25f+5953.0f*r;
        p.delay_feedback=.92f*r;
        p.room=r;
        p.damp=.1f+.88f*r;
        p.pre=992.0f*r;
        p.threshold=-48.0f*r;
        p.knee=18.0f*r;
        p.makeup=1.0f+6.9f*r;
        fx_begin(&state,&p);
        float left[256], right[256];
        for (unsigned n = 0; n < 256; n++) {
            left[n] = .76f * random_bipolar(&random);
            right[n] = left[n] * -.8f;
        }
        fx_process_block(&state, &p, left, right, 256);
        for (unsigned n = 0; n < 256; n++) {
            struct prism_stereo y = {left[n], right[n]};
            if (!isfinite(y.l) || !isfinite(y.r) || fm_fabsf(y.l)>24.0f || fm_fabsf(y.r)>24.0f)
                return 6;
            y.l=limit_sample(y.l);
            y.r=limit_sample(y.r);
            if (fm_fabsf(y.l)>1.0f || fm_fabsf(y.r)>1.0f)
                return 7;
            mean+=(y.l+y.r)*.5f;
        }
    }
    return fm_fabsf(mean)/(PRISM_RATE*10u)<.04f ? 0 : 8;
}

void probe_m5_cost(unsigned mask, float *ns, float *ticks)
{
    enum { ITERATIONS=1u<<19 };
    static struct prism_fx_storage memory;
    struct prism_fx state={.memory=&memory};
    struct prism_fx_config p=m5_fx();
    p.mask=mask & 31u;
    p.reverb_model = (mask >> 5) & 7u;
    p.decay = mask & 256u ? 1.0f : 0.55f;
    p.modulation=.32f;
    p.diffusion=.78f;
    p.lowcut=.15f;
    fx_begin(&state,&p);
    uint32_t random=849;
    volatile float output=0.0f;
    uint64_t start=nanos(), begin=reference_ticks();
    for (unsigned i=0;i<ITERATIONS;i++) {
        float x=.45f*random_bipolar(&random);
        struct prism_stereo y=fx_chain(&state,&p,(struct prism_stereo){x,x*.77f});
        output=limit_sample(y.l)+limit_sample(y.r);
    }
    (void)output;
    *ticks=(float)(reference_ticks()-begin)/ITERATIONS;
    *ns=(float)(nanos()-start)/ITERATIONS;
}

void probe_evolving(unsigned model, float hz, unsigned frames, float *samples, float *cost)
{
    struct prism_synth synth = {0};
    struct prism_controls c = {.cutoff=100,.sustain=100,.osc={{.wave=(enum prism_wave)model,.level=100,
        .p1=60,.p2=50,.p3=40}}};
    struct prism_render_params p;
    prism_init_models();
    prism_prepare(&c,&p);
    prism_play(&synth,&c,1,0,69,127);
    p.tune=hz/(float)PRISM_RATE;
    uint64_t start=nanos();
    for (unsigned off=0;off<frames;off+=256u) {
        unsigned count=frames-off<256u ? frames-off : 256u;
        if (model==PRISM_SPECTRAL)
            prism_evolve_block();
        prism_render_voices(synth.voice,1,&p,samples+off,count);
    }
    *cost=(float)(nanos()-start)/(float)frames;
}

int probe_m83_unison(void)
{
    struct prism_controls c = {
        .cutoff = 62, .resonance = 70, .sustain = 100, .unison = 3, .limit = 6,
        .osc = {{.wave = PRISM_SINE, .level = 100}}
    };
    struct prism_synth voices = {0};
    struct prism_render_params shared;
    prism_prepare(&c, &shared);
    prism_play(&voices, &c, 6, 1, 60, 110);
    float expected[256], actual[256];
    prism_render_voices(voices.voice, PRISM_VOICES, &shared, actual, 256);
    unsigned group = prism_shared_mask(voices.voice, PRISM_VOICES, &shared, prism_voice_mask(PRISM_VOICES), 0);
    if (__builtin_popcount(group) != 3)
        return 1;
    int16_t delay_tokens[PRISM_VOICES];
    for (unsigned i = 0; i < PRISM_VOICES; i++)
        voices.voice[i].filters[0].delay = &delay_tokens[i];
    struct prism_synth independent = voices;
    struct prism_render_params separate = shared;
    separate.share_ladder = 0;
    for (unsigned block = 0; block < 6; block++) {
        if (block == 3) {
            prism_note_off(&voices, 1, 60);
            prism_note_off(&independent, 1, 60);
        }
        prism_render_voices(voices.voice, PRISM_VOICES, &shared, actual, 256);
        prism_render_voices(independent.voice, PRISM_VOICES, &separate, expected, 256);
        for (unsigned i = 0; i < 256; i++)
            if (fabsf(actual[i] - expected[i]) > 0.00001f || !isfinite(actual[i]))
                return 2;
    }
    for (unsigned i = 0; i < PRISM_VOICES; i++)
        if (voices.voice[i].filters[0].delay != &delay_tokens[i])
            return 3;
    c.spread = 50;
    prism_prepare(&c, &shared);
    return shared.share_ladder ? 4 : 0;
}

int probe_m84_ladder(void)
{
    static const float clips[] = {.16f, .25f, .29f, .42f};
    for (unsigned i = 0; i < sizeof clips / sizeof *clips; i++) {
        float clip = clips[i];
        for (unsigned gain = 0; gain <= 128; gain++) {
            float a = clip * 1.0e-6f * (float)gain;
            for (int amplitude = -2048; amplitude <= 2048; amplitude++) {
                float x = (float)amplitude * .03125f;
                float q = fm_fabsf(x) * clip;
                float diff = 1.0f + q - a;
                float exact = a == 0.0f ? x / (1.0f + q)
                    : x * 2.0f / (1.0f + q + a + fm_sqrtf(diff * diff + 4.0f * a));
                float actual = ladder_input(x, a, clip);
                if (!isfinite(actual) || fm_fabsf(actual - exact) > 1.0e-5f)
                    return 1;
            }
        }
    }
    return 0;
}
